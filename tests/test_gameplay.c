#include "fuel_gameplay.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_gp_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_gp_failures++;                                                   \
        }                                                                      \
    } while (0)

static void test_streaming_pool_real(const char *asset_root) {
    char bike_path[1024];
    char usa1_path[1024];
    CHECK(fuel_resolve_asset_path(asset_root, "DATAS\\BIKE.DPC", bike_path, sizeof(bike_path)),
        "resolve BIKE.DPC");
    CHECK(fuel_resolve_asset_path(asset_root, "WORLD\\USA1.DPC", usa1_path, sizeof(usa1_path)),
        "resolve USA1.DPC");

    FuelStreamingPoolHeader bike_sp;
    CHECK(fuel_dpc_open_streaming_pool(bike_path, &bike_sp), "open BIKE StreamingPool");
    CHECK(bike_sp.pool_offset == 0x6e000u, "BIKE StreamingPool offset exact");
    CHECK(bike_sp.chunk_size == 0x80000u && bike_sp.sector_size == 2048u, "BIKE chunk/sector exact");

    FuelDpcObject bike_obj;
    CHECK(fuel_dpc_read_pool_object(bike_path, 0x1df01u, 4u * 1024u * 1024u, &bike_obj),
        "read BIKE pool sector 0x1df01");
    CHECK(bike_obj.header.class_crc == 0x329ecce8u && bike_obj.header.object_crc == 0xe10f84ecu,
        "BIKE pool geometry CRCs exact");
    CHECK(bike_obj.payload_size == 0x16852u, "BIKE pool geometry byte count exact");
    fuel_dpc_free_object(&bike_obj);

    CHECK(!fuel_dpc_read_pool_object(bike_path, 0x1df01u, 64u, &bike_obj),
        "reject oversized pool read beyond max_bytes cap");

    FuelStreamingPoolHeader usa1_sp;
    CHECK(fuel_dpc_open_streaming_pool(usa1_path, &usa1_sp), "open USA1 StreamingPool");
    CHECK(usa1_sp.pool_offset == 0x3825800u, "USA1 StreamingPool offset exact");

    uint32_t tex_sec = 0u;
    CHECK(fuel_dpc_find_pool_sector_by_class(usa1_path, &usa1_sp, 0x57b1f99eu, 512u, &tex_sec),
        "find 0x57b1f99e texture sector in USA1 StreamingPool");
    FuelDpcObject tex_obj;
    CHECK(fuel_dpc_read_pool_object(usa1_path, tex_sec, 4u * 1024u * 1024u, &tex_obj),
        "read & LZSS-decompress USA1 pool texture");
    CHECK(tex_obj.header.class_crc == 0x57b1f99eu && tex_obj.payload_size >= 2744u,
        "USA1 texture class & size valid");
    fuel_dpc_free_object(&tex_obj);
}

static void test_vehicles_and_clone_real(const char *asset_root) {
    char vp_path[1024];
    char clone_path[1024];
    CHECK(fuel_resolve_asset_path(asset_root, "Param\\VehiclesParam.tsc", vp_path, sizeof(vp_path)),
        "resolve VehiclesParam.tsc");
    CHECK(fuel_resolve_asset_path(asset_root, "clone.tsc", clone_path, sizeof(clone_path)),
        "resolve clone.tsc");

    FuelVehicleCatalog cat;
    CHECK(fuel_vehicle_load_catalog(vp_path, &cat), "load VehiclesParam.tsc");
    CHECK(cat.count == 83u, "VehiclesParam.tsc has 83 vehicles");
    const FuelVehicleSlot *muscle = fuel_vehicle_find_by_mesh(&cat, "MESH_ID_MUSCLE_ROAD_6");
    CHECK(muscle != NULL, "found MESH_ID_MUSCLE_ROAD_6");
    if (muscle) {
        CHECK(muscle->present[2] && fabsf(muscle->params[2] - 1500.0f) < 0.01f,
            "VehiclePP 2 mass is 1500.0");
        CHECK(muscle->param_count >= 600u, "loaded full 0..678 parameter block");
    }
    fuel_vehicle_free_catalog(&cat);

    FuelCloneTable tbl;
    CHECK(fuel_clone_load_table(clone_path, &tbl), "load clone.tsc");
    const char *base = fuel_clone_resolve_base(&tbl, "IT_COLLECT");
    CHECK(base != NULL && strcmp(base, "IT_COLLECT_G") == 0, "cloneclass IT_COLLECT -> IT_COLLECT_G");
    fuel_clone_free_table(&tbl);
}

