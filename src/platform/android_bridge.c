#include "fuel_android.h"
#include "fuel_x86_vm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    fuel_android_config_defaults(&rt->config);
    rt->config.res_scale = res_scale;
    rt->auto_res_scale = (res_scale <= 0.0f);
    rt->res_scale = (res_scale >= 0.25f && res_scale <= 1.0f) ? res_scale : 1.0f;
    rt->target_hz = 60u;
    rt->controller_connected = false;
    rt->show_touch_overlay = true;
    rt->system_ram_mb = fuel_android_query_system_ram_mb();
    rt->low_memory_mode = (rt->system_ram_mb > 0ULL && rt->system_ram_mb <= 4096ULL);
    fuel_telemetry_init(&rt->telemetry);

    (void)fuel_dinput8_create(&rt->dinput);
    (void)fuel_xinput_init(&rt->xinput);
    fuel_sim_clock_init(&rt->sim_clock, 60.0, rt->res_scale);
    fuel_vehicle_sim_init(&rt->vehicle_sim, NULL);

    if (external_asset_root && external_asset_root[0] != '\0') {
        (void)fuel_android_remount_assets(rt, external_asset_root);
    }

    (void)fuel_vulkan_probe_device(&rt->vk_info);
    return true;
}

void fuel_android_set_native_window(FuelAndroidRuntime *rt, void *native_window) {
    if (!rt) {
        return;
    }
    rt->native_window = native_window;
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
    fuel_vk_live_scene_destroy(&rt->vk_live_scene, &rt->vk_renderer);
    fuel_gfx_destroy_context(&rt->gfx);
    fuel_vk_renderer_destroy(&rt->vk_renderer);

    uint32_t hz = rt->target_hz > 0u ? rt->target_hz : 60u;
    bool using_vk_swapchain = false;
    if (preferred_backend != FUEL_GFX_BACKEND_HEADLESS) {
        using_vk_swapchain = fuel_vk_renderer_init(&rt->vk_renderer, rt->native_window, width, height, hz)
            && rt->vk_renderer.stats.has_swapchain;
    }

    if (using_vk_swapchain) {
        /* Skip allocating 20+ MiB CPU shadow RGBA8 buffer when Vulkan presents directly to GPU swapchain */
        rt->gfx.screen_w = width;
        rt->gfx.screen_h = height;
        rt->gfx.ui_viewport = fuel_compute_ui_viewport(width, height);
        rt->gfx.caps.backend = FUEL_GFX_BACKEND_VULKAN;
        memcpy(rt->gfx.caps.backend_name, "vulkan", 7u);
        rt->has_window = true;
        if (fuel_vk_live_scene_init(&rt->vk_live_scene, &rt->vk_renderer) && rt->assets_mounted) {
            fuel_vk_live_try_load_assets(&rt->vk_live_scene, &rt->vk_renderer, rt->asset_root);
            if (!rt->x86_vm_active) {
                (void)fuel_android_try_boot_vm(rt);
            }
        }
    } else {
        if (!fuel_gfx_create_context(width, height, preferred_backend, &rt->gfx)) {
            (void)fuel_gfx_create_context(width, height, FUEL_GFX_BACKEND_HEADLESS, &rt->gfx);
        }
        rt->has_window = rt->gfx.framebuffer_rgba8 != NULL;
    }
    rt->surface_w = width;
    rt->surface_h = height;
    if (rt->auto_res_scale) {
        rt->res_scale = fuel_android_pick_auto_res_scale_for_ram(rt->surface_w, rt->surface_h, rt->system_ram_mb);
        rt->sim_clock.resolution_scale = rt->res_scale;
    }
    rt->ui_viewport = fuel_compute_ui_viewport(rt->surface_w, rt->surface_h);
    fuel_android_compute_touch_zones(&rt->ui_viewport, &rt->touch_zones);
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
    rt->surface_w = width;
    rt->surface_h = height;
    rt->ui_viewport = fuel_compute_ui_viewport(rt->surface_w, rt->surface_h);
    fuel_android_compute_touch_zones(&rt->ui_viewport, &rt->touch_zones);

    if (rt->vk_renderer.stats.has_surface) {
        (void)fuel_vk_renderer_resize(&rt->vk_renderer, rt->native_window, width, height);
    }
    if (rt->vk_renderer.stats.has_swapchain && !rt->gfx.framebuffer_rgba8) {
        rt->gfx.screen_w = width;
        rt->gfx.screen_h = height;
        rt->gfx.ui_viewport = rt->ui_viewport;
        rt->has_window = true;
        return;
    }

    FuelGfxBackendKind backend = rt->gfx.caps.backend;
    if (backend == FUEL_GFX_BACKEND_AUTO && !rt->has_window) {
        backend = FUEL_GFX_BACKEND_HEADLESS;
    }
    fuel_gfx_destroy_context(&rt->gfx);
    if (!fuel_gfx_create_context(width, height, backend, &rt->gfx)) {
        (void)fuel_gfx_create_context(width, height, FUEL_GFX_BACKEND_HEADLESS, &rt->gfx);
    }
    rt->has_window = rt->gfx.framebuffer_rgba8 != NULL;
}

