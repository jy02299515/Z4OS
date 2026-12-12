/*
 * vk-icd-clamp.c —— Vulkan ICD 包装层：把 Mali blob 上报"真降级"到 1.1
 *
 * 背景：RK 的 g29p1 blob 上报 apiVersion=1.3.303，但缺 push_descriptor /
 * descriptor_indexing。新模拟器（ARMSX2 等）看到 1.3 就调用 1.2/1.3 路径 → 崩。
 * 改 ICD json 的 api_version 没用（只影响 loader↔ICD 协商，不改设备上报）。
 *
 * 本库作为 ICD 实现，内部转发到真实 blob，但做四件事：
 *   1. vkGetPhysicalDeviceProperties(2) → apiVersion 强制 1.1.0
 *      （Properties2 还会把 pNext 链里的 1.2/1.3 属性结构清零，避免应用读到半成品数据）
 *   2. vkGetPhysicalDeviceFeatures2 → 清零 1.2 / 1.3 特性结构（sType/pNext 保留）
 *   3. vkEnumerateDeviceExtensionProperties → 过滤掉"半实现/1.2+专属"扩展
 *      （默认保守名单；VK_WRAPPER_HIDE 可整体替换，VK_WRAPPER_HIDE_ADD 可追加）
 *   4. 1.2/1.3 的核心命令不需要我们返回 NULL —— 设备报 1.1 后 loader 自己就会返回
 *      NULL（实测：device apiVersion=1.1 时 vkCmdBeginRendering → NULL）
 *
 * 环境变量：
 *   Z4OS_VK_REAL_ICD   真实 ICD 路径（默认 /usr/lib/mali/g29p1/libmali.so.1）
 *   VK_WRAPPER_HIDE    逗号分隔的扩展名，**替换**默认隐藏名单
 *   VK_WRAPPER_HIDE_ADD  逗号分隔，在默认名单基础上追加
 *   VK_WRAPPER_VERBOSE=1  打印加载/过滤信息到 stderr
 *
 * 边界：本层不"创造"能力。缺 bindless 的应用会"干净地失败"（报不支持），
 *       而不是崩溃 —— 这正是我们要的。
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

typedef PFN_vkVoidFunction(VKAPI_PTR *PFN_gipa)(VkInstance, const char *);

static void *g_lib;
static PFN_gipa g_real_gipa;
static PFN_gipa g_real_pdpa;

static PFN_vkGetPhysicalDeviceProperties g_real_gdpp;
static PFN_vkGetPhysicalDeviceProperties2 g_real_gdpp2;
static PFN_vkGetPhysicalDeviceFeatures2 g_real_gdf2;
static PFN_vkEnumerateDeviceExtensionProperties g_real_edep;

/* ── 默认隐藏的扩展（半实现或 1.2+ 专属）───────────────── */
static const char *const k_hide_default[] = {
    "VK_EXT_descriptor_indexing",
    "VK_KHR_push_descriptor",
    "VK_EXT_descriptor_buffer",
    "VK_EXT_mutable_descriptor_type",
    "VK_EXT_attachment_feedback_loop_layout",
    "VK_EXT_attachment_feedback_loop_dynamic_state",
    "VK_EXT_rasterization_order_attachment_access",
    "VK_EXT_fragment_shader_interlock",
    "VK_KHR_dynamic_rendering",
    "VK_KHR_dynamic_rendering_local_read",
    "VK_KHR_synchronization2",
    "VK_KHR_copy_commands2",
    "VK_KHR_maintenance4",
    NULL,
};

static int verbose(void)
{
    const char *v = getenv("VK_WRAPPER_VERBOSE");
    return v && *v && *v != '0';
}

static void clamp_init(void)
{
    static int done;
    if (done)
        return;
    done = 1;

    const char *path = getenv("Z4OS_VK_REAL_ICD");
    if (!path || !*path)
        path = "/usr/lib/mali/g29p1/libmali.so.1";

    g_lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!g_lib) {
        fprintf(stderr, "[z4os-vkclamp] dlopen(%s) 失败: %s\n", path, dlerror());
        return;
    }
    g_real_gipa = (PFN_gipa)dlsym(g_lib, "vk_icdGetInstanceProcAddr");
    if (!g_real_gipa) {
        fprintf(stderr, "[z4os-vkclamp] %s 没有 vk_icdGetInstanceProcAddr\n", path);
        return;
    }
    g_real_pdpa = (PFN_gipa)dlsym(g_lib, "vk_icdGetPhysicalDeviceProcAddr");
    if (verbose())
        fprintf(stderr, "[z4os-vkclamp] 已加载真实 ICD: %s\n", path);
}

