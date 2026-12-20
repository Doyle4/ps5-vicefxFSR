/* wf_film_test.cpp - WindyFilm's film colour (step 1 of WINDYFILM-PS5.md): wf_film.glsl, the very file f4_rcas.comp
 * includes, run on lavapipe (wf_film_test.comp), against
 *   - synthetic tables (always; no film data): the identity table gives the picture back within the fp16 rounding of
 *     its nodes, the LUT EI moves the lookup by ei / 3 stops, k only scales, s = 0 and an unusable k change nothing,
 *     a second table at `base` is read from there, a NaN / infinity reads inside the table; and the CPU mirror
 *     (wf_film.h wf_film_cpu) agrees with the GPU;
 *   - the owner's 72 tables, when their folder is given (WF_LUTS): every .f33 passes wf_f33_check, and the 432 rows
 *     of vectors.tsv give their tri_* (bake_film.py's trilinear lookup of the same fp16 table) within 0.5 %; the
 *     distance to exact_* (the PC module's maths) is reported.
 * usage: wf_film_test <wf_film_test.spv> [<luts dir: NN-*.f33 + vectors.tsv>] */
#include <algorithm>
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>
#include "../wf_film.h"
#include "../wf_a.h"
#include "../wf_grain.h"

static int g_checks = 0, g_fail = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fail++;                                                                                                  \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                               \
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
static uint32_t g_qf;
static VkCommandPool g_cpool;
static VkDescriptorPool g_dpool;
static VkDescriptorSetLayout g_dsl;
static VkPipelineLayout g_pl;
static VkPipeline g_pipe;

