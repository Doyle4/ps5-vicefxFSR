/* wf_grain_test.cpp - WindyFilm step 5a, the grain: f4_grain.comp (the template, as the console compiles it) and
 * wf_grain.glsl's wf_grain_add (the very file f4_rcas.comp includes, through wf_grain_test.comp), run on lavapipe
 * against wf_grain.h's CPU mirror:
 *   - the template: every stock at the gauges, at random pixels and the tile's edges (it wraps), GPU vs CPU within
 *     fp16; its mean ~0 and its variance (kappa at this pitch / kappa at the tables' 35 mm)^2 per layer, as the PC
 *     normalises it; two frames' templates do not correlate;
 *   - the composite: wf_grain_add vs wf_grain_cpu on the template's own values, every level / stock / B&W, random
 *     light and pixels; B&W moves the three codes alike; the change is unbiased (its mean ~0 at grey).
 *   - labtile: f4_grain.comp with a Lab word bakes the frame's lattice noise - the tile against the CPU's noise (the
 *     cells modulo the period), inside the tile against the per-pixel noise; the composite with the baked flag against
 *     the per-pixel composite; every unbaked grain against the kernel before, bit for bit.
 * usage: wf_grain_test <f4_grain.spv> <wf_grain_test.spv> */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <random>
#include <vector>
#include <vulkan/vulkan.h>
#include "../wf_grain.h"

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
    VkDescriptorPoolSize ps[2] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 8}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 2}};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    dpi.maxSets = 2;
    dpi.poolSizeCount = 2;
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

/* ---------------------------------------------------------------- fp16 */
static float from_half(uint16_t h)
{
    const uint32_t s = (uint32_t)(h >> 15) << 31, e = h >> 10 & 31u, m = h & 1023u;
    uint32_t f;
    if (e == 0)
    {
        if (m == 0)
            f = s;
        else
        {
            float v = (float)m / 1024.0f / 16384.0f;
            return s ? -v : v;
        }
    }
    else if (e == 31)
        f = s | 0x7f800000u | m << 13;
    else
        f = s | (e + 112u) << 23 | m << 13;
    float v;
    memcpy(&v, &f, 4);
    return v;
}

