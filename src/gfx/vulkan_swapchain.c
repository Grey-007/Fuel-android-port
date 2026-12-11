#if defined(__unix__) || defined(__APPLE__)
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <dlfcn.h>
#endif

#include "fuel_vk_swapchain.h"

#include <string.h>

typedef uint32_t VkFlags;
typedef uint32_t VkBool32;
typedef int32_t VkResult;
typedef void (*PFN_VkVoid)(void);

typedef struct VkAppInfoABI {
    uint32_t sType;
    const void *pNext;
    const char *pApplicationName;
    uint32_t applicationVersion;
    const char *pEngineName;
    uint32_t engineVersion;
    uint32_t apiVersion;
} VkAppInfoABI;

typedef struct VkInstCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    const VkAppInfoABI *pApplicationInfo;
    uint32_t enabledLayerCount;
    const char *const *ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char *const *ppEnabledExtensionNames;
} VkInstCreateABI;

typedef struct VkAndroidSurfCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    void *window;
} VkAndroidSurfCreateABI;

typedef struct VkQueueFamPropsABI {
    VkFlags queueFlags;
    uint32_t queueCount;
    uint32_t timestampValidBits;
    uint32_t minImageTransferGranularity[3];
} VkQueueFamPropsABI;

typedef struct VkDevQueueCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t queueFamilyIndex;
    uint32_t queueCount;
    const float *pQueuePriorities;
} VkDevQueueCreateABI;

typedef struct VkDevCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t queueCreateInfoCount;
    const VkDevQueueCreateABI *pQueueCreateInfos;
    uint32_t enabledLayerCount;
    const char *const *ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char *const *ppEnabledExtensionNames;
    const void *pEnabledFeatures;
} VkDevCreateABI;

typedef struct VkSurfFormatABI {
    uint32_t format;
    uint32_t colorSpace;
} VkSurfFormatABI;

typedef struct VkSwapCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint64_t surface;
    uint32_t minImageCount;
    uint32_t imageFormat;
    uint32_t imageColorSpace;
    uint32_t extent_w;
    uint32_t extent_h;
    uint32_t imageArrayLayers;
    VkFlags imageUsage;
    uint32_t imageSharingMode;
    uint32_t queueFamilyIndexCount;
    const uint32_t *pQueueFamilyIndices;
    uint32_t preTransform;
    uint32_t compositeAlpha;
    uint32_t presentMode;
    VkBool32 clipped;
    uint64_t oldSwapchain;
} VkSwapCreateABI;

typedef struct VkImageViewCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint64_t image;
    uint32_t viewType;
    uint32_t format;
    uint32_t components[4];
    uint32_t aspectMask;
    uint32_t baseMipLevel;
    uint32_t levelCount;
    uint32_t baseArrayLayer;
    uint32_t layerCount;
} VkImageViewCreateABI;

typedef struct VkAttachDescABI {
    VkFlags flags;
    uint32_t format;
    uint32_t samples;
    uint32_t loadOp;
    uint32_t storeOp;
    uint32_t stencilLoadOp;
    uint32_t stencilStoreOp;
    uint32_t initialLayout;
    uint32_t finalLayout;
} VkAttachDescABI;

typedef struct VkAttachRefABI {
    uint32_t attachment;
    uint32_t layout;
} VkAttachRefABI;

typedef struct VkSubpassDescABI {
    VkFlags flags;
    uint32_t pipelineBindPoint;
    uint32_t inputAttachmentCount;
    const VkAttachRefABI *pInputAttachments;
    uint32_t colorAttachmentCount;
    const VkAttachRefABI *pColorAttachments;
    const VkAttachRefABI *pResolveAttachments;
    const VkAttachRefABI *pDepthStencilAttachment;
    uint32_t preserveAttachmentCount;
    const uint32_t *pPreserveAttachments;
} VkSubpassDescABI;

typedef struct VkSubpassDepABI {
    uint32_t srcSubpass;
    uint32_t dstSubpass;
    VkFlags srcStageMask;
    VkFlags dstStageMask;
    VkFlags srcAccessMask;
    VkFlags dstAccessMask;
    VkFlags dependencyFlags;
} VkSubpassDepABI;

typedef struct VkRenderPassCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t attachmentCount;
    const VkAttachDescABI *pAttachments;
    uint32_t subpassCount;
    const VkSubpassDescABI *pSubpasses;
    uint32_t dependencyCount;
    const VkSubpassDepABI *pDependencies;
} VkRenderPassCreateABI;

typedef struct VkFbCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint64_t renderPass;
    uint32_t attachmentCount;
    const uint64_t *pAttachments;
    uint32_t width;
    uint32_t height;
    uint32_t layers;
} VkFbCreateABI;

typedef struct VkCmdPoolCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t queueFamilyIndex;
} VkCmdPoolCreateABI;

typedef struct VkCmdBufAllocABI {
    uint32_t sType;
    const void *pNext;
    uint64_t commandPool;
    uint32_t level;
    uint32_t commandBufferCount;
} VkCmdBufAllocABI;

typedef struct VkSimpleCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
} VkSimpleCreateABI;

