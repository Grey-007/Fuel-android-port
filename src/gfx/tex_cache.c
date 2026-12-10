#include "fuel_spirv.h"

#include <stdlib.h>
#include <string.h>

void fuel_tex_cache_init(FuelTextureCache *cache, size_t max_bytes) {
    if (!cache) {
        return;
    }
    memset(cache, 0, sizeof(*cache));
    cache->max_bytes = max_bytes > 0u ? max_bytes : (32u * 1024u * 1024u);
}

static void evict_lru_entry(FuelTextureCache *cache) {
    if (!cache || cache->count == 0u) {
        return;
    }
    size_t victim = 0u;
    for (size_t i = 1u; i < cache->count; ++i) {
        if (cache->entries[i].last_used_seq < cache->entries[victim].last_used_seq) {
            victim = i;
        }
    }
    free(cache->entries[victim].rgba8);
    if (cache->used_bytes >= cache->entries[victim].rgba_bytes) {
        cache->used_bytes -= cache->entries[victim].rgba_bytes;
    } else {
        cache->used_bytes = 0u;
    }
    if (victim + 1u < cache->count) {
        cache->entries[victim] = cache->entries[cache->count - 1u];
    }
    cache->count--;
    cache->evictions++;
}

bool fuel_tex_cache_get_or_decode_bc1(
    FuelTextureCache *cache,
    uint32_t class_crc,
    uint32_t object_crc,
    const uint8_t *bc1_data,
    size_t bc1_bytes,
    uint32_t width,
    uint32_t height,
    const uint8_t **out_rgba,
    size_t *out_bytes
) {
    if (!cache || !bc1_data || !out_rgba || !out_bytes || width == 0u || height == 0u) {
        return false;
    }
    *out_rgba = NULL;
    *out_bytes = 0u;

    for (size_t i = 0u; i < cache->count; ++i) {
        if (cache->entries[i].class_crc == class_crc && cache->entries[i].object_crc == object_crc
            && cache->entries[i].width == width && cache->entries[i].height == height) {
            cache->entries[i].last_used_seq = ++cache->seq_counter;
            cache->cache_hits++;
            *out_rgba = cache->entries[i].rgba8;
            *out_bytes = cache->entries[i].rgba_bytes;
            return true;
        }
    }

    uint8_t *rgba = NULL;
    size_t rgba_bytes = 0u;
    if (!fuel_gfx_decode_bc1_to_rgba8(bc1_data, bc1_bytes, width, height, &rgba, &rgba_bytes)) {
        return false;
    }
    if (rgba_bytes > cache->max_bytes) {
        free(rgba);
        return false;
    }

    while (cache->used_bytes + rgba_bytes > cache->max_bytes && cache->count > 0u) {
        evict_lru_entry(cache);
    }

    if (cache->count == cache->capacity) {
        size_t new_cap = cache->capacity > 0u ? cache->capacity * 2u : 16u;
        FuelCachedTexture *grown = realloc(cache->entries, new_cap * sizeof(FuelCachedTexture));
        if (!grown) {
            free(rgba);
            return false;
        }
        cache->entries = grown;
        cache->capacity = new_cap;
    }

    FuelCachedTexture *slot = &cache->entries[cache->count++];
    slot->class_crc = class_crc;
    slot->object_crc = object_crc;
    slot->width = width;
    slot->height = height;
    slot->rgba8 = rgba;
    slot->rgba_bytes = rgba_bytes;
    slot->last_used_seq = ++cache->seq_counter;

    cache->used_bytes += rgba_bytes;
    cache->cache_misses++;
    *out_rgba = slot->rgba8;
    *out_bytes = slot->rgba_bytes;
    return true;
}

void fuel_tex_cache_free(FuelTextureCache *cache) {
    if (!cache) {
        return;
    }
    for (size_t i = 0u; i < cache->count; ++i) {
        free(cache->entries[i].rgba8);
    }
    free(cache->entries);
    memset(cache, 0, sizeof(*cache));
}

/* Header-free Vulkan 1.0 RGBA8 texture staging & upload */
typedef int32_t VkRes;
typedef uint32_t VkFlags;

