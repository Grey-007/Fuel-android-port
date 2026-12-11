#ifndef FUEL_ANDROID_H
#define FUEL_ANDROID_H

#include "fuel_ext.h"
#include "fuel_vk_live.h"
#include "fuel_vk_swapchain.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum FuelAndroidLifecycleState {
    FUEL_ANDROID_STATE_STOPPED = 0,
    FUEL_ANDROID_STATE_CREATED = 1,
    FUEL_ANDROID_STATE_RESUMED = 2,
    FUEL_ANDROID_STATE_PAUSED = 3
} FuelAndroidLifecycleState;

typedef struct FuelAndroidTouchPoint {
    float x;
    float y;
    bool active;
} FuelAndroidTouchPoint;

typedef struct FuelAndroidRect {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} FuelAndroidRect;

typedef struct FuelAndroidTouchZones {
    FuelAndroidRect steer_pad;
    FuelAndroidRect throttle_btn;
    FuelAndroidRect brake_btn;
    FuelAndroidRect handbrake_btn;
} FuelAndroidTouchZones;

typedef enum FuelTouchOverlayMode {
    FUEL_OVERLAY_AUTO = 0,        /* Hide automatically when BT/USB controller connected */
    FUEL_OVERLAY_ALWAYS_SHOW = 1,
    FUEL_OVERLAY_ALWAYS_HIDE = 2
} FuelTouchOverlayMode;

typedef struct FuelTelemetryState {
    double fps;
    double frame_time_ms;
    double cpu_percent;
    uint64_t process_rss_kb;
    uint64_t sys_ram_used_mb;
    uint64_t sys_ram_total_mb;
    uint32_t frame_accum;
    double elapsed_accum;
    uint64_t prev_cpu_ns;
    uint64_t prev_wall_ns;
    char hud_text[160];
} FuelTelemetryState;

typedef struct FuelAndroidConfig {
    float res_scale;                 /* 0.0f = auto from window size; else [0.25 .. 1.0] */
    uint32_t target_hz;              /* e.g., 60 / 90 / 120 / 144 */
    double fixed_physics_hz;         /* fixed simulation tick rate (default 60.0) */
    FuelGfxBackendKind backend;      /* AUTO / VULKAN / GLES / HEADLESS */
    FuelTouchOverlayMode overlay_mode;
    float controller_deadzone;       /* [0.05 .. 0.35], default 0.15 */
    bool audio_enabled;
    bool vsync;
    bool show_fps;
    bool show_ram;
    bool show_cpu;
} FuelAndroidConfig;

typedef struct FuelX86Vm FuelX86Vm;

typedef struct FuelAndroidRuntime {
    FuelAndroidLifecycleState lifecycle;
    bool has_window;
    uint32_t surface_w;
    uint32_t surface_h;
    float res_scale;
    bool auto_res_scale;
    uint32_t target_hz;
    FuelUiViewport ui_viewport;
    char asset_root[512];
    bool assets_mounted;
    char exe_path[512];
    bool x86_vm_active;
    FuelX86Vm *x86_vm;
    FuelDInput8State dinput;
    FuelXInputState xinput;
    bool controller_connected;
    bool show_touch_overlay;
    FuelAndroidTouchZones touch_zones;
    FuelGfxContext gfx;
    FuelVkRenderer vk_renderer;
    FuelVkLiveScene vk_live_scene;
    void *native_window;
    FuelSimClock sim_clock;
    FuelVehicleSimState vehicle_sim;
    FuelVulkanDeviceInfo vk_info;
    FuelAndroidConfig config;
    FuelTelemetryState telemetry;
    uint64_t system_ram_mb;
    bool low_memory_mode;
} FuelAndroidRuntime;

bool fuel_android_init(
    FuelAndroidRuntime *rt,
    const char *external_asset_root,
    float res_scale
);

void fuel_android_set_native_window(FuelAndroidRuntime *rt, void *native_window);
void fuel_android_on_window_created(
    FuelAndroidRuntime *rt,
    uint32_t width,
    uint32_t height,
    FuelGfxBackendKind preferred_backend
);

