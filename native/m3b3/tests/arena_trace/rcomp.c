/* compile one compute SPIR-V with the first Vulkan device (RADV null winsys via RADV_FORCE_FAMILY), the
 * vkCreateComputePipelines call wrapped in mtrace_mark(1/0). Args: shader.spv layout.txt (from reflect.py) */
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { fprintf(stderr, "%s -> %d\n", #x, r_); return 1; } } while (0)
int main(int argc, char **argv)
{
    void (*mark)(int) = (void (*)(int))dlsym(RTLD_DEFAULT, "mtrace_mark");
    FILE *f = fopen(argv[1], "rb"); fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint32_t *spv = malloc(n); if (fread(spv, 1, n, f) != (size_t)n) return 1; fclose(f);
    VkDescriptorSetLayoutBinding b[32]; uint32_t nb = 0, push = 0; char line[256];
    FILE *l = fopen(argv[2], "r");
    while (fgets(line, sizeof line, l)) {
        unsigned s, bi, t, c;
        if (sscanf(line, "binding %u %u %u %u", &s, &bi, &t, &c) == 4) {
            memset(&b[nb], 0, sizeof b[nb]); b[nb].binding = bi; b[nb].descriptorType = t; b[nb].descriptorCount = c;
            b[nb].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT; nb++;
        } else if (sscanf(line, "push %u", &push) == 1) {}
    }
    fclose(l);
    VkApplicationInfo ai = {VK_STRUCTURE_TYPE_APPLICATION_INFO}; ai.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ici = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ici.pApplicationInfo = &ai;
    VkInstance inst; CK(vkCreateInstance(&ici, 0, &inst));
    uint32_t np = 8; VkPhysicalDevice pd[8]; CK(vkEnumeratePhysicalDevices(inst, &np, pd));
    int pick = -1;
    for (uint32_t i = 0; i < np; i++) {
        VkPhysicalDeviceProperties pp; vkGetPhysicalDeviceProperties(pd[i], &pp);
        fprintf(stderr, "device %u: %s\n", i, pp.deviceName);
        if (pick < 0 && (strstr(pp.deviceName, "RADV") || strstr(pp.deviceName, "AMD"))) pick = (int)i;
    }
    if (pick < 0) { fprintf(stderr, "no RADV device\n"); return 1; }
    float prio = 1.0f; VkDeviceQueueCreateInfo q = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex = 0; q.queueCount = 1; q.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &q;
    VkDevice dev; CK(vkCreateDevice(pd[pick], &dci, 0, &dev));
    VkDescriptorSetLayoutCreateInfo dl = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO}; dl.bindingCount = nb; dl.pBindings = b;
    VkDescriptorSetLayout dsl; CK(vkCreateDescriptorSetLayout(dev, &dl, 0, &dsl));
    VkPushConstantRange pr = {VK_SHADER_STAGE_COMPUTE_BIT, 0, push};
    VkPipelineLayoutCreateInfo pl = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pl.setLayoutCount = 1; pl.pSetLayouts = &dsl;
    pl.pushConstantRangeCount = push ? 1 : 0; pl.pPushConstantRanges = &pr;
    VkPipelineLayout lay; CK(vkCreatePipelineLayout(dev, &pl, 0, &lay));
    VkShaderModuleCreateInfo sm = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; sm.codeSize = (size_t)n; sm.pCode = spv;
    VkShaderModule mod; CK(vkCreateShaderModule(dev, &sm, 0, &mod));
    VkComputePipelineCreateInfo ci = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    ci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; ci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    ci.stage.module = mod; ci.stage.pName = "main"; ci.layout = lay;
    VkPipeline pipe;
    if (mark) mark(1);
    VkResult r = vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &ci, 0, &pipe);
    if (mark) mark(0);
    fprintf(stderr, "vkCreateComputePipelines -> %d (%ld bytes SPIR-V)\n", r, n);
    return r != VK_SUCCESS;
}
