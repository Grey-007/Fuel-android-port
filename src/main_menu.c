#include "fuel_core.h"
#include "fuel_gfx.h"
#include "fuel_menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool parse_u32(const char *s, uint32_t *out) {
    if (!s || !*s) {
        return false;
    }
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 10);
    if (end == s || *end != '\0' || v > 16384ul) {
        return false;
    }
    *out = (uint32_t)v;
    return true;
}

static FuelGfxBackendKind parse_backend(const char *s) {
    if (!s) {
        return FUEL_GFX_BACKEND_AUTO;
    }
    if (strcmp(s, "vulkan") == 0) {
        return FUEL_GFX_BACKEND_VULKAN;
    }
    if (strcmp(s, "gles") == 0 || strcmp(s, "gles3") == 0) {
        return FUEL_GFX_BACKEND_GLES;
    }
    if (strcmp(s, "headless") == 0) {
        return FUEL_GFX_BACKEND_HEADLESS;
    }
    return FUEL_GFX_BACKEND_AUTO;
}

int main(int argc, char **argv) {
    const char *asset_root = ".";
    const char *page_rel = "GameTsc/Interface/HubChallengesDescription.tsc";
    const char *dump_ppm = NULL;
    uint32_t width = FUEL_VIRTUAL_UI_WIDTH;
    uint32_t height = FUEL_VIRTUAL_UI_HEIGHT;
    FuelGfxBackendKind backend = FUEL_GFX_BACKEND_AUTO;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
            if (!parse_u32(argv[++i], &width) || width == 0u) {
                fprintf(stderr, "Invalid --width\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--height") == 0 && i + 1 < argc) {
            if (!parse_u32(argv[++i], &height) || height == 0u) {
                fprintf(stderr, "Invalid --height\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--backend") == 0 && i + 1 < argc) {
            backend = parse_backend(argv[++i]);
        } else if (strcmp(argv[i], "--page") == 0 && i + 1 < argc) {
            page_rel = argv[++i];
        } else if (strcmp(argv[i], "--dump-ppm") == 0 && i + 1 < argc) {
            dump_ppm = argv[++i];
        } else if (argv[i][0] != '-') {
            asset_root = argv[i];
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return 2;
        }
    }

    printf("=== FUEL Milestone 4B Menu UI & Shader Harness ===\n");
    if (!fuel_entrypoint_init(asset_root)) {
        fprintf(stderr, "FAIL: fuel_entrypoint_init(%s)\n", asset_root);
        return 1;
    }

    FuelGfxContext gfx;
    if (!fuel_gfx_create_context(width, height, backend, &gfx)) {
        if (backend != FUEL_GFX_BACKEND_AUTO) {
            fprintf(stderr, "Requested backend unavailable; retrying with auto fallback\n");
        }
        if (!fuel_gfx_create_context(width, height, FUEL_GFX_BACKEND_AUTO, &gfx)) {
            fprintf(stderr, "FAIL: unable to initialize FuelGfxContext\n");
            return 1;
        }
    }

    printf("Surface: %ux%u | Backend: %s (vk_loader=%s gles_loader=%s tbdr=%s fp16=%s)\n",
        gfx.screen_w,
        gfx.screen_h,
        gfx.caps.backend_name,
        gfx.caps.vulkan_loader_found ? "yes" : "no",
        gfx.caps.gles_loader_found ? "yes" : "no",
        gfx.caps.tbdr_tile_based ? "yes" : "no",
        gfx.caps.supports_fp16 ? "yes" : "no");
    printf("Virtual UI (1280x720) -> Viewport scale=%.4f offset=(%.1f, %.1f) size=%.1fx%.1f\n",
        gfx.ui_viewport.scale,
        gfx.ui_viewport.offset_x,
        gfx.ui_viewport.offset_y,
        gfx.ui_viewport.scaled_w,
        gfx.ui_viewport.scaled_h);

    char shader_dir[1024];
    if (!fuel_resolve_asset_path(asset_root, "shaders", shader_dir, sizeof(shader_dir))) {
        fprintf(stderr, "FAIL: resolve shaders dir\n");
        fuel_gfx_destroy_context(&gfx);
        return 1;
    }
    FuelShaderModule base_vhl;
    FuelShaderModule base_phl;
    if (!fuel_shader_load_hlsl(shader_dir, "base.vhl", &base_vhl)
        || !fuel_shader_load_hlsl(shader_dir, "base.phl", &base_phl)) {
        fprintf(stderr, "FAIL: load shaders/base.vhl or shaders/base.phl\n");
        fuel_gfx_destroy_context(&gfx);
        return 1;
    }
    printf("Shader base.vhl: lines=%zu includes=%zu entrypoints=%zu tex2D=%s\n",
        base_vhl.total_lines, base_vhl.include_count, base_vhl.entrypoint_count,
        base_vhl.uses_tex2d ? "yes" : "no");
    printf("Shader base.phl: lines=%zu includes=%zu entrypoints=%zu tex2D=%s\n",
        base_phl.total_lines, base_phl.include_count, base_phl.entrypoint_count,
        base_phl.uses_tex2d ? "yes" : "no");

    char lmenu_path[1024];
    FuelDpcBlockObjects lmenu_objs;
    if (!fuel_resolve_asset_path(asset_root, "DATAS\\LMENU.DPC", lmenu_path, sizeof(lmenu_path))
        || !fuel_dpc_load_block0_objects(lmenu_path, &lmenu_objs)) {
        fprintf(stderr, "FAIL: load DATAS/LMENU.DPC Block 0\n");
        fuel_gfx_destroy_context(&gfx);
        return 1;
    }
    printf("DATAS/LMENU.DPC Block 0: loaded %zu objects\n", lmenu_objs.count);

    char page_path[1024];
    FuelMenuPage page;
    if (!fuel_resolve_asset_path(asset_root, page_rel, page_path, sizeof(page_path))
        || !fuel_menu_parse_tsc(page_path, &page)) {
        fprintf(stderr, "FAIL: parse menu script %s\n", page_rel);
        fuel_dpc_free_block_objects(&lmenu_objs);
        fuel_gfx_destroy_context(&gfx);
        return 1;
    }
    printf("Menu Page '%s' (start='%s'): %zu items parsed\n",
        page.page_name,
        page.start_item[0] ? page.start_item : "-",
        page.item_count);

    FuelDSoundDevice ds;
    FuelXLiveState xlive;
    FuelBinkTrack bink;
    char bik_path[1024];
    (void)fuel_resolve_asset_path(asset_root, "VIDEOS\\ASOBO.bik", bik_path, sizeof(bik_path));
    fuel_dsound_create8(&ds);
    fuel_dsound_set_coop_level(&ds, 2u);
    fuel_dsound_create_buffer(&ds);
    fuel_xlive_init(&xlive, "FUEL_Portable");
    fuel_bink_open(&bink, bik_path);
    fuel_bink_do_frame(&bink);
    printf("4B Shims: DSound(buf=%u) XLive(user=%s,state=%u) Bink(%ux%u frames=%u)\n",
        ds.active_buffers,
        xlive.user_name,
        fuel_xlive_get_signin_state(&xlive, 0u),
        bink.width,
        bink.height,
        bink.frame_count);

    size_t rendered = fuel_menu_render_page(&gfx, &page, &lmenu_objs);
    uint32_t crc = fuel_gfx_framebuffer_crc32(&gfx);
    printf("Rendered %zu menu primitives/textures | Framebuffer CRC32=0x%08x\n", rendered, crc);

    if (dump_ppm) {
        if (fuel_gfx_write_ppm(&gfx, dump_ppm)) {
            printf("Wrote offscreen PPM preview to %s\n", dump_ppm);
        } else {
            fprintf(stderr, "WARN: could not write PPM preview to %s\n", dump_ppm);
        }
    }

    fuel_bink_close(&bink);
    fuel_xlive_uninit(&xlive);
    fuel_dsound_release(&ds);
    fuel_menu_free_page(&page);
    fuel_dpc_free_block_objects(&lmenu_objs);
    fuel_gfx_destroy_context(&gfx);
    return 0;
}
