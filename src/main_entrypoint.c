#include "fuel_core.h"

#include <stdio.h>
#include <string.h>

static const char *stage_name(FuelShimStage st) {
    switch (st) {
        case FUEL_STAGE_ENTRYPOINT:
            return "4A:entrypoint";
        case FUEL_STAGE_MENU:
            return "4B:menu";
        case FUEL_STAGE_GAMEPLAY:
            return "4C:gameplay";
        default:
            return "unknown";
    }
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1) ? argv[1] : ".";
    uint64_t t0 = fuel_monotonic_ms();

    printf("=== FUEL Portable Milestone 4A (entrypoint) Harness ===\n");
    printf("Asset root: %s\n", asset_root);

    if (!fuel_entrypoint_init(asset_root)) {
        fprintf(stderr, "Error: failed to verify read-only FUEL asset root: %s\n", asset_root);
        return 1;
    }
    printf("Entrypoint FS mount: OK (read-only)\n");

    const char *test_dpcs[] = {"DATAS\\LMENU.DPC", "DATAS\\BIKE.DPC"};
    for (size_t i = 0; i < sizeof(test_dpcs) / sizeof(test_dpcs[0]); ++i) {
        char resolved[1024];
        if (!fuel_resolve_asset_path(asset_root, test_dpcs[i], resolved, sizeof(resolved))) {
            fprintf(stderr, "Missing archive: %s\n", test_dpcs[i]);
            return 1;
        }
        FuelDpcHeader hdr;
        if (!fuel_dpc_open_header(resolved, &hdr)) {
            fprintf(stderr, "Failed to parse DPC header: %s\n", resolved);
            return 1;
        }
        uint32_t ok_cnt = 0;
        uint32_t tot_cnt = 0;
        if (!fuel_dpc_verify_block0_lzss(resolved, &ok_cnt, &tot_cnt)) {
            fprintf(stderr, "Failed Block 0 LZSS verification: %s\n", resolved);
            fuel_dpc_free_header(&hdr);
            return 1;
        }
        printf(
            "  DPC %-16s -> blocks=%u size=%u B | Block0 LZSS=%u/%u exact\n",
            test_dpcs[i],
            hdr.block_count,
            hdr.declared_file_size,
            ok_cnt,
            tot_cnt
        );
        fuel_dpc_free_header(&hdr);
    }

    const uint32_t sample_screens[][2] = {
        {1280u, 720u},
        {1920u, 1080u},
        {2880u, 1800u},
        {1440u, 900u},
    };
    printf("\nPortable UI Virtual Canvas Scaling (%ux%u -> target display):\n",
           FUEL_VIRTUAL_UI_WIDTH,
           FUEL_VIRTUAL_UI_HEIGHT);
    for (size_t i = 0; i < sizeof(sample_screens) / sizeof(sample_screens[0]); ++i) {
        FuelUiViewport vp = fuel_compute_ui_viewport(sample_screens[i][0], sample_screens[i][1]);
        printf(
            "  %4ux%-4u -> scale=%.4f rect=(%.1f, %.1f, %.1fx%.1f)\n",
            vp.screen_w,
            vp.screen_h,
            vp.scale,
            vp.offset_x,
            vp.offset_y,
            vp.scaled_w,
            vp.scaled_h
        );
    }

    size_t shim_count = 0;
    const FuelShimEntry *shims = fuel_get_entrypoint_shims(&shim_count);
    printf("\nIncremental Bring-Up Shim Table (%zu entries):\n", shim_count);
    for (size_t i = 0; i < shim_count; ++i) {
        printf(
            "  [%-13s] %-14s %-42s -> %s\n",
            stage_name(shims[i].stage),
            shims[i].dll_name,
            shims[i].symbol_name,
            shims[i].implemented ? "ACTIVE" : "DEFERRED"
        );
    }

    printf("\nMilestone 4A check completed in %llu ms.\n",
           (unsigned long long)(fuel_monotonic_ms() - t0));
    return 0;
}
