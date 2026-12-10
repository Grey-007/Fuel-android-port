#include "fuel_gameplay.h"

#include <math.h>
#include <stdlib.h>

static uint32_t read_le32_gfx(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

static bool infer_bc1_dimensions(const FuelDpcObject *obj, uint32_t *out_w, uint32_t *out_h) {
    if (!obj || !obj->payload) {
        return false;
    }
    if (obj->link_size >= 18u) {
        uint32_t lw = read_le32_gfx(obj->link_data + 6u);
        uint32_t lh = read_le32_gfx(obj->link_data + 10u);
        if (lw >= 16u && lh >= 16u && lw <= 2048u && lh <= 2048u) {
            *out_w = lw;
            *out_h = lh;
            return true;
        }
    }
    /* StreamingPool 0x57b1f99e textures without link_data match DXT1 mipchain totals. */
    if (obj->payload_size >= 174776u) {
        *out_w = 512u;
        *out_h = 512u;
        return true;
    }
    if (obj->payload_size >= 43696u) {
        *out_w = 256u;
        *out_h = 256u;
        return true;
    }
    if (obj->payload_size >= 10928u) {
        *out_w = 128u;
        *out_h = 128u;
        return true;
    }
    if (obj->payload_size >= 2744u) {
        *out_w = 64u;
        *out_h = 64u;
        return true;
    }
    return false;
}

static uint32_t lerp_rgb_fog(uint8_t r, uint8_t g, uint8_t b, float fog_w) {
    /* Mirrors shaders/base.vhl ph_3d: lerp(color.xyz, FOG_COLOR, fog_w) */
    const float fog_r = 212.0f;
    const float fog_g = 172.0f;
    const float fog_b = 132.0f;
    float t = fog_w < 0.0f ? 0.0f : (fog_w > 1.0f ? 1.0f : fog_w);
    uint8_t or = (uint8_t)((float)r * (1.0f - t) + fog_r * t);
    uint8_t og = (uint8_t)((float)g * (1.0f - t) + fog_g * t);
    uint8_t ob = (uint8_t)((float)b * (1.0f - t) + fog_b * t);
    return 0xFF000000u | ((uint32_t)or << 16) | ((uint32_t)og << 8) | (uint32_t)ob;
}

size_t fuel_scene_render_3d_preview(
    FuelGfxContext *ctx,
    const FuelVehicleSimState *sim,
    float resolution_scale,
    const FuelDpcObject *world_tex_opt
) {
    if (!ctx || !ctx->framebuffer_rgba8 || !sim) {
        return 0u;
    }

    float scale = (resolution_scale >= 0.25f && resolution_scale <= 1.0f) ? resolution_scale : 1.0f;
    int32_t render_w = (int32_t)((float)ctx->screen_w * scale + 0.5f);
    int32_t render_h = (int32_t)((float)ctx->screen_h * scale + 0.5f);
    if (render_w < 64) render_w = (int32_t)ctx->screen_w;
    if (render_h < 64) render_h = (int32_t)ctx->screen_h;
    int32_t off_x = ((int32_t)ctx->screen_w - render_w) / 2;
    int32_t off_y = ((int32_t)ctx->screen_h - render_h) / 2;

    fuel_gfx_clear(ctx, 0xFF090B10u);

    int32_t horizon_y = render_h * 42 / 100;
    size_t drawn = 0u;

    /* Sky gradient bands + horizon dust fog */
    const int32_t sky_bands = 16;
    for (int32_t b = 0; b < sky_bands; ++b) {
        int32_t y0 = off_y + (horizon_y * b) / sky_bands;
        int32_t y1 = off_y + (horizon_y * (b + 1)) / sky_bands;
        float fog = (float)b / (float)(sky_bands - 1);
        uint32_t col = lerp_rgb_fog(54u, 96u, 148u, fog);
        fuel_gfx_draw_rect(ctx, off_x, y0, render_w, (y1 - y0) > 0 ? (y1 - y0) : 1, col, false);
        drawn++;
    }

    /* Ground depth slices using perspective 1/z projection & vehicle distance scroll */
    const int32_t ground_bands = 24;
    int32_t ground_h = render_h - horizon_y;
    for (int32_t b = 0; b < ground_bands; ++b) {
        int32_t y0 = off_y + horizon_y + (ground_h * b) / ground_bands;
        int32_t y1 = off_y + horizon_y + (ground_h * (b + 1)) / ground_bands;
        float depth = 1.0f - ((float)b / (float)ground_bands);
        float fog = depth * 0.92f;
        uint32_t col = lerp_rgb_fog(128u, 92u, 60u, fog);
        fuel_gfx_draw_rect(ctx, off_x, y0, render_w, (y1 - y0) > 0 ? (y1 - y0) : 1, col, false);

        /* Projected desert track / center stripes anchored to sim->z */
        float span = 0.08f + 0.42f * (1.0f - depth);
        int32_t track_w = (int32_t)((float)render_w * span);
        int32_t steer_shift = (int32_t)(sin(sim->heading_rad) * (float)render_w * 0.14f * (1.0f - depth));
        int32_t track_x = off_x + (render_w - track_w) / 2 - steer_shift;
        uint32_t road_col = lerp_rgb_fog(68u, 64u, 60u, fog * 0.85f);
        fuel_gfx_draw_rect(ctx, track_x, y0, track_w, (y1 - y0) > 0 ? (y1 - y0) : 1, road_col, false);

        double stripe_phase = fmod(sim->z * 0.35 + (double)(ground_bands - b) * 0.5, 2.0);
        if (stripe_phase < 1.0) {
            int32_t sw = track_w / 14;
            if (sw < 2) sw = 2;
            uint32_t stripe_col = lerp_rgb_fog(224u, 194u, 110u, fog * 0.8f);
            fuel_gfx_draw_rect(
                ctx,
                track_x + (track_w - sw) / 2,
                y0,
                sw,
                (y1 - y0) > 0 ? (y1 - y0) : 1,
                stripe_col,
                false
            );
        }
        drawn++;
    }

    /* Optional decoded WORLD/USA1.DPC StreamingPool texture preview inset */
    if (world_tex_opt && world_tex_opt->header.class_crc == 0x57b1f99eu) {
        uint32_t tw = 0u, th = 0u;
        if (infer_bc1_dimensions(world_tex_opt, &tw, &th)) {
            int32_t box = render_h / 6;
            if (box < 32) box = 32;
            if (fuel_gfx_draw_bc1_tex(
                    ctx,
                    off_x + 16,
                    off_y + 16,
                    box,
                    box,
                    world_tex_opt->payload,
                    world_tex_opt->payload_size,
                    tw,
                    th)) {
                drawn++;
            }
        }
    }

    /* Vehicle silhouette & suspension bounce proxy centered on projected track */
    int32_t susp_px = (int32_t)(sim->suspension_comp * (double)render_h * 0.15);
    int32_t veh_w = render_w / 7;
    int32_t veh_h = render_h / 10;
    int32_t veh_x = off_x + (render_w - veh_w) / 2;
    int32_t veh_y = off_y + (render_h * 74 / 100) + susp_px;
    fuel_gfx_draw_rect(ctx, veh_x, veh_y, veh_w, veh_h, 0xFFCC4422u, false);
    fuel_gfx_draw_rect(ctx, veh_x + veh_w / 6, veh_y + veh_h / 6, (veh_w * 2) / 3, veh_h / 3, 0xFF1F2A36u, false);
    /* Left/right tires */
    int32_t tire_w = veh_w / 7;
    int32_t tire_h = veh_h / 2;
    fuel_gfx_draw_rect(ctx, veh_x - tire_w / 2, veh_y + veh_h - tire_h / 2, tire_w, tire_h, 0xFF15181Cu, false);
    fuel_gfx_draw_rect(ctx, veh_x + veh_w - tire_w / 2, veh_y + veh_h - tire_h / 2, tire_w, tire_h, 0xFF15181Cu, false);
    drawn += 4u;

    fuel_gfx_present(ctx);
    return drawn;
}