static void test_timestep_input_and_scene3d(void) {
    FuelDInput8State di;
    FuelXInputState xi;
    FuelWinmmTimer tm;
    CHECK(fuel_dinput8_create(&di), "DirectInput8 create");
    CHECK(fuel_xinput_init(&xi), "XInput init");
    CHECK(fuel_winmm_time_set_event(&tm, 16u), "timeSetEvent 16ms");

    xi.thumb_lx[0] = 1000;
    xi.right_trigger[0] = 255u;
    FuelInputState in_xi;
    CHECK(fuel_xinput_get_state(&xi, 0u, &in_xi), "XInputGetState player 0");
    CHECK(fabsf(in_xi.throttle - 1.0f) < 0.01f && fabsf(in_xi.steer) < 0.001f,
        "deadzone & trigger normalization");
    CHECK(fuel_xinput_set_state(&xi, 0u, 12000u, 24000u), "XInputSetState rumble");

    fuel_dinput8_set_key(&di, 0x20u, true);
    FuelInputState merged;
    fuel_xinput_sample_merged(&di, &xi, 0u, &merged);
    CHECK(merged.throttle > 0.99f && merged.steer > 0.99f, "merged keyboard+gamepad input");

    FuelSimClock c60, c144;
    FuelVehicleSimState s60, s144;
    fuel_sim_clock_init(&c60, 60.0, 1.0f);
    fuel_sim_clock_init(&c144, 60.0, 0.75f);
    fuel_vehicle_sim_init(&s60, NULL);
    fuel_vehicle_sim_init(&s144, NULL);

    FuelInputState drive_in = {0};
    drive_in.throttle = 0.8f;
    drive_in.steer = 0.25f;

    for (int f = 0; f < 120; ++f) {
        fuel_sim_step_vehicle(&c60, 1.0 / 60.0, &drive_in, &s60);
    }
    for (int f = 0; f < 288; ++f) {
        fuel_sim_step_vehicle(&c144, 2.0 / 288.0, &drive_in, &s144);
    }
    CHECK(c60.total_steps == 120u && c144.total_steps == 120u,
        "60 Hz and 144 Hz display loops step identical 120 fixed ticks");
    CHECK(fabs(s60.z - s144.z) < 1e-6 && fabs(s60.speed_mps - s144.speed_mps) < 1e-6,
        "60 Hz vs 144 Hz trajectory parity exact");

    FuelGfxContext gfx;
    CHECK(fuel_gfx_create_context(1280u, 720u, FUEL_GFX_BACKEND_HEADLESS, &gfx),
        "create 1280x720 context for 3D scene pass");
    size_t drawn = fuel_scene_render_3d_preview(&gfx, &s60, 0.75f, NULL);
    CHECK(drawn > 20u && fuel_gfx_framebuffer_crc32(&gfx) != 0u,
        "3D preview rendered with res_scale=0.75");
    fuel_gfx_destroy_context(&gfx);

    fuel_winmm_time_kill_event(&tm);
    fuel_dinput8_release(&di);

    size_t shim_cnt = 0u;
    const FuelShimEntry *shims = fuel_get_entrypoint_shims(&shim_cnt);
    bool di_ok = false, xi_ok = false;
    for (size_t i = 0; i < shim_cnt; ++i) {
        if (strcmp(shims[i].dll_name, "DINPUT8.dll") == 0) di_ok = shims[i].implemented;
        if (strcmp(shims[i].dll_name, "XINPUT1_3.dll") == 0) xi_ok = shims[i].implemented;
    }
    CHECK(di_ok && xi_ok, "Milestone 4C input shims marked active");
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

    test_timestep_input_and_scene3d();

    if (fuel_entrypoint_init(asset_root)) {
        test_streaming_pool_real(asset_root);
        test_vehicles_and_clone_real(asset_root);
    } else if (require_assets) {
        CHECK(false, "required FUEL game assets missing from asset_root");
    } else {
        printf("[INFO] real game assets not present in '%s'; ran unit physics/input/3D checks only.\n", asset_root);
    }

    if (g_gp_failures > 0) {
        fprintf(stderr, "FAILED %d assertions\n", g_gp_failures);
        return 1;
    }
    printf("ALL Milestone 4C gameplay/streaming/physics tests PASSED!\n");
    return 0;
}
