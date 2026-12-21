// shadow_fg_test.cpp - moving shadows on generated frames (issue #4, THIET-KE-SHADOW-FLICKER.md): MOTION's resolve
// (mvfg.comp pass 6, the words of mvfg_spv_f4i.h: MOTION beside FSR4) and FSR3's (fi_resolve.comp pass 16,
// fsr3_spv_f4s.h) run on Mesa's CPU Vulkan driver (lavapipe) over synthetic scenes whose truth at time t is known: a
// caster and its soft sun shadow, or leaf shadows, over textured ground, with a still or a panning camera. The game's
// motion vectors describe the surfaces only (the ground's, the caster's), never the shadow - as on the console.
//
// Per scene and generated frame it prints, inside the shadows' region (casters left out):
//   err   mean |G - truth| (8-bit units, largest channel), bad = share of pixels off by more than 24
//   phase where the shadow's centroid sits between A's (0) and B's (1): the truth is t; outside 0..1 = it jumps back
//         and forth between the real and the generated frames (flicker); 0 or 1 = it waits for the next real frame
//   mass  the shadow's darkness summed against the truth's (1: whole; under 1: holes / lit specks; over 1: doubled)
// against a reference - the build before (--check) or the same build with the switch's bits clear - and each scene's
// class rule (enum Cls): flicker scenes must get better (error -10 %, phase within 0.12 of t), controls must not get
// worse, and the scenes without a shadow (grain, a coloured light, a glare, smoke, rain, swaying leaves) must stay as
// they were (changed pixels, detail, |on - off|, streak contrast). With --check the switch-off output must also equal
// the build before's bit for bit. Writes A | G | B | truth crops (PPM) for the eye.
//
// usage: shadow_fg_test <out-dir> <mv6.spv> [<p16.spv>] [--label name] [--check <mv6-before.spv> [<p16-before.spv>]]
//        [--mvfg-bits hex] (OR'd into MOTION's hud_mask: e.g. 40000000 = /data/viceFx/ps5-fg-shadowfade)
//        [--fsr3-bits hex] (OR'd into FSR3's flags) [--only scene[,scene..]]
//        [--grain <rgb file> <w> <h> <gain>] (the grain ground from a real frame; else a procedural one)
#include <vulkan/vulkan.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <thread>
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

static const int W4 = 3840, H4 = 2160;
static const uint32_t RW = 1920, RH = 1080, RN = RW * RH; /* MOTION's ring beside FSR4 (mvfg_spv_f4i.h) */
static const float S_R = 2.0f;                              /* 4K px per render px */
static const uint32_t MW = 960, MH = 540, OFW = 60, OFH = 34; /* FSR3's field beside FSR4 (fsr3_spv_f4s.h) */
static const float S_MV = 4.0f;
static const uint32_t UI_MW = W4 / 32u, UI_MN = UI_MW * H4, UIMO_TX = 120u, UIMO_TN = UIMO_TX * 68u,
                      UIMO_TM = 6u * UI_MN + 3u * 4096u, UIMO_TL = UIMO_TM + 2u * UIMO_TN, UIMO_K = 8u;
static const uint32_t MASK_WORDS = UIMO_TL + 3u * UIMO_TN * UIMO_K;
static const uint32_t SEQ = 1000u; /* B; A is SEQ - 1 */

struct PushM /* mvfg.inc fg_push */
{
    uint32_t seq, ntimes;
    float t0, t1, t;
    uint32_t half_, hud_mask, stale, rw, rh;
    float s, vib, con;
};
struct PushF /* fsr3.inc fsr3_push */
{
    uint32_t flags, level, num_levels, dir;
    float t;
    uint32_t w, h, seq, rw, rh;
};

/* ---------------------------------------------------------------- Vulkan plumbing (as fsr3/tests/resolve_eq.cpp) */
static VkDevice dev;
static VkPhysicalDevice pd;
static VkQueue queue;
static uint32_t qfam;
static VkCommandPool pool;
static VkDescriptorPool dpool;
static VkSampler sampler;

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
static void barrier(VkCommandBuffer cb)
{
    VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    mb.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &mb, 0, nullptr,
                         0, nullptr);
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
    ci.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
               VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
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
static std::vector<uint32_t> download(Img &im)
{
    const size_t n = (size_t)im.w * im.h * im.bpp;
    Buf s = make_buf(n);
    VkCommandBuffer cb = begin();
    VkBufferImageCopy c{};
    c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    c.imageExtent = {im.w, im.h, 1};
    vkCmdCopyImageToBuffer(cb, im.i, VK_IMAGE_LAYOUT_GENERAL, s.b, 1, &c);
    submit(cb);
    std::vector<uint32_t> d(n / 4);
    memcpy(d.data(), s.p, n);
    free_buf(s);
    return d;
}
struct Pass
{
    VkDescriptorSetLayout dsl;
    VkPipelineLayout pl;
    VkPipeline p;
    std::vector<VkDescriptorType> types;
    uint32_t push;
};
static bool make_pass(Pass &r, const std::string &spv, std::vector<VkDescriptorType> types, uint32_t push)
{
    std::vector<char> code;
    if (!read_file(spv, code) || code.empty())
        return false;
    r.types = types;
    r.push = push;
    std::vector<VkDescriptorSetLayoutBinding> b(types.size());
    for (size_t i = 0; i < types.size(); i++)
        b[i] = {(uint32_t)i, types[i], 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo dci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dci.bindingCount = (uint32_t)b.size();
    dci.pBindings = b.data();
    CK(vkCreateDescriptorSetLayout(dev, &dci, nullptr, &r.dsl));
    VkPushConstantRange pr{VK_SHADER_STAGE_COMPUTE_BIT, 0, push};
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
struct Bind
{
    Img *img;
    Buf *buf;
};
static VkDescriptorSet make_set(Pass &ps, std::vector<Bind> bs)
{
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    ai.descriptorPool = dpool;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &ps.dsl;
    VkDescriptorSet s;
    CK(vkAllocateDescriptorSets(dev, &ai, &s));
    std::vector<VkDescriptorImageInfo> ii(bs.size());
    std::vector<VkDescriptorBufferInfo> bi(bs.size());
    std::vector<VkWriteDescriptorSet> w(bs.size());
    for (size_t i = 0; i < bs.size(); i++)
    {
        w[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w[i].dstSet = s;
        w[i].dstBinding = (uint32_t)i;
        w[i].descriptorCount = 1;
        w[i].descriptorType = ps.types[i];
        if (ps.types[i] == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER)
        {
            bi[i] = {bs[i].buf->b, 0, VK_WHOLE_SIZE};
            w[i].pBufferInfo = &bi[i];
        }
        else
        {
            ii[i] = {ps.types[i] == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ? sampler : VK_NULL_HANDLE, bs[i].img->v,
                     VK_IMAGE_LAYOUT_GENERAL};
            w[i].pImageInfo = &ii[i];
        }
    }
    vkUpdateDescriptorSets(dev, (uint32_t)w.size(), w.data(), 0, nullptr);
    return s;
}
static void dispatch(VkCommandBuffer cb, Pass &ps, VkDescriptorSet s, const void *pc, uint32_t gx, uint32_t gy)
{
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, ps.p);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, ps.pl, 0, 1, &s, 0, nullptr);
    vkCmdPushConstants(cb, ps.pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, ps.push, pc);
    vkCmdDispatch(cb, gx, gy, 1);
    barrier(cb);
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
    VkDescriptorPoolSize ps[4] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 256},
                                  {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 256},
                                  {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 256},
                                  {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 256}};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = 128;
    dpi.poolSizeCount = 4;
    dpi.pPoolSizes = ps;
    CK(vkCreateDescriptorPool(dev, &dpi, nullptr, &dpool));
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sci.magFilter = sci.minFilter = VK_FILTER_LINEAR; /* MOTION's and FSR3's samplers: linear, clamped */
    sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    CK(vkCreateSampler(dev, &sci, nullptr, &sampler));
}

