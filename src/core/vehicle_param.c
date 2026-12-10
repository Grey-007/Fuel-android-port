#include "fuel_gameplay.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_cstr(char *dst, size_t cap, const char *src) {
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

static bool append_vehicle_slot(FuelVehicleCatalog *cat, const FuelVehicleSlot *slot) {
    size_t new_count = cat->count + 1u;
    FuelVehicleSlot *grown = realloc(cat->items, new_count * sizeof(FuelVehicleSlot));
    if (!grown) {
        return false;
    }
    cat->items = grown;
    cat->items[cat->count] = *slot;
    cat->count = new_count;
    return true;
}

bool fuel_vehicle_load_catalog(const char *path, FuelVehicleCatalog *out_cat) {
    if (!path || !out_cat) {
        return false;
    }
    memset(out_cat, 0, sizeof(*out_cat));

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }

    FuelVehicleSlot current;
    bool has_current = false;
    memset(&current, 0, sizeof(current));

    char line[512];
    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        const char *p = line;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (strncmp(p, "VehiclePP", 9) != 0 || !isspace((unsigned char)p[9])) {
            continue;
        }
        p += 10;
        char *end_idx = NULL;
        long idx = strtol(p, &end_idx, 10);
        if (end_idx == p || idx < 0 || idx >= (long)FUEL_VEHICLE_PP_MAX) {
            continue;
        }
        const char *val = end_idx;
        while (*val == ' ' || *val == '\t') {
            val++;
        }

        if (idx == 0) {
            if (has_current && !append_vehicle_slot(out_cat, &current)) {
                fclose(fp);
                fuel_vehicle_free_catalog(out_cat);
                return false;
            }
            memset(&current, 0, sizeof(current));
            has_current = true;
            if (*val == '"') {
                val++;
                const char *q = strchr(val, '"');
                size_t len = q ? (size_t)(q - val) : strlen(val);
                if (len >= sizeof(current.mesh_id)) {
                    len = sizeof(current.mesh_id) - 1u;
                }
                memcpy(current.mesh_id, val, len);
                current.mesh_id[len] = '\0';
            } else {
                size_t len = strcspn(val, " \t\r\n");
                if (len >= sizeof(current.mesh_id)) {
                    len = sizeof(current.mesh_id) - 1u;
                }
                memcpy(current.mesh_id, val, len);
                current.mesh_id[len] = '\0';
            }
            current.present[0] = 1u;
            current.param_count = 1u;
        } else if (has_current) {
            char *end_val = NULL;
            float f = strtof(val, &end_val);
            if (end_val != val) {
                current.params[(uint32_t)idx] = f;
                if (current.present[(uint32_t)idx] == 0u) {
                    current.present[(uint32_t)idx] = 1u;
                    current.param_count++;
                }
            }
        }
    }

    fclose(fp);
    if (has_current && !append_vehicle_slot(out_cat, &current)) {
        fuel_vehicle_free_catalog(out_cat);
        return false;
    }
    return out_cat->count > 0u;
}

const FuelVehicleSlot *fuel_vehicle_find_by_mesh(
    const FuelVehicleCatalog *cat,
    const char *mesh_id
) {
    if (!cat || !cat->items || !mesh_id) {
        return NULL;
    }
    for (size_t i = 0; i < cat->count; ++i) {
        if (strcmp(cat->items[i].mesh_id, mesh_id) == 0) {
            return &cat->items[i];
        }
    }
    return NULL;
}

void fuel_vehicle_free_catalog(FuelVehicleCatalog *cat) {
    if (!cat) {
        return;
    }
    free(cat->items);
    memset(cat, 0, sizeof(*cat));
}

bool fuel_clone_load_table(const char *path, FuelCloneTable *out_tbl) {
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
        char *p = line;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (p[0] == '\0' || p[0] == '\r' || p[0] == '\n' || (p[0] == '/' && p[1] == '/')) {
            continue;
        }
        char *tok0 = p;
        size_t l0 = strcspn(tok0, " \t\r\n");
        if (l0 == 0u) {
            continue;
        }
        tok0[l0] = '\0';
        if (strcmp(tok0, "cloneclass") != 0) {
            continue;
        }

        char *rest = tok0 + l0 + 1u;
        char *tokens[8];
        size_t tcount = 0u;
        while (*rest != '\0' && tcount < 8u) {
            while (*rest == ' ' || *rest == '\t' || *rest == '\r' || *rest == '\n') {
                rest++;
            }
            if (*rest == '\0' || (*rest == '/' && rest[1] == '/')) {
                break;
            }
            tokens[tcount++] = rest;
            size_t len = strcspn(rest, " \t\r\n");
            rest += len;
            if (*rest != '\0') {
                *rest++ = '\0';
            }
        }

        if (tcount >= 2u) {
            size_t new_count = out_tbl->count + 1u;
            FuelCloneRule *grown = realloc(out_tbl->rules, new_count * sizeof(FuelCloneRule));
            if (!grown) {
                fclose(fp);
                fuel_clone_free_table(out_tbl);
                return false;
            }
            out_tbl->rules = grown;
            FuelCloneRule *rule = &out_tbl->rules[out_tbl->count];
            copy_cstr(rule->derived_class, sizeof(rule->derived_class), tokens[0]);
            copy_cstr(rule->base_class, sizeof(rule->base_class), tokens[tcount - 1u]);
            out_tbl->count = new_count;
        }
    }

    fclose(fp);
    return out_tbl->count > 0u;
}

