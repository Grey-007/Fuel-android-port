#include "fuel_menu.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void safe_copy(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0u) {
        return;
    }
    size_t len = strlen(src);
    if (len >= cap) {
        len = cap - 1u;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static bool join_shader_path(const char *dir, const char *file, char *out, size_t cap) {
    if (!dir || !file || !out || cap == 0u) {
        return false;
    }
    size_t ld = strlen(dir);
    size_t lf = strlen(file);
    if (ld == 0u || lf == 0u || ld + 1u + lf >= cap) {
        return false;
    }
    memcpy(out, dir, ld);
    out[ld] = '/';
    memcpy(out + ld + 1u, file, lf + 1u);
    return true;
}

static bool is_ident_char(unsigned char ch) {
    return isalnum(ch) != 0 || ch == '_';
}

static void record_entrypoint(FuelShaderModule *mod, const char *name, size_t len) {
    if (len == 0u || len >= 48u || mod->entrypoint_count >= 16u) {
        return;
    }
    char buf[48];
    memcpy(buf, name, len);
    buf[len] = '\0';

    for (size_t i = 0; i < mod->entrypoint_count; ++i) {
        if (strcmp(mod->entrypoints[i], buf) == 0) {
            return;
        }
    }
    safe_copy(mod->entrypoints[mod->entrypoint_count], 48u, buf);
    mod->entrypoint_count++;
}

static void scan_shader_line(FuelShaderModule *mod, const char *line) {
    if (strstr(line, "tex2D(") != NULL || strstr(line, "tex2D ") != NULL) {
        mod->uses_tex2d = true;
    }
    if (strstr(line, "half") != NULL) {
        mod->uses_half_precision = true;
    }
    if (strstr(line, "asm ") != NULL || strstr(line, "asm{") != NULL || strstr(line, "asm\t") != NULL) {
        mod->uses_inline_asm = true;
    }

    const char *prefixes[2] = {"vh_", "ph_"};
    for (int p = 0; p < 2; ++p) {
        const char *hit = strstr(line, prefixes[p]);
        while (hit != NULL) {
            bool prev_ok = (hit == line) || !is_ident_char((unsigned char)hit[-1]);
            const char *end = hit;
            while (is_ident_char((unsigned char)*end)) {
                end++;
            }
            const char *after = end;
            while (*after == ' ' || *after == '\t') {
                after++;
            }
            if (prev_ok && *after == '(') {
                record_entrypoint(mod, hit, (size_t)(end - hit));
            }
            hit = strstr(end, prefixes[p]);
        }
    }
}

static bool parse_hlsl_recursive(
    const char *shader_dir,
    const char *rel_file,
    int depth,
    FuelShaderModule *mod
) {
    if (depth > 8) {
        return false;
    }
    char full_path[512];
    if (!join_shader_path(shader_dir, rel_file, full_path, sizeof(full_path))) {
        return false;
    }
    FILE *fp = fopen(full_path, "rb");
    if (!fp) {
        return false;
    }

    char line[1024];
    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        mod->total_lines++;
        scan_shader_line(mod, line);

        const char *p = line;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (strncmp(p, "#include", 8) == 0) {
            const char *q1 = strchr(p + 8, '"');
            const char *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
            if (q1 && q2 && q2 > q1 + 1 && (size_t)(q2 - q1 - 1) < 128u) {
                char inc_file[128];
                size_t len = (size_t)(q2 - q1 - 1);
                memcpy(inc_file, q1 + 1, len);
                inc_file[len] = '\0';
                mod->include_count++;
                if (!parse_hlsl_recursive(shader_dir, inc_file, depth + 1, mod)) {
                    fclose(fp);
                    return false;
                }
            }
        }
    }

    fclose(fp);
    return true;
}

bool fuel_shader_load_hlsl(
    const char *shader_dir,
    const char *entry_file,
    FuelShaderModule *out_mod
) {
    if (!shader_dir || !entry_file || !out_mod) {
        return false;
    }
    memset(out_mod, 0, sizeof(*out_mod));
    if (!join_shader_path(shader_dir, entry_file, out_mod->path, sizeof(out_mod->path))) {
        return false;
    }
    return parse_hlsl_recursive(shader_dir, entry_file, 0, out_mod);
}
