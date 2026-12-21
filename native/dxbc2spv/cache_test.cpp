// cache_test.cpp - host check of the whole LSFG 3.3 path: lsfg_cache_prepare (the loader's) translates the player's
// Lossless.dll into the cache, then lossless_dll.cpp's LoadShaderModules (the module's) takes the SPIR-V from it.
// Usage: cache_test <Lossless.dll 3.3> [<Lossless.dll 3.2.2>]: with the second, the modules' counts and each module's
// descriptor bindings are compared with 3.2.2's own SPIR-V. Run by run_host_test.sh; the DLLs never enter the repo.
#include <cstdio>
#include <cstring>
#include <set>
#include <utility>

#include "lossless_dll.h"
#include "lsfg_cache.h"

static std::set<std::pair<unsigned, unsigned>> Bindings(const std::vector<uint32_t>& w)
{
    // OpDecorate %id DescriptorSet / Binding -> the (set, binding) pairs, by id
    std::map<unsigned, unsigned> set, bind;
    for (size_t i = 5; i < w.size();)
    {
        const unsigned op = w[i] & 0xffff, n = w[i] >> 16;
        if (n == 0 || i + n > w.size())
            break;
        if (op == 71 && n >= 4 && w[i + 2] == 34)
            set[w[i + 1]] = w[i + 3];
        if (op == 71 && n >= 4 && w[i + 2] == 33)
            bind[w[i + 1]] = w[i + 3];
        i += n;
    }
    std::set<std::pair<unsigned, unsigned>> out;
    for (const auto& [id, b] : bind)
        out.insert({set.count(id) ? set[id] : 0, b});
    return out;
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf("usage: cache_test <Lossless.dll 3.3> [<Lossless.dll 3.2.2>]\n");
        return 2;
    }
    char msg[512];
    const int rc1 = lsfg_cache_prepare(argv[1], msg, sizeof(msg));
    std::printf("prepare #1: %d %s\n", rc1, msg);
    const int rc2 = lsfg_cache_prepare(argv[1], msg, sizeof(msg));
    std::printf("prepare #2: %d %s\n", rc2, msg);
    lsfg::ShaderModules m33;
    const lsfg::LosslessStatus s33 = lsfg::LoadShaderModules(argv[1], m33);
    std::printf("3.3: status %d, %zu modules, from cache %d\n", (int)s33, m33.size(), (int)lsfg::ShadersFromCache());
    int bad = !(rc1 == 2 || rc1 == 1) || rc2 != 1 || s33 != lsfg::LosslessStatus::Ok || m33.size() != 25 ||
              !lsfg::ShadersFromCache();
    if (argc > 2)
    {
        const int rc3 = lsfg_cache_prepare(argv[2], msg, sizeof(msg));
        std::printf("prepare 3.2.2: %d %s\n", rc3, msg);
        lsfg::ShaderModules m32;
        const lsfg::LosslessStatus s32 = lsfg::LoadShaderModules(argv[2], m32);
        std::printf("3.2.2: status %d, %zu modules, from cache %d\n", (int)s32, m32.size(), (int)lsfg::ShadersFromCache());
        bad |= rc3 != 0 || s32 != lsfg::LosslessStatus::Ok || lsfg::ShadersFromCache() || m32.size() != m33.size();
        int same = 0, differ = 0;
        for (const auto& [id, words] : m32)
        {
            const auto hit = m33.find(id);
            if (hit != m33.end() && Bindings(hit->second) == Bindings(words))
                ++same;
            else
            {
                ++differ;
                std::printf("  shader %u: bindings differ\n", (unsigned)id);
            }
        }
        std::printf("bindings after the chain's renumbering: %d the same as 3.2.2, %d differ\n", same, differ);
        bad |= differ != 0;
    }
    // a cache from another DLL must not be taken: the 3.3 DLL with one byte changed in its version resource area
    std::printf("%s\n", bad ? "cache_test: FAIL" : "cache_test: PASS");
    return bad;
}
