// lsfgchk_gpu_test.cpp - the LSFG check (mvfg.comp PASS 14, the words of mvfg_spv_f4i.h) on Mesa's CPU Vulkan driver
// (lavapipe): a 4K HDR scene that slides 180 px between two real frames behind a near pole, money on the HUD, a marker
// that moves over the scene; "LSFG's" frame is the right one with what the owner's console showed in it - the money
// dragged away with the scene, lines drawn twice. After the check: the HUD is where it was, the dragged copy and the
// second lines are gone, the marker is untouched, and where the frame was right nothing changed.
// 12-23, a turn too fast for LSFG (the console's frame: both real frames laid over each other): the check puts the whole
// surface back, with the UI masks confirmed and while no HUD has been on screen (then only in fast blocks) - the compass
// and the HUD left alone. And the LSFG Guard (PASS 9): the player close to a wall that slides past them.
// usage: lsfgchk_gpu_test <pass14.spv> <pass9.spv>
#include <vulkan/vulkan.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#define CK(x)                                                                          \
    do                                                                                 \
    {                                                                                  \
        const VkResult r_ = (x);                                                       \
        if (r_ != VK_SUCCESS)                                                          \
        {                                                                              \
            fprintf(stderr, "%s:%d: %s -> %d\n", __FILE__, __LINE__, #x, (int)r_);     \
            exit(1);                                                                   \
        }                                                                              \
    } while (0)
static int g_checks = 0, g_failed = 0;
#define CHECK(c, ...)                         \
    do                                        \
    {                                         \
        g_checks++;                           \
        const bool ok_ = (c);                 \
        g_failed += !ok_;                     \
        printf("%s ", ok_ ? "ok  " : "FAIL"); \
        printf(__VA_ARGS__);                  \
        printf("\n");                         \
    } while (0)

static const int OW = 3840, OH = 2160, RW = 1920, RH = 1080, RN = RW * RH, MW = OW / 32, MN = MW * OH;
struct Push /* mvfg.inc fg_push */
{
    uint32_t seq, ntimes;
    float t0, t1, t;
    uint32_t half_, hud_mask, stale, rw, rh;
    float s, vib, con;
};
static VkDevice dev;
static VkPhysicalDevice pd;
static VkQueue queue;
static VkCommandPool pool;
static uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags want)
{
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(pd, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want)
            return i;
    exit(1);
}
struct Buf
{
    VkBuffer b;
    uint32_t *p;
};
static Buf make_buf(size_t n)
{
    Buf r{};
    VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    ci.size = n;
    ci.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    CK(vkCreateBuffer(dev, &ci, nullptr, &r.b));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(dev, r.b, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VkDeviceMemory m;
    CK(vkAllocateMemory(dev, &ai, nullptr, &m));
    CK(vkBindBufferMemory(dev, r.b, m, 0));
    CK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, (void **)&r.p));
    memset(r.p, 0, n);
    return r;
}
template <class F> static void run(F f)
{
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = pool;
    ai.commandBufferCount = 1;
    VkCommandBuffer cb;
    CK(vkAllocateCommandBuffers(dev, &ai, &cb));
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CK(vkBeginCommandBuffer(cb, &bi));
    f(cb);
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
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &mb, 0, nullptr, 0,
                         nullptr);
}
struct Img
{
    VkImage i;
    VkImageView v;
};
static Img make_img(VkFormat f, uint32_t w, uint32_t h, VkImageUsageFlags usage)
{
    Img r{};
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = f;
    ci.extent = {w, h, 1};
    ci.mipLevels = ci.arrayLayers = 1;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.usage = usage | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    CK(vkCreateImage(dev, &ci, nullptr, &r.i));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(dev, r.i, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = mem_type(mr.memoryTypeBits, 0);
    VkDeviceMemory m;
    CK(vkAllocateMemory(dev, &ai, nullptr, &m));
    CK(vkBindImageMemory(dev, r.i, m, 0));
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = r.i;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = f;
    vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    CK(vkCreateImageView(dev, &vi, nullptr, &r.v));
    run([&](VkCommandBuffer cb) {
        VkImageMemoryBarrier ib{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        ib.newLayout = VK_IMAGE_LAYOUT_GENERAL;
        ib.image = r.i;
        ib.subresourceRange = vi.subresourceRange;
        ib.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                             &ib);
    });
    return r;
}
static VkBufferImageCopy whole()
{
    VkBufferImageCopy c{};
    c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    c.imageExtent = {(uint32_t)OW, (uint32_t)OH, 1};
    return c;
}

/* ---- the scene, in 10-bit steps. Motion: what is at p in the frame before is at p + MB (the wall) / p + MP (the pole)
 * in the frame now; the game's vector is the other way round, in render px */
static const float MBx = 180, MBy = -24, MPx = 40, MPy = 0;
typedef std::vector<uint32_t> Pic;
static uint32_t pack(float r, float g, float b)
{
    auto q = [](float v) { return (uint32_t)std::clamp((int)(v + 0.5f), 0, 1023); };
    return q(r) | q(g) << 10 | q(b) << 20 | 3u << 30;
}
static int ch(uint32_t w, int c) { return (int)((w >> (10 * c)) & 1023u); }
static int dist(uint32_t a, uint32_t b) { return std::max({abs(ch(a, 0) - ch(b, 0)), abs(ch(a, 1) - ch(b, 1)), abs(ch(a, 2) - ch(b, 2))}); }
static uint32_t wall(float x, float y)
{
    float v = 420 + 60 * sinf(x * 0.004f) + 50 * sinf(y * 0.005f + 1);
    const float lx = fmodf(x + 24000, 240), ly = fmodf(y + 24000, 300);
    if (lx < 6 || ly < 6) /* the panels' grooves */
        v -= 180;
    else if (lx < 12 || ly < 12)
        v += 140;
    return pack(v, v * 0.95f, v * 0.85f);
}
static const int POLE0 = 2000, POLE1 = 2090; /* its columns at the time 0 */
static bool pole(float x, float t) { return x >= POLE0 + MPx * t && x < POLE1 + MPx * t; }
static uint32_t scene(int x, int y, float t)
{
    if (pole((float)x, t))
        return pack(180 + 40 * sinf((float)y * 0.05f), 150, 120);
    return wall((float)x - MBx * t, (float)y - MBy * t);
}
static bool money(int x, int y) { return x >= 3400 && x < 3700 && y >= 60 && y < 120 && (x / 10) % 3 != 0 && (y - 60) % 30 < 22; }
static int marker_x(float t) { return 1000 + (int)(170 * t + 0.5f); }
static bool marker(int x, int y, float t) { return x >= marker_x(t) && x < marker_x(t) + 48 && y >= 1500 && y < 1548; }
static uint32_t ui(int x, int y) { return money(x, y) ? pack(960, 960, 960) : pack(900, 700, 60); }
static Pic frame(float t)
{
    Pic p((size_t)OW * OH);
    for (int y = 0; y < OH; y++)
        for (int x = 0; x < OW; x++)
            p[(size_t)y * OW + x] = money(x, y) || marker(x, y, t) ? ui(x, y) : scene(x, y, t);
    return p;
}
static uint32_t mean(uint32_t a, uint32_t c) { return pack((ch(a, 0) + ch(c, 0)) * 0.5f, (ch(a, 1) + ch(c, 1)) * 0.5f, (ch(a, 2) + ch(c, 2)) * 0.5f); }
/* the Guard's scene: a body 800 px wide before a wall a little further away; it moves by (0, BODYy), the wall by MBx, MBy */
static const int BODY0 = 1500, BODY1 = 2300, BODYy = 120;
static bool body(float x, float y, float t) { return x >= BODY0 && x < BODY1 && y >= 500 + BODYy * t; }
static uint32_t guard_scene(int x, int y, float t)
{
    if (body((float)x, (float)y, t))
    {
        const uint32_t c = wall((float)x + 77, (float)y - BODYy * t + 91);
        return pack((float)ch(c, 0) + 200, (float)ch(c, 1) * 0.6f, (float)ch(c, 2) * 0.5f);
    }
    return wall((float)x - MBx * t, (float)y - MBy * t);
}
static uint32_t half2(float a, float b)
{
    auto h = [](float f) -> uint32_t {
        uint32_t x;
        memcpy(&x, &f, 4);
        if (f == 0.0f)
            return 0;
        return ((x >> 16) & 0x8000u) | ((((x >> 23) & 255u) - 112u) << 10) | ((x >> 13) & 0x3ffu);
    };
    return h(a) | h(b) << 16;
}

int main(int argc, char **argv)
{
    if (argc < 3)
        return 2;
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    VkInstance inst;
    CK(vkCreateInstance(&ici, nullptr, &inst));
    uint32_t n = 1;
    if (vkEnumeratePhysicalDevices(inst, &n, &pd) < 0 || n == 0)
        return 1;
    const float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    CK(vkCreateDevice(pd, &dci, nullptr, &dev));
    vkGetDeviceQueue(dev, 0, 0, &queue);
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    CK(vkCreateCommandPool(dev, &cpi, nullptr, &pool));

    /* the pass */
    const VkDescriptorType CS = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, ST = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                           SB = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    const VkDescriptorType types[8] = {CS, CS, ST, SB, SB, SB, ST, SB};
    VkDescriptorSetLayoutBinding b[8];
    for (uint32_t i = 0; i < 8; i++)
        b[i] = {i, types[i], 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo lci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lci.bindingCount = 8;
    lci.pBindings = b;
    VkDescriptorSetLayout dsl;
    CK(vkCreateDescriptorSetLayout(dev, &lci, nullptr, &dsl));
    VkPushConstantRange pr{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Push)};
    VkPipelineLayoutCreateInfo pci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pci.setLayoutCount = 1;
    pci.pSetLayouts = &dsl;
    pci.pushConstantRangeCount = 1;
    pci.pPushConstantRanges = &pr;
    VkPipelineLayout pl;
    CK(vkCreatePipelineLayout(dev, &pci, nullptr, &pl));
    VkPipeline pipes[2]; /* the check, the Guard */
    for (int i = 0; i < 2; i++)
    {
        std::vector<uint32_t> code(1 << 16);
        FILE *f = fopen(argv[1 + i], "rb");
        if (!f)
            return 1;
        VkShaderModuleCreateInfo smi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        smi.codeSize = fread(code.data(), 1, code.size() * 4, f);
        fclose(f);
        smi.pCode = code.data();
        VkShaderModule sm;
        CK(vkCreateShaderModule(dev, &smi, nullptr, &sm));
        VkComputePipelineCreateInfo cci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        cci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        cci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        cci.stage.module = sm;
        cci.stage.pName = "main";
        cci.layout = pl;
        CK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cci, nullptr, &pipes[i]));
    }

    /* what the block has */
    const uint32_t seq = 1000, sb = seq % 3u, sa = (seq - 1u) % 3u;
    Img A = make_img(VK_FORMAT_R8G8B8A8_UNORM, OW, OH, VK_IMAGE_USAGE_SAMPLED_BIT), B = make_img(VK_FORMAT_R8G8B8A8_UNORM, OW, OH, VK_IMAGE_USAGE_SAMPLED_BIT),
        G = make_img(VK_FORMAT_R8G8B8A8_UNORM, OW, OH, VK_IMAGE_USAGE_STORAGE_BIT), L0 = make_img(VK_FORMAT_R16G16B16A16_SFLOAT, 8, 8, VK_IMAGE_USAGE_STORAGE_BIT);
    Buf keys = make_buf((size_t)RN * 8), snap = make_buf((size_t)RN * 24), tags = make_buf(1024), masks = make_buf((size_t)MN * 24 + 65536),
        io = make_buf((size_t)OW * OH * 4);
    for (int i = 0; i < 256; i++)
        tags.p[i] = 0xffffffffu;
    tags.p[sb] = tags.p[16 + sb] = seq;
    tags.p[sa] = tags.p[16 + sa] = seq - 1u;
    const Pic fa = frame(0.0f), fb = frame(1.0f);
    for (int k = 0; k < 2; k++)
        for (int y = 0; y < OH; y++)
            for (int x = 0; x < OW; x++)
            {
                const uint32_t slot = k ? sb : sa;
                if (money(x, y) || marker(x, y, (float)k))
                    masks.p[slot * 2u * MN + y * MW + x / 32] |= 1u << (x & 31);
                if ((x & 1) == 0 && (y & 1) == 0)
                {
                    const bool po = pole((float)x + 0.5f, (float)k);
                    const float d = po ? 0.1f : 0.01f;
                    uint32_t *const px = &snap.p[2 * (slot * RN + (y / 2) * RW + x / 2)];
                    px[0] = po ? half2(-MPx / 2, -MPy / 2) : half2(-MBx / 2, -MBy / 2);
                    memcpy(&px[1], &d, 4);
                }
            }
    auto up = [&](const Pic &p, Img &im) {
        memcpy(io.p, p.data(), p.size() * 4);
        const VkBufferImageCopy c = whole();
        run([&](VkCommandBuffer cb) { vkCmdCopyBufferToImage(cb, io.b, im.i, VK_IMAGE_LAYOUT_GENERAL, 1, &c); });
    };
    up(fa, A);
    up(fb, B);
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    VkSampler smp;
    CK(vkCreateSampler(dev, &sci, nullptr, &smp));
    VkDescriptorPoolSize ps[3] = {{CS, 2}, {ST, 2}, {SB, 4}};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = 1;
    dpi.poolSizeCount = 3;
    dpi.pPoolSizes = ps;
    VkDescriptorPool dp;
    CK(vkCreateDescriptorPool(dev, &dpi, nullptr, &dp));
    VkDescriptorSetAllocateInfo sai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    sai.descriptorPool = dp;
    sai.descriptorSetCount = 1;
    sai.pSetLayouts = &dsl;
    VkDescriptorSet set;
    CK(vkAllocateDescriptorSets(dev, &sai, &set));
    const VkDescriptorImageInfo ii[8] = {{smp, A.v, VK_IMAGE_LAYOUT_GENERAL}, {smp, B.v, VK_IMAGE_LAYOUT_GENERAL}, {VK_NULL_HANDLE, L0.v, VK_IMAGE_LAYOUT_GENERAL},
                                         {}, {}, {}, {VK_NULL_HANDLE, G.v, VK_IMAGE_LAYOUT_GENERAL}, {}};
    const VkDescriptorBufferInfo bi[8] = {{}, {}, {}, {keys.b, 0, VK_WHOLE_SIZE}, {snap.b, 0, VK_WHOLE_SIZE}, {tags.b, 0, VK_WHOLE_SIZE}, {}, {masks.b, 0, VK_WHOLE_SIZE}};
    VkWriteDescriptorSet w[8];
    for (uint32_t i = 0; i < 8; i++)
    {
        w[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, i, 0, 1, types[i], &ii[i], &bi[i], nullptr};
        if (types[i] == SB)
            w[i].pImageInfo = nullptr;
    }
    vkUpdateDescriptorSets(dev, 8, w, 0, nullptr);

    auto check = [&](const Pic &in, float t, uint32_t hud) {
        up(in, G);
        run([&](VkCommandBuffer cb) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipes[0]);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &set, 0, nullptr);
            for (uint32_t h = 0; h < 4; h++)
            {
                const Push p = {seq, 1, t, 0, t, h, hud, 0, (uint32_t)RW, (uint32_t)RH, 2.0f, 0, 0};
                vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(p), &p);
                barrier(cb);
                if (h < 3)
                    vkCmdDispatch(cb, (RW / 8 + 7) / 8, (RH / 8 + 7) / 8, 1);
                else
                    vkCmdDispatch(cb, OW / 8, OH / 8, 1);
            }
            barrier(cb);
            const VkBufferImageCopy c = whole();
            vkCmdCopyImageToBuffer(cb, G.i, VK_IMAGE_LAYOUT_GENERAL, io.b, 1, &c);
        });
        Pic out((size_t)OW * OH);
        memcpy(out.data(), io.p, out.size() * 4);
        return out;
    };
    const uint32_t FULL = 2u | 2048u | 4096u | 8192u, UI_ONLY = 2u | 2048u | 4096u, NOHUD = FULL | 16384u;
    for (const float t : {0.25f, 0.5f, 0.75f})
    {
        printf("---- t %.2f\n", t);
        const Pic truth = frame(t);
        /* 1. a right frame stays as it is */
        Pic out = check(truth, t, FULL);
        long changed = 0, far_off = 0;
        for (size_t i = 0; i < out.size(); i++)
        {
            changed += out[i] != truth[i];
            far_off += dist(out[i], truth[i]) > 60;
        }
        CHECK(changed < 3000 && far_off < 300, "a right frame: %ld of %zu pixels changed, %ld by more than 60 of 1023", changed, out.size(), far_off);
        /* 2. what the console showed */
        Pic bad = truth;
        long n_money = 0, n_drag = 0, n_line = 0;
        std::vector<uint8_t> kind(out.size(), 0);
        for (int y = 0; y < OH; y++)
            for (int x = 0; x < OW; x++)
            {
                const size_t i = (size_t)y * OW + x;
                if (money(x, y)) /* gone from its place ... */
                    bad[i] = scene(x, y, t), kind[i] = 1, n_money++;
                else if (money(x - 90, y + 14)) /* ... and drawn beside it */
                    bad[i] = pack(960, 960, 960), kind[i] = 2, n_drag++;
                else if (x >= 500 && x < 900 && y >= 800 && y < 1200)
                {
                    const uint32_t a = scene(x + 40, y, t), c = scene(x, y, t); /* every line twice, half of each */
                    const uint32_t m = pack((ch(a, 0) + ch(c, 0)) * 0.5f, (ch(a, 1) + ch(c, 1)) * 0.5f, (ch(a, 2) + ch(c, 2)) * 0.5f);
                    if (dist(m, c) > 60)
                        bad[i] = m, kind[i] = 3, n_line++;
                }
            }
        out = check(bad, t, FULL);
        long left[4] = {}, m_wrong = 0, other = 0;
        for (int y = 0; y < OH; y++)
            for (int x = 0; x < OW; x++)
            {
                const size_t i = (size_t)y * OW + x;
                if (kind[i])
                    left[kind[i]] += dist(out[i], truth[i]) > 60;
                else if (marker(x, y, t))
                    m_wrong += out[i] != truth[i];
                else
                    other += dist(out[i], truth[i]) > 60;
            }
        CHECK(left[1] == 0, "the money back in its place: %ld of %ld pixels still wrong", left[1], n_money);
        CHECK(left[2] * 10 < n_drag, "its dragged copy (1 px at the rims beside the real one): %ld of %ld pixels left", left[2], n_drag);
        CHECK(left[3] * 3 < n_line, "lines drawn twice (their rims fit, 1 px): %ld of %ld pixels left", left[3], n_line);
        CHECK(m_wrong < 48 * 48 / 10, "the marker over the scene: %ld of %d pixels changed", m_wrong, 48 * 48);
        CHECK(other < 300, "everywhere else: %ld pixels made worse", other);
        /* 3. the UI part alone (bit 13 off), and no masks: nothing */
        out = check(bad, t, UI_ONLY);
        long um = 0, us = 0;
        for (size_t i = 0; i < out.size(); i++)
            (kind[i] == 1 ? um : us) += kind[i] == 1 ? out[i] != truth[i] : out[i] != bad[i];
        CHECK(um == 0 && us == 0, "UI only: %ld money pixels wrong, %ld others touched", um, us);
        out = check(bad, t, FULL & ~4096u);
        CHECK(out == bad, "without the exact masks: untouched");
        /* 4. a turn too fast for LSFG: a wall of 1500 x 1000 px made of both real frames, one over the other */
        for (const uint32_t hud : {FULL, NOHUD})
        {
            const char *const who = hud == FULL ? "with the masks" : "no HUD yet";
            Pic dbl = truth;
            long n_dbl = 0, left_dbl = 0, soft = 0, hurt = 0, comp = 0, hudpx = 0;
            for (int y = 0; y < OH; y++)
                for (int x = 0; x < OW; x++)
                {
                    const size_t i = (size_t)y * OW + x;
                    if (x >= 200 && x < 1700 && y >= 300 && y < 1300)
                        dbl[i] = mean(fa[i], fb[i]), n_dbl += dist(dbl[i], truth[i]) > 60;
                    else if (x >= 1320 && x < 2520 && y >= 30 && y < 170)
                        dbl[i] = pack(700, 700, 700); /* the compass, somewhere between its two places */
                }
            out = check(dbl, t, hud);
            for (int y = 0; y < OH; y++)
                for (int x = 0; x < OW; x++)
                {
                    const size_t i = (size_t)y * OW + x;
                    if (x >= 200 && x < 1700 && y >= 300 && y < 1300)
                    {
                        left_dbl += dist(dbl[i], truth[i]) > 60 && dist(out[i], truth[i]) > 60;
                        soft += dist(out[i], truth[i]) > 20;
                    }
                    else if (x >= 1320 && x < 2520 && y >= 30 && y < 170)
                        comp += out[i] != dbl[i];
                    else if (money(x, y))
                        hudpx += out[i] != truth[i];
                    else
                        hurt += dist(out[i], truth[i]) > 60;
                }
            CHECK(n_dbl > 50000 && left_dbl * 100 < n_dbl, "%s, both frames over each other: %ld of %ld wrong pixels left", who, left_dbl, n_dbl);
            CHECK(soft < 15000, "%s, ...and no patches: %ld of 1500000 pixels more than 20 of 1023 off", who, soft);
            CHECK(hudpx == 0, "%s, the money, which is right there: %ld pixels changed", who, hudpx);
            CHECK(hurt < 300, "%s, everywhere else: %ld pixels made worse", who, hurt);
            if (hud != FULL)
                CHECK(comp == 0, "%s, the compass: %ld pixels changed", who, comp);
        }
    }
    /* before a HUD only a fast turn is touched: the same pictures, the game says 20 px */
    const std::vector<uint32_t> snap_was(snap.p, snap.p + (size_t)RN * 6);
    for (size_t i = 0; i < (size_t)RN * 3; i++)
        snap.p[2 * i] = half2(-10, 0);
    Pic slow = fa;
    for (int y = 800; y < 1200; y++)
        for (int x = 500; x < 900; x++)
            slow[(size_t)y * OW + x] = pack(1000, 100, 1000);
    CHECK(check(slow, 0.5f, NOHUD) == slow, "no HUD yet, 20 px a real frame: untouched");
    CHECK(check(slow, 0.5f, FULL) != slow, "...with the masks the wrong pixels go");
    memcpy(snap.p, snap_was.data(), snap_was.size() * 4);
    tags.p[sb] = seq | 0x80000000u; /* a menu's frame */
    const Pic menu = check(fa, 0.5f, FULL);
    CHECK(menu == fa, "a menu's left-over motion: untouched");
    CHECK(check(slow, 0.5f, NOHUD) == slow, "...before a HUD too");
    tags.p[sb] = seq;

    /* 5. the Guard: the body, its two real places over each other, before a wall at 0.85 of its depth */
    memset(masks.p, 0, (size_t)MN * 24);
    Pic ga((size_t)OW * OH), gb(ga), gt(ga), gin(ga);
    const float gtime = 0.5f;
    for (int same = 0; same < 2; same++) /* 1: the wall moves as the body does - nothing tells them apart */
    {
        for (int y = 0; y < OH; y++)
            for (int x = 0; x < OW; x++)
            {
                const size_t i = (size_t)y * OW + x;
                ga[i] = guard_scene(x, y, 0.0f), gb[i] = guard_scene(x, y, 1.0f), gt[i] = guard_scene(x, y, gtime);
                gin[i] = body((float)x, (float)y, gtime) ? mean(ga[i], gb[i]) : gt[i];
                for (int k = 0; k < 2 && (x & 1) == 0 && (y & 1) == 0; k++)
                {
                    const bool bo = body((float)x + 0.5f, (float)y + 0.5f, (float)k);
                    const float d = bo ? 0.1f : 0.085f;
                    uint32_t *const px = &snap.p[2 * ((k ? sb : sa) * RN + (y / 2) * RW + x / 2)];
                    px[0] = bo || same ? half2(0, -BODYy / 2) : half2(-MBx / 2, -MBy / 2);
                    memcpy(&px[1], &d, 4);
                }
            }
        up(ga, A), up(gb, B), up(gin, G);
        memset(keys.p, 0, (size_t)RN * 8);
        run([&](VkCommandBuffer cb) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipes[1]);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &set, 0, nullptr);
            for (const uint32_t h : {0u, 1u, 2u, 4u, 3u})
            {
                const Push p = {seq, 1, gtime, 0, gtime, h, 2u | 2048u, 0, (uint32_t)RW, (uint32_t)RH, 2.0f, 0, 0};
                vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(p), &p);
                barrier(cb);
                if (h == 3u)
                    vkCmdDispatch(cb, OW / 8, OH / 8, 1);
                else
                    vkCmdDispatch(cb, h == 0u ? 1 : h == 4u ? RW / 8 : (RW / 8 + 7) / 8, h == 0u ? 1 : h == 4u ? RH / 8 : (RH / 8 + 7) / 8, 1);
            }
            barrier(cb);
            const VkBufferImageCopy c = whole();
            vkCmdCopyImageToBuffer(cb, G.i, VK_IMAGE_LAYOUT_GENERAL, io.b, 1, &c);
        });
        long rim = 0, rim_left = 0, out_bad = 0;
        for (int y = 0; y < OH; y++)
            for (int x = 0; x < OW; x++)
            {
                const size_t i = (size_t)y * OW + x;
                if (!body((float)x, (float)y, gtime))
                    out_bad += dist(io.p[i], gt[i]) > 60;
                else if (x >= BODY0 + 8 && x < BODY0 + 60 && y >= 700 && y < 1900 && dist(gin[i], gt[i]) > 60) /* its rim, down to the legs */
                    rim++, rim_left += dist(io.p[i], gt[i]) > 60;
            }
        if (!same)
        {
            CHECK(rim > 1000 && rim_left * 20 < rim, "the Guard, a wall close behind that slides past: %ld of %ld wrong pixels of the body's rim left", rim_left, rim);
            CHECK(out_bad < 6000, "...and beside the body: %ld pixels made worse", out_bad);
        }
        else
            CHECK(rim_left == rim, "...a wall that moves with the body: left to LSFG (%ld of %ld)", rim_left, rim);
    }
    printf("lsfgchk_gpu_test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
