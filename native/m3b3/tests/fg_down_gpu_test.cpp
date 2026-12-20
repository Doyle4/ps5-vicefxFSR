// fg_down_gpu_test.cpp - MOTION's pass 0 (mvfg.comp, the words of mvfg_spv_f4i.h: MOTION beside FSR4) on Mesa's CPU
// Vulkan driver (lavapipe), against fg_down.h (option C, THIET-KE-FGC-1440-1217.md):
//   A. a 2560x1440 source taken down to the 1920x1080 ring (pc.half_ = (2560 << 16) | 1440): every word of the slot
//      equals the CPU mirror built from fg_down.h (the winner's depth bit for bit, its motion rescaled and packed as
//      half floats); tags 9 (NaN / Inf) and 11 (long) equal the mirror's counts; the frame tag; the other two slots and
//      the rest of the tags untouched.
//   B. a 1920x1080 and a 1280x720 source with half_ 0: the plain copy (NaN / Inf -> the -10000 marker), and with
//      --check <old pass 0 .spv> the pass before option C writes the same buffer and tags, byte for byte.
//   C. stale bit 2 (tag only): no texel written, half_ set or not.
// usage: fg_down_gpu_test <pass0.spv> [--check <pass0-before.spv>]
#include "../fg_down.h"
#include <vulkan/vulkan.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define CK(x)                                                                      \
    do                                                                             \
    {                                                                              \
        VkResult r_ = (x);                                                         \
        if (r_ != VK_SUCCESS)                                                      \
        {                                                                          \
            fprintf(stderr, "%s:%d: %s -> %d\n", __FILE__, __LINE__, #x, (int)r_); \
            exit(1);                                                               \
        }                                                                          \
    } while (0)

static const uint32_t RW = 1920, RH = 1080, RN = RW * RH; /* MOTION's ring beside FSR4 (mvfg_spv_f4i.h) */
static const uint32_t TAGS = 256;
static const uint32_t FILL = 0xa5a5a5a5u; /* what the buffers hold before a dispatch: an untouched word keeps it */

struct PushM /* mvfg.inc fg_push */
{
    uint32_t seq, ntimes;
    float t0, t1, t;
    uint32_t half_, hud_mask, stale, rw, rh;
    float s, vib, con;
};

static int g_checks = 0, g_failed = 0;
#define CHECK(c, what)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_failed++;                                                                                                \
            printf("FAILED line %d: %s\n", __LINE__, what);                                                            \
        }                                                                                                              \
    } while (0)

/* ---------------------------------------------------------------- Vulkan (as shadow_fg_test.cpp) */
static VkDevice dev;
static VkPhysicalDevice pd;
static VkQueue queue;
static uint32_t qfam;
static VkCommandPool pool;
static VkDescriptorPool dpool;