/* ---------------------------------------------------------------- the scenes */
static uint16_t to_half(float f)
{
    uint32_t x;
    memcpy(&x, &f, 4);
    const uint32_t sign = (x >> 16) & 0x8000u;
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
static uint32_t half2(float a, float b) { return (uint32_t)to_half(a) | ((uint32_t)to_half(b) << 16); }
static uint64_t mix64(uint64_t z)
{
    z += 0x9e3779b97f4a7c15ull;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}
static uint32_t hash3(int x, int y, uint32_t s)
{
    return (uint32_t)mix64(((uint64_t)(uint32_t)x << 32) ^ (uint64_t)(uint32_t)y ^ ((uint64_t)s << 52));
}
static float smooth(float e0, float e1, float x)
{
    const float t = std::min(1.0f, std::max(0.0f, (x - e0) / (e1 - e0)));
    return t * t * (3.0f - 2.0f * t);
}
struct Caster /* a box (a person, a car) and its sun shadow: an ellipse on the ground, offset from the box */
{
    float x, y, w, h; /* A's place (4K px, top-left) */
    float mx, my;     /* its motion: A's place minus B's (the game's vector convention) */
    float z;          /* metres */
    float sx, sy, rx, ry, pen; /* the shadow's centre against the box's top-left, its radii, its penumbra (px) */
};
struct Leaf /* a leaf's shadow (the canopy off the screen): a disc */
{
    float x, y, r, mx, my;
};
/* what the vectors do not describe (or describe wrongly), for the scenes that must not change */
enum FxKind
{
    FX_LAMP,  /* a white lamp pool on a still screen brightens from A to B (a: +a at B) */
    FX_NEON,  /* a red pool on the ground (moving with it) comes on from A to B (R only, a units) */
    FX_GLARE, /* a bright blob (peak 250) moving (mx, my) on the screen, not in the vectors */
    FX_SMOKE, /* a grey textured veil (alpha a) over a disc drifting (mx, my), not in the vectors */
    FX_RAIN,  /* 2 px bright streaks, new places every frame */
    FX_LEAF   /* a textured leaf (geometry, nearer than the ground) swaying (mx, my) with ZERO vectors */
};
struct Fx
{
    int kind;
    float x, y, r, mx, my, a;
};
/* what a scene is for, and its rule (main) */
enum Cls
{
    FLICKER, /* a moving shadow: MOTION's error down >= 10 %, phase within 0.12 of t */
    CONTROL, /* what the holds were made for: within 5 % + 0.3 */
    GRAIN,   /* textured ground, no shadow: the fade changes <= 1 % of it and keeps its detail (-0.01) */
    SAME,    /* a colour change or a glare: the output as with the switch off (mean |on - off| <= 0.3 there) */
    LIGHT,   /* a white light coming on: error at the light within 5 % + 0.3 (a crossfade is allowed) */
    SMOKE,   /* a veil: error at the veil no worse than + 5 % of the switch off */
    RAIN,    /* streaks: their contrast >= 0.9 of the switch off */
    SWAY,    /* leaves without vectors: detail falls by <= 0.03 */
    STRIP    /* a car as geometry: the shadow no worse (+2 % + 0.2), the strip it uncovers reported (same rule) */
};
enum Ground
{
    G_ASPHALT, /* the synthetic asphalt (ground_tex) */
    G_GRAIN,   /* a real frame's ground (--grain) or a procedural stand-in */
    G_COLOUR,  /* saturated patches: grass and clay */
    G_DARK,    /* a dark ground (30) */
    G_LEAVES   /* dark leaves */
};
struct SceneDef
{
    const char *name;
    const char *what;
    float gx, gy; /* the ground's motion (the camera), A's place minus B's */
    float zg;     /* the ground's distance */
    std::vector<Caster> casters;
    std::vector<Leaf> leaves;
    bool travel;  /* the player travels over the ground (#230's cue: MOTION's r18 hold on) */
    int cls;
    int ground = G_ASPHALT;
    float zoom = 0.0f; /* forward motion: the ground's scale grows by this a frame around (vx, vy) */
    float vx = 1920.0f, vy = 900.0f;
    bool pq = false;    /* light computed linear, coded sRGB (SDR) / PQ with white at 200 nits (HDR) */
    bool sweep = false; /* also t = 0.35, 0.65 (UNLOCK FG) and x3 (1/3, 2/3) */
    bool fsr3 = false;  /* also FSR3 x3 (the reference arm) */
    std::vector<Fx> fx;
};
static float ground_tex(float wx, float wy, int ch)
{
    /* asphalt-like: fine grain, a mid-frequency mottle, lane-like stripes */
    const int ix = (int)floorf(wx), iy = (int)floorf(wy);
    const float g = (float)(hash3(ix >> 1, iy >> 1, 17u + (uint32_t)ch) & 31u) - 16.0f;
    const float m = 22.0f * sinf(wx * 0.021f + (float)ch * 0.4f) * cosf(wy * 0.017f);
    const float s = (((int)floorf(wx / 160.0f) & 7) == 0 && ((int)floorf(wy / 90.0f) & 1)) ? 30.0f : 0.0f;
    return 150.0f + (float)ch * 6.0f + g + m + s;
}
/* value noise in 0..1, smooth, period-free (hash lattice) */
static float vnoise(float x, float y, float per, uint32_t seed)
{
    const float u = x / per, v = y / per;
    const int i = (int)floorf(u), j = (int)floorf(v);
    const float fx = u - (float)i, fy = v - (float)j;
    const float sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy);
    auto h = [&](int a, int b) { return (float)(hash3(a, b, seed) & 1023u) / 1023.0f; };
    const float a = h(i, j) + (h(i + 1, j) - h(i, j)) * sx, b = h(i, j + 1) + (h(i + 1, j + 1) - h(i, j + 1)) * sx;
    return a + (b - a) * sy;
}
/* the grain ground: a real frame's crop (--grain, mirrored to tile) or, without one, a procedural stand-in */
static std::vector<float> g_grain;
static int g_gw = 0, g_gh = 0;
static void make_procedural_grain()
{
    g_gw = 768, g_gh = 432;
    g_grain.assign((size_t)g_gw * g_gh * 3, 0.0f);
    for (int y = 0; y < g_gh; y++)
        for (int x = 0; x < g_gw; x++)
        {
            const float fx = (float)x, fy = (float)y;
            const float v = 112.0f + 46.0f * (vnoise(fx, fy, 96.0f, 3u) - 0.5f) + 30.0f * (vnoise(fx, fy, 22.0f, 4u) - 0.5f) +
                            26.0f * (vnoise(fx, fy, 5.0f, 5u) - 0.5f) + (float)(hash3(x, y, 6u) & 31u) - 16.0f -
                            ((hash3(x >> 1, y >> 1, 7u) % 37u) == 0u ? 45.0f : 0.0f);
            const float grass = smooth(0.45f, 0.6f, vnoise(fx, fy, 140.0f, 8u));
            float *o = &g_grain[((size_t)y * g_gw + x) * 3];
            o[0] = v * (1.0f - 0.25f * grass), o[1] = v * (1.0f + 0.12f * grass) + 4.0f, o[2] = v * (0.92f - 0.3f * grass);
        }
}
static float grain_tex(float wx, float wy, int ch)
{
    auto mir = [](float v, int n) {
        const float p = 2.0f * (float)n;
        v = fmodf(v, p);
        if (v < 0.0f)
            v += p;
        return v < (float)n ? v : p - v;
    };
    const float u = std::min((float)g_gw - 1.001f, mir(wx - 0.5f, g_gw - 1)),
                v = std::min((float)g_gh - 1.001f, mir(wy - 0.5f, g_gh - 1));
    const int x0 = (int)u, y0 = (int)v;
    const float fx = u - (float)x0, fy = v - (float)y0;
    auto at = [&](int x, int y) { return g_grain[((size_t)y * g_gw + x) * 3 + ch]; };
    const float a = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * fx, b = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * fx;
    return a + (b - a) * fy;
}
static float srgb_lin(float v)
{
    v = std::max(0.0f, v / 255.0f);
    return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}
