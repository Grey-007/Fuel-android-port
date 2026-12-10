#include "fuel_ext.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_ext_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_ext_failures++;                                                  \
        }                                                                      \
    } while (0)

static void test_vulkan_probe_nonfatal(void) {
    FuelVulkanDeviceInfo info;
    bool ok = fuel_vulkan_probe_device(&info);
    if (ok) {
        CHECK(info.loader_opened && info.instance_created && info.device_found,
            "Vulkan probe consistent when device present");
        CHECK(info.device_name[0] != '\0', "Vulkan device name populated");
        CHECK(info.graphics_queue_count >= 1u, "Vulkan exposes graphics queue");
    } else {
        /* Headless CI / QEMU safely reports no Vulkan device without crashing. */
        CHECK(!info.device_found, "Headless Vulkan fallback consistent");
    }
}

static void test_overrides_mesh_and_recomp(const char *asset_root) {
    char vp_path[1024];
    char bike_path[1024];
    CHECK(fuel_resolve_asset_path(asset_root, "Param\\VehiclesParam.tsc", vp_path, sizeof(vp_path)),
        "resolve VehiclesParam.tsc");
    CHECK(fuel_resolve_asset_path(asset_root, "DATAS\\BIKE.DPC", bike_path, sizeof(bike_path)),
        "resolve BIKE.DPC");

    FuelVehicleCatalog cat;
    CHECK(fuel_vehicle_load_catalog(vp_path, &cat), "load VehiclesParam catalog");

    FuelOverrideTable tbl;
    memset(&tbl, 0, sizeof(tbl));
    CHECK(fuel_override_parse_line(&tbl, "# comment line ignored"), "ignore comment line");
    CHECK(fuel_override_parse_line(&tbl, "clone_vehicle CLONE_BIKE_TEST MESH_ID_MUSCLE_ROAD_6"),
        "parse clone_vehicle");
    CHECK(fuel_override_parse_line(&tbl, "override_pp CLONE_BIKE_TEST 2 900.0"),
        "parse override_pp");
    CHECK(fuel_override_parse_line(&tbl, "swap_object 0x329ecce8 0xe10f84ec 0x329ecce8 0x12345678 mods/custom.bin"),
        "parse swap_object");
    CHECK(!fuel_override_parse_line(&tbl, "override_pp CLONE_BIKE_TEST 999 1.0"),
        "reject out-of-range pp_index");

    uint32_t out_c = 0u, out_o = 0u;
    const char *out_src = NULL;
    fuel_override_resolve_object(&tbl, 0x329ecce8u, 0xe10f84ecu, &out_c, &out_o, &out_src);
    CHECK(out_o == 0x12345678u && out_src != NULL && strcmp(out_src, "mods/custom.bin") == 0,
        "swapped object CRC & source resolved");

    FuelVehicleSlot orig_slot, mod_slot;
    CHECK(fuel_vehicle_apply_overrides(&cat, &tbl, "MESH_ID_MUSCLE_ROAD_6", &orig_slot),
        "apply untouched base vehicle");
    CHECK(fuel_vehicle_apply_overrides(&cat, &tbl, "CLONE_BIKE_TEST", &mod_slot),
        "apply cloned & overridden vehicle");
    CHECK(fabsf(orig_slot.params[2] - 1500.0f) < 0.01f, "base vehicle untouched at 1500 kg");
    CHECK(fabsf(mod_slot.params[2] - 900.0f) < 0.01f, "cloned vehicle mass overridden to 900 kg");

    FuelDpcObject mesh_obj;
    CHECK(fuel_dpc_read_pool_object(bike_path, 0x1df01u, 4u * 1024u * 1024u, &mesh_obj),
        "read BIKE.DPC 0x1df01 mesh");
    FuelMeshChunkStats mstats;
    CHECK(fuel_mesh_inspect_chunk(&mesh_obj, &mstats), "inspect 0x329ecce8 chunk");
    CHECK(mstats.byte_size == 0x16852u && mstats.int16_triplet_count > 10000u && mstats.payload_crc32 != 0u,
        "mesh chunk stats valid");
    fuel_dpc_free_object(&mesh_obj);

    const FuelShimEntry *d3d_thunk = fuel_recomp_lookup_thunk("d3d9.dll", "Direct3DCreate9");
    CHECK(d3d_thunk != NULL && d3d_thunk->implemented, "d3d9 thunk active");
    FuelRecompStageSummary stages[3];
    fuel_recomp_summarize_stages(stages);
    CHECK(stages[0].total_entries > 0u && stages[0].active_entries == stages[0].total_entries,
        "all 4A entrypoint shims active");
    CHECK(stages[2].active_entries == stages[2].total_entries,
        "4C gameplay shims active");

    fuel_override_free(&tbl);
    fuel_vehicle_free_catalog(&cat);
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1) ? argv[1] : ".";
    test_vulkan_probe_nonfatal();
    test_overrides_mesh_and_recomp(asset_root);
    if (g_ext_failures > 0) {
        fprintf(stderr, "FAILED %d assertions\n", g_ext_failures);
        return 1;
    }
    printf("ALL Milestone 4D extensibility/Vulkan/override tests PASSED!\n");
    return 0;
}
