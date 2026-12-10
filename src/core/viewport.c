#include "fuel_core.h"

FuelUiViewport fuel_compute_ui_viewport(uint32_t screen_w, uint32_t screen_h) {
    FuelUiViewport vp = {
        .screen_w = screen_w,
        .screen_h = screen_h,
        .scale = 1.0f,
        .offset_x = 0.0f,
        .offset_y = 0.0f,
        .scaled_w = (float)FUEL_VIRTUAL_UI_WIDTH,
        .scaled_h = (float)FUEL_VIRTUAL_UI_HEIGHT,
    };
    if (screen_w == 0 || screen_h == 0) {
        return vp;
    }

    float sx = (float)screen_w / (float)FUEL_VIRTUAL_UI_WIDTH;
    float sy = (float)screen_h / (float)FUEL_VIRTUAL_UI_HEIGHT;
    float scale = sx < sy ? sx : sy;

    vp.scale = scale;
    vp.scaled_w = (float)FUEL_VIRTUAL_UI_WIDTH * scale;
    vp.scaled_h = (float)FUEL_VIRTUAL_UI_HEIGHT * scale;
    vp.offset_x = ((float)screen_w - vp.scaled_w) * 0.5f;
    vp.offset_y = ((float)screen_h - vp.scaled_h) * 0.5f;
    return vp;
}
