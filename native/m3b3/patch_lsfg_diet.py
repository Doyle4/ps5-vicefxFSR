#!/usr/bin/env python3
"""patch_lsfg_diet.py - F4t (2026-12-13, ps5-fsr4-lite/THIET-KE-F4T-LSFG.md 2.1): LSFG 3.1's chain on the diet store,
beside FSR4 (G6_FSR4_LSFG=1).

The diet store (patch_lsfg_store.py, CreateStore ring_n 1) holds P (the previous frame) and the output image(s); the
current frame is the game's display buffer, read through a raw view whose words the module installs every block
(mvfg.inc g_f4q_gview). Eden's chain makes two (ring3: three) frame images of its own at the frame size - 3 x 31.6 MiB at
3840x2160, no room for them beside FSR4. Here the chain gets BORROWED frames instead:
  - LsfgImage(extent, format, view): an image with no memory of its own - View() is `view`, Handle() is null, so every
    barrier the passes put on it is skipped (LsfgBarriers::Push leaves null handles out; the module owns the layouts);
  - LsfgChain(..., borrowed_curr): every frame of the ring is the borrowed current frame (mipmaps samples it in each of
    its sets), and LsfgGenerate::SetTarget(..., prev) samples `prev` (P's own view) as the previous frame in each set;
  - LsfgDescriptorWriter::AddSampledView(view).
The 10-bit (HDR) path needs nothing here: the module puts raw words with format word 50 on the game's frame view, P's
view and the output's view around the block's dispatches (THIET-KE-F4T-LSFG.md 2.2) - the sets name the same views.
The backend keeps that chain beside the store, never in m_chain (Frame(), FrameView() and every MOTION / FSR3 path see
the store as before):
    bool AttachDietChain(modules, flow_scale, frame_format, curr, error)  (P = FrameView(0), out = OutputView(0, 0))
    void DetachDietChain(); bool DietChainReady(); void DietReset(); u64 DietCount();
    u64 RecordDietShared(cmd)              -> the count it used (+1); shared passes from count 1 (Eden's SHARED_FROM)
    bool RecordDietGeneration(cmd, n)      -> count n >= 3: gamma, delta and generate for one frame at t = 1/2 into the
                                              store's output [0][0]
with its own counter (MOTION's Advance / Count are untouched).
Issue 29 (LSFG x3 / x4): on the store with two / three outputs by generation (CreateStore out_n 2 / 3) every generation
of 2 and 3 a block has its target too - RecordDietGeneration(cmd, n, gens, g): generation g of gens at t = (g + 1) /
(gens + 1) into Out(g, 0), one a call (the module moves its raw-view slot from output to output between them), all after
one RecordDietShared. The chain has the sets, the timestamps and the images for three generations already (Eden's
LSFG_MAX_GENERATIONS); the generations of a block use the same images one after the other. DietOuts(): the most gens.
Placement (design 1.1, rung 1): while the module builds the chain, lsfg_alloc_typebits() (the module's, 0 otherwise) is
non-zero: every image and buffer of lsfg_vk.cpp's makers goes into the blocks the allocator holds already, on that one
memory type, VMA_ALLOCATION_CREATE_NEVER_ALLOCATE_BIT - as fsr3.inc places FSR3's (F4s). lsfg_alloc_note() counts each
one made or refused, with its size, for the module's placed YES / NO line - the three makers (device images,
host-visible images, upload buffers), as patch_lsfg_store.py's three aci.pool anchors.
Run on the /tmp work copy after patch_lsfg_store.py (setup.sh, G6_FSR4_LSFG=1). Anchors must match exactly once; a
second run finds the tag and changes nothing.
"""
import sys

TAG = "F4t diet chain"
S = "/tmp/lsfg-src/"


PENDING = []  # (path, text, edits): written only once every file's anchors matched - a failure leaves no file patched


def patch(name, subs):
    path = S + name
    text = open(path).read()
    if TAG in text:
        print(f"{path}: already patched")
        return
    for old, new in subs:
        n = text.count(old)
        if n != 1:
            sys.exit(f"FAIL {path}: anchor matched {n}x (nothing written):\n{old[:200]}")
        text = text.replace(old, new)
    PENDING.append((path, text, len(subs)))


