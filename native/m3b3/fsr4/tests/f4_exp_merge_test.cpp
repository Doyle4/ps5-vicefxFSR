/* f4_exp_merge_test.cpp - fx-crash 12-18: f4_exp.comp's fix-1 histogram merge moved from invocation 0 alone (a private
 * uint c[64] filled from the 64 x 64 shared bins, 608fb3e) to the whole group (invocation t sums bin column t into the
 * shared cb[] after the barrier, a second barrier, invocation 0 reads cb[]). It must not change a bit. Both kernels run
 * on lavapipe side by side for NF frames, each with its OWN state image (16 x 1 r32f), UBO (32 words) and meter buffer
 * (the k meter's 128 x 128 samples - fx2's last input - its 8 words and the diagnostic's 512-frame ring), set up alike;
 * both read the same input, history and TAA output. After every frame the three are compared bit for bit (memcmp).
 * The frames make the estimate matter: a picture mostly within fx2's window (1/4096 .. 0.125) with pillarbox bars and
 * lamps outside it (bars at the sides, not top and bottom: every invocation's two sample rows - its histogram row -
 * keep lit samples; letterbox bars left invocations 0..3 and 60..63 empty, and a merge that skipped row 0 passed), a
 * whole-frame scale change of 0, +-0.05, +-0.3 and +-0.9 stop (spikes that come back), per-pixel
 * noise of 0.02 .. 0.12 stop (the median falls between bins, the +-2-bin window holds more or less) and 0.6 stop (q
 * under PRE_MIN_Q), large dark / bright areas (N under PRE_MIN_N), half the picture moving 1.25 stops (a median far off
 * the centre), a fifth dropping 3 stops and coming back (the clamped end bins 0 and 63), a CPU reset, a k-meter frame;
 * word 27: pest on (one frame off), papply off and on, plock on for four frames, the diagnostic on for most frames
 * (its ring carries g, q, pre and N, so the estimate is printed and counted; asserts keep the test from passing on a
 * path never taken).
 * Also: vkCreateComputePipelines' time for cine1's kernel (4b3de6b, before fix 1; optional), the old and the new one,
 * min of 3 fresh pipelines each (no VkPipelineCache) - printed only: lavapipe's LLVM is a hint for the console's
 * compiler, not a measurement of it.
 * usage: f4_exp_merge_test <old.spv> <new.spv> [cine1.spv] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <chrono>
#include <random>
#include <set>
#include <vector>
#include <vulkan/vulkan.h>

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

/* the kernel's sizes (f4_exp.comp) */
static const uint32_t FLK_BASE = 128u * 128u + 8u, FLK_N = 512u, FLK_STRIDE = 16u;
static const uint32_t METER_N = FLK_BASE + FLK_N * FLK_STRIDE; /* floats */
static const uint32_t STATE_N = 16u;                           /* texels (the kernel uses 0..11) */
static const uint32_t UBO_N = 32u;
static const uint32_t PRE_MIN_N = 4096u;
static const float PRE_MIN_Q = 0.5f;
static const uint32_t BUILD = 1218u; /* word 26, the build tag */
/* word 27's bits */
static const uint32_t B_MET = 0x100u, B_FLK = 0x200u, B_PEST = 0x400u, B_PAPPLY = 0x800u, B_PLOCK = 0x1000u;
/* the pictures: the game's colour (src), the chain's history (hist), the game's TAA output (taa) */
static const uint32_t W = 320u, H = 180u, HW = 200u, HH = 120u;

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
static uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags want)
{
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(g_pd, &mp);
    for (uint32_t t = 0; t < mp.memoryTypeCount; t++)
        if ((bits >> t & 1u) && (mp.memoryTypes[t].propertyFlags & want) == want)
            return t;
    return 0;
}
static Buf buf_make(VkDeviceSize n, VkBufferUsageFlags use)
{
    Buf b;
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = n < 16 ? 16 : n;
    bi.usage = use;
    CK(vkCreateBuffer(g_dev, &bi, nullptr, &b.b));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(g_dev, b.b, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex =
        mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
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
    VkDescriptorPoolSize ps[3] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 8}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 8},
                                  {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 8}};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    dpi.maxSets = 4;
    dpi.poolSizeCount = 3;
    dpi.pPoolSizes = ps;
    CK(vkCreateDescriptorPool(g_dev, &dpi, nullptr, &g_dpool));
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
static void barrier(VkCommandBuffer cb, VkPipelineStageFlags s0, VkAccessFlags a0, VkPipelineStageFlags s1, VkAccessFlags a1)
{
    VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    mb.srcAccessMask = a0;
    mb.dstAccessMask = a1;
    vkCmdPipelineBarrier(cb, s0, s1, 0, 1, &mb, 0, nullptr, 0, nullptr);
}

