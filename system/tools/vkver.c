// vkver.c —— 打印 loader 与物理设备的真实 Vulkan 版本（原始值），以及关键 1.2/1.3 能力
#include <stdio.h>
#include <string.h>
#include <vulkan/vulkan.h>

static void ver(const char *tag, uint32_t v)
{
    printf("%-22s %u.%u.%u  (raw 0x%08x)\n", tag,
           VK_API_VERSION_MAJOR(v), VK_API_VERSION_MINOR(v), VK_API_VERSION_PATCH(v), v);
}

int main(void)
{
    uint32_t inst_ver = 0;
    vkEnumerateInstanceVersion(&inst_ver);
    ver("loader instance:", inst_ver);

    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "vkver",
        .apiVersion = inst_ver,
    };
    VkInstanceCreateInfo ci = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
    };
    VkInstance inst;
    if (vkCreateInstance(&ci, NULL, &inst) != VK_SUCCESS) {
        puts("vkCreateInstance failed");
        return 1;
    }

    uint32_t n = 0;
    vkEnumeratePhysicalDevices(inst, &n, NULL);
    printf("physical devices: %u\n", n);
    if (n == 0)
        return 1;
    VkPhysicalDevice *gpus = calloc(n, sizeof(*gpus));
    vkEnumeratePhysicalDevices(inst, &n, gpus);

    VkPhysicalDeviceProperties p;
    vkGetPhysicalDeviceProperties(gpus[0], &p);
    ver("device apiVersion:", p.apiVersion);
    printf("%-22s %s\n", "deviceName:", p.deviceName);
    printf("%-22s %u.%u.%u\n", "driverVersion:", VK_VERSION_MAJOR(p.driverVersion),
           VK_VERSION_MINOR(p.driverVersion), VK_VERSION_PATCH(p.driverVersion));

    // 1.2 / 1.3 的标志性能力：如果真的是 1.3，应该齐全
    VkPhysicalDeviceVulkan12Features f12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
    VkPhysicalDeviceVulkan13Features f13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
    VkPhysicalDeviceFeatures2 f2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f12 };
    f12.pNext = &f13;
    vkGetPhysicalDeviceFeatures2(gpus[0], &f2);
    printf("\n1.2 features: timelineSemaphore=%d bufferDeviceAddress=%d descriptorIndexing=%d\n",
           f12.timelineSemaphore, f12.bufferDeviceAddress, f12.descriptorIndexing);
    printf("1.3 features: dynamicRendering=%d synchronization2=%d maintenance4=%d\n",
           f13.dynamicRendering, f13.synchronization2, f13.maintenance4);

    // 设备扩展里的 1.2/1.3 标志
    uint32_t en = 0;
    vkEnumerateDeviceExtensionProperties(gpus[0], NULL, &en, NULL);
    VkExtensionProperties *ext = calloc(en, sizeof(*ext));
    vkEnumerateDeviceExtensionProperties(gpus[0], NULL, &en, ext);
    printf("\ndevice extensions: %u\n", en);
    const char *want[] = {
        "VK_KHR_timeline_semaphore", "VK_KHR_buffer_device_address",
        "VK_KHR_dynamic_rendering", "VK_KHR_synchronization2",
        "VK_KHR_maintenance4", "VK_KHR_copy_commands2",
        "VK_KHR_imageless_framebuffer", "VK_EXT_descriptor_indexing",
    };
    for (size_t i = 0; i < sizeof(want) / sizeof(*want); i++) {
        int found = 0;
        for (uint32_t j = 0; j < en; j++)
            if (!strcmp(ext[j].extensionName, want[i]))
                found = 1;
        printf("  %-34s %s\n", want[i], found ? "YES" : "no");
    }
    vkDestroyInstance(inst, NULL);
    return 0;
}