static bool read_file(const std::string &p, std::vector<char> &d)
{
    FILE *f = fopen(p.c_str(), "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    const size_t n = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    d.resize(n);
    const bool ok = !n || fread(d.data(), 1, n, f) == n;
    fclose(f);
    return ok;
}
static uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags want)
{
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(pd, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want)
            return i;
    fprintf(stderr, "no memory type\n");
    exit(1);
}
struct Buf
{
    VkBuffer b;
    VkDeviceMemory m;
    void *p;
    size_t n;
};
static Buf make_buf(size_t n)
{
    Buf r{};
    r.n = n;
    VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    ci.size = n;
    ci.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    CK(vkCreateBuffer(dev, &ci, nullptr, &r.b));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(dev, r.b, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    CK(vkAllocateMemory(dev, &ai, nullptr, &r.m));
    CK(vkBindBufferMemory(dev, r.b, r.m, 0));
    CK(vkMapMemory(dev, r.m, 0, VK_WHOLE_SIZE, 0, &r.p));
    memset(r.p, 0, n);
    return r;
}
static void free_buf(Buf &b)
{
    vkUnmapMemory(dev, b.m);
    vkDestroyBuffer(dev, b.b, nullptr);
    vkFreeMemory(dev, b.m, nullptr);
}
struct Img
{
    VkImage i;
    VkDeviceMemory m;
    VkImageView v;
    uint32_t w, h, bpp;
};
static VkCommandBuffer begin()
{
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = pool;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = 1;
    VkCommandBuffer cb;
    CK(vkAllocateCommandBuffers(dev, &ai, &cb));
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CK(vkBeginCommandBuffer(cb, &bi));
    return cb;
}
static void submit(VkCommandBuffer cb)
{
    CK(vkEndCommandBuffer(cb));
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cb;
    CK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
    CK(vkQueueWaitIdle(queue));
    vkFreeCommandBuffers(dev, pool, 1, &cb);
}
static Img make_img(VkFormat f, uint32_t w, uint32_t h, uint32_t bpp)
{
    Img r{};
    r.w = w, r.h = h, r.bpp = bpp;
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = f;
    ci.extent = {w, h, 1};
    ci.mipLevels = 1;
    ci.arrayLayers = 1;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    CK(vkCreateImage(dev, &ci, nullptr, &r.i));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(dev, r.i, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = mem_type(mr.memoryTypeBits, 0);
    CK(vkAllocateMemory(dev, &ai, nullptr, &r.m));
    CK(vkBindImageMemory(dev, r.i, r.m, 0));
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = r.i;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = f;
    vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    CK(vkCreateImageView(dev, &vi, nullptr, &r.v));
    VkCommandBuffer cb = begin();
    VkImageMemoryBarrier ib{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    ib.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ib.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    ib.srcQueueFamilyIndex = ib.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib.image = r.i;
    ib.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    ib.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                         &ib);
    submit(cb);
    return r;
}
static void free_img(Img &im)
{
    vkDestroyImageView(dev, im.v, nullptr);
    vkDestroyImage(dev, im.i, nullptr);
    vkFreeMemory(dev, im.m, nullptr);
}
static void upload(Img &im, const void *data)
{
    const size_t n = (size_t)im.w * im.h * im.bpp;
    Buf s = make_buf(n);
    memcpy(s.p, data, n);
    VkCommandBuffer cb = begin();
    VkBufferImageCopy c{};
    c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    c.imageExtent = {im.w, im.h, 1};
    vkCmdCopyBufferToImage(cb, s.b, im.i, VK_IMAGE_LAYOUT_GENERAL, 1, &c);
    submit(cb);
    free_buf(s);
}
struct Pass
{
    VkDescriptorSetLayout dsl;
    VkPipelineLayout pl;
    VkPipeline p;
};
static const VkDescriptorType P0_TYPES[4] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                                             VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
static bool make_pass(Pass &r, const std::string &spv)
{
    std::vector<char> code;
    if (!read_file(spv, code) || code.empty())
        return false;
    VkDescriptorSetLayoutBinding b[4];
    for (uint32_t i = 0; i < 4; i++)
        b[i] = {i, P0_TYPES[i], 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo dci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dci.bindingCount = 4;
    dci.pBindings = b;
    CK(vkCreateDescriptorSetLayout(dev, &dci, nullptr, &r.dsl));
    VkPushConstantRange pr{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(PushM)};
    VkPipelineLayoutCreateInfo pci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pci.setLayoutCount = 1;
    pci.pSetLayouts = &r.dsl;
    pci.pushConstantRangeCount = 1;
    pci.pPushConstantRanges = &pr;
    CK(vkCreatePipelineLayout(dev, &pci, nullptr, &r.pl));
    VkShaderModuleCreateInfo sci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    sci.codeSize = code.size();
    sci.pCode = (const uint32_t *)code.data();
    VkShaderModule sm;
    CK(vkCreateShaderModule(dev, &sci, nullptr, &sm));
    VkComputePipelineCreateInfo cci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    cci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    cci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cci.stage.module = sm;
    cci.stage.pName = "main";
    cci.layout = r.pl;
    CK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cci, nullptr, &r.p));
    vkDestroyShaderModule(dev, sm, nullptr);
    return true;
}
static VkDescriptorSet make_set(Pass &ps, Img &mv, Img &dp, Buf &snap, Buf &tags)
{
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    ai.descriptorPool = dpool;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &ps.dsl;
    VkDescriptorSet s;
    CK(vkAllocateDescriptorSets(dev, &ai, &s));
    VkDescriptorImageInfo ii[2] = {{VK_NULL_HANDLE, mv.v, VK_IMAGE_LAYOUT_GENERAL}, {VK_NULL_HANDLE, dp.v, VK_IMAGE_LAYOUT_GENERAL}};
    VkDescriptorBufferInfo bi[2] = {{snap.b, 0, VK_WHOLE_SIZE}, {tags.b, 0, VK_WHOLE_SIZE}};
    VkWriteDescriptorSet w[4];
    for (uint32_t i = 0; i < 4; i++)
    {
        w[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w[i].dstSet = s;
        w[i].dstBinding = i;
        w[i].descriptorCount = 1;
        w[i].descriptorType = P0_TYPES[i];
        if (i < 2)
            w[i].pImageInfo = &ii[i];
        else
            w[i].pBufferInfo = &bi[i - 2];
    }
    vkUpdateDescriptorSets(dev, 4, w, 0, nullptr);
    return s;
}
static void gpu_init()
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
        exit(1);
    }
    std::vector<VkPhysicalDevice> pds(n);
    vkEnumeratePhysicalDevices(inst, &n, pds.data());
    pd = pds[0];
    uint32_t qn = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, nullptr);
    std::vector<VkQueueFamilyProperties> qf(qn);
    vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, qf.data());
    for (qfam = 0; qfam < qn && !(qf[qfam].queueFlags & VK_QUEUE_COMPUTE_BIT); qfam++)
        ;
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = qfam;
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;
    VkPhysicalDeviceFeatures feats{};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    dci.pEnabledFeatures = &feats;
    CK(vkCreateDevice(pd, &dci, nullptr, &dev));
    vkGetDeviceQueue(dev, qfam, 0, &queue);
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpi.queueFamilyIndex = qfam;
    CK(vkCreateCommandPool(dev, &cpi, nullptr, &pool));
    VkDescriptorPoolSize ps[2] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 64}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 64}};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = 32;
    dpi.poolSizeCount = 2;
    dpi.pPoolSizes = ps;
    CK(vkCreateDescriptorPool(dev, &dpi, nullptr, &dpool));
}