typedef struct VkMemTypeABI {
    uint32_t propertyFlags;
    uint32_t heapIndex;
} VkMemTypeABI;

typedef struct VkMemHeapABI {
    uint64_t size;
    uint32_t flags;
    uint32_t pad;
} VkMemHeapABI;

typedef struct VkPhysMemPropsABI {
    uint32_t memoryTypeCount;
    VkMemTypeABI memoryTypes[32];
    uint32_t memoryHeapCount;
    VkMemHeapABI memoryHeaps[16];
} VkPhysMemPropsABI;

typedef struct VkMemReqABI {
    uint64_t size;
    uint64_t alignment;
    uint32_t memoryTypeBits;
} VkMemReqABI;

typedef struct VkMemAllocABI {
    uint32_t sType;
    const void *pNext;
    uint64_t allocationSize;
    uint32_t memoryTypeIndex;
} VkMemAllocABI;

typedef struct VkBufCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint64_t size;
    VkFlags usage;
    uint32_t sharingMode;
    uint32_t queueFamilyIndexCount;
    const uint32_t *pQueueFamilyIndices;
} VkBufCreateABI;

typedef struct VkImgCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t imageType;
    uint32_t format;
    uint32_t extent_w;
    uint32_t extent_h;
    uint32_t extent_d;
    uint32_t mipLevels;
    uint32_t arrayLayers;
    uint32_t samples;
    uint32_t tiling;
    VkFlags usage;
    uint32_t sharingMode;
    uint32_t queueFamilyIndexCount;
    const uint32_t *pQueueFamilyIndices;
    uint32_t initialLayout;
} VkImgCreateABI;

typedef struct VkImgBarrierABI {
    uint32_t sType;
    const void *pNext;
    VkFlags srcAccessMask;
    VkFlags dstAccessMask;
    uint32_t oldLayout;
    uint32_t newLayout;
    uint32_t srcQueueFamilyIndex;
    uint32_t dstQueueFamilyIndex;
    uint64_t image;
    uint32_t aspectMask;
    uint32_t baseMipLevel;
    uint32_t levelCount;
    uint32_t baseArrayLayer;
    uint32_t layerCount;
} VkImgBarrierABI;

typedef struct VkBufImgCopyABI {
    uint64_t bufferOffset;
    uint32_t bufferRowLength;
    uint32_t bufferImageHeight;
    uint32_t aspectMask;
    uint32_t mipLevel;
    uint32_t baseArrayLayer;
    uint32_t layerCount;
    int32_t off_x;
    int32_t off_y;
    int32_t off_z;
    uint32_t ext_w;
    uint32_t ext_h;
    uint32_t ext_d;
} VkBufImgCopyABI;

typedef struct VkImgViewABI {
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
} VkImgViewABI;

typedef struct VkSamplerABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t magFilter;
    uint32_t minFilter;
    uint32_t mipmapMode;
    uint32_t addressModeU;
    uint32_t addressModeV;
    uint32_t addressModeW;
    float mipLodBias;
    uint32_t anisotropyEnable;
    float maxAnisotropy;
    uint32_t compareEnable;
    uint32_t compareOp;
    float minLod;
    float maxLod;
    uint32_t borderColor;
    uint32_t unnormalizedCoordinates;
} VkSamplerABI;

typedef struct VkCmdAllocABI {
    uint32_t sType;
    const void *pNext;
    uint64_t commandPool;
    uint32_t level;
    uint32_t commandBufferCount;
} VkCmdAllocABI;

typedef struct VkCmdBeginOneABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    const void *pInheritanceInfo;
} VkCmdBeginOneABI;

typedef struct VkSubmitOneABI {
    uint32_t sType;
    const void *pNext;
    uint32_t waitSemaphoreCount;
    const uint64_t *pWaitSemaphores;
    const VkFlags *pWaitDstStageMask;
    uint32_t commandBufferCount;
    void *const *pCommandBuffers;
    uint32_t signalSemaphoreCount;
    const uint64_t *pSignalSemaphores;
} VkSubmitOneABI;

