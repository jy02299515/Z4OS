// vkprobe2.c —— 验证 blob 是否"声称 1.3 但 1.3 入口为 NULL"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#define CHECK_PROC(dev, name)                                                   \
    do {                                                                        \
        PFN_vkVoidFunction p = vkGetDeviceProcAddr(dev, name);                  \
        printf("  %-38s %s\n", name, p ? "OK" : "NULL  <-- 声称支持但没实现!"); \
    } while (0)

int main(void)
{
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                              .pApplicationName = "vkprobe2",
                              .apiVersion = VK_API_VERSION_1_3 };
    VkInstanceCreateInfo ci = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                .pApplicationInfo = &app };
    VkInstance inst;
    if (vkCreateInstance(&ci, NULL, &inst) != VK_SUCCESS) {
        puts("instance failed");
        return 1;
    }
    uint32_t n = 1;
    VkPhysicalDevice gpu;
    if (vkEnumeratePhysicalDevices(inst, &n, &gpu) != VK_SUCCESS || n == 0) {
        puts("no gpu");
        return 1;
    }

    VkPhysicalDeviceProperties p;
    vkGetPhysicalDeviceProperties(gpu, &p);
    printf("device: %s  apiVersion %u.%u.%u\n", p.deviceName,
           VK_API_VERSION_MAJOR(p.apiVersion), VK_API_VERSION_MINOR(p.apiVersion),
           VK_API_VERSION_PATCH(p.apiVersion));

    // 1.2 / 1.3 特性
    VkPhysicalDeviceVulkan12Features f12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
    VkPhysicalDeviceVulkan13Features f13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
    VkPhysicalDeviceFeatures2 f2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f12 };
    f12.pNext = &f13;
    vkGetPhysicalDeviceFeatures2(gpu, &f2);
    printf("claimed: dynamicRendering=%d synchronization2=%d maintenance4=%d\n",
           f13.dynamicRendering, f13.synchronization2, f13.maintenance4);

    // 建 device：如果声称支持就照实开
    VkPhysicalDeviceVulkan13Features req13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
                                               .dynamicRendering = f13.dynamicRendering,
                                               .synchronization2 = f13.synchronization2 };
    VkPhysicalDeviceVulkan12Features req12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
                                               .timelineSemaphore = f12.timelineSemaphore };
    req12.pNext = &req13;
    VkPhysicalDeviceFeatures2 reqf2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &req12 };

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                    .queueCount = 1, .pQueuePriorities = &prio };
    VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                               .pNext = &reqf2, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci };
    VkDevice dev;
    VkResult r = vkCreateDevice(gpu, &dci, NULL, &dev);
    printf("vkCreateDevice -> %d\n", r);
    if (r != VK_SUCCESS)
        return 1;

    puts("\n1.3 核心入口：");
    CHECK_PROC(dev, "vkCmdBeginRendering");
    CHECK_PROC(dev, "vkCmdEndRendering");
    CHECK_PROC(dev, "vkCmdPipelineBarrier2");
    CHECK_PROC(dev, "vkCmdSetCullMode");
    CHECK_PROC(dev, "vkGetDeviceBufferMemoryRequirements");
    puts("\n1.2 核心入口：");
    CHECK_PROC(dev, "vkCmdDrawIndirectCount");
    CHECK_PROC(dev, "vkGetSemaphoreCounterValue");
    puts("\n1.1/基础入口（对照）：");
    CHECK_PROC(dev, "vkCmdDraw");
    CHECK_PROC(dev, "vkCmdPipelineBarrier");
    return 0;
}
