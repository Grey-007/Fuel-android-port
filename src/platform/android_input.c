#include "fuel_android.h"

#include <string.h>

static float clampf_range(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static bool point_in_rect(float px, float py, const FuelAndroidRect *r) {
    return r->w > 0 && r->h > 0
        && px >= (float)r->x && px <= (float)(r->x + r->w)
        && py >= (float)r->y && py <= (float)(r->y + r->h);
}

static FuelAndroidRect map_virtual_rect(
    const FuelUiViewport *vp,
    int32_t vx,
    int32_t vy,
    int32_t vw,
    int32_t vh
) {
    FuelAndroidRect r = {0, 0, 0, 0};
    fuel_menu_map_rect_to_screen(vp, vx, vy, vw, vh, &r.x, &r.y, &r.w, &r.h);
    return r;
}

void fuel_android_compute_touch_zones(
    const FuelUiViewport *vp,
    FuelAndroidTouchZones *out_zones
) {
    if (!vp || !out_zones) {
        return;
    }
    memset(out_zones, 0, sizeof(*out_zones));
    /* Anchored inside virtual 1280x720 safe HUD area for any screen aspect ratio. */
    out_zones->steer_pad = map_virtual_rect(vp, 48, 440, 360, 220);
    out_zones->brake_btn = map_virtual_rect(vp, 820, 480, 180, 180);
    out_zones->throttle_btn = map_virtual_rect(vp, 1040, 440, 192, 220);
    out_zones->handbrake_btn = map_virtual_rect(vp, 1040, 220, 192, 160);
}

void fuel_android_update_touch_input(
    const FuelUiViewport *vp,
    const FuelAndroidTouchPoint *touches,
    size_t touch_count,
    FuelDInput8State *di,
    FuelInputState *out_touch_input
) {
    if (!out_touch_input) {
        return;
    }
    memset(out_touch_input, 0, sizeof(*out_touch_input));
    if (!vp || !touches || touch_count == 0u) {
        return;
    }

    FuelAndroidTouchZones zones;
    fuel_android_compute_touch_zones(vp, &zones);

    for (size_t i = 0u; i < touch_count; ++i) {
        if (!touches[i].active) {
            continue;
        }
        float px = touches[i].x;
        float py = touches[i].y;
        if (point_in_rect(px, py, &zones.steer_pad)) {
            float mid_x = (float)zones.steer_pad.x + (float)zones.steer_pad.w * 0.5f;
            float half_w = (float)zones.steer_pad.w * 0.45f;
            float steer = (half_w > 1.0f) ? ((px - mid_x) / half_w) : 0.0f;
            out_touch_input->steer = clampf_range(steer, -1.0f, 1.0f);
            if (di && di->initialized) {
                fuel_dinput8_set_key(di, 0x1Eu, out_touch_input->steer < -0.25f);
                fuel_dinput8_set_key(di, 0x20u, out_touch_input->steer > 0.25f);
            }
        } else if (point_in_rect(px, py, &zones.throttle_btn)) {
            out_touch_input->throttle = 1.0f;
        } else if (point_in_rect(px, py, &zones.brake_btn)) {
            out_touch_input->brake = 1.0f;
        } else if (point_in_rect(px, py, &zones.handbrake_btn)) {
            out_touch_input->handbrake = true;
        }
    }
}

void fuel_android_map_touch_to_input(
    uint32_t screen_w,
    uint32_t screen_h,
    const FuelAndroidTouchPoint *touches,
    size_t touch_count,
    FuelInputState *out_input
) {
    FuelUiViewport vp = fuel_compute_ui_viewport(screen_w, screen_h);
    fuel_android_update_touch_input(&vp, touches, touch_count, NULL, out_input);
}

void fuel_android_apply_gamepad_axes(
    FuelXInputState *xi,
    uint32_t user_idx,
    float axis_x,
    float rtrigger,
    float ltrigger
) {
    if (!xi || !xi->initialized || user_idx >= 4u) {
        return;
    }
    xi->connected[user_idx] = true;
    float sx = clampf_range(axis_x, -1.0f, 1.0f);
    float rt = clampf_range(rtrigger, 0.0f, 1.0f);
    float lt = clampf_range(ltrigger, 0.0f, 1.0f);

    xi->thumb_lx[user_idx] = (int16_t)(sx * 32767.0f);
    xi->right_trigger[user_idx] = (uint8_t)(rt * 255.0f + 0.5f);
    xi->left_trigger[user_idx] = (uint8_t)(lt * 255.0f + 0.5f);
}

void fuel_android_apply_keycode(
    FuelDInput8State *di,
    FuelXInputState *xi,
    int32_t android_keycode,
    bool down
) {
    /* Android KeyEvent keycodes mapped cleanly to XInput buttons and DirectInput scan codes. */
    if (xi && xi->initialized) {
        uint16_t mask = 0u;
        switch (android_keycode) {
        case 96: /* AKEYCODE_BUTTON_A */
            mask = 0x1000u;
            break;
        case 97: /* AKEYCODE_BUTTON_B */
            mask = 0x2000u;
            break;
        case 99: /* AKEYCODE_BUTTON_X */
            mask = 0x4000u;
            break;
        case 100: /* AKEYCODE_BUTTON_Y */
            mask = 0x8000u;
            break;
        case 102: /* AKEYCODE_BUTTON_L1 */
            mask = 0x0100u;
            xi->left_trigger[0] = down ? 255u : 0u;
            break;
        case 103: /* AKEYCODE_BUTTON_R1 */
            mask = 0x0200u;
            break;
        case 104: /* AKEYCODE_BUTTON_L2 (digital fallback trigger) */
            xi->left_trigger[0] = down ? 255u : 0u;
            break;
        case 105: /* AKEYCODE_BUTTON_R2 (digital fallback trigger) */
            xi->right_trigger[0] = down ? 255u : 0u;
            break;
        case 108: /* AKEYCODE_BUTTON_START */
            mask = 0x0010u;
            break;
        case 109: /* AKEYCODE_BUTTON_SELECT */
            mask = 0x0020u;
            break;
        default:
            break;
        }
        if (mask != 0u) {
            xi->connected[0] = true;
            if (down) {
                xi->buttons[0] |= mask;
            } else {
                xi->buttons[0] &= (uint16_t)(~mask);
            }
        }
    }

    if (di && di->initialized) {
        uint8_t scancode = 0u;
        switch (android_keycode) {
        case 19: /* AKEYCODE_DPAD_UP */
        case 51: /* AKEYCODE_W */
            scancode = 0x11u;
            break;
        case 20: /* AKEYCODE_DPAD_DOWN */
        case 47: /* AKEYCODE_S */
            scancode = 0x1Fu;
            break;
        case 21: /* AKEYCODE_DPAD_LEFT */
        case 29: /* AKEYCODE_A */
            scancode = 0x1Eu;
            break;
        case 22: /* AKEYCODE_DPAD_RIGHT */
        case 32: /* AKEYCODE_D */
            scancode = 0x20u;
            break;
        case 62: /* AKEYCODE_SPACE */
        case 97: /* AKEYCODE_BUTTON_B (handbrake) */
            scancode = 0x39u;
            break;
        case 46: /* AKEYCODE_R */
        case 99: /* AKEYCODE_BUTTON_X (reset) */
            scancode = 0x13u;
            break;
        default:
            break;
        }
        if (scancode != 0u) {
            fuel_dinput8_set_key(di, scancode, down);
        }
    }
}

void fuel_android_draw_touch_overlay(
    FuelGfxContext *ctx,
    const FuelAndroidTouchZones *zones,
    const FuelInputState *active_input
) {
    if (!ctx || !zones || !active_input) {
        return;
    }
    uint32_t steer_col = (active_input->steer < -0.1f || active_input->steer > 0.1f)
        ? 0x704BA3E3u
        : 0x40263547u;
    uint32_t throt_col = active_input->throttle > 0.1f ? 0x8034D399u : 0x40225544u;
    uint32_t brake_col = active_input->brake > 0.1f ? 0x80F87171u : 0x40662929u;
    uint32_t handb_col = active_input->handbrake ? 0x80FBBF24u : 0x40554422u;

    fuel_gfx_draw_rect(ctx, zones->steer_pad.x, zones->steer_pad.y,
        zones->steer_pad.w, zones->steer_pad.h, steer_col, true);
    fuel_gfx_draw_rect(ctx, zones->throttle_btn.x, zones->throttle_btn.y,
        zones->throttle_btn.w, zones->throttle_btn.h, throt_col, true);
    fuel_gfx_draw_rect(ctx, zones->brake_btn.x, zones->brake_btn.y,
        zones->brake_btn.w, zones->brake_btn.h, brake_col, true);
    fuel_gfx_draw_rect(ctx, zones->handbrake_btn.x, zones->handbrake_btn.y,
        zones->handbrake_btn.w, zones->handbrake_btn.h, handb_col, true);
}
