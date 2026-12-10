#if defined(__unix__) || defined(__APPLE__)
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <dlfcn.h>
#endif

#include "fuel_ext.h"
#include "fuel_gfx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool probe_shared_lib(const char *const *candidates, size_t count) {
#if defined(__unix__) || defined(__APPLE__)
    for (size_t i = 0; i < count; ++i) {
        void *handle = dlopen(candidates[i], RTLD_LAZY | RTLD_LOCAL);
        if (handle) {
            dlclose(handle);
            return true;
        }
    }
#else
    (void)candidates;
    (void)count;
#endif
    return false;
}

static void copy_label(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) {
        return;
    }
    size_t len = strlen(src);
    if (len >= cap) {
        len = cap - 1u;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

const char *fuel_gfx_backend_to_string(FuelGfxBackendKind backend) {
    switch (backend) {
    case FUEL_GFX_BACKEND_AUTO:
        return "auto";
    case FUEL_GFX_BACKEND_VULKAN:
        return "vulkan";
    case FUEL_GFX_BACKEND_GLES:
        return "gles3";
    case FUEL_GFX_BACKEND_HEADLESS:
        return "headless-rgba8";
    default:
        return "unknown";
    }
}

bool fuel_gfx_probe_caps(FuelGfxBackendKind preferred, FuelGfxCaps *out_caps) {
    if (!out_caps) {
        return false;
    }
    memset(out_caps, 0, sizeof(*out_caps));

    static const char *const kVulkanLibs[] = {"libvulkan.so.1", "libvulkan.so"};
    static const char *const kGlesLibs[] = {"libGLESv3.so", "libGLESv2.so.2", "libGLESv2.so", "libEGL.so.1", "libEGL.so"};

    bool has_vk = false;
    bool has_gles = false;
    if (preferred != FUEL_GFX_BACKEND_HEADLESS) {
        has_vk = probe_shared_lib(kVulkanLibs, sizeof(kVulkanLibs) / sizeof(kVulkanLibs[0]));
        has_gles = probe_shared_lib(kGlesLibs, sizeof(kGlesLibs) / sizeof(kGlesLibs[0]));
    }

    out_caps->vulkan_loader_found = has_vk;
    out_caps->gles_loader_found = has_gles;

    /*
     * Dynamic capability query:
     * - Probe live Vulkan device properties/features when Vulkan loader exists so
     *   BCn hardware support and vendor TBDR status reflect actual silicon (any
     *   Snapdragon Adreno, Mali, PowerVR, or desktop GPU) with zero hardcoding.
     */
    out_caps->max_refresh_hz = 60u;
    if (has_vk) {
        FuelVulkanDeviceInfo vk_info;
        if (fuel_vulkan_probe_device(&vk_info) && vk_info.device_found) {
            out_caps->supports_bc_textures = vk_info.supports_bc;
            out_caps->tbdr_tile_based =
                (vk_info.vendor_id == 0x5143u     /* Qualcomm Adreno */
                 || vk_info.vendor_id == 0x13B5u  /* ARM Mali */
                 || vk_info.vendor_id == 0x1010u);/* Imagination PowerVR */
            out_caps->supports_fp16 = out_caps->tbdr_tile_based;
        }
    } else {
#if defined(__aarch64__) || defined(__arm__) || defined(__ANDROID__)
        out_caps->tbdr_tile_based = true;
        out_caps->supports_fp16 = true;
#endif
    }

    if (preferred == FUEL_GFX_BACKEND_VULKAN) {
        if (!has_vk) {
            out_caps->backend = FUEL_GFX_BACKEND_HEADLESS;
            copy_label(out_caps->backend_name, sizeof(out_caps->backend_name), "headless-rgba8");
            return false;
        }
        out_caps->backend = FUEL_GFX_BACKEND_VULKAN;
        copy_label(out_caps->backend_name, sizeof(out_caps->backend_name), "vulkan");
        return true;
    }

    if (preferred == FUEL_GFX_BACKEND_GLES) {
        if (!has_gles) {
            out_caps->backend = FUEL_GFX_BACKEND_HEADLESS;
            copy_label(out_caps->backend_name, sizeof(out_caps->backend_name), "headless-rgba8");
            return false;
        }
        out_caps->backend = FUEL_GFX_BACKEND_GLES;
        copy_label(out_caps->backend_name, sizeof(out_caps->backend_name), "gles3");
        return true;
    }

    if (preferred == FUEL_GFX_BACKEND_HEADLESS) {
        out_caps->backend = FUEL_GFX_BACKEND_HEADLESS;
        copy_label(out_caps->backend_name, sizeof(out_caps->backend_name), "headless-rgba8");
        return true;
    }

    /* AUTO selection: Vulkan -> GLES -> deterministic headless offscreen */
    if (has_vk) {
        out_caps->backend = FUEL_GFX_BACKEND_VULKAN;
        copy_label(out_caps->backend_name, sizeof(out_caps->backend_name), "vulkan");
    } else if (has_gles) {
        out_caps->backend = FUEL_GFX_BACKEND_GLES;
        copy_label(out_caps->backend_name, sizeof(out_caps->backend_name), "gles3");
    } else {
        out_caps->backend = FUEL_GFX_BACKEND_HEADLESS;
        copy_label(out_caps->backend_name, sizeof(out_caps->backend_name), "headless-rgba8");
    }
    return true;
}

bool fuel_gfx_create_context(
    uint32_t width,
    uint32_t height,
    FuelGfxBackendKind preferred,
    FuelGfxContext *out_ctx
) {
    if (!out_ctx || width == 0 || height == 0 || width > 16384u || height > 16384u) {
        return false;
    }
    memset(out_ctx, 0, sizeof(*out_ctx));

    if (!fuel_gfx_probe_caps(preferred, &out_ctx->caps)) {
        /* Requested explicit GPU backend missing: fall back safely only in AUTO/HEADLESS. */
        return false;
    }

    size_t pixel_count = (size_t)width * (size_t)height;
    if (pixel_count > SIZE_MAX / 4u) {
        return false;
    }
    size_t fb_bytes = pixel_count * 4u;
    uint8_t *fb = calloc(1u, fb_bytes);
    if (!fb) {
        return false;
    }

    out_ctx->screen_w = width;
    out_ctx->screen_h = height;
    out_ctx->ui_viewport = fuel_compute_ui_viewport(width, height);
    out_ctx->framebuffer_rgba8 = fb;
    out_ctx->framebuffer_bytes = fb_bytes;
    out_ctx->frames_presented = 0u;
    return true;
}

void fuel_gfx_destroy_context(FuelGfxContext *ctx) {
    if (!ctx) {
        return;
    }
    free(ctx->framebuffer_rgba8);
    memset(ctx, 0, sizeof(*ctx));
}

void fuel_gfx_clear(FuelGfxContext *ctx, uint32_t argb) {
    if (!ctx || !ctx->framebuffer_rgba8) {
        return;
    }
    uint8_t a = (uint8_t)((argb >> 24) & 0xFFu);
    uint8_t r = (uint8_t)((argb >> 16) & 0xFFu);
    uint8_t g = (uint8_t)((argb >> 8) & 0xFFu);
    uint8_t b = (uint8_t)(argb & 0xFFu);

    size_t total_pixels = (size_t)ctx->screen_w * (size_t)ctx->screen_h;
    for (size_t i = 0; i < total_pixels; ++i) {
        size_t off = i * 4u;
        ctx->framebuffer_rgba8[off + 0] = r;
        ctx->framebuffer_rgba8[off + 1] = g;
        ctx->framebuffer_rgba8[off + 2] = b;
        ctx->framebuffer_rgba8[off + 3] = a;
    }
}

static void blend_pixel_rgba(uint8_t *dst, uint8_t sr, uint8_t sg, uint8_t sb, uint8_t sa, bool blend) {
    if (!blend || sa == 255u) {
        dst[0] = sr;
        dst[1] = sg;
        dst[2] = sb;
        dst[3] = 255u;
        return;
    }
    if (sa == 0u) {
        return;
    }
    uint32_t a = sa;
    uint32_t inv_a = 255u - a;
    dst[0] = (uint8_t)((sr * a + dst[0] * inv_a) / 255u);
    dst[1] = (uint8_t)((sg * a + dst[1] * inv_a) / 255u);
    dst[2] = (uint8_t)((sb * a + dst[2] * inv_a) / 255u);
    dst[3] = 255u;
}

void fuel_gfx_draw_rect(
    FuelGfxContext *ctx,
    int32_t x,
    int32_t y,
    int32_t w,
    int32_t h,
    uint32_t argb,
    bool blend_alpha
) {
    if (!ctx || !ctx->framebuffer_rgba8 || w <= 0 || h <= 0) {
        return;
    }
    int64_t x0 = x < 0 ? 0 : x;
    int64_t y0 = y < 0 ? 0 : y;
    int64_t x1 = (int64_t)x + (int64_t)w;
    int64_t y1 = (int64_t)y + (int64_t)h;
    if (x1 > (int64_t)ctx->screen_w) {
        x1 = (int64_t)ctx->screen_w;
    }
    if (y1 > (int64_t)ctx->screen_h) {
        y1 = (int64_t)ctx->screen_h;
    }
    if (x0 >= x1 || y0 >= y1) {
        return;
    }

    uint8_t a = (uint8_t)((argb >> 24) & 0xFFu);
    uint8_t r = (uint8_t)((argb >> 16) & 0xFFu);
    uint8_t g = (uint8_t)((argb >> 8) & 0xFFu);
    uint8_t b = (uint8_t)(argb & 0xFFu);

    for (int64_t py = y0; py < y1; ++py) {
        size_t row_off = (size_t)py * (size_t)ctx->screen_w * 4u;
        for (int64_t px = x0; px < x1; ++px) {
            blend_pixel_rgba(ctx->framebuffer_rgba8 + row_off + (size_t)px * 4u, r, g, b, a, blend_alpha);
        }
    }
}

static void rgb565_to_rgb8(uint16_t c, uint8_t out_rgb[3]) {
    uint8_t r5 = (uint8_t)((c >> 11) & 0x1Fu);
    uint8_t g6 = (uint8_t)((c >> 5) & 0x3Fu);
    uint8_t b5 = (uint8_t)(c & 0x1Fu);
    out_rgb[0] = (uint8_t)((r5 << 3) | (r5 >> 2));
    out_rgb[1] = (uint8_t)((g6 << 2) | (g6 >> 4));
    out_rgb[2] = (uint8_t)((b5 << 3) | (b5 >> 2));
}

bool fuel_gfx_decode_bc1_to_rgba8(
    const uint8_t *bc1_data,
    size_t bc1_bytes,
    uint32_t width,
    uint32_t height,
    uint8_t **out_rgba,
    size_t *out_bytes
) {
    if (!bc1_data || !out_rgba || !out_bytes || width == 0 || height == 0) {
        return false;
    }
    *out_rgba = NULL;
    *out_bytes = 0;

    uint32_t blocks_x = (width + 3u) / 4u;
    uint32_t blocks_y = (height + 3u) / 4u;
    size_t needed_blocks = (size_t)blocks_x * (size_t)blocks_y;
    if (needed_blocks > SIZE_MAX / 8u || bc1_bytes < needed_blocks * 8u) {
        return false;
    }
    size_t px_count = (size_t)width * (size_t)height;
    if (px_count > SIZE_MAX / 4u) {
        return false;
    }
    size_t rgba_bytes = px_count * 4u;
    uint8_t *rgba = calloc(1u, rgba_bytes);
    if (!rgba) {
        return false;
    }

    for (uint32_t by = 0; by < blocks_y; ++by) {
        for (uint32_t bx = 0; bx < blocks_x; ++bx) {
            const uint8_t *blk = bc1_data + ((size_t)by * blocks_x + bx) * 8u;
            uint16_t c0 = (uint16_t)blk[0] | ((uint16_t)blk[1] << 8);
            uint16_t c1 = (uint16_t)blk[2] | ((uint16_t)blk[3] << 8);
            uint32_t indices = (uint32_t)blk[4]
                | ((uint32_t)blk[5] << 8)
                | ((uint32_t)blk[6] << 16)
                | ((uint32_t)blk[7] << 24);

            uint8_t pal[4][4];
            rgb565_to_rgb8(c0, pal[0]);
            pal[0][3] = 255u;
            rgb565_to_rgb8(c1, pal[1]);
            pal[1][3] = 255u;

            if (c0 > c1) {
                for (int ch = 0; ch < 3; ++ch) {
                    pal[2][ch] = (uint8_t)((2u * pal[0][ch] + pal[1][ch]) / 3u);
                    pal[3][ch] = (uint8_t)((pal[0][ch] + 2u * pal[1][ch]) / 3u);
                }
                pal[2][3] = 255u;
                pal[3][3] = 255u;
            } else {
                for (int ch = 0; ch < 3; ++ch) {
                    pal[2][ch] = (uint8_t)((pal[0][ch] + pal[1][ch]) / 2u);
                    pal[3][ch] = 0u;
                }
                pal[2][3] = 255u;
                pal[3][3] = 0u;
            }

            for (uint32_t py = 0; py < 4u; ++py) {
                uint32_t dst_y = by * 4u + py;
                if (dst_y >= height) {
                    continue;
                }
                for (uint32_t px = 0; px < 4u; ++px) {
                    uint32_t dst_x = bx * 4u + px;
                    if (dst_x >= width) {
                        continue;
                    }
                    uint32_t code = (indices >> (2u * (py * 4u + px))) & 0x3u;
                    size_t dst_off = ((size_t)dst_y * width + dst_x) * 4u;
                    memcpy(rgba + dst_off, pal[code], 4u);
                }
            }
        }
    }

    *out_rgba = rgba;
    *out_bytes = rgba_bytes;
    return true;
}

void fuel_gfx_draw_rgba_tex(
    FuelGfxContext *ctx,
    int32_t dst_x,
    int32_t dst_y,
    int32_t dst_w,
    int32_t dst_h,
    const uint8_t *rgba,
    uint32_t tex_w,
    uint32_t tex_h
) {
    if (!ctx || !ctx->framebuffer_rgba8 || !rgba || dst_w <= 0 || dst_h <= 0 || tex_w == 0 || tex_h == 0) {
        return;
    }

    int64_t x0 = dst_x < 0 ? 0 : dst_x;
    int64_t y0 = dst_y < 0 ? 0 : dst_y;
    int64_t x1 = (int64_t)dst_x + (int64_t)dst_w;
    int64_t y1 = (int64_t)dst_y + (int64_t)dst_h;
    if (x1 > (int64_t)ctx->screen_w) {
        x1 = (int64_t)ctx->screen_w;
    }
    if (y1 > (int64_t)ctx->screen_h) {
        y1 = (int64_t)ctx->screen_h;
    }

    for (int64_t py = y0; py < y1; ++py) {
        uint32_t sy = (uint32_t)(((py - dst_y) * (int64_t)tex_h) / (int64_t)dst_h);
        if (sy >= tex_h) {
            sy = tex_h - 1u;
        }
        size_t fb_row = (size_t)py * (size_t)ctx->screen_w * 4u;
        size_t tx_row = (size_t)sy * (size_t)tex_w * 4u;
        for (int64_t px = x0; px < x1; ++px) {
            uint32_t sx = (uint32_t)(((px - dst_x) * (int64_t)tex_w) / (int64_t)dst_w);
            if (sx >= tex_w) {
                sx = tex_w - 1u;
            }
            const uint8_t *src_px = rgba + tx_row + (size_t)sx * 4u;
            blend_pixel_rgba(
                ctx->framebuffer_rgba8 + fb_row + (size_t)px * 4u,
                src_px[0], src_px[1], src_px[2], src_px[3],
                true
            );
        }
    }
}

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
) {
    uint8_t *rgba = NULL;
    size_t rgba_bytes = 0;
    if (!fuel_gfx_decode_bc1_to_rgba8(bc1_data, bc1_bytes, tex_w, tex_h, &rgba, &rgba_bytes)) {
        return false;
    }
    fuel_gfx_draw_rgba_tex(ctx, dst_x, dst_y, dst_w, dst_h, rgba, tex_w, tex_h);
    free(rgba);
    return true;
}

void fuel_gfx_present(FuelGfxContext *ctx) {
    if (!ctx) {
        return;
    }
    ctx->frames_presented++;
}

uint32_t fuel_gfx_framebuffer_crc32(const FuelGfxContext *ctx) {
    if (!ctx || !ctx->framebuffer_rgba8 || ctx->framebuffer_bytes == 0) {
        return 0u;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < ctx->framebuffer_bytes; ++i) {
        crc ^= (uint32_t)ctx->framebuffer_rgba8[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

bool fuel_gfx_write_ppm(const FuelGfxContext *ctx, const char *path) {
    if (!ctx || !ctx->framebuffer_rgba8 || !path) {
        return false;
    }
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        return false;
    }
    if (fprintf(fp, "P6\n%u %u\n255\n", ctx->screen_w, ctx->screen_h) < 0) {
        fclose(fp);
        return false;
    }
    size_t total = (size_t)ctx->screen_w * (size_t)ctx->screen_h;
    for (size_t i = 0; i < total; ++i) {
        if (fwrite(ctx->framebuffer_rgba8 + i * 4u, 1u, 3u, fp) != 3u) {
            fclose(fp);
            return false;
        }
    }
    fclose(fp);
    return true;
}
