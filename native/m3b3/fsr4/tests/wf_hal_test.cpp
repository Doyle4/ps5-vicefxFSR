/* wf_hal_test.cpp - WindyFilm step 5b, halation and bloom: f4_hal.comp's passes (as wf_hal.h plans them, all in one
 * command buffer with a barrier after each dispatch, as the console's block) and wf_hal.glsl's composite read (through
 * wf_hal_test.comp), run on lavapipe against wf_hal.h's CPU mirror (wf_hpass_cpu, wf_hhalo_cpu):
 *   - the plans: every Halation x Bloom x stock x gauge at 4K, 1440p and 1080p - at most 15 passes, the room made for
 *     4K holds them, every base at a level where its sigma is 0.3..4 texels (3 where it is not pushed down), nothing
 *     for OFF / OFF;
 *   - the passes: a test picture (a dark noisy ground, lamps and lines over the knee) at odd sizes, GPU vs CPU texel
 *     by texel (R11G11B10: a few ulps of 6 bits), every setting at one size;
 *   - a flat picture: the halo away from the edges is the bases' weights x the drive (the levels add up whole);
 *   - the composite: wf_halo vs wf_hhalo_cpu, its luma cap;
 *   - step 5c, the anamorphic streak: its plans (levels, room in the halation's temporaries), its passes GPU vs CPU
 *     alone and after the halation's, a flat bright picture (the sum is the light over the threshold x the gain, the
 *     tint at luma 1), the composite's wf_streak vs wf_hstreak_cpu;
 *   - k (Fable 12-16, 3d): the passes take UBO byte 116's film_k and the block's exposure state (binding 3, a 1 x 1
 *     R32F here) through wf_k.glsl - auto k (capped and not) gives the very words a fixed k of wf_k_cpu's value gives,
 *     and matches the CPU mirror, by day and at night;
 *   - Halation Wrap (THIET-KE-LENSFX-1217.md 11): the words (row 0..4 x bloom 0..4, the PC's rules), its sigma, its
 *     plans, the mask (mode 11) and its blur GPU vs CPU, wf_wrap (wf_wrap_test.comp) vs wf_hwrap_cpu, a lamp's
 *     neighbourhood, the grain word's bits 7 and 15.
 * usage: wf_hal_test <f4_hal.spv> <wf_hal_test.spv> <wf_lab_test.spv> <wf_wrap_test.spv> */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <random>
#include <vector>
#include <vulkan/vulkan.h>
#include "../wf_hal.h"

static int g_checks = 0, g_fail = 0;
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fail++;                                                                                                  \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #c);                                               \
            fprintf(stderr, __VA_ARGS__);                                                                              \
            fprintf(stderr, "\n");                                                                                     \
        }                                                                                                              \
    } while (0)
#define CK(x)                                                                                                          \
    do                                                                                                                 \
    {                                                                                                                  \
        const VkResult r_ = (x);                                                                                       \
        if (r_ != VK_SUCCESS)                                                                                          \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: %s = %d\n", __FILE__, __LINE__, #x, (int)r_);                                      \
            exit(2);                                                                                                   \
        }                                                                                                              \
    } while (0)

/* ---------------------------------------------------------------- lavapipe */
static VkPhysicalDevice g_pd;
static VkDevice g_dev;
static VkQueue g_q;
static VkCommandPool g_cpool;
static VkDescriptorPool g_dpool;
struct Buf
{
    VkBuffer b = VK_NULL_HANDLE;
    VkDeviceMemory m = VK_NULL_HANDLE;
    void *p = nullptr;
};
static Buf buf_make(VkDeviceSize n, VkBufferUsageFlags use)
{
    Buf b;
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = n < 16 ? 16 : n;
    bi.usage = use;
    CK(vkCreateBuffer(g_dev, &bi, nullptr, &b.b));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(g_dev, b.b, &mr);
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(g_pd, &mp);
    const VkMemoryPropertyFlags want = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    uint32_t t = 0;
    while (t < mp.memoryTypeCount && !((mr.memoryTypeBits >> t & 1u) && (mp.memoryTypes[t].propertyFlags & want) == want))
        t++;
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = t;
    CK(vkAllocateMemory(g_dev, &ai, nullptr, &b.m));
    CK(vkBindBufferMemory(g_dev, b.b, b.m, 0));
    CK(vkMapMemory(g_dev, b.m, 0, VK_WHOLE_SIZE, 0, &b.p));
    return b;
}
static void buf_free(Buf &b)
{
    vkUnmapMemory(g_dev, b.m);
    vkDestroyBuffer(g_dev, b.b, nullptr);
    vkFreeMemory(g_dev, b.m, nullptr);
    b = Buf();
}
static void gpu_init(void)
{
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    VkInstance inst;
    CK(vkCreateInstance(&ici, nullptr, &inst));
    uint32_t n = 0;
    vkEnumeratePhysicalDevices(inst, &n, nullptr);
    if (!n)
    {
        fprintf(stderr, "no Vulkan device (lavapipe: VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.json)\n");
        exit(2);
    }
    std::vector<VkPhysicalDevice> pds(n);
    vkEnumeratePhysicalDevices(inst, &n, pds.data());
    g_pd = pds[0];
    uint32_t qn = 0, qf_i = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(g_pd, &qn, nullptr);
    std::vector<VkQueueFamilyProperties> qf(qn);
    vkGetPhysicalDeviceQueueFamilyProperties(g_pd, &qn, qf.data());
    while (qf_i < qn && !(qf[qf_i].queueFlags & VK_QUEUE_COMPUTE_BIT))
        qf_i++;
    const float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = qf_i;
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    CK(vkCreateDevice(g_pd, &dci, nullptr, &g_dev));
    vkGetDeviceQueue(g_dev, qf_i, 0, &g_q);
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpi.queueFamilyIndex = qf_i;
    cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    CK(vkCreateCommandPool(g_dev, &cpi, nullptr, &g_cpool));
    /* 5e: up to WF_HMAXPASS (40) pass sets at once */
    VkDescriptorPoolSize ps[4] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 128}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 64},
                                  {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 64}, {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 64}};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    dpi.maxSets = 64;
    dpi.poolSizeCount = 4;
    dpi.pPoolSizes = ps;
    CK(vkCreateDescriptorPool(g_dev, &dpi, nullptr, &g_dpool));
}
struct Pipe
{
    VkDescriptorSetLayout dsl;
    VkPipelineLayout pl;
    VkPipeline p;
    std::vector<VkDescriptorType> types;
};
static Pipe pipe_make(const char *spv, std::vector<VkDescriptorType> types)
{
    Pipe P;
    P.types = types;
    std::vector<VkDescriptorSetLayoutBinding> lb;
    for (uint32_t i = 0; i < types.size(); i++)
        lb.push_back({i, types[i], 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr});
    VkDescriptorSetLayoutCreateInfo lci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lci.bindingCount = (uint32_t)lb.size();
    lci.pBindings = lb.data();
    CK(vkCreateDescriptorSetLayout(g_dev, &lci, nullptr, &P.dsl));
    VkPushConstantRange pr = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 4};
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    plci.setLayoutCount = 1;
    plci.pSetLayouts = &P.dsl;
    plci.pushConstantRangeCount = 1;
    plci.pPushConstantRanges = &pr;
    CK(vkCreatePipelineLayout(g_dev, &plci, nullptr, &P.pl));
    FILE *f = fopen(spv, "rb");
    if (!f)
    {
        fprintf(stderr, "cannot read %s\n", spv);
        exit(2);
    }
    std::vector<uint32_t> w;
    uint32_t x;
    while (fread(&x, 4, 1, f) == 1)
        w.push_back(x);
    fclose(f);
    VkShaderModuleCreateInfo sci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    sci.codeSize = w.size() * 4;
    sci.pCode = w.data();
    VkShaderModule sm;
    CK(vkCreateShaderModule(g_dev, &sci, nullptr, &sm));
    VkComputePipelineCreateInfo cci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    cci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    cci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cci.stage.module = sm;
    cci.stage.pName = "main";
    cci.layout = P.pl;
    CK(vkCreateComputePipelines(g_dev, VK_NULL_HANDLE, 1, &cci, nullptr, &P.p));
    vkDestroyShaderModule(g_dev, sm, nullptr);
    return P;
}
static void pipe_run(const Pipe &P, const std::vector<Buf *> &bufs, uint32_t gx, uint32_t gy, uint32_t pc)
{
    VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dai.descriptorPool = g_dpool;
    dai.descriptorSetCount = 1;
    dai.pSetLayouts = &P.dsl;
    VkDescriptorSet set;
    CK(vkAllocateDescriptorSets(g_dev, &dai, &set));
    std::vector<VkDescriptorBufferInfo> dbi(bufs.size());
    std::vector<VkWriteDescriptorSet> wr(bufs.size());
    for (size_t i = 0; i < bufs.size(); i++)
    {
        dbi[i] = {bufs[i]->b, 0, VK_WHOLE_SIZE};
        wr[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        wr[i].dstSet = set;
        wr[i].dstBinding = (uint32_t)i;
        wr[i].descriptorCount = 1;
        wr[i].descriptorType = P.types[i];
        wr[i].pBufferInfo = &dbi[i];
    }
    vkUpdateDescriptorSets(g_dev, (uint32_t)wr.size(), wr.data(), 0, nullptr);
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = g_cpool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cb;
    CK(vkAllocateCommandBuffers(g_dev, &cai, &cb));
    VkCommandBufferBeginInfo cbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CK(vkBeginCommandBuffer(cb, &cbi));
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, P.p);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, P.pl, 0, 1, &set, 0, nullptr);
    vkCmdPushConstants(cb, P.pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, 4, &pc);
    vkCmdDispatch(cb, gx, gy, 1);
    VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, nullptr,
                         0, nullptr);
    CK(vkEndCommandBuffer(cb));
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cb;
    CK(vkQueueSubmit(g_q, 1, &si, VK_NULL_HANDLE));
    CK(vkQueueWaitIdle(g_q));
    vkFreeCommandBuffers(g_dev, g_cpool, 1, &cb);
    CK(vkFreeDescriptorSets(g_dev, g_dpool, 1, &set));
}


