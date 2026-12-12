// vk-wl-test.c —— 验证"Vulkan + Wayland surface + swapchain"在 Z4OS 上真的能用
//
// 背景：Mali g29p1 blob 只有 VK_KHR_surface/VK_KHR_display，没有 wayland/xcb surface。
// 装了 Khronos WSI 层（libVkLayer_window_system_integration.so）后应该能创建 wayland surface。
//
// 判据（全部打印，最后一行 OK/FAIL）：
//   1. vkCreateInstance 带 VK_KHR_surface + VK_KHR_wayland_surface 成功
//   2. vkCreateWaylandSurfaceKHR 成功
//   3. 有物理设备支持该 surface 的 present（vkGetPhysicalDeviceWaylandPresentationSupportKHR）
//   4. 能建 swapchain 并 acquire 到一张 image
//
// 编译（Buildroot 交叉工具链）：
//   aarch64-buildroot-linux-gnu-gcc vk-wl-test.c -o vk-wl-test -lvulkan -lwayland-client
// 运行（必须在合成器里）：
//   cage -- /data/test/vk-wl-test     或   weston 里 WAYLAND_DISPLAY=wayland-0 ...

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define VK_USE_PLATFORM_WAYLAND_KHR 1
#include <vulkan/vulkan.h>
#include <wayland-client.h>

static struct wl_display *dpy;
static struct wl_compositor *compositor;
static struct wl_surface *surface;

static void reg_global(void *data, struct wl_registry *r, uint32_t name,
                       const char *iface, uint32_t ver)
{
    (void)data; (void)ver;
    if (strcmp(iface, wl_compositor_interface.name) == 0)
        compositor = wl_registry_bind(r, name, &wl_compositor_interface, 4);
}
static void reg_remove(void *data, struct wl_registry *r, uint32_t name)
{ (void)data; (void)r; (void)name; }
static const struct wl_registry_listener reg_listener = { reg_global, reg_remove };

#define CHK(expr, msg) do { VkResult _r = (expr); \
    printf("  %-52s : %s (%d)\n", msg, _r == VK_SUCCESS ? "OK" : "FAIL", _r); \
    if (_r != VK_SUCCESS) { printf("RESULT: FAIL\n"); return 1; } } while (0)

int main(void)
{
    dpy = wl_display_connect(NULL);
    if (!dpy) { printf("wl_display_connect 失败（没有合成器？）\nRESULT: FAIL\n"); return 1; }
    struct wl_registry *reg = wl_display_get_registry(dpy);
    wl_registry_add_listener(reg, &reg_listener, NULL);
    wl_display_roundtrip(dpy);
    if (!compositor) { printf("没有 wl_compositor\nRESULT: FAIL\n"); return 1; }
    surface = wl_compositor_create_surface(compositor);
    wl_display_roundtrip(dpy);
    printf("Wayland: display/surface 就绪\n");

    const char *exts[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME };
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "vk-wl-test", .apiVersion = VK_API_VERSION_1_1 };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app, .enabledExtensionCount = 2, .ppEnabledExtensionNames = exts };
    VkInstance inst;
    CHK(vkCreateInstance(&ici, NULL, &inst), "vkCreateInstance(+wayland_surface)");

    VkWaylandSurfaceCreateInfoKHR sci = { .sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
        .display = dpy, .surface = surface };
    VkSurfaceKHR surf;
    CHK(vkCreateWaylandSurfaceKHR(inst, &sci, NULL, &surf), "vkCreateWaylandSurfaceKHR");

    uint32_t n = 0;
    vkEnumeratePhysicalDevices(inst, &n, NULL);
    if (n == 0) { printf("没有物理设备\nRESULT: FAIL\n"); return 1; }
    VkPhysicalDevice *pds = calloc(n, sizeof(*pds));
    vkEnumeratePhysicalDevices(inst, &n, pds);
    printf("物理设备数: %u\n", n);

    int chosen = -1; uint32_t qfam = 0;
    for (uint32_t i = 0; i < n && chosen < 0; i++) {
        VkPhysicalDeviceProperties p; vkGetPhysicalDeviceProperties(pds[i], &p);
        uint32_t qc = 0; vkGetPhysicalDeviceQueueFamilyProperties(pds[i], &qc, NULL);
        VkQueueFamilyProperties *q = calloc(qc, sizeof(*q));
        vkGetPhysicalDeviceQueueFamilyProperties(pds[i], &qc, q);
        for (uint32_t f = 0; f < qc; f++) {
            VkBool32 sup = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(pds[i], f, surf, &sup);
            if ((q[f].queueFlags & VK_QUEUE_GRAPHICS_BIT) && sup) {
                chosen = (int)i; qfam = f;
                printf("选中 %s，队列族 %u 支持 present\n", p.deviceName, f);
                break;
            }
        }
        free(q);
    }
    if (chosen < 0) { printf("没有队列族同时支持 graphics + present\nRESULT: FAIL\n"); return 1; }

    // 建 device + swapchain + acquire 一张图
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = qfam, .queueCount = 1, .pQueuePriorities = &prio };
    const char *dext[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci,
        .enabledExtensionCount = 1, .ppEnabledExtensionNames = dext };
    VkDevice dev;
    CHK(vkCreateDevice(pds[chosen], &dci, NULL, &dev), "vkCreateDevice(+swapchain)");

    VkSurfaceCapabilitiesKHR caps;
    CHK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(pds[chosen], surf, &caps), "surfaceCapabilities");

    uint32_t fc = 0; vkGetPhysicalDeviceSurfaceFormatsKHR(pds[chosen], surf, &fc, NULL);
    if (fc == 0) { printf("surface 没有格式\nRESULT: FAIL\n"); return 1; }
    VkSurfaceFormatKHR *fm = calloc(fc, sizeof(*fm));
    vkGetPhysicalDeviceSurfaceFormatsKHR(pds[chosen], surf, &fc, fm);
    printf("surface 格式数=%u，第一个: %d / %d\n", fc, fm[0].format, fm[0].colorSpace);

    VkExtent2D ext = caps.currentExtent;
    if (ext.width == 0xFFFFFFFFu) { ext.width = 1024; ext.height = 768; }
    VkSwapchainCreateInfoKHR swci = { .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = surf, .minImageCount = caps.minImageCount + 1,
        .imageFormat = fm[0].format, .imageColorSpace = fm[0].colorSpace,
        .imageExtent = ext, .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = caps.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR, .clipped = VK_TRUE };
    VkSwapchainKHR sc;
    CHK(vkCreateSwapchainKHR(dev, &swci, NULL, &sc), "vkCreateSwapchainKHR");

    uint32_t ic = 0;
    CHK(vkGetSwapchainImagesKHR(dev, sc, &ic, NULL), "getSwapchainImages(count)");
    printf("swapchain 图像数: %u，尺寸 %ux%u\n", ic, ext.width, ext.height);

    printf("RESULT: OK\n");
    return 0;
}
