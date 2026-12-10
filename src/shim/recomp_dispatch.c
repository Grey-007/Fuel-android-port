#include "fuel_ext.h"
#include "fuel_recomp.h"

#include <stdio.h>
#include <string.h>

static uint16_t read_le16_pe(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_le32_pe(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

const FuelShimEntry *fuel_recomp_lookup_thunk(const char *dll_name, const char *symbol_hint) {
    if (!dll_name || !symbol_hint) {
        return NULL;
    }
    size_t count = 0u;
    const FuelShimEntry *entries = fuel_get_entrypoint_shims(&count);
    for (size_t i = 0u; i < count; ++i) {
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
    for (size_t i = 0u; i < count; ++i) {
        int idx = (int)entries[i].stage;
        if (idx >= 0 && idx < 3) {
            out_stages[idx].total_entries++;
            if (entries[i].implemented) {
                out_stages[idx].active_entries++;
            }
        }
    }
}

/* Exact verified FUEL.exe PE32 IAT VAs mapped in read-only Step 7A analysis */
static const FuelRecompIatBinding kFuelIatBindings[] = {
    {0x008e9050u, "DINPUT8.dll",   "DirectInput8Create", FUEL_STAGE_GAMEPLAY},
    {0x008e9058u, "DSOUND.dll",    "DirectSoundCreate8", FUEL_STAGE_MENU},
    {0x008e93ccu, "WINMM.dll",     "timeSetEvent",       FUEL_STAGE_GAMEPLAY},
    {0x008e93d0u, "WINMM.dll",     "timeGetTime",        FUEL_STAGE_GAMEPLAY},
    {0x008e943cu, "XINPUT1_3.dll", "XInputSetState",     FUEL_STAGE_GAMEPLAY},
    {0x008e9440u, "XINPUT1_3.dll", "XInputGetState",     FUEL_STAGE_GAMEPLAY},
    {0x008e9448u, "binkw32.dll",   "_BinkOpen@8",        FUEL_STAGE_MENU},
    {0x008e9454u, "binkw32.dll",   "_BinkClose@4",       FUEL_STAGE_MENU},
    {0x008e948cu, "d3d9.dll",      "Direct3DCreate9",    FUEL_STAGE_MENU},
    {0x008e94dcu, "xlive.dll",     "XLiveInitialize",    FUEL_STAGE_MENU}
};

const FuelRecompIatBinding *fuel_recomp_get_iat_bindings(size_t *out_count) {
    if (out_count) {
        *out_count = sizeof(kFuelIatBindings) / sizeof(kFuelIatBindings[0]);
    }
    return kFuelIatBindings;
}

const FuelRecompIatBinding *fuel_recomp_find_iat_by_va(uint32_t iat_va) {
    size_t count = sizeof(kFuelIatBindings) / sizeof(kFuelIatBindings[0]);
    for (size_t i = 0u; i < count; ++i) {
        if (kFuelIatBindings[i].iat_va == iat_va) {
            return &kFuelIatBindings[i];
        }
    }
    return NULL;
}

bool fuel_pe_inspect_exe(const char *exe_path, FuelPeHeaderSummary *out_pe) {
    if (!exe_path || !*exe_path || !out_pe) {
        return false;
    }
    memset(out_pe, 0, sizeof(*out_pe));

    FILE *fp = fopen(exe_path, "rb");
    if (!fp) {
        return false;
    }
    uint8_t hdr_buf[2048];
    size_t nread = fread(hdr_buf, 1u, sizeof(hdr_buf), fp);
    fclose(fp);

    if (nread < 0x100u || hdr_buf[0] != 'M' || hdr_buf[1] != 'Z') {
        return false;
    }
    uint32_t pe_off = read_le32_pe(hdr_buf + 0x3Cu);
    if ((size_t)pe_off + 24u + 112u > nread
        || memcmp(hdr_buf + pe_off, "PE\0\0", 4u) != 0) {
        return false;
    }

    uint16_t machine = read_le16_pe(hdr_buf + pe_off + 4u);
    uint16_t num_sec = read_le16_pe(hdr_buf + pe_off + 6u);
    uint16_t opt_size = read_le16_pe(hdr_buf + pe_off + 20u);
    size_t opt_off = (size_t)pe_off + 24u;
    uint16_t opt_magic = read_le16_pe(hdr_buf + opt_off);
    if (opt_magic != 0x010Bu || opt_off + opt_size > nread) {
        return false;
    }

    out_pe->is_pe32 = true;
    out_pe->machine = machine;
    out_pe->is_x86 = (machine == 0x014Cu);
    out_pe->entry_rva = read_le32_pe(hdr_buf + opt_off + 16u);
    out_pe->image_base = read_le32_pe(hdr_buf + opt_off + 28u);
    out_pe->entry_va = out_pe->image_base + out_pe->entry_rva;
    out_pe->import_dir_rva = read_le32_pe(hdr_buf + opt_off + 104u);

    size_t sec_off = opt_off + (size_t)opt_size;
    uint32_t capped = num_sec < 8u ? (uint32_t)num_sec : 8u;
    for (uint32_t i = 0u; i < capped; ++i) {
        size_t so = sec_off + (size_t)i * 40u;
        if (so + 40u > nread) {
            break;
        }
        FuelPeSectionInfo *sec = &out_pe->sections[out_pe->section_count++];
        memcpy(sec->name, hdr_buf + so, 8u);
        sec->name[8] = '\0';
        sec->virtual_size = read_le32_pe(hdr_buf + so + 8u);
        sec->virtual_address = read_le32_pe(hdr_buf + so + 12u);
        sec->raw_size = read_le32_pe(hdr_buf + so + 16u);
        sec->raw_offset = read_le32_pe(hdr_buf + so + 20u);
        sec->characteristics = read_le32_pe(hdr_buf + so + 36u);
    }

    out_pe->valid = out_pe->is_pe32 && out_pe->is_x86 && out_pe->section_count > 0u;
    return out_pe->valid;
}

void fuel_recomp_bridge_init(
    FuelRecompRuntimeBridge *bridge,
    FuelAndroidRuntime *android_rt,
    const char *offline_profile
) {
    if (!bridge) {
        return;
    }
    memset(bridge, 0, sizeof(*bridge));
    bridge->android_rt = android_rt;
    (void)fuel_dsound_create8(&bridge->dsound);
    (void)fuel_xlive_init(&bridge->xlive, offline_profile ? offline_profile : "FuelPlayer");
}

bool fuel_recomp_dispatch_iat(
    FuelRecompRuntimeBridge *bridge,
    uint32_t iat_va
) {
    if (!bridge) {
        return false;
    }
    const FuelRecompIatBinding *b = fuel_recomp_find_iat_by_va(iat_va);
    if (!b) {
        return false;
    }

    if (strcmp(b->dll_name, "d3d9.dll") == 0) {
        bridge->d3d9_created = true;
        bridge->calls_d3d9++;
        return true;
    }
    if (strcmp(b->dll_name, "DINPUT8.dll") == 0) {
        if (bridge->android_rt) {
            (void)fuel_dinput8_create(&bridge->android_rt->dinput);
        }
        bridge->calls_input++;
        return true;
    }
    if (strcmp(b->dll_name, "XINPUT1_3.dll") == 0) {
        if (bridge->android_rt && strcmp(b->symbol_name, "XInputGetState") == 0) {
            FuelInputState dummy;
            (void)fuel_xinput_get_state(&bridge->android_rt->xinput, 0u, &dummy);
        } else if (bridge->android_rt) {
            (void)fuel_xinput_set_state(&bridge->android_rt->xinput, 0u, 0u, 0u);
        }
        bridge->calls_input++;
        return true;
    }
    if (strcmp(b->dll_name, "WINMM.dll") == 0) {
        (void)fuel_monotonic_ms();
        bridge->calls_winmm++;
        return true;
    }
    if (strcmp(b->dll_name, "DSOUND.dll") == 0) {
        if (!bridge->android_rt || bridge->android_rt->config.audio_enabled) {
            (void)fuel_dsound_set_coop_level(&bridge->dsound, 2u);
        }
        bridge->calls_audio++;
        return true;
    }
    if (strcmp(b->dll_name, "binkw32.dll") == 0) {
        if (strcmp(b->symbol_name, "_BinkOpen@8") == 0) {
            (void)fuel_bink_open(&bridge->bink, "VIDEOS/YellowStone.bik");
        } else {
            fuel_bink_close(&bridge->bink);
        }
        bridge->calls_bink++;
        return true;
    }
    if (strcmp(b->dll_name, "xlive.dll") == 0) {
        bridge->calls_xlive++;
        return bridge->xlive.initialized;
    }
    return false;
}

size_t fuel_recomp_step_lifted_loop(
    FuelRecompRuntimeBridge *bridge,
    double frame_dt
) {
    if (!bridge || !bridge->android_rt) {
        return 0u;
    }
    (void)fuel_recomp_dispatch_iat(bridge, 0x008e93d0u); /* timeGetTime */
    (void)fuel_recomp_dispatch_iat(bridge, 0x008e9440u); /* XInputGetState */
    size_t drawn = fuel_android_tick_frame(bridge->android_rt, frame_dt, NULL, 0u);
    bridge->lifted_ticks++;
    return drawn;
}