patch("lsfg_common.h", [
    ("\tLsfgImage() = default;\n\tLsfgImage(const Device& device, VkExtent2D extent_, VkFormat format = LSFG_DEFAULT_FORMAT,",
     "\tLsfgImage() = default;\n"
     "\t/* " + TAG + ": a frame with no memory of its own - the module's view (a raw view, or P's) is sampled in its\n"
     "\t * place; Handle() is null, so the passes put no barrier on it */\n"
     "\tLsfgImage(VkExtent2D extent_, VkFormat format_, VkImageView borrowed_)\n"
     "\t\t: extent{extent_}, format{format_}, borrowed{borrowed_}\n"
     "\t{\n"
     "\t}\n"
     "\tLsfgImage(const Device& device, VkExtent2D extent_, VkFormat format = LSFG_DEFAULT_FORMAT,"),
    ("\t[[nodiscard]] VkImageView View() const { return *view; }",
     "\t[[nodiscard]] VkImageView View() const { return borrowed != VK_NULL_HANDLE ? borrowed : *view; } /* " + TAG + " */"),
    ("\tvoid* host_mapped = nullptr; /* the game: host-visible patch */\n};",
     "\tvoid* host_mapped = nullptr; /* the game: host-visible patch */\n"
     "\tVkImageView borrowed{VK_NULL_HANDLE}; /* " + TAG + " */\n};"),
    ("\tLsfgDescriptorWriter& AddStorageView(VkImageView view);",
     "\tLsfgDescriptorWriter& AddStorageView(VkImageView view);\n"
     "\t/* " + TAG + ": a sampled image by its view (the module's P, or a raw view) */\n"
     "\tLsfgDescriptorWriter& AddSampledView(VkImageView view)\n"
     "\t{\n"
     "\t\treturn PushImage(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_NULL_HANDLE, view);\n"
     "\t}"),
])

# 2026-12-14: the first console run closed the game after 62 of the 76 compiles (marker 41), beside FSR4 on a base
# PS5 with ~72 MiB of kernel memory free. Before each compile the module checks its budgets (fsr4_f4t.inc
# lsfg_f4t_compile_check: the heap's hold, the compile arena, the kernel's free memory) and logs the build's progress;
# a crossed budget fails the device here, so this pass and every one after it makes nothing (CreateComputePipeline
# returns at !device.Ok()), AttachDietChain says why, and the chain is taken down - MOTION stays, the game runs on.
# After patch_common.py (its arena scope around the compile is the anchor). Weak: a payload without fsr4_f4t.inc (and
# the host checks) links without it, and the pass compiles as before.
patch("lsfg_common.cpp", [
    ('extern "C" void lsfg_heap_scope(int delta);\n',
     'extern "C" void lsfg_heap_scope(int delta);\n'
     '/* ' + TAG + ': fsr4_f4t.inc - null: go on; else why the build stops */\n'
     'extern "C" __attribute__((weak)) const char* lsfg_f4t_compile_check(void);\n'),
    ("\tlsfg_heap_scope(1); /* the compiler's small blocks from our own arena, not the game's heap (heap.cpp) */\n"
     "\tpipeline = CreateComputePipeline(",
     "\tif (device.Ok() && lsfg_f4t_compile_check)\n"
     "\t{\n"
     "\t\tconst char* stop = lsfg_f4t_compile_check(); /* " + TAG + ": the build's budgets, before each compile */\n"
     "\t\tif (stop)\n"
     "\t\t\tdevice.Fail(stop, VK_ERROR_OUT_OF_HOST_MEMORY);\n"
     "\t}\n"
     "\tlsfg_heap_scope(1); /* the compiler's small blocks from our own arena, not the game's heap (heap.cpp) */\n"
     "\tpipeline = CreateComputePipeline("),
])

patch("lsfg_generate.h", [
    ("    void SetTarget(const Device& device, size_t slot, u32 target, VkImageView view);",
     "    /* " + TAG + ": prev, when given, is sampled as the previous frame in every set of this target */\n"
     "    void SetTarget(const Device& device, size_t slot, u32 target, VkImageView view,\n"
     "                   VkImageView prev = VK_NULL_HANDLE);"),
])
patch("lsfg_generate.cpp", [
    ("void LsfgGenerate::SetTarget(const Device& device, size_t slot, u32 target, VkImageView view) {\n"
     "    Target& entry = generations[slot].targets[target];\n"
     "    if (entry.view == view) {",
     "void LsfgGenerate::SetTarget(const Device& device, size_t slot, u32 target, VkImageView view,\n"
     "                             VkImageView prev) {\n"
     "    Target& entry = generations[slot].targets[target];\n"
     "    if (entry.view == view && prev == VK_NULL_HANDLE) { /* " + TAG + ": a prev always writes */"),
    ("            .AddSampledImage((*frames)[(i + 2) % 3]) /* the previous frame of the ring */",
     "            .AddSampledView(prev != VK_NULL_HANDLE ? prev : (*frames)[(i + 2) % 3].View()) /* the previous frame of "
     "the ring; " + TAG + ": P */"),
])