static float lin_srgb(float l) { return 255.0f * (l <= 0.0031308f ? 12.92f * l : 1.055f * powf(std::max(l, 0.0f), 1.0f / 2.4f) - 0.055f); }
static float lin_pq(float l) /* linear (1 = 200 nits) -> PQ code, in this file's 8-bit units (10-bit code / 4) */
{
    const float y = std::max(0.0f, l * 200.0f / 10000.0f), m1 = 0.1593017578125f, m2 = 78.84375f, c1 = 0.8359375f,
                c2 = 18.8515625f, c3 = 18.6875f;
    const float p = powf(y, m1);
    return powf((c1 + c2 * p) / (1.0f + c3 * p), m2) * 1023.0f / 4.0f;
}
static const float SH_K[3] = {0.52f, 0.50f, 0.42f};    /* a sun shadow's dimming per channel (skylight keeps blue) */
static const float SKY_T[3] = {0.30f, 0.33f, 0.40f};   /* colour-pq: the shade's light against the sun's, linear */
enum
{
    O_LIT = 1,  /* no shadows */
    O_HDR = 2,  /* the 10-bit buffers (pq scenes code PQ) */
    O_NOFX = 4  /* no effects (the references of RAIN / SAME) */
};
static void ground_at(const SceneDef &sd, float px, float py, float tau, float *wx, float *wy, float *mx, float *my)
{
    /* the ground point at screen (px, py) at time tau: screen = v + (w - v) * (1 + zoom)^tau - tau * g */
    const float s = powf(1.0f + sd.zoom, tau);
    *wx = sd.vx + (px + tau * sd.gx - sd.vx) / s, *wy = sd.vy + (py + tau * sd.gy - sd.vy) / s;
    *mx = -sd.zoom * (*wx - sd.vx) + sd.gx, *my = -sd.zoom * (*wy - sd.vy) + sd.gy;
}
/* the frame at time tau (0 = A, 1 = B), 8-bit units */
static void frame_px(const SceneDef &sd, int x, int y, float tau, int opt, float c[3], float *z, float *mx, float *my)
{
    const float px = (float)x + 0.5f, py = (float)y + 0.5f;
    const bool lit = (opt & O_LIT) != 0, nofx = (opt & O_NOFX) != 0;
    auto out = [&](float lin[3]) { /* pq scenes: linear light coded */
        for (int ch = 0; ch < 3; ch++)
            c[ch] = (opt & O_HDR) ? lin_pq(lin[ch]) : lin_srgb(lin[ch]);
    };
    for (const Caster &k : sd.casters)
    {
        const float bx = k.x - tau * k.mx, by = k.y - tau * k.my;
        if (px >= bx && px < bx + k.w && py >= by && py < by + k.h)
        {
            const int u = (int)floorf(px - bx), v = (int)floorf(py - by);
            for (int ch = 0; ch < 3; ch++)
                c[ch] = 60.0f + (float)(((u / 11) + (v / 17)) % 4) * 35.0f + (float)ch * 20.0f +
                        (float)(hash3(u, v, 5u + (uint32_t)ch) & 15u);
            if (sd.pq)
            {
                float l[3] = {srgb_lin(c[0]), srgb_lin(c[1]), srgb_lin(c[2])};
                out(l);
            }
            if (z)
                *z = k.z, *mx = k.mx, *my = k.my;
            return;
        }
    }
    for (const Fx &f : sd.fx)
        if (f.kind == FX_LEAF)
        {
            const float cx = f.x - tau * f.mx, cy = f.y - tau * f.my, u = px - cx, v = py - cy;
            if ((u * u) / (f.r * f.r) + (v * v) / (0.36f * f.r * f.r) < 1.0f)
            {
                const float vein = 22.0f * sinf((u + 0.5f * v) * 0.35f), gr = (float)(hash3((int)floorf(u), (int)floorf(v), 41u) & 23u) - 12.0f;
                c[0] = 72.0f + 0.4f * vein + gr, c[1] = 150.0f + vein + gr, c[2] = 52.0f + 0.3f * vein + gr;
                if (z)
                    *z = sd.zg * 0.6f, *mx = 0.0f, *my = 0.0f; /* the game's vectors miss the sway */
                return;
            }
        }
    float wx, wy, gmx, gmy;
    ground_at(sd, px, py, tau, &wx, &wy, &gmx, &gmy);
    float in = 0.0f;
    if (!lit)
    {
        for (const Caster &k : sd.casters)
        {
            const float cx = k.x + k.sx - tau * k.mx, cy = k.y + k.sy - tau * k.my;
            const float dx = (px - cx) / k.rx, dy = (py - cy) / k.ry;
            const float e = sqrtf(dx * dx + dy * dy);
            const float pr = k.pen / std::min(k.rx, k.ry);
            in = std::max(in, 1.0f - smooth(1.0f - pr, 1.0f + pr, e));
        }
        for (const Leaf &l : sd.leaves)
        {
            const float cx = l.x - tau * l.mx, cy = l.y - tau * l.my;
            const float d = sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy));
            in = std::max(in, 1.0f - smooth(l.r - 4.0f, l.r + 4.0f, d));
        }
    }
    float cw = 0.0f, cn = 0.0f;
    if (sd.ground == G_COLOUR)
        cw = smooth(0.4f, 0.6f, vnoise(wx, wy, 300.0f, 11u)),
        cn = 18.0f * (vnoise(wx, wy, 7.0f, 12u) - 0.5f) + (float)(hash3((int)floorf(wx), (int)floorf(wy), 13u) & 7u) - 4.0f;
    for (int ch = 0; ch < 3; ch++)
    {
        float g;
        switch (sd.ground)
        {
        case G_GRAIN:
            g = grain_tex(wx, wy, ch);
            break;
        case G_COLOUR:
        {
            static const float GRASS[3] = {60.0f, 140.0f, 40.0f}, CLAY[3] = {150.0f, 90.0f, 60.0f};
            g = GRASS[ch] + (CLAY[ch] - GRASS[ch]) * cw + cn;
            break;
        }
        case G_DARK:
            g = 30.0f + (float)(hash3((int)floorf(wx), (int)floorf(wy), 14u + (uint32_t)ch) & 7u) - 4.0f;
            break;
        case G_LEAVES:
            g = (ch == 1 ? 58.0f : ch == 0 ? 26.0f : 22.0f) + 26.0f * (vnoise(wx, wy, 30.0f, 15u) - 0.5f) +
                (float)(hash3((int)floorf(wx), (int)floorf(wy), 16u) & 15u) - 8.0f;
            break;
        default:
            g = ground_tex(wx, wy, ch);
        }
        if (sd.pq)
            c[ch] = srgb_lin(g) * (1.0f + (SKY_T[ch] - 1.0f) * in); /* linear until out() */
        else
            c[ch] = g * (1.0f - SH_K[ch] * in);
    }
    if (!nofx)
        for (const Fx &f : sd.fx)
        {
            switch (f.kind)
            {
            case FX_LAMP:
            {
                const float d = hypotf(px - f.x, py - f.y), pool = 1.0f - smooth(0.5f * f.r, f.r, d);
                for (int ch = 0; ch < 3; ch++)
                    c[ch] *= 1.0f + f.a * tau * pool;
                break;
            }
            case FX_NEON:
            {
                const float d = hypotf(px - (f.x - tau * sd.gx), py - (f.y - tau * sd.gy)), pool = 1.0f - smooth(0.5f * f.r, f.r, d);
                c[0] += f.a * tau * pool;
                break;
            }
            case FX_GLARE:
            {
                const float dx = px - (f.x - tau * f.mx), dy = py - (f.y - tau * f.my), s = 0.5f * f.r;
                const float b = expf(-(dx * dx + dy * dy) / (2.0f * s * s));
                for (int ch = 0; ch < 3; ch++)
                    c[ch] += (250.0f - c[ch]) * b;
                break;
            }
            case FX_SMOKE:
            {
                const float cx = f.x - tau * f.mx, cy = f.y - tau * f.my, d = hypotf(px - cx, py - cy);
                const float disc = 1.0f - smooth(0.8f * f.r, f.r, d);
                const float al = f.a * disc * (0.55f + 0.45f * vnoise(px - cx, py - cy, 26.0f, 21u));
                for (int ch = 0; ch < 3; ch++)
                    c[ch] += (170.0f - c[ch]) * al;
                break;
            }
            case FX_RAIN:
            {
                const uint32_t seed = tau <= 0.0f ? 0u : tau >= 1.0f ? 1u : 2u;
                const int cx = (int)floorf(px / 48.0f), cy = (int)floorf(py / 48.0f);
                const uint32_t h = hash3(cx, cy, 700u + seed);
                if ((h & 3u) == 0u)
                {
                    const float sx = (float)cx * 48.0f + 4.0f + (float)((h >> 4) % 34u), sy = (float)cy * 48.0f + 2.0f + (float)((h >> 10) % 8u);
                    if (py >= sy && py < sy + 36.0f && fabsf(px - (sx + (py - sy) * (6.0f / 36.0f))) < 1.0f)
                        for (int ch = 0; ch < 3; ch++)
                            c[ch] += (230.0f - c[ch]) * 0.85f;
                }
                break;
            }
            default:
                break;
            }
        }
    if (sd.pq)
        out(c);
    if (z)
        *z = sd.zg + 0.002f * (float)(y % 50), *mx = gmx, *my = gmy;
}
static float nearness(float z) { return 17.0f - log2f(1.0f + z); }
static uint32_t pack_px(const float c[3], bool hdr)
{
    auto q = [](float v, float hi) { return (uint32_t)std::min(hi, std::max(0.0f, roundf(v))); };
    if (hdr)
        return q(c[0] * 4.0f, 1023.0f) | (q(c[1] * 4.0f, 1023.0f) << 10) | (q(c[2] * 4.0f, 1023.0f) << 20);
    return q(c[0], 255.0f) | (q(c[1], 255.0f) << 8) | (q(c[2], 255.0f) << 16);
}
static void unpack_px(uint32_t w, bool hdr, float c[3])
{
    if (hdr)
        for (int ch = 0; ch < 3; ch++)
            c[ch] = (float)((w >> (10 * ch)) & 1023u) * 0.25f;
    else
        for (int ch = 0; ch < 3; ch++)
            c[ch] = (float)((w >> (8 * ch)) & 255u);
}
/* rows split over the CPU's threads */
template <class F> static void par_rows(int h, F f)
{
    const int n = std::max(1, std::min(32, (int)std::thread::hardware_concurrency()));
    std::vector<std::thread> th;
    for (int k = 0; k < n; k++)
        th.emplace_back([=, &f]() {
            for (int y = k; y < h; y += n)
                f(y);
        });
    for (std::thread &t : th)
        t.join();
}
static std::vector<SceneDef> scenes()
{
    std::vector<SceneDef> v;
    /* a pedestrian (4K px: 1.4 m/s at ~10 m and 35 real fps is ~13 px a frame) and its shadow */
    const Caster walker{1500, 760, 130, 330, -14.0f, 0.0f, 9.0f, 180, 380, 170, 46, 12};
    v.push_back({"npc-walk-still", "a pedestrian walks past, the camera still (on foot, standing)", 0, 0, 10.0f, {walker}, {}, false, FLICKER});
    v.back().fsr3 = true;
    Caster w2 = walker;
    w2.mx = 30.0f - 14.0f, w2.my = 6.0f;
    v.push_back({"npc-walk-pan", "the same pedestrian while the camera pans (30, 6) px a frame", 30, 6, 10.0f, {w2}, {}, false, FLICKER});
    v.back().fsr3 = v.back().sweep = true;
    /* a car crossing (~12 m/s at 15 m: ~85 px a frame) with a long shadow */
    const Caster car{1100, 900, 620, 250, -85.0f + 20.0f, 3.0f, 14.0f, 300, 330, 380, 70, 16};
    v.push_back({"npc-car-pan", "a car crosses at ~85 px a frame, the camera pans (20, 3)", 20, 3, 15.0f, {car}, {}, false, FLICKER});
    v.back().fsr3 = v.back().sweep = true;
    /* the player on foot with a follow camera: the player and the shadow screen-still, the ground runs (0, -20) -
     * TEST 5V's case, not this rule's: a control (THIET-KE-SHADOW-FLICKER.md section 3) */
    const Caster me{1840, 900, 160, 420, 0.0f, 0.0f, 4.0f, 140, 470, 170, 48, 12};
    v.push_back({"player-walk", "control: the player walks with the follow camera (body and shadow still, ground runs)", 0, -20, 8.0f, {me}, {}, false, CONTROL});
    v.back().fsr3 = true;
    /* foliage: leaf shadows swaying a few px a frame, the canopy off the screen */
    std::vector<Leaf> leaves;
    for (int i = 0; i < 48; i++)
    {
        const uint32_t h = hash3(i, 7, 99u);
        leaves.push_back({600.0f + (float)(h % 2600u), 700.0f + (float)((h >> 12) % 1100u), 22.0f + (float)((h >> 22) % 40u),
                          (float)((int)((h >> 3) % 17u) - 8), (float)((int)((h >> 9) % 11u) - 5)});
    }
    v.push_back({"foliage-still", "leaf shadows sway (up to 8 px a frame), the camera still", 0, 0, 9.0f, {}, leaves, false, FLICKER});
    v.back().fsr3 = true;
    std::vector<Leaf> lp = leaves; /* on the ground: they move with it, plus their sway */
    for (Leaf &l : lp)
        l.mx += 24.0f, l.my += 4.0f;
    v.push_back({"foliage-pan", "the same leaf shadows while the camera pans (24, 4)", 24, 4, 9.0f, {}, lp, false, FLICKER});
    v.back().fsr3 = true;
    /* screen-still shading over a panning ground (a light shaft / the player's shadow with the follow camera turning):
     * the warped samples differ, the place itself does not - must be left to the holds */
    std::vector<Leaf> ls = leaves;
    for (Leaf &l : ls)
        l.mx = 0.0f, l.my = 0.0f;
    v.push_back({"still-shade-pan", "control: screen-still shadow blobs, the camera pans (24, 4) under them", 24, 4, 9.0f, {}, ls, false, CONTROL});
    v.back().fsr3 = true;
    /* control: the chase camera's car at speed, car and shadow screen-still, the road runs - what r18 / FSR3's hold
     * were made for */
    const Caster chase{1340, 1150, 1160, 470, 0.0f, 0.0f, 4.0f, 580, 560, 660, 70, 18};
    v.push_back({"chase-car", "control: the player's car at speed (car + shadow still on screen, road runs 60 px)", 2, -60, 7.0f, {chase}, {}, true, CONTROL});
    v.back().fsr3 = true;
    /* ---- THIET-KE-SHADOW-FLICKER.md 6.1's new scenes */
    /* textured ground with no shadow: a resampling residue must not be taken for a shadow (the 12-02 softness) */
    v.push_back({"grain-pan", "no shadow: the grain ground pans (24.37, 4.61) and zooms 1.5 %", 24.37f, 4.61f, 10.0f, {}, {}, false, GRAIN});
    v.back().ground = G_GRAIN, v.back().zoom = 0.015f;
    v.push_back({"grain-drive", "no shadow: the grain ground, forward motion (4 % a frame from (1920, 900))", 0, 0, 10.0f, {}, {}, false, GRAIN});
    v.back().ground = G_GRAIN, v.back().zoom = 0.04f;
    v.push_back({"npc-walk-grain", "npc-walk-pan on the grain ground", 30, 6, 10.0f, {w2}, {}, false, FLICKER});
    v.back().ground = G_GRAIN;
    /* saturated ground, the shade's light in linear light with a sky tint, coded sRGB / PQ (the test of the PQ shift) */
    v.push_back({"colour-pq", "a pedestrian over grass / clay while the camera pans; linear light, sRGB / PQ coded", 30, 6, 10.0f, {w2}, {}, false, FLICKER});
    v.back().ground = G_COLOUR, v.back().pq = true;
    /* the car as geometry (depth + vectors): the strip it uncovers, one sample only */
    v.push_back({"caster-holes", "npc-car-pan: the shadow, and the strip the car uncovers (one real frame sees it)", 20, 3, 15.0f, {car}, {}, false, STRIP});
    /* an NPC car beside the player's at speed: its shadow 6 px a frame on the screen, the road 60 px */
    const Caster npc{2560, 1060, 700, 250, -6.0f, 0.0f, 9.0f, 330, 320, 400, 64, 16};
    v.push_back({"npc-overtake", "control: an NPC car beside the player's at speed (6 px a frame), the road runs 60 px", 2, -60, 7.0f, {chase, npc}, {}, true, CONTROL});
    v.push_back({"light-on", "a white lamp pool brightens (+50 %) between A and B, the camera still", 0, 0, 10.0f, {}, {}, false, LIGHT});
    v.back().fx = {{FX_LAMP, 1900, 1300, 300, 0, 0, 0.5f}};
    v.push_back({"neon-colour", "a red pool comes on (R +80) on the ground while the camera pans (24, 4)", 24, 4, 10.0f, {}, {}, false, SAME});
    v.back().fx = {{FX_NEON, 1900, 1300, 260, 0, 0, 80.0f}};
    v.push_back({"glare-move", "a glare (peak 250 on ground 30) moves 40 px, not in the vectors, the camera still", 0, 0, 10.0f, {}, {}, false, SAME});
    v.back().ground = G_DARK, v.back().fx = {{FX_GLARE, 1900, 1100, 120, -40, 0, 1.0f}};
    v.push_back({"smoke-drift", "a grey textured veil (alpha 0.3) drifts 10 px over the panning grain ground", 24.37f, 4.61f, 10.0f, {}, {}, false, SMOKE});
    v.back().ground = G_GRAIN, v.back().fx = {{FX_SMOKE, 1900, 1080, 700, -10, 0, 0.3f}};
    v.push_back({"rain", "2 px bright streaks, new places every frame, over the panning grain ground", 24.37f, 4.61f, 10.0f, {}, {}, false, RAIN});
    v.back().ground = G_GRAIN, v.back().fx = {{FX_RAIN, 0, 0, 0, 0, 0, 0}};
    v.push_back({"leaf-sway", "textured leaves without vectors sway 6 px against darker leaves, the camera still", 0, 0, 9.0f, {}, {}, false, SWAY});
    v.back().ground = G_LEAVES;
    for (int i = 0; i < 70; i++)
    {
        const uint32_t h = hash3(i, 9, 77u);
        v.back().fx.push_back({FX_LEAF, 300.0f + (float)(h % 3240u), 200.0f + (float)((h >> 12) % 1760u), 40.0f + (float)((h >> 24) % 50u),
                               (float)((int)((h >> 5) % 13u) - 6), (float)((int)((h >> 9) % 5u) - 2), 0.0f});
    }
    return v;
}