/* ---------------------------------------------------------------- the template */
static Pipe g_tpl, g_add;
/* f4_grain.comp for (stock, gauge) at an output width and a frame: the tile as floats, 3 per texel */
static std::vector<float> gpu_template(const wf_gtemplate &k, uint32_t frame)
{
    Buf u = buf_make(192, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    Buf t = buf_make(WF_GTILE * WF_GTILE * 8u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(u.p, 0, 192);
    const uint32_t wf[2] = {0u, frame};
    memcpy((uint8_t *)u.p + 120, wf, 8);
    memcpy((uint8_t *)u.p + 128, &k, sizeof k);
    pipe_run(g_tpl, {&u, &t}, WF_GTILE / 8u, WF_GTILE / 8u, 0u);
    std::vector<float> r((size_t)WF_GTILE * WF_GTILE * 3u);
    const uint16_t *h = (const uint16_t *)t.p;
    for (size_t i = 0; i < (size_t)WF_GTILE * WF_GTILE; i++)
        r[3 * i] = from_half(h[4 * i]), r[3 * i + 1] = from_half(h[4 * i + 1]), r[3 * i + 2] = from_half(h[4 * i + 2]);
    buf_free(u), buf_free(t);
    return r;
}
static const char *const STOCK[4] = {"Neg 400", "800T", "Slide 50", "B&W 400"};
static const char *const GAUGE[4] = {"8 mm", "16 mm", "35 mm", "65 mm"};
static void test_template(void)
{
    std::mt19937 rng(5);
    for (int stock = 0; stock < 4; stock++)
        for (int gauge : {0, 2, 3})
        {
            const wf_gtemplate k = wf_gtemplate_at(stock, wf_gpitch(gauge, 3840u));
            const uint32_t frame = 1234u + (uint32_t)(stock * 7 + gauge);
            const std::vector<float> g = gpu_template(k, frame);
            const uint32_t seed = wf_gseed(frame);
            double worst = 0.0;
            int bad = 0;
            for (int i = 0; i < 600; i++)
            {
                int x = (int)(rng() % WF_GTILE), y = (int)(rng() % WF_GTILE);
                if (i < 8) /* the edges: the template wraps */
                    x = (i & 1) ? (int)WF_GTILE - 1 : 0, y = (i & 2) ? (int)WF_GTILE - 1 : (i & 4) ? 1 : 0;
                float c[3];
                wf_gtile_cpu(k, seed, x, y, c);
                for (int a = 0; a < 3; a++)
                {
                    const double d = fabs((double)g[((size_t)y * WF_GTILE + (size_t)x) * 3 + (size_t)a] - c[a]);
                    worst = d > worst ? d : worst;
                    bad += d > 2e-3 + 1e-3 * fabs((double)c[a]);
                }
            }
            CHECK(bad == 0, "%s %s: %d of 1800 texels off the CPU (worst %.2g)", STOCK[stock], GAUGE[gauge], bad, worst);
            /* its statistics: mean ~0, the variance the PC's normalisation gives - (kappa / kappa at 35 mm)^2 */
            double sum[3] = {}, sq[3] = {};
            const size_t N = (size_t)WF_GTILE * WF_GTILE;
            for (size_t i = 0; i < N; i++)
                for (int a = 0; a < 3; a++)
                    sum[a] += g[3 * i + (size_t)a], sq[a] += (double)g[3 * i + (size_t)a] * g[3 * i + (size_t)a];
            char line[256];
            int o = snprintf(line, sizeof line, "  template %-8s %-5s reach %u:", STOCK[stock], GAUGE[gauge], k.reach);
            for (int a = 0; a < 3; a++)
            {
                const int lc = a < (int)k.layers - 1 ? a : (int)k.layers - 1;
                const float kap = wf_glayer_at(stock, lc, wf_gpitch(gauge, 3840u)).kappa;
                const float k0 = wf_glayer_at(stock, lc, 36000.0f / 5184.0f).kappa;
                const double mean = sum[a] / (double)N, var = sq[a] / (double)N - mean * mean;
                const double want = (double)(kap / k0) * (kap / k0);
                CHECK(fabs(mean) < 0.03 * sqrt(var) + 1e-6, "%s %s layer %d: mean %.3g (sd %.3g)", STOCK[stock],
                      GAUGE[gauge], a, mean, sqrt(var));
                CHECK(fabs(var / want - 1.0) < 0.12, "%s %s layer %d: variance %.4g, want %.4g", STOCK[stock],
                      GAUGE[gauge], a, var, want);
                o += snprintf(line + o, sizeof line - (size_t)o, " sd %.3f (want %.3f)", sqrt(var), sqrt(want));
            }
            puts(line);
            if (stock == 0 && gauge == 2)
            {
                /* the next frame's template: new grain (the PC regenerates it every frame) */
                const std::vector<float> h = gpu_template(k, frame + 1u);
                double sxy = 0.0, sxx = 0.0, syy = 0.0;
                for (size_t i = 0; i < 3 * N; i++)
                    sxy += (double)g[i] * h[i], sxx += (double)g[i] * g[i], syy += (double)h[i] * h[i];
                const double cor = sxy / sqrt(sxx * syy);
                CHECK(fabs(cor) < 0.01, "frames %u and %u correlate %.3f", frame, frame + 1u, cor);
                printf("  two frames' templates correlate %.4f\n", cor);
            }
        }
}

/* ---------------------------------------------------------------- the composite */
struct It
{
    float L[4];
    int32_t pw[4];
    uint32_t gx[8]; /* Lab's numbers (wf_glab) */
};
static_assert(sizeof(It) == 64, "wf_grain_test.comp's It");
static Buf g_even; /* Even's tables, as fsr4_f4.inc puts them behind the film tables */
static void test_composite(void)
{
    const uint32_t frame = 777u;
    const wf_gtemplate k = wf_gtemplate_at(0, wf_gpitch(2, 3840u));
    /* one template, its frame's (the composite reads it at the frame's offset) */
    Buf u = buf_make(192, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT), t = buf_make(WF_GTILE * WF_GTILE * 8u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(u.p, 0, 192);
    const uint32_t wf[2] = {0u, frame};
    memcpy((uint8_t *)u.p + 120, wf, 8);
    memcpy((uint8_t *)u.p + 128, &k, sizeof k);
    pipe_run(g_tpl, {&u, &t}, WF_GTILE / 8u, WF_GTILE / 8u, 0u);
    const uint16_t *th = (const uint16_t *)t.p;
    auto texel = [&](int x, int y, float n[3]) {
        const size_t i = ((size_t)((uint32_t)y & (WF_GTILE - 1u)) * WF_GTILE + ((uint32_t)x & (WF_GTILE - 1u))) * 4u;
        n[0] = from_half(th[i]), n[1] = from_half(th[i + 1]), n[2] = from_half(th[i + 2]);
    };
    std::mt19937 rng(9);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    std::vector<It> it;
    std::vector<uint32_t> words;
    for (int lvl = 1; lvl <= 3; lvl++)
        for (int st = 0; st < 4; st++)
            for (int bw = 0; bw < 2; bw++)
                words.push_back(wf_gword(lvl, st, bw != 0, 2));
    for (uint32_t w : words)
        for (int i = 0; i < 400; i++)
        {
            It e{};
            const float y = 0.001f * powf(2.0f, 12.0f * U(rng)); /* 0.001 .. 4 */
            for (int a = 0; a < 3; a++)
                e.L[a] = y * powf(2.0f, 1.2f * (U(rng) - 0.5f));
            if (i < 40)
                e.L[0] = e.L[1] = e.L[2] = 0.18f; /* grey: the unbiased check */
            e.pw[0] = (int32_t)(rng() % 3840u), e.pw[1] = (int32_t)(rng() % 2160u), e.pw[2] = (int32_t)w, e.pw[3] = (int32_t)frame;
            it.push_back(e);
        }
    Buf bi = buf_make(it.size() * sizeof(It), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        bo = buf_make(it.size() * 16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memcpy(bi.p, it.data(), it.size() * sizeof(It));
    pipe_run(g_add, {&t, &bi, &bo, &g_even}, (uint32_t)(it.size() + 63) / 64u, 1, (uint32_t)it.size());
    const float *o = (const float *)bo.p;
    int ox, oy;
    wf_goffset(frame, &ox, &oy);
    double worst = 0.0, bwworst = 0.0;
    int bad = 0;
    double gsum = 0.0, gsq = 0.0;
    int gn = 0;
    for (size_t i = 0; i < it.size(); i++)
    {
        const It &e = it[i];
        float n0[3], n1[3], c[3];
        texel(e.pw[0] + ox, e.pw[1] + oy, n0);
        texel((e.pw[0] ^ 1) + ox, e.pw[1] + oy, n1);
        wf_grain_cpu((uint32_t)e.pw[2], e.L, n0, n1, c);
        for (int a = 0; a < 3; a++)
        {
            const double d = fabs((double)o[4 * i + (size_t)a] - c[a]) / (fabs((double)c[a]) + 1e-3);
            worst = d > worst ? d : worst;
            bad += d > 5e-4;
        }
        if (((uint32_t)e.pw[2] & 16u) && e.L[0] == e.L[1] && e.L[1] == e.L[2])
        {
            const float c0 = wf_to_code(o[4 * i]), c1 = wf_to_code(o[4 * i + 1]), c2 = wf_to_code(o[4 * i + 2]);
            const double sp = fmax(fabs(c0 - c1), fabs(c1 - c2));
            bwworst = sp > bwworst ? sp : bwworst;
        }
        if (((uint32_t)e.pw[2] & 3u) == 2u && !((uint32_t)e.pw[2] & 16u) && (e.pw[2] >> 2 & 3) == 0 && e.L[0] == 0.18f)
        {
            const double dcode = wf_to_code(o[4 * i + 1]) - wf_to_code(0.18f);
            gsum += dcode, gsq += dcode * dcode, gn++;
        }
    }
    CHECK(bad == 0, "the composite: %d of %zu values off the CPU (worst %.2g relative)", bad, it.size() * 3, worst);
    CHECK(bwworst < 0.05, "B&W moves the three codes alike: spread %.3g codes", bwworst);
    const double gm = gsum / gn, gsd = sqrt(gsq / gn - gm * gm);
    CHECK(gn >= 30 && fabs(gm) < 0.5 * gsd, "grey's change unbiased: mean %.3g codes, sd %.3g", gm, gsd);
    printf("  composite: %zu items, GPU vs CPU worst %.2g relative; B&W spread %.3g codes; Neg 400 Normal 35 mm at grey: "
           "mean %+.3f, sd %.2f codes of 255\n",
           it.size(), worst, bwworst, gm, gsd);
    buf_free(u), buf_free(t), buf_free(bi), buf_free(bo);
}

/* ---------------------------------------------------------------- 5d: Even and Lab */
/* Even's tables: the PC's g_even (mirrored, the centre at 31, the tail at 63) */
static void test_even_tables(void)
{
    for (int c = 0; c < 3; c++)
    {
        float t[WF_EVEN_N];
        wf_even_table(c, t);
        bool ok = t[31] == (float)WF_EVEN_CENTRE[c] && t[63] == (float)WF_EVEN_TAIL[c] && t[32] == (float)WF_EVEN_UP[c][0] &&
                  t[62] == (float)WF_EVEN_UP[c][30];
        for (int i = 0; i < 31; i++)
            ok = ok && t[i] == -t[62 - i];
        for (int i = 0; i < 62; i++)
            ok = ok && t[i] <= t[i + 1];
        CHECK(ok, "Even table %d is not the PC's", c);
        /* its spread: the change in codes per unit amount (x / 256), u uniform */
        double s = 0.0, q = 0.0;
        const int N = 1 << 16;
        for (int i = 0; i < N; i++)
        {
            const float v = wf_even_value_cpu(t, ((float)i + 0.5f) / (float)N) / 256.0f;
            s += v, q += (double)v * v;
        }
        printf("  Even table %d: mean %+.3f, sd %.3f codes at amount 1\n", c, s / N, sqrt(q / N - (s / N) * (s / N)));
    }
}
/* Lab's numbers: film.rs lab_grain_matches_the_camera (DESIGN 3.20's cells and gains at 5184 and 5616 px) */
static void test_lab_numbers(void)
{
    const struct
    {
        uint32_t width;
        float cells[4], gains[4];
    } cases[2] = {{5184u, {7.2f, 4.0f, 2.16f, 2.0f}, {0.344f, 0.367f, 0.439f, 0.339f}},
                  {5616u, {7.9f, 4.3f, 2.34f, 2.0f}, {0.342f, 0.362f, 0.425f, 0.367f}}};
    for (const auto &cs : cases)
        for (int g = 0; g < 4; g++)
        {
            const wf_glab l = wf_glab_at(g, cs.width);
            const float gain = l.amount / (WF_LAB_GP[g][1] / 100.0f * 0.28f * 255.0f);
            CHECK(fabsf(l.cell - cs.cells[g]) < 0.06f, "%u gauge %d: cell %.3f, want %.2f", cs.width, g, l.cell, cs.cells[g]);
            CHECK(fabsf(gain - cs.gains[g]) < 0.004f, "%u gauge %d: gain %.4f, want %.3f", cs.width, g, gain, cs.gains[g]);
        }
    for (uint32_t w : {1280u, 1920u, 2560u, 3840u, 5184u, 7680u})
        for (int g = 0; g < 4; g++)
        {
            const wf_glab l = wf_glab_at(g, w);
            float sum = l.taps[0];
            for (uint32_t i = 1; i <= l.nt; i++)
                sum += 2.0f * l.taps[i];
            CHECK(l.nt <= 3u && fabsf(sum - 1.0f) < 1e-5f && l.cell >= 1.0f && l.amount > 0.0f,
                  "%u gauge %d: taps %u sum %.6f, cell %.3f, amount %.3f", w, g, l.nt + 1u, sum, l.cell, l.amount);
            if (g == 2)
                printf("  Lab %u px 35 mm: cell %.3f px, %.2f levels a unit, clump taps %u (%.4f %.4f)\n", w, l.cell,
                       l.amount, l.nt + 1u, l.taps[0], l.taps[1]);
        }
    /* labbake (THIET-KE-LABBAKE-1219.md 3): the composite's kernel takes a clump of at most 3 taps no wider than a cell
     * (nt <= 1, cell >= 2 nt): every output width the chain makes (to 3840) and past it, every gauge */
    int dom = 0, out = 0;
    for (uint32_t w = 1280u; w <= 7680u; w += w < 3840u ? 16u : 3840u)
        for (uint32_t w2 : {w, 5184u})
            for (int g = 0; g < 4; g++)
            {
                const wf_glab l = wf_glab_at(g, w2);
                dom++;
                out += !(l.nt <= 1u && l.cell >= 2.0f * (float)l.nt);
                CHECK(l.nt <= 1u && l.cell >= 2.0f * (float)l.nt, "%u gauge %d: taps %u, cell %.3f: past the kernel's domain",
                      w2, g, l.nt + 1u, l.cell);
            }
    printf("  Lab's kernel domain (nt <= 1, cell >= 2 nt): %d widths x gauges, %d past it\n", dom, out);
}
static Pipe g_old; /* labbake: wf_grain_test.comp over wf_grain.glsl of 09d6e16 (run_wf_grain_test.sh); none: skipped */
static bool g_have_old = false;
/* labbake (THIET-KE-LABBAKE-1219.md 4): Lab's grain by the kernel against the one before (09d6e16): 1 tap (outputs under
 * 2681 px) bit for bit; 3 taps within 0.00025 display codes, at least 95 % of the values bit for bit. 200 000 items a
 * width x gauge x colour / B&W, the frame random */
static void test_lab_old(void)
{
    if (!g_have_old)
    {
        printf("  Lab vs the kernel before labbake: no old kernel, not compared\n");
        return;
    }
    std::mt19937 rng(1219);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    const size_t N = 200000;
    std::vector<It> it(N);
    Buf t = buf_make(16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf bi = buf_make(N * sizeof(It), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT), bn = buf_make(N * 16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        bo = buf_make(N * 16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    for (uint32_t w : {1280u, 1920u, 2560u, 3200u, 3840u})
    {
        double worst = 0.0;
        size_t same = 0, all = 0;
        int far = 0;
        bool one_tap = true;
        for (int gg = 0; gg < 4; gg++)
            for (int bw = 0; bw < 2; bw++)
            {
                const uint32_t word = wf_gword(7, bw ? 3 : 0, bw != 0, gg);
                const wf_glab gl = wf_glab_at(gg, w);
                one_tap = one_tap && gl.nt == 0u;
                for (It &e : it)
                {
                    e = It{};
                    const float y = 0.001f * powf(2.0f, 12.0f * U(rng));
                    for (int a = 0; a < 3; a++)
                        e.L[a] = y * powf(2.0f, 1.2f * (U(rng) - 0.5f));
                    e.pw[0] = (int32_t)(rng() % w), e.pw[1] = (int32_t)(rng() % (w * 9u / 16u));
                    e.pw[2] = (int32_t)word, e.pw[3] = (int32_t)rng();
                    memcpy(e.gx, &gl, sizeof gl);
                }
                memcpy(bi.p, it.data(), N * sizeof(It));
                pipe_run(g_add, {&t, &bi, &bn, &g_even}, (uint32_t)(N + 63) / 64u, 1, (uint32_t)N);
                pipe_run(g_old, {&t, &bi, &bo, &g_even}, (uint32_t)(N + 63) / 64u, 1, (uint32_t)N);
                const float *n = (const float *)bn.p, *o = (const float *)bo.p;
                for (size_t i = 0; i < N; i++)
                    for (int a = 0; a < 3; a++)
                    {
                        const float x = n[4 * i + (size_t)a], z = o[4 * i + (size_t)a];
                        all++;
                        if (memcmp(&x, &z, 4) == 0)
                        {
                            same++;
                            continue;
                        }
                        const double d = fabs((double)wf_to_code(x) - wf_to_code(z));
                        worst = d > worst ? d : worst;
                        far += !(d <= 0.00025);
                    }
            }
        if (one_tap)
            CHECK(same == all, "Lab %u px (1 tap): %zu of %zu values differ from the kernel before", w, all - same, all);
        else
            CHECK(far == 0 && (double)same >= 0.95 * (double)all,
                  "Lab %u px (3 taps): %d values past 0.00025 codes (worst %.3g), %.2f %% bit for bit", w, far, worst,
                  100.0 * (double)same / (double)all);
        printf("  Lab %u px (%s) vs the kernel before: %.2f %% of %zu values bit for bit, worst %.3g codes\n", w,
               one_tap ? "1 tap" : "3 taps", 100.0 * (double)same / (double)all, all, worst);
    }
    buf_free(t), buf_free(bi), buf_free(bn), buf_free(bo);
}
static void test_even_lab(void)
{
    std::mt19937 rng(21);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    std::vector<It> it;
    struct Case
    {
        uint32_t word, width;
    };
    std::vector<Case> cases;
    for (int lvl = 4; lvl <= 6; lvl++)
        for (int gg = 0; gg < 4; gg++)
            for (int bw = 0; bw < 2; bw++)
                cases.push_back({wf_gword(lvl, bw ? 3 : 0, bw != 0, gg), 3840u});
    for (uint32_t w : {1920u, 2560u, 3840u})
        for (int gg = 0; gg < 4; gg++)
            for (int bw = 0; bw < 2; bw++)
                cases.push_back({wf_gword(7, bw ? 3 : 1, bw != 0, gg), w});
    const uint32_t frame = 4242u;
    for (const Case &c : cases)
    {
        const wf_glab gl = wf_glab_at((int)(c.word >> 5 & 3u), c.width);
        for (int i = 0; i < 300; i++)
        {
            It e{};
            const float y = 0.001f * powf(2.0f, 12.0f * U(rng));
            for (int a = 0; a < 3; a++)
                e.L[a] = y * powf(2.0f, 1.2f * (U(rng) - 0.5f));
            if (i < 60)
                e.L[0] = e.L[1] = e.L[2] = i < 30 ? 0.18f : 0.02f; /* grey and a dark grey */
            e.pw[0] = (int32_t)(rng() % c.width), e.pw[1] = (int32_t)(rng() % (c.width * 9u / 16u));
            e.pw[2] = (int32_t)c.word, e.pw[3] = (int32_t)frame;
            if (wf_gkind(c.word) == WF_GKIND_LAB && i >= 60 && i < 72)
            {
                /* labbake: the frame's corners (negative cells on the shifted lattices) at frames 4242, 0 and ~0 (the
                 * hash's wrap) */
                const int k = i - 60, cx[4] = {0, 1, 0, (int)c.width - 1}, cy[4] = {0, 0, 1, (int)(c.width * 9u / 16u) - 1};
                e.pw[0] = cx[k & 3], e.pw[1] = cy[k & 3];
                e.pw[3] = k < 4 ? (int32_t)frame : k < 8 ? 0 : (int32_t)0xFFFFFFFFu;
            }
            if (wf_gkind(c.word) == WF_GKIND_LAB)
                memcpy(e.gx, &gl, sizeof gl);
            it.push_back(e);
        }
    }
    Buf t = buf_make(16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf bi = buf_make(it.size() * sizeof(It), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        bo = buf_make(it.size() * 16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memcpy(bi.p, it.data(), it.size() * sizeof(It));
    pipe_run(g_add, {&t, &bi, &bo, &g_even}, (uint32_t)(it.size() + 63) / 64u, 1, (uint32_t)it.size());
    const float *o = (const float *)bo.p;
    double worst[2] = {0.0, 0.0};
    int bad[2] = {0, 0}, moved[2] = {0, 0};
    /* per case at grey and dark grey: the code change's mean and sd (Even: alike at both) */
    double bwspread = 0.0;
    for (size_t i = 0; i < it.size(); i++)
    {
        const It &e = it[i];
        const uint32_t w = (uint32_t)e.pw[2];
        const int lab = wf_gkind(w) == WF_GKIND_LAB;
        float c[3];
        if (lab)
        {
            wf_glab gl;
            memcpy(&gl, e.gx, sizeof gl);
            wf_grain_lab_cpu(w, gl, e.L, e.pw[0], e.pw[1], (uint32_t)e.pw[3], c);
        }
        else
            wf_grain_even_cpu(w, e.L, e.pw[0], e.pw[1], (uint32_t)e.pw[3], c);
        for (int a = 0; a < 3; a++)
        {
            /* in codes: what the eye sees */
            const double d = fabs((double)wf_to_code(o[4 * i + (size_t)a]) - wf_to_code(c[a]));
            worst[lab] = d > worst[lab] ? d : worst[lab];
            bad[lab] += d > 0.02;
            moved[lab] += fabs((double)wf_to_code(c[a]) - wf_to_code(e.L[a])) > 0.05;
        }
        if (lab && (w & 16u) && e.L[0] == e.L[1] && e.L[1] == e.L[2])
        {
            const double sp = fmax(fabs(wf_to_code(o[4 * i]) - wf_to_code(o[4 * i + 1])),
                                   fabs(wf_to_code(o[4 * i + 1]) - wf_to_code(o[4 * i + 2])));
            bwspread = sp > bwspread ? sp : bwspread;
        }
    }
    CHECK(bad[0] == 0, "Even: %d values off the CPU (worst %.3g codes)", bad[0], worst[0]);
    CHECK(bad[1] == 0, "Lab: %d values off the CPU (worst %.3g codes)", bad[1], worst[1]);
    CHECK(moved[0] > (int)it.size() / 4 && moved[1] > (int)it.size() / 8, "the grain moved %d / %d values", moved[0], moved[1]);
    CHECK(bwspread < 0.05, "Lab B&W moves the three codes alike: spread %.3g codes", bwspread);
    printf("  Even / Lab: %zu items, GPU vs CPU worst %.3g / %.3g codes; Lab B&W spread %.3g codes\n", it.size(), worst[0],
           worst[1], bwspread);
    buf_free(t), buf_free(bi), buf_free(bo);
    /* the statistics on the CPU mirror (the GPU matches it above): grey 0.18 and 0.02, a 256 x 256 patch */
    for (int kind = 0; kind < 2; kind++)
        for (int gg : {1, 2})
        {
            const uint32_t w = kind == 0 ? wf_gword(5, 0, false, gg) : wf_gword(7, 0, false, gg);
            const wf_glab gl = wf_glab_at(gg, 3840u);
            double m[2], sd[2];
            for (int lv = 0; lv < 2; lv++)
            {
                const float g = lv == 0 ? 0.18f : 0.02f, L[3] = {g, g, g};
                const float v0 = wf_to_code(g);
                double s = 0.0, q = 0.0;
                int n = 0;
                for (int y = 0; y < 256; y++)
                    for (int x = 0; x < 256; x++)
                    {
                        float c[3];
                        if (kind == 0)
                            wf_grain_even_cpu(w, L, x, y, 99u, c);
                        else
                            wf_grain_lab_cpu(w, gl, L, x, y, 99u, c);
                        const double d = wf_to_code(c[1]) - v0;
                        s += d, q += d * d, n++;
                    }
                m[lv] = s / n, sd[lv] = sqrt(q / n - m[lv] * m[lv]);
            }
            CHECK(fabs(m[0]) < 0.1 * sd[0] && fabs(m[1]) < 0.1 * sd[1], "%s %s: biased (%.3f, %.3f codes)",
                  kind ? "Lab" : "Even Normal", GAUGE[gg], m[0], m[1]);
            if (kind == 0)
                CHECK(fabs(sd[1] / sd[0] - 1.0) < 0.05, "Even Normal %s: sd %.3f at grey, %.3f dark: not even", GAUGE[gg],
                      sd[0], sd[1]);
            printf("  %-11s %-5s at 3840: grey %+.3f sd %.3f codes, dark grey %+.3f sd %.3f codes\n",
                   kind ? "Lab" : "Even Normal", GAUGE[gg], m[0], sd[0], m[1], sd[1]);
        }
}

/* ---------------------------------------------------------------- labtile: Lab's noise baked into the template */
/* f4_grain.comp with a Lab word: the tile of the frame's lattice noise (gb: wf_glab_baked's numbers) */
static Buf lab_tile(const wf_glab &gb, uint32_t word, uint32_t frame)
{
    Buf u = buf_make(192, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    Buf t = buf_make(WF_GTILE * WF_GTILE * 8u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(u.p, 0, 192);
    memset(t.p, 0xff, WF_GTILE * WF_GTILE * 8u); /* NaN halves: a texel the kernel did not write shows */
    const uint32_t wf[2] = {word, frame};
    memcpy((uint8_t *)u.p + 120, wf, 8);
    memcpy((uint8_t *)u.p + 128, &gb, sizeof gb);
    pipe_run(g_tpl, {&u, &t}, WF_GTILE / 8u, WF_GTILE / 8u, 0u);
    buf_free(u);
    return t;
}
static void test_lab_tile(void)
{
    /* the period: a whole number of cells in the 512 px tile, the composite kernel's clump; the flag only from
     * wf_glab_baked; 4K at 35 mm (the console's default pair) bakes */
    int nper = 0, nall = 0;
    for (uint32_t w = 1280u; w <= 3840u; w += 16u)
        for (int g = 0; g < 4; g++)
        {
            const wf_glab l = wf_glab_at(g, w), b = wf_glab_baked(l);
            const uint32_t p = wf_glab_period(l);
            nall++, nper += p != 0u;
            CHECK((l.nt & ~WF_GLAB_NT) == 0u, "%u gauge %d: wf_glab_at set the tile's bits (0x%x)", w, g, l.nt);
            if (p == 0u)
                CHECK(memcmp(&l, &b, sizeof l) == 0, "%u gauge %d: no period, yet wf_glab_baked changed the numbers", w, g);
            else
                CHECK(p >= 4u && p <= WF_GTILE && fabsf((float)p * l.cell - (float)WF_GTILE) <= 1e-3f &&
                          (l.nt & WF_GLAB_NT) <= 1u && l.cell >= 2.0f * (float)(l.nt & WF_GLAB_NT) &&
                          b.nt == (l.nt | p << 8 | WF_GLAB_BAKED) && b.cell == l.cell && b.amount == l.amount &&
                          b.zones == l.zones && memcmp(b.taps, l.taps, sizeof l.taps) == 0,
                      "%u gauge %d: period %u, cell %.4f, nt 0x%x -> 0x%x", w, g, p, l.cell, l.nt, b.nt);
        }
    CHECK(wf_glab_period(wf_glab_at(2, 3840u)) == 256u, "3840 px at 35 mm: period %u cells, want 256 (cell %.3f)",
          wf_glab_period(wf_glab_at(2, 3840u)), wf_glab_at(2, 3840u).cell);
    printf("  labtile: %d of %d widths x gauges (1280..3840 by 16) have a period that divides the tile; 3840:", nper, nall);
    for (int g = 0; g < 4; g++)
        printf(" %s %u", GAUGE[g], wf_glab_period(wf_glab_at(g, 3840u)));
    printf(" cells\n");
    /* a wrong word keeps the per-pixel form: a clump past the kernel, a period under 4, a cell that does not divide */
    {
        wf_glab l = wf_glab_at(2, 3840u);
        l.nt = 2u;
        CHECK(wf_glab_period(l) == 0u, "a clump of 5 taps bakes");
        l = wf_glab_at(2, 3840u), l.cell = 2.34f;
        CHECK(wf_glab_period(l) == 0u, "a cell of 2.34 px bakes");
        l.cell = 256.0f, l.nt = 0u;
        CHECK(wf_glab_period(l) == 0u, "a period of 2 cells bakes");
    }
    std::mt19937 rng(1220);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    struct Case
    {
        uint32_t width;
        int gauge;
    };
    std::vector<Case> cases = {{3840u, 2}, {3840u, 3}}; /* the console's default, and a second gauge when it bakes */
    for (uint32_t w = 1280u; w <= 3840u && cases.size() < 6u; w += 16u) /* + the first others that bake: other cells */
        for (int g = 0; g < 4 && cases.size() < 6u; g++)
        {
            const wf_glab l = wf_glab_at(g, w);
            bool seen = false;
            for (const Case &c : cases)
                seen = seen || wf_glab_at(c.gauge, c.width).cell == l.cell;
            if (wf_glab_period(l) != 0u && !seen)
                cases.push_back({w, g});
        }
    for (const Case &cs : cases)
        for (int bw = 0; bw < 2; bw++)
        {
            const wf_glab gl = wf_glab_at(cs.gauge, cs.width), gb = wf_glab_baked(gl);
            const uint32_t per = wf_glab_period(gl);
            if (per == 0u)
                continue;
            const uint32_t word = wf_gword(7, bw ? 3 : 0, bw != 0, cs.gauge);
            const uint32_t frame = 20261220u + (uint32_t)cs.gauge * 977u + cs.width;
            Buf t = lab_tile(gb, word, frame);
            const uint16_t *th = (const uint16_t *)t.p;
            auto texel = [&](int x, int y, float n[3]) {
                const size_t i = ((size_t)((uint32_t)y & (WF_GTILE - 1u)) * WF_GTILE + ((uint32_t)x & (WF_GTILE - 1u))) * 4u;
                n[0] = from_half(th[i]), n[1] = from_half(th[i + 1]), n[2] = from_half(th[i + 2]);
            };
            /* 1: every texel written and finite; the tile against the CPU's noise with the cells modulo the period,
             * at random texels and the tile's edges and corners (the wrap), within fp16 */
            int holes = 0;
            for (size_t i = 0; i < (size_t)WF_GTILE * WF_GTILE; i++)
                for (int a = 0; a < 3; a++)
                    holes += !(fabsf(from_half(th[4 * i + (size_t)a])) < 4.0f);
            CHECK(holes == 0, "%u %s: %d tile values not written or not finite", cs.width, GAUGE[cs.gauge], holes);
            double worst = 0.0, iworst = 0.0;
            int bad = 0, ibad = 0, inner = 0, edge_diff = 0;
            for (int i = 0; i < 3000; i++)
            {
                int x = (int)(rng() % WF_GTILE), y = (int)(rng() % WF_GTILE);
                if (i < 64) /* the edges and corners */
                    x = (i & 1) ? (int)WF_GTILE - 1 - (i >> 4 & 1) : (i >> 4 & 1), y = (i & 2) ? (int)WF_GTILE - 1 - (i >> 5 & 1) : (i & 4) ? (int)(rng() % WF_GTILE) : (i >> 5 & 1);
                float n[3], c[3], pp[3];
                texel(x, y, n);
                wf_lab_noise_cpu(gl, x, y, frame, (int)per, c);
                wf_lab_noise_cpu(gl, x, y, frame, 0, pp);
                /* 2: inside the tile (every cell 0 .. period - 1: two cells and a clump tap off the border) the tile is
                 * the per-pixel noise of that pixel */
                const int m = (int)ceilf(3.0f * gl.cell) + 1;
                const bool in = x >= m && y >= m && x < (int)WF_GTILE - m && y < (int)WF_GTILE - m;
                for (int a = 0; a < 3; a++)
                {
                    const double d = fabs((double)n[a] - c[a]);
                    worst = d > worst ? d : worst;
                    bad += d > 2e-3 + 1e-3 * fabs((double)c[a]);
                    if (in)
                    {
                        const double e = fabs((double)n[a] - pp[a]);
                        iworst = e > iworst ? e : iworst;
                        ibad += e > 2e-3 + 1e-3 * fabs((double)pp[a]);
                        inner++;
                        CHECK(c[a] == pp[a], "%u %s (%d, %d) ch %d: inside the tile the wrapped CPU noise %.9g is not the "
                              "per-pixel one %.9g", cs.width, GAUGE[cs.gauge], x, y, a, c[a], pp[a]);
                    }
                    else if (i < 64)
                        edge_diff += c[a] != pp[a];
                }
            }
            CHECK(bad == 0, "%u %s: %d tile values off the CPU's wrapped noise (worst %.2g)", cs.width, GAUGE[cs.gauge], bad, worst);
            CHECK(ibad == 0 && inner > 6000, "%u %s: inside the tile %d of %d values off the per-pixel noise (worst %.2g)",
                  cs.width, GAUGE[cs.gauge], ibad, inner, iworst);
            CHECK(edge_diff > 0, "%u %s: the wrap changed nothing at the tile's border (the test's border is not one)",
                  cs.width, GAUGE[cs.gauge]);
            /* 3: no seam - across the tile's border the wrapped noise is one field: at pixel 512 + x it is the value at
             * x (the CPU's, the cells modulo the period) */
            int seam = 0;
            for (int i = 0; i < 400; i++)
            {
                const int x = (int)(rng() % 12u), y = (int)(rng() % WF_GTILE);
                float a0[3], a1[3], b0[3], b1[3];
                wf_lab_noise_cpu(gl, x, y, frame, (int)per, a0);
                wf_lab_noise_cpu(gl, x + (int)WF_GTILE, y, frame, (int)per, a1);
                wf_lab_noise_cpu(gl, y, x, frame, (int)per, b0);
                wf_lab_noise_cpu(gl, y, x + (int)WF_GTILE, frame, (int)per, b1);
                for (int a = 0; a < 3; a++)
                    seam += fabsf(a0[a] - a1[a]) > 1e-4f || fabsf(b0[a] - b1[a]) > 1e-4f;
            }
            CHECK(seam == 0, "%u %s: %d values differ a tile apart (the wrapped noise is not periodic)", cs.width,
                  GAUGE[cs.gauge], seam);
            /* 4: the composite (wf_grain_add, as f4_rcas.comp runs it): with the baked flag it reads the tile - the CPU's
             * composite on the tile's texel; inside the first tile it is the per-pixel composite's light (the flag
             * clear, the same kernel) within the tile's fp16; a tile away the same texel, bit for bit */
            std::vector<It> it;
            for (int i = 0; i < 1500; i++)
            {
                It e{};
                const float y = 0.001f * powf(2.0f, 12.0f * U(rng));
                for (int a = 0; a < 3; a++)
                    e.L[a] = y * powf(2.0f, 1.2f * (U(rng) - 0.5f));
                if (i < 200)
                    e.L[0] = e.L[1] = e.L[2] = i < 100 ? 0.18f : 0.02f;
                const int m = (int)ceilf(3.0f * gl.cell) + 1;
                e.pw[0] = m + (int32_t)(rng() % (WF_GTILE - 2u * (uint32_t)m)), e.pw[1] = m + (int32_t)(rng() % (WF_GTILE - 2u * (uint32_t)m));
                e.pw[2] = (int32_t)word, e.pw[3] = (int32_t)frame;
                memcpy(e.gx, &gb, sizeof gb);
                it.push_back(e); /* 3 i: baked, inside the first tile */
                memcpy(e.gx, &gl, sizeof gl);
                it.push_back(e); /* 3 i + 1: per pixel, the same pixel and light */
                memcpy(e.gx, &gb, sizeof gb);
                e.pw[0] += (int32_t)(WF_GTILE * (1u + rng() % 6u)), e.pw[1] += (int32_t)(WF_GTILE * (rng() % 4u));
                it.push_back(e); /* 3 i + 2: baked, whole tiles away */
            }
            Buf bi = buf_make(it.size() * sizeof(It), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
                bo = buf_make(it.size() * 16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
            memcpy(bi.p, it.data(), it.size() * sizeof(It));
            pipe_run(g_add, {&t, &bi, &bo, &g_even}, (uint32_t)(it.size() + 63) / 64u, 1, (uint32_t)it.size());
            const float *o = (const float *)bo.p;
            int cbad = 0, pbad = 0, tbad = 0, moved = 0;
            double cworst = 0.0, pworst = 0.0, bwspread = 0.0;
            for (size_t i = 0; i + 2 < it.size(); i += 3)
            {
                const It &e = it[i];
                float n[3], c[3];
                texel(e.pw[0], e.pw[1], n);
                wf_grain_lab_cpu(word, gl, e.L, e.pw[0], e.pw[1], frame, c, n);
                for (int a = 0; a < 3; a++)
                {
                    const double d = fabs((double)wf_to_code(o[4 * i + (size_t)a]) - wf_to_code(c[a]));
                    const double q = fabs((double)wf_to_code(o[4 * i + (size_t)a]) - wf_to_code(o[4 * (i + 1) + (size_t)a]));
                    cworst = d > cworst ? d : cworst, pworst = q > pworst ? q : pworst;
                    cbad += d > 0.02, pbad += q > 0.02;
                    moved += fabs((double)wf_to_code(o[4 * i + (size_t)a]) - wf_to_code(e.L[a])) > 0.05;
                }
                tbad += memcmp(&o[4 * i], &o[4 * (i + 2)], 12) != 0;
                if (bw && e.L[0] == e.L[1] && e.L[1] == e.L[2])
                    bwspread = fmax(bwspread, fmax(fabs(wf_to_code(o[4 * i]) - wf_to_code(o[4 * i + 1])),
                                                   fabs(wf_to_code(o[4 * i + 1]) - wf_to_code(o[4 * i + 2]))));
            }
            CHECK(cbad == 0, "%u %s%s: the baked composite: %d values off the CPU on the tile's texel (worst %.3g codes)",
                  cs.width, GAUGE[cs.gauge], bw ? " B&W" : "", cbad, cworst);
            CHECK(pbad == 0, "%u %s%s: the baked composite: %d values off the per-pixel composite (worst %.3g codes)",
                  cs.width, GAUGE[cs.gauge], bw ? " B&W" : "", pbad, pworst);
            CHECK(tbad == 0, "%u %s%s: %d pixels whole tiles apart differ", cs.width, GAUGE[cs.gauge], bw ? " B&W" : "", tbad);
            CHECK(moved > (int)it.size() / 8, "%u %s%s: the baked grain moved %d values only", cs.width, GAUGE[cs.gauge],
                  bw ? " B&W" : "", moved);
            CHECK(bwspread < 0.05, "%u %s: baked B&W moves the three codes alike: spread %.3g codes", cs.width,
                  GAUGE[cs.gauge], bwspread);
            /* 5: the tile's statistics are the per-pixel field's (the CPU's, a 256 x 256 patch): mean ~0, the same sd */
            double ts = 0.0, tq = 0.0, ps = 0.0, pq = 0.0;
            for (int y = 0; y < 256; y++)
                for (int x = 0; x < 256; x++)
                {
                    float n[3], pp[3];
                    texel(x + 128, y + 128, n);
                    wf_lab_noise_cpu(gl, x + 4000, y + 3000, frame + 1u, 0, pp); /* another place and frame */
                    ts += n[1], tq += (double)n[1] * n[1], ps += pp[1], pq += (double)pp[1] * pp[1];
                }
            const double N = 65536.0, tsd = sqrt(tq / N - ts / N * (ts / N)), psd = sqrt(pq / N - ps / N * (ps / N));
            CHECK(fabs(ts / N) < 0.05 * tsd && fabs(tsd / psd - 1.0) < 0.05, "%u %s: the tile's mean %.4f sd %.4f, per pixel sd %.4f",
                  cs.width, GAUGE[cs.gauge], ts / N, tsd, psd);
            if (!bw)
                printf("  labtile %u px %-5s: cell %.3f px, period %u cells, taps %u: tile vs CPU worst %.2g, inside vs per pixel "
                       "worst %.2g; composite vs CPU %.3g codes, vs per pixel %.3g codes; sd %.4f (per pixel %.4f)\n",
                       cs.width, GAUGE[cs.gauge], gl.cell, per, (gl.nt & WF_GLAB_NT) * 2u + 1u, worst, iworst, cworst, pworst, tsd, psd);
            /* 6: a new frame, a new tile */
            if (!bw && cs.width == 3840u && cs.gauge == 2)
            {
                Buf t2 = lab_tile(gb, word, frame + 1u);
                const uint16_t *t2h = (const uint16_t *)t2.p;
                double sxy = 0.0, sxx = 0.0, syy = 0.0;
                for (size_t i = 0; i < (size_t)WF_GTILE * WF_GTILE * 4u; i++)
                    if ((i & 3u) != 3u)
                    {
                        const double a = from_half(th[i]), b = from_half(t2h[i]);
                        sxy += a * b, sxx += a * a, syy += b * b;
                    }
                CHECK(fabs(sxy / sqrt(sxx * syy)) < 0.01, "labtile: two frames' tiles correlate %.3f", sxy / sqrt(sxx * syy));
                buf_free(t2);
            }
            buf_free(t), buf_free(bi), buf_free(bo);
        }
}
static Pipe g_pre; /* labtile: wf_grain_test.comp over wf_grain.glsl of 8d2cfdb (the commit before labtile); none: skipped */
static bool g_have_pre = false;
/* labtile: every grain that is not a baked Lab - the tone's (on a template), Even (Kept and in highlights), Lab per
 * pixel - is the kernel before's light bit for bit */
static void test_same_as_pre(void)
{
    if (!g_have_pre)
    {
        printf("  every unbaked grain vs the kernel before labtile: no kernel before, not compared\n");
        return;
    }
    const uint32_t frame = 919u;
    const wf_gtemplate k = wf_gtemplate_at(0, wf_gpitch(2, 3840u));
    Buf u = buf_make(192, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT), t = buf_make(WF_GTILE * WF_GTILE * 8u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(u.p, 0, 192);
    const uint32_t wf[2] = {wf_gword(2, 0, false, 2), frame}; /* a tone word in the UBO: the template as before */
    memcpy((uint8_t *)u.p + 120, wf, 8);
    memcpy((uint8_t *)u.p + 128, &k, sizeof k);
    pipe_run(g_tpl, {&u, &t}, WF_GTILE / 8u, WF_GTILE / 8u, 0u);
    std::mt19937 rng(8);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    std::vector<It> it;
    size_t nk[3] = {0, 0, 0};
    for (int lvl = 1; lvl <= 7; lvl++)
        for (int st = 0; st < 4; st++)
            for (int gg = 0; gg < 4; gg++)
                for (int hl = 0; hl < (lvl >= 4 && lvl <= 6 ? 3 : 1); hl++)
                    for (uint32_t w : {1920u, 2560u, 3840u})
                        for (int i = 0; i < 40; i++)
                        {
                            It e{};
                            const float y = 0.001f * powf(2.0f, 13.0f * U(rng));
                            for (int a = 0; a < 3; a++)
                                e.L[a] = y * powf(2.0f, 1.2f * (U(rng) - 0.5f));
                            e.pw[0] = (int32_t)(rng() % w), e.pw[1] = (int32_t)(rng() % (w * 9u / 16u));
                            e.pw[2] = (int32_t)wf_gword(lvl, st, st == 3, gg, hl * 2);
                            e.pw[3] = lvl <= 3 ? (int32_t)frame : (int32_t)rng();
                            if (lvl == 7)
                            {
                                const wf_glab gl = wf_glab_at(gg, w);
                                memcpy(e.gx, &gl, sizeof gl);
                            }
                            else if (hl)
                            {
                                const float fade = wf_ghl_fade(hl * 2);
                                memcpy(&e.gx[0], &fade, 4);
                            }
                            nk[wf_gkind((uint32_t)e.pw[2])]++;
                            it.push_back(e);
                        }
    Buf bi = buf_make(it.size() * sizeof(It), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        bn = buf_make(it.size() * 16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT), bo = buf_make(it.size() * 16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memcpy(bi.p, it.data(), it.size() * sizeof(It));
    pipe_run(g_add, {&t, &bi, &bn, &g_even}, (uint32_t)(it.size() + 63) / 64u, 1, (uint32_t)it.size());
    pipe_run(g_pre, {&t, &bi, &bo, &g_even}, (uint32_t)(it.size() + 63) / 64u, 1, (uint32_t)it.size());
    size_t diff[3] = {0, 0, 0}, moved = 0;
    const float *n = (const float *)bn.p, *o = (const float *)bo.p;
    for (size_t i = 0; i < it.size(); i++)
    {
        diff[wf_gkind((uint32_t)it[i].pw[2])] += memcmp(&n[4 * i], &o[4 * i], 12) != 0;
        moved += n[4 * i + 1] != it[i].L[1];
    }
    CHECK(diff[0] == 0 && diff[1] == 0 && diff[2] == 0, "against the kernel before labtile: %zu tone, %zu Even, %zu Lab "
          "(per pixel) items differ", diff[0], diff[1], diff[2]);
    CHECK(moved > it.size() / 2, "the items are grained (%zu of %zu moved)", moved, it.size());
    printf("  every unbaked grain vs the kernel before labtile: %zu tone, %zu Even, %zu Lab (per pixel) items bit for bit "
           "(%zu / %zu / %zu differ)\n", nk[0], nk[1], nk[2], diff[0], diff[1], diff[2]);
    buf_free(u), buf_free(t), buf_free(bi), buf_free(bn), buf_free(bo);
}

/* film_grain_highlights (wf_grain.h WF_GHL_BIT / wf_ghl_fade): Even only; Kept is today's to the bit */
static void test_even_hl(void)
{
    /* the word: the flag only for Even with hl 1..4, no other bit moves */
    for (int l = 0; l <= 8; l++)
        for (int st = 0; st < 4; st++)
            for (int gg = 0; gg < 4; gg++)
                for (int hl = -1; hl <= 5; hl++)
                {
                    const uint32_t w0 = wf_gword(l, st, st == 3, gg), w = wf_gword(l, st, st == 3, gg, hl);
                    const bool even = w0 != 0u && wf_gkind(w0) == WF_GKIND_EVEN;
                    CHECK((w0 & WF_GHL_BIT) == 0u && w == (even && hl > 0 ? w0 | WF_GHL_BIT : w0),
                          "hl word %d %d %d hl %d: 0x%x from 0x%x", l, st, gg, hl, w, w0);
                }
    CHECK(wf_ghl_fade(0) == 0.0f && wf_ghl_fade(1) == 0.25f && wf_ghl_fade(4) == 1.0f && wf_ghl_fade(9) == 1.0f &&
              wf_ghl_fade(-3) == 0.0f,
          "wf_ghl_fade: 0, 0.25 .. 1, clamped");
    std::mt19937 rng(77);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    std::vector<It> it;
    const uint32_t frame = 515u, junk[3] = {0x7fc00000u, 0x3f800000u, 0xdeadbeefu};
    for (int lvl = 4; lvl <= 6; lvl++)
        for (int gg = 0; gg < 4; gg++)
            for (int hl = 0; hl < WF_NGHL; hl++)
                for (int i = 0; i < 120; i++)
                {
                    It e{};
                    const float y = i < 20 ? 8.0f * U(rng) + 1.0f : 0.001f * powf(2.0f, 13.0f * U(rng)); /* HDR too */
                    for (int a = 0; a < 3; a++)
                        e.L[a] = y * powf(2.0f, 1.4f * (U(rng) - 0.5f));
                    if (i % 10 == 1)
                        e.L[0] = 0.95f, e.L[1] = e.L[2] = 0.025f; /* a saturated lamp core: red high, the rest low */
                    e.pw[0] = (int32_t)(rng() % 3840u), e.pw[1] = (int32_t)(rng() % 2160u), e.pw[3] = (int32_t)frame;
                    const float fade = wf_ghl_fade(hl);
                    e.pw[2] = (int32_t)wf_gword(lvl, 0, false, gg, hl);
                    memcpy(&e.gx[0], &fade, 4);
                    it.push_back(e);
                    if (hl == 0) /* Kept with junk where a fade would be: the same bits as with nothing there */
                        for (uint32_t j : junk)
                        {
                            It k = e;
                            k.gx[0] = j;
                            it.push_back(k);
                        }
                }
    Buf t = buf_make(16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf bi = buf_make(it.size() * sizeof(It), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        bo = buf_make(it.size() * 16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memcpy(bi.p, it.data(), it.size() * sizeof(It));
    pipe_run(g_add, {&t, &bi, &bo, &g_even}, (uint32_t)(it.size() + 63) / 64u, 1, (uint32_t)it.size());
    const float *o = (const float *)bo.p;
    int bad = 0, kept = 0, white = 0, nwhite = 0, low = 0, nlow = 0;
    double worst = 0.0;
    for (size_t i = 0; i < it.size(); i++)
    {
        const It &e = it[i];
        const uint32_t w = (uint32_t)e.pw[2];
        float fade, c[3], c0[3];
        memcpy(&fade, &e.gx[0], 4);
        wf_grain_even_cpu(w, e.L, e.pw[0], e.pw[1], frame, c, (w & WF_GHL_BIT) ? fade : 0.0f);
        wf_grain_even_cpu(w & ~WF_GHL_BIT, e.L, e.pw[0], e.pw[1], frame, c0);
        const float vm = fmaxf(wf_to_code(e.L[0]), fmaxf(wf_to_code(e.L[1]), wf_to_code(e.L[2])));
        for (int a = 0; a < 3; a++)
        {
            const double d = fabs((double)wf_to_code(o[4 * i + (size_t)a]) - wf_to_code(c[a]));
            worst = d > worst ? d : worst;
            bad += d > 0.02;
        }
        if (!(w & WF_GHL_BIT) && e.gx[0] != 0u) /* Kept with junk: bit-equal to the item just before with the 0 fade */
        {
            size_t z = i;
            while (z > 0 && it[z].gx[0] != 0u)
                z--;
            kept += memcmp(&o[4 * i], &o[4 * z], 12) != 0;
        }
        if ((w & WF_GHL_BIT) && fade == 1.0f && vm >= 250.0f)
            nwhite++, white += o[4 * i] != e.L[0] || o[4 * i + 1] != e.L[1] || o[4 * i + 2] != e.L[2];
        if ((w & WF_GHL_BIT) && vm <= 150.0f)
            nlow++, low += memcmp(c, c0, sizeof c) != 0;
    }
    CHECK(bad == 0, "Even in highlights: %d values off the CPU (worst %.3g codes)", bad, worst);
    CHECK(kept == 0, "Kept: %d items changed by junk at byte 128", kept);
    CHECK(nwhite > 30 && white == 0, "100 %%: %d of %d items at a code >= 250 not exactly their light", white, nwhite);
    CHECK(nlow > 100 && low == 0, "up to code 150: %d of %d items not as Kept", low, nlow);
    buf_free(t), buf_free(bi), buf_free(bo);
    /* the curve on the CPU: at code 200 x0.5 (100 %) and x0.75 (50 %); a red lamp core: all three channels by red */
    {
        const float g = wf_from_code(200.0f), L[3] = {g, g, g};
        double s[3] = {0, 0, 0};
        for (int k = 0; k < 3; k++)
            for (int y = 0; y < 64; y++)
                for (int x = 0; x < 64; x++)
                {
                    float c[3];
                    const int hl = k == 0 ? 0 : k == 1 ? 4 : 2;
                    wf_grain_even_cpu(wf_gword(5, 0, false, 2, hl), L, x, y, 7u, c, wf_ghl_fade(hl));
                    s[k] += fabs(wf_to_code(c[1]) - 200.0);
                }
        CHECK(fabs(s[1] / s[0] - 0.5) < 0.02 && fabs(s[2] / s[0] - 0.75) < 0.02,
              "code 200: grain x%.3f at 100 %%, x%.3f at 50 %%", s[1] / s[0], s[2] / s[0]);
        const float R[3] = {wf_from_code(252.0f), wf_from_code(40.0f), wf_from_code(40.0f)};
        int moved = 0;
        for (int x = 0; x < 256; x++)
        {
            float c[3];
            wf_grain_even_cpu(wf_gword(6, 0, false, 2, 4), R, x, 3, 7u, c, 1.0f);
            moved += c[0] != R[0] || c[1] != R[1] || c[2] != R[2];
        }
        CHECK(moved == 0, "a red lamp core (252 40 40) at 100 %%: %d of 256 pixels grained", moved);
        printf("  Even in highlights: %zu items, GPU vs CPU worst %.3g codes; code 200 x%.3f (100 %%) x%.3f (50 %%)\n",
               it.size(), worst, s[1] / s[0], s[2] / s[0]);
    }
}

/* PC d68b5d25 (12-20): grain in highlights without coloured confetti (wf_grain_delta) */
static void test_grain_delta(void)
{
    const float k = WF_GRAIN_KNEE, sl = (wf_from_code(k + 0.01f) - wf_from_code(k - 0.01f)) / 0.02f;
    CHECK(fabsf(WF_GRAIN_SLOPE / sl - 1.0f) < 0.01f, "WF_GRAIN_SLOPE %.5f, from_code's slope at the knee %.5f",
          WF_GRAIN_SLOPE, sl);
    /* exact under the knee and code 225: the old wf_gdelta, per channel */
    {
        const float v[3] = {120.0f, 180.0f, 60.0f}, dv[3] = {3.0f, -4.0f, 2.5f};
        float d[3];
        wf_grain_delta_cpu(v, dv, d);
        for (int c = 0; c < 3; c++)
            CHECK(fabsf(d[c] - wf_gdelta(v[c], dv[c])) <= 1e-6f, "under the knee ch %d: %g, want %g", c, d[c],
                  wf_gdelta(v[c], dv[c]));
    }
    /* a lit wall over the cap (codes 254.75 / 240 / 230): grey, symmetric, no channel only darkening */
    {
        const float v[3] = {254.75f, 240.0f, 230.0f}, dv[3] = {4.0f, -3.0f, 5.0f};
        const float ndv[3] = {-4.0f, 3.0f, -5.0f};
        float d[3], n[3];
        wf_grain_delta_cpu(v, dv, d);
        wf_grain_delta_cpu(v, ndv, n);
        for (int c = 0; c < 3; c++)
            CHECK(fabsf(d[c] + n[c]) <= 1e-4f, "over the knee ch %d symmetric: %g %g", c, d[c], n[c]);
        CHECK(fabsf(d[0] - d[1]) < 1e-6f && d[2] > 0.7f * d[0] && d[2] <= d[0], "a lit wall: grey grain (one code change; under the knee at its own slope) (%g %g %g)", d[0], d[1],
              d[2]);
        CHECK(d[0] > 0.0f, "the top channel can go up too (%g)", d[0]);
        /* the old way: the top channel only down, the others not: colour */
        const float o0 = wf_gdelta(v[0], dv[0]), o1 = wf_gdelta(v[1], dv[1]);
        CHECK(o0 == 0.0f && o1 < 0.0f, "the old wf_gdelta made colour here (%g %g)", o0, o1);
    }
    /* continuous at the knee and bounded past it: a code step of 1 changes the light by about the slope */
    {
        float lo[3], hi[3];
        const float a[3] = {k - 1e-3f, k - 1e-3f, k - 1e-3f}, b[3] = {k + 1e-3f, k + 1e-3f, k + 1e-3f}, dv[3] = {1, 1, 1};
        wf_grain_delta_cpu(a, dv, lo);
        wf_grain_delta_cpu(b, dv, hi);
        CHECK(fabsf(lo[0] - hi[0]) < 1e-4f && fabsf(hi[0] - WF_GRAIN_SLOPE) < 1e-3f, "C1 at the knee: %g %g", lo[0],
              hi[0]);
    }
}

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "usage: wf_grain_test <f4_grain.spv> <wf_grain_test.spv> [<the same over the wf_grain.glsl before labbake> "
                        "[<... before labtile>]]\n");
        return 2;
    }
    gpu_init();
    g_tpl = pipe_make(argv[1], {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER});
    g_add = pipe_make(argv[2], {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER});
    if (argc > 3 && argv[3][0])
        g_old = pipe_make(argv[3], {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER}),
        g_have_old = true;
    if (argc > 4 && argv[4][0])
        g_pre = pipe_make(argv[4], {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER}),
        g_have_pre = true;
    g_even = buf_make(WF_EVEN_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    wf_even_pack((uint32_t *)g_even.p);
    /* the word: every field back (5d: the row's 4..7 as Even's levels and Lab) */
    for (int l = 4; l <= 8; l++)
        for (int gg = 0; gg < 4; gg++)
        {
            const uint32_t w = wf_gword(l, 1, false, gg);
            const int lv = l > 7 ? 7 : l;
            CHECK(wf_gkind(w) == (lv == 7 ? WF_GKIND_LAB : WF_GKIND_EVEN) && (w & 3u) == (lv == 7 ? 2u : (uint32_t)(lv - 3)) &&
                      (w >> 5 & 3u) == (uint32_t)gg && (w >> 2 & 3u) == 1u && (w & 0x300u) == 0u,
                  "word %d gauge %d = 0x%x", l, gg, w);
        }
    for (int l = 0; l < 4; l++)
        for (int s = 0; s < 4; s++)
            for (int b = 0; b < 2; b++)
                for (int gg = 0; gg < 4; gg++)
                {
                    const uint32_t w = wf_gword(l, s, b != 0, gg);
                    CHECK(l == 0 ? w == 0u
                                 : (int)(w & 3u) == l && (int)(w >> 2 & 3u) == s && ((w & 16u) != 0) == (b || s == 3) &&
                                       (int)(w >> 5 & 3u) == gg && wf_gkind(w) == WF_GKIND_TONE,
                          "word %d %d %d %d = 0x%x", l, s, b, gg, w);
                }
    test_template();
    test_composite();
    test_even_tables();
    test_lab_numbers();
    test_even_lab();
    test_even_hl();
    test_lab_old();
    test_lab_tile();
    test_same_as_pre();
    test_grain_delta();
    printf("wf_grain_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