typedef struct VkCmdBeginABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    const void *pInheritanceInfo;
} VkCmdBeginABI;

typedef struct VkClearColorABI {
    float float32[4];
} VkClearColorABI;

typedef struct VkRpBeginABI {
    uint32_t sType;
    const void *pNext;
    uint64_t renderPass;
    uint64_t framebuffer;
    int32_t off_x;
    int32_t off_y;
    uint32_t ext_w;
    uint32_t ext_h;
    uint32_t clearValueCount;
    const VkClearColorABI *pClearValues;
} VkRpBeginABI;

typedef struct VkSubmitABI {
    uint32_t sType;
    const void *pNext;
    uint32_t waitSemaphoreCount;
    const uint64_t *pWaitSemaphores;
    const VkFlags *pWaitDstStageMask;
    uint32_t commandBufferCount;
    void *const *pCommandBuffers;
    uint32_t signalSemaphoreCount;
    const uint64_t *pSignalSemaphores;
} VkSubmitABI;

typedef struct VkPresentABI {
    uint32_t sType;
    const void *pNext;
    uint32_t waitSemaphoreCount;
    const uint64_t *pWaitSemaphores;
    uint32_t swapchainCount;
    const uint64_t *pSwapchains;
    const uint32_t *pImageIndices;
    VkResult *pResults;
} VkPresentABI;

#if defined(__unix__) || defined(__APPLE__)
typedef PFN_VkVoid (*PFN_GIPA)(void *inst, const char *name);
typedef PFN_VkVoid (*PFN_GDPA)(void *dev, const char *name);
typedef VkResult (*PFN_CreateInst)(const VkInstCreateABI *, const void *, void **);
typedef void (*PFN_DestroyInst)(void *, const void *);
typedef VkResult (*PFN_EnumPhys)(void *, uint32_t *, void **);
typedef void (*PFN_GetPhysProps)(void *, void *);
typedef void (*PFN_GetPhysQ)(void *, uint32_t *, VkQueueFamPropsABI *);
typedef VkResult (*PFN_CreateAndroidSurf)(void *, const VkAndroidSurfCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroySurf)(void *, uint64_t, const void *);
typedef VkResult (*PFN_GetSurfSupport)(void *, uint32_t, uint64_t, VkBool32 *);
typedef VkResult (*PFN_GetSurfCaps)(void *, uint64_t, void *);
typedef VkResult (*PFN_GetSurfFormats)(void *, uint64_t, uint32_t *, VkSurfFormatABI *);
typedef VkResult (*PFN_GetSurfModes)(void *, uint64_t, uint32_t *, uint32_t *);
typedef VkResult (*PFN_CreateDev)(void *, const VkDevCreateABI *, const void *, void **);
typedef void (*PFN_DestroyDev)(void *, const void *);
typedef void (*PFN_GetDevQ)(void *, uint32_t, uint32_t, void **);
typedef VkResult (*PFN_DevWaitIdle)(void *);
typedef VkResult (*PFN_CreateSwap)(void *, const VkSwapCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroySwap)(void *, uint64_t, const void *);
typedef VkResult (*PFN_GetSwapImages)(void *, uint64_t, uint32_t *, uint64_t *);
typedef VkResult (*PFN_CreateView)(void *, const VkImageViewCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyView)(void *, uint64_t, const void *);
typedef VkResult (*PFN_CreateRP)(void *, const VkRenderPassCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyRP)(void *, uint64_t, const void *);
typedef VkResult (*PFN_CreateFB)(void *, const VkFbCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyFB)(void *, uint64_t, const void *);
typedef VkResult (*PFN_CreateCmdPool)(void *, const VkCmdPoolCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyCmdPool)(void *, uint64_t, const void *);
typedef VkResult (*PFN_AllocCmdBufs)(void *, const VkCmdBufAllocABI *, void **);
typedef VkResult (*PFN_CreateSem)(void *, const VkSimpleCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroySem)(void *, uint64_t, const void *);
typedef VkResult (*PFN_CreateFence)(void *, const VkSimpleCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyFence)(void *, uint64_t, const void *);
typedef VkResult (*PFN_WaitFences)(void *, uint32_t, const uint64_t *, VkBool32, uint64_t);
typedef VkResult (*PFN_ResetFences)(void *, uint32_t, const uint64_t *);
typedef VkResult (*PFN_AcquireImg)(void *, uint64_t, uint64_t, uint64_t, uint64_t, uint32_t *);
typedef VkResult (*PFN_ResetCmdBuf)(void *, VkFlags);
typedef VkResult (*PFN_BeginCmdBuf)(void *, const VkCmdBeginABI *);
typedef VkResult (*PFN_EndCmdBuf)(void *);
typedef void (*PFN_CmdBeginRP)(void *, const VkRpBeginABI *, uint32_t);
typedef void (*PFN_CmdEndRP)(void *);
typedef VkResult (*PFN_QueueSubmit)(void *, uint32_t, const VkSubmitABI *, uint64_t);
typedef VkResult (*PFN_QueuePresent)(void *, const VkPresentABI *);