static bool find_mem_type(
    const VkPhysMemPropsABI *mp,
    uint32_t type_bits,
    uint32_t req_flags,
    uint32_t *out_idx
) {
    for (uint32_t i = 0u; i < mp->memoryTypeCount && i < 32u; ++i) {
        if ((type_bits & (1u << i)) != 0u
            && (mp->memoryTypes[i].propertyFlags & req_flags) == req_flags) {
            *out_idx = i;
            return true;
        }
    }
    return false;
}

typedef void (*PFN_GetMemProps)(void *, VkPhysMemPropsABI *);
typedef VkRes (*PFN_CreateBuf)(void *, const VkBufCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyBuf)(void *, uint64_t, const void *);
typedef void (*PFN_GetBufReq)(void *, uint64_t, VkMemReqABI *);
typedef VkRes (*PFN_BindBufMem)(void *, uint64_t, uint64_t, uint64_t);
typedef VkRes (*PFN_AllocMem)(void *, const VkMemAllocABI *, const void *, uint64_t *);
typedef void (*PFN_FreeMem)(void *, uint64_t, const void *);
typedef VkRes (*PFN_MapMem)(void *, uint64_t, uint64_t, uint64_t, VkFlags, void **);
typedef void (*PFN_UnmapMem)(void *, uint64_t);
typedef VkRes (*PFN_CreateImg)(void *, const VkImgCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyImg)(void *, uint64_t, const void *);
typedef void (*PFN_GetImgReq)(void *, uint64_t, VkMemReqABI *);
typedef VkRes (*PFN_BindImgMem)(void *, uint64_t, uint64_t, uint64_t);
typedef VkRes (*PFN_CreateImgView)(void *, const VkImgViewABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyImgView)(void *, uint64_t, const void *);
typedef VkRes (*PFN_CreateSamp)(void *, const VkSamplerABI *, const void *, uint64_t *);
typedef void (*PFN_DestroySamp)(void *, uint64_t, const void *);
typedef VkRes (*PFN_AllocCB)(void *, const VkCmdAllocABI *, void **);
typedef void (*PFN_FreeCB)(void *, uint64_t, uint32_t, void *const *);
typedef VkRes (*PFN_BeginCB)(void *, const VkCmdBeginOneABI *);
typedef VkRes (*PFN_EndCB)(void *);
typedef void (*PFN_CmdBarrier)(
    void *, VkFlags, VkFlags, VkFlags,
    uint32_t, const void *, uint32_t, const void *, uint32_t, const VkImgBarrierABI *);
typedef void (*PFN_CmdCopyBufImg)(void *, uint64_t, uint64_t, uint32_t, uint32_t, const VkBufImgCopyABI *);
typedef VkRes (*PFN_QSubmit)(void *, uint32_t, const VkSubmitOneABI *, uint64_t);
typedef VkRes (*PFN_QWaitIdle)(void *);

