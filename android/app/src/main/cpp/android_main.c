#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "fuel_android.h"

#include <android/input.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <jni.h>

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "FuelAndroid", __VA_ARGS__)

typedef struct AndroidHostState {
    FuelAndroidRuntime runtime;
    FuelAndroidTouchPoint touches[8];
    size_t touch_count;
} AndroidHostState;

static AndroidHostState *g_active_host = NULL;
static atomic_int g_pending_ctrl_state = -1;
static atomic_bool g_has_pending_asset_root = false;
static char g_pending_asset_root[512] = {0};
static char g_telemetry_snapshot[160] = {0};

JNIEXPORT jstring JNICALL
Java_io_github_grey007_fuel_FuelNativeActivity_nativeGetTelemetryText(
    JNIEnv *env,
    jobject thiz
) {
    (void)thiz;
    if (!env) {
        return NULL;
    }
    return (*env)->NewStringUTF(env, g_telemetry_snapshot);
}

JNIEXPORT void JNICALL
Java_io_github_grey007_fuel_FuelNativeActivity_nativeOnAssetRootSelected(
    JNIEnv *env,
    jobject thiz,
    jstring path_or_uri
) {
    (void)thiz;
    if (!env || !path_or_uri) {
        return;
    }
    const char *utf = (*env)->GetStringUTFChars(env, path_or_uri, NULL);
    if (utf) {
        size_t len = strlen(utf);
        if (len >= sizeof(g_pending_asset_root)) {
            len = sizeof(g_pending_asset_root) - 1u;
        }
        memcpy(g_pending_asset_root, utf, len);
        g_pending_asset_root[len] = '\0';
        atomic_store(&g_has_pending_asset_root, true);
        (*env)->ReleaseStringUTFChars(env, path_or_uri, utf);
    }
}

JNIEXPORT void JNICALL
Java_io_github_grey007_fuel_FuelNativeActivity_nativeSetControllerConnected(
    JNIEnv *env,
    jobject thiz,
    jboolean connected
) {
    (void)env;
    (void)thiz;
    atomic_store(&g_pending_ctrl_state, connected ? 1 : 0);
}

static int32_t handle_input(struct android_app *app, AInputEvent *event) {
    AndroidHostState *host = (AndroidHostState *)app->userData;
    if (!host) {
        return 0;
    }

    int32_t ev_type = AInputEvent_getType(event);
    int32_t source = AInputEvent_getSource(event);
    if (ev_type == AINPUT_EVENT_TYPE_KEY) {
        int32_t act = AKeyEvent_getAction(event);
        int32_t code = AKeyEvent_getKeyCode(event);
        bool down = (act == AKEY_EVENT_ACTION_DOWN);
        if ((source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD
            || (source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK) {
            if (!host->runtime.controller_connected) {
                fuel_android_set_controller_connected(&host->runtime, true);
                host->touch_count = 0u;
            }
        }
        fuel_android_apply_keycode(&host->runtime.dinput, &host->runtime.xinput, code, down);
        return (code == AKEYCODE_BACK) ? 0 : 1;
    }

    if (ev_type != AINPUT_EVENT_TYPE_MOTION) {
        return 0;
    }

    if ((source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK
        || (source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD) {
        if (!host->runtime.controller_connected) {
            fuel_android_set_controller_connected(&host->runtime, true);
            host->touch_count = 0u;
        }
        float axis_x = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_X, 0u);
        float hat_x = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_HAT_X, 0u);
        float hat_y = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_HAT_Y, 0u);
        float steer_x = (hat_x < -0.25f || hat_x > 0.25f) ? hat_x : axis_x;
        float rt1 = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_RTRIGGER, 0u);
        float rt2 = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_GAS, 0u);
        float lt1 = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_LTRIGGER, 0u);
        float lt2 = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_BRAKE, 0u);
        fuel_dinput8_set_key(&host->runtime.dinput, 0x11u, hat_y < -0.5f);
        fuel_dinput8_set_key(&host->runtime.dinput, 0x1Fu, hat_y > 0.5f);
        fuel_dinput8_set_key(&host->runtime.dinput, 0x1Eu, hat_x < -0.5f);
        fuel_dinput8_set_key(&host->runtime.dinput, 0x20u, hat_x > 0.5f);
        fuel_android_apply_gamepad_axes(
            &host->runtime.xinput,
            0u,
            steer_x,
            rt1 > rt2 ? rt1 : rt2,
            lt1 > lt2 ? lt1 : lt2
        );
        return 1;
    }

    int32_t raw_action = AMotionEvent_getAction(event);
    int32_t action = raw_action & AMOTION_EVENT_ACTION_MASK;
    if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_CANCEL) {
        host->touch_count = 0u;
        return 1;
    }
    int32_t up_idx = (action == AMOTION_EVENT_ACTION_POINTER_UP)
        ? ((raw_action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT)
        : -1;
    size_t count = AMotionEvent_getPointerCount(event);
    size_t out_i = 0u;
    for (size_t i = 0u; i < count && out_i < 8u; ++i) {
        if ((int32_t)i == up_idx) {
            continue;
        }
        host->touches[out_i].x = AMotionEvent_getX(event, i);
        host->touches[out_i].y = AMotionEvent_getY(event, i);
        host->touches[out_i].active = true;
        out_i++;
    }
    host->touch_count = out_i;
    return 1;
}

