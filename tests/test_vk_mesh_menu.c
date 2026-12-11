#include "fuel_vk_live.h"
#include "fuel_vk_mesh.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_mm_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_mm_failures++;                                                  \
        }                                                                      \
    } while (0)

static void test_mesh_rig_and_menu_quads(const char *asset_root) {
    /* 1. Synthetic 0x329ecce8 pool chunk decode + 0x52f79f96 rig extraction */
    uint8_t fake_mesh_bytes[36];
    const int16_t pts[18] = {
        -1000, -500, 0,  1000, -500, 200,  0, 1000, -200,
        -800, 200, 100,  800, 200, -100,   0, -800, 50
    };
    for (size_t i = 0u; i < 18u; ++i) {
        uint16_t u = (uint16_t)pts[i];
        fake_mesh_bytes[i * 2u + 0u] = (uint8_t)(u & 0xFFu);
        fake_mesh_bytes[i * 2u + 1u] = (uint8_t)((u >> 8) & 0xFFu);
    }
    FuelDpcObject fake_mesh;
    memset(&fake_mesh, 0, sizeof(fake_mesh));
    fake_mesh.header.class_crc = 0x329ecce8u;
    fake_mesh.header.object_crc = 0x12345678u;
    fake_mesh.payload = fake_mesh_bytes;
    fake_mesh.payload_size = sizeof(fake_mesh_bytes);

    FuelDecodedMeshChunk decoded;
    CHECK(fuel_mesh_decode_pool_vertices(&fake_mesh, 12u, &decoded), "decode synthetic 0x329ecce8 mesh");
    CHECK(decoded.vertex_count == 6u && decoded.index_count == 6u, "decoded 6 triangle vertices & indices");
    CHECK(decoded.vertices[0].pos[0] >= -1.01f && decoded.vertices[0].pos[0] <= 1.01f, "normalized mesh X bounds");

    const char *rig_str = "V:LINK \"ADD1\" V:WHEEL \"WHEELF\" SUSP_R FORK_F";
    FuelDpcObject fake_rig;
    memset(&fake_rig, 0, sizeof(fake_rig));
    fake_rig.header.class_crc = 0x52f79f96u;
    fake_rig.header.object_crc = 0x87654321u;
    fake_rig.payload = (uint8_t *)(uintptr_t)rig_str;
    fake_rig.payload_size = strlen(rig_str);

    FuelExtractedRig rig;
    CHECK(fuel_rig_extract_transforms(&fake_rig, &rig), "extract 0x52f79f96 rig joints");
    CHECK(rig.has_wheel && rig.has_susp && rig.joint_count == 2u, "detected WHEEL + SUSP joints");

    /* 2. Interactive menu quad generation across arbitrary resolutions (portable UI scaling) */
    FuelMenuPage page;
    memset(&page, 0, sizeof(page));
    FuelMenuItem items[3];
    memset(items, 0, sizeof(items));
    items[0].kind = FUEL_MENU_ITEM_FILL_RECT;
    items[0].x = 80; items[0].y = 80; items[0].w = 1120; items[0].h = 96; items[0].argb = 0xFF203040u;
    items[1].kind = FUEL_MENU_ITEM_IMAGE;
    items[1].x = 120; items[1].y = 220; items[1].w = 400; items[1].h = 64; items[1].argb = 0xFF34485Eu;
    items[2].kind = FUEL_MENU_ITEM_LABEL_TT;
    items[2].x = 120; items[2].y = 320; items[2].w = 400; items[2].h = 64; items[2].argb = 0xFFE6EDF3u;
    page.items = items;
    page.item_count = 3u;

    size_t sel = fuel_menu_step_selection(0u, 1, page.item_count);
    CHECK(sel == 1u, "menu selection steps forward");
    CHECK(fuel_menu_step_selection(0u, -1, page.item_count) == 2u, "menu selection wraps backward");

    FuelUiViewport vp_pad6 = fuel_compute_ui_viewport(2880u, 1800u);
    FuelVkMenuVertex qverts[32];
    uint16_t qidx[64];
    size_t vc = 0u, ic = 0u;
    size_t quads = fuel_menu_build_gpu_quads(&page, NULL, &vp_pad6, sel, qverts, 32u, qidx, 64u, &vc, &ic);
    CHECK(quads == 3u && vc == 12u && ic == 18u, "built 3 NDC menu quads");
    CHECK(qverts[0].pos[0] >= -1.0f && qverts[0].pos[1] >= -1.0f, "menu quads valid NDC");

    FuelGfxContext ctx;
    CHECK(fuel_gfx_create_context(1280u, 720u, FUEL_GFX_BACKEND_HEADLESS, &ctx), "create 720p headless context");
    size_t drawn = fuel_render_menu_and_mesh_preview(&ctx, &page, NULL, sel, &decoded, &rig);
    CHECK(drawn > 5u, "rendered menu selection + mesh + rig preview");
    fuel_gfx_destroy_context(&ctx);
    fuel_mesh_free_decoded(&decoded);

    /* 3. Real BIKE.DPC (0x329ecce8 + 0x52f79f96) & LMENU.DPC (StartPage.tsc) when PC data is mounted */
    FuelVkMenuVertex upload_verts[256];
    uint16_t upload_idx[512];
    size_t up_vc = 0u, up_ic = 0u;

    if (fuel_entrypoint_init(asset_root)) {
        char bike_path[1024], lmenu_path[1024], menu_tsc[1024];
        CHECK(fuel_resolve_asset_path(asset_root, "DATAS\\BIKE.DPC", bike_path, sizeof(bike_path)),
            "resolve BIKE.DPC");
        CHECK(fuel_resolve_asset_path(asset_root, "DATAS\\LMENU.DPC", lmenu_path, sizeof(lmenu_path)),
            "resolve LMENU.DPC");
        CHECK(fuel_resolve_asset_path(
            asset_root, "GameTsc\\Interface\\HubChallengesDescription.tsc", menu_tsc, sizeof(menu_tsc)),
            "resolve HubChallengesDescription.tsc");

        if (bike_path[0] != '\0' && lmenu_path[0] != '\0' && menu_tsc[0] != '\0') {
            FuelStreamingPoolHeader sp;
            CHECK(fuel_dpc_open_streaming_pool(bike_path, &sp), "open BIKE.DPC StreamingPool");
            uint32_t sec = 0u;
            CHECK(fuel_dpc_find_pool_sector_by_class(bike_path, &sp, 0x329ecce8u, sp.max_sector, &sec),
                "locate real BIKE 0x329ecce8 geometry sector");
            FuelDpcObject real_mesh_obj;
            memset(&real_mesh_obj, 0, sizeof(real_mesh_obj));
            FuelDecodedMeshChunk real_mesh;
            memset(&real_mesh, 0, sizeof(real_mesh));
            if (sec > 0u && fuel_dpc_read_pool_object(bike_path, sec, 512u * 1024u, &real_mesh_obj)) {
                CHECK(fuel_mesh_decode_pool_vertices(&real_mesh_obj, 120u, &real_mesh),
                    "decode real BIKE 0x329ecce8 vertices");
                CHECK(real_mesh.vertex_count >= 24u, "decoded >=24 real bike mesh vertices");
            } else {
                CHECK(false, "stream real BIKE 0x329ecce8 chunk");
            }
            fuel_dpc_free_object(&real_mesh_obj);

            FuelDpcBlockObjects bike_blk, lmenu_blk;
            CHECK(fuel_dpc_load_block0_objects(bike_path, &bike_blk), "load BIKE.DPC Block 0");
            const FuelDpcObject *real_rig_obj = fuel_dpc_find_object(&bike_blk, 0x52f79f96u, 0u);
            CHECK(real_rig_obj != NULL, "find real 0x52f79f96 rig in BIKE.DPC");
            FuelExtractedRig real_rig;
            memset(&real_rig, 0, sizeof(real_rig));
            if (real_rig_obj) {
                CHECK(fuel_rig_extract_transforms(real_rig_obj, &real_rig), "extract real BIKE rig");
                CHECK(real_rig.v_tag_count > 0u, "real BIKE rig has V: tags");
            }

            CHECK(fuel_dpc_load_block0_objects(lmenu_path, &lmenu_blk), "load LMENU.DPC Block 0");
            FuelMenuPage real_page;
            CHECK(fuel_menu_parse_tsc(menu_tsc, &real_page), "parse HubChallengesDescription.tsc");
            fuel_menu_build_gpu_quads(
                &real_page, &lmenu_blk, &vp_pad6, 0u,
                upload_verts, 256u, upload_idx, 512u, &up_vc, &up_ic);
            CHECK(up_vc > 0u && up_ic > 0u, "built GPU quads for real HubChallengesDescription + LMENU");

            /* Append decoded real BIKE mesh vertices/indices into the GPU upload batch */
            if (real_mesh.vertex_count > 0u && up_vc + real_mesh.vertex_count <= 256u
                && up_ic + real_mesh.index_count <= 512u) {
                uint16_t base = (uint16_t)up_vc;
                memcpy(upload_verts + up_vc, real_mesh.vertices, real_mesh.vertex_count * sizeof(FuelVkMenuVertex));
                for (size_t k = 0u; k < real_mesh.index_count; ++k) {
                    upload_idx[up_ic + k] = (uint16_t)(base + real_mesh.indices[k]);
                }
                up_vc += real_mesh.vertex_count;
                up_ic += real_mesh.index_count;
            }

            fuel_menu_free_page(&real_page);
            fuel_dpc_free_block_objects(&lmenu_blk);
            fuel_dpc_free_block_objects(&bike_blk);
            fuel_mesh_free_decoded(&real_mesh);
        }
    }

    if (up_vc == 0u) {
        memcpy(upload_verts, qverts, vc * sizeof(FuelVkMenuVertex));
        memcpy(upload_idx, qidx, ic * sizeof(uint16_t));
        up_vc = vc;
        up_ic = ic;
    }

    /* 4. Live Vulkan Vertex/Index VkBuffer upload on Adreno 650 (or safe CI skip) */
    FuelVkRenderer vk;
    (void)fuel_vk_renderer_init(&vk, NULL, 1280u, 720u, 60u);
    FuelVkGpuGeometry gpu_geo;
    bool uploaded = fuel_vk_upload_geometry(&vk, upload_verts, up_vc, upload_idx, up_ic, &gpu_geo);
    if (vk.stats.has_device) {
        CHECK(uploaded && gpu_geo.uploaded && gpu_geo.vertex_buffer != 0u && gpu_geo.index_buffer != 0u,
            "uploaded vertex & index buffers to live Vulkan GPU");
        printf("Live Vulkan GPU Geometry Upload Verified ('%s'): verts=%zu indices=%zu\n",
            vk.stats.device_name, gpu_geo.vertex_count, gpu_geo.index_count);
        fuel_vk_destroy_geometry(&vk, &gpu_geo);

        /* Verify live hardware scene pipeline + descriptor sets + mapped buffers + touch overlay toggle */
        FuelVkLiveScene live_sc;
        CHECK(fuel_vk_live_scene_init(&live_sc, &vk) && live_sc.initialized,
            "live Vulkan scene pipeline, white texture, descriptor set & mapped buffers initialized");
        FuelVehicleSimState sim;
        FuelInputState in_st;
        fuel_vehicle_sim_init(&sim, NULL);
        memset(&in_st, 0, sizeof(in_st));
        in_st.throttle = 0.8f;
        FuelTouchRectNdc sr = {48, 440, 360, 220}, tr = {1040, 440, 192, 220};
        FuelTouchRectNdc br = {820, 480, 180, 180}, hr = {1040, 220, 192, 160};
        size_t q_touch = fuel_vk_live_build_geometry(&live_sc, 2880u, 1800u, &sim, &in_st, true, &sr, &tr, &br, &hr);
        size_t q_ctrl = fuel_vk_live_build_geometry(&live_sc, 2880u, 1800u, &sim, &in_st, false, &sr, &tr, &br, &hr);
        CHECK(q_touch > q_ctrl && q_ctrl > 20u,
            "live Vulkan scene generates sky/road/vehicle quads + auto-hiding touch buttons");
        fuel_vk_live_scene_destroy(&live_sc, &vk);
    } else {
        CHECK(!uploaded, "CI/non-Vulkan geometry upload returns false cleanly");
        printf("[INFO] No live Vulkan ICD (CI/QEMU); validated Step 6C mesh/rig/menu CPU+quads cleanly.\n");
    }
    fuel_vk_renderer_destroy(&vk);
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1 && argv[1][0] != '-') ? argv[1] : ".";
    test_mesh_rig_and_menu_quads(asset_root);

    if (g_mm_failures > 0) {
        fprintf(stderr, "FAILED %d Step 6C mesh/rig/menu assertions\n", g_mm_failures);
        return 1;
    }
    printf("ALL Phase 6 Step 6C 0x329ecce8 mesh / 0x52f79f96 rig / LMENU GPU tests PASSED!\n");
    return 0;
}
