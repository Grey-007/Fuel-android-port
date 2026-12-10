#include "fuel_gameplay.h"

#include <math.h>
#include <string.h>

static float clampf_unit(float v) {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

static float clampf_signed(float v) {
    if (v < -1.0f) return -1.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

bool fuel_dinput8_create(FuelDInput8State *di) {
    if (!di) {
        return false;
    }
    memset(di, 0, sizeof(*di));
    di->initialized = true;
    di->active_devices = 1u; /* Keyboard device ready */
    return true;
}

void fuel_dinput8_set_key(FuelDInput8State *di, uint8_t key_code, bool down) {
    if (!di || !di->initialized) {
        return;
    }
    di->key_state[key_code] = down ? 0x80u : 0x00u;
}

void fuel_dinput8_release(FuelDInput8State *di) {
    if (!di) {
        return;
    }
    memset(di, 0, sizeof(*di));
}

bool fuel_xinput_init(FuelXInputState *xi) {
    if (!xi) {
        return false;
    }
    memset(xi, 0, sizeof(*xi));
    xi->initialized = true;
    xi->connected[0] = true;
    return true;
}

bool fuel_xinput_get_state(
    const FuelXInputState *xi,
    uint32_t user_idx,
    FuelInputState *out_input
) {
    if (!xi || !xi->initialized || !out_input || user_idx >= 4u || !xi->connected[user_idx]) {
        return false;
    }
    memset(out_input, 0, sizeof(*out_input));
    out_input->throttle = (float)xi->right_trigger[user_idx] / 255.0f;
    out_input->brake = (float)xi->left_trigger[user_idx] / 255.0f;

    float norm_x = (float)xi->thumb_lx[user_idx] / 32767.0f;
    /* Standard ~12% deadzone for portable thumbsticks */
    if (fabsf(norm_x) < 0.12f) {
        norm_x = 0.0f;
    }
    out_input->steer = clampf_signed(norm_x);
    out_input->handbrake = (xi->buttons[user_idx] & 0x1000u) != 0u;     /* A */
    out_input->reset_vehicle = (xi->buttons[user_idx] & 0x8000u) != 0u; /* Y */
    out_input->paused = (xi->buttons[user_idx] & 0x0010u) != 0u;        /* Start */
    return true;
}

bool fuel_xinput_set_state(
    FuelXInputState *xi,
    uint32_t user_idx,
    uint16_t left_motor,
    uint16_t right_motor
) {
    if (!xi || !xi->initialized || user_idx >= 4u || !xi->connected[user_idx]) {
        return false;
    }
    xi->left_motor_speed[user_idx] = left_motor;
    xi->right_motor_speed[user_idx] = right_motor;
    return true;
}

void fuel_xinput_sample_merged(
    const FuelDInput8State *di,
    const FuelXInputState *xi,
    uint32_t user_idx,
    FuelInputState *out_input
) {
    if (!out_input) {
        return;
    }
    memset(out_input, 0, sizeof(*out_input));
    if (xi) {
        (void)fuel_xinput_get_state(xi, user_idx, out_input);
    }
    if (di && di->initialized) {
        /* DirectInput scan codes: W=0x11, S=0x1F, A=0x1E, D=0x20, Space=0x39, R=0x13 */
        if ((di->key_state[0x11] & 0x80u) != 0u) out_input->throttle = 1.0f;
        if ((di->key_state[0x1F] & 0x80u) != 0u) out_input->brake = 1.0f;
        if ((di->key_state[0x1E] & 0x80u) != 0u) out_input->steer -= 1.0f;
        if ((di->key_state[0x20] & 0x80u) != 0u) out_input->steer += 1.0f;
        if ((di->key_state[0x39] & 0x80u) != 0u) out_input->handbrake = true;
        if ((di->key_state[0x13] & 0x80u) != 0u) out_input->reset_vehicle = true;
        out_input->throttle = clampf_unit(out_input->throttle);
        out_input->brake = clampf_unit(out_input->brake);
        out_input->steer = clampf_signed(out_input->steer);
    }
}

bool fuel_winmm_time_set_event(FuelWinmmTimer *tm, uint32_t delay_ms) {
    if (!tm || delay_ms == 0u) {
        return false;
    }
    memset(tm, 0, sizeof(*tm));
    tm->active = true;
    tm->period_ms = delay_ms;
    tm->timer_id = 1u;
    tm->start_ms = fuel_monotonic_ms();
    return true;
}

void fuel_winmm_time_kill_event(FuelWinmmTimer *tm) {
    if (!tm) {
        return;
    }
    memset(tm, 0, sizeof(*tm));
}
