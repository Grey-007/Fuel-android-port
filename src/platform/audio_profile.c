#if defined(__unix__) || defined(__APPLE__)
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <dlfcn.h>
#endif

#include "fuel_audio_profile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t read_le16_au(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_le32_au(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

static void safe_str_copy(char *dst, size_t cap, const char *src) {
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

bool fuel_sdx_open_bank(const char *path, FuelSdxBank *out_bank) {
    if (!path || !*path || !out_bank) {
        return false;
    }
    memset(out_bank, 0, sizeof(*out_bank));

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    uint8_t hdr[16];
    if (fread(hdr, 1u, sizeof(hdr), fp) != sizeof(hdr)) {
        fclose(fp);
        return false;
    }
    uint32_t magic = read_le32_au(hdr + 0u);
    uint32_t count = read_le32_au(hdr + 4u);
    if ((magic != 0x03EBu && magic != 0x03EAu) || count == 0u || count > 2048u) {
        fclose(fp);
        return false;
    }

    FuelSdxEntry *entries = calloc(count, sizeof(FuelSdxEntry));
    if (!entries) {
        fclose(fp);
        return false;
    }

    for (uint32_t i = 0u; i < count; ++i) {
        uint8_t rec[16];
        if (fread(rec, 1u, sizeof(rec), fp) != sizeof(rec)) {
            free(entries);
            fclose(fp);
            return false;
        }
        entries[i].id_crc = read_le32_au(rec + 0u);
        entries[i].flags = read_le32_au(rec + 4u);
        entries[i].offset = read_le32_au(rec + 8u);
        entries[i].size = read_le32_au(rec + 12u);
        entries[i].sample_rate = entries[i].flags & 0xFFFFu;
    }
    fclose(fp);

    out_bank->magic = magic;
    out_bank->entry_count = count;
    out_bank->entries = entries;
    return true;
}

bool fuel_sdx_read_entry_bounded(
    const char *path,
    const FuelSdxBank *bank,
    size_t idx,
    size_t max_bytes,
    uint8_t **out_buf,
    size_t *out_size
) {
    if (!path || !bank || !bank->entries || idx >= bank->entry_count
        || !out_buf || !out_size || max_bytes == 0u) {
        return false;
    }
    *out_buf = NULL;
    *out_size = 0u;

    const FuelSdxEntry *e = &bank->entries[idx];
    if (e->size == 0u || e->size > max_bytes) {
        return false;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    if (fseek(fp, (long)e->offset, SEEK_SET) != 0) {
        fclose(fp);
        return false;
    }
    uint8_t *buf = malloc(e->size);
    if (!buf || fread(buf, 1u, e->size, fp) != e->size) {
        free(buf);
        fclose(fp);
        return false;
    }
    fclose(fp);
    *out_buf = buf;
    *out_size = e->size;
    return true;
}

void fuel_sdx_free_bank(FuelSdxBank *bank) {
    if (!bank) {
        return;
    }
    free(bank->entries);
    memset(bank, 0, sizeof(*bank));
}

bool fuel_wav_inspect_header(const char *path, FuelWavHeader *out_wav) {
    if (!path || !*path || !out_wav) {
        return false;
    }
    memset(out_wav, 0, sizeof(*out_wav));

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    uint8_t buf[64];
    size_t n = fread(buf, 1u, sizeof(buf), fp);
    fclose(fp);

    if (n < 44u || memcmp(buf + 0u, "RIFF", 4u) != 0
        || memcmp(buf + 8u, "WAVE", 4u) != 0
        || memcmp(buf + 12u, "fmt ", 4u) != 0) {
        return false;
    }
    uint16_t audio_fmt = read_le16_au(buf + 20u);
    if (audio_fmt != 1u) {
        return false;
    }
    out_wav->channels = read_le16_au(buf + 22u);
    out_wav->sample_rate = read_le32_au(buf + 24u);
    out_wav->bits_per_sample = read_le16_au(buf + 34u);
    out_wav->data_offset = 44u;
    if (memcmp(buf + 36u, "data", 4u) == 0) {
        out_wav->data_size = read_le32_au(buf + 40u);
    }
    return out_wav->sample_rate > 0u && out_wav->channels > 0u;
}

bool fuel_bink_open_real(FuelBinkTrack *track, const char *path) {
    if (!track || !path || !*path) {
        return false;
    }
    if (!fuel_bink_open(track, path)) {
        return false;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return true; /* Graceful stub skip fallback remains active */
    }
    uint8_t hdr[36];
    if (fread(hdr, 1u, sizeof(hdr), fp) == sizeof(hdr)
        && memcmp(hdr, "BIKi", 4u) == 0) {
        uint32_t frames = read_le32_au(hdr + 8u);
        uint32_t w = read_le32_au(hdr + 20u);
        uint32_t h = read_le32_au(hdr + 24u);
        if (frames > 0u) track->frame_count = frames;
        if (w > 0u && w <= 4096u) track->width = w;
        if (h > 0u && h <= 4096u) track->height = h;
    }
    fclose(fp);
    return true;
}

bool fuel_aaudio_probe(bool low_end_mode, FuelAAudioProbe *out_probe) {
    if (!out_probe) {
        return false;
    }
    memset(out_probe, 0, sizeof(*out_probe));
    out_probe->sample_rate = low_end_mode ? 32000u : 44100u;
    out_probe->channels = 2u;

#if defined(__unix__) || defined(__APPLE__)
    void *lib = dlopen("libaaudio.so", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) {
        return false;
    }
    out_probe->loader_found = true;

    typedef int32_t (*PFN_CreateBuilder)(void **);
    typedef void (*PFN_SetI32)(void *, int32_t);
    typedef void (*PFN_DeleteBuilder)(void *);

    PFN_CreateBuilder pfn_cb = NULL;
    PFN_SetI32 pfn_rate = NULL;
    PFN_SetI32 pfn_ch = NULL;
    PFN_SetI32 pfn_fmt = NULL;
    PFN_SetI32 pfn_perf = NULL;
    PFN_DeleteBuilder pfn_del = NULL;

    *(void **)&pfn_cb = dlsym(lib, "AAudio_createStreamBuilder");
    *(void **)&pfn_rate = dlsym(lib, "AAudioStreamBuilder_setSampleRate");
    *(void **)&pfn_ch = dlsym(lib, "AAudioStreamBuilder_setChannelCount");
    *(void **)&pfn_fmt = dlsym(lib, "AAudioStreamBuilder_setFormat");
    *(void **)&pfn_perf = dlsym(lib, "AAudioStreamBuilder_setPerformanceMode");
    *(void **)&pfn_del = dlsym(lib, "AAudioStreamBuilder_delete");

    if (pfn_cb && pfn_del) {
        void *builder = NULL;
        if (pfn_cb(&builder) == 0 && builder != NULL) {
            out_probe->builder_created = true;
            if (pfn_rate) pfn_rate(builder, (int32_t)out_probe->sample_rate);
            if (pfn_ch) pfn_ch(builder, 2);
            if (pfn_fmt) pfn_fmt(builder, 1); /* AAUDIO_FORMAT_PCM_I16 */
            if (pfn_perf) {
                /* 11=POWER_SAVING on low-end vs 12=LOW_LATENCY */
                pfn_perf(builder, low_end_mode ? 11 : 12);
                out_probe->low_latency_supported = true;
            }
            pfn_del(builder);
        }
    }
    dlclose(lib);
    return out_probe->builder_created;
#else
    (void)low_end_mode;
    return false;
#endif
}

void fuel_profile_defaults(FuelOfflineProfile *out_prof, const char *name) {
    if (!out_prof) {
        return;
    }
    memset(out_prof, 0, sizeof(*out_prof));
    safe_str_copy(out_prof->profile_name, sizeof(out_prof->profile_name), name ? name : "FuelPlayer");
    out_prof->fuel_points = 0u;
    out_prof->unlocked_stars = 0u;
    out_prof->races_completed = 0u;
    safe_str_copy(out_prof->selected_vehicle, sizeof(out_prof->selected_vehicle), "MESH_ID_MUSCLE_ROAD_6");
    safe_str_copy(out_prof->last_hub, sizeof(out_prof->last_hub), "TSUNAMI_REEF");
}

bool fuel_profile_load(const char *config_dir, FuelOfflineProfile *out_prof) {
    if (!out_prof) {
        return false;
    }
    fuel_profile_defaults(out_prof, "FuelPlayer");
    if (!config_dir || !*config_dir) {
        return false;
    }
    char path[1024];
    int n = snprintf(path, sizeof(path), "%s/fuel_profile.cfg", config_dir);
    if (n <= 0 || (size_t)n >= sizeof(path)) {
        return false;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    char line[256];
    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        char key[64];
        char val[64];
        if (sscanf(line, "%63[^= \t]=%63s", key, val) == 2) {
            unsigned u = 0u;
            if (strcmp(key, "profile_name") == 0) {
                safe_str_copy(out_prof->profile_name, sizeof(out_prof->profile_name), val);
            } else if (strcmp(key, "fuel_points") == 0 && sscanf(val, "%u", &u) == 1) {
                out_prof->fuel_points = u;
            } else if (strcmp(key, "unlocked_stars") == 0 && sscanf(val, "%u", &u) == 1) {
                out_prof->unlocked_stars = u;
            } else if (strcmp(key, "races_completed") == 0 && sscanf(val, "%u", &u) == 1) {
                out_prof->races_completed = u;
            } else if (strcmp(key, "selected_vehicle") == 0) {
                safe_str_copy(out_prof->selected_vehicle, sizeof(out_prof->selected_vehicle), val);
            } else if (strcmp(key, "last_hub") == 0) {
                safe_str_copy(out_prof->last_hub, sizeof(out_prof->last_hub), val);
            }
        }
    }
    fclose(fp);
    return true;
}

bool fuel_profile_save(const char *config_dir, const FuelOfflineProfile *prof) {
    if (!config_dir || !*config_dir || !prof) {
        return false;
    }
    char path[1024];
    int n = snprintf(path, sizeof(path), "%s/fuel_profile.cfg", config_dir);
    if (n <= 0 || (size_t)n >= sizeof(path)) {
        return false;
    }
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        return false;
    }
    fprintf(fp,
        "profile_name=%s\n"
        "fuel_points=%u\n"
        "unlocked_stars=%u\n"
        "races_completed=%u\n"
        "selected_vehicle=%s\n"
        "last_hub=%s\n",
        prof->profile_name,
        prof->fuel_points,
        prof->unlocked_stars,
        prof->races_completed,
        prof->selected_vehicle,
        prof->last_hub);
    fclose(fp);
    return true;
}
