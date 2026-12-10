#if defined(__unix__) || defined(__APPLE__)
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <dlfcn.h>
#endif

#include "fuel_ext.h"

#include <string.h>

/*
 * Header-free Vulkan 1.0 C-ABI subset so dynamic GPU capability queries compile
 * cleanly on any host (Termux ARM64, Linux CI, QEMU) without needing Vulkan SDK
 * headers installed at build time.
 */
typedef uint32_t FuelVkFlags;
typedef uint32_t FuelVkBool32;
typedef int32_t FuelVkResult;
typedef void (*FuelPFN_vkVoidFunction)(void);

typedef struct FuelVkApplicationInfo {
    uint32_t sType;
    const void *pNext;
    const char *pApplicationName;
    uint32_t applicationVersion;
    const char *pEngineName;
    uint32_t engineVersion;
    uint32_t apiVersion;
} FuelVkApplicationInfo;

typedef struct FuelVkInstanceCreateInfo {
    uint32_t sType;
    const void *pNext;
    FuelVkFlags flags;
    const FuelVkApplicationInfo *pApplicationInfo;
    uint32_t enabledLayerCount;
    const char *const *ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char *const *ppEnabledExtensionNames;
} FuelVkInstanceCreateInfo;

typedef struct FuelVkQueueFamilyProperties {
    FuelVkFlags queueFlags;
    uint32_t queueCount;
    uint32_t timestampValidBits;
    uint32_t minImageTransferGranularity[3];
} FuelVkQueueFamilyProperties;

static uint32_t read_u32_raw(const uint8_t *p) {
    uint32_t v = 0u;
    memcpy(&v, p, sizeof(v));
    return v;
}

#if defined(__unix__) || defined(__APPLE__)
typedef FuelPFN_vkVoidFunction (*PFN_vkGetInstanceProcAddr_t)(void *instance, const char *pName);
typedef FuelVkResult (*PFN_vkCreateInstance_t)(
    const FuelVkInstanceCreateInfo *pCreateInfo, const void *pAllocator, void **pInstance);
typedef void (*PFN_vkDestroyInstance_t)(void *instance, const void *pAllocator);
typedef FuelVkResult (*PFN_vkEnumeratePhysicalDevices_t)(
    void *instance, uint32_t *pPhysicalDeviceCount, void **pPhysicalDevices);
typedef void (*PFN_vkGetPhysicalDeviceProperties_t)(void *physicalDevice, void *pProperties);
typedef void (*PFN_vkGetPhysicalDeviceFeatures_t)(void *physicalDevice, void *pFeatures);
typedef void (*PFN_vkGetPhysicalDeviceQueueFamilyProperties_t)(
    void *physicalDevice, uint32_t *pQueueFamilyPropertyCount, FuelVkQueueFamilyProperties *pQueueFamilyProperties);

static FuelPFN_vkVoidFunction load_vk_proc(
    PFN_vkGetInstanceProcAddr_t gipa,
    void *instance,
    const char *name
) {
    return gipa(instance, name);
}
#endif

