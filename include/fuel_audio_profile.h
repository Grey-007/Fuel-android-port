#ifndef FUEL_AUDIO_PROFILE_H
#define FUEL_AUDIO_PROFILE_H

#include "fuel_menu.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FuelSdxEntry {
    uint32_t id_crc;
    uint32_t flags;
    uint32_t offset;
    uint32_t size;
    uint32_t sample_rate;
} FuelSdxEntry;

typedef struct FuelSdxBank {
    uint32_t magic;
    uint32_t entry_count;
    FuelSdxEntry *entries;
} FuelSdxBank;

typedef struct FuelWavHeader {
    uint32_t sample_rate;
    uint16_t channels;
    uint16_t bits_per_sample;
    uint32_t data_offset;
    uint32_t data_size;
} FuelWavHeader;

typedef struct FuelAAudioProbe {
    bool loader_found;
    bool builder_created;
    bool low_latency_supported;
    uint32_t sample_rate;
    uint32_t channels;
} FuelAAudioProbe;

typedef struct FuelOfflineProfile {
    char profile_name[64];
    uint32_t fuel_points;
    uint32_t unlocked_stars;
    uint32_t races_completed;
    char selected_vehicle[64];
    char last_hub[64];
} FuelOfflineProfile;

/* Read-only MUSIC/DIALOG .sdx TOC & bounded sample reader */
bool fuel_sdx_open_bank(const char *path, FuelSdxBank *out_bank);
bool fuel_sdx_read_entry_bounded(
    const char *path,
    const FuelSdxBank *bank,
    size_t idx,
    size_t max_bytes,
    uint8_t **out_buf,
    size_t *out_size
);
void fuel_sdx_free_bank(FuelSdxBank *bank);

/* Read-only RIFF/WAVE header parser */
bool fuel_wav_inspect_header(const char *path, FuelWavHeader *out_wav);

/* Real BIKi header parser for VIDEOS .bik files (read-only) */
bool fuel_bink_open_real(FuelBinkTrack *track, const char *path);

/* Header-free dlopen("libaaudio.so") probe & low-end power-aware configuration */
bool fuel_aaudio_probe(bool low_end_mode, FuelAAudioProbe *out_probe);

/* Offline xLiveLess profile state inside Android app storage */
void fuel_profile_defaults(FuelOfflineProfile *out_prof, const char *name);
bool fuel_profile_load(const char *config_dir, FuelOfflineProfile *out_prof);
bool fuel_profile_save(const char *config_dir, const FuelOfflineProfile *prof);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_AUDIO_PROFILE_H */