/* ---------------------------------------------------------------- the inputs on the GPU */
struct Inputs
{
    std::vector<uint32_t> A, B, T, L, N; /* A, B, the truth at t (shadows), the truth lit (no shadows), the truth without effects */
};
struct Gpu
{
    Img A, B, lvl0, out, field, dmA, dmB, of;
    Buf keys, snap, tags, masks;
};
static void fill_motion(const SceneDef &sd, Gpu &g, float t)
{
    /* MOTION: the snapshot ring (frame j-1 = A, frame j = B: own vector in render px, depth = 0.05 / z) and the field
     * at time t (what is there at t, its motion and depth; no holes) */
    uint32_t *snap = (uint32_t *)g.snap.p;
    std::vector<uint16_t> lv((size_t)RW * RH * 4);
    par_rows((int)RH, [&](int yy) {
        const uint32_t y = (uint32_t)yy;
        for (uint32_t x = 0; x < RW; x++)
        {
            const int cx = (int)((float)x * S_R), cy = (int)((float)y * S_R);
            float c[3], z, mx, my;
            for (int f = 0; f < 2; f++)
            {
                frame_px(sd, cx, cy, (float)f, O_LIT, c, &z, &mx, &my);
                const uint32_t slot = (SEQ - 1u + (uint32_t)f) % 3u;
                const size_t i = ((size_t)slot * RN + (size_t)y * RW + x) * 2u;
                snap[i] = half2(mx / S_R, my / S_R);
                const float d = 0.05f / z;
                memcpy(&snap[i + 1], &d, 4);
            }
            frame_px(sd, cx, cy, t, O_LIT, c, &z, &mx, &my);
            const size_t k = ((size_t)y * RW + x) * 4u;
            lv[k] = to_half(mx / S_R), lv[k + 1] = to_half(my / S_R), lv[k + 2] = to_half(0.05f / z), lv[k + 3] = to_half(1.0f);
        }
    });
    upload(g.lvl0, lv.data());
    /* FSR3: the field at time t, A's and B's own (mv4K, nearness near / far), the optical flow (the ground's, /8) */
    std::vector<uint16_t> fd((size_t)MW * MH * 4), da((size_t)MW * MH * 4), db((size_t)MW * MH * 4);
    par_rows((int)MH, [&](int jj) {
        const uint32_t j = (uint32_t)jj;
        for (uint32_t i = 0; i < MW; i++)
        {
            const int x = (int)((float)i * S_MV + 2.0f), y = (int)((float)j * S_MV + 2.0f);
            float c[3], z, mx, my;
            const size_t k = ((size_t)j * MW + i) * 4u;
            frame_px(sd, x, y, t, O_LIT, c, &z, &mx, &my);
            fd[k] = to_half(mx), fd[k + 1] = to_half(my), fd[k + 2] = to_half(nearness(z)), fd[k + 3] = to_half(2.0f);
            frame_px(sd, x, y, 0.0f, O_LIT, c, &z, &mx, &my);
            da[k] = to_half(mx), da[k + 1] = to_half(my), da[k + 2] = da[k + 3] = to_half(nearness(z));
            frame_px(sd, x, y, 1.0f, O_LIT, c, &z, &mx, &my);
            db[k] = to_half(mx), db[k + 1] = to_half(my), db[k + 2] = db[k + 3] = to_half(nearness(z));
        }
    });
    upload(g.field, fd.data());
    upload(g.dmA, da.data());
    upload(g.dmB, db.data());
    std::vector<uint16_t> of((size_t)OFW * OFH * 2);
    for (size_t i = 0; i < (size_t)OFW * OFH; i++)
        of[2 * i] = to_half(sd.gx / 8.0f), of[2 * i + 1] = to_half(sd.gy / 8.0f);
    upload(g.of, of.data());
}
static void fill_frames(const SceneDef &sd, Gpu &g, Inputs &in, float t, bool hdr)
{
    const size_t n = (size_t)W4 * H4;
    in.A.assign(n, 0), in.B.assign(n, 0), in.T.assign(n, 0), in.L.assign(n, 0);
    in.N.assign(sd.fx.empty() ? 0 : n, 0);
    const int H = hdr ? O_HDR : 0;
    par_rows(H4, [&](int y) {
        for (int x = 0; x < W4; x++)
        {
            float c[3];
            const size_t i = (size_t)y * W4 + x;
            frame_px(sd, x, y, 0.0f, H, c, nullptr, nullptr, nullptr);
            in.A[i] = pack_px(c, hdr);
            frame_px(sd, x, y, 1.0f, H, c, nullptr, nullptr, nullptr);
            in.B[i] = pack_px(c, hdr);
            frame_px(sd, x, y, t, H, c, nullptr, nullptr, nullptr);
            in.T[i] = pack_px(c, hdr);
            frame_px(sd, x, y, t, H | O_LIT, c, nullptr, nullptr, nullptr);
            in.L[i] = pack_px(c, hdr);
            if (!sd.fx.empty())
            {
                frame_px(sd, x, y, t, H | O_NOFX, c, nullptr, nullptr, nullptr);
                in.N[i] = pack_px(c, hdr);
            }
        }
    });
    upload(g.A, in.A.data());
    upload(g.B, in.B.data());
}
static void fill_tags(const SceneDef &sd, Gpu &g)
{
    uint32_t *tags = (uint32_t *)g.tags.p;
    memset(tags, 0, 256 * 4);
    /* MOTION's snapshot slots and FSR3's frame tags */
    tags[SEQ % 3u] = SEQ;
    tags[(SEQ - 1u) % 3u] = SEQ - 1u;
    tags[(SEQ + 1u) % 3u] = 0xffffffffu;
    tags[12u + SEQ % 3u] = SEQ;
    tags[12u + (SEQ - 1u) % 3u] = SEQ - 1u;
    /* the UI masks: both frames have their own (empty: no UI here); UI motion's block */
    tags[16u + (SEQ - 1u) % 3u] = SEQ - 1u;
    tags[16u + SEQ % 3u] = SEQ;
    tags[16u + (SEQ + 1u) % 3u] = 0xffffffffu;
    tags[22] = SEQ;
    /* #230's travel cue for this block: the latch on (travel) or off (on foot) */
    tags[228] = ((SEQ & 0xffffffu) << 8) | (sd.travel ? (3u << 6) | 45u : 0u);
    uint32_t *m = (uint32_t *)g.masks.p;
    memset(m, 0, (size_t)MASK_WORDS * 4);
    for (uint32_t k = UIMO_TL; k < MASK_WORDS; k++)
        m[k] = 0xffffffffu;
    uint32_t *k = (uint32_t *)g.keys.p;
    for (size_t i = 0; i < (size_t)RN * 2u; i++)
        k[i] = 1u; /* every texel scattered: no holes */
}

