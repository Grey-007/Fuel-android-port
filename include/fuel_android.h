#ifndef FUEL_ANDROID_H
#define FUEL_ANDROID_H

#include "fuel_ext.h"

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

typedef struct FuelAndroidRuntime {
    FuelAndroidLifecycleState lifecycle;
    bool has_window;
    uint32_t surface_w;
    uint32_t surface_h;
    float res_scale;
    FuelUiViewport ui_viewport;
    char asset_root[512];
    bool assets_mounted;
    FuelGfxContext gfx;
    FuelSimClock sim_clock;
    FuelVehicleSimState vehicle_sim;
    FuelVulkanDeviceInfo vk_info;
} FuelAndroidRuntime;

bool fuel_android_init(
    FuelAndroidRuntime *rt,
    const char *external_asset_root,
    float res_scale
);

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

void fuel_android_map_touch_to_input(
    uint32_t screen_w,
    uint32_t screen_h,
    const FuelAndroidTouchPoint *touches,
    size_t touch_count,
    FuelInputState *out_input
);

size_t fuel_android_tick_frame(
    FuelAndroidRuntime *rt,
    double frame_dt,
    const FuelAndroidTouchPoint *touches,
    size_t touch_count
);

void fuel_android_shutdown(FuelAndroidRuntime *rt);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_ANDROID_H */