static void handle_cmd(struct android_app *app, int32_t cmd) {
    AndroidHostState *host = (AndroidHostState *)app->userData;
    if (!host) {
        return;
    }
    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        if (app->window != NULL) {
            int32_t w = ANativeWindow_getWidth(app->window);
            int32_t h = ANativeWindow_getHeight(app->window);
            if (w > 0 && h > 0) {
                fuel_android_set_native_window(&host->runtime, app->window);
                fuel_android_on_window_created(&host->runtime, (uint32_t)w, (uint32_t)h, host->runtime.config.backend);
                LOGI("Window initialized: %ux%u backend=%s gpu=%s vk_swapchain=%s assets=%s",
                    host->runtime.surface_w,
                    host->runtime.surface_h,
                    host->runtime.gfx.caps.backend_name,
                    host->runtime.vk_info.device_found ? host->runtime.vk_info.device_name : "software",
                    host->runtime.vk_renderer.stats.has_swapchain ? "yes" : "no",
                    host->runtime.assets_mounted ? host->runtime.asset_root : "none");
            }
        }
        break;
    case APP_CMD_WINDOW_RESIZED:
        if (app->window != NULL) {
            int32_t w = ANativeWindow_getWidth(app->window);
            int32_t h = ANativeWindow_getHeight(app->window);
            if (w > 0 && h > 0) {
                fuel_android_on_window_resized(&host->runtime, (uint32_t)w, (uint32_t)h);
            }
        }
        break;
    case APP_CMD_TERM_WINDOW:
        fuel_android_on_window_destroyed(&host->runtime);
        fuel_android_set_native_window(&host->runtime, NULL);
        break;
    case APP_CMD_RESUME:
        if (app->activity && app->activity->externalDataPath) {
            FuelAndroidConfig latest_cfg;
            if (fuel_android_load_config(app->activity->externalDataPath, &latest_cfg)) {
                fuel_android_apply_config(&host->runtime, &latest_cfg);
            }
        }
        fuel_android_on_resume(&host->runtime);
        break;
    case APP_CMD_PAUSE:
        fuel_android_on_pause(&host->runtime);
        break;
    default:
        break;
    }
}

