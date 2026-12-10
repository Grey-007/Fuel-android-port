#include "fuel_ext.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void safe_copy_cstr(char *dst, size_t cap, const char *src) {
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

static size_t split_ws(char *line, char **tokens, size_t max_tok) {
    size_t n = 0u;
    char *p = line;
    while (*p != '\0' && n < max_tok) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            *p++ = '\0';
        }
        if (*p == '\0' || *p == '#' || (*p == '/' && p[1] == '/')) {
            break;
        }
        tokens[n++] = p;
        while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
            p++;
        }
    }
    return n;
}

static bool parse_u32_hex(const char *s, uint32_t *out) {
    if (!s || !*s) return false;
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 0);
    if (end == s || *end != '\0' || v > 0xFFFFFFFFul) return false;
    *out = (uint32_t)v;
    return true;
}

bool fuel_override_parse_line(FuelOverrideTable *tbl, const char *line) {
    if (!tbl || !line) {
        return false;
    }
    char buf[512];
    safe_copy_cstr(buf, sizeof(buf), line);
    char *tok[8];
    size_t n = split_ws(buf, tok, 8u);
    if (n == 0u) {
        return true;
    }

    if (strcmp(tok[0], "swap_object") == 0 && n >= 5u) {
        uint32_t oc = 0u, oo = 0u, nc = 0u, no = 0u;
        if (!parse_u32_hex(tok[1], &oc) || !parse_u32_hex(tok[2], &oo)
            || !parse_u32_hex(tok[3], &nc) || !parse_u32_hex(tok[4], &no)) {
            return false;
        }
        size_t next = tbl->object_swap_count + 1u;
        FuelObjectSwapRule *grown = realloc(tbl->object_swaps, next * sizeof(FuelObjectSwapRule));
        if (!grown) return false;
        tbl->object_swaps = grown;
        FuelObjectSwapRule *r = &tbl->object_swaps[tbl->object_swap_count++];
        memset(r, 0, sizeof(*r));
        r->orig_class_crc = oc;
        r->orig_object_crc = oo;
        r->new_class_crc = nc;
        r->new_object_crc = no;
        if (n >= 6u) {
            safe_copy_cstr(r->override_source, sizeof(r->override_source), tok[5]);
        }
        return true;
    }

    if (strcmp(tok[0], "clone_vehicle") == 0 && n >= 3u) {
        size_t next = tbl->vehicle_clone_count + 1u;
        FuelVehicleCloneRule *grown = realloc(tbl->vehicle_clones, next * sizeof(FuelVehicleCloneRule));
        if (!grown) return false;
        tbl->vehicle_clones = grown;
        FuelVehicleCloneRule *r = &tbl->vehicle_clones[tbl->vehicle_clone_count++];
        memset(r, 0, sizeof(*r));
        safe_copy_cstr(r->new_mesh_id, sizeof(r->new_mesh_id), tok[1]);
        safe_copy_cstr(r->source_mesh_id, sizeof(r->source_mesh_id), tok[2]);
        return true;
    }

    if (strcmp(tok[0], "override_pp") == 0 && n >= 4u) {
        char *end_idx = NULL;
        unsigned long pp_idx = strtoul(tok[2], &end_idx, 10);
        char *end_val = NULL;
        float fval = strtof(tok[3], &end_val);
        if (end_idx == tok[2] || *end_idx != '\0' || pp_idx == 0ul || pp_idx >= FUEL_VEHICLE_PP_MAX
            || end_val == tok[3] || *end_val != '\0') {
            return false;
        }
        size_t next = tbl->param_override_count + 1u;
        FuelVehicleParamOverride *grown =
            realloc(tbl->param_overrides, next * sizeof(FuelVehicleParamOverride));
        if (!grown) return false;
        tbl->param_overrides = grown;
        FuelVehicleParamOverride *r = &tbl->param_overrides[tbl->param_override_count++];
        memset(r, 0, sizeof(*r));
        safe_copy_cstr(r->mesh_id, sizeof(r->mesh_id), tok[1]);
        r->pp_index = (uint32_t)pp_idx;
        r->value = fval;
        return true;
    }

    return false;
}

bool fuel_override_load_file(const char *path, FuelOverrideTable *out_tbl) {
    if (!path || !out_tbl) {
        return false;
    }
    memset(out_tbl, 0, sizeof(*out_tbl));
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    char line[512];
    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        if (!fuel_override_parse_line(out_tbl, line)) {
            fclose(fp);
            fuel_override_free(out_tbl);
            return false;
        }
    }
    fclose(fp);
    return true;
}

void fuel_override_free(FuelOverrideTable *tbl) {
    if (!tbl) {
        return;
    }
    free(tbl->object_swaps);
    free(tbl->vehicle_clones);
    free(tbl->param_overrides);
    memset(tbl, 0, sizeof(*tbl));
}

void fuel_override_resolve_object(
    const FuelOverrideTable *tbl,
    uint32_t orig_class_crc,
    uint32_t orig_object_crc,
    uint32_t *out_class_crc,
    uint32_t *out_object_crc,
    const char **out_source
) {
    uint32_t rc = orig_class_crc;
    uint32_t ro = orig_object_crc;
    const char *src = NULL;
    if (tbl && tbl->object_swaps) {
        for (size_t i = 0; i < tbl->object_swap_count; ++i) {
            const FuelObjectSwapRule *r = &tbl->object_swaps[i];
            if (r->orig_class_crc == orig_class_crc && r->orig_object_crc == orig_object_crc) {
                rc = r->new_class_crc;
                ro = r->new_object_crc;
                src = r->override_source[0] ? r->override_source : NULL;
                break;
            }
        }
    }
    if (out_class_crc) *out_class_crc = rc;
    if (out_object_crc) *out_object_crc = ro;
    if (out_source) *out_source = src;
}

bool fuel_vehicle_apply_overrides(
    const FuelVehicleCatalog *base_cat,
    const FuelOverrideTable *overrides,
    const char *target_mesh_id,
    FuelVehicleSlot *out_slot
) {
    if (!base_cat || !target_mesh_id || !out_slot) {
        return false;
    }
    const char *source_id = target_mesh_id;
    if (overrides && overrides->vehicle_clones) {
        for (size_t i = 0; i < overrides->vehicle_clone_count; ++i) {
            if (strcmp(overrides->vehicle_clones[i].new_mesh_id, target_mesh_id) == 0) {
                source_id = overrides->vehicle_clones[i].source_mesh_id;
                break;
            }
        }
    }

    const FuelVehicleSlot *base_slot = fuel_vehicle_find_by_mesh(base_cat, source_id);
    if (!base_slot) {
        return false;
    }
    *out_slot = *base_slot;
    safe_copy_cstr(out_slot->mesh_id, sizeof(out_slot->mesh_id), target_mesh_id);

    if (overrides && overrides->param_overrides) {
        for (size_t i = 0; i < overrides->param_override_count; ++i) {
            const FuelVehicleParamOverride *ov = &overrides->param_overrides[i];
            if (strcmp(ov->mesh_id, target_mesh_id) == 0 && ov->pp_index < FUEL_VEHICLE_PP_MAX) {
                out_slot->params[ov->pp_index] = ov->value;
                if (out_slot->present[ov->pp_index] == 0u) {
                    out_slot->present[ov->pp_index] = 1u;
                    out_slot->param_count++;
                }
            }
        }
    }
    return true;
}
