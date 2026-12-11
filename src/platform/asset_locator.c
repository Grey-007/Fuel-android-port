#include "fuel_android.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static bool copy_str_checked(char *dst, size_t cap, const char *src) {
    if (!dst || !src || cap == 0u) {
        return false;
    }
    size_t len = strlen(src);
    if (len >= cap) {
        return false;
    }
    memcpy(dst, src, len + 1u);
    return true;
}

static bool join_path_file(char *dst, size_t cap, const char *dir, const char *file) {
    if (!dst || !dir || !file || cap == 0u) {
        return false;
    }
    size_t ld = strlen(dir);
    size_t lf = strlen(file);
    while (ld > 1u && dir[ld - 1u] == '/') {
        ld--;
    }
    if (ld == 0u || lf == 0u || ld + 1u + lf >= cap) {
        return false;
    }
    memcpy(dst, dir, ld);
    dst[ld] = '/';
    memcpy(dst + ld + 1u, file, lf + 1u);
    return true;
}

static int hex_val(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static bool url_decode(const char *src, char *dst, size_t cap) {
    size_t di = 0u;
    for (size_t si = 0u; src[si] != '\0'; ++si) {
        char ch = src[si];
        if (ch == '%') {
            int hi = hex_val(src[si + 1u]);
            int lo = (hi >= 0) ? hex_val(src[si + 2u]) : -1;
            if (hi < 0 || lo < 0) {
                return false;
            }
            unsigned byte = (unsigned)((hi << 4) | lo);
            if (byte == 0u) {
                return false; /* Reject NUL smuggling */
            }
            ch = (char)byte;
            si += 2u;
        }
        if (di + 1u >= cap) {
            return false;
        }
        dst[di++] = ch;
    }
    dst[di] = '\0';
    return true;
}

static bool has_unsafe_segments(const char *path) {
    if (!path || path[0] == '\0') {
        return true;
    }
    const char *p = path;
    while (*p != '\0') {
        while (*p == '/' || *p == '\\') {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        const char *start = p;
        while (*p != '\0' && *p != '/' && *p != '\\') {
            p++;
        }
        size_t len = (size_t)(p - start);
        if (len == 2u && start[0] == '.' && start[1] == '.') {
            return true;
        }
    }
    return false;
}

static void normalize_slashes(char *path) {
    for (size_t i = 0u; path[i] != '\0'; ++i) {
        if (path[i] == '\\') {
            path[i] = '/';
        }
    }
    size_t len = strlen(path);
    while (len > 1u && path[len - 1u] == '/') {
        path[--len] = '\0';
    }
}

bool fuel_uri_to_posix_path(
    const char *uri_or_path,
    char *out_path,
    size_t out_cap
) {
    if (!uri_or_path || !*uri_or_path || !out_path || out_cap == 0u) {
        return false;
    }

    char decoded[1024];
    if (strncmp(uri_or_path, "file://", 7) == 0) {
        const char *rest = uri_or_path + 7;
        if (!url_decode(rest, decoded, sizeof(decoded))) {
            return false;
        }
        normalize_slashes(decoded);
        if (decoded[0] != '/' || has_unsafe_segments(decoded)) {
            return false;
        }
        return copy_str_checked(out_path, out_cap, decoded);
    }

    if (strncmp(uri_or_path, "content://", 10) == 0) {
        /* Support SAF external storage URIs:
         *   content://com.android.externalstorage.documents/tree/<doc_id>
         *   <doc_id> looks like "primary:Games/FUEL" or "1A2B-3C4D:FUEL"
         */
        const char *tree = strstr(uri_or_path, "/tree/");
        if (!tree) {
            return false;
        }
        const char *doc_enc = tree + 6;
        /* Ignore nested "/document/..." suffix if present */
        char raw_doc[512];
        const char *doc_sub = strstr(doc_enc, "/document/");
        size_t enc_len = doc_sub ? (size_t)(doc_sub - doc_enc) : strlen(doc_enc);
        if (enc_len == 0u || enc_len >= sizeof(raw_doc)) {
            return false;
        }
        memcpy(raw_doc, doc_enc, enc_len);
        raw_doc[enc_len] = '\0';

        if (!url_decode(raw_doc, decoded, sizeof(decoded))) {
            return false;
        }
        char *colon = strchr(decoded, ':');
        if (!colon) {
            return false;
        }
        *colon = '\0';
        const char *vol = decoded;
        const char *rel = colon + 1;
        while (*rel == '/') {
            rel++;
        }
        if (vol[0] == '\0' || has_unsafe_segments(vol) || has_unsafe_segments(rel)) {
            return false;
        }

        char final_buf[1024];
        if (strcmp(vol, "primary") == 0) {
            if (*rel == '\0') {
                if (!copy_str_checked(final_buf, sizeof(final_buf), "/storage/emulated/0")) {
                    return false;
                }
            } else if (!join_path_file(final_buf, sizeof(final_buf), "/storage/emulated/0", rel)) {
                return false;
            }
        } else {
            char vol_root[256];
            if (!join_path_file(vol_root, sizeof(vol_root), "/storage", vol)) {
                return false;
            }
            if (*rel == '\0') {
                if (!copy_str_checked(final_buf, sizeof(final_buf), vol_root)) {
                    return false;
                }
            } else if (!join_path_file(final_buf, sizeof(final_buf), vol_root, rel)) {
                return false;
            }
        }
        normalize_slashes(final_buf);
        return copy_str_checked(out_path, out_cap, final_buf);
    }

    /* Direct POSIX path */
    if (!copy_str_checked(decoded, sizeof(decoded), uri_or_path)) {
        return false;
    }
    normalize_slashes(decoded);
    if (has_unsafe_segments(decoded)) {
        return false;
    }
    return copy_str_checked(out_path, out_cap, decoded);
}

bool fuel_android_save_asset_root(
    const char *config_dir,
    const char *asset_root_or_uri
) {
    if (!config_dir || !*config_dir || !asset_root_or_uri || !*asset_root_or_uri) {
        return false;
    }
    char normalized[512];
    if (!fuel_uri_to_posix_path(asset_root_or_uri, normalized, sizeof(normalized))) {
        return false;
    }
    char cfg_file[1024];
    if (!join_path_file(cfg_file, sizeof(cfg_file), config_dir, "fuel_asset_root.txt")) {
        return false;
    }
    FILE *fp = fopen(cfg_file, "wb");
    if (!fp) {
        return false;
    }
    size_t len = strlen(normalized);
    bool ok = (fwrite(normalized, 1u, len, fp) == len) && (fwrite("\n", 1u, 1u, fp) == 1u);
    fclose(fp);
    return ok;
}

bool fuel_android_load_saved_asset_root(
    const char *config_dir,
    char *out_path,
    size_t out_cap
) {
    if (!config_dir || !*config_dir || !out_path || out_cap == 0u) {
        return false;
    }
    char cfg_file[1024];
    if (!join_path_file(cfg_file, sizeof(cfg_file), config_dir, "fuel_asset_root.txt")) {
        return false;
    }
    FILE *fp = fopen(cfg_file, "rb");
    if (!fp) {
        return false;
    }
    char line[1024];
    bool read_ok = fgets(line, (int)sizeof(line), fp) != NULL;
    fclose(fp);
    if (!read_ok) {
        return false;
    }
    size_t len = strlen(line);
    while (len > 0u && (line[len - 1u] == '\n' || line[len - 1u] == '\r' || isspace((unsigned char)line[len - 1u]))) {
        line[--len] = '\0';
    }
    return fuel_uri_to_posix_path(line, out_path, out_cap);
}

void fuel_android_config_defaults(FuelAndroidConfig *out_cfg) {
    if (!out_cfg) {
        return;
    }
    out_cfg->res_scale = 0.0f; /* Auto-pick dynamically from surface dimensions */
    out_cfg->target_hz = 60u;
    out_cfg->fixed_physics_hz = 60.0;
    out_cfg->backend = FUEL_GFX_BACKEND_AUTO;
    out_cfg->overlay_mode = FUEL_OVERLAY_AUTO;
    out_cfg->controller_deadzone = 0.15f;
    out_cfg->audio_enabled = true;
    out_cfg->vsync = true;
    out_cfg->show_fps = false;
    out_cfg->show_ram = false;
    out_cfg->show_cpu = false;
}

static FuelGfxBackendKind parse_backend(const char *val) {
    if (strcmp(val, "vulkan") == 0) return FUEL_GFX_BACKEND_VULKAN;
    if (strcmp(val, "gles") == 0) return FUEL_GFX_BACKEND_GLES;
    if (strcmp(val, "headless") == 0) return FUEL_GFX_BACKEND_HEADLESS;
    return FUEL_GFX_BACKEND_AUTO;
}

static const char *backend_to_str(FuelGfxBackendKind kind) {
    switch (kind) {
    case FUEL_GFX_BACKEND_VULKAN: return "vulkan";
    case FUEL_GFX_BACKEND_GLES: return "gles";
    case FUEL_GFX_BACKEND_HEADLESS: return "headless";
    default: return "auto";
    }
}

static FuelTouchOverlayMode parse_overlay_mode(const char *val) {
    if (strcmp(val, "show") == 0) return FUEL_OVERLAY_ALWAYS_SHOW;
    if (strcmp(val, "hide") == 0) return FUEL_OVERLAY_ALWAYS_HIDE;
    return FUEL_OVERLAY_AUTO;
}

static const char *overlay_to_str(FuelTouchOverlayMode mode) {
    switch (mode) {
    case FUEL_OVERLAY_ALWAYS_SHOW: return "show";
    case FUEL_OVERLAY_ALWAYS_HIDE: return "hide";
    default: return "auto";
    }
}

bool fuel_android_load_config(
    const char *config_dir,
    FuelAndroidConfig *out_cfg
) {
    if (!out_cfg) {
        return false;
    }
    fuel_android_config_defaults(out_cfg);

    if (!config_dir || !*config_dir) {
        return false;
    }
    char cfg_file[1024];
    if (!join_path_file(cfg_file, sizeof(cfg_file), config_dir, "fuel_runtime.cfg")) {
        return false;
    }
    FILE *fp = fopen(cfg_file, "rb");
    if (!fp) {
        return false;
    }
    char line[256];
    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        char key[64];
        char val[64];
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }
        if (sscanf(line, "%63[^= \t]=%63s", key, val) == 2) {
            if (strcmp(key, "res_scale") == 0) {
                float f = 0.0f;
                if (sscanf(val, "%f", &f) == 1 && (f == 0.0f || (f >= 0.25f && f <= 1.0f))) {
                    out_cfg->res_scale = f;
                }
            } else if (strcmp(key, "target_hz") == 0) {
                unsigned hz = 0u;
                if (sscanf(val, "%u", &hz) == 1 && (hz == 0u || (hz >= 30u && hz <= 240u))) {
                    out_cfg->target_hz = (uint32_t)hz;
                }
            } else if (strcmp(key, "fixed_physics_hz") == 0) {
                double phz = 0.0;
                if (sscanf(val, "%lf", &phz) == 1 && phz >= 30.0 && phz <= 240.0) {
                    out_cfg->fixed_physics_hz = phz;
                }
            } else if (strcmp(key, "backend") == 0) {
                out_cfg->backend = parse_backend(val);
            } else if (strcmp(key, "overlay_mode") == 0) {
                out_cfg->overlay_mode = parse_overlay_mode(val);
            } else if (strcmp(key, "deadzone") == 0) {
                float dz = 0.15f;
                if (sscanf(val, "%f", &dz) == 1 && dz >= 0.0f && dz <= 0.45f) {
                    out_cfg->controller_deadzone = dz;
                }
            } else if (strcmp(key, "audio") == 0) {
                out_cfg->audio_enabled = (strcmp(val, "0") != 0 && strcmp(val, "false") != 0);
            } else if (strcmp(key, "vsync") == 0) {
                out_cfg->vsync = (strcmp(val, "0") != 0 && strcmp(val, "false") != 0);
            } else if (strcmp(key, "show_fps") == 0) {
                out_cfg->show_fps = (strcmp(val, "1") == 0 || strcmp(val, "true") == 0);
            } else if (strcmp(key, "show_ram") == 0) {
                out_cfg->show_ram = (strcmp(val, "1") == 0 || strcmp(val, "true") == 0);
            } else if (strcmp(key, "show_cpu") == 0) {
                out_cfg->show_cpu = (strcmp(val, "1") == 0 || strcmp(val, "true") == 0);
            }
        }
    }
    fclose(fp);
    return true;
}

