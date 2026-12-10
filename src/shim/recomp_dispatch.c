#include "fuel_ext.h"

#include <string.h>

const FuelShimEntry *fuel_recomp_lookup_thunk(const char *dll_name, const char *symbol_hint) {
    if (!dll_name || !symbol_hint) {
        return NULL;
    }
    size_t count = 0u;
    const FuelShimEntry *entries = fuel_get_entrypoint_shims(&count);
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(entries[i].dll_name, dll_name) == 0
            && strstr(entries[i].symbol_name, symbol_hint) != NULL) {
            return &entries[i];
        }
    }
    return NULL;
}

void fuel_recomp_summarize_stages(FuelRecompStageSummary out_stages[3]) {
    if (!out_stages) {
        return;
    }
    for (int s = 0; s < 3; ++s) {
        out_stages[s].stage = (FuelShimStage)s;
        out_stages[s].total_entries = 0u;
        out_stages[s].active_entries = 0u;
    }
    size_t count = 0u;
    const FuelShimEntry *entries = fuel_get_entrypoint_shims(&count);
    for (size_t i = 0; i < count; ++i) {
        int idx = (int)entries[i].stage;
        if (idx >= 0 && idx < 3) {
            out_stages[idx].total_entries++;
            if (entries[i].implemented) {
                out_stages[idx].active_entries++;
            }
        }
    }
}
