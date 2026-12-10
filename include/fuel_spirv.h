#ifndef FUEL_SPIRV_H
#define FUEL_SPIRV_H

#include "fuel_gfx.h"
#include "fuel_vk_swapchain.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FuelCachedTexture {
    uint32_t class_crc;
    uint32_t object_crc;
    uint32_t width;
    uint32_t height;
    uint8_t *rgba8;
    size_t rgba_bytes;
    uint64_t last_used_seq;
} FuelCachedTexture;

typedef struct FuelTextureCache {
    FuelCachedTexture *entries;
    size_t count;
    size_t capacity;
    size_t used_bytes;
    size_t max_bytes;
    uint64_t seq_counter;
    uint64_t cache_hits;
    uint64_t cache_misses;
    uint64_t evictions;
} FuelTextureCache;

typedef struct FuelVkTexResource {
    uint64_t image;
    uint64_t image_memory;
    uint64_t image_view;
    uint64_t sampler;
    uint32_t width;
    uint32_t height;
    uint32_t vk_format;
    bool valid;
} FuelVkTexResource;

typedef struct FuelSpirvCheck {
    bool valid;
    bool adreno_v1_compat;
    uint32_t version_major;
    uint32_t version_minor;
    uint32_t bound;
    size_t word_count;
} FuelSpirvCheck;

typedef struct FuelVkPipelineReport {
    bool device_available;
    bool shaders_created;
    bool pipeline_created;
    int32_t last_vk_result;
    size_t vert_words;
    size_t frag_words;
} FuelVkPipelineReport;

/* Bounded software BC1->RGBA8 texture transcode cache (Xiaomi Pad 6 BC=no safe) */
void fuel_tex_cache_init(FuelTextureCache *cache, size_t max_bytes);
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
);
void fuel_tex_cache_free(FuelTextureCache *cache);

/* Vulkan RGBA8 staging + barrier + ImageView + Sampler upload */
bool fuel_vk_upload_rgba8_texture(
    FuelVkRenderer *vk,
    const uint8_t *rgba,
    uint32_t width,
    uint32_t height,
    FuelVkTexResource *out_tex
);
void fuel_vk_destroy_texture(FuelVkRenderer *vk, FuelVkTexResource *tex);

/* SPIR-V 1.0 validator + builtin Adreno-safe 2D shader modules + live pipeline test */
bool fuel_spirv_validate_module(
    const uint32_t *words,
    size_t word_count,
    FuelSpirvCheck *out_check
);
const uint32_t *fuel_spirv_get_2d_vert(size_t *out_word_count);
const uint32_t *fuel_spirv_get_2d_frag(size_t *out_word_count);
bool fuel_vk_test_compile_2d_pipeline(
    FuelVkRenderer *vk,
    FuelVkPipelineReport *out_report
);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_SPIRV_H */