/* ---------------------------------------------------------------- half floats (round to nearest even) */
static uint16_t to_half(float f)
{
    uint32_t x;
    memcpy(&x, &f, 4);
    const uint32_t sign = (x >> 16) & 0x8000u;
    if ((x & 0x7f800000u) == 0x7f800000u)
        return (uint16_t)(sign | 0x7c00u | ((x & 0x7fffffu) ? 0x200u : 0u));
    int e = (int)((x >> 23) & 0xff) - 127 + 15;
    uint32_t m = x & 0x7fffffu;
    if (e >= 31)
        return (uint16_t)(sign | 0x7c00u);
    if (e <= 0)
    {
        if (e < -10)
            return (uint16_t)sign;
        m |= 0x800000u;
        const int s = 14 - e;
        uint32_t h = m >> s;
        const uint32_t rem = m & ((1u << s) - 1u), half = 1u << (s - 1);
        if (rem > half || (rem == half && (h & 1u)))
            h++;
        return (uint16_t)(sign | h);
    }
    uint32_t h = ((uint32_t)e << 10) | (m >> 13);
    const uint32_t rem = m & 0x1fffu;
    if (rem > 0x1000u || (rem == 0x1000u && (h & 1u)))
        h++;
    return (uint16_t)(sign | h);
}
static float from_half(uint16_t h)
{
    const uint32_t sign = (uint32_t)(h & 0x8000u) << 16;
    const uint32_t e = (h >> 10) & 0x1fu, m = h & 0x3ffu;
    uint32_t x;
    if (e == 0x1f)
        x = sign | 0x7f800000u | (m << 13);
    else if (e == 0)
    {
        if (m == 0)
            x = sign;
        else
        {
            int ee = -1;
            uint32_t mm = m;
            do
            {
                ee++;
                mm <<= 1;
            } while (!(mm & 0x400u));
            x = sign | ((uint32_t)(127 - 15 - ee) << 23) | ((mm & 0x3ffu) << 13);
        }
    }
    else
        x = sign | ((e + 127u - 15u) << 23) | (m << 13);
    float f;
    memcpy(&f, &x, 4);
    return f;
}
static uint32_t fbits(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
static float bfloat(uint32_t u)
{
    float f;
    memcpy(&f, &u, 4);
    return f;
}

/* ---------------------------------------------------------------- the synthetic game images */
static uint32_t hash3(uint32_t x, uint32_t y, uint32_t s)
{
    uint64_t z = ((uint64_t)x * 0x9e3779b97f4a7c15ull) ^ ((uint64_t)y * 0xbf58476d1ce4e5b9ull) ^ ((uint64_t)s << 7);
    z ^= z >> 31;
    z *= 0x94d049bb133111ebull;
    z ^= z >> 29;
    return (uint32_t)z;
}
struct Src
{
    uint32_t w, h;
    std::vector<uint32_t> mv; /* RG16F, two halves a texel */
    std::vector<uint32_t> d;  /* R32F bits */
};
static Src make_src(uint32_t w, uint32_t h, uint32_t seed)
{
    Src s;
    s.w = w;
    s.h = h;
    s.mv.resize((size_t)w * h);
    s.d.resize((size_t)w * h);
    const float qnan = std::nanf("");
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++)
        {
            const uint32_t r = hash3(x, y, seed);
            /* depth: a hashed field, one-texel-wide near columns / rows, the sky (0) at the top, NaN / +Inf specks */
            float d = 0.01f + 0.49f * (float)(r & 0xffffu) / 65535.0f;
            if (x % 37u == 5u || y % 41u == 3u)
                d = 0.9f;
            if (y < 64u)
                d = 0.0f;
            if ((r >> 20) % 997u == 3u)
                d = qnan;
            if ((r >> 20) % 997u == 7u)
                d = INFINITY;
            if ((r >> 20) % 997u == 11u)
                d = -INFINITY;
            /* motion: a ramp with hashed jitter, the sky's -10000 marker, a patch longer than the source is wide,
             * NaN / Inf specks */
            float mx = ((float)(x % 211u) - 105.0f) * 0.37f + (float)((r >> 4) & 0xffu) / 64.0f;
            float my = ((float)(y % 157u) - 78.0f) * 0.21f - (float)((r >> 12) & 0xffu) / 128.0f;
            if (y < 64u)
                mx = my = -10000.0f;
            if (x >= w - 300u && x < w - 200u && y >= h - 300u && y < h - 200u)
            {
                mx = 3000.0f + (float)(x % 50u) * 10.0f;
                my = 500.0f;
            }
            uint16_t hx = to_half(mx), hy = to_half(my);
            if ((r >> 8) % 1009u == 5u)
                hx = 0x7e00u; /* NaN */
            if ((r >> 8) % 1009u == 9u)
                hy = 0x7c00u; /* +Inf */
            if ((r >> 8) % 1009u == 13u)
                hx = 0xfc00u; /* -Inf */
            s.mv[(size_t)y * w + x] = (uint32_t)hx | ((uint32_t)hy << 16);
            s.d[(size_t)y * w + x] = fbits(d);
        }
    return s;
}

