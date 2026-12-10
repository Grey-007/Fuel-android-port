#define _POSIX_C_SOURCE 200809L

#include "fuel_android.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static uint64_t read_clock_ns(clockid_t clk_id) {
#if defined(CLOCK_MONOTONIC)
    struct timespec ts;
    if (clock_gettime(clk_id, &ts) == 0) {
        return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
    }
#else
    (void)clk_id;
#endif
    return 0ULL;
}

static void read_proc_memory(uint64_t *out_rss_kb, uint64_t *out_sys_used_mb, uint64_t *out_sys_total_mb) {
    uint64_t rss_kb = 0ULL;
    uint64_t mem_total_kb = 0ULL;
    uint64_t mem_avail_kb = 0ULL;

    FILE *fp_stat = fopen("/proc/self/status", "rb");
    if (fp_stat) {
        char line[256];
        while (fgets(line, (int)sizeof(line), fp_stat) != NULL) {
            if (strncmp(line, "VmRSS:", 6) == 0) {
                unsigned long long val = 0ULL;
                if (sscanf(line + 6, "%llu", &val) == 1) {
                    rss_kb = (uint64_t)val;
                }
                break;
            }
        }
        fclose(fp_stat);
    }

    FILE *fp_mem = fopen("/proc/meminfo", "rb");
    if (fp_mem) {
        char line[256];
        while (fgets(line, (int)sizeof(line), fp_mem) != NULL) {
            unsigned long long val = 0ULL;
            if (strncmp(line, "MemTotal:", 9) == 0 && sscanf(line + 9, "%llu", &val) == 1) {
                mem_total_kb = (uint64_t)val;
            } else if (strncmp(line, "MemAvailable:", 13) == 0 && sscanf(line + 13, "%llu", &val) == 1) {
                mem_avail_kb = (uint64_t)val;
            }
        }
        fclose(fp_mem);
    }

    if (out_rss_kb) *out_rss_kb = rss_kb;
    if (out_sys_total_mb) *out_sys_total_mb = mem_total_kb / 1024ULL;
    if (out_sys_used_mb) {
        if (mem_total_kb >= mem_avail_kb && mem_total_kb > 0ULL) {
            *out_sys_used_mb = (mem_total_kb - mem_avail_kb) / 1024ULL;
        } else {
            *out_sys_used_mb = rss_kb / 1024ULL;
        }
    }
}

void fuel_telemetry_init(FuelTelemetryState *tm) {
    if (!tm) {
        return;
    }
    memset(tm, 0, sizeof(*tm));
    tm->prev_wall_ns = read_clock_ns(CLOCK_MONOTONIC);
#ifdef CLOCK_PROCESS_CPUTIME_ID
    tm->prev_cpu_ns = read_clock_ns(CLOCK_PROCESS_CPUTIME_ID);
#endif
    read_proc_memory(&tm->process_rss_kb, &tm->sys_ram_used_mb, &tm->sys_ram_total_mb);
}