/* ---------------------------------------------------------------- images (kept in GENERAL) */
struct Img
{
    VkImage i = VK_NULL_HANDLE;
    VkDeviceMemory m = VK_NULL_HANDLE;
    VkImageView v = VK_NULL_HANDLE;
    uint32_t w = 0, h = 0;
};
static void img_copy_in(VkCommandBuffer cb, const Img &I, const Buf &st)
{
    VkBufferImageCopy rg{};
    rg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    rg.imageExtent = {I.w, I.h, 1};
    vkCmdCopyBufferToImage(cb, st.b, I.i, VK_IMAGE_LAYOUT_GENERAL, 1, &rg);
}
static Img img_make(VkFormat fmt, uint32_t w, uint32_t h, VkImageUsageFlags use, const void *data, size_t bytes)
{
    Img I;
    I.w = w, I.h = h;
    VkImageCreateInfo ic{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ic.imageType = VK_IMAGE_TYPE_2D;
    ic.format = fmt;
    ic.extent = {w, h, 1};
    ic.mipLevels = ic.arrayLayers = 1;
    ic.samples = VK_SAMPLE_COUNT_1_BIT;
    ic.tiling = VK_IMAGE_TILING_OPTIMAL;
    ic.usage = use | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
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
    vc.format = fmt;
    vc.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    CK(vkCreateImageView(g_dev, &vc, nullptr, &I.v));
    Buf st = buf_make(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    memcpy(st.p, data, bytes);
    VkCommandBuffer cb = cb_begin();
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = I.i;
    b.subresourceRange = vc.subresourceRange;
    b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    img_copy_in(cb, I, st);
    barrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
            VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
    cb_end(cb);
    buf_free(st);
    return I;
}
static uint16_t to_half(float f)
{
    uint32_t x;
    memcpy(&x, &f, 4);
    const uint32_t s = x >> 16 & 0x8000u, m = x & 0x7fffffu;
    const int e = (int)(x >> 23 & 255u) - 127 + 15;
    if (e >= 31)
        return (uint16_t)(s | 0x7c00u);
    if (e <= 0)
    {
        if (e < -10)
            return (uint16_t)s;
        const uint32_t mm = m | 0x800000u, sh = (uint32_t)(14 - e), r = mm & ((1u << sh) - 1u), hf = 1u << (sh - 1u);
        uint32_t hm = mm >> sh;
        hm += r > hf || (r == hf && (hm & 1u));
        return (uint16_t)(s | hm);
    }
    uint32_t h = s | (uint32_t)e << 10 | m >> 13;
    const uint32_t r = m & 0x1fffu;
    h += r > 0x1000u || (r == 0x1000u && (h & 1u));
    return (uint16_t)h;
}

/* ---------------------------------------------------------------- the pipelines */
static const VkDescriptorType TYPES[6] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                                          VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                          VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};
static VkDescriptorSetLayout g_dsl;
static VkPipelineLayout g_pl;
static void layout_init(void)
{
    VkDescriptorSetLayoutBinding lb[6];
    for (uint32_t i = 0; i < 6; i++)
        lb[i] = {i, TYPES[i], 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo lci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lci.bindingCount = 6;
    lci.pBindings = lb;
    CK(vkCreateDescriptorSetLayout(g_dev, &lci, nullptr, &g_dsl));
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    plci.setLayoutCount = 1;
    plci.pSetLayouts = &g_dsl;
    CK(vkCreatePipelineLayout(g_dev, &plci, nullptr, &g_pl));
}
static std::vector<uint32_t> spv_read(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
    {
        fprintf(stderr, "cannot read %s\n", path);
        exit(2);
    }
    std::vector<uint32_t> w;
    uint32_t x;
    while (fread(&x, 4, 1, f) == 1)
        w.push_back(x);
    fclose(f);
    return w;
}
/* 3 fresh pipelines (a new module each, no cache), the min time; keeps the last one if asked */
static double pipe_time(const std::vector<uint32_t> &code, double ms[3], VkPipeline *keep)
{
    double best = 1e30;
    for (int r = 0; r < 3; r++)
    {
        VkShaderModuleCreateInfo sci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        sci.codeSize = code.size() * 4;
        sci.pCode = code.data();
        VkShaderModule sm;
        CK(vkCreateShaderModule(g_dev, &sci, nullptr, &sm));
        VkComputePipelineCreateInfo cci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        cci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        cci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        cci.stage.module = sm;
        cci.stage.pName = "main";
        cci.layout = g_pl;
        VkPipeline p;
        const auto t0 = std::chrono::steady_clock::now();
        CK(vkCreateComputePipelines(g_dev, VK_NULL_HANDLE, 1, &cci, nullptr, &p));
        ms[r] = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        vkDestroyShaderModule(g_dev, sm, nullptr);
        best = std::min(best, ms[r]);
        if (keep && r == 2)
            *keep = p;
        else
            vkDestroyPipeline(g_dev, p, nullptr);
    }
    return best;
}

/* ---------------------------------------------------------------- one kernel's resources */
struct Side
{
    const char *name;
    VkPipeline p;
    Img state;
    Buf ubo, meter, rb; /* rb: the state image read back */
    VkDescriptorSet set;
};
static void side_init(Side &S, const char *name, VkPipeline p, const Img &src, const Img &hist, const Img &taa)
{
    S.name = name;
    S.p = p;
    const float zero[STATE_N] = {};
    S.state = img_make(VK_FORMAT_R32_SFLOAT, STATE_N, 1, VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, zero,
                       sizeof zero);
    S.ubo = buf_make(UBO_N * 4u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    uint32_t *w = (uint32_t *)S.ubo.p;
    for (uint32_t i = 0; i < UBO_N; i++) /* the chain's constants: anything, the kernel reads only its words */
        w[i] = 0x9e3779b9u * (i + 1u);
    S.meter = buf_make(METER_N * 4u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(S.meter.p, 0, METER_N * 4u);
    S.rb = buf_make(STATE_N * 4u, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dai.descriptorPool = g_dpool;
    dai.descriptorSetCount = 1;
    dai.pSetLayouts = &g_dsl;
    CK(vkAllocateDescriptorSets(g_dev, &dai, &S.set));
    const VkDescriptorImageInfo i0 = {VK_NULL_HANDLE, src.v, VK_IMAGE_LAYOUT_GENERAL},
                                i1 = {VK_NULL_HANDLE, S.state.v, VK_IMAGE_LAYOUT_GENERAL},
                                i4 = {VK_NULL_HANDLE, hist.v, VK_IMAGE_LAYOUT_GENERAL},
                                i5 = {VK_NULL_HANDLE, taa.v, VK_IMAGE_LAYOUT_GENERAL};
    const VkDescriptorBufferInfo b2 = {S.ubo.b, 0, VK_WHOLE_SIZE}, b3 = {S.meter.b, 0, VK_WHOLE_SIZE};
    VkWriteDescriptorSet wr[6];
    for (uint32_t j = 0; j < 6; j++)
    {
        wr[j] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        wr[j].dstSet = S.set;
        wr[j].dstBinding = j;
        wr[j].descriptorCount = 1;
        wr[j].descriptorType = TYPES[j];
    }
    wr[0].pImageInfo = &i0;
    wr[1].pImageInfo = &i1;
    wr[2].pBufferInfo = &b2;
    wr[3].pBufferInfo = &b3;
    wr[4].pImageInfo = &i4;
    wr[5].pImageInfo = &i5;
    vkUpdateDescriptorSets(g_dev, 6, wr, 0, nullptr);
}

/* ---------------------------------------------------------------- the frames */
enum Area
{
    NONE,
    DARK,   /* the lower 3/4 at 1e-6: under 1/16384 - N (and plock's count) under the gate, also the frame after */
    BRIGHT, /* the lower 3/4 at 0.6: over 0.125 - N under the gate, also the frame after */
    SPLIT,  /* the left 55 % 1.25 stops up for this frame: a median far off the centre, both ways */
    DROP,   /* the right 1/5 3 stops down for this frame: d clamped into bin 0, the frame after into bin 63 */
};
static const char *const AREA[5] = {"", "dark", "bright", "split", "drop"};
struct Frame
{
    float ds;      /* the whole frame's scale change, stops */
    float sd;      /* per-pixel noise, stops */
    Area area;
    uint32_t bits; /* word 27 (mode 0) */
    bool cut;      /* word 18: the CPU's reset */
};
static const uint32_t P = B_PEST, A = B_PAPPLY, L = B_PLOCK, D = B_FLK, M = B_MET;
static const Frame FRAMES[] = {
    {0.0f, 0.03f, NONE, P | D, false},          /*  0 a new state: reset; the last input is 0, nothing to compare */
    {0.0f, 0.03f, NONE, P | D, false},          /*  1 steady: g ~ 0, inside the 0.03-stop deadband */
    {0.05f, 0.03f, NONE, P | D, false},         /*  2 */
    {-0.05f, 0.04f, NONE, P | D, false},        /*  3 */
    {0.3f, 0.03f, NONE, P | D, false},          /*  4 */
    {-0.3f, 0.05f, NONE, P | D, false},         /*  5 */
    {0.0f, 0.02f, NONE, P, false},              /*  6 no diagnostic */
    {0.9f, 0.03f, NONE, P, false},              /*  7 a spike... */
    {-0.9f, 0.03f, NONE, P | D, false},         /*  8 ...that comes back */
    {0.0f, 0.07f, NONE, P | D, false},          /*  9 */
    {0.0f, 0.03f, DARK, P | D, false},          /* 10 N under the gate */
    {0.0f, 0.03f, DARK, P | D, false},          /* 11 */
    {0.0f, 0.03f, NONE, P | A | D, false},      /* 12 the last input dark: N under the gate */
    {0.05f, 0.03f, NONE, P | A | D, false},     /* 13 */
    {0.3f, 0.03f, NONE, P | A | D, false},      /* 14 applied: the exposure meter skips */
    {-0.3f, 0.03f, NONE, P | A | D, false},     /* 15 */
    {0.0f, 0.6f, NONE, P | A | D, false},       /* 16 q under the gate */
    {0.0f, 0.03f, NONE, P | A | D, false},      /* 17 against the noisy one: q under the gate */
    {0.0f, 0.03f, BRIGHT, P | A | D, false},    /* 18 N under the gate */
    {0.0f, 0.03f, NONE, P | A | D, false},      /* 19 the last input bright */
    {0.0f, 0.03f, SPLIT, P | A | D, false},     /* 20 two modes */
    {0.9f, 0.03f, NONE, P | A | D, false},      /* 21 */
    {-0.9f, 0.04f, NONE, P | A | D, false},     /* 22 */
    {0.0f, 0.03f, DROP, P | A | D, false},      /* 23 bin 0 */
    {0.0f, 0.03f, NONE, P | A | D, false},      /* 24 bin 63 */
    {0.0f, 0.03f, NONE, P | A | L | D, false},  /* 25 the gain lock */
    {0.3f, 0.03f, NONE, P | A | L | D, false},  /* 26 */
    {0.0f, 0.03f, NONE, P | L | D, false},      /* 27 */
    {0.0f, 0.03f, DARK, P | A | L | D, false},  /* 28 the lock's count under the gate */
    {0.0f, 0.03f, NONE, P | A | D, false},      /* 29 the last input dark: N under the gate */
    {0.0f, 0.03f, NONE, P | A | D, true},       /* 30 the CPU's reset: N and q pass, refused */
    {0.05f, 0.03f, NONE, P | A | D, false},     /* 31 */
    {-0.05f, 0.08f, NONE, P | A | D, false},    /* 32 */
    {0.3f, 0.1f, NONE, P | A | M, false},       /* 33 a k-meter frame: not estimated */
    {0.0f, 0.03f, NONE, A, false},              /* 34 no estimate at all (papply needs pest) */
    {-0.3f, 0.03f, NONE, P | A | D, false},     /* 35 against frame 33's input */
    {0.9f, 0.03f, NONE, P | A | D, false},      /* 36 */
    {-0.9f, 0.03f, NONE, P | A | D, false},     /* 37 */
    {-0.3f, 0.12f, NONE, P | D, false},         /* 38 */
    {0.05f, 0.03f, NONE, P | D, false},         /* 39 */
    {0.0f, 0.03f, SPLIT, P | A | D, false},     /* 40 */
    {0.0f, 0.03f, NONE, P | A, false},          /* 41 no diagnostic */
    {-0.05f, 0.03f, NONE, P | A | D, false},    /* 42 */
};
static const int NF = (int)(sizeof FRAMES / sizeof FRAMES[0]);

/* the base picture: luminance 2^-9 .. 2^-4.5 in smooth waves and a fixed texture, pillarbox bars (0) and lamps (2.0) */
static std::vector<float> g_l0, g_tint;
static std::vector<uint8_t> g_kind; /* 0 lit, 1 bar, 2 lamp */
static void base_init(void)
{
    std::mt19937 rng(1218);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    g_l0.resize((size_t)W * H), g_tint.resize((size_t)W * H * 3u), g_kind.resize((size_t)W * H);
    for (uint32_t y = 0; y < H; y++)
        for (uint32_t x = 0; x < W; x++)
        {
            const size_t i = (size_t)y * W + x;
            const float wv = 0.5f + 0.25f * sinf(0.05f * (float)x) + 0.25f * cosf(0.07f * (float)y + 0.013f * (float)x);
            g_l0[i] = exp2f(std::clamp(-9.0f + 4.5f * wv + 0.6f * (U(rng) - 0.5f), -9.0f, -4.5f));
            for (int c = 0; c < 3; c++)
                g_tint[3 * i + (size_t)c] = 0.85f + 0.3f * U(rng);
            g_kind[i] = (x < W * 6u / 100u || x >= W * 94u / 100u) ? 1u : (U(rng) < 0.02f ? 2u : 0u);
        }
}
static void make_frame(const Frame &fr, float S, std::mt19937 &rng, float *rgba)
{
    std::normal_distribution<float> N(0.0f, 1.0f);
    for (uint32_t y = 0; y < H; y++)
        for (uint32_t x = 0; x < W; x++)
        {
            const size_t i = (size_t)y * W + x;
            float e = S + fr.sd * N(rng);
            if (fr.area == SPLIT && x < W * 55u / 100u)
                e += 1.25f;
            if (fr.area == DROP && x >= W * 4u / 5u)
                e -= 3.0f;
            float l = g_l0[i] * exp2f(e);
            if (fr.area == DARK && y >= H / 4u)
                l = 1e-6f;
            if (fr.area == BRIGHT && y >= H / 4u)
                l = 0.6f;
            if (g_kind[i] == 1u)
                l = 0.0f;
            else if (g_kind[i] == 2u)
                l = 2.0f;
            for (int c = 0; c < 3; c++)
                rgba[4 * i + (size_t)c] = l * g_tint[3 * i + (size_t)c];
            rgba[4 * i + 3] = 1.0f;
        }
}

static float fbits(uint32_t u)
{
    float f;
    memcpy(&f, &u, 4);
    return f;
}
static uint32_t ubits(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
/* old vs new, bit for bit: one check per frame and resource; the first words that differ are printed */
static void compare(int f, const char *what, const void *a, const void *b, size_t n)
{
    g_checks++;
    if (memcmp(a, b, n * 4u) == 0)
        return;
    g_fail++;
    const uint32_t *x = (const uint32_t *)a, *y = (const uint32_t *)b;
    size_t nd = 0;
    for (size_t i = 0; i < n; i++)
        if (x[i] != y[i])
        {
            if (nd < 8)
                fprintf(stderr, "FAIL frame %d %s[%zu]: old 0x%08x (%.9g) new 0x%08x (%.9g)\n", f, what, i, x[i],
                        fbits(x[i]), y[i], fbits(y[i]));
            nd++;
        }
    fprintf(stderr, "FAIL frame %d %s: %zu of %zu words differ\n", f, what, nd, n);
}

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "usage: f4_exp_merge_test <old.spv> <new.spv> [cine1.spv]\n");
        return 2;
    }
    setvbuf(stdout, nullptr, _IOLBF, 0); /* the frame lines and the FAIL lines in order */
    gpu_init();
    layout_init();

    /* vkCreateComputePipelines: cine1's, the old and the new kernel */
    const std::vector<uint32_t> old_spv = spv_read(argv[1]), new_spv = spv_read(argv[2]);
    VkPipeline p_old = VK_NULL_HANDLE, p_new = VK_NULL_HANDLE;
    double ms[3];
    if (argc > 3)
    {
        const std::vector<uint32_t> c1 = spv_read(argv[3]);
        const double t = pipe_time(c1, ms, nullptr);
        printf("  vkCreateComputePipelines cine1 (4b3de6b): %7.1f ms min of %.1f / %.1f / %.1f (%zu SPIR-V words)\n", t,
               ms[0], ms[1], ms[2], c1.size());
    }
    double t = pipe_time(old_spv, ms, &p_old);
    printf("  vkCreateComputePipelines old (608fb3e):   %7.1f ms min of %.1f / %.1f / %.1f (%zu SPIR-V words)\n", t, ms[0],
           ms[1], ms[2], old_spv.size());
    t = pipe_time(new_spv, ms, &p_new);
    printf("  vkCreateComputePipelines new:             %7.1f ms min of %.1f / %.1f / %.1f (%zu SPIR-V words)\n", t, ms[0],
           ms[1], ms[2], new_spv.size());
    printf("  (lavapipe's LLVM, an ASan build: a hint for the console's compiler, not a measurement of it)\n");

    /* the shared inputs: the game's colour (rewritten every frame), the history, the TAA output */
    base_init();
    std::vector<float> rgba((size_t)W * H * 4u, 0.0f);
    const Img src = img_make(VK_FORMAT_R32G32B32A32_SFLOAT, W, H, VK_IMAGE_USAGE_SAMPLED_BIT, rgba.data(), rgba.size() * 4u);
    std::vector<float> hv((size_t)HW * HH * 4u);
    for (uint32_t y = 0; y < HH; y++)
        for (uint32_t x = 0; x < HW; x++)
        {
            const float m = 0.1f + 0.4f * (0.5f + 0.5f * sinf(0.09f * (float)x + 0.04f * (float)y)); /* mu-law */
            float *c = &hv[((size_t)y * HW + x) * 4u];
            c[0] = m, c[1] = m * 0.95f, c[2] = m * 1.05f, c[3] = 1.0f;
        }
    const Img hist = img_make(VK_FORMAT_R32G32B32A32_SFLOAT, HW, HH, VK_IMAGE_USAGE_SAMPLED_BIT, hv.data(), hv.size() * 4u);
    std::vector<uint16_t> tv((size_t)W * H * 4u);
    for (size_t i = 0; i < (size_t)W * H; i++)
    {
        const float l = g_kind[i] == 1u ? 0.0f : g_kind[i] == 2u ? 2.0f : g_l0[i] * 1.07f;
        for (int c = 0; c < 3; c++)
            tv[4 * i + (size_t)c] = to_half(l * g_tint[3 * i + (size_t)c]);
        tv[4 * i + 3] = to_half(1.0f);
    }
    const Img taa = img_make(VK_FORMAT_R16G16B16A16_SFLOAT, W, H, VK_IMAGE_USAGE_STORAGE_BIT, tv.data(), tv.size() * 2u);
    Buf srcst = buf_make((VkDeviceSize)W * H * 16u, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);

    Side sd[2];
    side_init(sd[0], "old", p_old, src, hist, taa);
    side_init(sd[1], "new", p_new, src, hist, taa);

    std::mt19937 rng(77);
    float S = 0.0f;
    int n_diag = 0, n_real = 0, n_ok = 0, n_nn = 0, n_q = 0, n_rs = 0, n_lock = 0, n_lock_ok = 0, n_apply = 0, n_pre = 0,
        n_dr = 0, n_skip = 0;
    std::set<int> bins;
    printf("  fr bits   scale  noise area   | g (stops)  q     N      pre    ok | tex7   ps      ph pp      pb      | w18 "
           "w21    w22     w27\n");
    for (int f = 0; f < NF; f++)
    {
        const Frame &fr = FRAMES[f];
        S += fr.ds;
        make_frame(fr, S, rng, (float *)srcst.p);
        for (Side &s : sd) /* the CPU's words, as fsr4_f4.inc writes them for the block's next use */
        {
            uint32_t *w = (uint32_t *)s.ubo.p;
            w[18] = fr.cut ? 1u : 0u;
            w[21] = ubits(1.0f);
            w[22] = ubits(1.0f);
            w[26] = BUILD;
            w[27] = fr.bits;
            w[31] = 500u + (uint32_t)f; /* the ring wraps at 512 */
        }
        VkCommandBuffer cb = cb_begin();
        barrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                VK_ACCESS_TRANSFER_WRITE_BIT);
        img_copy_in(cb, src, srcst);
        barrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                VK_ACCESS_SHADER_READ_BIT);
        for (const Side &s : sd)
        {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, s.p);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, g_pl, 0, 1, &s.set, 0, nullptr);
            vkCmdDispatch(cb, 1, 1, 1);
        }
        barrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_HOST_BIT, VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_HOST_READ_BIT);
        for (const Side &s : sd)
        {
            VkBufferImageCopy rg{};
            rg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            rg.imageExtent = {STATE_N, 1, 1};
            vkCmdCopyImageToBuffer(cb, s.state.i, VK_IMAGE_LAYOUT_GENERAL, s.rb.b, 1, &rg);
        }
        barrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                VK_ACCESS_HOST_READ_BIT);
        cb_end(cb);

        compare(f, "state", sd[0].rb.p, sd[1].rb.p, STATE_N);
        compare(f, "ubo", sd[0].ubo.p, sd[1].ubo.p, UBO_N);
        compare(f, "meter", sd[0].meter.p, sd[1].meter.p, METER_N);

        /* what the (old) kernel did: the ring's g, q, pre, N with the diagnostic; the state; its words */
        const float *st = (const float *)sd[0].rb.p, *ml = (const float *)sd[0].meter.p;
        const uint32_t *w = (const uint32_t *)sd[0].ubo.p;
        const bool pest = fr.bits & B_PEST, lock = fr.bits & B_PLOCK, apply = pest && (fr.bits & B_PAPPLY),
                   diag = fr.bits & B_FLK, met = fr.bits & B_MET, reset = f == 0 || fr.cut;
        char flags[7] = {pest ? 'P' : '-', apply ? 'A' : '-', lock ? 'L' : '-', diag ? 'D' : '-', met ? 'M' : '-',
                         fr.cut ? 'C' : '-', 0};
        char est[96] = "    (no diagnostic this frame)                ";
        if (diag)
        {
            const uint32_t b = FLK_BASE + ((500u + (uint32_t)f) % FLK_N) * FLK_STRIDE;
            const float pg = ml[b + 11u], pq = ml[b + 12u], pre = ml[b + 13u], pn = ml[b + 14u];
            CHECK(ml[b + 10u] == 1.0f && ubits(ml[b]) == 500u + (uint32_t)f, "frame %d: the ring's entry", f);
            bool ok = false;
            n_diag++;
            if (pest && pg != -99.0f)
                n_real++;
            if (pest && lock)
            {
                ok = pn >= (float)PRE_MIN_N && !reset;
                n_lock++, n_lock_ok += ok;
            }
            else if (pest)
            {
                ok = pn >= (float)PRE_MIN_N && pq >= PRE_MIN_Q && !reset;
                if (ok)
                    n_ok++, bins.insert((int)floorf((pg + 2.0f) * 16.0f));
                else if (pn < (float)PRE_MIN_N)
                    n_nn++;
                else if (pq < PRE_MIN_Q)
                    n_q++;
                else
                    n_rs++;
                /* texel 11 = the g used: this frame's g when the gate passed and it is outside the deadband */
                const float dr = ok && !met && fabsf(pg) > 0.03f ? pg : 0.0f;
                CHECK(ubits(st[11]) == ubits(dr), "frame %d: texel 11 %g, the ring says g %g ok %d", f, st[11], pg, ok);
            }
            snprintf(est, sizeof est, "%+9.4f  %.3f %5.0f  %.4f %d ", pg, pq, pn, pre, ok);
        }
        if (pest && !lock && st[11] != 0.0f)
            n_dr++;
        if (apply)
        {
            n_apply++;
            n_pre += st[7] != 1.0f;
            n_skip += !lock && st[7] != 1.0f && fabsf(log2f(st[7])) > 0.05f;
        }
        printf("  %2d %s %+5.2f  %.2f  %-6s | %s | %.4f %+.4f %2.0f %+.4f %+.4f | %u   %.4f %+.4f %08x\n", f, flags, S,
               fr.sd, AREA[fr.area], est, st[7], st[8], st[9], st[10], st[11], w[18], fbits(w[21]), fbits(w[22]), w[27]);
    }

    /* the estimate was exercised: not a pass on a path never taken */
    printf("  diagnostic frames %d (g estimated on %d); fx2: pok true %d, false %d (N %d, q %d, reset %d); texel 11 used on "
           "%d frames; median bins %zu distinct\n",
           n_diag, n_real, n_ok, n_nn + n_q + n_rs, n_nn, n_q, n_rs, n_dr, bins.size());
    printf("  plock frames %d (pok %d); papply frames %d (pre != 1 on %d, meter skipped on ~%d)\n", n_lock, n_lock_ok,
           n_apply, n_pre, n_skip);
    CHECK(n_real >= NF / 2, "g estimated on %d frames", n_real);
    CHECK(n_ok >= 12, "pok true on %d frames", n_ok);
    CHECK(n_nn >= 3 && n_q >= 2 && n_rs >= 1, "pok false: N %d, q %d, reset %d frames", n_nn, n_q, n_rs);
    CHECK(n_dr >= 6, "texel 11 (the g used) nonzero on %d frames", n_dr);
    CHECK(bins.size() >= 5, "the median in %zu distinct bins", bins.size());
    CHECK(n_lock >= 3 && n_lock_ok >= 2 && n_lock_ok < n_lock, "plock: %d frames, pok on %d", n_lock, n_lock_ok);
    CHECK(n_apply >= 10 && n_pre >= 3, "papply: %d frames, pre != 1 on %d", n_apply, n_pre);

    for (Side &s : sd)
        buf_free(s.ubo), buf_free(s.meter), buf_free(s.rb);
    buf_free(srcst);
    printf("f4_exp_merge_test: %d frames, %d checks, %d failed\n", NF, g_checks, g_fail);
    return g_fail ? 1 : 0;
}