patch("lsfg_chain.h", [
    ("    LsfgChain(const Device& device, const LsfgShaders& shaders,\n"
     "              VkExtent2D extent, VkFormat format, f32 flow_scale);",
     "    /* " + TAG + ": borrowed_curr given - no frames of its own, every frame of the ring is that view */\n"
     "    LsfgChain(const Device& device, const LsfgShaders& shaders,\n"
     "              VkExtent2D extent, VkFormat format, f32 flow_scale,\n"
     "              VkImageView borrowed_curr = VK_NULL_HANDLE);"),
    ("    void SetTarget(const Device& device, size_t generation_count, size_t generation, u32 target,\n"
     "                   VkImageView view) {\n"
     "        generate.SetTarget(device, LsfgGenerationSlot(generation_count, generation), target, view);",
     "    void SetTarget(const Device& device, size_t generation_count, size_t generation, u32 target,\n"
     "                   VkImageView view, VkImageView prev = VK_NULL_HANDLE /* " + TAG + " */) {\n"
     "        generate.SetTarget(device, LsfgGenerationSlot(generation_count, generation), target, view, prev);"),
])
patch("lsfg_chain.cpp", [
    ("                     const LsfgShaders& shaders, VkExtent2D extent, VkFormat format,\n"
     "                     f32 flow_scale)\n",
     "                     const LsfgShaders& shaders, VkExtent2D extent, VkFormat format,\n"
     "                     f32 flow_scale, VkImageView borrowed_curr /* " + TAG + " */)\n"),
    ("    for (auto& image : frames) {\n        image = LsfgImage(device, extent, format,",
     "    for (auto& image : frames) {\n"
     "        if (borrowed_curr != VK_NULL_HANDLE) { /* " + TAG + " */\n"
     "            image = LsfgImage(extent, format, borrowed_curr);\n"
     "            continue;\n"
     "        }\n"
     "        image = LsfgImage(device, extent, format,"),
])