/* the mirror of pass 0 from fg_down.h: ring texel -> snapshot word pair, plus the bad / long counts */
static void mirror(const Src &s, uint32_t rw, uint32_t rh, bool down, std::vector<uint32_t> &out, uint32_t *nbad,
                   uint32_t *nlong)
{
    out.assign((size_t)RN * 2u, 0u);
    *nbad = *nlong = 0;
    for (uint32_t oy = 0; oy < rh; oy++)
        for (uint32_t ox = 0; ox < rw; ox++)
        {
            uint32_t qx = ox, qy = oy;
            if (down)
            {
                const uint32_t x0 = fg_down_lo(ox, s.w, rw), x1 = fg_down_hi(ox, s.w, rw);
                const uint32_t y0 = fg_down_lo(oy, s.h, rh), y1 = fg_down_hi(oy, s.h, rh);
                const uint32_t tx[4] = {x0, x1, x0, x1}, ty[4] = {y0, y0, y1, y1};
                float d[4];
                for (int i = 0; i < 4; i++)
                    d[i] = bfloat(s.d[(size_t)ty[i] * s.w + tx[i]]);
                const int win = fg_down_win(d);
                qx = tx[win];
                qy = ty[win];
            }
            const uint32_t m = s.mv[(size_t)qy * s.w + qx];
            float mv[2] = {from_half((uint16_t)(m & 0xffffu)), from_half((uint16_t)(m >> 16))};
            int bad, lng;
            fg_down_mv(mv, down ? s.w : rw, rw, &bad, &lng);
            *nbad += (uint32_t)bad;
            *nlong += (uint32_t)lng;
            uint32_t packed;
            if (!down && !bad)
                packed = m; /* half -> float -> half is exact for every finite half */
            else
                packed = (uint32_t)to_half(mv[0]) | ((uint32_t)to_half(mv[1]) << 16);
            const size_t i = ((size_t)oy * RW + ox) * 2u;
            out[i] = packed;
            out[i + 1] = s.d[(size_t)qy * s.w + qx];
        }
}