struct Buf
{
    VkBuffer b = VK_NULL_HANDLE;
    VkDeviceMemory m = VK_NULL_HANDLE;
    void *p = nullptr;
    VkDeviceSize n = 0;
};
static Buf buf_make(VkDeviceSize n)
{
    Buf b;
    b.n = n < 16 ? 16 : n;
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = b.n;
    bi.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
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
static void gpu_init(const char *spv_path)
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
    uint32_t qn = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(g_pd, &qn, nullptr);
    std::vector<VkQueueFamilyProperties> qf(qn);
    vkGetPhysicalDeviceQueueFamilyProperties(g_pd, &qn, qf.data());
    for (g_qf = 0; g_qf < qn && !(qf[g_qf].queueFlags & VK_QUEUE_COMPUTE_BIT); g_qf++)
        ;
    const float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = g_qf;
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    CK(vkCreateDevice(g_pd, &dci, nullptr, &g_dev));
    vkGetDeviceQueue(g_dev, g_qf, 0, &g_q);
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpi.queueFamilyIndex = g_qf;
    cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    CK(vkCreateCommandPool(g_dev, &cpi, nullptr, &g_cpool));
    VkDescriptorPoolSize ps = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    dpi.maxSets = 1;
    dpi.poolSizeCount = 1;
    dpi.pPoolSizes = &ps;
    CK(vkCreateDescriptorPool(g_dev, &dpi, nullptr, &g_dpool));
    VkDescriptorSetLayoutBinding lb[3];
    for (uint32_t i = 0; i < 3; i++)
        lb[i] = {i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo lci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lci.bindingCount = 3;
    lci.pBindings = lb;
    CK(vkCreateDescriptorSetLayout(g_dev, &lci, nullptr, &g_dsl));
    VkPushConstantRange pr = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 32};
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    plci.setLayoutCount = 1;
    plci.pSetLayouts = &g_dsl;
    plci.pushConstantRangeCount = 1;
    plci.pPushConstantRanges = &pr;
    CK(vkCreatePipelineLayout(g_dev, &plci, nullptr, &g_pl));
    FILE *f = fopen(spv_path, "rb");
    if (!f)
    {
        fprintf(stderr, "cannot read %s\n", spv_path);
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
    cci.layout = g_pl;
    CK(vkCreateComputePipelines(g_dev, VK_NULL_HANDLE, 1, &cci, nullptr, &g_pipe));
}

/* ---------------------------------------------------------------- one run: the tables (rgba16f nodes), the items */
struct Item
{
    float c[3];
    float k, ei, s;
    uint32_t base;     /* in nodes */
    float con = 1.0f; /* the contrast (wf_film's con) */
    float hdr = 1.0f; /* the HDR contrast (wf_film's hc) */
    float fk = 0.0f, ie = 0.0f; /* Fable 12-16: with autok, k = wf_k(fk, ie, k) on the GPU (k holds the preExposure) */
    bool autok = false;
    float cap = WF_CAP_F; /* FILM3 3: the table's top light (WF_CAP_N_F: a Neutral-input table) */
    bool can = false;     /* lutfix: a Film LUT can (the shader's can) */
};
static std::vector<float> gpu_run(const std::vector<uint16_t> &tab, const std::vector<Item> &it,
                                  std::vector<float> *kout = nullptr, uint32_t hm = 0u)
{
    Buf bt = buf_make(tab.size() * 2), bi = buf_make(it.size() * 64), bo = buf_make(it.size() * 16);
    memcpy(bt.p, tab.data(), tab.size() * 2);
    float *q = (float *)bi.p;
    for (size_t i = 0; i < it.size(); i++)
    {
        const float v[16] = {it[i].c[0], it[i].c[1], it[i].c[2], it[i].con, it[i].k, it[i].ei, it[i].s, (float)it[i].base,
                             it[i].hdr, it[i].fk, it[i].ie, it[i].autok ? 1.0f : 0.0f, it[i].cap, it[i].can ? 1.0f : 0.0f, 0.0f, 0.0f};
        memcpy(q + 16 * i, v, 64);
    }
    VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dai.descriptorPool = g_dpool;
    dai.descriptorSetCount = 1;
    dai.pSetLayouts = &g_dsl;
    VkDescriptorSet set;
    CK(vkAllocateDescriptorSets(g_dev, &dai, &set));
    VkDescriptorBufferInfo dbi[3] = {{bt.b, 0, VK_WHOLE_SIZE}, {bi.b, 0, VK_WHOLE_SIZE}, {bo.b, 0, VK_WHOLE_SIZE}};
    VkWriteDescriptorSet wr[3];
    for (uint32_t i = 0; i < 3; i++)
    {
        wr[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        wr[i].dstSet = set;
        wr[i].dstBinding = i;
        wr[i].descriptorCount = 1;
        wr[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        wr[i].pBufferInfo = &dbi[i];
    }
    vkUpdateDescriptorSets(g_dev, 3, wr, 0, nullptr);
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = g_cpool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cb;
    CK(vkAllocateCommandBuffers(g_dev, &cai, &cb));
    VkCommandBufferBeginInfo cbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CK(vkBeginCommandBuffer(cb, &cbi));
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, g_pipe);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, g_pl, 0, 1, &set, 0, nullptr);
    const uint32_t n = (uint32_t)it.size();
    uint32_t pc[8] = {n, 0u, 0u, 0u}; /* hm: hdrsdr's word, as f4_rcas.comp gets it: wf_hm_vec's four floats at 16 */
    float hv[4];
    wf_hm_vec(hm, hv);
    memcpy(pc + 4, hv, 16);
    vkCmdPushConstants(cb, g_pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, 32, pc);
    vkCmdDispatch(cb, (n + 63u) / 64u, 1, 1);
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
    std::vector<float> r(it.size() * 3);
    const float *o = (const float *)bo.p;
    for (size_t i = 0; i < it.size(); i++)
        r[3 * i] = o[4 * i], r[3 * i + 1] = o[4 * i + 1], r[3 * i + 2] = o[4 * i + 2];
    if (kout)
    {
        kout->resize(it.size());
        for (size_t i = 0; i < it.size(); i++)
            (*kout)[i] = o[4 * i + 3];
    }
    vkFreeCommandBuffers(g_dev, g_cpool, 1, &cb);
    CK(vkFreeDescriptorSets(g_dev, g_dpool, 1, &set));
    buf_free(bt), buf_free(bi), buf_free(bo);
    return r;
}

/* ---------------------------------------------------------------- the synthetic tables */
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
static double sh(double L)
{
    return (log2((L < 0 ? 0 : L > 8 ? 8 : L) + (double)WF_EPS_F) + 9.0) / (double)WF_R_F;
}
static double ish(double s)
{
    return exp2(s * (double)WF_R_F - 9.0) - (double)WF_EPS_F;
}
/* bake_film.py's table of a film that changes nothing: sh(min(L, CAP)) at every node; `fn` bends it (a test film) */
static void table_add(std::vector<uint16_t> &t, double (*fn)(int axis, double L))
{
    for (uint32_t z = 0; z < WF_N; z++)
        for (uint32_t y = 0; y < WF_N; y++)
            for (uint32_t x = 0; x < WF_N; x++)
            {
                const uint32_t i3[3] = {x, y, z};
                for (int a = 0; a < 3; a++)
                {
                    const double L = ish(i3[a] / 32.0);
                    const double v = fn ? fn(a, L) : L;
                    t.push_back(to_half((float)sh(v < (double)WF_CAP_F ? v : (double)WF_CAP_F)));
                }
                t.push_back(to_half(1.0f));
            }
}
static double bend(int a, double L) /* a test film: each channel its own curve (a warm toe, a cool shoulder) */
{
    static const double g[3] = {0.9, 1.0, 1.12};
    return 1.1 * pow(L / 1.1, g[a]) + 0.002 * a;
}
static double flat(int, double) /* every node 0.18: a second table that tells itself apart */
{
    return 0.18;
}
/* bake_film.py to_code: the display code (0..255) of light L - the unit WINDYFILM-PS5.md gives the error in */
static double to_code(double L)
{
    double v = L <= 0.55 ? (L > 0.0 ? L : 0.0) : 0.55 + 0.45 * tanh((L - 0.55) / 0.45);
    v = v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v;
    return 255.0 * (v <= 0.0031308 ? 12.92 * v : 1.055 * pow(v, 1.0 / 2.4) - 0.055);
}
static float rel(float o, float want, float floor_)
{
    return fabsf(o - want) / fmaxf(fabsf(want), floor_);
}

static void test_synthetic(void)
{
    std::vector<uint16_t> t;
    table_add(t, nullptr);            /* base 0: the identity */
    table_add(t, flat);               /* base 35937: 0.18 everywhere */
    table_add(t, bend);               /* base 71874: a test film */
    CHECK(t.size() == 3u * WF_NODES * 4u);
    const double n26 = ish(26.0 / 32.0), n27 = ish(27.0 / 32.0); /* the cell CAP falls in */
    /* the bound of the identity: a node's fp16 rounding (|du| <= 2^-12) */
    const double tol = exp2((double)WF_R_F * exp2(-12.0)) - 1.0 + 1e-5;
    std::vector<Item> it;
    std::vector<double> want;
    for (int i = 0; i <= 260; i++) /* 2^-12 .. 2^4.25, grey and two colours */
    {
        const float L = (float)exp2(-12.0 + i / 16.0);
        it.push_back({{L, L, L}, 1.0f, 0.0f, 1.0f, 0});
        it.push_back({{L, 0.5f * L, 0.0f}, 1.0f, 0.0f, 1.0f, 0});
    }
    std::vector<float> r = gpu_run(t, it);
    double worst = 0.0, worst_cell = 0.0;
    /* PROMPT-4 (12-16): light over the top keeps the film's colour - the brightest channel's excess over CAP lifts all
     * three by m = 1 + over / (the film's brightest). On the identity a channel under CAP's cell reads itself, one over it
     * the top node (CAP): grey comes back as it went in, a colour's lesser channels by m with it */
    const double cap = (double)WF_CAP_F;
    for (size_t i = 0; i < it.size(); i++)
    {
        const double Lm = fmax((double)it[i].c[0], fmax((double)it[i].c[1], (double)it[i].c[2]));
        const double m = Lm >= n27 ? 1.0 + (Lm - cap) / cap : 1.0;
        for (int a = 0; a < 3; a++)
        {
            const double L = it[i].c[a], o = r[3 * i + a];
            if (Lm > n26 && Lm < n27) /* the brightest inside CAP's cell: a little under, at most its small excess */
            {
                const double mm = 1.0 + (Lm > cap ? (Lm - cap) / (0.9 * Lm) : 0.0);
                if (L == Lm)
                    worst_cell = (L - o) / L > worst_cell ? (L - o) / L : worst_cell;
                CHECK(o <= L * (1.0 + tol) * mm + 1e-7 && o >= 0.9 * L);
            }
            else if (L <= n26 || L >= n27)
            {
                const double want = (L >= n27 ? cap : L) * m;
                const double e = fabs(o - want) / (want + (double)WF_EPS_F);
                worst = e > worst ? e : worst;
                CHECK(e <= tol);
            }
            else /* a lesser channel inside CAP's cell, the brightest over it: the node under the top, lifted */
                CHECK(o >= 0.9 * L && o <= L * (1.0 + tol) * m);
        }
    }
    printf("identity: worst %.5f (bound %.5f) outside CAP's cell, %.4f under inside it\n", worst, tol, worst_cell);
    /* the LUT EI: +3 = one stop up in the lookup (the light over CAP stays as it is) */
    it.clear();
    for (int i = 0; i <= 120; i++)
    {
        const float L = (float)exp2(-10.0 + i / 16.0); /* .. 2^-2.5 */
        it.push_back({{L, L, L}, 1.0f, 3.0f, 1.0f, 0});
        it.push_back({{L, L, L}, 1.0f, -6.0f, 1.0f, 0});
    }
    r = gpu_run(t, it);
    for (size_t i = 0; i < it.size(); i += 2)
    {
        const double L = it[i].c[0];
        CHECK(fabs(r[3 * i] - 2.0 * L) <= tol * (2.0 * L + (double)WF_EPS_F));
        CHECK(fabs(r[3 * i + 3] - 0.25 * L) <= tol * (0.25 * L + (double)WF_EPS_F));
    }
    /* k only scales: wf(c, k) = wf(c k, 1) / k; s = 0 and an unusable k: c as it is (bit for bit for the latter) */
    it.clear();
    const float ks[3] = {4.0f, 0.37f, 2.9e3f};
    for (int i = 0; i < 64; i++)
        for (float k : ks)
        {
            const float c[3] = {(float)exp2(-9.0 + i * 0.2) / k, (float)exp2(-8.0 + i * 0.17) / k,
                                (float)exp2(-11.0 + i * 0.23) / k};
            it.push_back({{c[0], c[1], c[2]}, k, 0.0f, 1.0f, 2u * WF_NODES});
            it.push_back({{c[0] * k, c[1] * k, c[2] * k}, 1.0f, 0.0f, 1.0f, 2u * WF_NODES});
        }
    r = gpu_run(t, it);
    float kw = 0.0f;
    for (size_t i = 0; i < it.size(); i += 2)
        for (int a = 0; a < 3; a++)
        {
            const float e = rel(r[3 * i + a] * it[i].k, r[3 * (i + 1) + a], 1e-6f);
            kw = e > kw ? e : kw;
            CHECK(e <= 1e-5f);
        }
    it.clear();
    const float bad_k[4] = {0.0f, 1e-9f, INFINITY, NAN};
    for (int i = 0; i < 16; i++)
    {
        const float c[3] = {0.01f * i, 0.3f + 0.1f * i, 2.5f * i};
        it.push_back({{c[0], c[1], c[2]}, 1.7f, 1.0f, 0.0f, 2u * WF_NODES});
        for (float k : bad_k)
            it.push_back({{c[0], c[1], c[2]}, k, 0.0f, 1.0f, 2u * WF_NODES});
    }
    r = gpu_run(t, it);
    for (size_t i = 0; i < it.size(); i++)
        for (int a = 0; a < 3; a++)
        {
            if (it[i].s == 0.0f)
                CHECK(rel(r[3 * i + a], it[i].c[a], 1e-6f) <= 1e-6f);
            else
                CHECK(memcmp(&r[3 * i + a], &it[i].c[a], 4) == 0);
        }
    /* base: the second table (0.18 at every node) is read from 35937 */
    it.clear();
    for (int i = 0; i < 32; i++)
    {
        const float L = (float)exp2(-8.0 + i * 0.3);
        it.push_back({{L, L * 0.7f, L * 0.2f}, 1.0f, 0.0f, 1.0f, WF_NODES});
    }
    r = gpu_run(t, it);
    for (size_t i = 0; i < it.size(); i++)
        for (int a = 0; a < 3; a++)
        {
            /* PROMPT-4: the excess of the brightest channel (here c[0]) lifts all three, in the film's colour */
            const double over = it[i].c[0] > WF_CAP_F ? it[i].c[0] - WF_CAP_F : 0.0;
            CHECK(fabs(r[3 * i + a] - 0.18 * (1.0 + over / 0.18)) <= 0.18 * tol + 1e-6 * over);
        }
    /* NaN, infinities, huge and negative values read inside the table (no crash, no read past it) */
    it.clear();
    const float odd[6] = {NAN, -NAN, INFINITY, -INFINITY, 3.0e38f, -5.0f};
    for (float x : odd)
        for (float y : odd)
            it.push_back({{x, y, 0.5f}, 1.0f, 0.0f, 1.0f, 0});
    r = gpu_run(t, it);
    for (size_t i = 0; i < it.size(); i++)
        if (!isnan(it[i].c[0]) && !isnan(it[i].c[1]) && it[i].c[0] < 0.0f && it[i].c[1] < 0.0f)
            CHECK(r[3 * i] == 0.0f && r[3 * i + 1] == 0.0f); /* black stays black */
    /* the CPU mirror against the GPU: the test film at random colours, k, ei, s */
    it.clear();
    uint64_t z = 7;
    auto rnd = [&z]() {
        z = z * 6364136223846793005ull + 1442695040888963407ull;
        return (float)((z >> 40) & 0xffffff) / 16777216.0f;
    };
    for (int i = 0; i < 4096; i++)
    {
        const float k = (float)exp2(-3.0 + 6.0 * rnd()), g = (float)exp2(-10.0 + 13.0 * rnd()) / k;
        it.push_back({{g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5)}, k,
                      floorf(rnd() * 10.0f) - 3.0f, rnd() < 0.5f ? 1.0f : 0.3f, 2u * WF_NODES});
    }
    r = gpu_run(t, it);
    float mw = 0.0f;
    for (size_t i = 0; i < it.size(); i++)
    {
        float o[3];
        wf_film_cpu(t.data() + 4u * it[i].base, it[i].c, it[i].k, it[i].ei, it[i].s, o);
        for (int a = 0; a < 3; a++)
        {
            const float e = rel(r[3 * i + a], o[a], 1e-4f / it[i].k);
            mw = e > mw ? e : mw;
            CHECK(e <= 1e-4f);
        }
    }
    printf("k scaling: worst %.2g; CPU mirror vs GPU: worst %.2g (4096 colours)\n", kw, mw);

    /* the contrast (owner 12-16, the film's share of its own contrast): GPU = CPU mirror at every con; con 1 bit for
     * bit the film without it; con 0: the light out is the light in (exposed by ei), the film's colour kept - every
     * channel of the film's own output scaled by one factor; the identity table: no change at any con below CAP's
     * cell (exposed over it, the table itself stops at CAP, as the PC's film does at code 255: con < 1 gives that
     * light back) */
    it.clear();
    for (int i = 0; i < 4096; i++)
    {
        const float k = (float)exp2(-3.0 + 6.0 * rnd()), g = (float)exp2(-10.0 + 13.0 * rnd()) / k;
        Item x{{g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5)}, k,
               floorf(rnd() * 16.0f) - 3.0f, rnd() < 0.5f ? 1.0f : 0.3f, 2u * WF_NODES};
        x.con = i % 4 == 0 ? 1.0f : i % 4 == 1 ? 1e-6f : (float)rnd();
        it.push_back(x);
    }
    r = gpu_run(t, it);
    float cw = 0.0f;
    for (size_t i = 0; i < it.size(); i++)
    {
        float o[3], o1[3];
        wf_film_cpu(t.data() + 4u * it[i].base, it[i].c, it[i].k, it[i].ei, it[i].s, o, it[i].con);
        wf_film_cpu(t.data() + 4u * it[i].base, it[i].c, it[i].k, it[i].ei, it[i].s, o1);
        for (int a = 0; a < 3; a++)
        {
            const float e = rel(r[3 * i + a], o[a], 1e-4f / it[i].k);
            cw = e > cw ? e : cw;
            CHECK(e <= 1e-4f);
            if (it[i].con == 1.0f)
                CHECK(memcmp(&o[a], &o1[a], 4) == 0);
        }
    }
    it.clear();
    for (float ei : {0.0f, 3.0f})
        for (double L : {0.003, 0.02, 0.09, 0.18, 0.5, 1.2})
            for (int col = 0; col < 2; col++)
            {
                const float c3[3] = {(float)L, (float)(col ? 0.5 * L : L), (float)(col ? 0.2 * L : L)};
                for (float con : {1.0f, 1e-6f, 0.5f})
                {
                    Item x{{c3[0], c3[1], c3[2]}, 1.0f, ei, 1.0f, 2u * WF_NODES}; /* the test film */
                    x.con = con;
                    it.push_back(x);
                }
                for (float con : {1.0f, 0.5f})
                {
                    Item x{{c3[0], c3[1], c3[2]}, 1.0f, ei, 1.0f, 0}; /* the identity */
                    x.con = con;
                    it.push_back(x);
                }
            }
    r = gpu_run(t, it);
    float yw = 0.0f, hw = 0.0f, iw = 0.0f;
    auto Y = [](const float *v) { return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2]; };
    for (size_t i = 0; i < it.size(); i += 5)
    {
        const float *f1 = &r[3 * i], *f0 = &r[3 * (i + 1)], *fh = &r[3 * (i + 2)], *d1 = &r[3 * (i + 3)], *dh = &r[3 * (i + 4)];
        const float sc = (float)exp2(it[i].ei / 3.0);
        const float le[3] = {it[i].c[0] * sc, it[i].c[1] * sc, it[i].c[2] * sc};
        const double y0 = Y(f0) / Y(le), yh = Y(fh) / sqrt(Y(le) * Y(f1));
        yw = fabs(y0 - 1.0) > yw ? (float)fabs(y0 - 1.0) : yw;
        hw = fabs(yh - 1.0) > hw ? (float)fabs(yh - 1.0) : hw;
        CHECK(fabs(y0 - 1.0) <= 1e-4 && fabs(yh - 1.0) <= 1e-4); /* con 0: the light in; 0.5: the geometric mean */
        for (int a = 0; a < 3; a++)
        {
            CHECK(rel(f0[a] / f1[a], (float)(Y(f0) / Y(f1)), 1e-6f) <= 1e-4f); /* one factor: the film's colour */
            if (le[0] < 1.6f && le[1] < 1.6f && le[2] < 1.6f) /* below CAP's cell: the identity is the light in */
            {
                const float e = rel(dh[a], d1[a], 1e-6f);
                iw = e > iw ? e : iw;
                CHECK(e <= 2e-3f); /* the identity: no change */
            }
        }
    }
    printf("contrast: CPU mirror vs GPU worst %.2g (4096 colours, con 0..1); con 0: light in, worst %.2g; con 0.5: the "
           "geometric mean, worst %.2g; the film's colour kept; identity table worst %.2g\n", cw, yw, hw, iw);

    /* the HDR contrast (owner 12-16): GPU = CPU mirror at every hc and strength; hc 1 bit for bit without it; the
     * identity table at con 1: Y out = Y in ^ hc (display white 1.0 stays), the colour kept; light over white keeps
     * nearly its light, shadows open up */
    it.clear();
    for (int i = 0; i < 4096; i++)
    {
        const float k = (float)exp2(-3.0 + 6.0 * rnd()), g = (float)exp2(-10.0 + 13.0 * rnd()) / k;
        Item x{{g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5)}, k,
               floorf(rnd() * 16.0f) - 3.0f, rnd() < 0.5f ? 1.0f : 0.3f, 2u * WF_NODES};
        x.con = rnd() < 0.5f ? 1.0f : 0.5f;
        x.hdr = i % 3 == 0 ? 1.0f : 0.5f + 0.5f * (float)rnd();
        it.push_back(x);
    }
    r = gpu_run(t, it);
    float gw = 0.0f;
    for (size_t i = 0; i < it.size(); i++)
    {
        float o[3], o1[3];
        wf_film_cpu(t.data() + 4u * it[i].base, it[i].c, it[i].k, it[i].ei, it[i].s, o, it[i].con, it[i].hdr);
        wf_film_cpu(t.data() + 4u * it[i].base, it[i].c, it[i].k, it[i].ei, it[i].s, o1, it[i].con);
        for (int a = 0; a < 3; a++)
        {
            const float e = rel(r[3 * i + a], o[a], 1e-4f / it[i].k);
            gw = e > gw ? e : gw;
            CHECK(e <= 1e-4f);
            if (it[i].hdr == 1.0f)
                CHECK(memcmp(&o[a], &o1[a], 4) == 0);
        }
    }
    it.clear();
    static const double HL[] = {0.003, 0.01, 0.05, 0.18, 0.5, 1.0, 4.0, 12.0};
    for (double L : HL)
        for (int col = 0; col < 2; col++)
            for (float hc : {1.0f, 0.85f, 0.7f})
            {
                Item x{{(float)L, (float)(col ? 0.5 * L : L), (float)(col ? 0.25 * L : L)}, 1.0f, 0.0f, 1.0f, 0}; /* identity */
                x.hdr = hc;
                it.push_back(x);
            }
    r = gpu_run(t, it);
    float pw = 0.0f, rw = 0.0f;
    double mid = 0.0, low = 0.0, hi = 0.0;
    for (size_t i = 0; i < it.size(); i += 3)
    {
        const float *d1 = &r[3 * i];
        const double y1 = Y(d1);
        for (int j = 1; j < 3; j++)
        {
            const float *dh = &r[3 * (i + j)];
            /* lutfix: a gain (Y / 0.18)^(hc - 1), Y held in 0.02 .. 0.18 (was Y^hc) */
            const double yc = y1 < 0.02 ? 0.02 : y1 > 0.18 ? 0.18 : y1;
            const double want = y1 * pow(yc / 0.18, (double)it[i + j].hdr - 1.0), e = fabs(Y(dh) / want - 1.0);
            pw = e > pw ? (float)e : pw;
            CHECK(e <= 1e-4);
            for (int a = 0; a < 3; a++)
            {
                const float q = rel(dh[a] / d1[a], (float)(Y(dh) / y1), 1e-6f);
                rw = q > rw ? q : rw;
                CHECK(q <= 1e-4f);
            }
            if (it[i + j].hdr == 0.85f && it[i].c[1] == it[i].c[0])
            {
                const double st = log2(Y(dh) / y1);
                if (it[i].c[0] == 0.18f) mid = st;
                if (it[i].c[0] == 0.01f) low = st;
                if (it[i].c[0] == 4.0f) hi = st;
            }
        }
    }
    /* lutfix: grey and over stay, the shadows rise at most (1/9)^(hc - 1): 1 % (held at 2 %) +0.48 stops at 85 % */
    CHECK(fabs(mid) < 1e-3 && low > 0.45 && low < 0.5 && fabs(hi) < 1e-3);
    printf("HDR contrast: CPU mirror vs GPU worst %.2g (4096 colours, hc 0.5..1); identity: (Y/0.18)^(hc-1) worst %.2g, colour "
           "worst %.2g; at 85 %%: 1 %% %+.2f stops, mid grey %+.2f, 4x white %+.2f\n", gw, pw, rw, low, mid, hi);

    /* FILM3 3, the Neutral input's top light: GPU = CPU mirror with cap WF_CAP_N_F; light at most that cap in every
     * channel gives the sRGB cap's result bit for bit; light over WF_CAP_N_F but under WF_CAP_F is brighter with it */
    it.clear();
    for (int i = 0; i < 4096; i++)
    {
        const float k = (float)exp2(-3.0 + 6.0 * rnd()), g = (float)exp2(-10.0 + 13.0 * rnd()) / k;
        Item x{{g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5)}, k,
               floorf(rnd() * 16.0f) - 3.0f, rnd() < 0.5f ? 1.0f : 0.3f, rnd() < 0.5f ? 0u : 2u * WF_NODES};
        x.con = rnd() < 0.5f ? 1.0f : 0.5f;
        x.hdr = i % 3 == 0 ? 1.0f : 0.85f;
        x.cap = WF_CAP_N_F;
        it.push_back(x);
    }
    r = gpu_run(t, it);
    float nw = 0.0f;
    int under = 0, over = 0, brighter = 0;
    for (size_t i = 0; i < it.size(); i++)
    {
        float o[3], o1[3];
        wf_film_cpu(t.data() + 4u * it[i].base, it[i].c, it[i].k, it[i].ei, it[i].s, o, it[i].con, it[i].hdr, WF_CAP_N_F);
        wf_film_cpu(t.data() + 4u * it[i].base, it[i].c, it[i].k, it[i].ei, it[i].s, o1, it[i].con, it[i].hdr);
        float lm = 0.0f;
        for (int a = 0; a < 3; a++)
        {
            const float e = rel(r[3 * i + a], o[a], 1e-4f / it[i].k);
            nw = e > nw ? e : nw;
            CHECK(e <= 1e-4f);
            lm = fmaxf(lm, fmaxf(it[i].c[a], 0.0f) * it[i].k);
        }
        if (lm <= WF_CAP_N_F)
        {
            under++;
            CHECK(memcmp(o, o1, sizeof o) == 0);
        }
        else if (lm < WF_CAP_F && it[i].s == 1.0f && it[i].con == 1.0f && it[i].hdr == 1.0f)
        {
            over++;
            brighter += o[0] + o[1] + o[2] > o1[0] + o1[1] + o1[2];
        }
    }
    CHECK(under > 1000 && over > 0 && brighter == over);
    printf("Neutral input (FILM3 3): cap %.7f, CPU mirror vs GPU worst %.2g (4096 colours); %d under the cap bit for bit "
           "the sRGB cap's, %d between the caps all brighter\n", (double)WF_CAP_N_F, nw, under, over);
}