static void load_iproc(const FuelVkRenderer *vk, const char *name, void *fn_out) {
    PFN_GIPA gipa = NULL;
    memcpy(&gipa, &vk->vk_get_instance_proc_addr, sizeof(gipa));
    PFN_VkVoid fn = gipa ? gipa(vk->instance, name) : NULL;
    memcpy(fn_out, &fn, sizeof(fn));
}

static void load_dproc(const FuelVkRenderer *vk, const char *name, void *fn_out) {
    PFN_GDPA gdpa = NULL;
    memcpy(&gdpa, &vk->vk_get_device_proc_addr, sizeof(gdpa));
    PFN_VkVoid fn = (gdpa && vk->device) ? gdpa(vk->device, name) : NULL;
    memcpy(fn_out, &fn, sizeof(fn));
}

void fuel_vk_get_iproc(const FuelVkRenderer *vk, const char *name, void *fn_out) {
    if (!vk || !name || !fn_out) {
        return;
    }
    load_iproc(vk, name, fn_out);
}

void fuel_vk_get_dproc(const FuelVkRenderer *vk, const char *name, void *fn_out) {
    if (!vk || !name || !fn_out) {
        return;
    }
    load_dproc(vk, name, fn_out);
}

static void destroy_swapchain_objects(FuelVkRenderer *vk) {
    if (!vk || !vk->device) {
        return;
    }
    PFN_DevWaitIdle pfn_idle = NULL;
    PFN_DestroyFB pfn_dfb = NULL;
    PFN_DestroyRP pfn_drp = NULL;
    PFN_DestroyView pfn_dv = NULL;
    PFN_DestroySwap pfn_ds = NULL;
    load_dproc(vk, "vkDeviceWaitIdle", &pfn_idle);
    load_dproc(vk, "vkDestroyFramebuffer", &pfn_dfb);
    load_dproc(vk, "vkDestroyRenderPass", &pfn_drp);
    load_dproc(vk, "vkDestroyImageView", &pfn_dv);
    load_dproc(vk, "vkDestroySwapchainKHR", &pfn_ds);

    if (pfn_idle) {
        (void)pfn_idle(vk->device);
    }
    for (uint32_t i = 0u; i < vk->acquired_images; ++i) {
        if (vk->framebuffers[i] && pfn_dfb) {
            pfn_dfb(vk->device, vk->framebuffers[i], NULL);
            vk->framebuffers[i] = 0u;
        }
        if (vk->swap_views[i] && pfn_dv) {
            pfn_dv(vk->device, vk->swap_views[i], NULL);
            vk->swap_views[i] = 0u;
        }
    }
    if (vk->render_pass && pfn_drp) {
        pfn_drp(vk->device, vk->render_pass, NULL);
        vk->render_pass = 0u;
    }
    if (vk->swapchain && pfn_ds) {
        pfn_ds(vk->device, vk->swapchain, NULL);
        vk->swapchain = 0u;
    }
    vk->acquired_images = 0u;
    vk->stats.has_swapchain = false;
}