struct Run
{
    std::vector<uint32_t> snap, tags;
};
static Run run_pass(Pass &ps, const Src &s, uint32_t seq, uint32_t rw, uint32_t rh, uint32_t half_, uint32_t stale)
{
    Img mv = make_img(VK_FORMAT_R16G16_SFLOAT, s.w, s.h, 4), dp = make_img(VK_FORMAT_R32_SFLOAT, s.w, s.h, 4);
    upload(mv, s.mv.data());
    upload(dp, s.d.data());
    Buf snap = make_buf((size_t)RN * 8u * 3u), tags = make_buf(TAGS * 4u);
    for (size_t i = 0; i < (size_t)RN * 2u * 3u; i++)
        ((uint32_t *)snap.p)[i] = FILL;
    for (uint32_t i = 0; i < TAGS; i++)
        ((uint32_t *)tags.p)[i] = (i == 9u || i == 11u) ? 0u : FILL;
    VkDescriptorSet set = make_set(ps, mv, dp, snap, tags);
    PushM pc{};
    pc.seq = seq;
    pc.rw = rw;
    pc.rh = rh;
    pc.s = 3840.0f / (float)rw;
    pc.half_ = half_;
    pc.stale = stale;
    VkCommandBuffer cb = begin();
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, ps.p);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, ps.pl, 0, 1, &set, 0, nullptr);
    vkCmdPushConstants(cb, ps.pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pc), &pc);
    vkCmdDispatch(cb, (rw + 7u) / 8u, (rh + 7u) / 8u, 1);
    submit(cb);
    Run r;
    r.snap.assign((const uint32_t *)snap.p, (const uint32_t *)snap.p + (size_t)RN * 2u * 3u);
    r.tags.assign((const uint32_t *)tags.p, (const uint32_t *)tags.p + TAGS);
    free_buf(snap);
    free_buf(tags);
    free_img(mv);
    free_img(dp);
    return r;
}