bool fuel_android_save_config(
    const char *config_dir,
    const FuelAndroidConfig *cfg
) {
    if (!config_dir || !*config_dir || !cfg) {
        return false;
    }
    char cfg_file[1024];
    if (!join_path_file(cfg_file, sizeof(cfg_file), config_dir, "fuel_runtime.cfg")) {
        return false;
    }
    FILE *fp = fopen(cfg_file, "wb");
    if (!fp) {
        return false;
    }
    fprintf(fp,
        "res_scale=%.2f\n"
        "target_hz=%u\n"
        "fixed_physics_hz=%.0f\n"
        "backend=%s\n"
        "overlay_mode=%s\n"
        "deadzone=%.2f\n"
        "audio=%d\n"
        "vsync=%d\n"
        "show_fps=%d\n"
        "show_ram=%d\n"
        "show_cpu=%d\n",
        cfg->res_scale,
        cfg->target_hz,
        cfg->fixed_physics_hz,
        backend_to_str(cfg->backend),
        overlay_to_str(cfg->overlay_mode),
        cfg->controller_deadzone,
        cfg->audio_enabled ? 1 : 0,
        cfg->vsync ? 1 : 0,
        cfg->show_fps ? 1 : 0,
        cfg->show_ram ? 1 : 0,
        cfg->show_cpu ? 1 : 0);
    fclose(fp);
    return true;
}