/* ---------------------------------------------------------------- hdrsdr: the HDR-only trim (WF_HDRMATCH) */
/* lutfix (the PC's f0cfd878, 12-20): a Film LUT can's shoulder and black. A can-like table: each channel's own print
 * curve with a raised, tinted black and a shoulder that runs every bright channel to the same top - the cubes' paper
 * white that took a green lamp's colour. GPU = CPU mirror with can; a green lamp keeps its saturation however bright
 * and gets brighter; black is black and never over near-black; grey (under the knee) is the table's own */
static double canlike(int a, double L)
{
    static const double b[3] = {0.0034, 0.0036, 0.0030};
    return b[a] + 1.7 * tanh(L / 0.9);
}
static void test_cans(void)
{
    uint64_t z = 11;
    auto rnd = [&z]() {
        z = z * 6364136223846793005ull + 1442695040888963407ull;
        return (float)((z >> 40) & 0xffffff) / 16777216.0f;
    };
    auto Y = [](const float *v) { return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2]; };
    std::vector<uint16_t> t;
    table_add(t, canlike);
    std::vector<Item> it;
    for (int i = 0; i < 2048; i++)
    {
        const float k = (float)exp2(-3.0 + 6.0 * rnd()), g = (float)exp2(-12.0 + 19.0 * rnd()) / k;
        Item x{{g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5), g * (float)exp2(rnd() - 0.5)}, k,
               floorf(rnd() * 16.0f) - 3.0f, rnd() < 0.5f ? 1.0f : 0.3f, 0u};
        x.con = rnd() < 0.5f ? 1.0f : 0.5f;
        x.hdr = i % 3 == 0 ? 1.0f : 0.85f;
        x.can = true;
        it.push_back(x);
    }
    std::vector<float> r = gpu_run(t, it);
    float cw = 0.0f;
    for (size_t i = 0; i < it.size(); i++)
    {
        float o[3];
        wf_film_cpu(t.data(), it[i].c, it[i].k, it[i].ei, it[i].s, o, it[i].con, it[i].hdr, WF_CAP_F, true);
        for (int a = 0; a < 3; a++)
        {
            const float e = rel(r[3 * i + a], o[a], 1e-4f / it[i].k);
            cw = e > cw ? e : cw;
            CHECK(e <= 2e-4f && !isnan(r[3 * i + a]) && r[3 * i + a] >= 0.0f);
        }
    }
    it.clear();
    static const float GS[] = {0.05f, 0.25f, 2.0f, 4.0f, 8.0f, 32.0f, 100.0f};
    for (float con : {1.0f, 0.5f})
        for (bool can : {true, false})
        {
            for (float s : GS)
            {
                Item x{{0.15f * s, 1.0f * s, 0.10f * s}, 1.0f, 0.0f, 1.0f, 0u};
                x.con = con, x.can = can;
                it.push_back(x);
            }
            for (float v : {0.0f, 2e-6f, 1e-4f, 0.18f})
            {
                Item x{{v, v, v}, 1.0f, 0.0f, 1.0f, 0u};
                x.con = con, x.can = can;
                it.push_back(x);
            }
        }
    r = gpu_run(t, it);
    const auto sat = [](const float *v) {
        const float hi = fmaxf(v[0], fmaxf(v[1], v[2])), lo = fminf(v[0], fminf(v[1], v[2]));
        return hi > 0.0f ? (hi - lo) / hi : 0.0f;
    };
    float lamp_can = 1.0f, lamp_old = 1.0f;
    for (size_t g = 0; g < it.size(); g += 11)
    {
        const bool can = it[g].can;
        const float *v = &r[3 * g];
        const float low = sat(v + 3);
        for (int i = 2; i < 7; i++)
        {
            const float si = sat(v + 3 * i);
            if (can)
            {
                CHECK(low < 0.15f || si >= 0.6f * low);
                CHECK(Y(v + 3 * i) > Y(v + 3 * (i - 1)));
                lamp_can = fminf(lamp_can, si);
            }
            else
                lamp_old = fminf(lamp_old, si);
        }
        if (can)
        {
            CHECK(Y(v + 21) < 1e-3 && Y(v + 21) <= Y(v + 24) + 1e-6 && Y(v + 24) <= Y(v + 27) + 1e-6);
            CHECK(fabs(Y(v + 30) - Y(&r[3 * (g + 21)])) / Y(&r[3 * (g + 21)]) < 0.05); /* grey: the table's own (+ the black) */
        }
    }
    CHECK(lamp_can > lamp_old + 0.2f);
    printf("Film LUT cans (lutfix): CPU mirror vs GPU worst %.2g (2048 colours); a green lamp x0.25..x100 keeps saturation "
           "%.2f (it was %.2f); black black\n", cw, lamp_can, lamp_old);
}

