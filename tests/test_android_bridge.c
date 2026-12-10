#include "fuel_android.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_and_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_and_failures++;                                                  \
        }                                                                      \
    } while (0)

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1 && argv[1][0] != '-') ? argv[1] : ".";
    FuelAndroidRuntime rt;
    CHECK(fuel_android_init(&rt, asset_root, 0.75f), "init android runtime");
    CHECK(rt.lifecycle == FUEL_ANDROID_STATE_CREATED, "initial state CREATED");

    /* Pause/resume & dynamic resize across portrait/landscape/16:10 display ratios */
    fuel_android_on_window_created(&rt, 2880u, 1800u, FUEL_GFX_BACKEND_HEADLESS);
    CHECK(rt.has_window && rt.surface_w == 2880u && rt.surface_h == 1800u, "2880x1800 window created");
    CHECK(fabsf(rt.ui_viewport.scale - 2.25f) < 1e-4f, "16:10 viewport scaled dynamically");

    /* Paused tick must not mutate simulation or render */
    CHECK(fuel_android_tick_frame(&rt, 1.0 / 60.0, NULL, 0u) == 0u, "paused tick skipped");

    fuel_android_on_resume(&rt);
    FuelAndroidTouchPoint touches[2] = {
        {2880.0f * 0.85f, 1800.0f * 0.75f, true}, /* right-bottom throttle */
        {2880.0f * 0.35f, 1800.0f * 0.70f, true}  /* left steering right */
    };
    size_t drawn = 0u;
    for (int f = 0; f < 30; ++f) {
        drawn = fuel_android_tick_frame(&rt, 1.0 / 60.0, touches, 2u);
    }
    CHECK(drawn > 20u && rt.vehicle_sim.speed_mps > 0.5, "resumed Android ticks advance vehicle & scene");

    fuel_android_on_window_resized(&rt, 1920u, 1080u);
    CHECK(rt.surface_w == 1920u && rt.surface_h == 1080u && fabsf(rt.ui_viewport.scale - 1.5f) < 1e-4f,
        "window resize updates surface & UI viewport");

    fuel_android_on_pause(&rt);
    fuel_android_on_window_destroyed(&rt);
    CHECK(!rt.has_window, "window destroyed cleanly");
    fuel_android_shutdown(&rt);

    if (g_and_failures > 0) {
        fprintf(stderr, "FAILED %d android bridge assertions\n", g_and_failures);
        return 1;
    }
    printf("ALL Phase 5 Step 5A android_bridge tests PASSED!\n");
    return 0;
}