/* the slot's words against the mirror; the other slots and tags untouched */
static void check_run(const char *name, const Run &r, const Src &s, uint32_t seq, uint32_t rw, uint32_t rh, bool down)
{
    std::vector<uint32_t> want;
    uint32_t nbad, nlong;
    mirror(s, rw, rh, down, want, &nbad, &nlong);
    const uint32_t slot = (seq + 1u) % 3u;
    size_t wrong = 0, first = (size_t)-1, outside = 0;
    for (uint32_t sl = 0; sl < 3; sl++)
        for (uint32_t y = 0; y < RH; y++)
            for (uint32_t x = 0; x < RW; x++)
            {
                const size_t i = ((size_t)y * RW + x) * 2u, g = (size_t)sl * RN * 2u + i;
                if (sl == slot && x < rw && y < rh)
                {
                    if (r.snap[g] != want[i] || r.snap[g + 1] != want[i + 1])
                    {
                        if (!wrong)
                            first = i / 2u;
                        wrong++;
                    }
                }
                else if (r.snap[g] != FILL || r.snap[g + 1] != FILL)
                    outside++;
            }
    char what[256];
    snprintf(what, sizeof(what), "%s: %zu of %u texels differ from the mirror (first at %zu,%zu)", name, wrong, rw * rh,
             first == (size_t)-1 ? 0 : first % RW, first == (size_t)-1 ? 0 : first / RW);
    CHECK(wrong == 0, what);
    if (wrong && first != (size_t)-1)
    {
        const size_t g = (size_t)slot * RN * 2u + first * 2u;
        printf("  got %08x %08x want %08x %08x\n", r.snap[g], r.snap[g + 1], want[first * 2u], want[first * 2u + 1]);
    }
    snprintf(what, sizeof(what), "%s: %zu words written outside the slot's %ux%u", name, outside, rw, rh);
    CHECK(outside == 0, what);
    snprintf(what, sizeof(what), "%s: tag 9 (NaN / Inf) %u, want %u", name, r.tags[9], nbad);
    CHECK(r.tags[9] == nbad, what);
    snprintf(what, sizeof(what), "%s: tag 11 (long) %u, want %u", name, r.tags[11], nlong);
    CHECK(r.tags[11] == nlong, what);
    snprintf(what, sizeof(what), "%s: the frame tag %#x, want %#x", name, r.tags[slot], seq + 1u);
    CHECK(r.tags[slot] == seq + 1u, what);
    for (uint32_t i = 0; i < TAGS; i++)
        if (i != slot && i != 9u && i != 11u)
        {
            snprintf(what, sizeof(what), "%s: tag %u touched (%#x)", name, i, r.tags[i]);
            CHECK(r.tags[i] == FILL, what);
        }
    printf("%s: %u texels, NaN/Inf %u, long %u\n", name, rw * rh, nbad, nlong);
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: fg_down_gpu_test <pass0.spv> [--check <pass0-before.spv>]\n");
        return 2;
    }
    const char *before = argc >= 4 && !strcmp(argv[2], "--check") ? argv[3] : nullptr;
    gpu_init();
    Pass p0{}, p0old{};
    if (!make_pass(p0, argv[1]))
    {
        fprintf(stderr, "cannot read %s\n", argv[1]);
        return 2;
    }
    if (before && !make_pass(p0old, before))
    {
        fprintf(stderr, "cannot read %s\n", before);
        return 2;
    }

    /* A: 2560x1440 taken down to the ring */
    {
        const Src s = make_src(2560, 1440, 1);
        for (uint32_t seq : {1000u, 1001u, 1002u})
        {
            const Run r = run_pass(p0, s, seq, RW, RH, (2560u << 16) | 1440u, 0u);
            char name[64];
            snprintf(name, sizeof(name), "A 2560x1440 -> 1920x1080 seq %u", seq);
            check_run(name, r, s, seq, RW, RH, true);
        }
        const Src s2 = make_src(2304, 1296, 2);
        const Run r2 = run_pass(p0, s2, 77u, RW, RH, (2304u << 16) | 1296u, 0u);
        check_run("A 2304x1296 -> 1920x1080", r2, s2, 77u, RW, RH, true);
    }
    /* B: a source within the ring, half_ 0 - the plain copy, and the pass before option C byte for byte */
    {
        struct Sz
        {
            uint32_t w, h;
        };
        for (Sz z : {Sz{1920, 1080}, Sz{1280, 720}})
        {
            const Src s = make_src(z.w, z.h, 3 + z.w);
            const Run r = run_pass(p0, s, 500u, z.w, z.h, 0u, 0u);
            char name[64];
            snprintf(name, sizeof(name), "B %ux%u half_ 0", z.w, z.h);
            check_run(name, r, s, 500u, z.w, z.h, false);
            if (before)
            {
                const Run o = run_pass(p0old, s, 500u, z.w, z.h, 0u, 0u);
                snprintf(name, sizeof(name), "B %ux%u: the snapshot equals the pass before option C", z.w, z.h);
                CHECK(o.snap == r.snap, name);
                snprintf(name, sizeof(name), "B %ux%u: the tags equal the pass before option C", z.w, z.h);
                CHECK(o.tags == r.tags, name);
            }
        }
    }
    /* C: stale bit 2 - the tag only, no texel written */
    {
        const Src s = make_src(2560, 1440, 4);
        for (uint32_t h : {0u, (2560u << 16) | 1440u})
        {
            const Run r = run_pass(p0, s, 900u, RW, RH, h, 4u | 1u);
            bool untouched = true;
            for (uint32_t w : r.snap)
                untouched = untouched && w == FILL;
            CHECK(untouched, h ? "C: stale 4 with half_ set writes no texel" : "C: stale 4 writes no texel");
            CHECK(r.tags[(900u + 1u) % 3u] == ((900u + 1u) | 0x80000000u), "C: stale 4|1 tags the slot STALE");
        }
    }
    printf("fg_down_gpu_test: %s (%d checks, %d failed)\n", g_failed ? "FAIL" : "PASS", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