static bool create_swapchain_objects(
    FuelVkRenderer *vk,
    uint32_t width,
    uint32_t height,
    uint32_t target_hz
) {
    PFN_GetSurfCaps pfn_caps = NULL;
    PFN_GetSurfFormats pfn_fmts = NULL;
    PFN_GetSurfModes pfn_modes = NULL;
    PFN_CreateSwap pfn_cswap = NULL;
    PFN_GetSwapImages pfn_imgs = NULL;
    PFN_CreateView pfn_cview = NULL;
    PFN_CreateRP pfn_crp = NULL;
    PFN_CreateFB pfn_cfb = NULL;
    PFN_AllocCmdBufs pfn_alloc = NULL;

    load_iproc(vk, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR", &pfn_caps);
    load_iproc(vk, "vkGetPhysicalDeviceSurfaceFormatsKHR", &pfn_fmts);
    load_iproc(vk, "vkGetPhysicalDeviceSurfacePresentModesKHR", &pfn_modes);
    load_dproc(vk, "vkCreateSwapchainKHR", &pfn_cswap);
    load_dproc(vk, "vkGetSwapchainImagesKHR", &pfn_imgs);
    load_dproc(vk, "vkCreateImageView", &pfn_cview);
    load_dproc(vk, "vkCreateRenderPass", &pfn_crp);
    load_dproc(vk, "vkCreateFramebuffer", &pfn_cfb);
    load_dproc(vk, "vkAllocateCommandBuffers", &pfn_alloc);

    if (!pfn_caps || !pfn_fmts || !pfn_cswap || !pfn_imgs || !pfn_cview || !pfn_crp || !pfn_cfb || !pfn_alloc) {
        return false;
    }

    uint32_t caps[16];
    memset(caps, 0, sizeof(caps));
    if (pfn_caps(vk->phys_device, vk->surface, caps) != 0) {
        return false;
    }
    uint32_t min_img = caps[0];
    uint32_t max_img = caps[1];
    uint32_t cur_w = caps[2];
    uint32_t cur_h = caps[3];
    uint32_t min_w = caps[4];
    uint32_t min_h = caps[5];
    uint32_t max_w = caps[6];
    uint32_t max_h = caps[7];
    uint32_t sup_transforms = caps[9];
    uint32_t cur_transform = caps[10] ? caps[10] : 1u;
    if (sup_transforms != 0u && (cur_transform & sup_transforms) == 0u) {
        cur_transform = 1u;
    }

    uint32_t ext_w = (cur_w != 0xFFFFFFFFu && cur_w > 0u) ? cur_w : width;
    uint32_t ext_h = (cur_h != 0xFFFFFFFFu && cur_h > 0u) ? cur_h : height;
    if (min_w > 0u && ext_w < min_w) ext_w = min_w;
    if (max_w > 0u && ext_w > max_w) ext_w = max_w;
    if (min_h > 0u && ext_h < min_h) ext_h = min_h;
    if (max_h > 0u && ext_h > max_h) ext_h = max_h;

    uint32_t sup_alpha = caps[11];
    uint32_t chosen_alpha = 1u; /* OPAQUE fallback */
    static const uint32_t kAlphaOrder[4] = {1u, 8u, 2u, 4u}; /* OPAQUE, INHERIT, PRE_MUL, POST_MUL */
    for (size_t i = 0u; i < 4u; ++i) {
        if ((sup_alpha & kAlphaOrder[i]) != 0u) {
            chosen_alpha = kAlphaOrder[i];
            break;
        }
    }

    uint32_t desired_imgs = min_img + 1u;
    if (max_img > 0u && desired_imgs > max_img) {
        desired_imgs = max_img;
    }
    if (desired_imgs > 8u) {
        desired_imgs = 8u;
    }

    uint32_t fmt_count = 0u;
    VkSurfFormatABI fmts[16];
    uint32_t chosen_fmt = 37u; /* VK_FORMAT_R8G8B8A8_UNORM */
    uint32_t chosen_cs = 0u;
    if (pfn_fmts(vk->phys_device, vk->surface, &fmt_count, NULL) == 0 && fmt_count > 0u) {
        uint32_t cap = fmt_count > 16u ? 16u : fmt_count;
        if (pfn_fmts(vk->phys_device, vk->surface, &cap, fmts) == 0 && cap > 0u) {
            chosen_fmt = fmts[0].format;
            chosen_cs = fmts[0].colorSpace;
            for (uint32_t i = 0u; i < cap; ++i) {
                if (fmts[i].format == 37u || fmts[i].format == 44u) {
                    chosen_fmt = fmts[i].format;
                    chosen_cs = fmts[i].colorSpace;
                    break;
                }
            }
        }
    }

    /* FIFO_KHR (2) preserves deterministic frame pacing & battery/thermals on Adreno 650. */
    uint32_t present_mode = 2u;
    if (target_hz >= 120u && pfn_modes) {
        uint32_t mcount = 0u;
        uint32_t modes[8];
        if (pfn_modes(vk->phys_device, vk->surface, &mcount, NULL) == 0 && mcount > 0u) {
            uint32_t mcap = mcount > 8u ? 8u : mcount;
            if (pfn_modes(vk->phys_device, vk->surface, &mcap, modes) == 0) {
                for (uint32_t i = 0u; i < mcap; ++i) {
                    if (modes[i] == 1u) { /* VK_PRESENT_MODE_MAILBOX_KHR */
                        present_mode = 1u;
                        break;
                    }
                }
            }
        }
    }

    VkSwapCreateABI sci;
    memset(&sci, 0, sizeof(sci));
    sci.sType = 1000001000u; /* VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR */
    sci.surface = vk->surface;
    sci.minImageCount = desired_imgs;
    sci.imageFormat = chosen_fmt;
    sci.imageColorSpace = chosen_cs;
    sci.extent_w = ext_w;
    sci.extent_h = ext_h;
    sci.imageArrayLayers = 1u;
    sci.imageUsage = 0x10u; /* VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT */
    sci.preTransform = cur_transform;
    sci.compositeAlpha = chosen_alpha;
    sci.presentMode = present_mode;
    sci.clipped = 1u;

    if (pfn_cswap(vk->device, &sci, NULL, &vk->swapchain) != 0) {
        return false;
    }

    uint32_t img_count = 0u;
    if (pfn_imgs(vk->device, vk->swapchain, &img_count, NULL) != 0 || img_count == 0u) {
        destroy_swapchain_objects(vk);
        return false;
    }
    if (img_count > 8u) img_count = 8u;
    if (pfn_imgs(vk->device, vk->swapchain, &img_count, vk->swap_images) != 0) {
        destroy_swapchain_objects(vk);
        return false;
    }
    vk->acquired_images = img_count;

    for (uint32_t i = 0u; i < img_count; ++i) {
        VkImageViewCreateABI vci;
        memset(&vci, 0, sizeof(vci));
        vci.sType = 15u; /* VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO */
        vci.image = vk->swap_images[i];
        vci.viewType = 1u; /* VK_IMAGE_VIEW_TYPE_2D */
        vci.format = chosen_fmt;
        vci.aspectMask = 1u; /* VK_IMAGE_ASPECT_COLOR_BIT */
        vci.levelCount = 1u;
        vci.layerCount = 1u;
        if (pfn_cview(vk->device, &vci, NULL, &vk->swap_views[i]) != 0) {
            destroy_swapchain_objects(vk);
            return false;
        }
    }

    /* Single-subpass TBDR render pass: LOAD_OP_CLEAR avoids GMEM tile reads on Adreno 650. */
    VkAttachDescABI att;
    memset(&att, 0, sizeof(att));
    att.format = chosen_fmt;
    att.samples = 1u;
    att.loadOp = 1u;        /* VK_ATTACHMENT_LOAD_OP_CLEAR */
    att.storeOp = 0u;       /* VK_ATTACHMENT_STORE_OP_STORE */
    att.stencilLoadOp = 2u; /* VK_ATTACHMENT_LOAD_OP_DONT_CARE */
    att.stencilStoreOp = 1u;/* VK_ATTACHMENT_STORE_OP_DONT_CARE */
    att.finalLayout = 1000001002u; /* VK_IMAGE_LAYOUT_PRESENT_SRC_KHR */

    VkAttachRefABI cref = {0u, 2u}; /* VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL */
    VkSubpassDescABI sub;
    memset(&sub, 0, sizeof(sub));
    sub.colorAttachmentCount = 1u;
    sub.pColorAttachments = &cref;

    VkSubpassDepABI dep;
    memset(&dep, 0, sizeof(dep));
    dep.srcSubpass = 0xFFFFFFFFu;
    dep.dstSubpass = 0u;
    dep.srcStageMask = 0x400u; /* VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT */
    dep.dstStageMask = 0x400u;
    dep.dstAccessMask = 0x100u; /* VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT */

    VkRenderPassCreateABI rpi;
    memset(&rpi, 0, sizeof(rpi));
    rpi.sType = 38u;
    rpi.attachmentCount = 1u;
    rpi.pAttachments = &att;
    rpi.subpassCount = 1u;
    rpi.pSubpasses = &sub;
    rpi.dependencyCount = 1u;
    rpi.pDependencies = &dep;
    if (pfn_crp(vk->device, &rpi, NULL, &vk->render_pass) != 0) {
        destroy_swapchain_objects(vk);
        return false;
    }

    for (uint32_t i = 0u; i < img_count; ++i) {
        VkFbCreateABI fci;
        memset(&fci, 0, sizeof(fci));
        fci.sType = 37u;
        fci.renderPass = vk->render_pass;
        fci.attachmentCount = 1u;
        fci.pAttachments = &vk->swap_views[i];
        fci.width = ext_w;
        fci.height = ext_h;
        fci.layers = 1u;
        if (pfn_cfb(vk->device, &fci, NULL, &vk->framebuffers[i]) != 0) {
            destroy_swapchain_objects(vk);
            return false;
        }
    }

    VkCmdBufAllocABI cbai;
    memset(&cbai, 0, sizeof(cbai));
    cbai.sType = 40u;
    cbai.commandPool = vk->cmd_pool;
    cbai.commandBufferCount = img_count;
    if (pfn_alloc(vk->device, &cbai, vk->cmd_buffers) != 0) {
        destroy_swapchain_objects(vk);
        return false;
    }

    vk->stats.has_swapchain = true;
    vk->stats.tbdr_load_op_clear = true;
    vk->stats.vk_format = chosen_fmt;
    vk->stats.color_space = chosen_cs;
    vk->stats.present_mode = present_mode;
    vk->stats.extent_w = ext_w;
    vk->stats.extent_h = ext_h;
    vk->stats.image_count = img_count;
    return true;
}
#endif

bool fuel_vk_renderer_init(
    FuelVkRenderer *vk,
    void *native_window,
    uint32_t width,
    uint32_t height,
    uint32_t target_hz
) {
    if (!vk) {
        return false;
    }
    memset(vk, 0, sizeof(*vk));
    vk->native_window = native_window;

#if defined(__unix__) || defined(__APPLE__)
    static const char *const kLibs[] = {"libvulkan.so.1", "libvulkan.so"};
    for (size_t i = 0u; i < sizeof(kLibs) / sizeof(kLibs[0]); ++i) {
        vk->loader_lib = dlopen(kLibs[i], RTLD_LAZY | RTLD_LOCAL);
        if (vk->loader_lib) {
            break;
        }
    }
    if (!vk->loader_lib) {
        return false;
    }
    vk->stats.loader_opened = true;
    vk->vk_get_instance_proc_addr = dlsym(vk->loader_lib, "vkGetInstanceProcAddr");
    if (!vk->vk_get_instance_proc_addr) {
        fuel_vk_renderer_destroy(vk);
        return false;
    }

    PFN_GIPA gipa = NULL;
    memcpy(&gipa, &vk->vk_get_instance_proc_addr, sizeof(gipa));
    PFN_CreateInst pfn_cinst = NULL;
    {
        PFN_VkVoid f = gipa(NULL, "vkCreateInstance");
        memcpy(&pfn_cinst, &f, sizeof(f));
    }
    if (!pfn_cinst) {
        fuel_vk_renderer_destroy(vk);
        return false;
    }

    const char *inst_exts[2] = {"VK_KHR_surface", "VK_KHR_android_surface"};
    VkAppInfoABI app;
    memset(&app, 0, sizeof(app));
    app.pApplicationName = "FUEL_Portable";
    app.applicationVersion = 1u;
    app.pEngineName = "fuel_core";
    app.engineVersion = 1u;
    app.apiVersion = (1u << 22);

    VkInstCreateABI ici;
    memset(&ici, 0, sizeof(ici));
    ici.sType = 1u;
    ici.pApplicationInfo = &app;
#ifdef __ANDROID__
    if (native_window != NULL) {
        ici.enabledExtensionCount = 2u;
        ici.ppEnabledExtensionNames = inst_exts;
    }
#else
    (void)inst_exts;
#endif

    if (pfn_cinst(&ici, NULL, &vk->instance) != 0 || !vk->instance) {
        fuel_vk_renderer_destroy(vk);
        return false;
    }
    vk->stats.instance_created = true;

    PFN_EnumPhys pfn_enum = NULL;
    PFN_GetPhysProps pfn_props = NULL;
    PFN_GetPhysQ pfn_qf = NULL;
    load_iproc(vk, "vkEnumeratePhysicalDevices", &pfn_enum);
    load_iproc(vk, "vkGetPhysicalDeviceProperties", &pfn_props);
    load_iproc(vk, "vkGetPhysicalDeviceQueueFamilyProperties", &pfn_qf);

    uint32_t dev_cnt = 0u;
    void *devs[8];
    if (!pfn_enum || pfn_enum(vk->instance, &dev_cnt, NULL) != 0 || dev_cnt == 0u) {
        return true; /* Loader/instance up; no hardware ICD (CI/headless safe). */
    }
    uint32_t cap = dev_cnt > 8u ? 8u : dev_cnt;
    if (pfn_enum(vk->instance, &cap, devs) != 0 || cap == 0u) {
        return true;
    }
    vk->phys_device = devs[0];
    if (pfn_props) {
        uint8_t pbuf[2048];
        memset(pbuf, 0, sizeof(pbuf));
        pfn_props(vk->phys_device, pbuf);
        memcpy(vk->stats.device_name, pbuf + 20u, sizeof(vk->stats.device_name) - 1u);
    }

#ifdef __ANDROID__
    if (native_window != NULL) {
        PFN_CreateAndroidSurf pfn_asurf = NULL;
        load_iproc(vk, "vkCreateAndroidSurfaceKHR", &pfn_asurf);
        if (pfn_asurf) {
            VkAndroidSurfCreateABI asci;
            memset(&asci, 0, sizeof(asci));
            asci.sType = 1000008000u;
            asci.window = native_window;
            if (pfn_asurf(vk->instance, &asci, NULL, &vk->surface) == 0 && vk->surface != 0u) {
                vk->stats.has_surface = true;
            }
        }
    }
#endif

    uint32_t qcnt = 0u;
    uint32_t chosen_q = 0u;
    bool q_found = false;
    if (pfn_qf) {
        pfn_qf(vk->phys_device, &qcnt, NULL);
    }
    if (qcnt > 0u) {
        VkQueueFamPropsABI qfams[16];
        uint32_t qcap = qcnt > 16u ? 16u : qcnt;
        pfn_qf(vk->phys_device, &qcap, qfams);
        PFN_GetSurfSupport pfn_ssup = NULL;
        load_iproc(vk, "vkGetPhysicalDeviceSurfaceSupportKHR", &pfn_ssup);

        for (uint32_t i = 0u; i < qcap; ++i) {
            if ((qfams[i].queueFlags & 0x1u) == 0u) {
                continue;
            }
            VkBool32 present_ok = 1u;
            if (vk->stats.has_surface && pfn_ssup) {
                (void)pfn_ssup(vk->phys_device, i, vk->surface, &present_ok);
            }
            if (present_ok) {
                chosen_q = i;
                q_found = true;
                break;
            }
        }
    }
    if (!q_found) {
        return true;
    }
    vk->stats.graphics_queue_family = chosen_q;

    PFN_CreateDev pfn_cdev = NULL;
    load_iproc(vk, "vkCreateDevice", &pfn_cdev);
    load_iproc(vk, "vkGetDeviceProcAddr", &vk->vk_get_device_proc_addr);
    if (!pfn_cdev || !vk->vk_get_device_proc_addr) {
        return true;
    }

    float qprio = 1.0f;
    VkDevQueueCreateABI dqci;
    memset(&dqci, 0, sizeof(dqci));
    dqci.sType = 2u;
    dqci.queueFamilyIndex = chosen_q;
    dqci.queueCount = 1u;
    dqci.pQueuePriorities = &qprio;

    const char *dev_exts[1] = {"VK_KHR_swapchain"};
    VkDevCreateABI dci;
    memset(&dci, 0, sizeof(dci));
    dci.sType = 3u;
    dci.queueCreateInfoCount = 1u;
    dci.pQueueCreateInfos = &dqci;
    if (vk->stats.has_surface) {
        dci.enabledExtensionCount = 1u;
        dci.ppEnabledExtensionNames = dev_exts;
    }

    if (pfn_cdev(vk->phys_device, &dci, NULL, &vk->device) != 0 || !vk->device) {
        return true;
    }
    vk->stats.has_device = true;

    PFN_GetDevQ pfn_gdq = NULL;
    PFN_CreateCmdPool pfn_ccp = NULL;
    PFN_CreateSem pfn_csem = NULL;
    PFN_CreateFence pfn_cfence = NULL;
    load_dproc(vk, "vkGetDeviceQueue", &pfn_gdq);
    load_dproc(vk, "vkCreateCommandPool", &pfn_ccp);
    load_dproc(vk, "vkCreateSemaphore", &pfn_csem);
    load_dproc(vk, "vkCreateFence", &pfn_cfence);

    if (pfn_gdq) pfn_gdq(vk->device, chosen_q, 0u, &vk->graphics_queue);
    if (pfn_ccp) {
        VkCmdPoolCreateABI cpi;
        memset(&cpi, 0, sizeof(cpi));
        cpi.sType = 39u;
        cpi.flags = 0x2u; /* VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT */
        cpi.queueFamilyIndex = chosen_q;
        (void)pfn_ccp(vk->device, &cpi, NULL, &vk->cmd_pool);
    }
    if (pfn_csem && pfn_cfence) {
        VkSimpleCreateABI si = {9u, NULL, 0u};
        VkSimpleCreateABI fi = {8u, NULL, 1u}; /* SIGNALED */
        (void)pfn_csem(vk->device, &si, NULL, &vk->sem_available);
        (void)pfn_csem(vk->device, &si, NULL, &vk->sem_finished);
        (void)pfn_cfence(vk->device, &fi, NULL, &vk->in_flight_fence);
    }

    if (vk->stats.has_surface && vk->cmd_pool && width > 0u && height > 0u) {
        (void)create_swapchain_objects(vk, width, height, target_hz);
    }
    return true;
#else
    (void)width;
    (void)height;
    (void)target_hz;
    return false;
#endif
}

bool fuel_vk_renderer_resize(
    FuelVkRenderer *vk,
    void *native_window,
    uint32_t width,
    uint32_t height
) {
    if (!vk || width == 0u || height == 0u) {
        return false;
    }
#if defined(__unix__) || defined(__APPLE__)
    if (native_window != NULL && native_window != vk->native_window) {
        fuel_vk_renderer_destroy(vk);
        return fuel_vk_renderer_init(vk, native_window, width, height, 60u);
    }
    if (!vk->stats.has_surface || !vk->device || !vk->cmd_pool) {
        return false;
    }
    destroy_swapchain_objects(vk);
    return create_swapchain_objects(vk, width, height, 60u);
#else
    (void)native_window;
    return false;
#endif
}

bool fuel_vk_renderer_draw_with_callback(
    FuelVkRenderer *vk,
    float clear_r,
    float clear_g,
    float clear_b,
    float clear_a,
    FuelVkRecordCmdFn record_cb,
    void *user_data
) {
    if (!vk || !vk->stats.has_swapchain || !vk->device || !vk->graphics_queue) {
        return false;
    }
#if defined(__unix__) || defined(__APPLE__)
    PFN_WaitFences pfn_wf = NULL;
    PFN_ResetFences pfn_rf = NULL;
    PFN_AcquireImg pfn_acq = NULL;
    PFN_ResetCmdBuf pfn_rcb = NULL;
    PFN_BeginCmdBuf pfn_bcb = NULL;
    PFN_EndCmdBuf pfn_ecb = NULL;
    PFN_CmdBeginRP pfn_brp = NULL;
    PFN_CmdEndRP pfn_erp = NULL;
    PFN_QueueSubmit pfn_sub = NULL;
    PFN_QueuePresent pfn_pres = NULL;

    load_dproc(vk, "vkWaitForFences", &pfn_wf);
    load_dproc(vk, "vkResetFences", &pfn_rf);
    load_dproc(vk, "vkAcquireNextImageKHR", &pfn_acq);
    load_dproc(vk, "vkResetCommandBuffer", &pfn_rcb);
    load_dproc(vk, "vkBeginCommandBuffer", &pfn_bcb);
    load_dproc(vk, "vkEndCommandBuffer", &pfn_ecb);
    load_dproc(vk, "vkCmdBeginRenderPass", &pfn_brp);
    load_dproc(vk, "vkCmdEndRenderPass", &pfn_erp);
    load_dproc(vk, "vkQueueSubmit", &pfn_sub);
    load_dproc(vk, "vkQueuePresentKHR", &pfn_pres);

    if (!pfn_wf || !pfn_rf || !pfn_acq || !pfn_rcb || !pfn_bcb || !pfn_ecb
        || !pfn_brp || !pfn_erp || !pfn_sub || !pfn_pres) {
        return false;
    }

    (void)pfn_wf(vk->device, 1u, &vk->in_flight_fence, 1u, 0xFFFFFFFFFFFFFFFFull);
    uint32_t img_idx = 0u;
    VkResult res = pfn_acq(vk->device, vk->swapchain, 0xFFFFFFFFFFFFFFFFull, vk->sem_available, 0u, &img_idx);
    vk->stats.last_result = res;
    if (res != 0 && res != 1000001003) { /* 0=SUCCESS, 1000001003=SUBOPTIMAL_KHR */
        return false;
    }
    if (img_idx >= vk->acquired_images) {
        return false;
    }
    (void)pfn_rf(vk->device, 1u, &vk->in_flight_fence);

    void *cb = vk->cmd_buffers[img_idx];
    (void)pfn_rcb(cb, 0u);
    VkCmdBeginABI cbi = {42u, NULL, 0u, NULL};
    if (pfn_bcb(cb, &cbi) != 0) {
        return false;
    }

    VkClearColorABI clr = {{clear_r, clear_g, clear_b, clear_a}};
    VkRpBeginABI rpbi;
    memset(&rpbi, 0, sizeof(rpbi));
    rpbi.sType = 43u;
    rpbi.renderPass = vk->render_pass;
    rpbi.framebuffer = vk->framebuffers[img_idx];
    rpbi.ext_w = vk->stats.extent_w;
    rpbi.ext_h = vk->stats.extent_h;
    rpbi.clearValueCount = 1u;
    rpbi.pClearValues = &clr;

    pfn_brp(cb, &rpbi, 0u); /* VK_SUBPASS_CONTENTS_INLINE */
    if (record_cb) {
        record_cb(cb, vk->stats.extent_w, vk->stats.extent_h, user_data);
    }
    pfn_erp(cb);
    if (pfn_ecb(cb) != 0) {
        return false;
    }

    VkFlags wait_stage = 0x400u; /* VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT */
    VkSubmitABI sub;
    memset(&sub, 0, sizeof(sub));
    sub.sType = 4u;
    sub.waitSemaphoreCount = 1u;
    sub.pWaitSemaphores = &vk->sem_available;
    sub.pWaitDstStageMask = &wait_stage;
    sub.commandBufferCount = 1u;
    sub.pCommandBuffers = &cb;
    sub.signalSemaphoreCount = 1u;
    sub.pSignalSemaphores = &vk->sem_finished;

    if (pfn_sub(vk->graphics_queue, 1u, &sub, vk->in_flight_fence) != 0) {
        return false;
    }

    VkPresentABI pri;
    memset(&pri, 0, sizeof(pri));
    pri.sType = 1000001001u;
    pri.waitSemaphoreCount = 1u;
    pri.pWaitSemaphores = &vk->sem_finished;
    pri.swapchainCount = 1u;
    pri.pSwapchains = &vk->swapchain;
    pri.pImageIndices = &img_idx;
    VkResult pres_res = pfn_pres(vk->graphics_queue, &pri);
    vk->stats.last_result = pres_res;
    vk->stats.frames_presented++;
    return pres_res == 0 || pres_res == 1000001003;
#else
    (void)clear_r;
    (void)clear_g;
    (void)clear_b;
    (void)clear_a;
    (void)record_cb;
    (void)user_data;
    return false;
#endif
}

bool fuel_vk_renderer_draw_frame(
    FuelVkRenderer *vk,
    float clear_r,
    float clear_g,
    float clear_b,
    float clear_a
) {
    return fuel_vk_renderer_draw_with_callback(vk, clear_r, clear_g, clear_b, clear_a, NULL, NULL);
}

void fuel_vk_renderer_destroy(FuelVkRenderer *vk) {
    if (!vk) {
        return;
    }
#if defined(__unix__) || defined(__APPLE__)
    destroy_swapchain_objects(vk);

    if (vk->device) {
        PFN_DestroySem pfn_dsem = NULL;
        PFN_DestroyFence pfn_dfen = NULL;
        PFN_DestroyCmdPool pfn_dcp = NULL;
        PFN_DestroyDev pfn_ddev = NULL;
        load_dproc(vk, "vkDestroySemaphore", &pfn_dsem);
        load_dproc(vk, "vkDestroyFence", &pfn_dfen);
        load_dproc(vk, "vkDestroyCommandPool", &pfn_dcp);
        load_dproc(vk, "vkDestroyDevice", &pfn_ddev);

        if (vk->sem_available && pfn_dsem) pfn_dsem(vk->device, vk->sem_available, NULL);
        if (vk->sem_finished && pfn_dsem) pfn_dsem(vk->device, vk->sem_finished, NULL);
        if (vk->in_flight_fence && pfn_dfen) pfn_dfen(vk->device, vk->in_flight_fence, NULL);
        if (vk->cmd_pool && pfn_dcp) pfn_dcp(vk->device, vk->cmd_pool, NULL);
        if (pfn_ddev) pfn_ddev(vk->device, NULL);
    }

    if (vk->instance) {
        if (vk->surface) {
            PFN_DestroySurf pfn_dsurf = NULL;
            load_iproc(vk, "vkDestroySurfaceKHR", &pfn_dsurf);
            if (pfn_dsurf) pfn_dsurf(vk->instance, vk->surface, NULL);
        }
        PFN_DestroyInst pfn_dinst = NULL;
        load_iproc(vk, "vkDestroyInstance", &pfn_dinst);
        if (pfn_dinst) pfn_dinst(vk->instance, NULL);
    }

    if (vk->loader_lib) {
        dlclose(vk->loader_lib);
    }
#endif
    memset(vk, 0, sizeof(*vk));
}
