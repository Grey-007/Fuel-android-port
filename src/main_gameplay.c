#include "fuel_gameplay.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool parse_u32_gp(const char *s, uint32_t *out) {
    if (!s || !*s) return false;
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 10);
    if (end == s || *end != '\0' || v > 16384ul) return false;
    *out = (uint32_t)v;
    return true;
}

static bool parse_f32_gp(const char *s, float *out) {
    if (!s || !*s) return false;
    char *end = NULL;
    float v = strtof(s, &end);
    if (end == s || *end != '\0') return false;
    *out = v;
    return true;
}

static FuelGfxBackendKind parse_backend_gp(const char *s) {
    if (!s) return FUEL_GFX_BACKEND_AUTO;
    if (strcmp(s, "vulkan") == 0) return FUEL_GFX_BACKEND_VULKAN;
    if (strcmp(s, "gles") == 0 || strcmp(s, "gles3") == 0) return FUEL_GFX_BACKEND_GLES;
    if (strcmp(s, "headless") == 0) return FUEL_GFX_BACKEND_HEADLESS;
    return FUEL_GFX_BACKEND_AUTO;
}

int main(int argc, char **argv) {
    const char *asset_root = ".";
    const char *vehicle_id = "MESH_ID_MUSCLE_ROAD_6";
    const char *dump_ppm = NULL;
    uint32_t width = FUEL_VIRTUAL_UI_WIDTH;
    uint32_t height = FUEL_VIRTUAL_UI_HEIGHT;
    uint32_t frames = 120u;
    float res_scale = 1.0f;
    FuelGfxBackendKind backend = FUEL_GFX_BACKEND_AUTO;
    bool smoke_mode = false;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
            if (!parse_u32_gp(argv[++i], &width) || width == 0u) return 2;
        } else if (strcmp(argv[i], "--height") == 0 && i + 1 < argc) {
            if (!parse_u32_gp(argv[++i], &height) || height == 0u) return 2;
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            if (!parse_u32_gp(argv[++i], &frames) || frames == 0u) return 2;
        } else if (strcmp(argv[i], "--res-scale") == 0 && i + 1 < argc) {
            if (!parse_f32_gp(argv[++i], &res_scale) || res_scale < 0.25f || res_scale > 1.0f) return 2;
        } else if (strcmp(argv[i], "--backend") == 0 && i + 1 < argc) {
            backend = parse_backend_gp(argv[++i]);
        } else if (strcmp(argv[i], "--vehicle") == 0 && i + 1 < argc) {
            vehicle_id = argv[++i];
        } else if (strcmp(argv[i], "--dump-ppm") == 0 && i + 1 < argc) {
            dump_ppm = argv[++i];
        } else if (strcmp(argv[i], "--smoke") == 0) {
            smoke_mode = true;
        } else if (argv[i][0] != '-') {
            asset_root = argv[i];
        } else {
            fprintf(stderr, "Unknown flag: %s\n", argv[i]);
            return 2;
        }
    }

    printf("=== FUEL Milestone 4C Gameplay Streaming & Simulation Harness ===\n");
    if (!smoke_mode && !fuel_entrypoint_init(asset_root)) {
        fprintf(stderr, "FAIL: fuel_entrypoint_init(%s)\n", asset_root);
        return 1;
    }

    FuelGfxContext gfx;
    if (!fuel_gfx_create_context(width, height, backend, &gfx)) {
        if (!fuel_gfx_create_context(width, height, FUEL_GFX_BACKEND_AUTO, &gfx)) {
            fprintf(stderr, "FAIL: unable to initialize graphics context\n");
            return 1;
        }
    }
    printf("Surface: %ux%u | res_scale=%.2f | Backend: %s\n",
        gfx.screen_w, gfx.screen_h, res_scale, gfx.caps.backend_name);

    /* 1. Stream bounded world/vehicle StreamingPool headers & one sample texture */
    char usa1_path[1024];
    char bike_path[1024];
    FuelStreamingPoolHeader usa1_sp;
    FuelStreamingPoolHeader bike_sp;
    FuelDpcObject world_tex;
    memset(&world_tex, 0, sizeof(world_tex));
    bool has_world_tex = false;

    if (!smoke_mode
        && fuel_resolve_asset_path(asset_root, "WORLD\\USA1.DPC", usa1_path, sizeof(usa1_path))
        && fuel_dpc_open_streaming_pool(usa1_path, &usa1_sp)) {
        printf("WORLD/USA1.DPC StreamingPool: off=0x%llx first_sec=0x%x max_sec=0x%x\n",
            (unsigned long long)usa1_sp.pool_offset,
            usa1_sp.first_data_sector,
            usa1_sp.max_sector);
        uint32_t tex_sec = 0u;
        if (fuel_dpc_find_pool_sector_by_class(usa1_path, &usa1_sp, 0x57b1f99eu, 512u, &tex_sec)
            && fuel_dpc_read_pool_object(usa1_path, tex_sec, 4u * 1024u * 1024u, &world_tex)) {
            has_world_tex = true;
            printf("Streamed USA1 pool texture sector=0x%x obj=0x%08x payload=%zu B\n",
                tex_sec, world_tex.header.object_crc, world_tex.payload_size);
        }
    }

    if (!smoke_mode
        && fuel_resolve_asset_path(asset_root, "DATAS\\BIKE.DPC", bike_path, sizeof(bike_path))
        && fuel_dpc_open_streaming_pool(bike_path, &bike_sp)) {
        printf("DATAS/BIKE.DPC StreamingPool: off=0x%llx first_sec=0x%x max_sec=0x%x\n",
            (unsigned long long)bike_sp.pool_offset,
            bike_sp.first_data_sector,
            bike_sp.max_sector);
    }

    /* 2. Load Param/VehiclesParam.tsc (VehiclePP 0..678) & clone.tsc (or synthetic smoke slot) */
    char vp_path[1024];
    char clone_path[1024];
    FuelVehicleCatalog veh_cat;
    FuelCloneTable clone_tbl;
    memset(&veh_cat, 0, sizeof(veh_cat));
    memset(&clone_tbl, 0, sizeof(clone_tbl));
    const FuelVehicleSlot *slot = NULL;

    if (!smoke_mode) {
        if (!fuel_resolve_asset_path(asset_root, "Param\\VehiclesParam.tsc", vp_path, sizeof(vp_path))
            || !fuel_vehicle_load_catalog(vp_path, &veh_cat)) {
            fprintf(stderr, "FAIL: load Param/VehiclesParam.tsc\n");
            fuel_dpc_free_object(&world_tex);
            fuel_gfx_destroy_context(&gfx);
            return 1;
        }
        if (!fuel_resolve_asset_path(asset_root, "clone.tsc", clone_path, sizeof(clone_path))
            || !fuel_clone_load_table(clone_path, &clone_tbl)) {
            fprintf(stderr, "FAIL: load clone.tsc\n");
            fuel_vehicle_free_catalog(&veh_cat);
            fuel_dpc_free_object(&world_tex);
            fuel_gfx_destroy_context(&gfx);
            return 1;
        }
        slot = fuel_vehicle_find_by_mesh(&veh_cat, vehicle_id);
        if (!slot) {
            slot = &veh_cat.items[0];
        }
        printf("Loaded %zu vehicles & %zu cloneclass rules | Active='%s' mass=%.1f kg\n",
            veh_cat.count, clone_tbl.count, slot->mesh_id, slot->params[2]);
    } else {
        printf("Smoke mode: using synthetic baseline vehicle slot\n");
    }

    /* 3. Initialize DINPUT8 / XINPUT1_3 / WINMM timer + fixed 60 Hz vehicle step */
    FuelDInput8State di;
    FuelXInputState xi;
    FuelWinmmTimer tm;
    fuel_dinput8_create(&di);
    fuel_xinput_init(&xi);
    fuel_winmm_time_set_event(&tm, 16u);
    xi.right_trigger[0] = 220u; /* ~86% throttle */
    xi.thumb_lx[0] = 6500;     /* subtle curve */

    FuelSimClock clk;
    FuelVehicleSimState sim;
    fuel_sim_clock_init(&clk, 60.0, res_scale);
    fuel_vehicle_sim_init(&sim, slot);

    uint64_t t0 = fuel_monotonic_ms();
    size_t last_drawn = 0u;
    for (uint32_t f = 0u; f < frames; ++f) {
        FuelInputState in_state;
        fuel_xinput_sample_merged(&di, &xi, 0u, &in_state);
        fuel_sim_step_vehicle(&clk, 1.0 / 60.0, &in_state, &sim);
        if (f + 1u == frames || (f % 30u) == 0u) {
            last_drawn = fuel_scene_render_3d_preview(
                &gfx, &sim, res_scale, has_world_tex ? &world_tex : NULL
            );
        }
    }
    uint64_t elapsed_ms = fuel_monotonic_ms() - t0;
    uint32_t crc = fuel_gfx_framebuffer_crc32(&gfx);

    printf("Simulated %u frames (%llu physics steps, t=%.2fs): speed=%.2f m/s pos=(%.2f, %.2f)\n",
        frames, (unsigned long long)clk.total_steps, clk.sim_time_s, sim.speed_mps, sim.x, sim.z);
    printf("3D pass primitives=%zu | elapsed=%llu ms | Framebuffer CRC32=0x%08x\n",
        last_drawn, (unsigned long long)elapsed_ms, crc);

    if (dump_ppm) {
        if (fuel_gfx_write_ppm(&gfx, dump_ppm)) {
            printf("Wrote 3D preview PPM to %s\n", dump_ppm);
        }
    }

    fuel_winmm_time_kill_event(&tm);
    fuel_dinput8_release(&di);
    fuel_clone_free_table(&clone_tbl);
    fuel_vehicle_free_catalog(&veh_cat);
    fuel_dpc_free_object(&world_tex);
    fuel_gfx_destroy_context(&gfx);
    return 0;
}