patch("lsfg_vk.cpp", [
    ("extern \"C\" VmaPool lsfg_alloc_pool(void);\n",
     "extern \"C\" VmaPool lsfg_alloc_pool(void);\n"
     "/* " + TAG + ": while the module builds LSFG's diet chain, the one memory type its images and buffers go to, inside\n"
     " * the blocks held already (0: allocate as before); each one made (ok 1) or refused (ok 0) is counted, images\n"
     " * (image 1) apart from buffers */\n"
     "extern \"C\" uint32_t lsfg_alloc_typebits(void);\n"
     "extern \"C\" void lsfg_alloc_note(VmaAllocator allocator, VmaAllocation allocation, int ok, int image);\n"),
    ("\taci.usage = VMA_MEMORY_USAGE_GPU_ONLY;\n\taci.pool = lsfg_alloc_pool(); /* F4i store */\n"
     "\tVkImage image = VK_NULL_HANDLE;\n\tVmaAllocation allocation = VK_NULL_HANDLE;\n"
     "\tconst VkResult res = vmaCreateImage(device.allocator, &info, &aci, &image, &allocation, nullptr);\n",
     "\taci.usage = VMA_MEMORY_USAGE_GPU_ONLY;\n\taci.pool = lsfg_alloc_pool(); /* F4i store */\n"
     "\tconst uint32_t place = lsfg_alloc_typebits(); /* " + TAG + " */\n"
     "\tif (place != 0)\n"
     "\t{\n"
     "\t\taci.flags |= VMA_ALLOCATION_CREATE_NEVER_ALLOCATE_BIT;\n"
     "\t\taci.memoryTypeBits = place;\n"
     "\t}\n"
     "\tVkImage image = VK_NULL_HANDLE;\n\tVmaAllocation allocation = VK_NULL_HANDLE;\n"
     "\tconst VkResult res = vmaCreateImage(device.allocator, &info, &aci, &image, &allocation, nullptr);\n"
     "\tif (place != 0)\n"
     "\t\tlsfg_alloc_note(device.allocator, allocation, res == VK_SUCCESS ? 1 : 0, 1);\n"),
    ("\taci.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;\n\taci.pool = lsfg_alloc_pool(); /* F4i store */\n"
     "\tVkImage image = VK_NULL_HANDLE;\n\tVmaAllocation allocation = VK_NULL_HANDLE;\n\tVmaAllocationInfo vma_info = {};\n"
     "\tconst VkResult res = vmaCreateImage(device.allocator, &info, &aci, &image, &allocation, &vma_info);\n",
     "\taci.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;\n\taci.pool = lsfg_alloc_pool(); /* F4i store */\n"
     "\tconst uint32_t place = lsfg_alloc_typebits(); /* " + TAG + " */\n"
     "\tif (place != 0)\n"
     "\t{\n"
     "\t\taci.flags |= VMA_ALLOCATION_CREATE_NEVER_ALLOCATE_BIT;\n"
     "\t\taci.memoryTypeBits = place;\n"
     "\t}\n"
     "\tVkImage image = VK_NULL_HANDLE;\n\tVmaAllocation allocation = VK_NULL_HANDLE;\n\tVmaAllocationInfo vma_info = {};\n"
     "\tconst VkResult res = vmaCreateImage(device.allocator, &info, &aci, &image, &allocation, &vma_info);\n"
     "\tif (place != 0)\n"
     "\t\tlsfg_alloc_note(device.allocator, allocation, res == VK_SUCCESS ? 1 : 0, 1);\n"),
    ("\taci.pool = lsfg_alloc_pool(); /* F4i store */\n\tVkBuffer buffer = VK_NULL_HANDLE;\n"
     "\tVmaAllocation allocation = VK_NULL_HANDLE;\n\tVmaAllocationInfo info = {};\n"
     "\tconst VkResult res = vmaCreateBuffer(device.allocator, &bci, &aci, &buffer, &allocation, &info);\n",
     "\taci.pool = lsfg_alloc_pool(); /* F4i store */\n"
     "\tconst uint32_t place = lsfg_alloc_typebits(); /* " + TAG + " */\n"
     "\tif (place != 0)\n"
     "\t{\n"
     "\t\taci.flags |= VMA_ALLOCATION_CREATE_NEVER_ALLOCATE_BIT;\n"
     "\t\taci.memoryTypeBits = place;\n"
     "\t}\n"
     "\tVkBuffer buffer = VK_NULL_HANDLE;\n"
     "\tVmaAllocation allocation = VK_NULL_HANDLE;\n\tVmaAllocationInfo info = {};\n"
     "\tconst VkResult res = vmaCreateBuffer(device.allocator, &bci, &aci, &buffer, &allocation, &info);\n"
     "\tif (place != 0)\n"
     "\t\tlsfg_alloc_note(device.allocator, allocation, res == VK_SUCCESS ? 1 : 0, 0);\n"),
])

