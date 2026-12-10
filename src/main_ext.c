#include "fuel_ext.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    const char *asset_root = ".";
    const char *override_file = NULL;
    bool smoke_mode = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--overrides") == 0 && i + 1 < argc) {
            override_file = argv[++i];
        } else if (strcmp(argv[i], "--smoke") == 0) {
            smoke_mode = true;
        } else if (argv[i][0] != '-') {
            asset_root = argv[i];
        } else {
            fprintf(stderr, "Usage: %s [asset_root] [--overrides <manifest>] [--smoke]\n", argv[0]);
            return 2;
        }
    }

    printf("=== FUEL Milestone 4D Extensibility, GPU Probe & Override Harness ===\n");
    if (!smoke_mode && !fuel_entrypoint_init(asset_root)) {
        fprintf(stderr, "FAIL: fuel_entrypoint_init(%s)\n", asset_root);
        return 1;
    }

    /* 1. Live Vulkan physical device query (or safe headless fallback on CI/non-GPU). */
    FuelVulkanDeviceInfo vk;
    if (fuel_vulkan_probe_device(&vk)) {
        printf("Vulkan GPU: '%s' api=%u.%u.%u vendor=0x%04x dev=0x%04x queues=%u (BC=%s ETC2=%s ASTC=%s)\n",
            vk.device_name,
            (vk.api_version >> 22) & 0x7Fu,
            (vk.api_version >> 12) & 0x3FFu,
            vk.api_version & 0xFFFu,
            vk.vendor_id,
            vk.device_id,
            vk.graphics_queue_count,
            vk.supports_bc ? "yes" : "no",
            vk.supports_etc2 ? "yes" : "no",
            vk.supports_astc_ldr ? "yes" : "no");
    } else {
        printf("Vulkan GPU: unavailable (loader=%s instance=%s); software headless active\n",
            vk.loader_opened ? "yes" : "no",
            vk.instance_created ? "yes" : "no");
    }

    /* 2. Inspect real BIKE.DPC 0x52f79f96 rig descriptor & 0x329ecce8 pool mesh chunk */
    char bike_path[1024];
    if (!smoke_mode
        && fuel_resolve_asset_path(asset_root, "DATAS\\BIKE.DPC", bike_path, sizeof(bike_path))) {
        FuelDpcBlockObjects blk0;
        if (fuel_dpc_load_block0_objects(bike_path, &blk0)) {
            uint32_t rig_count = 0u, wheel_rigs = 0u;
            for (size_t i = 0; i < blk0.count; ++i) {
                if (blk0.items[i].header.class_crc == 0x52f79f96u) {
                    FuelRigDescriptorStats rstats;
                    if (fuel_rig_inspect_descriptor(&blk0.items[i], &rstats)) {
                        rig_count++;
                        if (rstats.has_wheel) wheel_rigs++;
                    }
                }
            }
            printf("BIKE.DPC Block 0: %u rig descriptors (0x52f79f96), %u with WHEEL tags\n",
                rig_count, wheel_rigs);
            fuel_dpc_free_block_objects(&blk0);
        }

        FuelDpcObject pool_mesh;
        if (fuel_dpc_read_pool_object(bike_path, 0x1df01u, 4u * 1024u * 1024u, &pool_mesh)) {
            FuelMeshChunkStats mstats;
            if (fuel_mesh_inspect_chunk(&pool_mesh, &mstats)) {
                printf("BIKE.DPC Pool 0x329ecce8 obj=0x%08x: %zu B (%zu int16 triplets, crc=0x%08x)\n",
                    mstats.object_crc, mstats.byte_size, mstats.int16_triplet_count, mstats.payload_crc32);
            }
            fuel_dpc_free_object(&pool_mesh);
        }
    }

    /* 3. Data-driven vehicle cloning + VehiclePP overrides + A/B handling benchmark */
    char vp_path[1024];
    FuelVehicleCatalog cat;
    memset(&cat, 0, sizeof(cat));
    FuelVehicleSlot smoke_base;
    memset(&smoke_base, 0, sizeof(smoke_base));
    if (smoke_mode) {
        snprintf(smoke_base.mesh_id, sizeof(smoke_base.mesh_id), "MESH_ID_MUSCLE_ROAD_6");
        smoke_base.params[2] = 1500.0f;
        smoke_base.present[2] = 1u;
        smoke_base.params[6] = 1.45f;
        smoke_base.present[6] = 1u;
        smoke_base.param_count = 3u;
        cat.items = &smoke_base;
        cat.count = 1u;
    } else if (!fuel_resolve_asset_path(asset_root, "Param\\VehiclesParam.tsc", vp_path, sizeof(vp_path))
        || !fuel_vehicle_load_catalog(vp_path, &cat)) {
        fprintf(stderr, "FAIL: load VehiclesParam.tsc\n");
        return 1;
    }

    FuelOverrideTable overrides;
    memset(&overrides, 0, sizeof(overrides));
    if (override_file) {
        if (!fuel_override_load_file(override_file, &overrides)) {
            fprintf(stderr, "FAIL: load override file %s\n", override_file);
            fuel_vehicle_free_catalog(&cat);
            return 1;
        }
    } else {
        fuel_override_parse_line(&overrides, "clone_vehicle CUSTOM_DUNE_PRO MESH_ID_MUSCLE_ROAD_6");
        fuel_override_parse_line(&overrides, "override_pp CUSTOM_DUNE_PRO 2 1180.0");
        fuel_override_parse_line(&overrides, "override_pp CUSTOM_DUNE_PRO 6 1.72");
        fuel_override_parse_line(&overrides, "swap_object 0x329ecce8 0xe10f84ec 0x329ecce8 0xdeadbeef custom/dune.bin");
    }

    FuelVehicleSlot orig_slot, mod_slot;
    fuel_vehicle_apply_overrides(&cat, &overrides, "MESH_ID_MUSCLE_ROAD_6", &orig_slot);
    fuel_vehicle_apply_overrides(&cat, &overrides, "CUSTOM_DUNE_PRO", &mod_slot);

    FuelSimClock c_orig, c_mod;
    FuelVehicleSimState s_orig, s_mod;
    fuel_sim_clock_init(&c_orig, 60.0, 1.0f);
    fuel_sim_clock_init(&c_mod, 60.0, 1.0f);
    fuel_vehicle_sim_init(&s_orig, &orig_slot);
    fuel_vehicle_sim_init(&s_mod, &mod_slot);

    FuelInputState in_test = {0};
    in_test.throttle = 1.0f;
    in_test.steer = 0.35f;
    for (int f = 0; f < 180; ++f) {
        fuel_sim_step_vehicle(&c_orig, 1.0 / 60.0, &in_test, &s_orig);
        fuel_sim_step_vehicle(&c_mod, 1.0 / 60.0, &in_test, &s_mod);
    }

    printf("Orig '%s' (mass=%.0f kg): 3.0s speed=%.2f m/s dist=%.2f m\n",
        orig_slot.mesh_id, s_orig.mass_kg, s_orig.speed_mps, s_orig.z);
    printf("Mod  '%s' (mass=%.0f kg): 3.0s speed=%.2f m/s dist=%.2f m\n",
        mod_slot.mesh_id, s_mod.mass_kg, s_mod.speed_mps, s_mod.z);

    /* 4. Recomp Win32 stage readiness summary */
    FuelRecompStageSummary stages[3];
    fuel_recomp_summarize_stages(stages);
    printf("Win32 Shims Readiness: 4A=%zu/%zu | 4B=%zu/%zu | 4C=%zu/%zu\n",
        stages[0].active_entries, stages[0].total_entries,
        stages[1].active_entries, stages[1].total_entries,
        stages[2].active_entries, stages[2].total_entries);

    fuel_override_free(&overrides);
    if (!smoke_mode) {
        fuel_vehicle_free_catalog(&cat);
    }
    return 0;
}