void android_main(struct android_app *app) {
    AndroidHostState host;
    memset(&host, 0, sizeof(host));
    g_active_host = &host;

    const char *ext_path = (app->activity && app->activity->externalDataPath)
        ? app->activity->externalDataPath
        : "";
    const char *env_ext = getenv("EXTERNAL_STORAGE");
    char env_fuel[512];
    env_fuel[0] = '\0';
    if (env_ext && env_ext[0] != '\0' && strlen(env_ext) + 6u < sizeof(env_fuel)) {
        memcpy(env_fuel, env_ext, strlen(env_ext));
        memcpy(env_fuel + strlen(env_ext), "/FUEL", 6u);
    }

    const char *candidates[5] = {
        ext_path,
        env_fuel,
        "/storage/emulated/0/FUEL",
        "/sdcard/FUEL",
        ""
    };
    char discovered[512];
    const char *initial_root = ext_path;
    if (fuel_android_discover_asset_root(ext_path, candidates, 5u, discovered, sizeof(discovered))) {
        initial_root = discovered;
    }

    FuelAndroidConfig cfg;
    (void)fuel_android_load_config(ext_path, &cfg);
    (void)fuel_android_init(&host.runtime, initial_root, cfg.res_scale);
    fuel_android_apply_config(&host.runtime, &cfg);

    app->userData = &host;
    app->onAppCmd = handle_cmd;
    app->onInputEvent = handle_input;

    uint64_t prev_ms = fuel_monotonic_ms();
    while (1) {
        int events = 0;
        void *poll_data = NULL;
        int timeout_ms = (host.runtime.lifecycle == FUEL_ANDROID_STATE_RESUMED && host.runtime.has_window) ? 0 : -1;
        while (ALooper_pollOnce(timeout_ms, NULL, &events, &poll_data) >= 0) {
            struct android_poll_source *source = (struct android_poll_source *)poll_data;
            if (source != NULL) {
                source->process(app, source);
            }
            if (app->destroyRequested != 0) {
                g_active_host = NULL;
                fuel_android_shutdown(&host.runtime);
                return;
            }
            timeout_ms = 0;
        }

        if (atomic_exchange(&g_has_pending_asset_root, false)) {
            bool ok = fuel_android_remount_assets(&host.runtime, g_pending_asset_root);
            LOGI("Asset root applied '%s' -> mounted=%s", g_pending_asset_root, ok ? "yes" : "no");
        }

        int ctrl_upd = atomic_exchange(&g_pending_ctrl_state, -1);
        if (ctrl_upd >= 0) {
            bool connected = (ctrl_upd != 0);
            fuel_android_set_controller_connected(&host.runtime, connected);
            if (connected) {
                host.touch_count = 0u;
            }
            LOGI("Controller %s -> touch_overlay=%s",
                connected ? "CONNECTED" : "DISCONNECTED",
                fuel_android_should_show_touch_overlay(&host.runtime) ? "VISIBLE" : "HIDDEN");
        }

        uint64_t now_ms = fuel_monotonic_ms();
        double dt = (double)(now_ms - prev_ms) / 1000.0;
        prev_ms = now_ms;
        if (dt <= 0.0) {
            dt = 1.0 / 60.0;
        }
        (void)fuel_android_tick_frame(&host.runtime, dt, host.touches, host.touch_count);
        memcpy(g_telemetry_snapshot, host.runtime.telemetry.hud_text, sizeof(g_telemetry_snapshot));
        g_telemetry_snapshot[sizeof(g_telemetry_snapshot) - 1u] = '\0';

        /* Lightweight CPU frame pacing avoids busy-spinning on low-end / battery-limited devices */
        uint32_t cap_hz = host.runtime.target_hz >= 30u ? host.runtime.target_hz : 60u;
        uint64_t budget_ms = 1000u / cap_hz;
        uint64_t frame_ms = fuel_monotonic_ms() - now_ms;
        if (budget_ms > frame_ms + 1u) {
            uint64_t sleep_ms = budget_ms - frame_ms - 1u;
            struct timespec ts;
            ts.tv_sec = (time_t)(sleep_ms / 1000u);
            ts.tv_nsec = (long)((sleep_ms % 1000u) * 1000000ULL);
            nanosleep(&ts, NULL);
        }
    }
}