patch("lsfg_backend.h", [
    ("\tu64 Frames() const { return m_frames; }",
     "\t/* " + TAG + " (patch_lsfg_diet.py): LSFG's chain beside the diet store, its frames borrowed - the current frame\n"
     "\t * is `curr` (the module's raw view on the game's display buffer), the previous one P (FrameView(0)), the\n"
     "\t * generated frame goes to the output [0][0]. Its own frame counter. false with error: nothing of the chain is\n"
     "\t * kept, the store stays. */\n"
     "\tbool AttachDietChain(const ShaderModules& modules, f32 flow_scale, VkFormat frame_format, VkImageView curr,\n"
     "\t\tstd::string& error);\n"
     "\tvoid DetachDietChain();\n"
     "\tbool DietChainReady() const { return m_dchain != nullptr; }\n"
     "\tvoid DietReset() { m_dcount = 0; }\n"
     "\tu64 DietCount() const { return m_dcount; }\n"
     "\tf32 DietFlowScale() const { return m_dflow; }\n"
     "\tVkExtent2D DietFlowExtent() const;\n"
     "\t/* the most generated frames a block may carry: the store's outputs by generation, all targeted (0: no chain) */\n"
     "\tu32 DietOuts() const { return m_douts; }\n"
     "\t/* this block's shared passes (from count 1); the count used + 1 - a generation follows from 3 (count 2) */\n"
     "\tu64 RecordDietShared(VkCommandBuffer cmd);\n"
     "\t/* the generation of block count n - 1 (n from RecordDietShared, >= 3): generated frame g of gens, t = (g + 1) /\n"
     "\t * (gens + 1), into the output [0][g] - one alone: t = 1/2 into [0][0] */\n"
     "\tbool RecordDietGeneration(VkCommandBuffer cmd, u64 n, u32 gens = 1, u32 g = 0);\n"
     "\tu64 Frames() const { return m_frames; }"),
    ("\tu32 m_ring_n = 3; /* F4q: 1 = the diet store (P only) */\n\tLsfgImage* Frame(u64 count) const;",
     "\tu32 m_ring_n = 3; /* F4q: 1 = the diet store (P only) */\n\tLsfgImage* Frame(u64 count) const;\n"
     "\t/* " + TAG + ": the shaders before the chain - the chain goes first */\n"
     "\tstd::unique_ptr<LsfgShaders> m_dshaders;\n"
     "\tstd::unique_ptr<LsfgChain> m_dchain;\n"
     "\tu64 m_dcount = 0;\n"
     "\tu32 m_douts = 0;\n"
     "\tf32 m_dflow = 0.0f;"),
])
patch("lsfg_backend.cpp", [
    ("void Backend::Destroy()\n{\n\tm_chain.reset();\n\tfor (auto& f : m_ring)",
     "/* " + TAG + " */\n"
     "bool Backend::AttachDietChain(const ShaderModules& modules, f32 flow_scale, VkFormat frame_format, VkImageView curr,\n"
     "\tstd::string& error)\n"
     "{\n"
     "\tDetachDietChain();\n"
     "\tm_device.error.clear();\n"
     "\tconst VkImageView prev = FrameView(0), out = OutputView(0, 0);\n"
     "\tif (m_ring_n != 1u || !m_output || m_width == 0 || curr == VK_NULL_HANDLE || prev == VK_NULL_HANDLE ||\n"
     "\t\tout == VK_NULL_HANDLE)\n"
     "\t{\n"
     "\t\terror = \"not on the diet store (no P, output or current-frame view)\";\n"
     "\t\treturn false;\n"
     "\t}\n"
     "\tconst auto storage = [&](VkFormat f) {\n"
     "\t\tVkFormatProperties props = {};\n"
     "\t\tvkGetPhysicalDeviceFormatProperties(m_device.physical, f, &props);\n"
     "\t\treturn (props.optimalTilingFeatures & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT) != 0;\n"
     "\t};\n"
     "\tfor (const VkFormat f : {LSFG_DEFAULT_FORMAT, LSFG_MOTION_FORMAT})\n"
     "\t\tif (!storage(f))\n"
     "\t\t{\n"
     "\t\t\terror = \"the driver takes no storage image in format \" + std::to_string(static_cast<int>(f));\n"
     "\t\t\treturn false;\n"
     "\t\t}\n"
     "\t/* as Create with wide_flow -1: ps5vk takes no R8_UNORM storage image - R32_SFLOAT, r8 declarations retyped */\n"
     "\tconst bool wide = !storage(LSFG_FLOW_FORMAT);\n"
     "\tif (wide && !storage(VK_FORMAT_R32_SFLOAT))\n"
     "\t{\n"
     "\t\terror = \"the driver takes neither R8_UNORM nor R32_SFLOAT storage images (the flow images)\";\n"
     "\t\treturn false;\n"
     "\t}\n"
     "\tsize_t changed = 0;\n"
     "\t{\n"
     "\t\tShaderModules retyped;\n"
     "\t\tif (wide)\n"
     "\t\t{\n"
     "\t\t\tretyped = modules;\n"
     "\t\t\tfor (auto& [id, words] : retyped)\n"
     "\t\t\t\tchanged += RetypeStorageImages(words, SPIRV_IMAGE_FORMAT_R8, SPIRV_IMAGE_FORMAT_R32F);\n"
     "\t\t}\n"
     "\t\tSetLsfgFlowFormat(wide ? VK_FORMAT_R32_SFLOAT : LSFG_FLOW_FORMAT);\n"
     "\t\tm_dshaders = std::make_unique<LsfgShaders>(m_device, wide ? retyped : modules);\n"
     "\t} /* the retyped copy goes here: the pipelines are made by the chain from m_dshaders' modules */\n"
     "\tif (!m_dshaders->IsValid())\n"
     "\t{\n"
     "\t\terror = m_device.error.empty() ? std::string(\"no shaders\") : m_device.error;\n"
     "\t\tDetachDietChain();\n"
     "\t\tm_device.error.clear();\n"
     "\t\treturn false;\n"
     "\t}\n"
     "\tm_dchain = std::make_unique<LsfgChain>(m_device, *m_dshaders, VkExtent2D{m_width, m_height}, frame_format,\n"
     "\t\tflow_scale, curr);\n"
     "\tif (m_device.Ok())\n"
     "\t\tm_dchain->SetTarget(m_device, 1, 0, 0, out, prev);\n"
     "\t/* x3 / x4: the targets of a block of `gens` frames, output by generation */\n"
     "\tu32 outs = 1;\n"
     "\tfor (u32 gens = 2; gens <= LSFG_MAX_GENERATIONS && OutputView(gens - 1, 0) != VK_NULL_HANDLE; gens++)\n"
     "\t{\n"
     "\t\tfor (u32 g = 0; g < gens && m_device.Ok(); g++)\n"
     "\t\t\tm_dchain->SetTarget(m_device, gens, g, 0, OutputView(g, 0), prev);\n"
     "\t\touts = gens;\n"
     "\t}\n"
     "\tif (!m_device.Ok())\n"
     "\t{\n"
     "\t\terror = m_device.error;\n"
     "\t\tDetachDietChain();\n"
     "\t\tm_device.error.clear();\n"
     "\t\treturn false;\n"
     "\t}\n"
     "\tm_notes = std::string(\"diet chain: frames borrowed, the flow images in \") + (wide ? \"R32_SFLOAT (\" : \"R8_UNORM (\") +\n"
     "\t          std::to_string(changed) + \" r8 storage declarations made r32f)\";\n"
     "\tm_dflow = flow_scale;\n"
     "\tm_dcount = 0;\n"
     "\tm_douts = outs;\n"
     "\treturn true;\n"
     "}\n"
     "\n"
     "void Backend::DetachDietChain()\n"
     "{\n"
     "\tm_dchain.reset();\n"
     "\tm_dshaders.reset();\n"
     "\tm_dcount = 0;\n"
     "\tm_douts = 0;\n"
     "\tm_dflow = 0.0f;\n"
     "}\n"
     "\n"
     "VkExtent2D Backend::DietFlowExtent() const\n"
     "{\n"
     "\tif (!m_dchain)\n"
     "\t\treturn VkExtent2D{0, 0};\n"
     "\treturn m_dchain->FlowLevel(0).Extent();\n"
     "}\n"
     "\n"
     "u64 Backend::RecordDietShared(VkCommandBuffer cmd)\n"
     "{\n"
     "\tif (!m_dchain)\n"
     "\t\treturn 0;\n"
     "\tconst CommandBuffer cmdbuf(cmd);\n"
     "\tm_dchain->Prepare(cmdbuf);\n"
     "\tconst u64 count = m_dcount++;\n"
     "\tif (count >= SHARED_FROM)\n"
     "\t\tm_dchain->DispatchShared(cmdbuf, count);\n"
     "\treturn count + 1;\n"
     "}\n"
     "\n"
     "bool Backend::RecordDietGeneration(VkCommandBuffer cmd, u64 n, u32 gens, u32 g)\n"
     "{\n"
     "\tif (!m_dchain || !m_output || n < GENERATE_FROM + 1 || gens < 1 || gens > m_douts || g >= gens)\n"
     "\t\treturn false;\n"
     "\tconst CommandBuffer cmdbuf(cmd);\n"
     "\tLsfgImage* const o = const_cast<LsfgImage*>(Out(g, 0));\n"
     "\tm_dchain->DispatchGeneration(cmdbuf, n - 1, gens, g, 0, o->Handle(), o->Extent());\n"
     "\to->SetLayout(VK_IMAGE_LAYOUT_GENERAL);\n"
     "\tm_generated++;\n"
     "\treturn true;\n"
     "}\n"
     "\n"
     "void Backend::Destroy()\n{\n"
     "\tDetachDietChain(); /* " + TAG + ": before the store whose views it samples */\n"
     "\tm_chain.reset();\n\tfor (auto& f : m_ring)"),
])

for path, text, edits in PENDING:
    open(path, "w").write(text)
    print(f"patched {path} ({edits} edits)")
