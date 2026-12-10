#include "fuel_menu.h"

#include <stdio.h>
#include <string.h>

static void safe_copy_str(char *dst, size_t cap, const char *src) {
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

bool fuel_bink_open(FuelBinkTrack *track, const char *path) {
    if (!track || !path || !*path) {
        return false;
    }
    memset(track, 0, sizeof(*track));
    safe_copy_str(track->path, sizeof(track->path), path);

    /* Read header if file exists to confirm non-zero Bink stream metadata, else stub cleanly. */
    FILE *fp = fopen(path, "rb");
    if (fp) {
        uint8_t hdr[28];
        if (fread(hdr, 1u, sizeof(hdr), fp) == sizeof(hdr)
            && hdr[0] == 'B' && hdr[1] == 'I' && hdr[2] == 'K') {
            uint32_t frames = (uint32_t)hdr[8] | ((uint32_t)hdr[9] << 8)
                | ((uint32_t)hdr[10] << 16) | ((uint32_t)hdr[11] << 24);
            uint32_t w = (uint32_t)hdr[20] | ((uint32_t)hdr[21] << 8)
                | ((uint32_t)hdr[22] << 16) | ((uint32_t)hdr[23] << 24);
            uint32_t h = (uint32_t)hdr[24] | ((uint32_t)hdr[25] << 8)
                | ((uint32_t)hdr[26] << 16) | ((uint32_t)hdr[27] << 24);
            track->frame_count = frames > 0u ? frames : 1u;
            track->width = (w > 0u && w <= 4096u) ? w : FUEL_VIRTUAL_UI_WIDTH;
            track->height = (h > 0u && h <= 4096u) ? h : FUEL_VIRTUAL_UI_HEIGHT;
        }
        fclose(fp);
    }

    if (track->frame_count == 0u) {
        track->frame_count = 1u;
    }
    if (track->width == 0u || track->height == 0u) {
        track->width = FUEL_VIRTUAL_UI_WIDTH;
        track->height = FUEL_VIRTUAL_UI_HEIGHT;
    }
    track->frame_num = 1u;
    track->volume = 32768;
    track->paused = false;
    track->is_open = true;
    return true;
}

const char *fuel_bink_get_error(void) {
    return "";
}

void fuel_bink_set_volume(FuelBinkTrack *track, int32_t volume) {
    if (!track) {
        return;
    }
    track->volume = volume;
}

void fuel_bink_pause(FuelBinkTrack *track, bool pause) {
    if (!track) {
        return;
    }
    track->paused = pause;
}

bool fuel_bink_wait(const FuelBinkTrack *track) {
    (void)track;
    return false;
}

bool fuel_bink_should_skip(const FuelBinkTrack *track) {
    (void)track;
    return false;
}

bool fuel_bink_do_frame(FuelBinkTrack *track) {
    return track != NULL && track->is_open;
}

void fuel_bink_next_frame(FuelBinkTrack *track) {
    if (!track || !track->is_open || track->paused) {
        return;
    }
    if (track->frame_num < track->frame_count) {
        track->frame_num++;
    }
}

bool fuel_bink_copy_to_buffer_rect(
    const FuelBinkTrack *track,
    uint8_t *dst_rgba,
    uint32_t dst_w,
    uint32_t dst_h
) {
    if (!track || !track->is_open || !dst_rgba || dst_w == 0u || dst_h == 0u) {
        return false;
    }
    /* No-op transparent clear for skipped intro/FMV stub so menu layer shows cleanly. */
    memset(dst_rgba, 0, (size_t)dst_w * (size_t)dst_h * 4u);
    return true;
}

void fuel_bink_close(FuelBinkTrack *track) {
    if (!track) {
        return;
    }
    memset(track, 0, sizeof(*track));
}

bool fuel_dsound_create8(FuelDSoundDevice *dev) {
    if (!dev) {
        return false;
    }
    memset(dev, 0, sizeof(*dev));
    dev->initialized = true;
    return true;
}

bool fuel_dsound_set_coop_level(FuelDSoundDevice *dev, uint32_t level) {
    if (!dev || !dev->initialized) {
        return false;
    }
    dev->coop_level = level;
    return true;
}

bool fuel_dsound_create_buffer(FuelDSoundDevice *dev) {
    if (!dev || !dev->initialized) {
        return false;
    }
    dev->active_buffers++;
    return true;
}

void fuel_dsound_release(FuelDSoundDevice *dev) {
    if (!dev) {
        return;
    }
    memset(dev, 0, sizeof(*dev));
}

bool fuel_xlive_init(FuelXLiveState *xlive, const char *offline_profile) {
    if (!xlive) {
        return false;
    }
    memset(xlive, 0, sizeof(*xlive));
    xlive->initialized = true;
    xlive->signed_in = true;
    safe_copy_str(
        xlive->user_name,
        sizeof(xlive->user_name),
        (offline_profile && *offline_profile) ? offline_profile : "OfflinePlayer"
    );
    return true;
}

uint32_t fuel_xlive_get_signin_state(const FuelXLiveState *xlive, uint32_t user_idx) {
    if (!xlive || !xlive->initialized || !xlive->signed_in || user_idx != 0u) {
        return 0u;
    }
    return 1u; /* eXUserSigninState_SignedInLocally */
}

bool fuel_xlive_get_user_name(const FuelXLiveState *xlive, char *out_buf, size_t out_cap) {
    if (!xlive || !xlive->initialized || !out_buf || out_cap == 0u) {
        return false;
    }
    safe_copy_str(out_buf, out_cap, xlive->user_name);
    return true;
}

void fuel_xlive_uninit(FuelXLiveState *xlive) {
    if (!xlive) {
        return;
    }
    memset(xlive, 0, sizeof(*xlive));
}
