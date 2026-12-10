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

static void test_touch_zones_and_gamepad_bridge(void) {
    FuelUiViewport vp_pad6 = fuel_compute_ui_viewport(2880u, 1800u);
    FuelAndroidTouchZones zones;
    fuel_android_compute_touch_zones(&vp_pad6, &zones);

    /* Ensure 16:10 virtual buttons stay strictly inside [90 .. 1710] letterboxed safe area */
    CHECK(zones.steer_pad.y >= 90 && zones.steer_pad.y + zones.steer_pad.h <= 1710,
        "16:10 steer pad anchored inside safe viewport");
    CHECK(zones.throttle_btn.x > zones.brake_btn.x && zones.throttle_btn.w > 0,
        "throttle positioned right of brake");

    FuelDInput8State di;
    FuelXInputState xi;
    CHECK(fuel_dinput8_create(&di), "create DI state");
    CHECK(fuel_xinput_init(&xi), "init XI state");

    FuelAndroidTouchPoint touches[2] = {
        {(float)zones.throttle_btn.x + (float)zones.throttle_btn.w * 0.5f,
         (float)zones.throttle_btn.y + (float)zones.throttle_btn.h * 0.5f, true},
        {(float)zones.steer_pad.x + (float)zones.steer_pad.w * 0.85f,
         (float)zones.steer_pad.y + (float)zones.steer_pad.h * 0.5f, true}
    };
    FuelInputState touch_in;
    fuel_android_update_touch_input(&vp_pad6, touches, 2u, &di, &touch_in);
    CHECK(touch_in.throttle > 0.99f && touch_in.steer > 0.5f,
        "touch hits mapped throttle & right steer");
    CHECK((di.key_state[0x20u] & 0x80u) != 0u, "touch steer right mirrors to DI D key");

    /* Hardware Android GameController axes & buttons */
    fuel_dinput8_set_key(&di, 0x20u, false);
    fuel_android_apply_gamepad_axes(&xi, 0u, -0.75f, 0.9f, 0.0f);
    fuel_android_apply_keycode(&di, &xi, 96, true);  /* AKEYCODE_BUTTON_A -> handbrake */
    fuel_android_apply_keycode(&di, &xi, 19, true);  /* AKEYCODE_DPAD_UP -> W */
    FuelInputState gp_in;
    fuel_xinput_sample_merged(&di, &xi, 0u, &gp_in);
    CHECK(gp_in.throttle > 0.99f && gp_in.steer < -0.7f && gp_in.handbrake,
        "Android gamepad axes & keycodes merged into DI+XI");

    /* Portable auto resolution scale across different phone/tablet panels */
    CHECK(fabsf(fuel_android_pick_auto_res_scale(1920u, 1080u) - 1.0f) < 1e-4f,
        "1080p phone auto res_scale == 1.0");
    CHECK(fabsf(fuel_android_pick_auto_res_scale(2880u, 1800u) - 0.75f) < 1e-4f,
        "2880x1800 high-DPI tablet auto res_scale == 0.75");

    (void)mkdir("_output", 0755);
    FuelAndroidConfig wcfg;
    fuel_android_config_defaults(&wcfg);
    wcfg.res_scale = 0.50f;
    wcfg.target_hz = 120u;
    wcfg.backend = FUEL_GFX_BACKEND_VULKAN;
    wcfg.overlay_mode = FUEL_OVERLAY_ALWAYS_HIDE;
    wcfg.controller_deadzone = 0.22f;
    wcfg.audio_enabled = false;
    wcfg.show_fps = true;
    wcfg.show_ram = true;
    wcfg.show_cpu = true;
    CHECK(fuel_android_save_config("_output", &wcfg), "save expanded launcher fuel_runtime.cfg");

    FuelAndroidConfig rcfg;
    CHECK(fuel_android_load_config("_output", &rcfg), "load fuel_runtime.cfg");
    CHECK(fabsf(rcfg.res_scale - 0.5f) < 1e-4f
        && rcfg.target_hz == 120u
        && rcfg.backend == FUEL_GFX_BACKEND_VULKAN
        && rcfg.overlay_mode == FUEL_OVERLAY_ALWAYS_HIDE
        && fabsf(rcfg.controller_deadzone - 0.22f) < 1e-3f
        && !rcfg.audio_enabled
        && rcfg.show_fps && rcfg.show_ram && rcfg.show_cpu,
        "expanded launcher config fields roundtrip");

    FuelTelemetryState tm;
    fuel_telemetry_init(&tm);
    fuel_telemetry_sample(&tm, 1.0 / 60.0, &rcfg);
    CHECK(strstr(tm.hud_text, "FPS ") != NULL
        && strstr(tm.hud_text, "RAM ") != NULL
        && strstr(tm.hud_text, "CPU ") != NULL,
        "telemetry formats FPS, RAM and CPU HUD string");
    (void)remove("_output/fuel_runtime.cfg");
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1 && argv[1][0] != '-') ? argv[1] : ".";
    test_saf_uri_and_locator(asset_root);
    test_touch_zones_and_gamepad_bridge();

    FuelAndroidRuntime rt;
    CHECK(fuel_android_init(&rt, asset_root, 0.0f), "init android runtime with auto scale");
    CHECK(rt.lifecycle == FUEL_ANDROID_STATE_CREATED, "initial state CREATED");

    if (fuel_entrypoint_init(asset_root)) {
        CHECK(rt.assets_mounted, "real assets mounted via remount/init");
    } else {
        CHECK(!rt.assets_mounted, "asset-free assets_mounted is false");
    }

    fuel_android_on_window_created(&rt, 2880u, 1800u, FUEL_GFX_BACKEND_HEADLESS);
    CHECK(rt.has_window && rt.surface_w == 2880u && rt.surface_h == 1800u, "2880x1800 window created");
    CHECK(fabsf(rt.res_scale - 0.75f) < 1e-4f, "auto scale picks 0.75 on high-DPI panel");
    CHECK(fabsf(rt.ui_viewport.scale - 2.25f) < 1e-4f, "16:10 viewport scaled dynamically");

    CHECK(fuel_android_tick_frame(&rt, 1.0 / 60.0, NULL, 0u) == 0u, "paused tick skipped");

    fuel_android_on_resume(&rt);
    CHECK(fuel_android_should_show_touch_overlay(&rt), "touch overlay visible before controller attaches");

    /* Controller connects -> touch overlay hides and touch touches are ignored */
    fuel_android_set_controller_connected(&rt, true);
    CHECK(!fuel_android_should_show_touch_overlay(&rt), "touch overlay disappears when controller connected");
    fuel_android_apply_gamepad_axes(&rt.xinput, 0u, 0.25f, 0.85f, 0.0f);
    size_t drawn = 0u;
    for (int f = 0; f < 30; ++f) {
        drawn = fuel_android_tick_frame(&rt, 1.0 / 60.0, NULL, 0u);
    }
    CHECK(drawn > 20u && rt.vehicle_sim.speed_mps > 0.5,
        "resumed Android gamepad-only ticks advance vehicle & scene");

    /* Controller disconnects -> sticks zero cleanly & touch overlay reappears */
    fuel_android_set_controller_connected(&rt, false);
    CHECK(fuel_android_should_show_touch_overlay(&rt), "touch overlay reappears when controller disconnects");
    CHECK(rt.xinput.right_trigger[0] == 0u && rt.xinput.thumb_lx[0] == 0,
        "disconnect resets stuck triggers/axes");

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
    printf("ALL Phase 5 android_bridge + touch/gamepad tests PASSED!\n");
    return 0;
}
