#include "fuel_android.h"

#include <string.h>

static void safe_copy_path(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0u) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t len = strlen(src);
    if (len >= cap) {
        len = cap - 1u;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

bool fuel_android_init(
    FuelAndroidRuntime *rt,
    const char *external_asset_root,
    float res_scale
) {
    if (!rt) {
        return false;
    }
    memset(rt, 0, sizeof(*rt));
    rt->lifecycle = FUEL_ANDROID_STATE_CREATED;
    rt->res_scale = (res_scale >= 0.25f && res_scale <= 1.0f) ? res_scale : 0.75f;
    safe_copy_path(rt->asset_root, sizeof(rt->asset_root), external_asset_root);

    if (rt->asset_root[0] != '\0') {
        rt->assets_mounted = fuel_entrypoint_init(rt->asset_root);
    }

    fuel_sim_clock_init(&rt->sim_clock, 60.0, rt->res_scale);
    fuel_vehicle_sim_init(&rt->vehicle_sim, NULL);

    if (rt->assets_mounted) {
        char vp_path[1024];
        FuelVehicleCatalog cat;
        if (fuel_resolve_asset_path(rt->asset_root, "Param\\VehiclesParam.tsc", vp_path, sizeof(vp_path))
            && fuel_vehicle_load_catalog(vp_path, &cat)) {
            const FuelVehicleSlot *slot = fuel_vehicle_find_by_mesh(&cat, "MESH_ID_MUSCLE_ROAD_6");
            fuel_vehicle_sim_init(&rt->vehicle_sim, slot ? slot : &cat.items[0]);
            fuel_vehicle_free_catalog(&cat);
        }
    }

    (void)fuel_vulkan_probe_device(&rt->vk_info);
    return true;
}

void fuel_android_on_window_created(
    FuelAndroidRuntime *rt,
    uint32_t width,
    uint32_t height,
    FuelGfxBackendKind preferred_backend
) {
    if (!rt || width == 0u || height == 0u) {
        return;
    }
    fuel_gfx_destroy_context(&rt->gfx);
    if (!fuel_gfx_create_context(width, height, preferred_backend, &rt->gfx)) {
        (void)fuel_gfx_create_context(width, height, FUEL_GFX_BACKEND_HEADLESS, &rt->gfx);
    }
    rt->has_window = rt->gfx.framebuffer_rgba8 != NULL;
    rt->surface_w = rt->gfx.screen_w;
    rt->surface_h = rt->gfx.screen_h;
    rt->ui_viewport = fuel_compute_ui_viewport(rt->surface_w, rt->surface_h);
}

void fuel_android_on_window_resized(
    FuelAndroidRuntime *rt,
    uint32_t width,
    uint32_t height
) {
    if (!rt || width == 0u || height == 0u) {
        return;
    }
    if (rt->surface_w == width && rt->surface_h == height && rt->has_window) {
        return;
    }
    FuelGfxBackendKind backend = rt->gfx.caps.backend;
    if (backend == FUEL_GFX_BACKEND_AUTO && !rt->has_window) {
        backend = FUEL_GFX_BACKEND_HEADLESS;
    }
    fuel_android_on_window_created(rt, width, height, backend);
}

void fuel_android_on_window_destroyed(FuelAndroidRuntime *rt) {
    if (!rt) {
        return;
    }
    fuel_gfx_destroy_context(&rt->gfx);
    rt->has_window = false;
    rt->surface_w = 0u;
    rt->surface_h = 0u;
}

void fuel_android_on_pause(FuelAndroidRuntime *rt) {
    if (!rt) {
        return;
    }
    rt->lifecycle = FUEL_ANDROID_STATE_PAUSED;
}

void fuel_android_on_resume(FuelAndroidRuntime *rt) {
    if (!rt) {
        return;
    }
    rt->lifecycle = FUEL_ANDROID_STATE_RESUMED;
}

void fuel_android_map_touch_to_input(
    uint32_t screen_w,
    uint32_t screen_h,
    const FuelAndroidTouchPoint *touches,
    size_t touch_count,
    FuelInputState *out_input
) {
    if (!out_input) {
        return;
    }
    memset(out_input, 0, sizeof(*out_input));
    if (!touches || touch_count == 0u || screen_w == 0u || screen_h == 0u) {
        return;
    }

    float w = (float)screen_w;
    float h = (float)screen_h;
    for (size_t i = 0u; i < touch_count; ++i) {
        if (!touches[i].active) {
            continue;
        }
        float nx = touches[i].x / w;
        float ny = touches[i].y / h;
        if (nx < 0.45f) {
            /* Left touch steering pad centered at x = 0.225 * width */
            float steer = (nx - 0.225f) / 0.18f;
            if (steer < -1.0f) steer = -1.0f;
            if (steer > 1.0f) steer = 1.0f;
            out_input->steer = steer;
        } else if (nx >= 0.72f && ny >= 0.45f) {
            out_input->throttle = 1.0f;
        } else if (nx >= 0.50f && nx < 0.72f && ny >= 0.45f) {
            out_input->brake = 1.0f;
        } else if (nx >= 0.72f && ny < 0.35f) {
            out_input->handbrake = true;
        }
    }
}

size_t fuel_android_tick_frame(
    FuelAndroidRuntime *rt,
    double frame_dt,
    const FuelAndroidTouchPoint *touches,
    size_t touch_count
) {
    if (!rt || rt->lifecycle != FUEL_ANDROID_STATE_RESUMED || !rt->has_window) {
        return 0u;
    }
    FuelInputState input;
    fuel_android_map_touch_to_input(rt->surface_w, rt->surface_h, touches, touch_count, &input);
    (void)fuel_sim_step_vehicle(&rt->sim_clock, frame_dt, &input, &rt->vehicle_sim);
    return fuel_scene_render_3d_preview(&rt->gfx, &rt->vehicle_sim, rt->res_scale, NULL);
}

void fuel_android_shutdown(FuelAndroidRuntime *rt) {
    if (!rt) {
        return;
    }
    fuel_android_on_window_destroyed(rt);
    memset(rt, 0, sizeof(*rt));
}
