#define _POSIX_C_SOURCE 200809L

#include "fuel_android.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int g_and_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_and_failures++;                                                  \
        }                                                                      \
    } while (0)

static void test_saf_uri_and_locator(const char *asset_root) {
    char out[512];

    CHECK(fuel_uri_to_posix_path("file:///storage/emulated/0/My%20Games/FUEL/", out, sizeof(out))
        && strcmp(out, "/storage/emulated/0/My Games/FUEL") == 0,
        "decode file:// URI with percent spaces");

    CHECK(fuel_uri_to_posix_path(
        "content://com.android.externalstorage.documents/tree/primary%3AFUEL", out, sizeof(out))
        && strcmp(out, "/storage/emulated/0/FUEL") == 0,
        "decode primary SAF tree URI");

    CHECK(fuel_uri_to_posix_path(
        "content://com.android.externalstorage.documents/tree/1A2B-3C4D%3AGames%2FFUEL/document/1A2B-3C4D%3AGames%2FFUEL",
        out, sizeof(out))
        && strcmp(out, "/storage/1A2B-3C4D/Games/FUEL") == 0,
        "decode external SD SAF tree URI");

    CHECK(!fuel_uri_to_posix_path(
        "content://com.android.externalstorage.documents/tree/primary%3A..%2Fetc", out, sizeof(out)),
        "reject percent-encoded traversal in SAF URI");
    CHECK(!fuel_uri_to_posix_path("file:///storage/emulated/0/%00evil", out, sizeof(out)),
        "reject NUL byte smuggling");
    CHECK(!fuel_uri_to_posix_path("content://com.android.providers.downloads.documents/bad", out, sizeof(out)),
        "reject non-tree SAF URI");

    /* Save/load roundtrip inside git-ignored _output scratch dir */
    (void)mkdir("_output", 0755);
    CHECK(fuel_android_save_asset_root(
        "_output", "content://com.android.externalstorage.documents/tree/primary%3AFUEL"),
        "save normalized SAF root");
    CHECK(fuel_android_load_saved_asset_root("_output", out, sizeof(out))
        && strcmp(out, "/storage/emulated/0/FUEL") == 0,
        "load saved SAF root");
    (void)remove("_output/fuel_asset_root.txt");

    const char *candidates[2] = {"/nonexistent/fuel_path_xyz", asset_root};
    if (fuel_entrypoint_init(asset_root)) {
        CHECK(fuel_android_discover_asset_root(NULL, candidates, 2u, out, sizeof(out)),
            "discover real FUEL asset root from candidate list");
    } else {
        CHECK(!fuel_android_discover_asset_root(NULL, candidates, 2u, out, sizeof(out)),
            "asset-free discover returns false safely");
    }
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1 && argv[1][0] != '-') ? argv[1] : ".";
    test_saf_uri_and_locator(asset_root);

    FuelAndroidRuntime rt;
    CHECK(fuel_android_init(&rt, asset_root, 0.75f), "init android runtime");
    CHECK(rt.lifecycle == FUEL_ANDROID_STATE_CREATED, "initial state CREATED");

    if (fuel_entrypoint_init(asset_root)) {
        CHECK(rt.assets_mounted, "real assets mounted via remount/init");
    } else {
        CHECK(!rt.assets_mounted, "asset-free assets_mounted is false");
    }

    fuel_android_on_window_created(&rt, 2880u, 1800u, FUEL_GFX_BACKEND_HEADLESS);
    CHECK(rt.has_window && rt.surface_w == 2880u && rt.surface_h == 1800u, "2880x1800 window created");
    CHECK(fabsf(rt.ui_viewport.scale - 2.25f) < 1e-4f, "16:10 viewport scaled dynamically");

    CHECK(fuel_android_tick_frame(&rt, 1.0 / 60.0, NULL, 0u) == 0u, "paused tick skipped");

    fuel_android_on_resume(&rt);
    FuelAndroidTouchPoint touches[2] = {
        {2880.0f * 0.85f, 1800.0f * 0.75f, true},
        {2880.0f * 0.35f, 1800.0f * 0.70f, true}
    };
    size_t drawn = 0u;
    for (int f = 0; f < 30; ++f) {
        drawn = fuel_android_tick_frame(&rt, 1.0 / 60.0, touches, 2u);
    }
    CHECK(drawn > 20u && rt.vehicle_sim.speed_mps > 0.5, "resumed Android ticks advance vehicle & scene");

    fuel_android_on_window_resized(&rt, 1920u, 1080u);
    CHECK(rt.surface_w == 1920u && rt.surface_h == 1080u && fabsf(rt.ui_viewport.scale - 1.5f) < 1e-4f,
        "window resize updates surface & UI viewport");

    CHECK(!fuel_android_remount_assets(&rt, "/nonexistent/invalid_saf_dir"), "remount nonexistent fails safely");
    fuel_android_on_pause(&rt);
    fuel_android_on_window_destroyed(&rt);
    CHECK(!rt.has_window, "window destroyed cleanly");
    fuel_android_shutdown(&rt);

    if (g_and_failures > 0) {
        fprintf(stderr, "FAILED %d android bridge assertions\n", g_and_failures);
        return 1;
    }
    printf("ALL Phase 5 Step 5A/5B android_bridge tests PASSED!\n");
    return 0;
}
