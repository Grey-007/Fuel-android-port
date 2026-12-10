#ifndef FUEL_GFX_H
#define FUEL_GFX_H

#include "fuel_core.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum FuelGfxBackendKind {
    FUEL_GFX_BACKEND_AUTO = 0,
    FUEL_GFX_BACKEND_VULKAN = 1,
    FUEL_GFX_BACKEND_GLES = 2,
    FUEL_GFX_BACKEND_HEADLESS = 3
} FuelGfxBackendKind;

typedef struct FuelGfxCaps {
    FuelGfxBackendKind backend;
    char backend_name[32];
    bool vulkan_loader_found;
    bool gles_loader_found;
    bool supports_bc_textures;
    bool supports_fp16;
    bool tbdr_tile_based;
    uint32_t max_refresh_hz;
} FuelGfxCaps;

typedef struct FuelGfxContext {
    uint32_t screen_w;
    uint32_t screen_h;
    FuelUiViewport ui_viewport;
    FuelGfxCaps caps;
    uint8_t *framebuffer_rgba8;
    size_t framebuffer_bytes;
    uint64_t frames_presented;
} FuelGfxContext;

bool fuel_gfx_probe_caps(FuelGfxBackendKind preferred, FuelGfxCaps *out_caps);

bool fuel_gfx_create_context(
    uint32_t width,
    uint32_t height,
    FuelGfxBackendKind preferred,
    FuelGfxContext *out_ctx
);

void fuel_gfx_destroy_context(FuelGfxContext *ctx);

void fuel_gfx_clear(FuelGfxContext *ctx, uint32_t argb);

void fuel_gfx_draw_rect(
    FuelGfxContext *ctx,
    int32_t x,
    int32_t y,
    int32_t w,
    int32_t h,
    uint32_t argb,
    bool blend_alpha
);

bool fuel_gfx_decode_bc1_to_rgba8(
    const uint8_t *bc1_data,
    size_t bc1_bytes,
    uint32_t width,
    uint32_t height,
    uint8_t **out_rgba,
    size_t *out_bytes
);

void fuel_gfx_draw_rgba_tex(
    FuelGfxContext *ctx,
    int32_t dst_x,
    int32_t dst_y,
    int32_t dst_w,
    int32_t dst_h,
    const uint8_t *rgba,
    uint32_t tex_w,
    uint32_t tex_h
);

bool fuel_gfx_draw_bc1_tex(
    FuelGfxContext *ctx,
    int32_t dst_x,
    int32_t dst_y,
    int32_t dst_w,
    int32_t dst_h,
    const uint8_t *bc1_data,
    size_t bc1_bytes,
    uint32_t tex_w,
    uint32_t tex_h
);

void fuel_gfx_present(FuelGfxContext *ctx);

uint32_t fuel_gfx_framebuffer_crc32(const FuelGfxContext *ctx);

bool fuel_gfx_write_ppm(const FuelGfxContext *ctx, const char *path);

const char *fuel_gfx_backend_to_string(FuelGfxBackendKind backend);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_GFX_H */