void fuel_telemetry_sample(
    FuelTelemetryState *tm,
    double frame_dt,
    const FuelAndroidConfig *cfg
) {
    if (!tm) {
        return;
    }
    if (!cfg || (!cfg->show_fps && !cfg->show_ram && !cfg->show_cpu)) {
        /* Zero syscalls/file-opens when all telemetry overlays are turned off. */
        tm->hud_text[0] = '\0';
        return;
    }

    if (frame_dt > 0.0 && frame_dt < 1.0) {
        tm->elapsed_accum += frame_dt;
        tm->frame_accum++;
        tm->frame_time_ms = frame_dt * 1000.0;
    }

    /* Update smoothed FPS/RAM/CPU at 2 Hz (every 0.50s) to minimize /proc overhead on low-end CPUs */
    if (tm->elapsed_accum >= 0.50 || tm->fps <= 0.01) {
        if (tm->elapsed_accum > 0.001 && tm->frame_accum > 0u) {
            tm->fps = (double)tm->frame_accum / tm->elapsed_accum;
        } else if (frame_dt > 0.0) {
            tm->fps = 1.0 / frame_dt;
        }
        tm->elapsed_accum = 0.0;
        tm->frame_accum = 0u;

        uint64_t now_wall = read_clock_ns(CLOCK_MONOTONIC);
#ifdef CLOCK_PROCESS_CPUTIME_ID
        uint64_t now_cpu = read_clock_ns(CLOCK_PROCESS_CPUTIME_ID);
#else
        uint64_t now_cpu = 0ULL;
#endif
        if (now_wall > tm->prev_wall_ns && tm->prev_wall_ns > 0ULL && now_cpu >= tm->prev_cpu_ns) {
            double dw = (double)(now_wall - tm->prev_wall_ns);
            double dc = (double)(now_cpu - tm->prev_cpu_ns);
            double pct = (dc / dw) * 100.0;
            if (pct < 0.0) pct = 0.0;
            if (pct > 100.0) pct = 100.0;
            tm->cpu_percent = pct;
        }
        tm->prev_wall_ns = now_wall;
        tm->prev_cpu_ns = now_cpu;
        read_proc_memory(&tm->process_rss_kb, &tm->sys_ram_used_mb, &tm->sys_ram_total_mb);
    }

    size_t pos = 0u;
    if (cfg->show_fps) {
        int n = snprintf(tm->hud_text + pos, sizeof(tm->hud_text) - pos,
            "FPS %.1f", tm->fps);
        if (n > 0 && (size_t)n < sizeof(tm->hud_text) - pos) {
            pos += (size_t)n;
        }
    }
    if (cfg->show_ram) {
        uint64_t rss_mb = (tm->process_rss_kb + 512ULL) / 1024ULL;
        int n = snprintf(tm->hud_text + pos, sizeof(tm->hud_text) - pos,
            "%sRAM %lluMB (%llu/%lluMB)",
            pos > 0u ? " | " : "",
            (unsigned long long)rss_mb,
            (unsigned long long)tm->sys_ram_used_mb,
            (unsigned long long)tm->sys_ram_total_mb);
        if (n > 0 && (size_t)n < sizeof(tm->hud_text) - pos) {
            pos += (size_t)n;
        }
    }
    if (cfg->show_cpu) {
        (void)snprintf(tm->hud_text + pos, sizeof(tm->hud_text) - pos,
            "%sCPU %.0f%%",
            pos > 0u ? " | " : "",
            tm->cpu_percent);
    }
}

/* Compact 3x5 bitmap glyphs for crisp dependency-free HUD rendering into RGBA8 */
static uint16_t glyph_3x5(char ch) {
    switch (toupper((unsigned char)ch)) {
    case '0': return 0x7B6Fu;
    case '1': return 0x2492u;
    case '2': return 0x73E7u;
    case '3': return 0x72CFu;
    case '4': return 0x5BC9u;
    case '5': return 0x79CFu;
    case '6': return 0x79EFu;
    case '7': return 0x7249u;
    case '8': return 0x7BEFu;
    case '9': return 0x7BCFu;
    case 'A': return 0x2BEDu;
    case 'B': return 0x6AEFu;
    case 'C': return 0x7927u;
    case 'F': return 0x79E4u;
    case 'M': return 0x5FEDu;
    case 'P': return 0x7BE4u;
    case 'R': return 0x6BEDu;
    case 'S': return 0x79CFu;
    case 'U': return 0x5B6Fu;
    case '.': return 0x0002u;
    case ':': return 0x0410u;
    case '/': return 0x12A4u;
    case '|': return 0x2492u;
    case '%': return 0x5295u;
    case '(': return 0x3493u;
    case ')': return 0x6496u;
    default:  return 0x0000u;
    }
}

void fuel_telemetry_draw_overlay(
    FuelGfxContext *ctx,
    const FuelTelemetryState *tm,
    const FuelAndroidConfig *cfg
) {
    if (!ctx || !ctx->framebuffer_rgba8 || !tm || !cfg || tm->hud_text[0] == '\0') {
        return;
    }
    int32_t scale = (int32_t)ctx->ui_viewport.scale;
    if (scale < 2) scale = 2;
    size_t len = strlen(tm->hud_text);
    int32_t box_w = (int32_t)len * (4 * scale) + 12;
    int32_t box_h = 5 * scale + 12;
    int32_t bx = (int32_t)ctx->ui_viewport.offset_x + 12;
    int32_t by = (int32_t)ctx->ui_viewport.offset_y + 12;

    fuel_gfx_draw_rect(ctx, bx, by, box_w, box_h, 0xB0101820u, true);
    for (size_t i = 0u; i < len; ++i) {
        uint16_t bits = glyph_3x5(tm->hud_text[i]);
        int32_t gx = bx + 6 + (int32_t)i * (4 * scale);
        int32_t gy = by + 6;
        for (int row = 0; row < 5; ++row) {
            for (int col = 0; col < 3; ++col) {
                int shift = (4 - row) * 3 + (2 - col);
                if (((bits >> shift) & 1u) != 0u) {
                    fuel_gfx_draw_rect(
                        ctx,
                        gx + col * scale,
                        gy + row * scale,
                        scale,
                        scale,
                        0xFF34D399u,
                        false
                    );
                }
            }
        }
    }
}