void fuel_android_on_window_resized(
    FuelAndroidRuntime *rt,
    uint32_t width,
    uint32_t height
);

void fuel_android_on_window_destroyed(FuelAndroidRuntime *rt);
void fuel_android_on_pause(FuelAndroidRuntime *rt);
void fuel_android_on_resume(FuelAndroidRuntime *rt);

/* Step 5C: FuelUiViewport-anchored Touch Overlay & GameController bridge */
void fuel_android_compute_touch_zones(
    const FuelUiViewport *vp,
    FuelAndroidTouchZones *out_zones
);

void fuel_android_update_touch_input(
    const FuelUiViewport *vp,
    const FuelAndroidTouchPoint *touches,
    size_t touch_count,
    FuelDInput8State *di,
    FuelInputState *out_touch_input
);

void fuel_android_map_touch_to_input(
    uint32_t screen_w,
    uint32_t screen_h,
    const FuelAndroidTouchPoint *touches,
    size_t touch_count,
    FuelInputState *out_input
);

void fuel_android_apply_gamepad_axes(
    FuelXInputState *xi,
    uint32_t user_idx,
    float axis_x,
    float rtrigger,
    float ltrigger
);

void fuel_android_apply_keycode(
    FuelDInput8State *di,
    FuelXInputState *xi,
    int32_t android_keycode,
    bool down
);

void fuel_android_set_controller_connected(
    FuelAndroidRuntime *rt,
    bool connected
);

bool fuel_android_should_show_touch_overlay(
    const FuelAndroidRuntime *rt
);

void fuel_android_draw_touch_overlay(
    FuelGfxContext *ctx,
    const FuelAndroidTouchZones *zones,
    const FuelInputState *active_input
);

size_t fuel_android_tick_frame(
    FuelAndroidRuntime *rt,
    double frame_dt,
    const FuelAndroidTouchPoint *touches,
    size_t touch_count
);

bool fuel_android_try_boot_vm(FuelAndroidRuntime *rt);

void fuel_android_shutdown(FuelAndroidRuntime *rt);

/* Step 5B: Portable Scoped Storage (SAF URI) & external asset locator */
bool fuel_uri_to_posix_path(
    const char *uri_or_path,
    char *out_path,
    size_t out_cap
);

bool fuel_android_save_asset_root(
    const char *config_dir,
    const char *asset_root_or_uri
);

bool fuel_android_load_saved_asset_root(
    const char *config_dir,
    char *out_path,
    size_t out_cap
);

bool fuel_android_discover_asset_root(
    const char *config_dir,
    const char *const *candidates,
    size_t candidate_count,
    char *out_path,
    size_t out_cap
);

void fuel_android_config_defaults(FuelAndroidConfig *out_cfg);

bool fuel_android_load_config(
    const char *config_dir,
    FuelAndroidConfig *out_cfg
);

bool fuel_android_save_config(
    const char *config_dir,
    const FuelAndroidConfig *cfg
);

void fuel_android_apply_config(
    FuelAndroidRuntime *rt,
    const FuelAndroidConfig *cfg
);

float fuel_android_pick_auto_res_scale(uint32_t width, uint32_t height);
float fuel_android_pick_auto_res_scale_for_ram(uint32_t width, uint32_t height, uint64_t system_ram_mb);
uint64_t fuel_android_query_system_ram_mb(void);
size_t fuel_android_recommended_tex_cache_bytes(uint64_t system_ram_mb);

/* Live FPS / RAM / CPU telemetry HUD */
void fuel_telemetry_init(FuelTelemetryState *tm);
void fuel_telemetry_sample(
    FuelTelemetryState *tm,
    double frame_dt,
    const FuelAndroidConfig *cfg
);
void fuel_telemetry_draw_overlay(
    FuelGfxContext *ctx,
    const FuelTelemetryState *tm,
    const FuelAndroidConfig *cfg
);

bool fuel_android_remount_assets(
    FuelAndroidRuntime *rt,
    const char *uri_or_path
);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_ANDROID_H */
