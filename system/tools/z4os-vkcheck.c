/*
 * z4os-vkcheck —— 报告 Mali blob 的真实 Vulkan 能力（供 platform.json / 排障用）
 *
 * 背景（2026-11-30）：RK 的 libmali（g29p1）上报 apiVersion = 1.3.303，
 * 但缺 VK_KHR_push_descriptor / VK_EXT_descriptor_indexing —— 属于"不完整的 1.3"。
 * 应用如果只看 apiVersion 就假定 bindless/push-descriptor 可用，会在初始化阶段崩
 * （PCSX2/ARMSX2 实测 SIGSEGV at pc=0）。
 *
 * 用法：
 *   z4os-vkcheck          人类可读
 *   z4os-vkcheck --json   一行 JSON（platform.sh 用）
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

static void ver(uint32_t v, int *maj, int *min, int *pat)
{
    *maj = VK_API_VERSION_MAJOR(v);
    *min = VK_API_VERSION_MINOR(v);
    *pat = VK_API_VERSION_PATCH(v);
}

int main(int argc, char **argv)
{
    int json = (argc > 1 && !strcmp(argv[1], "--json"));

    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                              .apiVersion = VK_API_VERSION_1_3 };
    VkInstanceCreateInfo ci = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                .pApplicationInfo = &app };
    VkInstance inst;
    if (vkCreateInstance(&ci, NULL, &inst) != VK_SUCCESS) {
        if (json) puts("{\"error\":\"instance\"}");
        else puts("z4os-vkcheck: 无法创建 Vulkan 实例");
        return 1;
    }

    uint32_t n = 0;
    vkEnumeratePhysicalDevices(inst, &n, NULL);
    if (n == 0) {
        if (json) puts("{\"error\":\"no_device\"}");
        else puts("z4os-vkcheck: 没有 Vulkan 设备");
        return 1;
    }
    VkPhysicalDevice *gpus = calloc(n, sizeof(*gpus));
    vkEnumeratePhysicalDevices(inst, &n, gpus);

    VkPhysicalDeviceProperties p;
    vkGetPhysicalDeviceProperties(gpus[0], &p);
    int maj, min, pat;
    ver(p.apiVersion, &maj, &min, &pat);
    int dmaj, dmin, dpat;
    ver(p.driverVersion, &dmaj, &dmin, &dpat);

    VkPhysicalDeviceVulkan13Features f13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
    VkPhysicalDeviceVulkan12Features f12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
                                             .pNext = &f13 };
    VkPhysicalDeviceFeatures2 f2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f12 };
    vkGetPhysicalDeviceFeatures2(gpus[0], &f2);

    int has_push = 0, has_di = 0;
    uint32_t en = 0;
    vkEnumerateDeviceExtensionProperties(gpus[0], NULL, &en, NULL);
    VkExtensionProperties *ext = calloc(en ? en : 1, sizeof(*ext));
    vkEnumerateDeviceExtensionProperties(gpus[0], NULL, &en, ext);
    for (uint32_t i = 0; i < en; i++) {
        if (!strcmp(ext[i].extensionName, "VK_KHR_push_descriptor")) has_push = 1;
        if (!strcmp(ext[i].extensionName, "VK_EXT_descriptor_indexing")) has_di = 1;
    }

    /* 安全档位：宣称 1.2+ 但缺 push_descriptor / descriptor_indexing → 按 1.1 用 */
    const char *safe = (min >= 2 && (!has_push || !has_di || !f12.descriptorIndexing)) ? "1.1" : "native";

    if (json) {
        printf("{\"api\":\"%d.%d.%d\",\"driver\":\"%d.%d.%d\",\"name\":\"%s\","
               "\"push_descriptor\":%s,\"descriptor_indexing\":%s,"
               "\"sync2\":%s,\"dynamic_rendering\":%s,\"safe\":\"%s\"}\n",
               maj, min, pat, dmaj, dmin, dpat, p.deviceName,
               has_push ? "true" : "false", (has_di && f12.descriptorIndexing) ? "true" : "false",
               f13.synchronization2 ? "true" : "false", f13.dynamicRendering ? "true" : "false",
               safe);
    } else {
        printf("设备            : %s\n", p.deviceName);
        printf("上报 apiVersion : %d.%d.%d\n", maj, min, pat);
        printf("driverVersion   : %d.%d.%d\n", dmaj, dmin, dpat);
        printf("push_descriptor : %s\n", has_push ? "有" : "缺");
        printf("descriptor_index: %s\n", (has_di && f12.descriptorIndexing) ? "有" : "缺");
        printf("synchronization2: %s\n", f13.synchronization2 ? "有" : "缺");
        printf("dynamic_rendering: %s\n", f13.dynamicRendering ? "有" : "缺");
        printf("建议使用档位    : Vulkan %s\n", strcmp(safe, "native") ? safe : "(按上报版本)");
        if (!has_push || !(has_di && f12.descriptorIndexing))
            printf("\n注意：缺 push_descriptor / descriptor_indexing 时，\n"
                   "     依赖这些能力的应用（PCSX2 系）走 Vulkan 会崩，请用 GLES。\n");
    }
    return 0;
}
