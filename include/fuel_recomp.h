#ifndef FUEL_RECOMP_H
#define FUEL_RECOMP_H

#include "fuel_ext.h"
#include "fuel_android.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FuelPeSectionInfo {
    char name[12];
    uint32_t virtual_address;
    uint32_t virtual_size;
    uint32_t raw_offset;
    uint32_t raw_size;
    uint32_t characteristics;
} FuelPeSectionInfo;

typedef struct FuelPeHeaderSummary {
    bool valid;
    bool is_pe32;
    bool is_x86;
    uint32_t machine;
    uint32_t image_base;
    uint32_t entry_rva;
    uint32_t entry_va;
    uint32_t import_dir_rva;
    uint32_t section_count;
    FuelPeSectionInfo sections[8];
} FuelPeHeaderSummary;

typedef struct FuelRecompIatBinding {
    uint32_t iat_va;
    const char *dll_name;
    const char *symbol_name;
    FuelShimStage stage;
} FuelRecompIatBinding;

typedef struct FuelRecompRuntimeBridge {
    FuelAndroidRuntime *android_rt;
    FuelDSoundDevice dsound;
    FuelBinkTrack bink;
    FuelXLiveState xlive;
    bool d3d9_created;
    uint64_t calls_d3d9;
    uint64_t calls_input;
    uint64_t calls_winmm;
    uint64_t calls_audio;
    uint64_t calls_bink;
    uint64_t calls_xlive;
    uint64_t lifted_ticks;
} FuelRecompRuntimeBridge;

/* Parse PE32 x86 headers & section table strictly read-only */
bool fuel_pe_inspect_exe(const char *exe_path, FuelPeHeaderSummary *out_pe);

/* Known FUEL.exe IAT VA dispatch table & execution bridge */
const FuelRecompIatBinding *fuel_recomp_find_iat_by_va(uint32_t iat_va);
const FuelRecompIatBinding *fuel_recomp_get_iat_bindings(size_t *out_count);

void fuel_recomp_bridge_init(
    FuelRecompRuntimeBridge *bridge,
    FuelAndroidRuntime *android_rt,
    const char *offline_profile
);

bool fuel_recomp_dispatch_iat(
    FuelRecompRuntimeBridge *bridge,
    uint32_t iat_va
);

size_t fuel_recomp_step_lifted_loop(
    FuelRecompRuntimeBridge *bridge,
    double frame_dt
);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_RECOMP_H */