/* ---------------------------------------------------------------- the source image (rgba16f, storage) */
struct Img
{
    VkImage i = VK_NULL_HANDLE;
    VkDeviceMemory m = VK_NULL_HANDLE;
    VkImageView v = VK_NULL_HANDLE;
};
static uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags want)
{
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(g_pd, &mp);
    for (uint32_t t = 0; t < mp.memoryTypeCount; t++)
        if ((bits >> t & 1u) && (mp.memoryTypes[t].propertyFlags & want) == want)
            return t;
    return 0;
}
static VkCommandBuffer cb_begin(void)
{
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = g_cpool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cb;
    CK(vkAllocateCommandBuffers(g_dev, &cai, &cb));
    VkCommandBufferBeginInfo cbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CK(vkBeginCommandBuffer(cb, &cbi));
    return cb;
}
static void cb_end(VkCommandBuffer cb)
{
    CK(vkEndCommandBuffer(cb));
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cb;
    CK(vkQueueSubmit(g_q, 1, &si, VK_NULL_HANDLE));
    CK(vkQueueWaitIdle(g_q));
    vkFreeCommandBuffers(g_dev, g_cpool, 1, &cb);
}
static uint16_t half_of(float f) { return wf_hhalf(f); }
static Img img_make(uint32_t w, uint32_t h, const std::vector<float> &rgba)
{
    Img I;
    VkImageCreateInfo ic{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ic.imageType = VK_IMAGE_TYPE_2D;
    ic.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    ic.extent = {w, h, 1};
    ic.mipLevels = ic.arrayLayers = 1;
    ic.samples = VK_SAMPLE_COUNT_1_BIT;
    ic.tiling = VK_IMAGE_TILING_OPTIMAL;
    ic.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    CK(vkCreateImage(g_dev, &ic, nullptr, &I.i));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(g_dev, I.i, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = mem_type(mr.memoryTypeBits, 0);
    CK(vkAllocateMemory(g_dev, &ai, nullptr, &I.m));
    CK(vkBindImageMemory(g_dev, I.i, I.m, 0));
    VkImageViewCreateInfo vc{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vc.image = I.i;
    vc.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vc.format = ic.format;
    vc.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    CK(vkCreateImageView(g_dev, &vc, nullptr, &I.v));
    Buf st = buf_make((VkDeviceSize)w * h * 8u, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    uint16_t *q = (uint16_t *)st.p;
    for (size_t k = 0; k < (size_t)w * h * 4u; k++)
        q[k] = half_of(rgba[k]);
    VkCommandBuffer cb = cb_begin();
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = I.i;
    b.subresourceRange = vc.subresourceRange;
    b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    VkBufferImageCopy rg{};
    rg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    rg.imageExtent = {w, h, 1};
    vkCmdCopyBufferToImage(cb, st.b, I.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &rg);
    b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    cb_end(cb);
    buf_free(st);
    return I;
}
static void img_free(Img &I)
{
    vkDestroyImageView(g_dev, I.v, nullptr);
    vkDestroyImage(g_dev, I.i, nullptr);
    vkFreeMemory(g_dev, I.m, nullptr);
    I = Img();
}
/* the block's exposure state as f4_hal.comp's binding 3 reads it: texel 0 = ie, R32F (the console's is 8 x 1 R32F) */
static Img img_exp(float ie)
{
    Img I;
    VkImageCreateInfo ic{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ic.imageType = VK_IMAGE_TYPE_2D;
    ic.format = VK_FORMAT_R32_SFLOAT;
    ic.extent = {1, 1, 1};
    ic.mipLevels = ic.arrayLayers = 1;
    ic.samples = VK_SAMPLE_COUNT_1_BIT;
    ic.tiling = VK_IMAGE_TILING_OPTIMAL;
    ic.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    CK(vkCreateImage(g_dev, &ic, nullptr, &I.i));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(g_dev, I.i, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = mem_type(mr.memoryTypeBits, 0);
    CK(vkAllocateMemory(g_dev, &ai, nullptr, &I.m));
    CK(vkBindImageMemory(g_dev, I.i, I.m, 0));
    VkImageViewCreateInfo vc{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vc.image = I.i;
    vc.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vc.format = ic.format;
    vc.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    CK(vkCreateImageView(g_dev, &vc, nullptr, &I.v));
    Buf st = buf_make(4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    memcpy(st.p, &ie, 4);
    VkCommandBuffer cb = cb_begin();
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = I.i;
    b.subresourceRange = vc.subresourceRange;
    b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    VkBufferImageCopy rg{};
    rg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    rg.imageExtent = {1, 1, 1};
    vkCmdCopyBufferToImage(cb, st.b, I.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &rg);
    b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    cb_end(cb);
    buf_free(st);
    return I;
}

/* ---------------------------------------------------------------- the passes on the GPU */
static Pipe g_hal, g_halo;
static std::vector<uint32_t> gpu_passes(const wf_hplan &pl, const Img &src, uint32_t words, float ie = 0.0f,
                                        const std::vector<uint32_t> *init = nullptr)
{
    Img ex = img_exp(ie);
    Buf u = buf_make((VkDeviceSize)pl.npass * WF_HPSTRIDE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    Buf h = buf_make((VkDeviceSize)words * 4u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(h.p, 0xff, (size_t)words * 4u); /* every texel a pass reads was written first: garbage shows */
    if (init) /* fx3: the buffer as a frame before left it (the grid) */
        memcpy(h.p, init->data(), std::min((size_t)words, init->size()) * 4u);
    for (uint32_t k = 0; k < pl.npass; k++)
        memcpy((uint8_t *)u.p + k * WF_HPSTRIDE, &pl.p[k], sizeof(wf_hpass));
    std::vector<VkDescriptorSet> sets(pl.npass);
    for (uint32_t k = 0; k < pl.npass; k++)
    {
        VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        dai.descriptorPool = g_dpool;
        dai.descriptorSetCount = 1;
        dai.pSetLayouts = &g_hal.dsl;
        CK(vkAllocateDescriptorSets(g_dev, &dai, &sets[k]));
        VkDescriptorBufferInfo b0 = {u.b, (VkDeviceSize)k * WF_HPSTRIDE, sizeof(wf_hpass)}, b1 = {h.b, 0, VK_WHOLE_SIZE};
        VkDescriptorImageInfo i2 = {VK_NULL_HANDLE, src.v, VK_IMAGE_LAYOUT_GENERAL},
                              i3 = {VK_NULL_HANDLE, ex.v, VK_IMAGE_LAYOUT_GENERAL};
        VkWriteDescriptorSet wr[4];
        for (uint32_t j = 0; j < 4; j++)
        {
            wr[j] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            wr[j].dstSet = sets[k];
            wr[j].dstBinding = j;
            wr[j].descriptorCount = 1;
            wr[j].descriptorType = g_hal.types[j];
        }
        wr[0].pBufferInfo = &b0;
        wr[1].pBufferInfo = &b1;
        wr[2].pImageInfo = &i2;
        wr[3].pImageInfo = &i3;
        vkUpdateDescriptorSets(g_dev, 4, wr, 0, nullptr);
    }
    VkCommandBuffer cb = cb_begin();
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, g_hal.p);
    for (uint32_t k = 0; k < pl.npass; k++)
    {
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, g_hal.pl, 0, 1, &sets[k], 0, nullptr);
        uint32_t gx, gy;
        wf_hgroups(pl.p[k], &gx, &gy);
        vkCmdDispatch(cb, gx, gy, 1);
        VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, nullptr, 0,
                             nullptr);
    }
    cb_end(cb);
    std::vector<uint32_t> r(words);
    memcpy(r.data(), h.p, (size_t)words * 4u);
    for (auto s : sets)
        CK(vkFreeDescriptorSets(g_dev, g_dpool, 1, &s));
    buf_free(u), buf_free(h);
    img_free(ex);
    return r;
}

/* ---------------------------------------------------------------- the test pictures */
static std::vector<float> picture(uint32_t w, uint32_t h, uint32_t seed, bool flat)
{
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    std::vector<float> p((size_t)w * h * 4u);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++)
        {
            float *c = &p[((size_t)y * w + x) * 4u];
            if (flat)
            {
                c[0] = 10.0f, c[1] = 8.0f, c[2] = 6.0f, c[3] = 1.0f; /* x k 0.30: 3.0 2.4 1.8, over the knee */
                continue;
            }
            const float g = 0.05f + 0.1f * U(rng);
            c[0] = g, c[1] = g * 0.9f, c[2] = g * 1.1f, c[3] = 1.0f;
        }
    if (!flat)
    {
        for (int l = 0; l < 24; l++) /* lamps: 1..9 px squares, warm and cold, 20..400 */
        {
            const uint32_t cx = rng() % w, cy = rng() % h, r = 1u + rng() % 5u;
            const float a = 20.0f * powf(20.0f, U(rng)), t = U(rng);
            for (uint32_t y = cy > r ? cy - r : 0; y < h && y <= cy + r; y++)
                for (uint32_t x = cx > r ? cx - r : 0; x < w && x <= cx + r; x++)
                {
                    float *c = &p[((size_t)y * w + x) * 4u];
                    c[0] = a * (0.6f + 0.4f * t), c[1] = a * 0.7f, c[2] = a * (1.0f - 0.5f * t);
                }
        }
        for (uint32_t x = 0; x < w; x++) /* a bright horizon line, and one at the edge */
        {
            float *c = &p[((size_t)(h / 3) * w + x) * 4u];
            c[0] = c[1] = c[2] = 30.0f;
            float *e = &p[(size_t)x * 4u];
            e[0] = e[1] = e[2] = 12.0f;
        }
        p[0] = NAN, p[5] = INFINITY, p[10] = -3.0f; /* the guard */
    }
    return p;
}
static std::vector<uint32_t> cpu_passes(const wf_hplan &pl, const std::vector<float> &src, uint32_t words,
                                        float ie = 0.0f, const std::vector<uint32_t> *init = nullptr)
{
    std::vector<uint32_t> b(words, 0xffffffffu);
    if (init)
        std::copy(init->begin(), init->begin() + (ptrdiff_t)std::min((size_t)words, init->size()), b.begin());
    for (uint32_t k = 0; k < pl.npass; k++)
        wf_hpass_cpu(pl.p[k], src.data(), b.data(), ie);
    return b;
}

static const char *const HAL[3] = {"OFF", "WIDE", "TIGHT"};
static const char *const BLOOM[4] = {"OFF", "LOW", "NORMAL", "STRONG"};

static void test_plans(void)
{
    const uint32_t maxw = wf_hbytes_max() / 4u;
    printf("  the room for 4K: %u bytes (%.2f MiB)\n", maxw * 4u, maxw * 4.0 / 1048576.0);
    CHECK(maxw * 4u < 7u * 1048576u, "the room is under 7 MiB (%u)", maxw * 4u);
    const uint32_t sizes[3][2] = {{3840, 2160}, {2560, 1440}, {1920, 1080}};
    int most = 0;
    for (const auto &sz : sizes)
        for (int ha = 0; ha < 3; ha++)
            for (int bl = 0; bl < 4; bl++)
                for (int st = 0; st < 4; st++)
                    for (int ga = 0; ga < 4; ga++)
                    {
                        wf_hplan pl;
                        const bool ok = wf_hplan_make(sz[0], sz[1], wf_hword(ha, bl), st, ga, 0.30f, maxw, &pl);
                        if (ha == 0 && bl == 0)
                        {
                            CHECK(!ok, "OFF / OFF plans nothing");
                            continue;
                        }
                        CHECK(ok && pl.npass >= 2u && pl.npass <= WF_HMAXPASS, "%ux%u %s %s stock %d gauge %d: %u passes",
                              sz[0], sz[1], HAL[ha], BLOOM[bl], st, ga, pl.npass);
                        most = (int)pl.npass > most ? (int)pl.npass : most;
                        float m[7][9];
                        wf_hbases(ha, bl, st, m);
                        for (int b = 0; b < 7; b++)
                        {
                            bool z = true;
                            for (int i = 0; i < 9; i++)
                                z = z && m[b][i] == 0.0f;
                            CHECK(z == (pl.lv[b] == -2), "base %d: placed iff it weighs", b);
                            if (pl.lv[b] >= 0)
                                CHECK(pl.sig[b] >= 0.3f && pl.sig[b] <= 4.0f, "base %d sigma %.2f at level %d", b, pl.sig[b],
                                      pl.lv[b]);
                        }
                    }
    printf("  plans: at most %d passes (4K / 1440p / 1080p, every setting)\n", most);
    /* 5c: the streak, alone and with the most halation passes; its strength and colour only with it */
    CHECK(wf_hword(0, 0, 0, 2, 4) == 0u && wf_hword(1, 2, 0, 2, 4) == wf_hword(1, 2),
          "the streak OFF: its colour and strength leave the word alone");
    int smost = 0;
    for (const auto &sz : sizes)
        for (int hb : {0, 1})
            for (int st = 1; st < 5; st++) /* 4: the flare */
                for (int sc = 0; sc < 3; sc++)
                    for (int ss = 0; ss < WF_NSSTR; ss++)
                    {
                        wf_hplan pl;
                        const uint32_t w = wf_hword(hb ? 1 : 0, hb ? 3 : 0, st, sc, ss);
                        const bool ok = wf_hplan_make(sz[0], sz[1], w, 0, 0, 0.30f, maxw, &pl);
                        int n10 = 0, at10 = -1;
                        for (uint32_t k = 0; k < pl.npass; k++)
                            if (pl.p[k].mode == 10u)
                                n10++, at10 = (int)k;
                        CHECK(((pl.ran & 32u) != 0u) == (st == 4) && n10 == (st == 4 ? 1 : 0),
                              "streak %d: the flare's pass %d times, ran %#x", st, n10, pl.ran);
                        if (st == 4 && at10 > 0)
                        {
                            const wf_hpass &s4 = pl.p[at10 - 1], &f = pl.p[at10];
                            bool nums = true;
                            const float *const F[4] = {f.ma, f.ma + 4, f.ma + 8, f.mb};
                            for (int c = 0; c < 4; c++)
                                nums = nums && F[c][0] == WF_FLARE[c][0] && F[c][1] == WF_FLARE[c][1] && F[c][0] != 0.0f &&
                                       F[c][1] != 0.0f && fabsf(F[c][2] - WF_FLARE[c][2] / WF_FLARE_WS) < 1e-9f;
                            CHECK(s4.mode == 4u && s4.dst == pl.L.tb && f.src == pl.L.tb && f.dst == pl.L.ta &&
                                      f.dw == pl.L.w[0] && f.dh == pl.L.h[0] && nums,
                                  "the flare: mode 4 into temp B, mode 10 B -> A at level 0's size, its numbers");
                            float g0 = 0.0f, g1 = 0.0f;
                            for (uint32_t k = 0; k < pl.npass; k++)
                                if (pl.p[k].mode == 6u && pl.p[k].dst == pl.soff[0])
                                    g0 = pl.p[k].sa;
                                else if (pl.p[k].mode == 6u && pl.p[k].dst == pl.soff[1])
                                    g1 = pl.p[k].sa;
                            CHECK(fabsf(g1 / g0 - WF_SG_FLARE) < 1e-5f, "the flare's levels grow by 1.45 (%.4f)", g1 / g0);
                        }
                        else
                            CHECK(pl.npass > 0u && pl.p[pl.npass - 2u * pl.sn].mode == 4u &&
                                      pl.p[pl.npass - 2u * pl.sn].dst == pl.L.ta,
                                  "streak %d: mode 4 into temp A", st);
                        uint32_t side = 0;
                        for (uint32_t i = 1; i < pl.sn; i++)
                            side += pl.sw[i];
                        CHECK(ok && pl.npass <= WF_HMAXPASS && (pl.ran & 2u) && pl.sn == 3u + (uint32_t)(st < 4 ? st : 3) &&
                                  (pl.ran & 1u) == (uint32_t)hb && pl.soff[0] == pl.L.ta && side <= pl.L.w[0] &&
                                  pl.L.w[0] <= WF_SROWMAX,
                              "%ux%u streak %d colour %d strength %d (halation %d): %u passes, %u levels", sz[0], sz[1], st,
                              sc, ss, hb, pl.npass, pl.sn);
                        const wf_hpass &l0 = pl.p[pl.npass - 1u];
                        const float want = 0.25f * (float)WF_SSTR_PCT[ss] / 100.0f;
                        CHECK(l0.mode == 6u && l0.dst == pl.L.ta && fabsf(l0.sb - want) < 1e-6f &&
                                  ((l0.flags & 16u) != 0u) == (sc != 1),
                              "the streak's last pass: level 0, gain %.3f, tint %d", l0.sb, sc);
                        float wsum = 0.0f;
                        for (uint32_t k = 0; k < pl.npass; k++)
                            if (pl.p[k].mode == 6u)
                                wsum += pl.p[k].sa;
                        CHECK(fabsf(wsum - 1.0f) < 1e-5f, "the streak's level weights add to 1 (%.6f)", wsum);
                        smost = (int)pl.npass > smost ? (int)pl.npass : smost;
                    }
    printf("  plans with the streak: at most %d passes (halation Wide + bloom Strong + streak Long / the flare)\n", smost);
    /* the flare's word: bits 4..5 = 3 and bit 19; the Streak value back; 0..3 have no bit 19; out of range clamps */
    {
        bool wok = true;
        for (int s = 0; s <= 4; s++)
            for (int sc = 0; sc < 3; sc++)
            {
                const uint32_t w = wf_hword(1, 2, s, sc, 2);
                wok = wok && wf_hstreak_of(w) == s && ((w >> 19 & 1u) != 0u) == (s == 4) &&
                      (s == 4 ? (w >> 4 & 3u) == 3u && (w & ~(1u << 19)) == wf_hword(1, 2, 3, sc, 2) : true);
            }
        CHECK(wok && wf_hword(0, 0, 7) == wf_hword(0, 0, 4) && wf_hword(0, 0, -1) == 0u && wf_hword(0, 0, 4) != 0u &&
                  wf_hstreak_of(wf_hword(4, 4)) == 0,
              "the flare's word: %#x", wf_hword(0, 0, 4));
        /* the most passes: Lab bloom + Lab halo + the flare, every size and gauge */
        int fmost = 0;
        for (const auto &sz : sizes)
            for (int ga = 0; ga < 4; ga++)
            {
                wf_hplan pf;
                const bool ok = wf_hplan_make(sz[0], sz[1], wf_hword(4, 4, 4, 0, 2), 0, ga, 0.30f, maxw, &pf);
                CHECK(ok && (pf.ran & 32u) && pf.npass <= WF_HMAXPASS, "%ux%u Lab + Lab + flare gauge %d: %u passes",
                      sz[0], sz[1], ga, pf.npass);
                fmost = (int)pf.npass > fmost ? (int)pf.npass : fmost;
            }
        printf("  plans with the flare: Lab bloom + Lab halo + the flare at most %d passes (of %u)\n", fmost, WF_HMAXPASS);
    }
    /* 4K, 35 mm, Wide, Normal bloom on Neg 400: where the bases go */
    wf_hplan pl;
    wf_hplan_make(3840, 2160, wf_hword(1, 2), 0, 2, 0.30f, maxw, &pl);
    char line[256];
    int o = snprintf(line, sizeof line, "  4K Wide + Normal, Neg 400, 35 mm: %u passes; bases at", pl.npass);
    for (int b = 0; b < 7; b++)
        o += snprintf(line + o, sizeof line - (size_t)o, " %d(%.2f)", pl.lv[b], pl.sig[b]);
    puts(line);
    CHECK(pl.lv[0] == -1 && pl.lv[1] == 0 && pl.lv[2] == 0 && pl.lv[3] == 1 && pl.lv[4] == 2 && pl.lv[5] == 3 && pl.lv[6] == 4,
          "4K 35 mm: base 0 the drive, 1 2 at 1/4, then one a level");
}
static void compare(const char *what, const wf_hplan &pl, const std::vector<uint32_t> &g, const std::vector<uint32_t> &c,
                    int *bad_out, double *worst_out)
{
    const wf_hlayout &L = pl.L;
    int bad = 0;
    double worst = 0.0;
    const uint32_t q0 = L.w[0] * L.h[0];
    for (uint32_t j = 0; j < 2u * q0; j++)
    {
        if (j < q0 ? !(pl.ran & 1u) : !(pl.ran & 2u))
            continue; /* the halo's level 0, then the streak's (temp A) */
        const uint32_t at = j < q0 ? L.off[0] + j : L.ta + (j - q0), i = j % q0;
        float a[3], b[3];
        wf_hunpack_cpu(g[at], a);
        wf_hunpack_cpu(c[at], b);
        for (int k = 0; k < 3; k++)
        {
            const double d = fabs((double)a[k] - b[k]) / (fabs((double)b[k]) + 1e-4);
            worst = d > worst ? d : worst;
            if (d > 0.06 && bad < 4 && getenv("WF_HAL_DEBUG"))
                printf("    %s: texel %u,%u ch %d: GPU %.6g CPU %.6g\n", what, i % L.w[0], i / L.w[0], k, a[k], b[k]);
            bad += d > 0.06;
        }
    }
    *bad_out = bad, *worst_out = worst;
}
static void test_passes(void)
{
    const uint32_t maxw = wf_hbytes_max() / 4u;
    const uint32_t sizes[3][2] = {{642, 361}, {1283, 721}, {1920, 1080}};
    for (int s = 0; s < 3; s++)
    {
        const uint32_t W = sizes[s][0], H = sizes[s][1];
        std::vector<float> pic = picture(W, H, 11u + (uint32_t)s, false);
        Img src = img_make(W, H, pic);
        for (float &v : pic) /* the CPU reads what the image holds: fp16 */
            v = wf_hfloat(wf_hhalf(v));
        int nrun = 0, nbad = 0;
        double worst = 0.0;
        struct setting
        {
            int ha, bl, st, ga, sk, sc, ss;
        };
        std::vector<setting> todo;
        for (int ha = 0; ha < 3; ha++)
            for (int bl = 0; bl < 4; bl++)
                for (int st = 0; st < 4; st++)
                    for (int ga : {0, 2, 3})
                        if (!(ha == 0 && bl == 0) && !(s == 2 && !(st == 0 && ga == 2)))
                            todo.push_back({ha, bl, st, ga, 0, 0, WF_SSTR_DEF}); /* 1080p: the defaults' stock, gauge */
        for (int hb : {0, 1}) /* 5c: the streak alone, and after the halation's passes */
            for (int sk = 1; sk < 5; sk++) /* 4: the flare */
                for (int sc = 0; sc < 3; sc++)
                    for (int ss : {0, 2, 4})
                        if (s < 2 || ((sk == 2 || sk == 4) && ss == 2))
                            todo.push_back({hb ? 1 : 0, hb ? 2 : 0, 0, 2, sk, sc, ss});
        for (const setting &t : todo)
        {
            const int ha = t.ha, bl = t.bl, st = t.st, ga = t.ga;
            wf_hplan pl;
            if (!wf_hplan_make(W, H, wf_hword(ha, bl, t.sk, t.sc, t.ss), st, ga, 0.30f, maxw, &pl))
            {
                CHECK(false, "%ux%u %s %s streak %d: no plan", W, H, HAL[ha], BLOOM[bl], t.sk);
                continue;
            }
            const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words), c = cpu_passes(pl, pic, pl.L.words);
            int bad;
            double w;
            compare(HAL[ha], pl, g, c, &bad, &w);
            CHECK(bad == 0, "%ux%u %s %s stock %d gauge %d streak %d colour %d strength %d: %d values off the CPU (worst %.3g)",
                  W, H, HAL[ha], BLOOM[bl], st, ga, t.sk, t.sc, t.ss, bad, w);
            nrun++, nbad += bad, worst = w > worst ? w : worst;
            /* the composite at random pixels, and at the corners */
            std::vector<int32_t> it;
            std::mt19937 rng(77u + (uint32_t)nrun);
            for (int k = 0; k < 256; k++)
            {
                const int32_t x = k < 4 ? ((k & 1) ? (int32_t)W - 1 : 0) : (int32_t)(rng() % W);
                const int32_t y = k < 4 ? ((k & 2) ? (int32_t)H - 1 : 0) : (int32_t)(rng() % H);
                it.insert(it.end(), {x, y, (int32_t)W, (int32_t)H});
            }
            Buf bh = buf_make(g.size() * 4u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
                bi = buf_make(it.size() * 4u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
                bo = buf_make(it.size() * 8u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
            memcpy(bh.p, g.data(), g.size() * 4u);
            memcpy(bi.p, it.data(), it.size() * 4u);
            pipe_run(g_halo, {&bh, &bi, &bo}, (uint32_t)(it.size() / 4u + 63u) / 64u, 1, (uint32_t)(it.size() / 4u));
            const float *o = (const float *)bo.p;
            int cbad = 0;
            for (size_t k = 0; k < it.size() / 4u; k++)
            {
                float want[3], wst[3];
                wf_hhalo_cpu(g.data(), W, H, (uint32_t)it[4 * k], (uint32_t)it[4 * k + 1], want);
                wf_hstreak_cpu(g.data(), W, H, (uint32_t)it[4 * k], (uint32_t)it[4 * k + 1], wst);
                for (int q = 0; q < 3; q++)
                {
                    if (pl.ran & 1u)
                        cbad += fabs((double)o[8 * k + q] - want[q]) > 1e-4 + 1e-4 * fabs((double)want[q]);
                    if (pl.ran & 2u)
                        cbad += fabs((double)o[8 * k + 4 + q] - wst[q]) > 1e-4 + 1e-4 * fabs((double)wst[q]);
                }
                const float l = 0.30f * o[8 * k] + 0.59f * o[8 * k + 1] + 0.11f * o[8 * k + 2];
                cbad += (pl.ran & 1u) && l > WF_HHALCAP * 1.0001f;
            }
            CHECK(cbad == 0, "%ux%u %s %s streak %d: the composite reads, %d off", W, H, HAL[ha], BLOOM[bl], t.sk, cbad);
            buf_free(bh), buf_free(bi), buf_free(bo);
        }
        printf("  %ux%u: %d settings, GPU vs CPU worst %.3g relative, %d values over 6 %%\n", W, H, nrun, worst, nbad);
        img_free(src);
    }
}
static void test_flat(void)
{
    /* a flat picture: away from the edges every blur of the drive is the drive, so the halo is the weights' sum x it */
    const uint32_t W = 1283, H = 721, maxw = wf_hbytes_max() / 4u;
    const std::vector<float> pic = picture(W, H, 5u, true);
    Img src = img_make(W, H, pic);
    for (int ha = 0; ha < 3; ha++)
        for (int bl = 0; bl < 4; bl++)
        {
            if (ha == 0 && bl == 0)
                continue;
            wf_hplan pl;
            wf_hplan_make(W, H, wf_hword(ha, bl), 0, 2, 0.30f, maxw, &pl);
            const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
            float m[7][9], sum[9] = {};
            wf_hbases(ha, bl, 0, m);
            for (int b = 0; b < 7; b++)
                for (int i = 0; i < 9; i++)
                    sum[i] += m[b][i];
            const float d[3] = {10.0f * 0.30f - WF_HKNEE, 8.0f * 0.30f - WF_HKNEE, 6.0f * 0.30f - WF_HKNEE};
            float want[3], got[3];
            for (int c = 0; c < 3; c++)
                want[c] = sum[c * 3] * d[0] + sum[c * 3 + 1] * d[1] + sum[c * 3 + 2] * d[2];
            const wf_hlayout &L = pl.L;
            wf_hunpack_cpu(g[L.off[0] + (L.h[0] / 2) * L.w[0] + L.w[0] / 2], got);
            double e = 0.0;
            for (int c = 0; c < 3; c++)
                e = fmax(e, fabs((double)got[c] - want[c]) / (fabs((double)want[c]) + 1e-4));
            CHECK(e < 0.03, "flat %s %s: the centre %.4f %.4f %.4f, want %.4f %.4f %.4f", HAL[ha], BLOOM[bl], got[0], got[1],
                  got[2], want[0], want[1], want[2]);
            printf("  flat %-5s + bloom %-6s: centre %.4f %.4f %.4f (want %.4f %.4f %.4f, %.2f %%)\n", HAL[ha], BLOOM[bl],
                   got[0], got[1], got[2], want[0], want[1], want[2], 100.0 * e);
        }
    img_free(src);
}

static void test_flat_streak(void)
{
    /* a flat bright picture: every level of the streak is the light over the threshold, the weights add to 1, so the
     * sum is it x the gain (tinted at luma 1) - away from the edges */
    const uint32_t W = 2560, H = 1440, maxw = wf_hbytes_max() / 4u;
    std::vector<float> pic((size_t)W * H * 4u);
    for (size_t i = 0; i < (size_t)W * H; i++)
        pic[i * 4] = 40.0f, pic[i * 4 + 1] = 32.0f, pic[i * 4 + 2] = 24.0f, pic[i * 4 + 3] = 1.0f;
    Img src = img_make(W, H, pic);
    float L[3] = {40.0f * 0.30f, 32.0f * 0.30f, 24.0f * 0.30f};
    const float lu = wf_hluma(L), f = (lu - WF_STHR) / lu;
    for (int sk = 1; sk < 4; sk++)
        for (int sc = 0; sc < 3; sc++)
        {
            wf_hplan pl;
            wf_hplan_make(W, H, wf_hword(0, 0, sk, sc, 3), 0, 2, 0.30f, maxw, &pl);
            const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
            const float gain = 0.25f * (float)WF_SSTR_PCT[3] / 100.0f; /* index 3: 1.5 (cfg 3; 200 % before) */
            float want[3] = {L[0] * f * gain, L[1] * f * gain, L[2] * f * gain}, t[3];
            if (wf_stint(sc, t))
            {
                const float l = wf_hluma(want);
                want[0] = l * t[0], want[1] = l * t[1], want[2] = l * t[2];
            }
            float got[3];
            wf_hunpack_cpu(g[pl.L.ta + (pl.L.h[0] / 2) * pl.L.w[0] + pl.L.w[0] / 2], got);
            double e = 0.0;
            for (int c = 0; c < 3; c++)
                e = fmax(e, fabs((double)got[c] - want[c]) / (fabs((double)want[c]) + 1e-4));
            CHECK(e < 0.03, "flat streak %d colour %d: the centre %.4f %.4f %.4f, want %.4f %.4f %.4f", sk, sc, got[0], got[1],
                  got[2], want[0], want[1], want[2]);
            printf("  flat streak %d colour %d (x%.2f): centre %.3f %.3f %.3f (want %.3f %.3f %.3f, %.2f %%)\n", sk, sc, (double)gain * 4.0,
                   got[0], got[1], got[2], want[0], want[1], want[2], 100.0 * e);
        }
    img_free(src);
}

/* the flare's copies (THIET-KE-FLARE-1217.md 4), the plan cut after mode 10: on a flat bright picture the middle texel is
 * the source x (1 + the four z) and a corner's the source alone; one lamp off the middle shows again at v x (fx, fy) */
static void test_flare(void)
{
    const uint32_t W = 2560, H = 1440, maxw = wf_hbytes_max() / 4u;
    const auto cut = [](wf_hplan &pl) {
        for (uint32_t k = 0; k < pl.npass; k++)
            if (pl.p[k].mode == 10u)
            {
                pl.npass = k + 1u;
                return true;
            }
        return false;
    };
    {
        std::vector<float> pic((size_t)W * H * 4u);
        for (size_t i = 0; i < (size_t)W * H; i++)
            pic[i * 4] = 40.0f, pic[i * 4 + 1] = 32.0f, pic[i * 4 + 2] = 24.0f, pic[i * 4 + 3] = 1.0f;
        Img src = img_make(W, H, pic);
        wf_hplan pl;
        wf_hplan_make(W, H, wf_hword(0, 0, 4, 1, 2), 0, 2, 0.30f, maxw, &pl);
        CHECK(cut(pl), "the flare's plan has mode 10");
        const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
        const wf_hlayout &L = pl.L;
        float a[3], b[3], ac[3], bc[3];
        const uint32_t mid = (L.h[0] / 2) * L.w[0] + L.w[0] / 2;
        wf_hunpack_cpu(g[L.ta + mid], a), wf_hunpack_cpu(g[L.tb + mid], b);
        wf_hunpack_cpu(g[L.ta], ac), wf_hunpack_cpu(g[L.tb], bc);
        const float zs = 1.0f + WF_FLARE[0][2] + WF_FLARE[1][2] + WF_FLARE[2][2] + WF_FLARE[3][2];
        double e = 0.0, ec = 0.0;
        for (int c = 0; c < 3; c++)
            e = fmax(e, fabs(a[c] / (b[c] * zs) - 1.0)), ec = fmax(ec, fabs(ac[c] / bc[c] - 1.0));
        CHECK(e < 0.01 && ec < 0.01, "flat flare: middle x%.4f (want %.2f), corner x%.4f (want 1)", a[1] / b[1], zs,
              ac[1] / bc[1]);
        printf("  flat flare: the middle x%.4f (want %.2f), a corner x%.4f (want 1)\n", a[1] / b[1], zs, ac[1] / bc[1]);
        img_free(src);
    }
    {
        std::vector<float> pic((size_t)W * H * 4u, 0.0f);
        const float vx = 0.30f, vy = 0.20f;
        const int cx = (int)((0.5f + vx) * W), cy = (int)((0.5f + vy) * H);
        for (int y = cy - 6; y < cy + 6; y++)
            for (int x = cx - 6; x < cx + 6; x++)
                pic[((size_t)y * W + (size_t)x) * 4] = pic[((size_t)y * W + (size_t)x) * 4 + 1] =
                    pic[((size_t)y * W + (size_t)x) * 4 + 2] = 200.0f;
        for (size_t i = 0; i < (size_t)W * H; i++)
            pic[i * 4 + 3] = 1.0f;
        Img src = img_make(W, H, pic);
        wf_hplan pl;
        wf_hplan_make(W, H, wf_hword(0, 0, 4, 1, 2), 0, 2, 0.30f, maxw, &pl);
        cut(pl);
        const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
        const wf_hlayout &L = pl.L;
        const int w0 = (int)L.w[0], h0 = (int)L.h[0];
        int near = 0;
        for (int c = 0; c < 4; c++)
        {
            const float px = (0.5f + vx * WF_FLARE[c][0]) * (float)w0 - 0.5f, py = (0.5f + vy * WF_FLARE[c][1]) * (float)h0 - 0.5f;
            int bx = -1, by = -1;
            float best = 0.0f;
            for (int y = (int)py - 8; y <= (int)py + 8; y++)
                for (int x = (int)px - 8; x <= (int)px + 8; x++)
                {
                    float t[3];
                    wf_hunpack_cpu(g[L.ta + (uint32_t)y * (uint32_t)w0 + (uint32_t)x], t);
                    if (t[1] > best)
                        best = t[1], bx = x, by = y;
                }
            const bool ok = best > 0.0f && fabsf((float)bx - px) <= 2.0f && fabsf((float)by - py) <= 2.0f;
            near += ok;
            CHECK(ok, "lamp copy %d: brightest at %d,%d, want %.1f,%.1f (%.3f)", c, bx, by, px, py, best);
        }
        float o[3]; /* the far side of the lamp from the copies (v x 0.5): nothing */
        wf_hunpack_cpu(g[L.ta + (uint32_t)((0.5f + vy * 0.5f) * (float)h0) * (uint32_t)w0 + (uint32_t)((0.5f + vx * 0.5f) * (float)w0)], o);
        CHECK(o[1] == 0.0f, "lamp: nothing between the lamp and the middle on its side (%.4f)", o[1]);
        printf("  one lamp at (%.2f, %.2f) from the middle: %d of 4 copies where they belong\n", vx, vy, near);
        img_free(src);
    }
}

/* fx3 (Fable's FABLE-FLARE-1217.md 2.1, 2.2): the streak's energy steadied on a node grid (modes 11, 12) */
static uint32_t fe_upto(const wf_hplan &pl, uint32_t mode) /* the passes up to and with the first of this mode */
{
    for (uint32_t k = 0; k < pl.npass; k++)
        if (pl.p[k].mode == mode)
            return k + 1u;
    return 0u;
}
static void fe_lamp(std::vector<uint32_t> &b, uint32_t w0, uint32_t h0, int x0, int y0, float s)
{
    std::fill(b.begin(), b.begin() + (ptrdiff_t)(w0 * h0), 0u);
    const float c[3] = {20.0f * s, 16.0f * s, 12.0f * s};
    for (int y = y0; y < y0 + 3; y++)
        for (int x = x0; x < x0 + 6; x++)
            b[(uint32_t)y * w0 + (uint32_t)x] = wf_hpack_cpu(c);
}
static double fe_sum(const std::vector<uint32_t> &b, uint32_t off, uint32_t n)
{
    double t = 0.0;
    for (uint32_t i = 0; i < n; i++)
    {
        float c[3];
        wf_hunpack_cpu(b[off + i], c);
        t += wf_hluma(c);
    }
    return t;
}
static void test_fx3(void)
{
    const uint32_t fe = wf_fe_off(), maxw = fe + WF_FE_WORDS;
    /* plans: measure adds mode 11 after the source, on adds 11 and 12; every other pass as off's (= fx2's) */
    const uint32_t sz[3][2] = {{642, 361}, {1920, 1080}, {3840, 2160}};
    for (int s = 0; s < 3; s++)
        for (int sk = 1; sk < 4; sk++)
        {
            wf_hplan p0, p1, p2;
            const uint32_t w = wf_hword(1, 2, sk, 0, 2);
            const bool ok = wf_hplan_make(sz[s][0], sz[s][1], w, 0, 2, 0.30f, maxw, &p0) &&
                            wf_hplan_make(sz[s][0], sz[s][1], w, 0, 2, 0.30f, maxw, &p1, 1, fe) &&
                            wf_hplan_make(sz[s][0], sz[s][1], w, 0, 2, 0.30f, maxw, &p2, 2, fe);
            CHECK(ok && p0.fmode == 0u && p1.fmode == 1u && p2.fmode == 2u && p1.npass == p0.npass + 1u &&
                      p2.npass == p0.npass + 2u && p2.fgw * p2.fgh * WF_FE_STRIDE <= WF_FE_WORDS,
                  "%ux%u streak %d: flare plans (%u %u %u passes, modes %u %u %u)", sz[s][0], sz[s][1], sk, p0.npass,
                  p1.npass, p2.npass, p0.fmode, p1.fmode, p2.fmode);
            int same = 0;
            for (uint32_t k = 0, j = 0; k < p2.npass; k++)
            {
                if (p2.p[k].mode == 11u || p2.p[k].mode == 12u)
                    continue;
                same += memcmp(&p2.p[k], &p0.p[j++], sizeof(wf_hpass)) == 0;
            }
            CHECK(same == (int)p0.npass, "%ux%u streak %d: on's other passes are off's (%d of %u)", sz[s][0], sz[s][1], sk,
                  same, p0.npass);
        }
    {
        wf_hplan pl; /* 5e: Lab's worst case (37 passes) has room for the two */
        wf_hplan_make(3840, 2160, wf_hword(4, 4, 3, 0, 2), 0, 2, 0.30f, maxw, &pl, 2, fe);
        CHECK(pl.fmode == 2u && pl.npass <= WF_HMAXPASS, "Lab + streak Long: flare %u, %u passes", pl.fmode, pl.npass);
        wf_hplan_make(3840, 2160, wf_hword(1, 2, 2, 0, 2), 0, 2, 0.30f, fe, &pl, 2, fe);
        CHECK(pl.fmode == 0u && (pl.ran & 2u), "no room for the grid: the streak without it (flare %u)", pl.fmode);
    }
    {
        /* int-1218, with pcint's flare (streak 4) and FILM3's mist: Lab's two + the flare + each mist at 4K - the grid and
         * the mist both run (the mist as without the grid), the grid on the flare's source (temp B) before its copies */
        int good = 0;
        uint32_t most = 0;
        for (int ga = 0; ga < 4; ga++)
        for (int mi = 1; mi < WF_NMIST; mi++)
        {
            wf_hplan a, b;
            const uint32_t w = wf_hword(4, 4, 4, 0, 2, WF_HSTR_DEF, mi);
            wf_hplan_make(3840, 2160, w, 0, ga, 0.30f, maxw, &a);
            wf_hplan_make(3840, 2160, w, 0, ga, 0.30f, maxw, &b, 2, fe);
            uint32_t k4 = 0;
            while (k4 < b.npass && b.p[k4].mode != 4u)
                k4++;
            const bool order = k4 + 3u < b.npass && b.p[k4].dst == b.L.tb && b.p[k4 + 1u].mode == 11u &&
                               b.p[k4 + 1u].src == b.L.tb && b.p[k4 + 2u].mode == 12u && b.p[k4 + 2u].dst == b.L.tb &&
                               b.p[k4 + 3u].mode == 10u && b.p[k4 + 3u].src == b.L.tb && b.p[k4 + 3u].dst == b.L.ta;
            const bool ok = (a.ran & 16u) && (b.ran & 16u) && (b.ran & 32u) && b.fmode == 2u && b.mn == a.mn &&
                            b.mtop == a.mtop && b.npass == a.npass + 2u && b.npass <= WF_HMAXPASS && order;
            good += ok;
            most = b.npass > most ? b.npass : most;
            CHECK(ok, "Lab + flare + mist %d at 4K, gauge %d, with the grid: ran %u / %u, fx3 %u, mist %d / %d levels, %u / %u passes, order %d",
                  mi, ga, a.ran, b.ran, b.fmode, b.mn, a.mn, b.npass, a.npass, (int)order);
        }
        printf("  fx3 with Lab, the flare and each mist at 4K, 4 gauges: %d of %d plans whole, %u passes at the most (of %u)\n",
               good, 4 * (WF_NMIST - 1), most, WF_HMAXPASS);
    }
    /* GPU vs CPU over two frames: the CPU's frame 1, then frame 2 (x 0.8) from the buffer it left, on both; streak Long,
     * then the flare (int-1218: the grid on temp B, the copies into temp A from the steadied source) */
    for (int withfl = 0; withfl < 2; withfl++)
    {
        const uint32_t W = 1283, H = 721;
        std::vector<float> pa = picture(W, H, 21u, false), pb = pa;
        for (size_t i = 0; i < (size_t)W * H; i++)
            for (int c = 0; c < 3; c++)
                pb[i * 4 + (size_t)c] *= 0.8f;
        Img sb = img_make(W, H, pb);
        for (float &v : pa)
            v = wf_hfloat(wf_hhalf(v));
        for (float &v : pb)
            v = wf_hfloat(wf_hhalf(v));
        wf_hplan p2, tr, raw;
        wf_hplan_make(W, H, wf_hword(0, 0, withfl ? 4 : 2, 0, 2), 0, 2, 0.30f, maxw, &p2, 2, fe);
        tr = p2, raw = p2;
        tr.npass = fe_upto(p2, withfl ? 10u : 12u), raw.npass = fe_upto(p2, 4u);
        const uint32_t s0 = withfl ? p2.L.tb : p2.L.ta;
        const std::vector<uint32_t> c1 = cpu_passes(p2, pa, maxw);
        const std::vector<uint32_t> g2 = gpu_passes(tr, sb, maxw, 0.0f, &c1), c2 = cpu_passes(tr, pb, maxw, 0.0f, &c1),
                                    r2 = cpu_passes(raw, pb, maxw);
        const uint32_t n0 = p2.L.w[0] * p2.L.h[0], nn = p2.fgw * p2.fgh;
        int bad = 0, moved = 0;
        for (uint32_t i = 0; i < n0; i++)
        {
            float a[3], b[3];
            for (uint32_t o : {s0, p2.L.ta})
            {
                wf_hunpack_cpu(g2[o + i], a);
                wf_hunpack_cpu(c2[o + i], b);
                for (int c = 0; c < 3; c++)
                    bad += fabs((double)a[c] - b[c]) / (fabs((double)b[c]) + 1e-4) > 0.04;
            }
            moved += c2[s0 + i] != r2[s0 + i];
        }
        int gbad = 0;
        for (uint32_t i = 0; i < nn * WF_FE_STRIDE; i++)
        {
            float a, b;
            memcpy(&a, &g2[fe + i], 4), memcpy(&b, &c2[fe + i], 4);
            gbad += !(fabs((double)a - b) <= 1e-3 * fabs((double)b) + 1e-5);
        }
        const double so = fe_sum(c2, s0, n0), sr = fe_sum(r2, s0, n0);
        CHECK(bad == 0 && gbad == 0 && moved > 0 && (!withfl || (p2.ran & 32u)),
              "%s GPU vs CPU, frame 2: %d texels, %d grid values off; %d steadied", withfl ? "fx3 + flare" : "fx3", bad,
              gbad, moved);
        printf("  %s %ux%u: GPU vs CPU over 2 frames (%u nodes), %d texels steadied, the source's energy %.4g raw -> %.4g\n",
               withfl ? "fx3 + the flare's copies" : "fx3 streak Long", W, H, nn, moved, sr, so);
        img_free(sb);
    }
    /* the rules on a lamp (CPU): a still picture twice, the light x 0.8, the lamp moved 40 texels */
    {
        const uint32_t w0 = 200, h0 = 100, gw = (w0 + 7u) / 8u, gh = (h0 + 7u) / 8u, fo = w0 * h0;
        wf_hpass q9 = {}, q10 = {};
        q9.mode = 11, q9.dw = gw, q9.dh = gh, q9.dst = fo, q9.sw = w0, q9.sh = h0, q9.src = 0, q9.k = 0.30f;
        q10.mode = 12, q10.dw = w0, q10.dh = h0, q10.dst = 0, q10.sw = gw, q10.sh = gh, q10.up = fo, q10.k = 0.30f;
        for (wf_hpass *q : {&q9, &q10})
            q->sa = WF_FE_A0, q->sb = WF_FE_EPS, q->ma[0] = WF_FE_MLO, q->ma[1] = WF_FE_MHI, q->ma[2] = WF_FE_GMIN,
            q->ma[3] = WF_FE_GMAX;
        auto frame = [&](std::vector<uint32_t> &b, int x0, float s) {
            fe_lamp(b, w0, h0, x0, 50, s);
            std::vector<uint32_t> r(b.begin(), b.begin() + fo);
            wf_hpass_cpu(q9, nullptr, b.data(), 0.0f);
            wf_hpass_cpu(q10, nullptr, b.data(), 0.0f);
            return r;
        };
        auto diff = [&](const std::vector<uint32_t> &b, const std::vector<uint32_t> &r) {
            int d = 0;
            for (uint32_t i = 0; i < fo; i++)
                d += b[i] != r[i];
            return d;
        };
        std::vector<uint32_t> b(fo + gw * gh * WF_FE_STRIDE, 0xffffffffu);
        const std::vector<uint32_t> r1 = frame(b, 40, 1.0f);
        const int d1 = diff(b, r1);
        const double s1 = fe_sum(b, 0, fo);
        const std::vector<uint32_t> r2 = frame(b, 40, 1.0f);
        CHECK(d1 == 0 && diff(b, r2) == 0, "flare: a first frame and a still one are left alone (%d, %d texels moved)", d1,
              diff(b, r2));
        frame(b, 40, 0.8f);
        const double s3 = fe_sum(b, 0, fo) / s1;
        CHECK(fabs(s3 - 0.95) < 0.015, "flare: the light x 0.8 -> the streak's source x %.4f, want 0.95 (1 - A0 x 0.2)", s3);
        const std::vector<uint32_t> r4 = frame(b, 80, 0.8f);
        const int d4 = diff(b, r4);
        CHECK(d4 == 0, "flare: the lamp moved 40 texels is taken as it is, none left behind (%d texels moved)", d4);
        printf("  flare rules: still x1, light x0.8 -> x%.4f (want 0.95), moved lamp as it is\n", s3);
    }
}

/* k (Fable 12-16, 3d): byte 116's film_k through wf_k.glsl with the exposure state, as f4_rcas.comp resolves it */
/* flareskip (perf 12-20): the flare's copies (mode 10) skip a copy whose taps would read only texels of 0, by fx3's
 * grid; the taps' weights come from the plan. Only work whose result is exactly 0 is skipped:
 *   - a picture with no source: every copy skipped, the streak's levels all 0 words;
 *   - lamps, sparse and dense pictures: the whole buffer with the skip is the buffer without it, word for word (GPU and
 *     CPU), and every copy the test skips is shown by brute force (each tap's four texels) to read nothing but 0;
 *   - against the kernel before (when given): the same words but where the weights' last bit moved a rounding */
static Pipe g_hal_pre;
static bool g_have_pre = false;
static void test_flare_skip(void)
{
    const uint32_t fe = wf_fe_off(), maxw = fe + WF_FE_WORDS;
    const uint32_t hw = wf_hword(0, 0, 4, 1, 2);
    {
        /* the plan: the grid on the copies' pass only with fx3 (measured or on); the weights in mb */
        wf_hplan a, b, c;
        wf_hplan_make(2560, 1440, hw, 0, 2, 0.30f, maxw, &a);
        wf_hplan_make(2560, 1440, hw, 0, 2, 0.30f, maxw, &b, 1, fe);
        wf_hplan_make(2560, 1440, hw, 0, 2, 0.30f, maxw, &c, 2, fe);
        const uint32_t ka = fe_upto(a, 10u), kb = fe_upto(b, 10u), kc = fe_upto(c, 10u);
        CHECK(ka && kb && kc, "the flare's plans have mode 10");
        const wf_hpass &qa = a.p[ka - 1u], &qb = b.p[kb - 1u], &qc = c.p[kc - 1u];
        CHECK(qa.up == 0u && qa.upwh == 0u, "no fx3: no grid on the copies (%u, 0x%x)", qa.up, qa.upwh);
        CHECK(qb.up == fe && qb.upwh == (b.fgw | b.fgh << 16) && qc.up == fe && qc.upwh == (c.fgw | c.fgh << 16) && c.fgw &&
                  c.fgw == (c.L.w[0] + 7u) / 8u && c.fgh == (c.L.h[0] + 7u) / 8u && qc.dw == c.L.w[0] && qc.dh == c.L.h[0] &&
                  qc.src == c.p[fe_upto(c, 11u) - 1u].src && c.p[fe_upto(c, 11u) - 1u].dst == fe &&
                  fe_upto(c, 11u) < kc && fe_upto(c, 12u) < kc,
              "fx3: the copies' pass has the grid mode 11 made of its own source before it (%u, 0x%x)", qc.up, qc.upwh);
        double wsum = 0.0;
        for (int j = -3; j <= 3; j++)
            wsum += 2.4 * qc.mb[4 + abs(j)];
        bool w6 = true;
        for (uint32_t k = 0; k < c.npass; k++)
            if (c.p[k].mode == 6u)
                for (int t = 0; t <= 6; t++)
                    w6 = w6 && c.p[k].mb[t] == expf(-0.125f * (float)(t * t));
        CHECK(fabs(wsum - WF_FLARE_WS) < 2e-4 && qc.mb[4] == 1.0f && qa.mb[5] == qc.mb[5] && w6,
              "the taps' weights in the plan: the copies' sum %.5f (WF_FLARE_WS %.4f)", wsum, (double)WF_FLARE_WS);
    }
    struct Pic
    {
        const char *name;
        uint32_t W, H;
        int kind; /* 0 black, 1 under the threshold, 2 lamps (n), 3 the test picture, 4 lamps at the borders */
        int n;
    };
    const Pic pics[] = {{"black", 1283, 721, 0, 0},          {"under the threshold", 1283, 721, 1, 0},
                        {"3 lamps", 1283, 721, 2, 3},        {"40 lamps", 1283, 721, 2, 40},
                        {"600 lamps", 1283, 721, 2, 600},    {"lamps at the borders", 1283, 721, 4, 0},
                        {"the test picture", 1283, 721, 3, 0}, {"12 lamps", 2560, 1440, 2, 12},
                        {"lamps at the borders", 642, 361, 4, 0}};
    for (const Pic &P : pics)
        for (int fx = 1; fx <= 2; fx++)
        {
            if (fx == 1 && P.kind != 2)
                continue; /* measured only: the grid is there, the gains are not applied - the lamps alone */
            const uint32_t W = P.W, H = P.H;
            std::mt19937 rng(77u + (uint32_t)P.n + W);
            std::vector<float> pic = P.kind == 3 ? picture(W, H, 5u, false) : std::vector<float>((size_t)W * H * 4u, 0.0f);
            const auto lamp = [&](int cx, int cy, int r, float v) {
                for (int y = cy - r; y <= cy + r; y++)
                    for (int x = cx - r; x <= cx + r; x++)
                        if (x >= 0 && y >= 0 && x < (int)W && y < (int)H)
                        {
                            float *c = &pic[((size_t)y * W + (size_t)x) * 4u];
                            c[0] = v, c[1] = 0.8f * v, c[2] = 0.6f * v;
                        }
            };
            if (P.kind == 1)
                for (size_t i = 0; i < (size_t)W * H; i++)
                    pic[i * 4] = 12.0f, pic[i * 4 + 1] = 12.0f, pic[i * 4 + 2] = 12.0f; /* x k 0.30 = 3.6 < WF_STHR 4 */
            if (P.kind == 2)
                for (int i = 0; i < P.n; i++)
                    lamp((int)(rng() % W), (int)(rng() % H), (int)(rng() % 4u), 60.0f * powf(2.0f, 6.0f * (float)(rng() % 1000u) / 1000.0f));
            if (P.kind == 4)
            {
                const int xs[5] = {0, 1, (int)W / 2, (int)W - 2, (int)W - 1}, ys[5] = {0, 1, (int)H / 2, (int)H - 2, (int)H - 1};
                for (int a = 0; a < 5; a++)
                    for (int b = 0; b < 5; b++)
                        if (a != 2 || b != 2)
                            lamp(xs[a], ys[b], 0, 900.0f);
                for (int i = 0; i < 24; i++) /* and single pixels around the nodes' borders (32 px a node) */
                    lamp(32 * (int)(1u + rng() % (W / 32u - 1u)) + (int)(rng() % 9u) - 4, 32 * (int)(1u + rng() % (H / 32u - 1u)) + (int)(rng() % 9u) - 4, 0, 400.0f);
            }
            for (size_t i = 0; i < (size_t)W * H; i++)
                pic[i * 4 + 3] = 1.0f;
            for (float &v : pic)
                v = wf_hfloat(wf_hhalf(v));
            Img src = img_make(W, H, pic);
            wf_hplan on, off;
            wf_hplan_make(W, H, hw, 0, 2, 0.30f, maxw, &on, fx, fe);
            off = on;
            const uint32_t k10 = fe_upto(on, 10u);
            CHECK(k10 != 0u && on.p[k10 - 1u].upwh != 0u, "%s: the plan skips", P.name);
            off.p[k10 - 1u].up = off.p[k10 - 1u].upwh = 0u;
            const wf_hlayout &L = on.L;
            const uint32_t n0 = L.w[0] * L.h[0];
            /* GPU: with the skip = without it, every word of the buffer (the levels, the temporaries, the grid) */
            const std::vector<uint32_t> g1 = gpu_passes(on, src, maxw), g0 = gpu_passes(off, src, maxw);
            size_t gdiff = 0, lit = 0, out = 0;
            for (uint32_t i = 0; i < maxw; i++)
                gdiff += g1[i] != g0[i];
            for (uint32_t i = 0; i < n0; i++)
                lit += g1[L.tb + i] != 0u, out += g1[L.ta + i] != 0u; /* tb: the last pass that wrote it is not the source's */
            CHECK(gdiff == 0, "%s (fx3 %d): GPU, %zu words differ between the skip and no skip", P.name, fx, gdiff);
            /* CPU: the same; and what is skipped, by brute force */
            wf_hplan cut = on;
            cut.npass = k10 - 1u; /* the buffer as mode 10 finds it */
            const std::vector<uint32_t> cb = cpu_passes(cut, pic, maxw);
            const wf_hpass &q = on.p[k10 - 1u];
            size_t srcn = 0, copies = 0, skipped = 0, wrong = 0, missed = 0;
            for (uint32_t i = 0; i < n0; i++)
                srcn += cb[q.src + i] != 0u;
            const float sx = (float)q.dw, sy = (float)q.dh;
            const float *const F[4] = {q.ma, q.ma + 4, q.ma + 8, q.mb};
            for (uint32_t y = 0; y < q.dh; y++)
                for (uint32_t x = 0; x < q.dw; x++)
                    for (int g = 0; g < 4; g++)
                    {
                        const float ax = (((float)x + 0.5f) / sx - 0.5f) / F[g][0] + 0.5f, ay = (((float)y + 0.5f) / sy - 0.5f) / F[g][1] + 0.5f;
                        if (fabsf(ax - 0.5f) > 0.52f || fabsf(ay - 0.5f) > 0.52f)
                            continue;
                        copies++;
                        bool zero = true; /* brute force: the four texels of each tap in range, as wf_hat_cpu reads them */
                        for (int t = 0; t < 21 && zero; t++)
                        {
                            const int tj = t / 3 - 3, ti = t % 3 - 1;
                            const float qx = ax * sx + 1.6f * (float)ti, qy = ay * sy + 0.8f * (float)tj;
                            if (!(qx >= 0.0f && qy >= 0.0f && qx <= sx && qy <= sy))
                                continue;
                            const int x0 = (int)floorf(qx - 0.5f), y0 = (int)floorf(qy - 0.5f);
                            for (int j = 0; j < 4; j++)
                            {
                                int xx = x0 + (j & 1), yy = y0 + (j >> 1);
                                xx = xx < 0 ? 0 : xx >= (int)q.dw ? (int)q.dw - 1 : xx;
                                yy = yy < 0 ? 0 : yy >= (int)q.dh ? (int)q.dh - 1 : yy;
                                zero = zero && cb[q.src + (uint32_t)yy * q.dw + (uint32_t)xx] == 0u;
                            }
                        }
                        const bool sk = wf_hflare_empty(q, cb.data(), ax * sx, ay * sy);
                        skipped += sk, wrong += sk && !zero, missed += zero && !sk;
                    }
            CHECK(wrong == 0, "%s (fx3 %d): %zu skipped copies would have read a texel that is not 0", P.name, fx, wrong);
            wf_hplan c1 = on, c0 = off;
            c1.npass = c0.npass = k10;
            const std::vector<uint32_t> m1 = cpu_passes(c1, pic, maxw), m0 = cpu_passes(c0, pic, maxw);
            size_t cdiff = 0;
            for (uint32_t i = 0; i < maxw; i++)
                cdiff += m1[i] != m0[i];
            CHECK(cdiff == 0, "%s (fx3 %d): CPU, %zu words differ between the skip and no skip", P.name, fx, cdiff);
            if (P.kind <= 1) /* no source: nothing summed, nothing out */
            {
                size_t nz = 0;
                for (uint32_t l = 0; l < on.sn; l++)
                    for (uint32_t i = 0; i < on.sw[l] * L.h[0]; i++)
                        nz += g1[on.soff[l] + i] != 0u;
                CHECK(srcn == 0 && skipped == copies && copies > n0 / 2 && nz == 0 && out == 0,
                      "%s: no source (%zu texels), %zu of %zu copies skipped, %zu words of the streak's levels not 0", P.name,
                      srcn, skipped, copies, nz);
            }
            else if (P.kind == 2 && P.n <= 40)
                CHECK(srcn > 0 && out > 0 && skipped > copies / 2 && skipped < copies,
                      "%s: %zu source texels, %zu of %zu copies skipped, %zu texels out", P.name, srcn, skipped, copies, out);
            else
                CHECK(srcn > 0 && out > 0, "%s: %zu source texels, %zu texels out", P.name, srcn, out);
            /* against the kernel before: its exp() a tap against the plan's weights */
            size_t pdiff = 0, pfar = 0;
            double pworst = 0.0;
            if (g_have_pre && fx == 2)
            {
                std::swap(g_hal, g_hal_pre);
                const std::vector<uint32_t> gp = gpu_passes(off, src, maxw);
                std::swap(g_hal, g_hal_pre);
                for (uint32_t i = 0; i < maxw; i++)
                {
                    if (gp[i] == g1[i])
                        continue;
                    pdiff++;
                    if (i >= L.words)
                    {
                        pfar++; /* the grid: made before the copies, by code that did not change */
                        continue;
                    }
                    float a[3], b[3];
                    wf_hunpack_cpu(gp[i], a), wf_hunpack_cpu(g1[i], b);
                    for (int c = 0; c < 3; c++)
                    {
                        const double d = fabs((double)a[c] - b[c]) / (fabs((double)a[c]) + 1e-12);
                        pworst = d > pworst ? d : pworst;
                        pfar += d > 0.034; /* one step of the 5-bit mantissa (1 / 32) and its rounding */
                    }
                }
                CHECK(pfar == 0 && pdiff <= maxw / 1000u, "%s: against the kernel before, %zu words differ (%zu past one "
                      "step of the packing, worst %.4f)", P.name, pdiff, pfar, pworst);
            }
            if (fx == 2 || P.kind == 2)
            {
                printf("  flareskip %-20s %ux%u fx3 %d: %zu source texels, %zu of %zu copies skipped (%.1f %%; %zu more read "
                       "only 0), GPU and CPU words the same with and without",
                       P.name, W, H, fx, srcn, skipped, copies, copies ? 100.0 * (double)skipped / (double)copies : 0.0, missed);
                if (g_have_pre && fx == 2)
                    printf("; vs the kernel before %zu of %u words differ (worst %.4f)", pdiff, maxw, pworst);
                printf("\n");
            }
            (void)lit;
            img_free(src);
        }
    if (!g_have_pre)
        printf("  flareskip vs the kernel before: no kernel before, not compared\n");
}
static void test_auto_k(void)
{
    const uint32_t maxw = wf_hbytes_max() / 4u, W = 642, H = 361;
    std::vector<float> pic = picture(W, H, 5u, false);
    Img src = img_make(W, H, pic);
    for (float &v : pic)
        v = wf_hfloat(wf_hhalf(v));
    const float cap = wf_kbyte(WF_KMAX_DEF);
    CHECK(cap == -2.4f, "byte 116 by default: %g (auto, capped at 2.4)", (double)cap);
    /* the exposure state: by day 2^-6.7 .. 2^-3.1 (k 0.023 .. 0.28, the all20 / all23 logs), 2^-1.5, at night 2^4 */
    const float ies[5] = {exp2f(-6.7f), exp2f(-3.1f), exp2f(-1.5f), exp2f(2.0f), exp2f(4.0f)};
    int same = 0, n = 0;
    for (const float ie : ies)
        for (const float fk : {cap, 0.0f})
        {
            const float k = wf_k_cpu(fk, ie, WF_PRE_EXPOSURE);
            wf_hplan pa, pf;
            const uint32_t hw = wf_hword(1, 2, 2, 0, 2);
            const bool ok = wf_hplan_make(W, H, hw, 0, 2, fk, maxw, &pa) && wf_hplan_make(W, H, hw, 0, 2, k, maxw, &pf);
            CHECK(ok && k > 0.0f, "auto k %g at exposure %g: plans (k %g)", (double)fk, (double)ie, (double)k);
            if (!ok)
                continue;
            const std::vector<uint32_t> ga = gpu_passes(pa, src, pa.L.words, ie), gf = gpu_passes(pf, src, pf.L.words),
                                        c = cpu_passes(pa, pic, pa.L.words, ie);
            const bool eq = ga == gf;
            CHECK(eq, "film_k %g, exposure 2^%.1f: the shader's auto k (%g) gives the words a fixed k of it gives",
                  (double)fk, (double)log2f(ie), (double)k);
            int bad;
            double w;
            compare("auto k", pa, ga, c, &bad, &w);
            CHECK(bad == 0, "film_k %g, exposure 2^%.1f: %d values off the CPU (worst %.3g)", (double)fk, (double)log2f(ie),
                  bad, w);
            same += eq, n++;
        }
    CHECK(wf_k_cpu(cap, exp2f(4.0f), WF_PRE_EXPOSURE) == 2.4f && wf_k_cpu(0.0f, exp2f(4.0f), WF_PRE_EXPOSURE) > 38.0f,
          "night: the cap binds (k 2.4), uncapped 16 x 2.4");
    printf("  auto k (byte 116 -2.4 and 0, exposure 2^-6.7 .. 2^4): %d of %d plans give a fixed k's very words, CPU "
           "mirror within its bound\n",
           same, n);
    img_free(src);
}


/* ---------------------------------------------------------------- 5e: Lab's bloom and halation */
static Pipe g_lab;
static const int LGAUGE_MM[4] = {8, 16, 35, 65};
/* the plan's pass ranges (uints) a pass writes / reads in the buffer */
struct rng_
{
    uint32_t a, b;
};
static bool meets(rng_ x, rng_ y) { return x.a < y.b && y.a < x.b; }
static void pass_ranges(const wf_hpass &q, std::vector<rng_> &wr, std::vector<rng_> &rd)
{
    const uint32_t n = q.dw * q.dh, uw = q.upwh & 0xffffu, uh = q.upwh >> 16;
    wr.clear(), rd.clear();
    if (q.mode == 2u)
    {
        if (q.flags & 8u)
            wr.push_back({q.ta, q.ta + n});
        if (q.flags & 1u)
            wr.push_back({q.tb, q.tb + n});
    }
    else
        wr.push_back({q.dst, q.dst + n});
    if (q.mode == 1u || q.mode == 2u || q.mode == 5u)
        rd.push_back({q.src, q.src + q.sw * q.sh});
    if (q.mode == 3u)
    {
        if (q.flags & 8u)
            rd.push_back({q.ta, q.ta + n});
        if (q.flags & 1u)
            rd.push_back({q.tb, q.tb + n});
    }
    if ((q.mode == 3u || q.mode == 6u || q.mode == 8u) && (q.flags & 4u))
        rd.push_back({q.up, q.up + uw * uh});
}
static void test_lab_numbers(void)
{
    /* 1. film.rs lab_sizes at 1080 rows, 35 mm; the presets' rows */
    const wf_lab_halo_set h = wf_lab_halo_at(2, 1080);
    const float sl = (1.0f + 0.15f * 10.0f) * 1.25f, sg = (6.0f + 0.25f * 90.0f) * 1.25f;
    CHECK(fabsf(sl - 3.125f) < 1e-4f && fabsf(sg - 35.625f) < 1e-4f, "35 mm near / far %.4f %.4f", sl, sg);
    CHECK(fabsf(h.sn / 3.125f - 1.0f) < 0.06f && fabsf(h.sf / 35.625f - 1.0f) < 0.06f,
          "three-box sigmas within 6 %%: %.3f %.3f", h.sn, h.sf);
    CHECK(fabsf(wf_lab_knee() - 1.3313f) < 1e-3f, "the knee %.4f", wf_lab_knee());
    const wf_lab_bloom_set b = wf_lab_bloom_at(2, 1080);
    CHECK(fabsf(b.sig[0] / 11.48f - 1.0f) < 0.06f && b.n == 4 && fabsf(b.amount - 0.80f) < 1e-5f &&
              fabsf(b.ease - 0.07f) < 1e-5f,
          "35 mm bloom sigma0 %.3f (11.48), amount %.3f, ease %.3f", b.sig[0], b.amount, b.ease);
    const float W[4][4] = {{1.0721f, 0.4288f, 0.1715f, 0.0686f}, {0.8013f, 0.1603f, 0.0321f, 0.0064f},
                           {0.7057f, 0.2117f, 0.0635f, 0.0191f}, {0.6976f, 0.1395f, 0.0279f, 0.0056f}};
    const float A[4] = {0.72f, 0.88f, 0.80f, 0.64f};
    const float H[4][4] = {{0.2857f, 0.5143f, 0.29f, 0.00975f}, {0.2909f, 0.5091f, 0.29f, 0.065f},
                           {0.2625f, 0.4375f, 0.29f, 0.00975f}, {0.2333f, 0.4667f, 0.29f, 0.00975f}};
    for (int g = 0; g < 4; g++)
    {
        const wf_lab_bloom_set bb = wf_lab_bloom_at(g, 1080);
        const wf_lab_halo_set hh = wf_lab_halo_at(g, 1080);
        bool ok = fabsf(bb.amount - A[g]) < 1e-4f;
        for (int i = 0; i < 4; i++)
            ok = ok && fabsf(bb.w[i] - W[g][i]) < 1e-4f;
        ok = ok && fabsf(hh.lw - H[g][0]) < 1e-4f && fabsf(hh.gw - H[g][1]) < 1e-4f && fabsf(hh.kg - H[g][2]) < 1e-4f &&
             fabsf(hh.kb - H[g][3]) < 1e-4f && fabsf(hh.curve - 0.70f) < 1e-6f;
        CHECK(ok, "%d mm: weights %.4f %.4f %.4f %.4f amount %.3f, halo lw %.4f gw %.4f kg %.4f kb %.5f", LGAUGE_MM[g],
              bb.w[0], bb.w[1], bb.w[2], bb.w[3], bb.amount, hh.lw, hh.gw, hh.kg, hh.kb);
    }
    /* the 4K table (Fable 2.3): the bloom's levels and passes, the halo's far level */
    const int lv[4][4] = {{2, 3, 4, 4}, {2, 3, 4, 4}, {1, 2, 3, 4}, {1, 2, 3, 4}};
    const uint32_t maxw = wf_hbytes_max() / 4u;
    for (int g = 0; g < 4; g++)
    {
        wf_hplan pb, ph;
        wf_hplan_make(3840, 2160, wf_hword(0, 4), 0, g, 0.30f, maxw, &pb);
        wf_hplan_make(3840, 2160, wf_hword(4, 0), 0, g, 0.30f, maxw, &ph);
        bool ok = pb.lbn == 4 && pb.npass == (g < 2 ? 12u : 13u) && pb.ran == 4u;
        for (int i = 0; i < 4; i++)
            ok = ok && pb.llv[i] == lv[g][i];
        CHECK(ok, "4K %d mm bloom: %u passes, levels %d %d %d %d (%.2f %.2f %.2f %.2f)", LGAUGE_MM[g], pb.npass, pb.llv[0],
              pb.llv[1], pb.llv[2], pb.llv[3], pb.lsig[0], pb.lsig[1], pb.lsig[2], pb.lsig[3]);
        CHECK(ph.ran == 8u && ph.lnear == 0 && ph.lfar == (g == 0 ? 4 : 3) && ph.npass == (g == 0 ? 12u : 10u),
              "4K %d mm halo: %u passes, near %d (%.2f) far %d (%.2f)", LGAUGE_MM[g], ph.npass, ph.lnear, ph.lsn, ph.lfar,
              ph.lsf);
        printf("  4K %2d mm: bloom levels %d %d %d %d sigma %.2f %.2f %.2f %.2f (%u passes); halo near L%d %.2f, far L%d "
               "%.2f (%u passes)\n",
               LGAUGE_MM[g], pb.llv[0], pb.llv[1], pb.llv[2], pb.llv[3], pb.lsig[0], pb.lsig[1], pb.lsig[2], pb.lsig[3],
               pb.npass, ph.lnear, ph.lsn, ph.lfar, ph.lsf, ph.npass);
    }
    /* 2. the words: Lab in one row makes the stage Lab's */
    CHECK(wf_hword(4, 2) == 3u && wf_hword(1, 4) == 1u << 11 && wf_hword(4, 4) == (3u | 1u << 11) &&
              wf_hword(2, 2) == (2u | 2u << 2) && wf_hword(0, 4, 0, 1, 4) == 1u << 11 &&
              wf_hword(1, 4, 3, 2, 1) == (1u << 11 | 3u << 4 | 2u << 6 | 1u << 8) &&
              (wf_hword(4, 3, 2, 0, 2) & 0x7ffu) == (3u | 2u << 4 | 0u << 6 | 2u << 8),
          "the words: %#x %#x %#x", wf_hword(4, 2), wf_hword(1, 4), wf_hword(4, 4));
}
/* FILM3 (THIET-KE-FILM3-1217.md 2): the halation's strength - the word's bits 16..18 (0 = strength 1: the words of
 * before stay), only with a halation; film.rs plan: Wide / Tight h = min(gain x s, 4) x hs, the bloom's part not
 * scaled; Lab's mix x s, its blurs the same */
static void test_hal_strength(void)
{
    bool ok = true;
    for (int ha = 0; ha < 5; ha++)
        for (int bl = 0; bl < 5; bl++)
            for (int st = 0; st < 4; st++)
                ok = ok && wf_hword(ha, bl, st, 1, 3, WF_HSTR_DEF) == wf_hword(ha, bl, st, 1, 3);
    CHECK(ok, "strength 1 leaves every word as it was");
    ok = true;
    for (int i = -1; i <= WF_NHSTR; i++)
    {
        const int c = i < 0 ? 0 : i >= WF_NHSTR ? WF_NHSTR - 1 : i;
        const uint32_t w1 = wf_hword(1, 2, 0, 0, 2, i), w3 = wf_hword(4, 0, 2, 1, 3, i), w0 = wf_hword(0, 3, 1, 0, 2, i),
                       wl = wf_hword(1, 4, 0, 0, 2, i), wr = wf_hword(3, 0, 2, 1, 3, i);
        ok = ok && wf_hstr_idx(w1) == c && wf_hstr_idx(w3) == c && wf_hstr_idx(wr) == c && (w1 & 0xffffu) == wf_hword(1, 2) &&
             (w3 & 0xffffu) == (wf_hword(4, 0, 2, 1, 3) & 0xffffu) && (wr & ~0x70000u) == wf_hword(3, 0, 2, 1, 3) && (w0 >> 16) == 0u && (wl >> 16) == 0u &&
             wf_hword(0, 0, 0, 0, 2, i) == 0u && fabsf(wf_hstr_of(w1) - (float)WF_HSTR_PCT[c] / 100.0f) < 1e-6f;
    }
    CHECK(ok && wf_hstr_idx(0u) == WF_HSTR_DEF && wf_hstr_of(1u) == 1.0f && wf_hstr_idx(1u | 4u << 16) == WF_HSTR_DEF && wf_hstr_idx(1u | 7u << 16) == 4,
          "the strength's bits round trip, only with a halation - Wrap's too, its K_WRAP (Bloom Lab turns Wide off: none)");
    ok = true;
    const float gain1[4] = {3.0f, 1.5f, 4.0f, 2.5f};
    float worst = 0.0f;
    for (int ha = 1; ha <= 2; ha++)
        for (int st = 0; st < 4; st++)
            for (int bl = 0; bl < 4; bl++)
                for (int i = 0; i < WF_NHSTR; i++)
                {
                    const float sv = (float)WF_HSTR_PCT[i] / 100.0f, g = ha == 1 ? gain1[st] : 1.0f;
                    const float r = fminf(g * sv, 4.0f) / fminf(g, 4.0f);
                    float m1[7][9], ms[7][9], mb[7][9], mh1[7][9];
                    wf_hbases(ha, bl, st, ms, sv);
                    wf_hbases(ha, 0, st, mh1, 1.0f);
                    wf_hbases(0, bl, st, mb, sv);
                    wf_hbases(0, bl, st, m1, 1.0f);
                    for (int b = 0; b < 7; b++)
                        for (int k = 0; k < 9; k++)
                        {
                            const float want = r * mh1[b][k] + m1[b][k];
                            const float e = fabsf(ms[b][k] - want) / fmaxf(fabsf(want), 1e-6f);
                            worst = fmaxf(worst, e);
                            ok = ok && e < 1e-5f && mb[b][k] == m1[b][k];
                        }
                }
    CHECK(ok, "Wide / Tight bases at strength s: min(gain s, 4) / min(gain, 4) x the halation's, the bloom's the same "
              "(worst %.2g)", (double)worst);
    ok = true;
    for (int g = 0; g < 4; g++)
        for (int i = 0; i < WF_NHSTR; i++)
        {
            const float sv = (float)WF_HSTR_PCT[i] / 100.0f;
            const wf_lab_halo_set a = wf_lab_halo_at(g, 2160), b = wf_lab_halo_at(g, 2160, sv);
            ok = ok && fabsf(b.lw - a.lw * sv) < 1e-6f && fabsf(b.gw - a.gw * sv) < 1e-6f && b.sn == a.sn &&
                 b.sf == a.sf && b.kg == a.kg && b.kb == a.kb && b.curve == a.curve;
        }
    CHECK(ok, "Lab: the halo's mix x s, its blurs and colours the same");
    /* the plans: the same passes at any strength (a base that was zero stays zero); the word carries it in */
    const uint32_t maxw = wf_hbytes_max() / 4u;
    ok = true;
    for (int ha = 1; ha <= 4; ha++)
        for (int i = 0; i < WF_NHSTR; i++)
        {
            wf_hplan a, b;
            const bool oa = wf_hplan_make(3840, 2160, wf_hword(ha, 2, 2, 1, 2), 1, 2, 0.30f, maxw, &a);
            const bool ob = wf_hplan_make(3840, 2160, wf_hword(ha, 2, 2, 1, 2, i), 1, 2, 0.30f, maxw, &b);
            ok = ok && oa && ob && a.npass == b.npass && a.ran == b.ran;
        }
    CHECK(ok, "Wide, Tight, Wrap, Lab: the same passes at every strength");
    printf("  FILM3 halation strength: 7 steps, words of before unchanged, Wide / Tight / Lab scaled as film.rs\n");
}
/* 3. every Lab plan: room, ran bits, regions */
static void test_lab_plans(void)
{
    const uint32_t maxw = wf_hbytes_max() / 4u;
    const uint32_t sizes[5][2] = {{3840, 2160}, {2560, 1440}, {1920, 1080}, {1280, 720}, {322, 182}};
    int n = 0, most = 0;
    std::vector<rng_> wr, rd, w2, r2;
    for (const auto &sz : sizes)
        for (int g = 0; g < 4; g++)
            for (int ha : {0, 4})
                for (int bl : {0, 4})
                    for (int st = 0; st < 4; st++)
                        for (int stock : {0, 3})
                        {
                            if (ha == 0 && bl == 0)
                                continue;
                            wf_hplan pl, pb, pnb, pst;
                            const bool ok = wf_hplan_make(sz[0], sz[1], wf_hword(ha, bl, st), stock, g, 0.30f, maxw, &pl);
                            wf_hplan_make(sz[0], sz[1], wf_hword(0, 0, st), stock, g, 0.30f, maxw, &pst); /* the streak alone */
                            wf_hplan_make(sz[0], sz[1], wf_hword(0, bl), stock, g, 0.30f, maxw, &pb);
                            wf_hplan_make(sz[0], sz[1], wf_hword(ha, bl), stock, g, 0.30f, maxw, &pnb);
                            const uint32_t want = (bl ? 4u : 0u) | (ha ? 8u : 0u);
                            const wf_hlayout &L = pl.L;
                            bool reg = true;
                            const uint32_t nbloom = bl ? pb.npass : 0u, nlab = pnb.npass;
                            const rng_ l0 = {L.off[0], L.off[0] + L.w[0] * L.h[0]}, l1 = {L.off[1], L.off[1] + L.w[1] * L.h[1]};
                            for (uint32_t k = 0; k < pl.npass; k++)
                            {
                                pass_ranges(pl.p[k], wr, rd);
                                for (const rng_ &w : wr)
                                {
                                    reg = reg && w.b <= L.words;
                                    for (const rng_ &r : rd)
                                        if (meets(w, r) && !((pl.p[k].mode == 3u || pl.p[k].mode == 6u) &&
                                                             r.a == pl.p[k].src && w.a == pl.p[k].dst && w.a == r.a &&
                                                             !(pl.p[k].flags & 4u && r.a == pl.p[k].up)))
                                            reg = false;
                                    if (k >= nbloom && (bl != 0) && meets(w, l1))
                                        reg = false; /* the glow is not written after the bloom's last pass */
                                    if (k >= nlab && ha != 0 && meets(w, l0))
                                        reg = false; /* nor the halo after the halation's */
                                }
                                for (const rng_ &r : rd)
                                    reg = reg && r.b <= L.words;
                            }
                            CHECK(ok && pl.npass <= WF_HMAXPASS && (pl.ran & 13u) == want &&
                                      (pl.ran & 2u) == (st != 0 ? pst.ran & 2u : 0u) && reg,
                                  "%ux%u %d mm halation %d bloom %d streak %d stock %d: %u passes, ran %u, regions %s",
                                  sz[0], sz[1], LGAUGE_MM[g], ha, bl, st, stock, pl.npass, pl.ran, reg ? "ok" : "BAD");
                            /* the B&W flag on the picture passes only with stock 3 */
                            for (uint32_t k = 0; k < pl.npass; k++)
                                if (pl.p[k].mode == 7u || pl.p[k].mode == 8u)
                                    CHECK(((pl.p[k].flags & 64u) != 0u) == (stock == 3), "B&W flag");
                            most = (int)pl.npass > most ? (int)pl.npass : most;
                            n++;
                        }
    printf("  Lab plans: %d (5 sizes x 4 gauges x halation / bloom / both x streak x colour / B&W), at most %d passes\n", n,
           most);
}
/* GPU vs CPU over the Lab regions: L1 (the glow), L0 (the halo), A (the streak) */
static void compare_lab(const wf_hplan &pl, const std::vector<uint32_t> &g, const std::vector<uint32_t> &c, int *bad_out,
                        double *worst_out)
{
    const wf_hlayout &L = pl.L;
    int bad = 0;
    double worst = 0.0;
    struct reg_
    {
        bool on;
        uint32_t off, n;
    } regs[3] = {{(pl.ran & 4u) != 0u, L.off[1], L.w[1] * L.h[1]},
                 {(pl.ran & 8u) != 0u, L.off[0], L.w[0] * L.h[0]},
                 {(pl.ran & 2u) != 0u, L.ta, L.w[0] * L.h[0]}};
    for (const reg_ &r : regs)
        for (uint32_t j = 0; r.on && j < r.n; j++)
        {
            float a[3], b[3];
            wf_hunpack_cpu(g[r.off + j], a);
            wf_hunpack_cpu(c[r.off + j], b);
            for (int k = 0; k < 3; k++)
            {
                const double d = fabs((double)a[k] - b[k]) / (fabs((double)b[k]) + 1e-4);
                worst = d > worst ? d : worst;
                if (d > 0.06 && bad < 4 && getenv("WF_HAL_DEBUG"))
                    printf("    lab: region %u texel %u ch %d: GPU %.6g CPU %.6g\n", r.off, j, k, a[k], b[k]);
                bad += d > 0.06;
            }
        }
    *bad_out = bad, *worst_out = worst;
}
/* the composite on the GPU at items (x, y, W, H, Ld, word) */
static std::vector<float> gpu_lab(const std::vector<uint32_t> &h, const std::vector<uint32_t> &it)
{
    const uint32_t n = (uint32_t)(it.size() / 8u);
    Buf bh = buf_make(h.size() * 4u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        bi = buf_make(it.size() * 4u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        bo = buf_make((size_t)n * 16u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memcpy(bh.p, h.data(), h.size() * 4u);
    memcpy(bi.p, it.data(), it.size() * 4u);
    pipe_run(g_lab, {&bh, &bi, &bo}, (n + 63u) / 64u, 1, n);
    std::vector<float> o((size_t)n * 4u);
    memcpy(o.data(), bo.p, o.size() * 4u);
    buf_free(bh), buf_free(bi), buf_free(bo);
    return o;
}
static uint32_t fbits(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
/* 5 + 8: the passes GPU vs CPU, and the composite at random pixels */
static void test_lab_passes(void)
{
    const uint32_t maxw = wf_hbytes_max() / 4u;
    const uint32_t sizes[3][2] = {{642, 361}, {1283, 721}, {1920, 1080}};
    for (int s = 0; s < 3; s++)
    {
        const uint32_t W = sizes[s][0], H = sizes[s][1];
        std::vector<float> pic = picture(W, H, 21u + (uint32_t)s, false);
        Img src = img_make(W, H, pic);
        for (float &v : pic)
            v = wf_hfloat(wf_hhalf(v));
        int nrun = 0, nbad = 0, cbad = 0;
        double worst = 0.0, cworst = 0.0;
        for (int g = 0; g < 4; g++)
            for (int which = 0; which < 4; which++) /* bloom, halo, both, both + streak Long */
                for (int stock : {0, 3})
                {
                    if (s == 2 && (g != 2 || stock != 0))
                        continue;
                    const int ha = which == 0 ? 0 : 4, bl = which == 1 ? 0 : 4, st = which == 3 ? 3 : 0;
                    wf_hplan pl;
                    if (!wf_hplan_make(W, H, wf_hword(ha, bl, st), stock, g, 0.30f, maxw, &pl))
                    {
                        CHECK(false, "%ux%u Lab %d: no plan", W, H, which);
                        continue;
                    }
                    const std::vector<uint32_t> gp = gpu_passes(pl, src, pl.L.words), cp = cpu_passes(pl, pic, pl.L.words);
                    int bad;
                    double w;
                    compare_lab(pl, gp, cp, &bad, &w);
                    CHECK(bad == 0, "%ux%u %d mm %s stock %d: %d values off the CPU (worst %.3g)", W, H, LGAUGE_MM[g],
                          which == 0 ? "bloom" : which == 1 ? "halo" : which == 2 ? "both" : "both + streak", stock, bad, w);
                    nrun++, nbad += bad, worst = w > worst ? w : worst;
                    /* the composite: 512 random pixels and the corners, light 0.01 .. 8 */
                    const uint32_t word = (pl.ran & 12u) << 10 | (uint32_t)lroundf(pl.lease * 1000.0f) << 16;
                    std::mt19937 rng(91u + (uint32_t)nrun);
                    std::uniform_real_distribution<float> U(0.0f, 1.0f);
                    std::vector<uint32_t> it;
                    for (int k = 0; k < 512; k++)
                    {
                        const uint32_t x = k < 4 ? ((k & 1) ? W - 1u : 0u) : rng() % W, y = k < 4 ? ((k & 2) ? H - 1u : 0u) : rng() % H;
                        const float Ld[3] = {0.01f * powf(800.0f, U(rng)), 0.01f * powf(800.0f, U(rng)), 0.01f * powf(800.0f, U(rng))};
                        it.insert(it.end(), {x, y, W, H, fbits(Ld[0]), fbits(Ld[1]), fbits(Ld[2]), word});
                    }
                    const std::vector<float> o = gpu_lab(gp, it);
                    for (size_t k = 0; k < it.size() / 8u; k++)
                    {
                        float Ld[3], want[3];
                        memcpy(Ld, &it[8 * k + 4], 12);
                        wf_hlab_cpu(gp.data(), W, H, it[8 * k], it[8 * k + 1], word, Ld, want);
                        for (int q = 0; q < 3; q++)
                        {
                            const double d = fabs((double)wf_to_code(o[4 * k + q]) - wf_to_code(want[q]));
                            cworst = d > cworst ? d : cworst;
                            cbad += d > 0.5;
                        }
                    }
                }
        CHECK(cbad == 0, "%ux%u: the composite GPU vs CPU, %d channels over half a code (worst %.3g)", W, H, cbad, cworst);
        printf("  Lab %ux%u: %d plans, GPU vs CPU worst %.3g relative, %d over 6 %%; the composite within %.3g code\n", W, H,
               nrun, worst, nbad, cworst);
        img_free(src);
    }
}
static std::vector<float> flat_pic(uint32_t W, uint32_t H, float r, float g, float b)
{
    std::vector<float> p((size_t)W * H * 4u);
    for (size_t i = 0; i < (size_t)W * H; i++)
        p[i * 4] = r, p[i * 4 + 1] = g, p[i * 4 + 2] = b, p[i * 4 + 3] = 1.0f;
    return p;
}
/* 6, 7, 8, 9: flat fields, one lamp, the glow composite's shape, the streak after Lab */
static void test_lab_fields(void)
{
    const uint32_t maxw = wf_hbytes_max() / 4u, W = 1283, H = 721;
    const float k = 0.30f;
    {
        /* light 0.5 everywhere: nothing over the knee, no layer, the composite gives the light back */
        Img src = img_make(W, H, flat_pic(W, H, 0.5f / k, 0.5f / k, 0.5f / k));
        wf_hplan pl;
        wf_hplan_make(W, H, wf_hword(4, 4), 0, 2, k, maxw, &pl);
        const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
        double mx = 0.0;
        for (uint32_t j = 0; j < pl.L.w[0] * pl.L.h[0] + pl.L.w[1] * pl.L.h[1]; j++)
        {
            float c[3];
            wf_hunpack_cpu(g[j], c);
            mx = fmax(mx, fmax(c[0], fmax(c[1], c[2])));
        }
        const float Ld[3] = {0.5f, 0.5f, 0.5f};
        float o[3];
        wf_hlab_cpu(g.data(), W, H, 100, 100, 0x3000u | 70u << 16, Ld, o);
        CHECK(mx == 0.0 && o[0] == 0.5f && o[1] == 0.5f && o[2] == 0.5f, "light 0.5: levels max %g, composite %g %g %g", mx,
              o[0], o[1], o[2]);
        img_free(src);
    }
    {
        /* light 4 everywhere, 35 mm: the drive near 1; level 1 = 0.80 x it at every texel (the edge held); level 0 =
         * 0.70 x (1, 0.29, 0.00975); the composite white */
        Img src = img_make(W, H, flat_pic(W, H, 4.0f / k, 4.0f / k, 4.0f / k));
        wf_hplan pl;
        wf_hplan_make(W, H, wf_hword(4, 4), 0, 2, k, maxw, &pl);
        const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
        const float dr = wf_to_code(4.0f) / 255.0f;
        double e1 = 0.0, e0 = 0.0;
        for (uint32_t j = 0; j < pl.L.w[1] * pl.L.h[1]; j++)
        {
            float c[3];
            wf_hunpack_cpu(g[pl.L.off[1] + j], c);
            for (int q = 0; q < 3; q++)
                e1 = fmax(e1, fabs(c[q] / (0.80 * dr) - 1.0));
        }
        const float want0[3] = {0.70f, 0.70f * 0.29f, 0.70f * 0.00975f};
        for (uint32_t j = 0; j < pl.L.w[0] * pl.L.h[0]; j++)
        {
            float c[3];
            wf_hunpack_cpu(g[pl.L.off[0] + j], c);
            for (int q = 0; q < 3; q++)
                e0 = fmax(e0, fabs(c[q] / want0[q] - 1.0) * (q == 2 ? 0.66 : 1.0)); /* B: 5 bits, 3 % */
        }
        const float Ld[3] = {4.0f, 4.0f, 4.0f};
        float o[3];
        wf_hlab_cpu(g.data(), W, H, 0, 0, 0x3000u | 70u << 16, Ld, o);
        CHECK(e1 < 0.02 && e0 < 0.02 && wf_to_code(o[0]) >= 254.7f, "light 4, 35 mm: level 1 off %.2f %%, level 0 off %.2f %%",
              100.0 * e1, 100.0 * e0);
        printf("  flat light 4, 35 mm: glow 0.80 x %.4f everywhere within %.2f %%, halo 0.70 x (1, 0.29, 0.00975) within "
               "%.2f %%\n",
               dr, 100.0 * e1, 100.0 * e0);
        img_free(src);
    }
    {
        /* one lamp, 16 x 16 px of light 8 on black, 1920x1080, 35 mm: the glow's sum, the halo's colour and sum */
        const uint32_t w = 1920, h = 1080;
        std::vector<float> pic = flat_pic(w, h, 0.0f, 0.0f, 0.0f);
        for (uint32_t y = h / 2 - 8; y < h / 2 + 8; y++)
            for (uint32_t x = w / 2 - 8; x < w / 2 + 8; x++)
                for (int q = 0; q < 3; q++)
                    pic[((size_t)y * w + x) * 4u + (size_t)q] = 8.0f / k;
        Img src = img_make(w, h, pic);
        wf_hplan pl;
        wf_hplan_make(w, h, wf_hword(4, 4), 0, 2, k, maxw, &pl);
        const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
        /* the drive's and the layer's sums from the CPU's passes up to them */
        std::vector<uint32_t> c(pl.L.words, 0xffffffffu);
        double drive1 = 0.0, layer = 0.0;
        for (uint32_t q = 0; q < pl.npass; q++)
        {
            wf_hpass_cpu(pl.p[q], pic.data(), c.data(), 0.0f);
            if (pl.p[q].mode == 1u && pl.p[q].dst == pl.L.off[1] && drive1 == 0.0)
                for (uint32_t j = 0; j < pl.L.w[1] * pl.L.h[1]; j++)
                {
                    float t[3];
                    wf_hunpack_cpu(c[pl.L.off[1] + j], t);
                    drive1 += t[0];
                }
            if (pl.p[q].mode == 8u)
                for (uint32_t j = 0; j < pl.L.w[0] * pl.L.h[0]; j++)
                {
                    float t[3];
                    wf_hunpack_cpu(c[pl.L.off[0] + j], t);
                    layer += t[0];
                }
        }
        double glow = 0.0, hr = 0.0, eg = 0.0, eb = 0.0;
        for (uint32_t j = 0; j < pl.L.w[1] * pl.L.h[1]; j++)
        {
            float t[3];
            wf_hunpack_cpu(g[pl.L.off[1] + j], t);
            glow += t[0];
        }
        for (uint32_t j = 0; j < pl.L.w[0] * pl.L.h[0]; j++)
        {
            float t[3];
            wf_hunpack_cpu(g[pl.L.off[0] + j], t);
            hr += t[0];
            if (t[0] > 0.02f)
                eg = fmax(eg, fabs(t[1] / t[0] / 0.29 - 1.0)), eb = fmax(eb, fabs(t[2] / t[0] / 0.00975 - 1.0));
        }
        const double gs = glow / (0.80 * drive1), hs = hr / (0.70 * layer);
        CHECK(fabs(gs - 1.0) < 0.03 && fabs(hs - 1.0) < 0.03 && eg < 0.05 && eb < 0.05,
              "one lamp: glow sum %.4f x 0.80 x the drive's, halo sum %.4f x 0.70 x the layer's, colour off G %.2f %% B "
              "%.2f %%",
              gs, hs, 100.0 * eg, 100.0 * eb);
        printf("  one lamp (1080p, 35 mm): glow sum %.4f of 0.80 x the drive's, halo sum %.4f of 0.70 x the layer's, its "
               "colour within %.2f / %.2f %%\n",
               gs, hs, 100.0 * eg, 100.0 * eb);
        img_free(src);
    }
    {
        /* 8: the glow composite: continuous at 2a = hd, rising in a, never over 255; bits off: the light back */
        double jump = 0.0;
        bool rise = true, cap = true;
        for (float v = 0.0f; v <= 255.0f; v += 5.0f)
        {
            const float hd = 255.0f - v;
            if (hd > 0.0f)
                jump = fmax(jump, fabs(wf_lab_glow_cpu(v, hd * 0.5f + 1e-4f) - wf_lab_glow_cpu(v, hd * 0.5f - 1e-4f)));
            float last = v;
            for (float a = 0.0f; a < 600.0f; a += 0.5f)
            {
                const float o = wf_lab_glow_cpu(v, a);
                rise = rise && o >= last - 1e-4f;
                cap = cap && o <= 255.0f;
                last = o;
            }
        }
        const float Ld[3] = {0.3f, 2.0f, 9.0f};
        float o[3];
        std::vector<uint32_t> z(wf_hlayout_at(640, 360).words, 0u);
        wf_hlab_cpu(z.data(), 640, 360, 5, 5, 70u << 16, Ld, o);
        CHECK(jump < 1e-3 && rise && cap && o[0] == Ld[0] && o[1] == Ld[1] && o[2] == Ld[2],
              "the glow composite: jump %.2g at the knee, rising %d, at most white %d, bits off the light back", jump, rise,
              cap);
    }
    {
        /* 9: the streak after Lab at 4K - its level 0 the streak alone's, the glow and the halo the no-streak run's, bit
         * for bit */
        const uint32_t w = 3840, h = 2160;
        const std::vector<float> pic = picture(w, h, 31u, false);
        Img src = img_make(w, h, pic);
        wf_hplan pa, ps, pn;
        wf_hplan_make(w, h, wf_hword(4, 4, 3, 1, 2), 0, 2, k, maxw, &pa);
        wf_hplan_make(w, h, wf_hword(0, 0, 3, 1, 2), 0, 2, k, maxw, &ps);
        wf_hplan_make(w, h, wf_hword(4, 4), 0, 2, k, maxw, &pn);
        const std::vector<uint32_t> ga = gpu_passes(pa, src, pa.L.words), gs = gpu_passes(ps, src, ps.L.words),
                                    gn = gpu_passes(pn, src, pn.L.words);
        const wf_hlayout &L = pa.L;
        const bool st = std::equal(ga.begin() + L.ta, ga.begin() + L.ta + L.w[0] * L.h[0], gs.begin() + L.ta);
        const bool lv = std::equal(ga.begin(), ga.begin() + L.off[2], gn.begin());
        CHECK(pa.npass <= WF_HMAXPASS && (pa.ran & 14u) == 14u && st && lv,
              "4K Lab both + streak Long: %u passes, streak level 0 as alone %d, levels 0 and 1 as without it %d", pa.npass, st,
              lv);
        printf("  4K Lab both + streak Long: %u passes; the streak's level 0 = alone, the glow and halo = no streak: %s\n",
               pa.npass, st && lv ? "bit for bit" : "DIFFER");
        img_free(src);
    }
}
/* ---------------------------------------------------------------- Wrap on int-1218: no bit used twice */
/* W2 (notes-2/COST-WRAP-EV-1219.md): the mask is 0 for every light whose brightest channel is under 0.89 (the shader's
 * wf_wrap_own skips its maths there), and not 0 a little above the brightest */
static void test_wrap_own_zero(void)
{
    int bad = 0, n = 0;
    for (int a = 0; a <= 89; a++)
        for (int b = 0; b <= 89; b += 4)
            for (int c = 0; c <= 89; c += 4)
            {
                const float s = 0.89f / 89.0f;
                const float L[3][3] = {{a * s, b * s, c * s}, {b * s, a * s, c * s}, {c * s, b * s, a * s}};
                for (const auto &l : L)
                {
                    float q[3] = {l[0] < 0.89f ? l[0] : 0.8899999f, l[1] < 0.89f ? l[1] : 0.8899999f,
                                  l[2] < 0.89f ? l[2] : 0.8899999f};
                    n++;
                    if (wf_wrap_a_cpu(wf_wrap_mean_cpu(q)) != 0.0f)
                        bad++;
                }
            }
    CHECK(bad == 0, "W2: Wrap's mask 0 under light 0.89 (%d of %d not)", bad, n);
    const float w[3] = {1.0f, 1.0f, 1.0f};
    CHECK(wf_wrap_a_cpu(wf_wrap_mean_cpu(w)) > 0.0f, "W2: white still has a mask");
}
static void test_wrap_bits(void)
{
    /* the setting word: Wrap's bit 20 is no other field's (0..11 the rows, 12..15 FILM3's mist, 16..18 the halation's
     * strength - Wrap's K_WRAP too -, 19 the flare); nothing above 20 */
    bool ok = true;
    for (int ha = 0; ha <= 4; ha++)
        for (int bl = 0; bl <= 4; bl++)
            for (int sk = 0; sk <= 4; sk++)
                for (int hs = 0; hs < WF_NHSTR; hs++)
                    for (int mi = 0; mi < WF_NMIST; mi++)
                    {
                        const uint32_t w = wf_hword(ha, bl, sk, 1, 2, hs, mi);
                        const bool wrap = (w >> 20 & 1u) != 0u, halo = (w & 3u) != 0u || wrap;
                        ok = ok && wrap == (ha == 3 && bl != 4) && (!wrap || (w & 3u) == 0u) && wf_mist_of(w) == mi &&
                             ((w >> 19 & 1u) != 0u) == (sk == 4) && wf_hstr_idx(w) == (halo ? hs : WF_HSTR_DEF) &&
                             (w >> 21) == 0u && (wrap ? wf_hhal_of(w) == 3 : wf_hhal_of(w) != 3);
                    }
    CHECK(ok, "the setting word: Wrap bit 20 only for Wrap without Bloom Lab, the mist / strength / flare kept, no bit "
              "past 20");
    /* the grain word: Wrap's 7, 15, 16..23 never with Lab's 12, 13, 16..23 (one plan: both never), never the grain's
     * (wf_gword), the halation's 8, 9 or FILM3's mist 14, 24..31; Wrap's strength = the Halation strength x 32 */
    uint32_t gm = 0u;
    for (int lv = 0; lv <= WF_GROW_MAX; lv++)
        for (int st = 0; st < 4; st++)
            for (int g = 0; g < 4; g++)
                gm |= wf_gword(lv, st, st == 3, g);
    const uint32_t maxw = wf_hbytes_max() / 4u;
    int wraps = 0;
    ok = (gm & 0x0000ff80u & ~0x0c00u) == 0u; /* wf_gword: 0..6 and 10..11 */
    for (const uint32_t W : {3840u, 1920u})
        for (int ha = 0; ha <= 4; ha++)
            for (int bl = 0; bl <= 4; bl++)
                for (int sk : {0, 2, 4})
                    for (int mi : {0, 8})
                        for (int hs = 0; hs < WF_NHSTR; hs++)
                        {
                            const uint32_t w = wf_hword(ha, bl, sk, 0, 2, hs, mi);
                            wf_hplan pl;
                            wf_hplan_make(W, W * 9u / 16u, w, 0, 2, 0.30f, maxw, &pl);
                            const uint32_t lab = wf_hlab_word(pl),
                                           wr = wf_hwrap_word(pl, (uint32_t)(32.0f * wf_hstr_of(w) + 0.5f));
                            wraps += wr != 0u;
                            ok = ok && !(lab && wr) && (wr & ~0x00ff8080u) == 0u && (wr & (gm | 0x300u | 0xff004000u)) == 0u &&
                                 (lab & (gm | 0x300u | 0xff004000u)) == 0u && (wr == 0u) == !(pl.ran & 64u) &&
                                 (wr == 0u || (wr >> 16 & 255u) == (uint32_t)(0.32f * (float)WF_HSTR_PCT[hs] + 0.5f)) &&
                                 (!(pl.ran & 64u) || (pl.ran & 12u) == 0u);
                        }
    CHECK(ok && wraps > 0, "the grain word: Wrap's 7 / 15 / 16..23 never with Lab's, the grain's, the halation's or the "
                           "mist's; strength = Halation strength x 32 (%d Wrap plans)", wraps);
    printf("  Wrap on int-1218: setting word bit 20 apart from the mist / strength / flare; grain word apart (%d plans)\n",
           wraps);
}
/* ---------------------------------------------------------------- FILM3: the mist filter (THIET-KE-FILM3-1217.md 3) */
/* the mist's writes all in [L.tb, its end), its reads too (the source picture aside) */
static bool mist_regions(const wf_hplan &pl, uint32_t from)
{
    const wf_mlayout M = wf_mlayout_at(pl.L);
    std::vector<rng_> wr, rd;
    bool ok = true;
    for (uint32_t k = from; k < pl.npass; k++)
    {
        pass_ranges(pl.p[k], wr, rd);
        for (const rng_ &w : wr)
            ok = ok && w.a >= pl.L.tb && w.b <= M.end;
        for (const rng_ &r : rd)
            ok = ok && r.a >= pl.L.tb && r.b <= M.end;
        if (pl.p[k].mode == 2u || pl.p[k].mode == 3u)
            ok = ok && ((pl.p[k].flags & 32u) != 0u || (pl.p[k].mode == 3u && (pl.p[k].flags & 9u) == 0u));
    }
    return ok;
}
static void test_mist(void)
{
    const uint32_t maxw = wf_hbytes_max() / 4u;
    /* the setting word's bits 12..15, alone and with the rest; the grain word's bits 14, 24..31 never wf_gword's */
    for (int m = 0; m < WF_NMIST; m++)
    {
        CHECK(wf_mist_of(wf_hword(0, 0, 0, 0, WF_SSTR_DEF, WF_HSTR_DEF, m)) == m &&
                  wf_mist_of(wf_hword(4, 4, 3, 2, 4, 6, m)) == m && wf_mist_of(wf_hword(3, 0, 3, 2, 4, 6, m)) == m && (wf_hword(1, 2, 3, 1, 1, 5, m) & ~0xf000u) ==
                                                                        wf_hword(1, 2, 3, 1, 1, 5),
              "wf_hword mist %d: bits 12..15, the rest as without", m);
        CHECK((wf_hword(0, 0, 0, 0, WF_SSTR_DEF, WF_HSTR_DEF, m) == 0u) == (m == 0), "mist %d alone: a word (%s)", m,
              m ? "not 0" : "0");
    }
    CHECK(wf_mist_of(wf_hword(0, 0, 0, 0, WF_SSTR_DEF, WF_HSTR_DEF, 12)) == WF_NMIST - 1 && wf_mist_of(0xe000u) == 0,
          "wf_hword clamps the mist to 8; a word with 14 there reads OFF");
    for (int lv = 0; lv <= WF_GROW_MAX; lv++)
        for (int st = 0; st < 4; st++)
            for (int g = 0; g < 4; g++)
                for (int hl = 0; hl < WF_NGHL; hl++) /* film_grain_highlights: bit 7 only, never the mist's */
                    CHECK((wf_gword(lv, st, st == 3, g, hl) & 0xff00c000u) == 0u, "wf_gword(%d, %d, %d, %d): no mist bits", lv,
                          st, g, hl);
    /* the plans: the levels and sigmas of the design at three sizes, 11 passes at 4K, the regions */
    const struct
    {
        uint32_t w, h;
        int lv[3];
    } SZ[3] = {{3840, 2160, {1, 3, 4}}, {2560, 1440, {1, 3, 4}}, {1920, 1080, {1, 2, 4}}};
    for (const auto &z : SZ)
        for (int m = 1; m < WF_NMIST; m++)
        {
            wf_hplan pl;
            const bool ok = wf_hplan_make(z.w, z.h, wf_hword(0, 0, 0, 0, WF_SSTR_DEF, WF_HSTR_DEF, m), 0, 2, 0.30f, maxw, &pl);
            const float s = (float)z.w / 5184.0f;
            bool lv = pl.mn == 3;
            for (int i = 0; i < 3 && lv; i++)
                lv = pl.mlv[i] == z.lv[i] &&
                     fabsf(pl.msig[i] - fminf(WF_MIST_SIGMA[i] * s / (float)(4u << z.lv[i]), z.lv[i] == 4 ? 6.0f : 3.0f)) < 1e-4f;
            CHECK(ok && pl.ran == 16u && lv && mist_regions(pl, 0) && pl.p[0].mode == 9u &&
                      ((pl.p[0].flags & 128u) != 0u) == (m > 4) && (z.w != 3840 || pl.npass == 11u),
                  "%ux%u mist %d alone: %u passes, ran %u, levels %d %d %d sigmas %.2f %.2f %.2f", z.w, z.h, m, pl.npass,
                  pl.ran, pl.mlv[0], pl.mlv[1], pl.mlv[2], (double)pl.msig[0], (double)pl.msig[1], (double)pl.msig[2]);
            if (m == 4)
                printf("  mist at %ux%u: %u passes, levels %d %d %d, sigmas %.2f %.2f %.2f texels\n", z.w, z.h, pl.npass,
                       pl.mlv[0], pl.mlv[1], pl.mlv[2], (double)pl.msig[0], (double)pl.msig[1], (double)pl.msig[2]);
        }
    /* with everything else: Lab + Lab + the streak LONG + the mist fits; the others' passes are those without it */
    int most = 0;
    for (const auto &z : SZ)
        for (int ha : {0, 1, 2, 3, 4}) /* the PC's numbers: 3 Wrap, 4 Lab */
            for (int bl : {0, 2, 4})
                for (int st : {0, 3})
                {
                    wf_hplan pa, pb;
                    wf_hplan_make(z.w, z.h, wf_hword(ha, bl, st, 0, WF_SSTR_DEF, WF_HSTR_DEF, 8), 3, 2, 0.30f, maxw, &pa);
                    const bool nb = wf_hplan_make(z.w, z.h, wf_hword(ha, bl, st), 3, 2, 0.30f, maxw, &pb);
                    const uint32_t n0 = nb ? pb.npass : 0u;
                    bool same = pa.npass >= n0 && (pa.ran & 15u) == (pb.ran & 15u);
                    for (uint32_t k = 0; k < n0 && same; k++)
                        same = !memcmp(&pa.p[k], &pb.p[k], sizeof(wf_hpass));
                    CHECK(pa.npass <= WF_HMAXPASS && (pa.ran & 16u) && same && mist_regions(pa, n0),
                          "%ux%u halation %d bloom %d streak %d + mist BLACK 1: %u passes (%u without), ran %u", z.w, z.h, ha,
                          bl, st, pa.npass, n0, pa.ran);
                    most = (int)pa.npass > most ? (int)pa.npass : most;
                }
    printf("  mist with everything: at most %d passes (WF_HMAXPASS %u)\n", most, WF_HMAXPASS);
    /* a tiny output: the room is there or the mist says no, never a write past the buffer */
    {
        wf_hplan pl;
        wf_hplan_make(9, 7, wf_hword(0, 0, 0, 0, WF_SSTR_DEF, WF_HSTR_DEF, 4), 0, 2, 0.30f, maxw, &pl);
        CHECK(!(pl.ran & 16u) || mist_regions(pl, 0), "9x7: the mist inside its room or not made");
    }
    /* GPU (lavapipe) vs the CPU mirror, White and Black, on the lamps picture: the summed level 1; nothing below L.tb */
    {
        const uint32_t W = 1283, H = 721;
        const std::vector<float> pic = picture(W, H, 7u, false);
        Img src = img_make(W, H, pic);
        for (int m : {4, 8, 1})
        {
            wf_hplan pl;
            wf_hplan_make(W, H, wf_hword(2, 2, 2, 0, WF_SSTR_DEF, WF_HSTR_DEF, m), 0, 2, 0.30f, maxw, &pl);
            const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words), c = cpu_passes(pl, pic, pl.L.words);
            const wf_mlayout M = wf_mlayout_at(pl.L);
            const uint32_t n1 = pl.L.w[1] * pl.L.h[1];
            int bad = 0;
            double worst = 0.0;
            for (uint32_t j = 0; j < n1; j++)
            {
                float a[3], b[3];
                wf_hunpack_cpu(g[M.off[1] + j], a);
                wf_hunpack_cpu(c[M.off[1] + j], b);
                for (int k = 0; k < 3; k++)
                {
                    const double d = fabs((double)a[k] - b[k]) / (fabs((double)b[k]) + 1e-4);
                    worst = d > worst ? d : worst;
                    bad += d > 0.06;
                }
            }
            CHECK((pl.ran & 17u) == 17u && bad == 0, "mist %d GPU vs CPU: level 1 %d texels off, worst %.4f", m, bad, worst);
            /* the halo and the streak are the same with the mist as without (levels, temp A) */
            wf_hplan p0;
            wf_hplan_make(W, H, wf_hword(2, 2, 2), 0, 2, 0.30f, maxw, &p0);
            const std::vector<uint32_t> c0 = cpu_passes(p0, pic, p0.L.words);
            CHECK(!memcmp(c.data(), c0.data(), (size_t)pl.L.tb * 4u), "mist %d: levels 0..4 and temp A untouched", m);
            printf("  mist %d GPU vs CPU: level 1 (%ux%u) worst %.4f\n", m, pl.L.w[1], pl.L.h[1], worst);
        }
        img_free(src);
    }
    /* a flat picture stays as it is (all eight picks), at the middle, through the composite's mirror */
    for (float grey : {0.18f, 1.0f, 4.0f})
    {
        const uint32_t W = 1283, H = 721;
        const float k = 1.0f;
        std::vector<float> pic((size_t)W * H * 4u);
        for (size_t j = 0; j < (size_t)W * H; j++)
            pic[j * 4] = grey, pic[j * 4 + 1] = grey * 0.9f, pic[j * 4 + 2] = grey * 1.1f, pic[j * 4 + 3] = 1.0f;
        Img src = img_make(W, H, pic);
        double worst = 0.0;
        for (int m = 1; m < WF_NMIST; m++)
        {
            wf_hplan pl;
            wf_hplan_make(W, H, wf_hword(0, 0, 0, 0, WF_SSTR_DEF, WF_HSTR_DEF, m), 0, 2, k, maxw, &pl);
            const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
            const uint32_t word = 0x4000u | (uint32_t)(wf_mist_k(m) * 100.0f + 0.5f) << 24 | (m > 4 ? 0x80000000u : 0u);
            const float L[3] = {grey * k, grey * 0.9f * k, grey * 1.1f * k};
            float o[3];
            wf_hmist_cpu(g.data(), W, H, W / 2, H / 2, word, L, o);
            double e = 0.0;
            for (int c = 0; c < 3; c++)
                e = fmax(e, fabs((double)o[c] - L[c]) / L[c]);
            worst = e > worst ? e : worst;
            CHECK(e < 0.01, "flat %.2f mist %d: out %.4f %.4f %.4f, in %.4f %.4f %.4f", (double)grey, m, o[0], o[1], o[2], L[0],
                  L[1], L[2]);
        }
        printf("  mist on flat %.2f: all eight picks within %.3f %%\n", (double)grey, 100.0 * worst);
        img_free(src);
    }
    /* one bright dot on black: both lift the black near it; K's order 1:8 < 1:4 < 1:2 < 1 in each */
    {
        const uint32_t W = 640, H = 360;
        std::vector<float> pic((size_t)W * H * 4u, 0.0f);
        for (uint32_t y = H / 2 - 2; y < H / 2 + 2; y++)
            for (uint32_t x = W / 2 - 2; x < W / 2 + 2; x++)
                for (int c = 0; c < 3; c++)
                    pic[((size_t)y * W + x) * 4 + c] = 200.0f;
        float lift[WF_NMIST] = {};
        for (int m = 1; m < WF_NMIST; m++)
        {
            wf_hplan pl;
            wf_hplan_make(W, H, wf_hword(0, 0, 0, 0, WF_SSTR_DEF, WF_HSTR_DEF, m), 0, 2, 1.0f, maxw, &pl);
            const std::vector<uint32_t> c = cpu_passes(pl, pic, pl.L.words);
            const uint32_t word = 0x4000u | (uint32_t)(wf_mist_k(m) * 100.0f + 0.5f) << 24 | (m > 4 ? 0x80000000u : 0u);
            const float L[3] = {0.002f, 0.002f, 0.002f};
            float o[3];
            wf_hmist_cpu(c.data(), W, H, W / 2 + 24, H / 2, word, L, o);
            lift[m] = o[1] - L[1];
        }
        CHECK(lift[1] > 0.0f && lift[1] < lift[2] && lift[2] < lift[3] && lift[3] < lift[4] && lift[5] < lift[6] &&
                  lift[6] < lift[7] && lift[7] < lift[8] && lift[5] > 0.0f,
              "a dot: lifts White %.4g %.4g %.4g %.4g, Black %.4g %.4g %.4g %.4g", lift[1], lift[2], lift[3], lift[4], lift[5],
              lift[6], lift[7], lift[8]);
        printf("  mist on a dot, 24 px away: White 1 +%.4g, Black 1 +%.4g\n", lift[4], lift[8]);
    }
}
/* ------------------------------------------------- softlens: lens softness (THIET-KE-SOFTLENS-1218.md 2, 8) */
static void test_soft(void)
{
    const uint32_t maxw = wf_hbytes_max() / 4u;
    /* alone: 3 passes (mode 9, 2, 3) at level 1 in the mist's room, its sigma the design's at three sizes */
    const struct
    {
        uint32_t w, h;
        float sl;
    } SZ[3] = {{1920, 1080, 1.119f}, {2560, 1440, 1.540f}, {3840, 2160, 2.361f}};
    for (const auto &z : SZ)
    {
        wf_hplan pl, p0;
        const bool ok = wf_hplan_make(z.w, z.h, 0u, 0, 2, 0.30f, maxw, &pl, 0, 0, true);
        const wf_mlayout M = wf_mlayout_at(pl.L);
        CHECK(ok && pl.npass == 3u && pl.ran == 128u && pl.p[0].mode == 9u && pl.p[1].mode == 2u && pl.p[2].mode == 3u &&
                  pl.p[0].flags == 0u && pl.p[0].knee == WF_MIST_CAP && pl.p[0].dst == M.off[1] &&
                  pl.p[2].dst == M.off[1] && pl.p[1].sa == pl.ssig && pl.p[2].sa == pl.ssig &&
                  fabsf(pl.ssig - z.sl) < 1e-3f && pl.ssig == wf_soft_sl(z.w) && mist_regions(pl, 0),
              "%ux%u softness alone: ok %d, %u passes, ran %u, modes %u %u %u, sigma %.3f (want %.3f)", z.w, z.h, ok,
              pl.npass, pl.ran, pl.p[0].mode, pl.p[1].mode, pl.p[2].mode, (double)pl.ssig, (double)z.sl);
        CHECK(!wf_hplan_make(z.w, z.h, 0u, 0, 2, 0.30f, maxw, &p0) && p0.npass == 0u && p0.ssig == 0.0f,
              "%ux%u: no word, no softness - nothing", z.w, z.h);
        printf("  softness at %ux%u: %u passes, its Gaussian at L1 %.3f texels (sigma %.1f px)\n", z.w, z.h, pl.npass,
               (double)pl.ssig, (double)(WF_SOFT_SIGMA * (float)z.w));
        /* a mist in the word: softness never - the plan byte for byte the one without it (the PC's `else if`) */
        for (int m = 1; m < WF_NMIST; m++)
        {
            wf_hplan pa, pb;
            const uint32_t hw = wf_hword(2, 2, 2, 0, WF_SSTR_DEF, WF_HSTR_DEF, m);
            wf_hplan_make(z.w, z.h, hw, 0, 2, 0.30f, maxw, &pa, 0, 0, true);
            wf_hplan_make(z.w, z.h, hw, 0, 2, 0.30f, maxw, &pb, 0, 0, false);
            CHECK(!memcmp(&pa, &pb, sizeof(wf_hplan)) && !(pa.ran & 128u), "%ux%u mist %d + softness: the mist's plan alone",
                  z.w, z.h, m);
        }
    }
    /* with everything else at 4K (Lab or not, the streak with fx3's grid, every gauge): the others' passes unchanged,
     * + 3, inside WF_HMAXPASS and the room */
    int most = 0;
    for (const auto &z : SZ)
        for (int ha : {0, 1, 2, 3})
            for (int bl : {0, 2, 4})
                for (int st : {0, 3})
                    for (int ga = 0; ga < 4; ga++)
                    {
                        wf_hplan pa, pb;
                        const uint32_t hw = wf_hword(ha, bl, st, 2, WF_SSTR_DEF, WF_HSTR_DEF);
                        wf_hplan_make(z.w, z.h, hw, 3, ga, 0.30f, maxw + WF_FE_WORDS, &pa, 2, wf_fe_off(), true);
                        const bool nb = wf_hplan_make(z.w, z.h, hw, 3, ga, 0.30f, maxw + WF_FE_WORDS, &pb, 2, wf_fe_off());
                        const uint32_t n0 = nb ? pb.npass : 0u;
                        bool same = pa.npass == n0 + 3u && (pa.ran & ~128u) == (nb ? pb.ran : 0u);
                        for (uint32_t k = 0; k < n0 && same; k++)
                            same = !memcmp(&pa.p[k], &pb.p[k], sizeof(wf_hpass));
                        CHECK(pa.npass <= WF_HMAXPASS && (pa.ran & 128u) && same && mist_regions(pa, n0),
                              "%ux%u halation %d bloom %d streak %d gauge %d + softness: %u passes (%u without), ran %u",
                              z.w, z.h, ha, bl, st, ga, pa.npass, n0, pa.ran);
                        most = (int)pa.npass > most ? (int)pa.npass : most;
                    }
    printf("  softness with everything: at most %d passes (WF_HMAXPASS %u)\n", most, WF_HMAXPASS);
    /* a tiny output: inside its room or not made */
    {
        wf_hplan pl;
        wf_hplan_make(9, 7, 0u, 0, 2, 0.30f, maxw, &pl, 0, 0, true);
        CHECK(!(pl.ran & 128u) || mist_regions(pl, 0), "9x7: softness inside its room or not made");
    }
    /* GPU (lavapipe) vs the CPU mirror on the lamps picture: level 1; levels 0..4 and temp A untouched */
    {
        const uint32_t W = 1283, H = 721;
        const std::vector<float> pic = picture(W, H, 7u, false);
        Img src = img_make(W, H, pic);
        wf_hplan pl, p0;
        wf_hplan_make(W, H, wf_hword(2, 2, 2), 0, 2, 0.30f, maxw, &pl, 0, 0, true);
        const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words), c = cpu_passes(pl, pic, pl.L.words);
        const wf_mlayout M = wf_mlayout_at(pl.L);
        const uint32_t n1 = pl.L.w[1] * pl.L.h[1];
        int bad = 0;
        double worst = 0.0;
        for (uint32_t j = 0; j < n1; j++)
        {
            float a[3], b[3];
            wf_hunpack_cpu(g[M.off[1] + j], a);
            wf_hunpack_cpu(c[M.off[1] + j], b);
            for (int k = 0; k < 3; k++)
            {
                const double d = fabs((double)a[k] - b[k]) / (fabs((double)b[k]) + 1e-4);
                worst = d > worst ? d : worst;
                bad += d > 0.06;
            }
        }
        CHECK((pl.ran & 129u) == 129u && bad == 0, "softness GPU vs CPU: level 1 %d texels off, worst %.4f", bad, worst);
        wf_hplan_make(W, H, wf_hword(2, 2, 2), 0, 2, 0.30f, maxw, &p0);
        const std::vector<uint32_t> c0 = cpu_passes(p0, pic, p0.L.words);
        CHECK(!memcmp(c.data(), c0.data(), (size_t)pl.L.tb * 4u), "softness: levels 0..4 and temp A untouched");
        printf("  softness GPU vs CPU: level 1 (%ux%u) worst %.4f\n", pl.L.w[1], pl.L.h[1], worst);
        img_free(src);
    }
    /* a flat picture stays as it is (each of the five values), at the middle, through the composite's mirror */
    for (float grey : {0.02f, 0.18f, 2.0f})
    {
        const uint32_t W = 1283, H = 721;
        const float k = 0.30f;
        std::vector<float> pic((size_t)W * H * 4u);
        for (size_t j = 0; j < (size_t)W * H; j++)
            pic[j * 4] = grey, pic[j * 4 + 1] = grey * 0.9f, pic[j * 4 + 2] = grey * 1.1f, pic[j * 4 + 3] = 1.0f;
        Img src = img_make(W, H, pic);
        wf_hplan pl;
        wf_hplan_make(W, H, 0u, 0, 2, k, maxw, &pl, 0, 0, true);
        const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
        const float o[3] = {grey, grey * 0.9f, grey * 1.1f};
        double worst = 0.0;
        for (int sv : {8, 10, 12, 15, 18})
        {
            float out[3];
            wf_hsoft_cpu(g.data(), W, H, W / 2, H / 2, (float)sv * 0.01f, k, o, out);
            double e = 0.0;
            for (int c = 0; c < 3; c++)
                e = fmax(e, fabs((double)out[c] - o[c]) / o[c]);
            worst = e > worst ? e : worst;
            CHECK(e < 0.01, "flat %.2f softness %d: out %.4f %.4f %.4f, in %.4f %.4f %.4f", (double)grey, sv, out[0], out[1],
                  out[2], o[0], o[1], o[2]);
        }
        printf("  softness on flat %.2f: all five values within %.3f %%\n", (double)grey, 100.0 * worst);
        img_free(src);
    }
    /* one bright dot on black: 24 px away the black lifts, more with the share; a dot of 1000 no more than one of 16 */
    {
        const uint32_t W = 1920, H = 1080; /* sigma 9.6 px: 24 px away is 2.5 sigma */
        float lift[2][6] = {};
        const float dots[2] = {16.0f, 1000.0f};
        for (int d = 0; d < 2; d++)
        {
            std::vector<float> pic((size_t)W * H * 4u, 0.0f);
            for (uint32_t y = H / 2 - 2; y < H / 2 + 2; y++)
                for (uint32_t x = W / 2 - 2; x < W / 2 + 2; x++)
                    for (int c = 0; c < 3; c++)
                        pic[((size_t)y * W + x) * 4 + c] = dots[d];
            wf_hplan pl;
            wf_hplan_make(W, H, 0u, 0, 2, 1.0f, maxw, &pl, 0, 0, true);
            const std::vector<uint32_t> c = cpu_passes(pl, pic, pl.L.words);
            const float o[3] = {0.002f, 0.002f, 0.002f};
            int i = 0;
            for (int sv : {0, 8, 10, 12, 15, 18})
            {
                float out[3];
                wf_hsoft_cpu(c.data(), W, H, W / 2 + 24, H / 2, (float)sv * 0.01f, 1.0f, o, out);
                lift[d][i++] = out[1] - o[1];
            }
        }
        bool rise = lift[0][0] == 0.0f;
        for (int i = 1; i < 6; i++)
            rise = rise && lift[0][i] > lift[0][i - 1];
        CHECK(rise && lift[0][1] > 0.0f && lift[1][5] <= lift[0][5] * 1.0001f,
              "a dot: lifts %.4g %.4g %.4g %.4g %.4g; 1000 vs 16 at 0.18: %.4g vs %.4g", lift[0][1], lift[0][2], lift[0][3],
              lift[0][4], lift[0][5], lift[1][5], lift[0][5]);
        printf("  softness on a dot, 24 px away: 0.08 +%.4g, 0.18 +%.4g (a dot of 1000: +%.4g, the cap)\n", lift[0][1],
               lift[0][5], lift[1][5]);
    }
}

/* ---------------------------------------------------------------- Halation Wrap (THIET-KE-LENSFX-1217.md 7, 11) */
static Pipe g_wrap;
/* the composite on the GPU at items (x, y, W, H), (Ld, word), (L0, 0) */
static std::vector<float> gpu_wrap(const std::vector<uint32_t> &h, const std::vector<uint32_t> &it)
{
    const uint32_t n = (uint32_t)(it.size() / 12u);
    Buf bh = buf_make(h.size() * 4u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        bi = buf_make(it.size() * 4u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        bo = buf_make((size_t)n * 16u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memcpy(bh.p, h.data(), h.size() * 4u);
    memcpy(bi.p, it.data(), it.size() * 4u);
    pipe_run(g_wrap, {&bh, &bi, &bo}, (n + 63u) / 64u, 1, n);
    std::vector<float> o((size_t)n * 4u);
    memcpy(o.data(), bo.p, o.size() * 4u);
    buf_free(bh), buf_free(bi), buf_free(bo);
    return o;
}
static void wrap_item(std::vector<uint32_t> &it, uint32_t x, uint32_t y, uint32_t W, uint32_t H, const float Ld[3],
                      const float L0[3], uint32_t word)
{
    it.insert(it.end(), {x, y, W, H, fbits(Ld[0]), fbits(Ld[1]), fbits(Ld[2]), word, fbits(L0[0]), fbits(L0[1]),
                         fbits(L0[2]), 0u});
}
/* the words and the plans */
static void test_wrap_plans(void)
{
    /* the row 0..4 (the PC's numbers) x bloom 0..4: the three rules in the PC's order, the row's value back */
    bool wok = true;
    for (int h = 0; h <= 4; h++)
        for (int b = 0; b <= 4; b++)
        {
            const uint32_t w = wf_hword(h, b);
            const int wh = b == 4 && h >= 1 && h <= 3 ? 0 : h;     /* Bloom Lab: Wide / Tight / Wrap off */
            const int wb = (h == 4 || h == 3) && b < 4 ? 0 : b;    /* Halation Lab, Wrap: bloom 1..3 off */
            const int gb = (w >> 11 & 1u) ? 4 : (int)(w >> 2 & 3u);
            const bool ok = wf_hhal_of(w) == wh && gb == wb && ((w >> 20 & 1u) != 0u) == (wh == 3) &&
                            (wh != 3 || (w & 3u) == 0u) && wf_hword(wf_hhal_of(w), gb) == w &&
                            ((w & 3u) == 3u) == (wh == 4);
            if (!ok)
                fprintf(stderr, "    halation %d bloom %d: word %#x, back %d %d\n", h, b, w, wf_hhal_of(w), gb);
            wok = wok && ok;
        }
    CHECK(wok && wf_hword(9, 0) == wf_hword(4, 0) && wf_hword(-1, 2) == wf_hword(0, 2) &&
              wf_hword(3, 0, 4, 1, 2) == (1u << 20 | wf_hword(0, 0, 4, 1, 2)) && wf_hstreak_of(wf_hword(3, 0, 4)) == 4,
          "the words: row 0..4 x bloom 0..4, the rules, the value back, Wrap = bit 20 (%#x)", wf_hword(3, 0));
    /* sigma: film.rs's table (LENSFX 7.1) */
    const struct
    {
        uint32_t w, h;
        int gauge;
        float s;
    } T[] = {{3840, 2160, 0, 29.5f}, {3840, 2160, 1, 29.5f}, {3840, 2160, 2, 16.5f}, {3840, 2160, 3, 10.1f},
             {2560, 1440, 1, 23.0f}, {2560, 1440, 2, 10.1f}, {2560, 1440, 3, 10.1f}, {2160, 3840, 1, 29.5f}};
    bool sok = true;
    for (const auto &t : T)
        sok = sok && fabsf(wf_wrap_sigma(t.w, t.h, t.gauge) - t.s) < 0.06f;
    CHECK(sok, "Wrap's sigma: 4K 16 mm %.2f, 35 mm %.2f, 65 mm %.2f; 1440p 16 mm %.2f, 35 mm %.2f", wf_wrap_sigma(3840, 2160, 1),
          wf_wrap_sigma(3840, 2160, 2), wf_wrap_sigma(3840, 2160, 3), wf_wrap_sigma(2560, 1440, 1),
          wf_wrap_sigma(2560, 1440, 2));
    /* the plans: 3 or 4 passes first, flags 8 | 32, identity rows, the streak after; under WF_HMAXPASS with the flare */
    const uint32_t maxw = wf_hbytes_max() / 4u;
    const uint32_t sizes[5][2] = {{3840, 2160}, {2560, 1440}, {1920, 1080}, {1280, 720}, {322, 182}};
    int n = 0, most = 0, n1 = 0;
    for (const auto &sz : sizes)
        for (int g = 0; g < 4; g++)
            for (int st = 0; st <= 4; st++)
            {
                wf_hplan pl;
                const bool ok = wf_hplan_make(sz[0], sz[1], wf_hword(3, 0, st), 0, g, 0.30f, maxw, &pl);
                const float sg = wf_wrap_sigma(sz[0], sz[1], g);
                const int l = sg / 4.0f > 6.0f ? 1 : 0;
                const uint32_t nw = 3u + (uint32_t)l;
                bool p = ok && (pl.ran & 64u) && !(pl.ran & 13u) && pl.wlv == l && pl.npass >= nw &&
                         pl.npass <= WF_HMAXPASS && fabsf(pl.wsig - sg) < 1e-4f;
                if (p)
                {
                    const wf_hpass &m = pl.p[0], &a = pl.p[nw - 2u], &d = pl.p[nw - 1u];
                    const wf_hlayout &L = pl.L;
                    p = m.mode == 13u && m.dst == L.off[0] && m.dw == L.w[0] && m.dh == L.h[0] && m.sw == sz[0] &&
                        m.sh == sz[1] && fabsf(m.k - 0.30f) < 1e-9f;
                    if (l == 1)
                        p = p && pl.p[1].mode == 1u && pl.p[1].src == L.off[0] && pl.p[1].dst == L.off[1];
                    p = p && a.mode == 2u && a.src == L.off[l] && a.flags == 40u && a.dw == L.w[l] && a.ta == L.ta &&
                        fabsf(a.sa - sg / (float)(4u << l)) < 1e-5f && a.sa <= 6.0f;
                    p = p && d.mode == 3u && d.src == L.off[l] && d.dst == L.off[l] && d.flags == 40u && d.sa == a.sa &&
                        d.ma[0] == 1.0f && d.ma[5] == 1.0f && d.ma[10] == 1.0f && d.ma[1] == 0.0f && d.ma[4] == 0.0f;
                    for (int j = 0; j < 12; j++)
                        p = p && d.mb[j] == 0.0f && d.mi[j] == 0.0f;
                    wf_hplan pst; /* the streak alone (none at a tiny output): after Wrap's passes, the same */
                    wf_hplan_make(sz[0], sz[1], wf_hword(0, 0, st), 0, g, 0.30f, maxw, &pst);
                    p = p && (pl.ran & 2u) == (pst.ran & 2u) && pl.npass == nw + pst.npass &&
                        (pst.npass == 0u || pl.p[nw].mode == 4u);
                    const uint32_t gw = wf_hwrap_word(pl);
                    p = p && gw == (0x80u | (l ? 0x8000u : 0u) | 32u << 16) && wf_hlab_word(pl) == 0u;
                }
                CHECK(p, "%ux%u gauge %d streak %d: Wrap's plan (%u passes, level %d, ran %#x)", sz[0], sz[1], g, st,
                      pl.npass, pl.wlv, pl.ran);
                most = (int)pl.npass > most ? (int)pl.npass : most;
                n++, n1 += l;
            }
    /* with Bloom Lab no Wrap; with Bloom Normal no bloom */
    wf_hplan pa, pb;
    wf_hplan_make(1920, 1080, wf_hword(3, 4), 0, 2, 0.30f, maxw, &pa);
    wf_hplan_make(1920, 1080, wf_hword(3, 2), 0, 2, 0.30f, maxw, &pb);
    CHECK(pa.ran == 4u && wf_hwrap_word(pa) == 0u && pb.ran == 64u && pb.npass == 3u,
          "Wrap + Bloom LAB: Lab's bloom alone (ran %#x); Wrap + Bloom NORMAL: Wrap alone (ran %#x)", pa.ran, pb.ran);
    printf("  Wrap plans: %d (5 sizes x 4 gauges x 5 streaks), %d at level 1, at most %d passes (of %u)\n", n, n1, most,
           WF_HMAXPASS);
    /* the grain word's bits 7 and 15: never from wf_gword, nor from Lab (wf_hlab_word) */
    bool gok = true;
    for (int lv = -1; lv <= 9; lv++)
        for (int stock = 0; stock < 4; stock++)
            for (int bw = 0; bw < 2; bw++)
                for (int ga = 0; ga < 4; ga++)
                    gok = gok && (wf_gword(lv, stock, bw != 0, ga) & 0x8080u) == 0u;
    for (int ha : {0, 4})
        for (int bl : {0, 4})
            for (int g = 0; g < 4; g++)
            {
                wf_hplan pl;
                wf_hplan_make(2560, 1440, wf_hword(ha, bl, 3), 0, g, 0.30f, maxw, &pl);
                gok = gok && (wf_hlab_word(pl) & 0x8080u) == 0u && wf_hwrap_word(pl) == 0u && !(pl.ran & 64u);
            }
    CHECK(gok, "the grain word's bits 7 and 15: never set by wf_gword or Lab");
}
/* the mask and its blur GPU vs CPU; the composite GPU vs CPU; a lamp: on it, beside it dark and bright, far from it */
static void test_wrap_passes(void)
{
    const uint32_t maxw = wf_hbytes_max() / 4u;
    const uint32_t sizes[4][2] = {{642, 361}, {1283, 721}, {1920, 1080}, {3840, 2160}};
    for (int s = 0; s < 4; s++)
    {
        const uint32_t W = sizes[s][0], H = sizes[s][1];
        std::vector<float> pic = picture(W, H, 41u + (uint32_t)s, false);
        Img src = img_make(W, H, pic);
        for (float &v : pic)
            v = wf_hfloat(wf_hhalf(v));
        int nrun = 0, nbad = 0, cbad = 0;
        double worst = 0.0, cworst = 0.0;
        for (int g = 0; g < 4; g++)
        {
            if (s >= 2 && g != 1 && g != 2)
                continue;
            for (int st : {0, 3})
            {
                if (s >= 2 && st != 0)
                    continue;
                wf_hplan pl;
                if (!wf_hplan_make(W, H, wf_hword(3, 0, st), 0, g, 0.30f, maxw, &pl) || !(pl.ran & 64u))
                {
                    CHECK(false, "%ux%u Wrap gauge %d: no plan", W, H, g);
                    continue;
                }
                const std::vector<uint32_t> gp = gpu_passes(pl, src, pl.L.words), cp = cpu_passes(pl, pic, pl.L.words);
                const wf_hlayout &L = pl.L;
                int bad = 0;
                double w = 0.0;
                const uint32_t ro[3] = {L.off[0], L.off[pl.wlv], (pl.ran & 2u) ? L.ta : L.off[0]},
                               rn[3] = {L.w[0] * L.h[0], L.w[pl.wlv] * L.h[pl.wlv], L.w[0] * L.h[0]};
                for (int r = 0; r < 3; r++)
                    for (uint32_t j = 0; j < rn[r]; j++)
                    {
                        float a[3], b[3];
                        wf_hunpack_cpu(gp[ro[r] + j], a);
                        wf_hunpack_cpu(cp[ro[r] + j], b);
                        for (int k = 0; k < 3; k++)
                        {
                            const double d = fabs((double)a[k] - b[k]) / (fabs((double)b[k]) + 1e-3);
                            w = d > w ? d : w;
                            bad += d > 0.06;
                        }
                    }
                CHECK(bad == 0, "%ux%u Wrap gauge %d streak %d (level %d): %d values off the CPU (worst %.3g)", W, H, g, st,
                      pl.wlv, bad, w);
                nrun++, nbad += bad, worst = w > worst ? w : worst;
                /* the composite: 512 random pixels and the corners, light 0.003 .. 8, strengths 8 / 32 / 96 */
                std::mt19937 rng(131u + (uint32_t)nrun);
                std::uniform_real_distribution<float> U(0.0f, 1.0f);
                std::vector<uint32_t> it;
                for (int k = 0; k < 512; k++)
                {
                    const uint32_t x = k < 4 ? ((k & 1) ? W - 1u : 0u) : rng() % W, y = k < 4 ? ((k & 2) ? H - 1u : 0u) : rng() % H;
                    const uint32_t s32 = k % 3 == 0 ? 8u : k % 3 == 1 ? 32u : 96u;
                    const float Ld[3] = {0.003f * powf(2600.0f, U(rng)), 0.003f * powf(2600.0f, U(rng)),
                                         0.003f * powf(2600.0f, U(rng))};
                    const float L0[3] = {Ld[0] * (0.5f + U(rng)), Ld[1] * (0.5f + U(rng)), Ld[2] * (0.5f + U(rng))};
                    wrap_item(it, x, y, W, H, Ld, L0, wf_hwrap_word(pl, s32));
                }
                const std::vector<float> o = gpu_wrap(gp, it);
                for (size_t k = 0; k < it.size() / 12u; k++)
                {
                    float Ld[3], L0[3], want[3];
                    memcpy(Ld, &it[12 * k + 4], 12);
                    memcpy(L0, &it[12 * k + 8], 12);
                    wf_hwrap_cpu(gp.data(), W, H, it[12 * k], it[12 * k + 1], it[12 * k + 7], Ld, L0, want);
                    for (int q = 0; q < 3; q++)
                    {
                        const double d = fabs((double)wf_to_code(o[4 * k + q]) - wf_to_code(want[q]));
                        cworst = d > cworst ? d : cworst;
                        cbad += d > 0.5 || o[4 * k + q] < Ld[q] * (1.0f - 1e-6f);
                    }
                }
            }
        }
        CHECK(cbad == 0, "%ux%u: Wrap's composite GPU vs CPU, %d channels over half a code or under the light (worst %.3g)",
              W, H, cbad, cworst);
        printf("  Wrap %ux%u: %d plans, the mask and its blur GPU vs CPU worst %.3g relative, %d over 6 %%; the composite "
               "within %.3g code\n",
               W, H, nrun, worst, nbad, cworst);
        img_free(src);
    }
    /* one lamp (16 x 16 px of light 8, x k 0.30 into the film) on a dark ground, 1080p 35 mm (level 0) and 4K 16 mm
     * (level 1): on it no change; beside it, dark, lifted in green-grey, x 4 from strength 8 to 32; beside it, bright,
     * the gate closed; far from it no change */
    const float k = 0.30f;
    for (int c = 0; c < 2; c++)
    {
        const uint32_t w = c ? 3840 : 1920, h = c ? 2160 : 1080;
        const int gauge = c ? 1 : 2;
        std::vector<float> pic = flat_pic(w, h, 0.02f / k, 0.02f / k, 0.02f / k);
        for (uint32_t y = h / 2 - 8; y < h / 2 + 8; y++)
            for (uint32_t x = w / 2 - 8; x < w / 2 + 8; x++)
                for (int q = 0; q < 3; q++)
                    pic[((size_t)y * w + x) * 4u + (size_t)q] = 8.0f / k;
        Img src = img_make(w, h, pic);
        wf_hplan pl;
        wf_hplan_make(w, h, wf_hword(3, 0), 0, gauge, k, maxw, &pl);
        const std::vector<uint32_t> g = gpu_passes(pl, src, pl.L.words);
        const float lamp[3] = {8.0f, 8.0f, 8.0f}, dark[3] = {0.05f, 0.05f, 0.05f}, bright[3] = {0.9f, 0.9f, 0.9f};
        const uint32_t cx = w / 2, cy = h / 2, bx = w / 2 + 8 + (c ? 16u : 8u);
        std::vector<uint32_t> it;
        wrap_item(it, cx, cy, w, h, lamp, lamp, wf_hwrap_word(pl, 32u));
        wrap_item(it, bx, cy, w, h, dark, dark, wf_hwrap_word(pl, 8u));
        wrap_item(it, bx, cy, w, h, dark, dark, wf_hwrap_word(pl, 32u));
        wrap_item(it, bx, cy, w, h, dark, dark, wf_hwrap_word(pl, 96u));
        wrap_item(it, bx, cy, w, h, bright, bright, wf_hwrap_word(pl, 32u));
        wrap_item(it, 40, 40, w, h, dark, dark, wf_hwrap_word(pl, 96u));
        const std::vector<float> o = gpu_wrap(g, it);
        float lift[6][3];
        bool agree = true;
        for (int j = 0; j < 6; j++)
        {
            float Ld[3], L0[3], want[3];
            memcpy(Ld, &it[12 * j + 4], 12);
            memcpy(L0, &it[12 * j + 8], 12);
            wf_hwrap_cpu(g.data(), w, h, it[12 * j], it[12 * j + 1], it[12 * j + 7], Ld, L0, want);
            for (int q = 0; q < 3; q++)
            {
                lift[j][q] = wf_to_code(o[4 * j + q]) - wf_to_code(Ld[q]);
                agree = agree && fabs((double)wf_to_code(o[4 * j + q]) - wf_to_code(want[q])) < 0.5;
            }
        }
        float m[3];
        wf_hat_cpu(g.data(), pl.L.off[pl.wlv], pl.L.w[pl.wlv], pl.L.h[pl.wlv],
                   ((float)bx + 0.5f) * (float)pl.L.w[pl.wlv] / (float)w - 0.5f,
                   ((float)cy + 0.5f) * (float)pl.L.h[pl.wlv] / (float)h - 0.5f, m);
        const float r48 = lift[2][1] / (lift[1][1] > 1e-6f ? lift[1][1] : 1e-6f);
        const bool on = fabsf(lift[0][0]) < 0.01f && fabsf(lift[0][1]) < 0.01f && fabsf(lift[0][2]) < 0.01f;
        const bool beside = lift[2][1] > 1.0f && lift[2][1] > lift[2][2] && lift[2][2] > lift[2][0] && lift[2][0] > 0.0f &&
                            fabsf(r48 - 4.0f) < 0.04f && lift[3][1] > lift[2][1];
        const bool gate = fabsf(lift[4][0]) < 0.05f && fabsf(lift[4][1]) < 0.05f && fabsf(lift[4][2]) < 0.05f;
        const bool far = lift[5][0] == 0.0f && lift[5][1] == 0.0f && lift[5][2] == 0.0f;
        CHECK(pl.wlv == c && on && beside && gate && far && agree,
              "%ux%u lamp (level %d): on it %.3f, beside it dark %.2f %.2f %.2f codes (x%.3f from 8 to 32), bright %.3f, far "
              "%.3f, GPU = CPU %d",
              w, h, pl.wlv, lift[0][1], lift[2][0], lift[2][1], lift[2][2], r48, lift[4][1], lift[5][1], agree);
        printf("  Wrap lamp %ux%u (mask at 1/%u, sigma %.1f px): beside it (mask %.3f) dark + %.2f %.2f %.2f codes at x1 "
               "(x%.3f from strength 8 to 32, %.2f at 96), bright + %.3f, on it + %.3f, far + %.3f\n",
               w, h, 4u << pl.wlv, (double)pl.wsig, (double)m[0], lift[2][0], lift[2][1], lift[2][2], r48, lift[3][1],
               lift[4][1], lift[0][1], lift[5][1]);
        img_free(src);
    }
}
/* streakfuse (perf 12-20): the streak's levels in one pass (mode 14) against the passes before (modes 5 and 6): the same
 * words in level 0 (temp A), GPU and CPU, every streak value, colour and strength, with and without fx3; the plan's
 * pass count; the fused pass touches only level 0 */
static void test_streakfuse(void)
{
    const uint32_t fe = wf_fe_off(), maxw = fe + WF_FE_WORDS;
    const uint32_t sizes[][2] = {{1283, 721}, {1920, 1080}, {2560, 1440}, {3840, 2160}, {3839, 2159}};
    int nrun = 0;
    size_t gd = 0, cd = 0, tbd = 0;
    uint32_t saved = 0;
    for (const auto &sz : sizes)
    {
        const uint32_t W = sz[0], H = sz[1];
        std::vector<float> pic = picture(W, H, 9u, false);
        std::mt19937 rng(5u + W);
        for (int i = 0; i < 30; i++) /* lamps over the threshold, some at the borders */
        {
            const int cx = i < 4 ? ((i & 1) ? (int)W - 1 : 0) : (int)(rng() % W), cy = i < 4 ? ((i & 2) ? (int)H - 1 : 0) : (int)(rng() % H);
            for (int y = cy - 2; y <= cy + 2; y++)
                for (int x = cx - 2; x <= cx + 2; x++)
                    if (x >= 0 && y >= 0 && x < (int)W && y < (int)H)
                    {
                        float *p = &pic[((size_t)y * W + (size_t)x) * 4u];
                        p[0] = 900.0f, p[1] = 600.0f, p[2] = 300.0f;
                    }
        }
        for (float &v : pic)
            v = wf_hfloat(wf_hhalf(v));
        Img src = img_make(W, H, pic);
        for (int sk = 1; sk <= 4; sk++)
            for (int sc = 0; sc < 3; sc++)
                for (int fx : {0, 2})
                {
                    if (sz[0] != 1920 && (sc != 1 || fx != 0))
                        continue;
                    const uint32_t hw = wf_hword(0, 0, sk, sc, sc == 2 ? 4 : 2);
                    wf_hplan a, b;
                    wf_hfuse = 1;
                    const bool oka = wf_hplan_make(W, H, hw, 0, 2, 0.30f, maxw, &a, fx, fe);
                    wf_hfuse = 0;
                    const bool okb = wf_hplan_make(W, H, hw, 0, 2, 0.30f, maxw, &b, fx, fe);
                    if (!oka || !okb)
                    {
                        CHECK(false, "%ux%u streak %d: no plan", W, H, sk);
                        continue;
                    }
                    uint32_t n14 = 0;
                    for (uint32_t k = 0; k < a.npass; k++)
                    {
                        n14 += a.p[k].mode == 14u;
                        CHECK(a.p[k].mode != 5u && a.p[k].mode != 6u, "fused: no mode 5 or 6");
                    }
                    CHECK(n14 == 1u && b.npass == a.npass + 2u * b.sn - 2u && a.sn == b.sn && a.ran == b.ran,
                          "%ux%u streak %d: 1 fused pass for %u (%u vs %u passes)", W, H, sk, 2u * b.sn - 1u, a.npass, b.npass);
                    saved = b.npass - a.npass > saved ? b.npass - a.npass : saved;
                    const std::vector<uint32_t> ga = gpu_passes(a, src, maxw), gb = gpu_passes(b, src, maxw),
                                                ca = cpu_passes(a, pic, maxw);
                    const uint32_t n0 = a.sw[0] * a.L.h[0];
                    size_t g1 = 0, c1 = 0, t1 = 0;
                    for (uint32_t i = 0; i < n0; i++)
                        g1 += ga[a.soff[0] + i] != gb[a.soff[0] + i], c1 += ga[a.soff[0] + i] != ca[a.soff[0] + i];
                    /* outside level 0 and the levels' room in temp B (not written now) every word as before */
                    for (uint32_t i = 0; i < maxw; i++)
                    {
                        const bool l0 = i >= a.soff[0] && i < a.soff[0] + n0;
                        const bool lv = a.sn > 1u && i >= a.soff[1] && i < a.soff[a.sn - 1u] + a.sw[a.sn - 1u] * a.L.h[0];
                        t1 += !l0 && !lv && ga[i] != gb[i];
                    }
                    CHECK(g1 == 0 && c1 == 0 && t1 == 0,
                          "%ux%u streak %d colour %d fx3 %d: level 0 fused vs before %zu words, vs CPU %zu, elsewhere %zu", W,
                          H, sk, sc, fx, g1, c1, t1);
                    gd += g1, cd += c1, tbd += t1, nrun++;
                }
        img_free(src);
    }
    wf_hfuse = 0;
    printf("  streakfuse: %d plans, level 0 fused vs the passes before %zu words differ, vs CPU %zu, elsewhere %zu; up to %u "
           "passes fewer\n",
           nrun, gd, cd, tbd, saved);
}
int main(int argc, char **argv)
{
    if (argc < 5)
    {
        fprintf(stderr, "usage: wf_hal_test <f4_hal.spv> <wf_hal_test.spv> <wf_lab_test.spv> <wf_wrap_test.spv> "
                        "[<f4_hal.spv before flareskip>]\n");
        return 2;
    }
    gpu_init();
    g_hal = pipe_make(argv[1], {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE});
    g_halo = pipe_make(argv[2], {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                 VK_DESCRIPTOR_TYPE_STORAGE_BUFFER});
    g_lab = pipe_make(argv[3], {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                VK_DESCRIPTOR_TYPE_STORAGE_BUFFER});
    g_wrap = pipe_make(argv[4], {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                 VK_DESCRIPTOR_TYPE_STORAGE_BUFFER});
    if (argc > 5 && argv[5][0])
        g_hal_pre = pipe_make(argv[5], {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                        VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE}),
        g_have_pre = true;
    /* the packing: R11G11B10 within its 6 / 5 mantissa bits, clamped, NaN and negatives 0 */
    {
        std::mt19937 rng(3);
        double worst = 0.0;
        for (int i = 0; i < 20000; i++)
        {
            float c[3], d[3];
            for (int k = 0; k < 3; k++)
                c[k] = powf(2.0f, -14.0f + 30.0f * (float)(rng() % 100000u) / 100000.0f);
            wf_hunpack_cpu(wf_hpack_cpu(c), d);
            for (int k = 0; k < 3; k++)
                worst = fmax(worst, fabs((double)d[k] - c[k]) / c[k]);
        }
        CHECK(worst < 0.0165, "R11G11B10 round trip worst %.4g (B: 5 mantissa bits, half a step 1/64, + fp16 first)", worst);
        float z[3] = {NAN, -1.0f, 1e9f}, o[3];
        wf_hunpack_cpu(wf_hpack_cpu(z), o);
        CHECK(o[0] == 0.0f && o[1] == 0.0f && o[2] > 64000.0f && o[2] < 66000.0f, "pack: NaN, -1, 1e9 -> %g %g %g", o[0], o[1],
              o[2]);
        printf("  R11G11B10: round trip within %.2f %%\n", 100.0 * worst);
    }
    wf_hfuse = 0; /* streakfuse: the tests below check the passes as before; test_streakfuse the fused one */
    test_streakfuse();
    test_plans();
    test_passes();
    test_flat();
    test_flat_streak();
    test_flare();
    test_fx3();
    test_flare_skip();
    test_auto_k();
    test_lab_numbers();
    test_hal_strength();
    test_lab_plans();
    test_lab_passes();
    test_lab_fields();
    test_mist();
    test_soft();
    test_wrap_plans();
    test_wrap_passes();
    test_wrap_bits();
    test_wrap_own_zero();
    printf("wf_hal_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