/* 判断名字是否在隐藏名单里 */
static int name_hidden(const char *name)
{
    const char *env_replace = getenv("VK_WRAPPER_HIDE");
    const char *env_add = getenv("VK_WRAPPER_HIDE_ADD");

    if (env_replace && *env_replace) {
        char buf[4096];
        snprintf(buf, sizeof(buf), "%s", env_replace);
        for (char *t = strtok(buf, ","); t; t = strtok(NULL, ","))
            if (!strcmp(t, name))
                return 1;
        return 0;
    }
    for (int i = 0; k_hide_default[i]; i++)
        if (!strcmp(k_hide_default[i], name))
            return 1;
    if (env_add && *env_add) {
        char buf[4096];
        snprintf(buf, sizeof(buf), "%s", env_add);
        for (char *t = strtok(buf, ","); t; t = strtok(NULL, ","))
            if (!strcmp(t, name))
                return 1;
    }
    return 0;
}

/* ── 1. Properties ────────────────────────────────────── */
static VKAPI_ATTR void VKAPI_CALL clamp_GetPhysicalDeviceProperties(
    VkPhysicalDevice pd, VkPhysicalDeviceProperties *props)
{
    g_real_gdpp(pd, props);
    props->apiVersion = VK_MAKE_API_VERSION(0, 1, 1, 0);
}

static VKAPI_ATTR void VKAPI_CALL clamp_GetPhysicalDeviceProperties2(
    VkPhysicalDevice pd, VkPhysicalDeviceProperties2 *props2)
{
    g_real_gdpp2(pd, props2);
    props2->properties.apiVersion = VK_MAKE_API_VERSION(0, 1, 1, 0);

    /* 清掉 pNext 里的 1.2 / 1.3 属性结构（只清载荷，保留 sType/pNext 链） */
    for (VkBaseOutStructure *b = (VkBaseOutStructure *)props2->pNext; b; b = b->pNext) {
        switch (b->sType) {
        case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES: {
            VkPhysicalDeviceVulkan12Properties *p = (void *)b;
            VkStructureType st = p->sType;
            void *nx = p->pNext;
            memset(p, 0, sizeof(*p));
            p->sType = st;
            p->pNext = nx;
            break;
        }
        case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_PROPERTIES: {
            VkPhysicalDeviceVulkan13Properties *p = (void *)b;
            VkStructureType st = p->sType;
            void *nx = p->pNext;
            memset(p, 0, sizeof(*p));
            p->sType = st;
            p->pNext = nx;
            break;
        }
        default:
            break;
        }
    }
}

/* ── 2. Features ──────────────────────────────────────── */
static VKAPI_ATTR void VKAPI_CALL clamp_GetPhysicalDeviceFeatures2(
    VkPhysicalDevice pd, VkPhysicalDeviceFeatures2 *f2)
{
    g_real_gdf2(pd, f2);

    for (VkBaseOutStructure *b = (VkBaseOutStructure *)f2->pNext; b; b = b->pNext) {
        switch (b->sType) {
        case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES: {
            VkPhysicalDeviceVulkan12Features *f = (void *)b;
            VkStructureType st = f->sType;
            void *nx = f->pNext;
            memset(f, 0, sizeof(*f));
            f->sType = st;
            f->pNext = nx;
            break;
        }
        case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES: {
            VkPhysicalDeviceVulkan13Features *f = (void *)b;
            VkStructureType st = f->sType;
            void *nx = f->pNext;
            memset(f, 0, sizeof(*f));
            f->sType = st;
            f->pNext = nx;
            break;
        }
        default:
            break;
        }
    }
}

/* ── 3. 扩展列表过滤 ──────────────────────────────────── */
static VkExtensionProperties *g_filtered;
static uint32_t g_filtered_count;
static VkPhysicalDevice g_filtered_for;