static void test_hdrmatch(void)
{
    /* the word: neutral = 0 (SDR's word), the fields back as the shader reads them, clamped at the ends */
    CHECK(wf_hm_word(0, 100, 100) == 0u);
    float g, gam, s;
    const uint32_t w1 = wf_hm_word(100, 100, 100);
    wf_hm_read(w1, &g, &gam, &s);
    CHECK((w1 & 0x80000000u) && g == 2.0f && gam == 1.0f && s == 1.0f);
    wf_hm_read(wf_hm_word(-50, 85, 120), &g, &gam, &s);
    CHECK(fabsf(log2f(g) + 0.5f) < 0.02f && fabsf(gam - 0.85f) < 0.004f && fabsf(s - 1.2f) < 0.008f);
    wf_hm_read(wf_hm_word(-999, 0, 999), &g, &gam, &s);
    CHECK(g == 0.0625f && gam == 0.5f && fabsf(s - 255.0f / 128.0f) < 1e-6f);
    wf_hm_read(wf_hm_word(999, 999, 0), &g, &gam, &s);
    CHECK(fabsf(log2f(g) - 127.0f / 32.0f) < 1e-5f && fabsf(gam - (0.5f + 255.0f / 256.0f)) < 1e-6f && s == 0.0f);
    /* the four floats at UBO byte 224: word 0 -> all 0 (the shader skips); +1 stop alone -> (1, 0, 0, 1) */
    {
        float m[4] = {9.0f, 9.0f, 9.0f, 9.0f};
        wf_hm_vec(0u, m);
        CHECK(m[0] == 0.0f && m[1] == 0.0f && m[2] == 0.0f && m[3] == 0.0f);
        wf_hm_vec(w1, m);
        CHECK(m[0] == 1.0f && m[1] == 0.0f && m[2] == 0.0f && m[3] == 1.0f);
    }

    std::vector<uint16_t> t;
    table_add(t, nullptr); /* base 0: the identity */
    table_add(t, bend);    /* base WF_NODES: a test film */
    uint64_t z = 0x9e3779b97f4a7c15ull;
    auto rnd = [&z]() {
        z ^= z << 13, z ^= z >> 7, z ^= z << 17;
        return (double)(z >> 11) / 9007199254740992.0;
    };
    std::vector<Item> it;
    for (int i = 0; i < 2048; i++)
    {
        const float k = (float)exp2(-3.0 + 6.0 * rnd()), gg = (float)exp2(-10.0 + 13.0 * rnd()) / k;
        it.push_back({{gg * (float)exp2(rnd() - 0.5), gg * (float)exp2(rnd() - 0.5), gg * (float)exp2(rnd() - 0.5)}, k,
                      0.0f, 1.0f, WF_NODES});
    }
    /* word 0: the GPU result equals the film alone bit for bit (SDR untouched), and the CPU mirror returns its input */
    const std::vector<float> r0 = gpu_run(t, it);
    const std::vector<float> rz = gpu_run(t, it, nullptr, 0u);
    CHECK(memcmp(r0.data(), rz.data(), r0.size() * 4) == 0);
    for (size_t i = 0; i < it.size(); i++)
    {
        float o[3];
        wf_hdrmatch_cpu(&r0[3 * i], it[i].k, 0u, o);
        CHECK(memcmp(o, &r0[3 * i], 12) == 0);
    }
    /* GPU = CPU mirror for several words */
    float worst = 0.0f;
    for (const uint32_t w : {wf_hm_word(50, 100, 100), wf_hm_word(-25, 85, 100), wf_hm_word(0, 107, 120),
                             wf_hm_word(150, 90, 80)})
    {
        const std::vector<float> r = gpu_run(t, it, nullptr, w);
        for (size_t i = 0; i < it.size(); i++)
        {
            float o[3];
            wf_hdrmatch_cpu(&r0[3 * i], it[i].k, w, o);
            for (int a = 0; a < 3; a++)
            {
                const float e = rel(r[3 * i + a], o[a], 1e-4f / it[i].k);
                worst = e > worst ? e : worst;
                CHECK(e <= 1e-4f);
                CHECK(!isnan(r[3 * i + a]) && !isinf(r[3 * i + a]));
            }
        }
    }
    /* k 0 or infinite on the GPU: the trim keeps the picture as word 0 leaves it, bit for bit */
    {
        std::vector<Item> ib;
        for (const float k : {0.0f, INFINITY})
            for (const float v : {0.0f, 0.05f, 1.0f, 7.0f})
                ib.push_back({{v, v * 0.5f, v * 0.25f}, k, 0.0f, 1.0f, WF_NODES});
        const std::vector<float> b0 = gpu_run(t, ib), b1 = gpu_run(t, ib, nullptr, wf_hm_word(100, 85, 120));
        CHECK(memcmp(b0.data(), b1.data(), b0.size() * 4) == 0);
    }
    /* what it does, on the CPU mirror (= the GPU, checked above), k 1: +1 stop doubles; gam keeps middle grey and moves
     * 2 stops under it by 2 (1 - gam) stops; s keeps the luminance and scales the chroma */
    const float grey[3] = {0.18f, 0.18f, 0.18f}, dark[3] = {0.045f, 0.045f, 0.045f}, col[3] = {0.30f, 0.15f, 0.05f};
    float o[3];
    wf_hdrmatch_cpu(col, 1.0f, wf_hm_word(100, 100, 100), o);
    CHECK(fabsf(o[0] / col[0] - 2.0f) < 1e-5f && fabsf(o[2] / col[2] - 2.0f) < 1e-5f);
    wf_hdrmatch_cpu(grey, 1.0f, wf_hm_word(0, 85, 100), o);
    CHECK(fabsf(o[1] / grey[1] - 1.0f) < 1e-4f);
    wf_hdrmatch_cpu(dark, 1.0f, wf_hm_word(0, 85, 100), o);
    gam = 0.5f + (float)(wf_hm_word(0, 85, 100) >> 8 & 255u) / 256.0f;
    CHECK(fabsf(log2f(o[1] / dark[1]) - (-2.0f) * (gam - 1.0f)) < 1e-3f);
    wf_hdrmatch_cpu(col, 1.0f, wf_hm_word(0, 100, 120), o);
    const float y0 = col[0] * 0.2126f + col[1] * 0.7152f + col[2] * 0.0722f,
                y1 = o[0] * 0.2126f + o[1] * 0.7152f + o[2] * 0.0722f;
    wf_hm_read(wf_hm_word(0, 100, 120), &g, &gam, &s); /* s in 1/128 steps: 120 % reads 1.203 */
    CHECK(fabsf(y1 / y0 - 1.0f) < 1e-5f && fabsf((o[0] - y1) / (col[0] - y0) - s) < 1e-4f);
    /* bad input: no NaN / infinity out of a NaN, an infinity, zero, a negative, or a bad k; k 0 or infinite keeps the
     * input as it is (the NaN guard); a tiny k (1e-9) is only a scale: finite out */
    const float bad[][3] = {{NAN, 0.1f, 0.1f}, {INFINITY, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {-1.0f, 0.2f, 0.2f}};
    for (const auto &b : bad)
        for (const float k : {1.0f, 0.0f, INFINITY, 1e-9f})
        {
            wf_hdrmatch_cpu(b, k, wf_hm_word(100, 85, 120), o);
            if ((k == 1.0f || k == 1e-9f) && !isnan(b[0]) && !isinf(b[0]))
                CHECK(!isnan(o[0]) && !isnan(o[1]) && !isnan(o[2]) && !isinf(o[0]));
            if (k == 0.0f || isinf(k))
                CHECK(memcmp(o, b, 12) == 0);
        }
    /* no bit shared with the film word (hds1 took 26..30, FILM3 3's Neutral input is 26): the trim rides in UBO bytes
     * 224..239 of its own (fsr4_f4.inc F4_HM_AT; run_dof_spv.sh checks f4_rcas.comp's members). The film word's fields
     * as wf_word packs them: no two overlap (WF_CAP_N's bit 26 among them), each value lands in its own field's bits
     * only, and 28..30 stay free (lutfix: 27 a Film LUT can) */
    struct Fld
    {
        const char *n;
        uint32_t m;
    };
    const Fld fl[] = {{"strength", 127u},         {"half", 1u << 7},           {"EI", 15u << 8},
                      {"contrast", 127u << 12},   {"HDR contrast", 127u << 19}, {"Neutral input (WF_CAP_N)", 1u << 26},
                      {"Film LUT can", 1u << 27}, {"split", 1u << 31}};
    uint32_t used = 0u;
    for (const Fld &f : fl)
    {
        if ((used & f.m) != 0u)
            printf("film word: %s overlaps an earlier field\n", f.n);
        CHECK((used & f.m) == 0u);
        used |= f.m;
    }
    CHECK((used | 0x70000000u) == 0xffffffffu && (used & 0x70000000u) == 0u);
    const uint32_t fw1 = wf_word(1, 0, WF_EI_MIN, false); /* strength 1, every other field 0 */
    CHECK(fw1 == 1u);
    for (int v = 1; v <= 100; v++)
        CHECK((wf_word(v, 0, WF_EI_MIN, false) & ~fl[0].m) == 0u);
    CHECK((wf_word(1, 1, WF_EI_MIN, false) ^ fw1) == fl[1].m);
    for (int v = WF_EI_MIN; v <= WF_EI_WORD_MAX; v++)
        CHECK(((wf_word(1, 0, v, false) ^ fw1) & ~fl[2].m) == 0u);
    for (int v = WF_CON_MIN; v <= 100; v++)
        CHECK(((wf_word(1, 0, WF_EI_MIN, false, v) ^ fw1) & ~fl[3].m) == 0u);
    for (int v = WF_HDR_MIN; v <= 100; v++)
        CHECK(((wf_word(1, 0, WF_EI_MIN, false, 100, v) ^ fw1) & ~fl[4].m) == 0u);
    const uint32_t wn = wf_word(1, 0, WF_EI_MIN, false, 100, 100, 1);
    CHECK((wn ^ fw1) == fl[5].m && wf_word_cap(wn) == WF_CAP_N_F && wf_word_cap(fw1) == WF_CAP_F);
    CHECK((wf_word(1, 0, WF_EI_MIN, false, 100, 100, 0, true) ^ fw1) == fl[6].m && wf_word_can(wf_word(1, 0, 0, false, 100, 100, 0, true)) &&
          !wf_word_can(fw1));
    CHECK((wf_word(1, 0, WF_EI_MIN, true) ^ fw1) == fl[7].m);
    CHECK((wf_word(100, 1, WF_EI_WORD_MAX, true, WF_CON_MIN, WF_HDR_MIN, 1, true) & ~used) == 0u);
    /* and the trim on a Neutral-input table (WF_CAP_N): the GPU = the CPU mirror of that film's own result */
    std::vector<Item> itn(it.begin(), it.begin() + 512);
    for (Item &e : itn)
        e.cap = WF_CAP_N_F;
    const std::vector<float> rn0 = gpu_run(t, itn), rn = gpu_run(t, itn, nullptr, wf_hm_word(50, 90, 110));
    int moved = 0;
    for (size_t i = 0; i < itn.size(); i++)
    {
        moved += memcmp(&rn0[3 * i], &r0[3 * i], 12) != 0;
        wf_hdrmatch_cpu(&rn0[3 * i], itn[i].k, wf_hm_word(50, 90, 110), o);
        for (int a = 0; a < 3; a++)
            CHECK(rel(rn[3 * i + a], o[a], 1e-4f / itn[i].k) <= 1e-4f);
    }
    CHECK(moved > 0); /* the Neutral input's top light did change the film's result: the path ran */
    printf("HDR trim (hdrsdr): word 0 = the film alone bit for bit; GPU vs CPU mirror worst %.2g (2048 colours, 4 "
           "words); +1 stop x2, gam keeps grey, s keeps Y; the film word's 7 fields apart (Neutral input bit 26), "
           "28..30 free (27 a Film LUT can), no trim bit in it; on a Neutral-input table GPU = CPU (%d of 512 moved by its top light)\n",
           (double)worst, moved);
}
/* ---------------------------------------------------------------- the film word and the film list (CPU only) */
static void test_word_and_list(void)
{
    /* the word: 0 = no film whatever else; strength, half, EI and split back as wf_word_read (= f4_rcas.comp) reads them */
    CHECK(wf_word(0, 1, 6, true) == 0u && wf_word(-5, 0, 0, false) == 0u);
    CHECK(wf_word(100, 1, 2, false) == wf_word(100, 1, 2, false, 100, 100) &&
          (wf_word(100, 1, 2, false) & 0x7ffff000u) == 0u);
    for (int st : {1, 30, 59, 100, 140})
        for (int h = 0; h < 2; h++)
            for (int ei = -5; ei <= 14; ei++)
                for (int sp = 0; sp < 2; sp++)
                    for (int con : {0, 29, 30, 70, 85, 99, 100, 130})
                    {
                        const int hdr = con == 0 ? 40 : con == 29 ? 50 : con == 30 ? 70 : con == 70 ? 85 : con == 85 ? 99
                                      : con == 99 ? 100 : con == 100 ? 130 : 77;
                        const uint32_t w = wf_word(st, h, ei, sp != 0, con, hdr);
                        float s, e;
                        uint32_t base;
                        bool split;
                        wf_word_read(w, &s, &base, &e, &split);
                        const int ce = ei < WF_EI_MIN ? WF_EI_MIN : ei > WF_EI_WORD_MAX ? WF_EI_WORD_MAX : ei;
                        const int cc = con < WF_CON_MIN ? WF_CON_MIN : con > 100 ? 100 : con;
                        const int ch = hdr < WF_HDR_MIN ? WF_HDR_MIN : hdr > 100 ? 100 : hdr;
                        CHECK(w != 0u && (w & 0x7c000000u) == 0u);
                        CHECK(fabsf(wf_word_hdr(w) - (float)ch * 0.01f) < 1e-6f);
                        CHECK(fabsf(s - (st > 100 ? 1.0f : st * 0.01f)) < 1e-6f);
                        CHECK(base == (h ? WF_NODES : 0u) && e == (float)ce && split == (sp != 0));
                        CHECK(fabsf(wf_word_con(w) - (float)cc * 0.01f) < 1e-6f);
                    }
    /* the list: films.json's shape; entries it cannot read whole are left out, a file is never a path */
    const char js[] = "[\n{\n\"id\": 1,\n\"name\": \"Alpha\",\n\"file\": \"01-ALPHA.f33\",\n\"kind\": \"film\"\n},\n"
                      "{\"id\": 2, \"name\": \"Beta mono\", \"file\": \"02-BETA_X.f33\", \"kind\": \"bw\", \"ei\": -2, \"tri\": [0.1, 1]},\n"
                      "{\"id\": 3, \"name\": \"Dots\", \"file\": \"../03-UP.f33\"},\n"          /* a path: out */
                      "{\"id\": 4, \"name\": \"Slash\", \"file\": \"a/04.f33\"},\n"              /* a path: out */
                      "{\"id\": 5, \"name\": \"Esc\\\"aped\", \"file\": \"05-E.f33\"},\n"      /* an escape: out */
                      "{\"id\": 6, \"name\": \"No file\"},\n"                                     /* no file: out */
                      "{\"id\": 1, \"name\": \"Again\", \"file\": \"01-AGAIN.f33\"},\n"          /* id twice: out */
                      "{\"id\": 100, \"name\": \"Big\", \"file\": \"100-BIG.f33\"},\n"           /* id > 99: out */
                      "{\"id\": 7, \"name\": \"A name far longer than the menu has room for\", \"file\": \"07-L.f33\", \"ei\": 40},\n"
                      "{\"id\": 8, \"name\": \"Txt\", \"file\": \"08-T.txt\"},\n"                /* not .f33: out */
                      "{\"id\": 9, \"name\": \"Cut\", \"file\": \"09-C";                        /* cut short: out */
    wf_entry l[WF_ID_MAX];
    const int n = wf_list_parse(js, sizeof(js) - 1, l, WF_ID_MAX);
    CHECK(n == 3);
    CHECK(n >= 1 && l[0].id == 1 && strcmp(l[0].name, "Alpha") == 0 && strcmp(l[0].file, "01-ALPHA.f33") == 0 &&
          !l[0].mono);
    CHECK(n >= 2 && l[1].id == 2 && strcmp(l[1].file, "02-BETA_X.f33") == 0 && l[1].mono && l[1].ei == -2);
    CHECK(n >= 3 && l[2].id == 7 && strlen(l[2].name) == WF_NAME_MAX - 1u && l[2].ei == 9);
    CHECK(n >= 1 && l[0].ei == 0);
    CHECK(wf_list_parse(js, 0, l, WF_ID_MAX) == 0 && wf_list_parse(js, sizeof(js) - 1, l, 1) == 1);
    CHECK(!wf_file_ok("") && !wf_file_ok(".f33") && !wf_file_ok("x.f33.f33") && wf_file_ok("x.f33") &&
          !wf_file_ok("a b.f33") && !wf_file_ok("0123456789012345678901.f33"));
    /* a header that is not a table's */
    uint8_t h[WF_HEAD] = {'W', 'F', '3', '3', 33, 0, 0, 0};
    const float eps = WF_EPS_F, cap = WF_CAP_F;
    memcpy(h + 8, &eps, 4);
    memcpy(h + 12, &cap, 4);
    CHECK(wf_f33_head_check(h) == nullptr);
    { /* FILM3 3: a Neutral-input table's CAP is taken and said; a third CAP is refused */
        int in = -1;
        CHECK(wf_f33_head_check(h, &in) == nullptr && in == 0);
        const float capn = WF_CAP_N_F, cap3 = 1.75f;
        memcpy(h + 12, &capn, 4);
        CHECK(wf_f33_head_check(h, &in) == nullptr && in == 1);
        memcpy(h + 12, &cap3, 4);
        in = -1;
        CHECK(wf_f33_head_check(h, &in) != nullptr && in == -1);
        memcpy(h + 12, &cap, 4);
        /* the word's bit 26 and its reading */
        CHECK(wf_word(100, 0, 0, false, 100, 100, 1) == (wf_word(100, 0, 0, false) | 0x4000000u));
        CHECK(wf_word(0, 0, 0, false, 100, 100, 1) == 0u);
        CHECK(wf_word_cap(wf_word(70, 1, 3, true, 50, 85, 1)) == WF_CAP_N_F &&
              wf_word_cap(wf_word(70, 1, 3, true, 50, 85, 0)) == WF_CAP_F);
    }
    h[4] = 17;
    CHECK(wf_f33_head_check(h) != nullptr);
    h[4] = 33, h[0] = 'X';
    CHECK(wf_f33_head_check(h) != nullptr);
    printf("film word: every strength / half / EI (-3..+12) / contrast / split back; film list: 3 of 11 entries kept as "
           "they must be, \"ei\" read (-2, 40 -> +9, absent 0)\n");
}

/* G1 (THIET-KE-FILMOFF-1218.md 2, 5 test 1): with the film colour OFF the effects take Neg 400 in colour, whatever film
 * was loaded last; with a film ON its own stock and black and white; k is made for a film or an effect */
static void test_filmoff(void)
{
    const uint32_t fw = wf_word(100, 0, 0, false);
    for (int s = 0; s < 4; s++)
    {
        CHECK(wf_fx_stock(0u, s) == 0 && wf_fx_stock(fw, s) == s);
        for (int lv = 1; lv <= WF_GROW_MAX; lv++)
            for (int g = 0; g < 4; g++)
                CHECK(wf_gword(lv, wf_fx_stock(0u, s), wf_fx_mono(0u, true), g) == wf_gword(lv, 0, false, g) &&
                      (wf_gword(lv, wf_fx_stock(0u, s), wf_fx_mono(0u, true), g) & 16u) == 0u);
    }
    CHECK(wf_fx_stock(fw, 7) == 3);
    CHECK(!wf_fx_mono(0u, true) && !wf_fx_mono(0u, false) && wf_fx_mono(fw, true) && !wf_fx_mono(fw, false));
    CHECK(!wf_fx_kon(0u, 0u) && wf_fx_kon(fw, 0u) && wf_fx_kon(0u, 0x100u) && wf_fx_kon(0u, 1u) && wf_fx_kon(fw, 0x4000u));
    printf("filmoff: stock Neg 400 and colour with the film OFF (4 stocks x 7 grain picks x 4 gauges), the film's own with "
           "it ON; k made for a film or an effect\n");
}

/* the grain's and halation's stock from a film's entry (owner 12-16: no Stock row, "cần mình film thôi") */
static void test_film_stock(void)
{
    struct
    {
        const char *name;
        bool mono;
        int want;
    } const c[] = {
        {"Vision3 250D", false, 0},   {"Portra 400", false, 0},     {"Ektar 100", false, 0},
        {"Kodak Ektar", false, 0},    {"Pro 400H", false, 0},       {"Kodak 2383 v5", false, 0},
        {"Eterna", false, 0},         {"", false, 0},               {"Some Film", false, 0},
        {"T-Max 100", false, 0},      {"Portra 800", false, 0},     {"Superia 400", false, 0},
        {"CineStill 800T", false, 1}, {"Vision3 500T", false, 1},   {"My 500T Print", false, 1},
        {"Tungsten 64", false, 1},    {"Kodak 320t", false, 1},     {"Ektachrome E100", false, 2},
        {"Velvia 50", false, 2},      {"Provia 100F", false, 2},    {"Astia", false, 2},
        {"Kodachrome 64", false, 2},  {"Classic Chrome", false, 2}, {"A EKTA P", false, 2},
        {"E100G", false, 2},          {"slide film", false, 2},     {"Tri-X 400", true, 3},
        {"Any 800T", true, 3},        {"Velvia mono", true, 3},
    };
    for (const auto &k : c)
    {
        wf_entry e{};
        snprintf(e.name, sizeof e.name, "%s", k.name);
        e.mono = k.mono;
        const int got = wf_film_stock(e);
        if (got != k.want)
            fprintf(stderr, "stock of \"%s\"%s: %d, want %d\n", k.name, k.mono ? " (bw)" : "", got, k.want);
        CHECK(got == k.want);
    }
    printf("film stock: %zu names, each to its stock (Neg 400 when not known)\n", sizeof c / sizeof c[0]);
}

/* ---------------------------------------------------------------- k (Fable's review 12-16, section 4) */
/* the scene colours the review's simulation named, x the frame's geometric mean G: grey, skin, leaves, sky, a lamp, a
 * shadow (G x c; the exposure kernel drives G x ie to 0.075, so ie = 0.075 / G and the first look's k = 0.18 / G) */
static const float K_COLS[6][3] = {{1.0f, 1.0f, 1.0f}, {0.90f, 0.60f, 0.45f}, {0.25f, 0.40f, 0.15f},
                                   {0.50f, 0.70f, 1.20f}, {8.0f, 7.0f, 5.5f},  {0.06f, 0.05f, 0.04f}};
static void test_k(void)
{
    std::vector<uint16_t> t;
    table_add(t, nullptr); /* base 0: the identity */
    table_add(t, bend);    /* base 35937: a test film */
    const float cap = wf_kbyte(WF_KMAX_DEF), C = (float)(0.18 / 0.075);
    /* 5. the defaults: byte 116 -2.4; the word from the neutral rows (EI 0 + the film's own +3, 100 %, 100 %) has the
     *    contrast fields 0 and the EI field the film's own; kmax's other meanings */
    const uint32_t w = wf_word(100, 0, 0 + 3, false, 100, 100);
    float ws, wei;
    uint32_t wb;
    bool wsp;
    wf_word_read(w, &ws, &wb, &wei, &wsp);
    CHECK(cap == -2.4f && wf_kbyte(0) == 0.0f && wf_kbyte(-30) == 0.30f && wf_kbyte(5000) == -10.0f &&
          wf_kbyte(-5000) == 10.0f);
    CHECK((w >> 12 & 127u) == 0u && (w >> 19 & 127u) == 0u && wf_word_con(w) == 1.0f && wf_word_hdr(w) == 1.0f &&
          ws == 1.0f && wei == 3.0f && wb == 0u && !wsp);
    /* 7. OFF: strength 0 (or a film OFF: fsr4_f4.inc's f4_film_word 0) is the word 0 whatever the rows - f4_rcas.comp's
     *    filmed is (film & 127) != 0, so no k, no exposure read; byte 116 is 0 with it (fsr4_f4.inc) */
    int offw = 0;
    for (int ei = -3; ei <= 9; ei++)
        for (const int con : {0, 50, 100})
            for (const int hdr : {70, 100})
                offw += wf_word(0, 0, ei, false, con, hdr) != 0u || wf_word(-5, 1, ei, true, con, hdr) != 0u;
    CHECK(offw == 0);
    /* 2. k selection, GPU (wf_k.glsl) = CPU (wf_k.h) bit for bit: fixed / auto / capped, by day (2^-6.7 .. 2^-3.1:
     *    the cap does nothing), at night (2^3 .. 2^5: it binds), and an exposure not there yet */
    std::vector<Item> it;
    std::vector<float> fks, ies;
    for (int i = 0; i <= 36; i++)
        ies.push_back(exp2f(-6.7f + 0.1f * (float)i));
    for (int i = 0; i <= 20; i++)
        ies.push_back(exp2f(3.0f + 0.1f * (float)i));
    for (const float x : {0.0f, -1.0f, INFINITY, NAN})
        ies.push_back(x);
    for (const float fk : {0.30f, 0.0f, cap})
        for (const float ie : ies)
        {
            Item q{{0.18f, 0.18f, 0.18f}, WF_PRE_EXPOSURE, 0.0f, 1.0f, 0};
            q.fk = fk, q.ie = ie, q.autok = true;
            it.push_back(q);
            fks.push_back(fk);
        }
    std::vector<float> kg;
    gpu_run(t, it, &kg);
    int kbad = 0;
    for (size_t i = 0; i < it.size(); i++)
    {
        const float kc = wf_k_cpu(it[i].fk, it[i].ie, WF_PRE_EXPOSURE);
        kbad += memcmp(&kc, &kg[i], 4) != 0;
        const float ie = it[i].ie;
        const bool day = ie > 0.0f && ie <= exp2f(-3.0f), night = ie >= exp2f(3.0f) && !isinf(ie);
        if (it[i].fk == 0.30f)
            CHECK(kc == 0.30f);
        else if (!(ie > 0.0f) || isinf(ie))
            CHECK(kc == 0.0f); /* no exposure (yet), or a broken one: no k, the picture as it is */
        else if (it[i].fk == 0.0f)
            CHECK(kc == ie / WF_PRE_EXPOSURE * C);
        else if (day)
            CHECK(kc == ie / WF_PRE_EXPOSURE * C && kc < 0.7f); /* the cap does nothing by day */
        else if (night)
            CHECK(kc == 2.4f); /* it binds at night */
    }
    CHECK(kbad == 0);
    /* 1. golden neutral: the defaults' picture (auto capped, the word above) is the first look's (f446716: k = the
     *    exposure x 2.4, the film's own EI, no contrast terms) bit for bit, at geometric means 2^-1 .. 2^3 */
    it.clear();
    for (int g = -2; g <= 6; g++)
    {
        const float G = exp2f(0.5f * (float)g), ie = 0.075f / G;
        for (const auto &cc : K_COLS)
            for (const uint32_t base : {0u, (uint32_t)WF_NODES})
                for (int m = 0; m < 3; m++) /* 0: the defaults (auto capped); 1: f446716 (byte 116 0); 2: k by hand */
                {
                    Item q{{G * cc[0], G * cc[1], G * cc[2]}, m == 2 ? ie / WF_PRE_EXPOSURE * C : WF_PRE_EXPOSURE,
                           wei, ws, base, wf_word_con(w), wf_word_hdr(w)};
                    q.fk = m == 0 ? cap : 0.0f, q.ie = ie, q.autok = m < 2;
                    it.push_back(q);
                }
    }
    std::vector<float> r = gpu_run(t, it, &kg);
    int gbad = 0;
    double cw = 0.0;
    for (size_t i = 0; i < it.size(); i += 3)
    {
        gbad += memcmp(&r[3 * i], &r[3 * i + 3], 12) != 0 || memcmp(&r[3 * i], &r[3 * i + 6], 12) != 0 ||
                memcmp(&kg[i], &kg[i + 2], 4) != 0 || !(kg[i] < 2.4f);
        float o[3];
        wf_film_cpu(t.data() + (size_t)it[i].base * 4u, it[i].c, kg[i], wei, 1.0f, o);
        for (int a = 0; a < 3; a++)
            cw = fmax(cw, fabs((double)o[a] - r[3 * i + a]) / (fabs((double)o[a]) + 1e-6));
    }
    CHECK(gbad == 0);
    CHECK(cw <= 1e-4);
    /* 3. level invariance: the picture and its mean 2^s brighter (the exposure 2^s lower) - out / in the same, bit for
     *    bit, in AUTO; a fixed k (step 3b's 0.30) moves it (the test b30c1c8 would have failed) */
    it.clear();
    for (const float G : {1.0f, 2.0f, 4.0f})
        for (const auto &cc : K_COLS)
            for (int sc = -3; sc <= 3; sc++)
                for (const bool fixed : {false, true})
                {
                    const float f = exp2f((float)sc);
                    Item q{{f * G * cc[0], f * G * cc[1], f * G * cc[2]}, fixed ? 0.30f : WF_PRE_EXPOSURE, wei, 1.0f,
                           (uint32_t)WF_NODES};
                    q.fk = cap, q.ie = 0.075f / G / f, q.autok = !fixed;
                    it.push_back(q);
                }
    r = gpu_run(t, it, &kg);
    double inv = 0.0, moved = 0.0;
    for (size_t i = 0; i < it.size(); i += 14) /* per colour: 7 scales x (auto, fixed) */
        for (int sc = 0; sc < 7; sc++)
            for (int a = 0; a < 3; a++)
            {
                const double f = exp2((double)(sc - 3));
                const double ra = r[3 * (i + 2 * sc) + a] / f, r0 = r[3 * (i + 6) + a];
                const double rf = r[3 * (i + 2 * sc + 1) + a] / f, f0 = r[3 * (i + 7) + a];
                inv = fmax(inv, fabs(ra - r0) / (fabs(r0) + 1e-9));
                moved = fmax(moved, fabs(rf - f0) / (fabs(f0) + 1e-9));
            }
    CHECK(inv == 0.0);
    CHECK(moved > 0.05);
    /* 4. night guard (the 12-16 night log: the chain's exposure 2^3.6 .. 2^4.8, lit skin 0.09 .. 0.1 in the picture):
     *    under the table's top with the default cap, over it uncapped */
    int night_ok = 0;
    for (const float ev : {3.6f, 4.0f, 4.8f})
        for (const float skin : {0.09f, 0.1f})
        {
            const float ie = exp2f(ev);
            night_ok += skin * wf_k_cpu(cap, ie, WF_PRE_EXPOSURE) < WF_CAP_F && skin * wf_k_cpu(0.0f, ie, WF_PRE_EXPOSURE) > WF_CAP_F;
        }
    CHECK(night_ok == 6);
    /* 8. units: LUT EI +3 is one stop into the table, exactly (the identity table: ei 3 at c = ei 0 at 2c) - for light
     *    inside the table; over its top (WF_CAP_F) the rest is the game's light as it was, which EI does not push */
    it.clear();
    for (const auto &cc : K_COLS)
        for (const float G : {0.25f, 1.0f, 4.0f})
            if (2.0f * G * fmaxf(cc[0], fmaxf(cc[1], cc[2])) * 0.3f < WF_CAP_F)
        {
            it.push_back(Item{{G * cc[0], G * cc[1], G * cc[2]}, 0.3f, 3.0f, 1.0f, 0});
            it.push_back(Item{{2.0f * G * cc[0], 2.0f * G * cc[1], 2.0f * G * cc[2]}, 0.3f, 0.0f, 1.0f, 0});
        }
    r = gpu_run(t, it);
    double ue = 0.0;
    for (size_t i = 0; i < it.size(); i += 2)
        for (int a = 0; a < 3; a++)
            ue = fmax(ue, fabs((double)r[3 * i + a] - r[3 * i + 3 + a]) / (fabs((double)r[3 * i + 3 + a]) + 1e-9));
    CHECK(ue <= 1e-6);
    printf("k (Fable 12-16): byte 116 default %g; GPU = CPU k on %zu exposures x 3 modes (%d off); first look's picture "
           "bit for bit at 2^-1 .. 2^3 (%d off, CPU mirror worst %.2g); level invariance over 2^-3 .. 2^3 worst %.2g in "
           "AUTO, a fixed k moves it %.0f %%; night skin under the top capped, over it uncapped %d of 6; EI +3 = 1 stop "
           "worst %.2g (%zu colours)\n",
           (double)cap, ies.size(), kbad, gbad, cw, inv, 100.0 * moved, night_ok, ue, it.size() / 2u);
}

/* ---------------------------------------------------------------- the owner's tables (private: given at run time) */
static bool read_file(const std::string &p, std::vector<uint8_t> &b)
{
    FILE *f = fopen(p.c_str(), "rb");
    if (!f)
        return false;
    b.clear();
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        b.insert(b.end(), buf, buf + n);
    fclose(f);
    return true;
}
/* PROMPT-4 (12-16): k = A x r x 0.6 (wf_a.h) - the quad's test, k at the PC's numbers, the pick */
static void test_a(void)
{
    /* 1. the PC's three hours: k within the prompt's (its r rounded to two digits) */
    const float pc[3][3] = {{255.9f, 0.00027f, 0.044f}, {47.5f, 0.033f, 0.99f}, {8.0f, 1.1f, 4.75f}};
    for (int i = 0; i < 3; i++)
    {
        const float k = wf_a_k(pc[i][0], pc[i][1]);
        CHECK(k > 0.0f && fabsf(log2f(k / pc[i][2])) < 0.25f);
    }
    CHECK(wf_a_k(1000.0f, 0.00027f) > 0.0f);                                   /* the PS5's day A, maybe ~1000 */
    CHECK(wf_a_k(1.0f, 1e-5f) == 0.0f && wf_a_k(65536.0f, 10.0f) == 0.0f);    /* outside a picture's scale */
    CHECK(wf_a_k(NAN, 1.0f) == 0.0f && wf_a_k(8.0f, INFINITY) == 0.0f);
    /* 2. the quad: {A, 1/A, B, 1/B} as the GPU writes them (float reciprocals), not sizes, ones or broken pairs */
    const float As[6] = {255.9f, 47.5f, 8.0f, 1000.0f, 1.7f, 3000.3f}, Bs[3] = {0.25f, 3.7f, 123.45f};
    for (float A : As)
        for (float B : Bs)
        {
            const float q[4] = {A, 1.0f / A, B, 1.0f / B};
            CHECK(wf_a_quad(q));
        }
    const float no[][4] = {{3840.0f, 1.0f / 3840.0f, 2160.0f, 1.0f / 2160.0f}, {1920.0f, 1.0f / 1920.0f, 1080.0f,
                                                                                1.0f / 1080.0f},
                           {1.0f, 1.0f, 1.0f, 1.0f},           {0.5f, 2.0f, 4.0f, 0.25f},
                           {8.0f, 0.13f, 2.0f, 0.5f},          {8.0f, 0.125f, 2.0f, 0.6f},
                           {-8.0f, -0.125f, 2.0f, 0.5f},       {NAN, NAN, 2.0f, 0.5f},
                           {INFINITY, 0.0f, 2.0f, 0.5f},       {0.0f, 0.0f, 0.0f, 0.0f},
                           {70000.0f, 1.0f / 70000.0f, 2.0f, 0.5f}};
    for (const auto &q : no)
        CHECK(!wf_a_quad(q));
    /* 3. the texel's places: four slots, the fifth and on share the last */
    uint64_t b[4];
    uint32_t nb = 0;
    CHECK(wf_a_base(b, &nb, 0x1061fea400ull) == 0u && wf_a_base(b, &nb, 0x10bf079e00ull) == 1u);
    CHECK(wf_a_base(b, &nb, 0x1061fea400ull) == 0u && nb == 2u);
    CHECK(wf_a_base(b, &nb, 3u) == 2u && wf_a_base(b, &nb, 4u) == 3u && wf_a_base(b, &nb, 5u) == 3u && nb == 4u);
    /* 4. the pick (Fable 12-17): the good ones group by A (5 %); one group, or the only group whose A moved, is A's; its
     * member with the most reads kept at its address; else none */
    const float r = 0.00027f;
    wf_acand c[4] = {};
    for (int i = 0; i < 4; i++)
    {
        c[i].off = 16 * i;
        c[i].q[0] = 255.9f;
    }
    c[0].ho = 40, c[0].mo = 1, c[0].bo = 3u; /* holds by offset at both places */
    c[1].ho = 40, c[1].bo = 1u;              /* one place only */
    c[2].ha = 20, c[2].ba = 3u;              /* too few reads */
    c[3].ho = 40, c[3].mo = 5, c[3].bo = 3u; /* too many misses (5 x 32 > 40) */
    int mode = -1, ng = -1;
    CHECK(wf_a_pick(c, 4, r, &mode, &ng) == 0 && mode == 1 && ng == 1); /* (iv) one good, not moved: picked */
    c[2].ha = 30; /* two hold with the same A (a pair): one group - the one with more reads at its address */
    CHECK(wf_a_pick(c, 4, r, &mode, &ng) == 2 && mode == 2 && ng == 2);
    c[0].vary = 1, c[2].vary = 3; /* (i) the pair, both moved: still picked (the old rule never did) */
    CHECK(wf_a_pick(c, 4, r, &mode, &ng) == 2 && mode == 2 && ng == 2);
    c[0].vary = 0, c[2].vary = 0, c[2].q[0] = 40.0f; /* two groups, none moved - none */
    CHECK(wf_a_pick(c, 4, r, &mode, &ng) == -1 && mode == 0 && ng == 2);
    c[2].vary = 3; /* c2's A moved, c0's never (a constant) - c2, at its address */
    CHECK(wf_a_pick(c, 4, r, &mode, &ng) == 2 && mode == 2 && ng == 2);
    c[0].vary = 1; /* (iii) two groups moved - none */
    CHECK(wf_a_pick(c, 4, r, &mode, &ng) == -1 && ng == 2);
    c[2].ha = 0, c[0].q[0] = 1.0f; /* c0's A gives a k out of range at this r - none hold */
    CHECK(wf_a_pick(c, 4, r, &mode, &ng) == -1 && ng == 0);
    CHECK(wf_a_pick(c, 0, r, &mode, &ng) == -1 && ng == 0);
    {
        /* (ii) the console's pair (both moved, at their addresses) beside a static {16, 1/16, 8, 0.125}: the pair */
        wf_acand d[3] = {};
        const float As[3] = {134.9448f, 134.9349f, 16.0f};
        for (int i = 0; i < 3; i++)
        {
            d[i].off = -52256 + 64 * i, d[i].ha = 300u + (uint32_t)i, d[i].ba = 3u, d[i].vary = i < 2 ? 5u : 0u;
            d[i].q[0] = As[i], d[i].q[1] = 1.0f / As[i], d[i].q[2] = 8.0f, d[i].q[3] = 0.125f;
        }
        CHECK(wf_a_pick(d, 3, 0.0094f, &mode, &ng, WF_A_K_PS5) == 1 && mode == 2 && ng == 3);
    }
    /* 5. pruning: a way that mostly fails is not read again; one that mostly holds is */
    CHECK(!wf_a_pruned(0, WF_A_PRUNE - 1u) && wf_a_pruned(0, WF_A_PRUNE) && !wf_a_pruned(10, 64) &&
          wf_a_pruned(7, 64));
    /* 6. the PS5's quad shape: the ten 12-16 reads' {A, 1/A, 8, 0.125}; not sizes, other B, broken reciprocals */
    {
        const float good[][4] = {{134.9448f, 1.0f / 134.9448f, 8.0f, 0.125f}, {47.68f, 1.0f / 47.68f, 8.0f, 0.125f},
                                 {253.8f, 1.0f / 253.8f, 8.0f, 0.125f},       {8.0f, 0.125f, 8.0f, 0.125f}};
        for (const auto &q : good)
            CHECK(wf_a_ps5(q));
        const float bad[][4] = {{3840.0f, 1.0f / 3840.0f, 2160.0f, 1.0f / 2160.0f}, {2.0f, 0.5f, 2.0f, 0.5f},
                                {47.7f, 1.0f / 47.7f, 4.0f, 0.25f},                 {NAN, NAN, 8.0f, 0.125f},
                                {47.7f, 1.0f / 47.7f + 1e-3f, 8.0f, 0.125f},        {2048.0f, 1.0f / 2048.0f, 8.0f, 0.125f}};
        for (const auto &q : bad)
            CHECK(!wf_a_ps5(q));
    }
    /* 7. the console's four good FG-ON shots (Fable 12-17 2.1): A x r x 0.70 within 0.1 stop of the k meter */
    {
        const float sh[4][3] = {{47.68f, 0.0295f, 0.9686f}, {20.11f, 0.1507f, 2.075f}, {253.8f, 0.0017f, 0.3126f},
                                {39.61f, 0.0318f, 0.905f}};
        for (const auto &x : sh)
        {
            const float k = wf_a_k(x[0], x[1], WF_A_K_PS5);
            const bool ok = k > 0.0f && fabsf(log2f(k / x[2])) < 0.1f;
            CHECK(ok);
            if (!ok)
                fprintf(stderr, "  A %.2f r %.4f: k %.4f, the meter %.4f\n", (double)x[0], (double)x[1], (double)k,
                        (double)x[2]);
        }
    }
    /* 8. trust: indoors (A's 9.2 against the curve's 5.5) yes; a static 16 at noon no; zeros and NaN no */
    CHECK(wf_a_trust(9.2f, 5.5f) && wf_a_trust(5.5f, 9.2f));
    CHECK(!wf_a_trust(16.0f * 0.0002f * WF_A_K_PS5, wf_k_curve(0.0002f)));
    CHECK(!wf_a_trust(0.0f, 1.0f) && !wf_a_trust(1.0f, 0.0f) && !wf_a_trust(NAN, 1.0f) && !wf_a_trust(1.0f, NAN) &&
          !wf_a_trust(INFINITY, 1.0f));
    /* 9. the ease: w 0 gives the curve's k bit for bit, 32 trusted blocks reach 1 exactly and then A's, monotone in
     * between; one untrusted block turns it back */
    {
        const float kR = 5.47f, kA = 9.21f;
        CHECK(wf_a_kmix(kR, kA, 0.0f) == kR && wf_a_kmix(kR, 0.0f, 0.5f) == kR);
        float w = 0.0f, last = kR;
        bool mono = true;
        for (uint32_t i = 0; i < WF_A_MIXBLK; i++)
        {
            w = wf_a_mix(w, true);
            const float k = wf_a_kmix(kR, kA, w);
            mono = mono && k >= last;
            last = k;
        }
        const bool ok = w == 1.0f && wf_a_kmix(kR, kA, w) == kA && mono;
        CHECK(ok);
        if (!ok)
            fprintf(stderr, "  w %.6f, k %.4f\n", (double)w, (double)wf_a_kmix(kR, kA, w));
        CHECK(wf_a_mix(w, true) == 1.0f && wf_a_mix(w, false) < 1.0f && wf_a_mix(0.0f, false) == 0.0f);
    }
    printf("A: k at the PC's noon / 18:20 / 22:00 %.4f / %.3f / %.2f (the prompt's 0.044 / 0.99 / 4.4-5.1)\n",
           (double)wf_a_k(pc[0][0], pc[0][1]), (double)wf_a_k(pc[1][0], pc[1][1]), (double)wf_a_k(pc[2][0], pc[2][1]));
}
static void test_tables(const char *dir)
{
    /* the tables: NN-*.f33, one a film, all of them in one buffer (film id at base (id - 1) * 35937) */
    std::vector<std::string> name(73);
    DIR *d = opendir(dir);
    CHECK(d != nullptr);
    if (!d)
        return;
    while (struct dirent *e = readdir(d))
    {
        const size_t n = strlen(e->d_name);
        int id = 0;
        if (n > 7 && strcmp(e->d_name + n - 4, ".f33") == 0 && sscanf(e->d_name, "%2d-", &id) == 1 && id >= 1 &&
            id <= 72)
            name[id] = e->d_name;
    }
    closedir(d);
    std::vector<uint16_t> t(72u * WF_NODES * 4u);
    int have = 0;
    for (int id = 1; id <= 72; id++)
    {
        std::vector<uint8_t> b;
        const char *why = name[id].empty() || !read_file(std::string(dir) + "/" + name[id], b) ? "missing"
                                                                                                 : wf_f33_check(b.data(), b.size());
        if (why)
            fprintf(stderr, "table %d (%s): %s\n", id, name[id].c_str(), why);
        CHECK(why == nullptr);
        if (!why)
        {
            memcpy(&t[(size_t)(id - 1) * WF_NODES * 4u], b.data() + WF_HEAD, WF_NODES * 8u);
            have++;
        }
    }
    /* vectors.tsv: id, L, exact (the PC), tri (bake_film.py's lookup of the same table) */
    FILE *f = fopen((std::string(dir) + "/vectors.tsv").c_str(), "r");
    CHECK(f != nullptr);
    if (!f)
        return;
    char line[512];
    std::vector<Item> it;
    std::vector<float> ex, tri;
    std::vector<int> ids;
    CHECK(fgets(line, sizeof(line), f) != nullptr && strncmp(line, "id\tLr", 5) == 0);
    while (fgets(line, sizeof(line), f))
    {
        int id;
        float v[9];
        if (sscanf(line, "%d %f %f %f %f %f %f %f %f %f", &id, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7],
                   &v[8]) != 10 ||
            id < 1 || id > 72)
            continue;
        it.push_back({{v[0], v[1], v[2]}, 1.0f, 0.0f, 1.0f, (uint32_t)(id - 1) * WF_NODES});
        ex.insert(ex.end(), v + 3, v + 6);
        tri.insert(tri.end(), v + 6, v + 9);
        ids.push_back(id);
    }
    fclose(f);
    CHECK(it.size() == 432u);
    const std::vector<float> r = gpu_run(t, it);
    double wt = 0.0, sx = 0.0, wx = 0.0, sx59 = 0.0, wx59 = 0.0, wc = 0.0;
    std::vector<double> codes;
    int n59 = 0, over = 0;
    for (size_t i = 0; i < it.size(); i++)
        for (int a = 0; a < 3; a++)
        {
            const double o = r[3 * i + a], et = rel((float)o, tri[3 * i + a], 1e-3f), ee = rel((float)o, ex[3 * i + a], 1e-3f);
            float oc[3];
            wf_film_cpu(t.data() + 4u * it[i].base, it[i].c, 1.0f, 0.0f, 1.0f, oc);
            const double ec = rel((float)o, oc[a], 1e-4f);
            const double dc = fabs(to_code(o) - to_code(ex[3 * i + a])); /* display codes against the PC */
            codes.push_back(dc);
            wt = et > wt ? et : wt;
            wc = ec > wc ? ec : wc;
            wx = dc > wx ? dc : wx;
            sx += dc;
            (void)ee;
            if (et > 0.005)
            {
                over++;
                if (over <= 8)
                    fprintf(stderr, "  id %d row %zu ch %d: %.6f, tri %.6f (%.3f %%)\n", ids[i], i, a, o, tri[3 * i + a],
                            100.0 * et);
            }
            CHECK(et <= 0.005);
            CHECK(ec <= 1e-4);
            if (ids[i] == 59)
                sx59 += dc, wx59 = dc > wx59 ? dc : wx59, n59++;
        }
    printf("tables: %d of 72 usable; 432 rows: GPU vs tri worst %.4f %% (bound 0.5 %%, %d over), CPU mirror vs GPU "
           "worst %.2g\n",
           have, 100.0 * wt, over, wc);
    std::sort(codes.begin(), codes.end());
    printf("  vs the PC (exact), in display codes of 255: mean %.3f, 99 %% under %.2f, worst %.2f; id 59: mean %.3f, "
           "worst %.2f (%d values)\n",
           sx / (3.0 * (double)it.size()), codes[codes.size() * 99 / 100], wx, n59 ? sx59 / n59 : 0.0, wx59, n59);
}