/* ---------------------------------------------------------------- the measures */
static float lum(const float c[3]) { return 0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2]; }
/* the regions of a scene at time t (the same for every build) */
struct Regions
{
    std::vector<uint8_t> shadow; /* where a shadow is at A, t or B, 10 px around, casters (and 8 px) left out */
    std::vector<uint8_t> wide;   /* shadow grown by 40 px (the grain scenes' "outside" is the rest) */
    std::vector<uint8_t> fx;     /* where an effect changes A or B by more than 2 */
    std::vector<uint8_t> strip;  /* ground a caster hides at A or B but not at t */
    size_t streak = 0;           /* rain: B's streak pixels */
};
static Regions regions(const SceneDef &sd, const Inputs &in, float t, bool hdr)
{
    Regions r;
    const size_t n = (size_t)W4 * H4;
    r.shadow.assign(n, 0);
    const int H = hdr ? O_HDR : 0;
    if (!sd.casters.empty() || !sd.leaves.empty())
    {
        std::vector<uint8_t> hit(n, 0);
        par_rows(H4 - 32, [&](int yy) {
            const int y = yy + 16;
            for (int x = 16; x < W4 - 16; x++)
            {
                float a[3], l[3];
                for (float tau : {0.0f, t, 1.0f})
                {
                    frame_px(sd, x, y, tau, H, a, nullptr, nullptr, nullptr);
                    frame_px(sd, x, y, tau, H | O_LIT, l, nullptr, nullptr, nullptr);
                    if (lum(a) < 0.98f * lum(l))
                    {
                        hit[(size_t)y * W4 + x] = 1;
                        break;
                    }
                }
            }
        });
        par_rows(H4 - 32, [&](int yy) {
            const int y = yy + 16;
            for (int x = 16; x < W4 - 16; x++)
                for (int dy = -10; dy <= 10 && !r.shadow[(size_t)y * W4 + x]; dy += 5)
                    for (int dx = -10; dx <= 10; dx += 5)
                        if (hit[(size_t)(y + dy) * W4 + (x + dx)])
                        {
                            r.shadow[(size_t)y * W4 + x] = 1;
                            break;
                        }
        });
    }
    r.wide = r.shadow;
    {
        /* grow by 40 px: a separable max over rows, then columns */
        std::vector<uint8_t> tmp(n, 0);
        par_rows(H4, [&](int y) {
            int last = -1000;
            for (int x = 0; x < W4; x++)
                if (r.shadow[(size_t)y * W4 + x])
                    last = x;
                else if (x - last <= 40)
                    tmp[(size_t)y * W4 + x] = 1;
            last = 100000;
            for (int x = W4 - 1; x >= 0; x--)
                if (r.shadow[(size_t)y * W4 + x])
                    last = x, tmp[(size_t)y * W4 + x] = 1;
                else if (last - x <= 40)
                    tmp[(size_t)y * W4 + x] = 1;
        });
        par_rows(W4, [&](int x) {
            int last = -1000;
            for (int y = 0; y < H4; y++)
                if (tmp[(size_t)y * W4 + x])
                    last = y, r.wide[(size_t)y * W4 + x] = 1;
                else if (y - last <= 40)
                    r.wide[(size_t)y * W4 + x] = 1;
            last = 100000;
            for (int y = H4 - 1; y >= 0; y--)
                if (tmp[(size_t)y * W4 + x])
                    last = y;
                else if (last - y <= 40)
                    r.wide[(size_t)y * W4 + x] = 1;
        });
    }
    for (const Caster &k : sd.casters)
        for (float tau : {0.0f, t, 1.0f})
        {
            const int x0 = (int)(k.x - tau * k.mx) - 8, y0 = (int)(k.y - tau * k.my) - 8;
            for (int y = std::max(0, y0); y < std::min(H4, y0 + (int)k.h + 16); y++)
                for (int x = std::max(0, x0); x < std::min(W4, x0 + (int)k.w + 16); x++)
                    r.shadow[(size_t)y * W4 + x] = 0;
        }
    if (!sd.fx.empty())
    {
        r.fx.assign(n, 0);
        std::vector<size_t> cnt(H4, 0);
        par_rows(H4, [&](int y) {
            for (int x = 0; x < W4; x++)
            {
                float a[3], a0[3], b[3], b0[3];
                frame_px(sd, x, y, 0.0f, H, a, nullptr, nullptr, nullptr);
                frame_px(sd, x, y, 0.0f, H | O_NOFX, a0, nullptr, nullptr, nullptr);
                frame_px(sd, x, y, 1.0f, H, b, nullptr, nullptr, nullptr);
                frame_px(sd, x, y, 1.0f, H | O_NOFX, b0, nullptr, nullptr, nullptr);
                float da = 0, db = 0;
                for (int ch = 0; ch < 3; ch++)
                    da = std::max(da, fabsf(a[ch] - a0[ch])), db = std::max(db, fabsf(b[ch] - b0[ch]));
                r.fx[(size_t)y * W4 + x] = (da > 2.0f || db > 2.0f) ? 1 : 0;
                cnt[y] += db > 20.0f;
            }
        });
        for (size_t c : cnt)
            r.streak += c;
    }
    if (!sd.casters.empty())
    {
        r.strip.assign(n, 0);
        auto inside = [&](const Caster &k, float tau, int x, int y) {
            const float bx = k.x - tau * k.mx, by = k.y - tau * k.my, px = (float)x + 0.5f, py = (float)y + 0.5f;
            return px >= bx && px < bx + k.w && py >= by && py < by + k.h;
        };
        par_rows(H4, [&](int y) {
            for (int x = 0; x < W4; x++)
                for (const Caster &k : sd.casters)
                    if (!inside(k, t, x, y) && (inside(k, 0.0f, x, y) || inside(k, 1.0f, x, y)))
                        r.strip[(size_t)y * W4 + x] = 1;
        });
    }
    (void)in;
    return r;
}
struct Score
{
    double err, bad, phase, mass;
    size_t n;
};
static Score score(const SceneDef &sd, const Inputs &in, const Regions &rg, const std::vector<uint32_t> &G, bool hdr)
{
    Score s{};
    double se = 0, sb = 0, mG = 0, mT = 0;
    double cg[2] = {0, 0}, ca[2] = {0, 0}, cb[2] = {0, 0}, wg = 0, wa = 0, wb = 0;
    const int H = hdr ? O_HDR : 0;
    for (int y = 0; y < H4; y++)
        for (int x = 0; x < W4; x++)
        {
            const size_t i = (size_t)y * W4 + x;
            if (!rg.shadow[i])
                continue;
            float g[3], tr[3], l[3], a[3], b[3], la[3], lb[3];
            unpack_px(G[i], hdr, g);
            unpack_px(in.T[i], hdr, tr);
            unpack_px(in.L[i], hdr, l);
            unpack_px(in.A[i], hdr, a);
            unpack_px(in.B[i], hdr, b);
            frame_px(sd, x, y, 0.0f, H | O_LIT, la, nullptr, nullptr, nullptr);
            frame_px(sd, x, y, 1.0f, H | O_LIT, lb, nullptr, nullptr, nullptr);
            float e = 0;
            for (int ch = 0; ch < 3; ch++)
                e = std::max(e, fabsf(g[ch] - tr[ch]));
            se += e;
            sb += e > 24.0f ? 1.0 : 0.0;
            const float L = std::max(1.0f, lum(l));
            const double dg = std::max(0.0f, 1.0f - lum(g) / L), dt = std::max(0.0f, 1.0f - lum(tr) / L);
            const double da = std::max(0.0f, 1.0f - lum(a) / std::max(1.0f, lum(la)));
            const double db = std::max(0.0f, 1.0f - lum(b) / std::max(1.0f, lum(lb)));
            const double wdg = dg > 0.08 ? dg : 0.0, wda = da > 0.08 ? da : 0.0, wdb = db > 0.08 ? db : 0.0;
            mG += wdg, mT += dt > 0.08 ? dt : 0.0;
            cg[0] += wdg * x, cg[1] += wdg * y, wg += wdg;
            ca[0] += wda * x, ca[1] += wda * y, wa += wda;
            cb[0] += wdb * x, cb[1] += wdb * y, wb += wdb;
            s.n++;
        }
    s.err = s.n ? se / (double)s.n : 0.0;
    s.bad = s.n ? sb / (double)s.n : 0.0;
    s.mass = mT > 0 ? mG / mT : 0.0;
    s.phase = NAN;
    if (wg > 0 && wa > 0 && wb > 0 && sd.casters.size() == 1)
    {
        const double ax = ca[0] / wa, ay = ca[1] / wa, bx = cb[0] / wb, by = cb[1] / wb, gx = cg[0] / wg, gy = cg[1] / wg;
        const double dx = bx - ax, dy = by - ay, d2 = dx * dx + dy * dy;
        if (d2 > 4.0) /* the shadows' centroids moved: single-caster scenes */
            s.phase = ((gx - ax) * dx + (gy - ay) * dy) / d2;
    }
    return s;
}
/* mean max-channel |X - Y| over a region (all of the frame but a 16 px border when the region is empty) */
static double mean_diff(const std::vector<uint32_t> &X, const std::vector<uint32_t> &Y, const std::vector<uint8_t> *m, bool hdr, bool invert = false)
{
    double s = 0;
    size_t n = 0;
    for (int y = 16; y < H4 - 16; y++)
        for (int x = 16; x < W4 - 16; x++)
        {
            const size_t i = (size_t)y * W4 + x;
            if (m && !m->empty() && ((*m)[i] != 0) == invert)
                continue;
            float a[3], b[3];
            unpack_px(X[i], hdr, a);
            unpack_px(Y[i], hdr, b);
            float e = 0;
            for (int ch = 0; ch < 3; ch++)
                e = std::max(e, fabsf(a[ch] - b[ch]));
            s += e, n++;
        }
    return n ? s / (double)n : 0.0;
}
/* the share of a region's pixels where X and Y differ */
static double changed(const std::vector<uint32_t> &X, const std::vector<uint32_t> &Y, const std::vector<uint8_t> *m, bool invert)
{
    size_t c = 0, n = 0;
    for (int y = 16; y < H4 - 16; y++)
        for (int x = 16; x < W4 - 16; x++)
        {
            const size_t i = (size_t)y * W4 + x;
            if (m && !m->empty() && ((*m)[i] != 0) == invert)
                continue;
            c += X[i] != Y[i], n++;
        }
    return n ? (double)c / (double)n : 0.0;
}
/* gradient energy of X against the truth's (1: as detailed), over a region */
static double detail(const std::vector<uint32_t> &X, const std::vector<uint32_t> &T, const std::vector<uint8_t> *m, bool hdr, bool invert)
{
    double ex = 0, et = 0;
    for (int y = 16; y < H4 - 17; y++)
        for (int x = 16; x < W4 - 17; x++)
        {
            const size_t i = (size_t)y * W4 + x;
            if (m && !m->empty() && ((*m)[i] != 0) == invert)
                continue;
            float a[3], ax[3], ay[3], b[3], bx[3], by[3];
            unpack_px(X[i], hdr, a), unpack_px(X[i + 1], hdr, ax), unpack_px(X[i + W4], hdr, ay);
            unpack_px(T[i], hdr, b), unpack_px(T[i + 1], hdr, bx), unpack_px(T[i + W4], hdr, by);
            const double gx = lum(ax) - lum(a), gy = lum(ay) - lum(a), hx = lum(bx) - lum(b), hy = lum(by) - lum(b);
            ex += gx * gx + gy * gy, et += hx * hx + hy * hy;
        }
    return et > 0 ? ex / et : 0.0;
}
/* rain: the streaks' contrast - the mean of the n largest brightenings over the frame without rain */
static double streak_contrast(const std::vector<uint32_t> &X, const std::vector<uint32_t> &N, size_t n, bool hdr)
{
    std::vector<float> d;
    d.reserve((size_t)W4 * H4);
    for (size_t i = 0; i < (size_t)W4 * H4; i++)
    {
        float a[3], b[3];
        unpack_px(X[i], hdr, a);
        unpack_px(N[i], hdr, b);
        d.push_back(lum(a) - lum(b));
    }
    n = std::max<size_t>(1, std::min(n, d.size()));
    std::nth_element(d.begin(), d.begin() + (ptrdiff_t)(n - 1), d.end(), std::greater<float>());
    double s = 0;
    for (size_t i = 0; i < n; i++)
        s += d[i];
    return s / (double)n;
}
/* A | G | B | truth around the first shadow (or the screen's middle), 1 px = 1 px, as a PPM */
static void write_crop(const std::string &path, const SceneDef &sd, const Inputs &in, const std::vector<uint32_t> &G, bool hdr)
{
    int cx = W4 / 2, cy = H4 / 2;
    if (!sd.casters.empty())
        cx = (int)(sd.casters.back().x + sd.casters.back().sx), cy = (int)(sd.casters.back().y + sd.casters.back().sy);
    else if (!sd.fx.empty() && sd.fx[0].kind != FX_RAIN)
        cx = (int)sd.fx[0].x, cy = (int)sd.fx[0].y;
    const int cw = 720, chh = 400, x0 = std::max(0, std::min(W4 - cw, cx - cw / 2)), y0 = std::max(0, std::min(H4 - chh, cy - chh / 2));
    FILE *f = fopen(path.c_str(), "wb");
    if (!f)
        return;
    fprintf(f, "P6\n%d %d\n255\n", cw * 4 + 12, chh);
    const std::vector<uint32_t> *src[4] = {&in.A, &G, &in.B, &in.T};
    for (int y = 0; y < chh; y++)
        for (int k = 0; k < 4; k++)
        {
            for (int x = 0; x < cw; x++)
            {
                float c[3];
                unpack_px((*src[k])[(size_t)(y0 + y) * W4 + (x0 + x)], hdr, c);
                unsigned char b[3] = {(unsigned char)std::min(255.0f, c[0]), (unsigned char)std::min(255.0f, c[1]),
                                      (unsigned char)std::min(255.0f, c[2])};
                fwrite(b, 1, 3, f);
            }
            if (k < 3)
                for (int x = 0; x < 4; x++)
                {
                    const unsigned char w[3] = {255, 255, 255};
                    fwrite(w, 1, 3, f);
                }
        }
    fclose(f);
}
static bool load_grain(const char *path, int w, int h, float gain)
{
    std::vector<char> d;
    if (!read_file(path, d) || d.size() != (size_t)w * h * 3)
        return false;
    g_gw = w, g_gh = h;
    g_grain.resize((size_t)w * h * 3);
    for (size_t i = 0; i < g_grain.size(); i++)
        g_grain[i] = std::min(255.0f, (float)(unsigned char)d[i] * gain);
    return true;
}

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "usage: shadow_fg_test <out-dir> <mv6.spv> [<p16.spv>] [--label x] [--check <mv6-before> [<p16-before>]] "
                        "[--mvfg-bits hex] [--fsr3-bits hex] [--only scene[,scene..]] [--grain rgb w h gain]\n");
        return 2;
    }
    const std::string outdir = argv[1];
    std::string mv_after = argv[2], f_after, mv_before, f_before, label = "run", only;
    uint32_t mbits = 0, fbits = 0;
    bool check = false;
    for (int i = 3; i < argc; i++)
    {
        const std::string a = argv[i];
        if (a == "--label" && i + 1 < argc)
            label = argv[++i];
        else if (a == "--check" && i + 1 < argc)
        {
            check = true;
            mv_before = argv[++i];
            if (i + 1 < argc && argv[i + 1][0] != '-')
                f_before = argv[++i];
        }
        else if (a == "--mvfg-bits" && i + 1 < argc)
            mbits = (uint32_t)strtoul(argv[++i], nullptr, 16);
        else if (a == "--fsr3-bits" && i + 1 < argc)
            fbits = (uint32_t)strtoul(argv[++i], nullptr, 16);
        else if (a == "--only" && i + 1 < argc)
            only = "," + std::string(argv[++i]) + ",";
        else if (a == "--grain" && i + 4 < argc)
        {
            const char *p = argv[++i];
            const int w = atoi(argv[++i]), h = atoi(argv[++i]);
            const float gain = (float)atof(argv[++i]);
            if (!load_grain(p, w, h, gain))
            {
                fprintf(stderr, "cannot read the grain %s (%dx%d RGB)\n", p, w, h);
                return 2;
            }
        }
        else if (f_after.empty() && a[0] != '-')
            f_after = a;
    }
    if (g_grain.empty())
        make_procedural_grain();
    gpu_init();
    const VkDescriptorType SI = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, ST = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                           SB = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, CS = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    /* the builds: [0] = after (or the only one), [1] = before (--check) */
    Pass mv[2], f3[2];
    bool haveMv[2] = {}, haveF[2] = {};
    haveMv[0] = make_pass(mv[0], mv_after, {CS, CS, ST, SB, SB, SB, ST, SB}, sizeof(PushM));
    haveF[0] = !f_after.empty() && make_pass(f3[0], f_after, {CS, CS, CS, SI, SI, SI, SB, ST, SB}, sizeof(PushF));
    if (check)
    {
        haveMv[1] = make_pass(mv[1], mv_before, {CS, CS, ST, SB, SB, SB, ST, SB}, sizeof(PushM));
        haveF[1] = !f_before.empty() && make_pass(f3[1], f_before, {CS, CS, CS, SI, SI, SI, SB, ST, SB}, sizeof(PushF));
    }
    if (!haveMv[0] || (check && !haveMv[1]))
    {
        fprintf(stderr, "cannot load MOTION's pass 6 (%s%s%s)\n", mv_after.c_str(), check ? " / " : "", mv_before.c_str());
        return 1;
    }
    Gpu g{};
    g.A = make_img(VK_FORMAT_R8G8B8A8_UNORM, W4, H4, 4);
    g.B = make_img(VK_FORMAT_R8G8B8A8_UNORM, W4, H4, 4);
    g.out = make_img(VK_FORMAT_R8G8B8A8_UNORM, W4, H4, 4);
    g.lvl0 = make_img(VK_FORMAT_R16G16B16A16_SFLOAT, RW, RH, 8);
    g.field = make_img(VK_FORMAT_R16G16B16A16_SFLOAT, MW, MH, 8);
    g.dmA = make_img(VK_FORMAT_R16G16B16A16_SFLOAT, MW, MH, 8);
    g.dmB = make_img(VK_FORMAT_R16G16B16A16_SFLOAT, MW, MH, 8);
    g.of = make_img(VK_FORMAT_R16G16_SFLOAT, OFW, OFH, 4);
    g.keys = make_buf((size_t)RN * 2u * 4u);
    g.snap = make_buf((size_t)RN * 3u * 8u);
    g.tags = make_buf(256 * 4);
    g.masks = make_buf((size_t)MASK_WORDS * 4);
    VkDescriptorSet smv[2] = {}, sf[2] = {};
    for (int b = 0; b < 2; b++)
    {
        if (haveMv[b])
            smv[b] = make_set(mv[b], {{&g.A}, {&g.B}, {&g.lvl0}, {nullptr, &g.keys}, {nullptr, &g.snap}, {nullptr, &g.tags},
                                      {&g.out}, {nullptr, &g.masks}});
        if (haveF[b])
            sf[b] = make_set(f3[b], {{&g.A}, {&g.B}, {&g.of}, {&g.field}, {&g.dmA}, {&g.dmB}, {nullptr, &g.tags}, {&g.out},
                                     {nullptr, &g.masks}});
    }
    /* MOTION beside FSR4, as mvfg.inc sends it: the HUD rules' bit, the exact UI masks with the fallback, UI motion,
     * TEST 5J's shadow edge (bit 16, on); HDR adds bit 1 and the element boxes (bit 2) */
    const uint32_t MV_SDR = 1u | 512u | 4096u | 65536u | 0x80000000u, MV_HDR = MV_SDR | 2u | 4u;
    /* FSR3 pass 16 beside FSR4 (resolve_eq.cpp's DEF): 10-bit software decode (128), its default switches - the exact
     * masks (4096), UI motion (16384), still text (32768), fill fix (262144), shadow edge (2097152), shadow hold
     * (134217728), car re-light (268435456), car road (536870912), the mask fallback (bit 31) */
    const uint32_t F_DEF = 1u | 512u | 4096u | 16384u | 32768u | 262144u | 2097152u | 134217728u | 268435456u | 536870912u |
                           0x80000000u;
    struct Mode
    {
        const char *eng;
        bool hdr;
        uint32_t gens;
        float t[2];
        bool sweep; /* only for the scenes with t-sweep */
    } modes[] = {{"MOTION x2", false, 1, {0.5f}, false}, {"MOTION x2", true, 1, {0.5f}, false},
                 {"MOTION x2", false, 1, {0.35f}, true}, {"MOTION x2", true, 1, {0.35f}, true},
                 {"MOTION x2", false, 1, {0.65f}, true}, {"MOTION x2", true, 1, {0.65f}, true},
                 {"MOTION x3", false, 2, {1.0f / 3.0f, 2.0f / 3.0f}, true}, {"MOTION x3", true, 2, {1.0f / 3.0f, 2.0f / 3.0f}, true},
                 /* pass 16 always unpacks 2:10:10:10 (HW_HDR=0): its 10-bit run only (SDR is pass 15's hardware view,
                  * the same rules on 8-bit values) */
                 {"FSR3 x3", true, 2, {1.0f / 3.0f, 2.0f / 3.0f}, false}};
    const std::vector<SceneDef> sds = scenes();
    /* the reference a build is judged against: the build before (--check), else the same build with the switch off */
    const bool haveOff = mbits != 0u;
    int fails = 0;
    printf("%-15s %-10s %-4s %5s | %-26s | %-26s | %s\n", "scene", "engine", "out", "t", check ? "before: err bad% phase mass" : "off: err bad% phase mass",
           "on", "more");
    auto fail = [&](const SceneDef &sd, const Mode &md, float t, const char *what) {
        printf("  FAIL %s %s %s t=%.2f: %s\n", sd.name, md.eng, md.hdr ? "HDR" : "SDR", t, what);
        fails++;
    };
    for (const SceneDef &sd : sds)
    {
        if (!only.empty() && only.find("," + std::string(sd.name) + ",") == std::string::npos)
            continue;
        Inputs in;
        Regions rg;
        bool framesHdr = false, haveFrames = false;
        float framesT = -1.0f;
        for (const Mode &md : modes)
        {
            const bool isMv = md.eng[0] == 'M';
            if (isMv ? (md.sweep && !sd.sweep) : (!haveF[0] || !sd.fsr3))
                continue;
            for (uint32_t k = 0; k < md.gens; k++)
            {
                const float t = md.t[k];
                if (!haveFrames || framesHdr != md.hdr || framesT != t)
                {
                    fill_motion(sd, g, t);
                    fill_frames(sd, g, in, t, md.hdr);
                    rg = regions(sd, in, t, md.hdr);
                    haveFrames = true, framesHdr = md.hdr, framesT = t;
                }
                /* runs: [0] on (the bits), [1] before (--check), [2] off (the same build, bits clear) */
                std::vector<uint32_t> outs[3];
                bool ran[3] = {};
                for (int b = 0; b < 3; b++)
                {
                    const int build = b == 1 ? 1 : 0;
                    if ((b == 1 && !check) || (b == 2 && (!haveOff || !isMv)))
                        continue;
                    if (isMv ? !haveMv[build] : !haveF[build])
                        continue;
                    fill_tags(sd, g);
                    VkCommandBuffer cb = begin();
                    if (isMv)
                    {
                        PushM pc{};
                        pc.seq = SEQ, pc.ntimes = md.gens, pc.t0 = md.t[0], pc.t1 = md.gens > 1 ? md.t[1] : 2.0f / 3.0f;
                        pc.t = t, pc.half_ = k, pc.hud_mask = (md.hdr ? MV_HDR : MV_SDR) | (b == 0 ? mbits : 0u);
                        pc.rw = RW, pc.rh = RH, pc.s = S_R;
                        dispatch(cb, mv[build], smv[build], &pc, W4 / 8, H4 / 8);
                    }
                    else
                    {
                        PushF pc{};
                        pc.flags = (F_DEF | (md.hdr ? 128u : 0u)) | (b == 0 ? fbits : 0u);
                        pc.num_levels = 3, pc.dir = k, pc.t = t, pc.w = W4, pc.h = H4, pc.seq = SEQ;
                        dispatch(cb, f3[build], sf[build], &pc, W4 / 8, H4 / 8);
                    }
                    submit(cb);
                    outs[b] = download(g.out);
                    ran[b] = true;
                    if (b != 2)
                    {
                        char p[512];
                        snprintf(p, sizeof p, "%s/%s-%s-%s-%s-t%d%s.ppm", outdir.c_str(), label.c_str(), sd.name, isMv ? "motion" : "fsr3",
                                 md.hdr ? "hdr" : "sdr", (int)lrintf(t * 100.0f), b ? "-before" : "");
                        write_crop(p, sd, in, outs[b], md.hdr);
                    }
                }
                const int ref = check ? 1 : 2;
                const bool haveRef = ran[ref];
                const Score son = score(sd, in, rg, outs[0], md.hdr);
                const Score sref = haveRef ? score(sd, in, rg, outs[ref], md.hdr) : son;
                auto fmt = [](const Score &s, char *o) {
                    if (s.n)
                        snprintf(o, 64, "%5.1f %5.1f %6.2f %5.2f", s.err, 100.0 * s.bad, s.phase, s.mass);
                    else
                        snprintf(o, 64, "%s", "-");
                };
                char s0[64], s1[64], more[256] = "";
                fmt(sref, s0), fmt(son, s1);
                /* the class's own measures (MOTION; against the switch off, or before) */
                bool ok = true;
                char why[256] = "";
                if (isMv && haveRef)
                {
                    const std::vector<uint32_t> &R = outs[ref], &O = outs[0];
                    switch (sd.cls)
                    {
                    case FLICKER:
                    {
                        const double ph = son.phase;
                        if (sd.ground == G_GRAIN)
                        {
                            const double fd = changed(O, R, &rg.wide, true);
                            snprintf(more, sizeof more, "changed outside the shadow +40: %.2f %%", 100.0 * fd);
                            if (fd > 0.01)
                                ok = false, snprintf(why, sizeof why, "changed outside the shadow %.2f %% > 1 %%", 100.0 * fd);
                        }
                        if (ok && !(son.err <= sref.err * 0.90 && son.err <= sref.err * 1.02 + 0.2))
                            ok = false, snprintf(why, sizeof why, "error %.2f -> %.2f (needs -10 %%)", sref.err, son.err);
                        if (ok && std::isfinite(ph) && fabs(ph - t) > 0.12)
                            ok = false, snprintf(why, sizeof why, "phase %.2f, t %.2f (needs within 0.12)", ph, t);
                        break;
                    }
                    case CONTROL:
                        if (!(son.err <= sref.err * 1.05 + 0.3))
                            ok = false, snprintf(why, sizeof why, "error %.2f -> %.2f (control: +5 %% + 0.3)", sref.err, son.err);
                        break;
                    case GRAIN:
                    {
                        const double fd = changed(O, R, nullptr, false), d1 = detail(O, in.T, nullptr, md.hdr, false),
                                     d0 = detail(R, in.T, nullptr, md.hdr, false), e1 = mean_diff(O, in.T, nullptr, md.hdr),
                                     e0 = mean_diff(R, in.T, nullptr, md.hdr);
                        snprintf(more, sizeof more, "changed %.2f %%, detail %.3f -> %.3f, frame err %.2f -> %.2f", 100.0 * fd, d0, d1, e0, e1);
                        if (fd > 0.01)
                            ok = false, snprintf(why, sizeof why, "changed %.2f %% of the frame (<= 1 %%)", 100.0 * fd);
                        else if (d1 < d0 - 0.01)
                            ok = false, snprintf(why, sizeof why, "detail %.3f -> %.3f (falls by <= 0.01)", d0, d1);
                        break;
                    }
                    case SAME:
                    {
                        const double m = mean_diff(O, R, &rg.fx, md.hdr), e1 = mean_diff(O, in.T, &rg.fx, md.hdr),
                                     e0 = mean_diff(R, in.T, &rg.fx, md.hdr);
                        snprintf(more, sizeof more, "|on - off| at the effect %.2f (err there %.2f -> %.2f)", m, e0, e1);
                        if (m > 0.3)
                            ok = false, snprintf(why, sizeof why, "|on - off| %.2f at the effect (<= 0.3)", m);
                        break;
                    }
                    case LIGHT:
                    {
                        const double e1 = mean_diff(O, in.T, &rg.fx, md.hdr), e0 = mean_diff(R, in.T, &rg.fx, md.hdr);
                        snprintf(more, sizeof more, "err at the light %.2f -> %.2f", e0, e1);
                        if (e1 > e0 * 1.05 + 0.3)
                            ok = false, snprintf(why, sizeof why, "err at the light %.2f -> %.2f", e0, e1);
                        break;
                    }
                    case SMOKE:
                    {
                        const double e1 = mean_diff(O, in.T, &rg.fx, md.hdr), e0 = mean_diff(R, in.T, &rg.fx, md.hdr),
                                     fd = changed(O, R, &rg.fx, false);
                        snprintf(more, sizeof more, "err at the veil %.2f -> %.2f, changed %.2f %%", e0, e1, 100.0 * fd);
                        if (e1 > e0 * 1.05)
                            ok = false, snprintf(why, sizeof why, "err at the veil %.2f -> %.2f (+5 %%)", e0, e1);
                        break;
                    }
                    case RAIN:
                    {
                        const double c1 = streak_contrast(O, in.N, rg.streak, md.hdr), c0 = streak_contrast(R, in.N, rg.streak, md.hdr),
                                     fd = changed(O, R, nullptr, false);
                        snprintf(more, sizeof more, "streak contrast %.1f -> %.1f, changed %.2f %%", c0, c1, 100.0 * fd);
                        if (c1 < 0.9 * c0)
                            ok = false, snprintf(why, sizeof why, "streak contrast %.1f -> %.1f (>= 0.9x)", c0, c1);
                        break;
                    }
                    case SWAY:
                    {
                        const double d1 = detail(O, in.T, nullptr, md.hdr, false), d0 = detail(R, in.T, nullptr, md.hdr, false),
                                     fd = changed(O, R, nullptr, false);
                        snprintf(more, sizeof more, "detail %.3f -> %.3f, changed %.2f %%", d0, d1, 100.0 * fd);
                        if (d1 < d0 - 0.03)
                            ok = false, snprintf(why, sizeof why, "detail %.3f -> %.3f (falls by <= 0.03)", d0, d1);
                        break;
                    }
                    case STRIP:
                    {
                        const double e1 = mean_diff(O, in.T, &rg.strip, md.hdr), e0 = mean_diff(R, in.T, &rg.strip, md.hdr);
                        snprintf(more, sizeof more, "the uncovered strip's err %.2f -> %.2f", e0, e1);
                        if (!(son.err <= sref.err * 1.02 + 0.2))
                            ok = false, snprintf(why, sizeof why, "shadow error %.2f -> %.2f (+2 %% + 0.2)", sref.err, son.err);
                        else if (e1 > e0 * 1.02 + 0.2)
                            ok = false, snprintf(why, sizeof why, "strip error %.2f -> %.2f (+2 %% + 0.2)", e0, e1);
                        break;
                    }
                    }
                }
                printf("%-15s %-10s %-4s %5.2f | %-26s | %-26s | %s\n", sd.name, md.eng, md.hdr ? "HDR" : "SDR", t, s0, s1, more);
                if (!ok)
                    fail(sd, md, t, why);
                /* the switch off must be the build before, bit for bit */
                if (check && isMv && ran[2] && ran[1] && outs[2] != outs[1])
                    fail(sd, md, t, "with the switch off the output differs from the build before");
                if (check && !isMv && ran[1] && sd.cls == FLICKER && !(son.err <= sref.err * 1.02 + 0.2))
                    fail(sd, md, t, "FSR3 worse");
            }
        }
        fflush(stdout);
    }
    printf(fails ? "shadow_fg_test: %d FAIL\n" : "shadow_fg_test: all PASS\n", fails);
    return fails ? 1 : 0;
}