void fuel_android_on_window_destroyed(FuelAndroidRuntime *rt) {
    if (!rt) {
        return;
    }
    fuel_vk_live_scene_destroy(&rt->vk_live_scene, &rt->vk_renderer);
    fuel_vk_renderer_destroy(&rt->vk_renderer);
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

void fuel_android_set_controller_connected(
    FuelAndroidRuntime *rt,
    bool connected
) {
    if (!rt) {
        return;
    }
    rt->controller_connected = connected;
    rt->show_touch_overlay = !connected;
    rt->xinput.connected[0] = connected;
    if (!connected) {
        rt->xinput.buttons[0] = 0u;
        rt->xinput.left_trigger[0] = 0u;
        rt->xinput.right_trigger[0] = 0u;
        rt->xinput.thumb_lx[0] = 0;
        rt->xinput.thumb_ly[0] = 0;
    }
}

bool fuel_android_should_show_touch_overlay(const FuelAndroidRuntime *rt) {
    if (!rt) {
        return false;
    }
    if (rt->config.overlay_mode == FUEL_OVERLAY_ALWAYS_HIDE) {
        return false;
    }
    if (rt->config.overlay_mode == FUEL_OVERLAY_ALWAYS_SHOW) {
        return true;
    }
    return rt->show_touch_overlay && !rt->controller_connected;
}

void fuel_android_apply_config(
    FuelAndroidRuntime *rt,
    const FuelAndroidConfig *cfg
) {
    if (!rt || !cfg) {
        return;
    }
    rt->config = *cfg;
    rt->auto_res_scale = (cfg->res_scale <= 0.0f);
    if (rt->auto_res_scale && rt->surface_w > 0u && rt->surface_h > 0u) {
        rt->res_scale = fuel_android_pick_auto_res_scale_for_ram(rt->surface_w, rt->surface_h, rt->system_ram_mb);
    } else if (cfg->res_scale >= 0.25f && cfg->res_scale <= 1.0f) {
        rt->res_scale = cfg->res_scale;
    }
    if (cfg->target_hz >= 30u && cfg->target_hz <= 240u) {
        rt->target_hz = cfg->target_hz;
    }
    double phys_hz = (cfg->fixed_physics_hz >= 30.0) ? cfg->fixed_physics_hz : 60.0;
    fuel_sim_clock_init(&rt->sim_clock, phys_hz, rt->res_scale);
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

    FuelInputState hw_input;
    FuelInputState touch_input;
    FuelInputState merged;
    memset(&touch_input, 0, sizeof(touch_input));
    fuel_xinput_sample_merged(&rt->dinput, &rt->xinput, 0u, &hw_input);
    const bool show_overlay = fuel_android_should_show_touch_overlay(rt);
    if (show_overlay) {
        fuel_android_update_touch_input(&rt->ui_viewport, touches, touch_count, NULL, &touch_input);
    }

    float dz = (rt->config.controller_deadzone >= 0.0f && rt->config.controller_deadzone <= 0.45f)
        ? rt->config.controller_deadzone
        : 0.15f;
    merged.throttle = hw_input.throttle > touch_input.throttle ? hw_input.throttle : touch_input.throttle;
    merged.brake = hw_input.brake > touch_input.brake ? hw_input.brake : touch_input.brake;
    merged.steer = (hw_input.steer < -dz || hw_input.steer > dz) ? hw_input.steer : touch_input.steer;
    merged.handbrake = hw_input.handbrake || touch_input.handbrake;
    merged.reset_vehicle = hw_input.reset_vehicle;
    merged.paused = hw_input.paused;

    fuel_telemetry_sample(&rt->telemetry, frame_dt, &rt->config);
    if (rt->x86_vm_active && rt->x86_vm) {
        if (!rt->x86_vm->halted) {
            (void)fuel_vm_run_steps(rt->x86_vm, 120000u);
        }
        size_t cur_len = strlen(rt->telemetry.hud_text);
        if (cur_len + 28u < sizeof(rt->telemetry.hud_text)) {
            (void)snprintf(
                rt->telemetry.hud_text + cur_len,
                sizeof(rt->telemetry.hud_text) - cur_len,
                "%sEXE %.1fM d%u p%u",
                cur_len > 0u ? " | " : "",
                (double)rt->x86_vm->steps_executed / 1000000.0,
                rt->x86_vm->d3d9_draw_calls,
                rt->x86_vm->d3d9_present_calls
            );
        }
    }
    (void)fuel_sim_step_vehicle(&rt->sim_clock, frame_dt, &merged, &rt->vehicle_sim);
    size_t drawn = 0u;
    if (rt->gfx.framebuffer_rgba8) {
        drawn = fuel_scene_render_3d_preview(&rt->gfx, &rt->vehicle_sim, rt->res_scale, NULL);
        if (show_overlay) {
            fuel_android_draw_touch_overlay(&rt->gfx, &rt->touch_zones, &merged);
        }
        fuel_telemetry_draw_overlay(&rt->gfx, &rt->telemetry, &rt->config);
    }
    if (rt->vk_renderer.stats.has_swapchain) {
        bool ok = false;
        if (rt->vk_live_scene.initialized) {
            FuelTouchRectNdc sr = {rt->touch_zones.steer_pad.x, rt->touch_zones.steer_pad.y, rt->touch_zones.steer_pad.w, rt->touch_zones.steer_pad.h};
            FuelTouchRectNdc tr = {rt->touch_zones.throttle_btn.x, rt->touch_zones.throttle_btn.y, rt->touch_zones.throttle_btn.w, rt->touch_zones.throttle_btn.h};
            FuelTouchRectNdc br = {rt->touch_zones.brake_btn.x, rt->touch_zones.brake_btn.y, rt->touch_zones.brake_btn.w, rt->touch_zones.brake_btn.h};
            FuelTouchRectNdc hr = {rt->touch_zones.handbrake_btn.x, rt->touch_zones.handbrake_btn.y, rt->touch_zones.handbrake_btn.w, rt->touch_zones.handbrake_btn.h};
            drawn += fuel_vk_live_build_geometry(
                &rt->vk_live_scene, rt->surface_w, rt->surface_h,
                &rt->vehicle_sim, &merged, show_overlay, &sr, &tr, &br, &hr);
            ok = fuel_vk_live_render_frame(&rt->vk_live_scene, &rt->vk_renderer);
        } else {
            ok = fuel_vk_renderer_draw_frame(&rt->vk_renderer, 0.03f, 0.04f, 0.06f, 1.0f);
            drawn++;
        }
        if (!ok && rt->vk_renderer.stats.last_result == -1000001004) { /* VK_ERROR_OUT_OF_DATE_KHR */
            (void)fuel_vk_renderer_resize(&rt->vk_renderer, rt->native_window, rt->surface_w, rt->surface_h);
        }
    }
    return drawn;
}

bool fuel_android_try_boot_vm(FuelAndroidRuntime *rt) {
    if (!rt || !rt->assets_mounted || !rt->asset_root[0]) {
        return false;
    }
    char exe_path[1024];
    if (!fuel_resolve_asset_path(rt->asset_root, "FUEL.exe", exe_path, sizeof(exe_path))
        && !fuel_resolve_asset_path(rt->asset_root, "FUEL.EXE", exe_path, sizeof(exe_path))) {
        return false;
    }
    if (rt->x86_vm) {
        fuel_vm_destroy(rt->x86_vm);
    } else {
        rt->x86_vm = (FuelX86Vm *)calloc(1u, sizeof(FuelX86Vm));
        if (!rt->x86_vm) {
            return false;
        }
    }
    rt->x86_vm_active = false;
    if (!fuel_vm_create(rt->x86_vm, rt) || !fuel_vm_load_pe32(rt->x86_vm, exe_path)) {
        fuel_vm_destroy(rt->x86_vm);
        free(rt->x86_vm);
        rt->x86_vm = NULL;
        return false;
    }
    size_t elen = strlen(exe_path);
    if (elen >= sizeof(rt->exe_path)) {
        elen = sizeof(rt->exe_path) - 1u;
    }
    memcpy(rt->exe_path, exe_path, elen);
    rt->exe_path[elen] = '\0';
    (void)fuel_vm_run_steps(rt->x86_vm, 250000u);
    rt->x86_vm_active = true;
    return true;
}

void fuel_android_shutdown(FuelAndroidRuntime *rt) {
    if (!rt) {
        return;
    }
    if (rt->x86_vm) {
        fuel_vm_destroy(rt->x86_vm);
        free(rt->x86_vm);
        rt->x86_vm = NULL;
        rt->x86_vm_active = false;
    }
    fuel_dinput8_release(&rt->dinput);
    fuel_android_on_window_destroyed(rt);
    memset(rt, 0, sizeof(*rt));
}