/* PROMPT-5 steps 5-6 (12-17): k from the game's r (wf_k.h wf_k_curve) against the k meter's answers on the console
 * (no film, k = 0.18 / c; wf_kmeter.py 12-17) and the PC's A x r x 0.6 */
static void test_kcurve(void)
{
    /* r, the answer: the .3 balcony 12:00 x2, 18:28 x2, 22:28, 06:28; the Key Lento porch 12:05 x2, 18:22 x2 */
    static const float M[10][2] = {{0.00018948f, 0.0294f}, {0.00027478f, 0.0450f}, {0.070825f, 1.072f},
                                   {0.038687f, 0.8186f},   {1.0878f, 6.279f},      {0.11075f, 1.33f},
                                   {0.00034875f, 0.05677f}, {0.00033458f, 0.05464f}, {0.14977f, 1.902f},
                                   {0.15031f, 1.962f}};
    float worst = 0.0f;
    for (int i = 0; i < 10; i++)
    {
        const float d = fabsf(log2f(wf_k_curve(M[i][0]) / M[i][1]));
        worst = d > worst ? d : worst;
    }
    CHECK(worst < 0.30f); /* every console answer within 0.3 stop (the fit's worst is 0.26) */
    /* the PC (PROMPT-4): r, A x r x 0.6 = noon 0.044, 18:20 0.99, 22:00 4.4 .. 5.1 - within half a stop */
    CHECK(fabsf(log2f(wf_k_curve(0.00027f) / 0.044f)) < 0.5f && fabsf(log2f(wf_k_curve(0.033f) / 0.99f)) < 0.5f &&
          fabsf(log2f(wf_k_curve(1.1f) / 4.75f)) < 0.5f);
    /* no r: 0 (the caller keeps the old k); out of range: clamped; rising with r */
    CHECK(wf_k_curve(0.0f) == 0.0f && wf_k_curve(-1.0f) == 0.0f && wf_k_curve(INFINITY) == 0.0f &&
          wf_k_curve(NAN) == 0.0f);
    CHECK(wf_k_curve(1e-9f) == wf_k_curve(WF_KR_RMIN) && wf_k_curve(1e6f) == wf_k_curve(WF_KR_RMAX));
    float last = 0.0f;
    bool up = true;
    for (float r = 1e-5f; r < 32.0f; r *= 1.5f)
    {
        const float k = wf_k_curve(r);
        up = up && k > last;
        last = k;
    }
    CHECK(up);
    printf("kcurve: worst %.2f stop over the 10 console answers; k(noon 0.00027) %.4f, k(18:20 0.033) %.3f, "
           "k(22:00 1.1) %.2f\n", (double)worst, (double)wf_k_curve(0.00027f), (double)wf_k_curve(0.033f),
           (double)wf_k_curve(1.1f));
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: wf_film_test <wf_film_test.spv> [<luts dir>]\n");
        return 2;
    }
    gpu_init(argv[1]);
    test_synthetic();
    test_hdrmatch();
    test_cans();
    test_word_and_list();
    test_film_stock();
    test_filmoff();
    test_k();
    test_kcurve();
    test_a();
    if (argc > 2 && argv[2][0])
    {
        test_tables(argv[2]);
        /* the owner's films.json as the console will read it: 72 films, ids 1..72, each file NN-*.f33 */
        std::vector<uint8_t> b;
        CHECK(read_file(std::string(argv[2]) + "/films.json", b) && b.size() < 32768u);
        wf_entry l[WF_ID_MAX];
        const int n = wf_list_parse((const char *)b.data(), b.size(), l, WF_ID_MAX);
        int ok = 0, mono = 0, stock[4] = {0, 0, 0, 0};
        for (int i = 0; i < n; i++)
        {
            char pre[4];
            snprintf(pre, sizeof pre, "%02d-", l[i].id);
            ok += l[i].id == i + 1 && strncmp(l[i].file, pre, 3) == 0 && l[i].name[0] != 0;
            mono += l[i].mono;
            const int st = wf_film_stock(l[i]);
            CHECK(st >= 0 && st <= 3 && (st == 3) == l[i].mono);
            stock[st & 3]++;
        }
        CHECK(n == 72 && ok == 72);
        /* the stocks of the owner's 72 (12-16): 51 Neg 400, 5 800T (the 800T and 500T films), 5 Slide 50 (the EKTA
         * and Classic Chrome ones), 11 B&W 400 */
        CHECK(stock[0] == 51 && stock[1] == 5 && stock[2] == 5 && stock[3] == 11);
        printf("films.json: %d films read (%d black and white), %zu bytes (the console's buffer: 32768); stocks Neg 400 "
               "%d, 800T %d, Slide 50 %d, B&W 400 %d\n",
               n, mono, b.size(), stock[0], stock[1], stock[2], stock[3]);
    }
    else
        printf("tables: not given (WF_LUTS) - the synthetic checks only\n");
    printf("wf_film_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