bool fuel_vk_upload_rgba8_texture(
    FuelVkRenderer *vk,
    const uint8_t *rgba,
    uint32_t width,
    uint32_t height,
    FuelVkTexResource *out_tex
) {
    if (!vk || !vk->stats.has_device || !vk->device || !vk->phys_device
        || !vk->graphics_queue || !vk->cmd_pool || !rgba || width == 0u || height == 0u || !out_tex) {
        return false;
    }
    memset(out_tex, 0, sizeof(*out_tex));
    size_t data_bytes = (size_t)width * (size_t)height * 4u;

    PFN_GetMemProps pfn_mp = NULL;
    PFN_CreateBuf pfn_cb = NULL;
    PFN_DestroyBuf pfn_db = NULL;
    PFN_GetBufReq pfn_gbr = NULL;
    PFN_BindBufMem pfn_bbm = NULL;
    PFN_AllocMem pfn_am = NULL;
    PFN_FreeMem pfn_fm = NULL;
    PFN_MapMem pfn_mm = NULL;
    PFN_UnmapMem pfn_um = NULL;
    PFN_CreateImg pfn_ci = NULL;
    PFN_GetImgReq pfn_gir = NULL;
    PFN_BindImgMem pfn_bim = NULL;
    PFN_CreateImgView pfn_civ = NULL;
    PFN_CreateSamp pfn_cs = NULL;
    PFN_AllocCB pfn_acb = NULL;
    PFN_FreeCB pfn_fcb = NULL;
    PFN_BeginCB pfn_bcb = NULL;
    PFN_EndCB pfn_ecb = NULL;
    PFN_CmdBarrier pfn_bar = NULL;
    PFN_CmdCopyBufImg pfn_cbi = NULL;
    PFN_QSubmit pfn_qs = NULL;
    PFN_QWaitIdle pfn_qwi = NULL;

    fuel_vk_get_iproc(vk, "vkGetPhysicalDeviceMemoryProperties", &pfn_mp);
    fuel_vk_get_dproc(vk, "vkCreateBuffer", &pfn_cb);
    fuel_vk_get_dproc(vk, "vkDestroyBuffer", &pfn_db);
    fuel_vk_get_dproc(vk, "vkGetBufferMemoryRequirements", &pfn_gbr);
    fuel_vk_get_dproc(vk, "vkBindBufferMemory", &pfn_bbm);
    fuel_vk_get_dproc(vk, "vkAllocateMemory", &pfn_am);
    fuel_vk_get_dproc(vk, "vkFreeMemory", &pfn_fm);
    fuel_vk_get_dproc(vk, "vkMapMemory", &pfn_mm);
    fuel_vk_get_dproc(vk, "vkUnmapMemory", &pfn_um);
    fuel_vk_get_dproc(vk, "vkCreateImage", &pfn_ci);
    fuel_vk_get_dproc(vk, "vkGetImageMemoryRequirements", &pfn_gir);
    fuel_vk_get_dproc(vk, "vkBindImageMemory", &pfn_bim);
    fuel_vk_get_dproc(vk, "vkCreateImageView", &pfn_civ);
    fuel_vk_get_dproc(vk, "vkCreateSampler", &pfn_cs);
    fuel_vk_get_dproc(vk, "vkAllocateCommandBuffers", &pfn_acb);
    fuel_vk_get_dproc(vk, "vkFreeCommandBuffers", &pfn_fcb);
    fuel_vk_get_dproc(vk, "vkBeginCommandBuffer", &pfn_bcb);
    fuel_vk_get_dproc(vk, "vkEndCommandBuffer", &pfn_ecb);
    fuel_vk_get_dproc(vk, "vkCmdPipelineBarrier", &pfn_bar);
    fuel_vk_get_dproc(vk, "vkCmdCopyBufferToImage", &pfn_cbi);
    fuel_vk_get_dproc(vk, "vkQueueSubmit", &pfn_qs);
    fuel_vk_get_dproc(vk, "vkQueueWaitIdle", &pfn_qwi);

    if (!pfn_mp || !pfn_cb || !pfn_db || !pfn_gbr || !pfn_bbm || !pfn_am || !pfn_fm
        || !pfn_mm || !pfn_um || !pfn_ci || !pfn_gir || !pfn_bim || !pfn_civ || !pfn_cs
        || !pfn_acb || !pfn_fcb || !pfn_bcb || !pfn_ecb || !pfn_bar || !pfn_cbi || !pfn_qs || !pfn_qwi) {
        return false;
    }

    VkPhysMemPropsABI mprops;
    memset(&mprops, 0, sizeof(mprops));
    pfn_mp(vk->phys_device, &mprops);

    uint64_t stg_buf = 0u, stg_mem = 0u;
    VkBufCreateABI bci;
    memset(&bci, 0, sizeof(bci));
    bci.sType = 12u;
    bci.size = (uint64_t)data_bytes;
    bci.usage = 0x1u; /* TRANSFER_SRC */
    if (pfn_cb(vk->device, &bci, NULL, &stg_buf) != 0) {
        return false;
    }
    VkMemReqABI breq;
    pfn_gbr(vk->device, stg_buf, &breq);
    uint32_t stg_idx = 0u;
    if (!find_mem_type(&mprops, breq.memoryTypeBits, 0x6u, &stg_idx)) { /* HOST_VISIBLE | HOST_COHERENT */
        pfn_db(vk->device, stg_buf, NULL);
        return false;
    }
    VkMemAllocABI mai = {5u, NULL, breq.size, stg_idx};
    if (pfn_am(vk->device, &mai, NULL, &stg_mem) != 0 || pfn_bbm(vk->device, stg_buf, stg_mem, 0u) != 0) {
        if (stg_mem) pfn_fm(vk->device, stg_mem, NULL);
        pfn_db(vk->device, stg_buf, NULL);
        return false;
    }
    void *mapped = NULL;
    if (pfn_mm(vk->device, stg_mem, 0u, (uint64_t)data_bytes, 0u, &mapped) != 0 || !mapped) {
        pfn_fm(vk->device, stg_mem, NULL);
        pfn_db(vk->device, stg_buf, NULL);
        return false;
    }
    memcpy(mapped, rgba, data_bytes);
    pfn_um(vk->device, stg_mem);

    VkImgCreateABI ici;
    memset(&ici, 0, sizeof(ici));
    ici.sType = 14u;
    ici.imageType = 1u;
    ici.format = 37u; /* VK_FORMAT_R8G8B8A8_UNORM */
    ici.extent_w = width;
    ici.extent_h = height;
    ici.extent_d = 1u;
    ici.mipLevels = 1u;
    ici.arrayLayers = 1u;
    ici.samples = 1u;
    ici.usage = 0x6u; /* TRANSFER_DST | SAMPLED */

    if (pfn_ci(vk->device, &ici, NULL, &out_tex->image) != 0) {
        pfn_fm(vk->device, stg_mem, NULL);
        pfn_db(vk->device, stg_buf, NULL);
        return false;
    }
    VkMemReqABI ireq;
    pfn_gir(vk->device, out_tex->image, &ireq);
    uint32_t img_idx = 0u;
    if (!find_mem_type(&mprops, ireq.memoryTypeBits, 0x1u, &img_idx)
        && !find_mem_type(&mprops, ireq.memoryTypeBits, 0x2u, &img_idx)) {
        fuel_vk_destroy_texture(vk, out_tex);
        pfn_fm(vk->device, stg_mem, NULL);
        pfn_db(vk->device, stg_buf, NULL);
        return false;
    }
    VkMemAllocABI imai = {5u, NULL, ireq.size, img_idx};
    if (pfn_am(vk->device, &imai, NULL, &out_tex->image_memory) != 0
        || pfn_bim(vk->device, out_tex->image, out_tex->image_memory, 0u) != 0) {
        fuel_vk_destroy_texture(vk, out_tex);
        pfn_fm(vk->device, stg_mem, NULL);
        pfn_db(vk->device, stg_buf, NULL);
        return false;
    }

    void *cb = NULL;
    VkCmdAllocABI cai = {40u, NULL, vk->cmd_pool, 0u, 1u};
    if (pfn_acb(vk->device, &cai, &cb) == 0 && cb) {
        VkCmdBeginOneABI cbi = {42u, NULL, 0x1u, NULL}; /* ONE_TIME_SUBMIT */
        (void)pfn_bcb(cb, &cbi);

        VkImgBarrierABI b1;
        memset(&b1, 0, sizeof(b1));
        b1.sType = 45u;
        b1.dstAccessMask = 0x1000u; /* TRANSFER_WRITE */
        b1.oldLayout = 0u;          /* UNDEFINED */
        b1.newLayout = 7u;          /* TRANSFER_DST_OPTIMAL */
        b1.srcQueueFamilyIndex = 0xFFFFFFFFu;
        b1.dstQueueFamilyIndex = 0xFFFFFFFFu;
        b1.image = out_tex->image;
        b1.aspectMask = 1u;
        b1.levelCount = 1u;
        b1.layerCount = 1u;
        pfn_bar(cb, 0x1u, 0x1000u, 0u, 0u, NULL, 0u, NULL, 1u, &b1);

        VkBufImgCopyABI reg;
        memset(&reg, 0, sizeof(reg));
        reg.aspectMask = 1u;
        reg.layerCount = 1u;
        reg.ext_w = width;
        reg.ext_h = height;
        reg.ext_d = 1u;
        pfn_cbi(cb, stg_buf, out_tex->image, 7u, 1u, &reg);

        VkImgBarrierABI b2 = b1;
        b2.srcAccessMask = 0x1000u; /* TRANSFER_WRITE */
        b2.dstAccessMask = 0x20u;   /* SHADER_READ */
        b2.oldLayout = 7u;          /* TRANSFER_DST_OPTIMAL */
        b2.newLayout = 5u;          /* SHADER_READ_ONLY_OPTIMAL */
        pfn_bar(cb, 0x1000u, 0x80u, 0u, 0u, NULL, 0u, NULL, 1u, &b2);

        (void)pfn_ecb(cb);
        VkSubmitOneABI sub;
        memset(&sub, 0, sizeof(sub));
        sub.sType = 4u;
        sub.commandBufferCount = 1u;
        sub.pCommandBuffers = &cb;
        if (pfn_qs(vk->graphics_queue, 1u, &sub, 0u) == 0) {
            (void)pfn_qwi(vk->graphics_queue);
        }
        pfn_fcb(vk->device, vk->cmd_pool, 1u, &cb);
    }

    pfn_fm(vk->device, stg_mem, NULL);
    pfn_db(vk->device, stg_buf, NULL);

    VkImgViewABI ivci;
    memset(&ivci, 0, sizeof(ivci));
    ivci.sType = 15u;
    ivci.image = out_tex->image;
    ivci.viewType = 1u;
    ivci.format = 37u;
    ivci.aspectMask = 1u;
    ivci.levelCount = 1u;
    ivci.layerCount = 1u;
    if (pfn_civ(vk->device, &ivci, NULL, &out_tex->image_view) != 0) {
        fuel_vk_destroy_texture(vk, out_tex);
        return false;
    }

    VkSamplerABI sci;
    memset(&sci, 0, sizeof(sci));
    sci.sType = 31u;
    sci.magFilter = 1u; /* LINEAR */
    sci.minFilter = 1u;
    sci.mipmapMode = 1u;
    sci.addressModeU = 2u; /* CLAMP_TO_EDGE */
    sci.addressModeV = 2u;
    sci.addressModeW = 2u;
    sci.maxAnisotropy = 1.0f;
    if (pfn_cs(vk->device, &sci, NULL, &out_tex->sampler) != 0) {
        fuel_vk_destroy_texture(vk, out_tex);
        return false;
    }

    out_tex->width = width;
    out_tex->height = height;
    out_tex->vk_format = 37u;
    out_tex->valid = true;
    return true;
}

void fuel_vk_destroy_texture(FuelVkRenderer *vk, FuelVkTexResource *tex) {
    if (!tex) {
        return;
    }
    if (vk && vk->device) {
        PFN_DestroySamp pfn_ds = NULL;
        PFN_DestroyImgView pfn_dv = NULL;
        PFN_DestroyImg pfn_di = NULL;
        PFN_FreeMem pfn_fm = NULL;
        fuel_vk_get_dproc(vk, "vkDestroySampler", &pfn_ds);
        fuel_vk_get_dproc(vk, "vkDestroyImageView", &pfn_dv);
        fuel_vk_get_dproc(vk, "vkDestroyImage", &pfn_di);
        fuel_vk_get_dproc(vk, "vkFreeMemory", &pfn_fm);

        if (tex->sampler && pfn_ds) pfn_ds(vk->device, tex->sampler, NULL);
        if (tex->image_view && pfn_dv) pfn_dv(vk->device, tex->image_view, NULL);
        if (tex->image && pfn_di) pfn_di(vk->device, tex->image, NULL);
        if (tex->image_memory && pfn_fm) pfn_fm(vk->device, tex->image_memory, NULL);
    }
    memset(tex, 0, sizeof(*tex));
}