const char *fuel_clone_resolve_base(const FuelCloneTable *tbl, const char *derived_class) {
    if (!tbl || !tbl->rules || !derived_class) {
        return NULL;
    }
    for (size_t i = 0; i < tbl->count; ++i) {
        if (strcmp(tbl->rules[i].derived_class, derived_class) == 0) {
            return tbl->rules[i].base_class;
        }
    }
    return NULL;
}

void fuel_clone_free_table(FuelCloneTable *tbl) {
    if (!tbl) {
        return;
    }
    free(tbl->rules);
    memset(tbl, 0, sizeof(*tbl));
}

void fuel_sim_clock_init(FuelSimClock *clk, double fixed_hz, float resolution_scale) {
    if (!clk) {
        return;
    }
    memset(clk, 0, sizeof(*clk));
    double hz = fixed_hz > 1.0 ? fixed_hz : 60.0;
    clk->fixed_dt = 1.0 / hz;
    clk->max_frame_dt = 0.10;
    clk->resolution_scale = (resolution_scale >= 0.25f && resolution_scale <= 2.0f)
        ? resolution_scale
        : 1.0f;
}

void fuel_vehicle_sim_init(FuelVehicleSimState *sim, const FuelVehicleSlot *slot) {
    if (!sim) {
        return;
    }
    memset(sim, 0, sizeof(*sim));
    if (slot) {
        copy_cstr(sim->mesh_id, sizeof(sim->mesh_id), slot->mesh_id);
        sim->mass_kg = (slot->present[2] && slot->params[2] > 50.0f) ? slot->params[2] : 1500.0f;
        sim->max_steer_param = (slot->present[6] && slot->params[6] > 0.1f) ? slot->params[6] : 1.0f;
    } else {
        copy_cstr(sim->mesh_id, sizeof(sim->mesh_id), "DEFAULT_VEHICLE");
        sim->mass_kg = 1500.0f;
        sim->max_steer_param = 1.0f;
    }
}

uint32_t fuel_sim_step_vehicle(
    FuelSimClock *clk,
    double frame_dt,
    const FuelInputState *input,
    FuelVehicleSimState *sim
) {
    if (!clk || !sim || !input || frame_dt <= 0.0) {
        return 0u;
    }
    double clamped_dt = frame_dt > clk->max_frame_dt ? clk->max_frame_dt : frame_dt;
    clk->accumulator += clamped_dt;

    /* Preserve consistent handling regardless of display refresh (60 / 120 / 144 Hz). */
    const double accel_base = 16.5 * (1500.0 / (double)sim->mass_kg);
    const double brake_decel = 26.0;
    const double aero_drag = 0.014;
    const double roll_drag = 0.65;
    uint32_t steps = 0u;

    while (clk->accumulator + 1e-12 >= clk->fixed_dt) {
        clk->accumulator -= clk->fixed_dt;
        double dt = clk->fixed_dt;

        if (!input->paused) {
            if (input->reset_vehicle) {
                sim->speed_mps = 0.0;
                sim->suspension_comp = 0.0;
            } else {
                double drive = (double)input->throttle * accel_base - (double)input->brake * brake_decel;
                if (input->handbrake) {
                    drive -= (sim->speed_mps > 0.0 ? 22.0 : 0.0);
                }
                double drag = roll_drag + aero_drag * sim->speed_mps * sim->speed_mps;
                if (sim->speed_mps < 0.05 && input->throttle <= 0.01f) {
                    drag = 0.0;
                }
                sim->speed_mps += (drive - drag) * dt;
                if (sim->speed_mps < 0.0) {
                    sim->speed_mps = 0.0;
                }

                double speed_factor = sim->speed_mps > 1.0 ? 1.0 : sim->speed_mps;
                double steer_rate = (double)input->steer * (double)sim->max_steer_param * 0.85 * speed_factor;
                sim->heading_rad += steer_rate * dt;
                sim->x += sin(sim->heading_rad) * sim->speed_mps * dt;
                sim->z += cos(sim->heading_rad) * sim->speed_mps * dt;
                sim->suspension_comp = 0.08 * sin(clk->sim_time_s * 6.0) * (sim->speed_mps / 40.0);
            }
        }
        clk->sim_time_s += dt;
        clk->total_steps++;
        steps++;
    }
    return steps;
}
