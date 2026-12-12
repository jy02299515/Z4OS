// vknames.c —— 检查 vkGetInstanceProcAddr / vkGetDeviceProcAddr 对未知名字是否返回 NULL
#include <stdio.h>
#include <string.h>
#include <vulkan/vulkan.h>

int main(void)
{
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                              .apiVersion = VK_API_VERSION_1_1 };
    VkInstanceCreateInfo ci = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                .pApplicationInfo = &app };
    VkInstance inst;
    if (vkCreateInstance(&ci, NULL, &inst) != VK_SUCCESS) {
        puts("instance failed");
        return 1;
    }
    VkPhysicalDevice gpu;
    uint32_t n = 1;
    vkEnumeratePhysicalDevices(inst, &n, &gpu);

    const char *inst_names[] = {
        "vkGetPhysicalDeviceProperties",       // 合法
        "vkGetPhysicalDeviceProperties2",      // 1.1 核心
        "vkCreateWaylandSurfaceKHR",           // 有层的扩展
        "vkTotallyBogusNameNoSuchFunction",    // 非法：必须 NULL
        "vkGetPhysicalDeviceFeatures3",        // 非法
    };
    puts("=== instance 级 ===");
    for (size_t i = 0; i < sizeof(inst_names) / sizeof(*inst_names); i++) {
        PFN_vkVoidFunction p = vkGetInstanceProcAddr(inst, inst_names[i]);
        printf("  %-42s %p %s\n", inst_names[i], (void *)p, p ? "" : "(NULL)");
    }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                    .queueCount = 1, .pQueuePriorities = &prio };
    VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                               .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci };
    VkDevice dev;
    if (vkCreateDevice(gpu, &dci, NULL, &dev) != VK_SUCCESS) {
        puts("device failed");
        return 1;
    }
    const char *dev_names[] = {
        "vkCmdDraw", "vkCmdPipelineBarrier", "vkCmdBeginRendering",
        "vkTotallyBogusDeviceFunction", "vkCmdDrawMeshTasksEXT",
    };
    puts("=== device 级 ===");
    for (size_t i = 0; i < sizeof(dev_names) / sizeof(*dev_names); i++) {
        PFN_vkVoidFunction p = vkGetDeviceProcAddr(dev, dev_names[i]);
        printf("  %-42s %p %s\n", dev_names[i], (void *)p, p ? "" : "(NULL)");
    }
    return 0;
}