uint64_t fuel_android_query_system_ram_mb(void) {
    FILE *fp = fopen("/proc/meminfo", "rb");
    if (!fp) {
        return 0ULL;
    }
    uint64_t total_mb = 0ULL;
    char line[256];
    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        unsigned long long kb = 0ULL;
        if (strncmp(line, "MemTotal:", 9) == 0 && sscanf(line + 9, "%llu", &kb) == 1) {
            total_mb = (uint64_t)(kb / 1024ULL);
            break;
        }
    }
    fclose(fp);
    return total_mb;
}

size_t fuel_android_recommended_tex_cache_bytes(uint64_t system_ram_mb) {
    if (system_ram_mb > 0ULL && system_ram_mb <= 3072ULL) {
        return 4u * 1024u * 1024u;  /* Ultra-low-RAM devices (<=3 GB): 4 MiB cache */
    }
    if (system_ram_mb > 0ULL && system_ram_mb <= 4096ULL) {
        return 8u * 1024u * 1024u;  /* Low-RAM devices (3-4 GB): 8 MiB cache */
    }
    return 24u * 1024u * 1024u;     /* Mid/High-RAM (6-8+ GB): 24 MiB cache */
}

float fuel_android_pick_auto_res_scale(uint32_t width, uint32_t height) {
    uint32_t short_edge = width < height ? width : height;
    /* Preserve native crispness on <=1080p phones; scale 0.75x on >=1440p high-DPI tablets. */
    return short_edge >= 1440u ? 0.75f : 1.0f;
}