static int build_filtered(VkPhysicalDevice pd)
{
    if (g_filtered && g_filtered_for == pd)
        return 0;

    free(g_filtered);
    g_filtered = NULL;
    g_filtered_count = 0;
    g_filtered_for = pd;

    uint32_t n = 0;
    if (g_real_edep(pd, NULL, &n, NULL) != VK_SUCCESS || n == 0)
        return -1;
    VkExtensionProperties *all = calloc(n, sizeof(*all));
    if (!all)
        return -1;
    if (g_real_edep(pd, NULL, &n, all) != VK_SUCCESS) {
        free(all);
        return -1;
    }
    VkExtensionProperties *out = calloc(n, sizeof(*out));
    if (!out) {
        free(all);
        return -1;
    }
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (name_hidden(all[i].extensionName)) {
            if (verbose())
                fprintf(stderr, "[z4os-vkclamp] 隐藏扩展: %s\n", all[i].extensionName);
            continue;
        }
        out[k++] = all[i];
    }
    free(all);
    g_filtered = out;
    g_filtered_count = k;
    return 0;
}

static VKAPI_ATTR VkResult VKAPI_CALL clamp_EnumerateDeviceExtensionProperties(
    VkPhysicalDevice pd, const char *layer, uint32_t *count, VkExtensionProperties *props)
{
    if (layer && *layer) /* 层扩展不过滤 */
        return g_real_edep(pd, layer, count, props);

    if (build_filtered(pd) != 0)
        return g_real_edep(pd, layer, count, props);

    if (!props) {
        *count = g_filtered_count;
        return VK_SUCCESS;
    }
    uint32_t n = *count < g_filtered_count ? *count : g_filtered_count;
    memcpy(props, g_filtered, n * sizeof(*props));
    *count = n;
    return (n < g_filtered_count) ? VK_INCOMPLETE : VK_SUCCESS;
}

/* ── ICD 接口 ─────────────────────────────────────────── */
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(
    VkInstance instance, const char *name)
{
    clamp_init();
    if (!g_real_gipa || !name)
        return NULL;

    if (!strcmp(name, "vkGetPhysicalDeviceProperties")) {
        if (!g_real_gdpp)
            g_real_gdpp = (PFN_vkGetPhysicalDeviceProperties)(void *)g_real_gipa(instance, name);
        return g_real_gdpp ? (PFN_vkVoidFunction)clamp_GetPhysicalDeviceProperties : NULL;
    }
    if (!strcmp(name, "vkGetPhysicalDeviceProperties2") ||
        !strcmp(name, "vkGetPhysicalDeviceProperties2KHR")) {
        if (!g_real_gdpp2)
            g_real_gdpp2 = (PFN_vkGetPhysicalDeviceProperties2)(void *)g_real_gipa(instance, name);
        return g_real_gdpp2 ? (PFN_vkVoidFunction)clamp_GetPhysicalDeviceProperties2 : NULL;
    }
    if (!strcmp(name, "vkGetPhysicalDeviceFeatures2") ||
        !strcmp(name, "vkGetPhysicalDeviceFeatures2KHR")) {
        if (!g_real_gdf2)
            g_real_gdf2 = (PFN_vkGetPhysicalDeviceFeatures2)(void *)g_real_gipa(instance, name);
        return g_real_gdf2 ? (PFN_vkVoidFunction)clamp_GetPhysicalDeviceFeatures2 : NULL;
    }
    if (!strcmp(name, "vkEnumerateDeviceExtensionProperties")) {
        if (!g_real_edep)
            g_real_edep = (PFN_vkEnumerateDeviceExtensionProperties)(void *)g_real_gipa(instance, name);
        return g_real_edep ? (PFN_vkVoidFunction)clamp_EnumerateDeviceExtensionProperties : NULL;
    }
    return g_real_gipa(instance, name);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetPhysicalDeviceProcAddr(
    VkInstance instance, const char *name)
{
    clamp_init();
    return g_real_pdpa ? g_real_pdpa(instance, name) : NULL;
}

VKAPI_ATTR VkResult VKAPI_CALL vk_icdNegotiateLoaderICDInterfaceVersion(uint32_t *version)
{
    /* 只依赖 gIPA；声明 5，loader 会取 min(自己的版本, 5) */
    if (version && *version > 5)
        *version = 5;
    return VK_SUCCESS;
}
