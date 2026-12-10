#include "fuel_core.h"
#include "fuel_gfx.h"
#include "fuel_menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_failures++;                                                      \
        }                                                                      \
    } while (0)

static void test_gfx_caps_and_scaling(void) {
    FuelGfxCaps caps;
    CHECK(fuel_gfx_probe_caps(FUEL_GFX_BACKEND_HEADLESS, &caps), "headless probe succeeds");
    CHECK(caps.backend == FUEL_GFX_BACKEND_HEADLESS, "headless enum matches");
    CHECK(strcmp(caps.backend_name, "headless-rgba8") == 0, "headless name matches");
    CHECK(fuel_gfx_probe_caps(FUEL_GFX_BACKEND_AUTO, &caps), "auto probe succeeds even without GPU");

    const uint32_t sizes[3][2] = {{1280u, 720u}, {2880u, 1800u}, {1024u, 768u}};
    for (size_t i = 0; i < 3u; ++i) {
        FuelGfxContext ctx;
        CHECK(fuel_gfx_create_context(sizes[i][0], sizes[i][1], FUEL_GFX_BACKEND_HEADLESS, &ctx),
            "create headless context");
        CHECK(ctx.framebuffer_bytes == (size_t)sizes[i][0] * (size_t)sizes[i][1] * 4u,
            "framebuffer bytes exact");
        int32_t ox = 0, oy = 0, ow = 0, oh = 0;
        fuel_menu_map_rect_to_screen(&ctx.ui_viewport, 0, 0, 1280, 720, &ox, &oy, &ow, &oh);
        CHECK((uint32_t)ow == (uint32_t)(ctx.ui_viewport.scaled_w + 0.5f),
            "full virtual width maps to scaled_w");
        CHECK((uint32_t)oh == (uint32_t)(ctx.ui_viewport.scaled_h + 0.5f),
            "full virtual height maps to scaled_h");
        fuel_gfx_destroy_context(&ctx);
    }
}

static void test_synthetic_bc1_render_and_stubs(void) {
    const uint8_t block[8] = {0xFFu, 0xFFu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u};
    uint8_t *rgba = NULL;
    size_t rgba_bytes = 0u;
    CHECK(fuel_gfx_decode_bc1_to_rgba8(block, sizeof(block), 4u, 4u, &rgba, &rgba_bytes),
        "decode 4x4 BC1 block");
    CHECK(rgba_bytes == 64u, "4x4 RGBA8 size is 64 bytes");
    if (rgba) {
        CHECK(rgba[0] == 255u && rgba[1] == 255u && rgba[2] == 255u && rgba[3] == 255u,
            "pixel 0 decoded pure white");
        CHECK(rgba[60] == 255u && rgba[61] == 255u && rgba[62] == 255u && rgba[63] == 255u,
            "pixel 15 decoded pure white");
        free(rgba);
    }

    FuelGfxContext ctx;
    CHECK(fuel_gfx_create_context(1280u, 720u, FUEL_GFX_BACKEND_HEADLESS, &ctx),
        "create 1280x720 headless context");
    FuelMenuItem synth_item;
    memset(&synth_item, 0, sizeof(synth_item));
    synth_item.kind = FUEL_MENU_ITEM_FILL_RECT;
    synth_item.x = 64;
    synth_item.y = 64;
    synth_item.w = 640;
    synth_item.h = 360;
    synth_item.argb = 0xC02060A0u;
    FuelMenuPage synth_page;
    memset(&synth_page, 0, sizeof(synth_page));
    synth_page.items = &synth_item;
    synth_page.item_count = 1u;
    CHECK(fuel_menu_render_page(&ctx, &synth_page, NULL) == 1u, "render synthetic menu rect");
    CHECK(fuel_gfx_framebuffer_crc32(&ctx) != 0u, "non-zero synthetic menu CRC32");
    fuel_gfx_destroy_context(&ctx);

    FuelBinkTrack bink;
    CHECK(fuel_bink_open(&bink, "VIDEOS/NONEXISTENT_STUB.bik"), "bink stub opens gracefully");
    CHECK(fuel_bink_do_frame(&bink), "bink do_frame");
    fuel_bink_next_frame(&bink);
    fuel_bink_close(&bink);

    FuelDSoundDevice ds;
    CHECK(fuel_dsound_create8(&ds), "dsound create8");
    CHECK(fuel_dsound_set_coop_level(&ds, 2u), "dsound coop");
    CHECK(fuel_dsound_create_buffer(&ds) && ds.active_buffers == 1u, "dsound buffer");
    fuel_dsound_release(&ds);

    FuelXLiveState xl;
    char uname[64] = {0};
    CHECK(fuel_xlive_init(&xl, "TestOfflineProfile"), "xlive offline init");
    CHECK(fuel_xlive_get_signin_state(&xl, 0u) == 1u, "xlive player 0 signed in");
    CHECK(fuel_xlive_get_user_name(&xl, uname, sizeof(uname))
        && strcmp(uname, "TestOfflineProfile") == 0, "xlive profile name");
    fuel_xlive_uninit(&xl);

    size_t shim_count = 0u;
    const FuelShimEntry *shims = fuel_get_entrypoint_shims(&shim_count);
    bool bink_active = false, ds_active = false, xlive_active = false;
    for (size_t i = 0; i < shim_count; ++i) {
        if (strcmp(shims[i].dll_name, "binkw32.dll") == 0) bink_active = shims[i].implemented;
        if (strcmp(shims[i].dll_name, "DSOUND.dll") == 0) ds_active = shims[i].implemented;
        if (strcmp(shims[i].dll_name, "xlive.dll") == 0) xlive_active = shims[i].implemented;
    }
    CHECK(bink_active && ds_active && xlive_active, "Milestone 4B shims marked active");
}