float fuel_android_pick_auto_res_scale_for_ram(uint32_t width, uint32_t height, uint64_t system_ram_mb) {
    uint32_t short_edge = width < height ? width : height;
    if (system_ram_mb > 0ULL && system_ram_mb <= 4096ULL) {
        return short_edge >= 1080u ? 0.50f : 0.75f;
    }
    return fuel_android_pick_auto_res_scale(width, height);
}

bool fuel_android_discover_asset_root(
    const char *config_dir,
    const char *const *candidates,
    size_t candidate_count,
    char *out_path,
    size_t out_cap
) {
    if (!out_path || out_cap == 0u) {
        return false;
    }
    out_path[0] = '\0';

    char saved[512];
    if (config_dir && fuel_android_load_saved_asset_root(config_dir, saved, sizeof(saved))) {
        if (fuel_entrypoint_init(saved)) {
            return copy_str_checked(out_path, out_cap, saved);
        }
    }

    if (candidates) {
        for (size_t i = 0u; i < candidate_count; ++i) {
            if (!candidates[i] || !*candidates[i]) {
                continue;
            }
            char resolved[512];
            if (fuel_uri_to_posix_path(candidates[i], resolved, sizeof(resolved))
                && fuel_entrypoint_init(resolved)) {
                return copy_str_checked(out_path, out_cap, resolved);
            }
        }
    }
    return false;
}

bool fuel_android_remount_assets(
    FuelAndroidRuntime *rt,
    const char *uri_or_path
) {
    if (!rt || !uri_or_path || !*uri_or_path) {
        return false;
    }
    char posix_path[512];
    if (!fuel_uri_to_posix_path(uri_or_path, posix_path, sizeof(posix_path))) {
        return false;
    }
    if (!copy_str_checked(rt->asset_root, sizeof(rt->asset_root), posix_path)) {
        return false;
    }
    rt->assets_mounted = fuel_entrypoint_init(rt->asset_root);
    if (rt->assets_mounted) {
        char vp_path[1024];
        FuelVehicleCatalog cat;
        if (fuel_resolve_asset_path(rt->asset_root, "Param\\VehiclesParam.tsc", vp_path, sizeof(vp_path))
            && fuel_vehicle_load_catalog(vp_path, &cat)) {
            const FuelVehicleSlot *slot = fuel_vehicle_find_by_mesh(&cat, "MESH_ID_MUSCLE_ROAD_6");
            fuel_vehicle_sim_init(&rt->vehicle_sim, slot ? slot : &cat.items[0]);
            fuel_vehicle_free_catalog(&cat);
        }
        if (rt->vk_live_scene.initialized) {
            fuel_vk_live_try_load_assets(&rt->vk_live_scene, &rt->vk_renderer, rt->asset_root);
        }
        (void)fuel_android_try_boot_vm(rt);
    }
    return rt->assets_mounted;
}