bool fuel_vulkan_probe_device(FuelVulkanDeviceInfo *out_info) {
    if (!out_info) {
        return false;
    }
    memset(out_info, 0, sizeof(*out_info));

#if defined(__unix__) || defined(__APPLE__)
    static const char *const kLibs[] = {"libvulkan.so.1", "libvulkan.so"};
    void *lib = NULL;
    for (size_t i = 0; i < sizeof(kLibs) / sizeof(kLibs[0]); ++i) {
        lib = dlopen(kLibs[i], RTLD_LAZY | RTLD_LOCAL);
        if (lib) {
            break;
        }
    }
    if (!lib) {
        return false;
    }
    out_info->loader_opened = true;

    union {
        void *obj;
        PFN_vkGetInstanceProcAddr_t fn;
    } sym;
    sym.obj = dlsym(lib, "vkGetInstanceProcAddr");
    if (!sym.fn) {
        dlclose(lib);
        return false;
    }

    PFN_vkCreateInstance_t pfn_create = NULL;
    {
        FuelPFN_vkVoidFunction f = load_vk_proc(sym.fn, NULL, "vkCreateInstance");
        memcpy(&pfn_create, &f, sizeof(f));
    }
    if (!pfn_create) {
        dlclose(lib);
        return false;
    }

    FuelVkApplicationInfo app;
    memset(&app, 0, sizeof(app));
    app.sType = 0u; /* VK_STRUCTURE_TYPE_APPLICATION_INFO */
    app.pApplicationName = "FUEL_Portable";
    app.applicationVersion = 1u;
    app.pEngineName = "fuel_core";
    app.engineVersion = 1u;
    app.apiVersion = (1u << 22); /* VK_API_VERSION_1_0 */

    FuelVkInstanceCreateInfo ici;
    memset(&ici, 0, sizeof(ici));
    ici.sType = 1u; /* VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO */
    ici.pApplicationInfo = &app;

    void *instance = NULL;
    if (pfn_create(&ici, NULL, &instance) != 0 || !instance) {
        dlclose(lib);
        return false;
    }
    out_info->instance_created = true;

    PFN_vkDestroyInstance_t pfn_destroy = NULL;
    PFN_vkEnumeratePhysicalDevices_t pfn_enum = NULL;
    PFN_vkGetPhysicalDeviceProperties_t pfn_props = NULL;
    PFN_vkGetPhysicalDeviceFeatures_t pfn_feats = NULL;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties_t pfn_qfam = NULL;

    {
        FuelPFN_vkVoidFunction f;
        f = load_vk_proc(sym.fn, instance, "vkDestroyInstance");
        memcpy(&pfn_destroy, &f, sizeof(f));
        f = load_vk_proc(sym.fn, instance, "vkEnumeratePhysicalDevices");
        memcpy(&pfn_enum, &f, sizeof(f));
        f = load_vk_proc(sym.fn, instance, "vkGetPhysicalDeviceProperties");
        memcpy(&pfn_props, &f, sizeof(f));
        f = load_vk_proc(sym.fn, instance, "vkGetPhysicalDeviceFeatures");
        memcpy(&pfn_feats, &f, sizeof(f));
        f = load_vk_proc(sym.fn, instance, "vkGetPhysicalDeviceQueueFamilyProperties");
        memcpy(&pfn_qfam, &f, sizeof(f));
    }

    if (pfn_enum && pfn_props && pfn_feats) {
        uint32_t dev_count = 0u;
        if (pfn_enum(instance, &dev_count, NULL) == 0 && dev_count > 0u) {
            void *devs[8];
            uint32_t cap = dev_count > 8u ? 8u : dev_count;
            if (pfn_enum(instance, &cap, devs) == 0 && cap > 0u) {
                out_info->device_found = true;
                out_info->device_count = dev_count;

                /* Generous buffer guarantees ABI safety across Vulkan limits struct sizes. */
                uint8_t props_buf[2048];
                memset(props_buf, 0, sizeof(props_buf));
                pfn_props(devs[0], props_buf);

                out_info->api_version = read_u32_raw(props_buf + 0u);
                out_info->driver_version = read_u32_raw(props_buf + 4u);
                out_info->vendor_id = read_u32_raw(props_buf + 8u);
                out_info->device_id = read_u32_raw(props_buf + 12u);
                out_info->device_type = read_u32_raw(props_buf + 16u);
                memcpy(out_info->device_name, props_buf + 20u, sizeof(out_info->device_name) - 1u);
                out_info->device_name[sizeof(out_info->device_name) - 1u] = '\0';

                FuelVkBool32 feats[64];
                memset(feats, 0, sizeof(feats));
                pfn_feats(devs[0], feats);
                out_info->supports_anisotropy = feats[19] != 0u;
                out_info->supports_etc2 = feats[20] != 0u;
                out_info->supports_astc_ldr = feats[21] != 0u;
                out_info->supports_bc = feats[22] != 0u;

                if (pfn_qfam) {
                    uint32_t qcount = 0u;
                    pfn_qfam(devs[0], &qcount, NULL);
                    if (qcount > 0u) {
                        FuelVkQueueFamilyProperties qfams[16];
                        uint32_t qcap = qcount > 16u ? 16u : qcount;
                        pfn_qfam(devs[0], &qcap, qfams);
                        for (uint32_t q = 0u; q < qcap; ++q) {
                            if ((qfams[q].queueFlags & 0x1u) != 0u) { /* VK_QUEUE_GRAPHICS_BIT */
                                out_info->graphics_queue_count += qfams[q].queueCount;
                            }
                        }
                    }
                }
            }
        }
    }

    if (pfn_destroy) {
        pfn_destroy(instance, NULL);
    }
    dlclose(lib);
    return out_info->device_found;
#else
    return false;
#endif
}