static void test_real_menu_assets(const char *asset_root) {
    char lmenu_path[1024];
    CHECK(fuel_resolve_asset_path(asset_root, "DATAS\\LMENU.DPC", lmenu_path, sizeof(lmenu_path)),
        "resolve LMENU.DPC");
    FuelDpcBlockObjects objs;
    CHECK(fuel_dpc_load_block0_objects(lmenu_path, &objs), "load LMENU.DPC Block 0 objects");
    CHECK(objs.count == 5u, "LMENU.DPC Block 0 has 5 objects");
    const FuelDpcObject *tex = fuel_dpc_find_object(&objs, 0x57b1f99eu, 0x5531e9f1u);
    CHECK(tex != NULL, "found DXT1 texture object 0x5531e9f1");
    if (tex) {
        uint8_t *tex_rgba = NULL;
        size_t tex_bytes = 0u;
        CHECK(fuel_gfx_decode_bc1_to_rgba8(tex->payload, tex->payload_size, 64u, 64u, &tex_rgba, &tex_bytes),
            "decode real LMENU.DPC 64x64 BC1 payload");
        CHECK(tex_bytes == 64u * 64u * 4u, "decoded LMENU texture is 16384 RGBA bytes");
        free(tex_rgba);
    }

    char shader_dir[1024];
    CHECK(fuel_resolve_asset_path(asset_root, "shaders", shader_dir, sizeof(shader_dir)),
        "resolve shaders dir");
    FuelShaderModule vhl, phl;
    CHECK(fuel_shader_load_hlsl(shader_dir, "base.vhl", &vhl), "load shaders/base.vhl");
    CHECK(fuel_shader_load_hlsl(shader_dir, "base.phl", &phl), "load shaders/base.phl");
    CHECK(vhl.include_count >= 1u && phl.include_count >= 1u, "hlsl_math.h resolved");
    CHECK(vhl.entrypoint_count >= 4u && phl.entrypoint_count >= 2u, "entrypoints extracted");

    char tsc1_path[1024], tsc2_path[1024];
    CHECK(fuel_resolve_asset_path(
        asset_root, "GameTsc/Interface/HubChallengesDescription.tsc", tsc1_path, sizeof(tsc1_path)),
        "resolve HubChallengesDescription.tsc");
    CHECK(fuel_resolve_asset_path(
        asset_root, "GameTsc/Interface/InfoBoxGarageVehicleIsLocked.tsc", tsc2_path, sizeof(tsc2_path)),
        "resolve InfoBoxGarageVehicleIsLocked.tsc");

    FuelMenuPage p1, p2;
    CHECK(fuel_menu_parse_tsc(tsc1_path, &p1), "parse HubChallengesDescription.tsc");
    CHECK(strcmp(p1.page_name, "HubChallengesDescription") == 0, "page name parsed");
    CHECK(p1.item_count >= 5u, "HubChallengesDescription items parsed");
    CHECK(fuel_menu_parse_tsc(tsc2_path, &p2), "parse InfoBoxGarageVehicleIsLocked.tsc");
    CHECK(strcmp(p2.page_name, "InfoBoxGarageVehicleIsLocked") == 0, "InfoBox page name parsed");

    FuelGfxContext ctx;
    CHECK(fuel_gfx_create_context(2880u, 1800u, FUEL_GFX_BACKEND_HEADLESS, &ctx),
        "create 2880x1800 offscreen context");
    size_t drawn = fuel_menu_render_page(&ctx, &p1, &objs);
    CHECK(drawn > 0u && ctx.frames_presented == 1u, "rendered real menu primitives offscreen");
    CHECK(fuel_gfx_framebuffer_crc32(&ctx) != 0u, "non-zero rendered CRC32");
    fuel_gfx_destroy_context(&ctx);

    fuel_menu_free_page(&p1);
    fuel_menu_free_page(&p2);
    fuel_dpc_free_block_objects(&objs);
}

int main(int argc, char **argv) {
    const char *asset_root = ".";
    bool require_assets = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--require-assets") == 0) {
            require_assets = true;
        } else if (argv[i][0] != '-') {
            asset_root = argv[i];
        }
    }

    test_gfx_caps_and_scaling();
    test_synthetic_bc1_render_and_stubs();

    if (fuel_entrypoint_init(asset_root)) {
        test_real_menu_assets(asset_root);
    } else if (require_assets) {
        CHECK(false, "required FUEL game assets missing from asset_root");
    } else {
        printf("[INFO] real game assets not present in '%s'; ran unit/synthetic menu checks only.\n", asset_root);
    }

    if (g_failures > 0) {
        fprintf(stderr, "FAILED %d assertions\n", g_failures);
        return 1;
    }
    printf("ALL Milestone 4B menu/gfx/shim tests PASSED!\n");
    return 0;
}
