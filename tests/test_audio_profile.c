#define _POSIX_C_SOURCE 200809L

#include "fuel_android.h"
#include "fuel_audio_profile.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int g_ap_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_ap_failures++;                                                  \
        }                                                                      \
    } while (0)

static void test_low_end_resource_budgets_and_profile(void) {
    /* Low-end 3 GB / 4 GB vs Xiaomi Pad 6 6/8 GB scaling */
    CHECK(fabsf(fuel_android_pick_auto_res_scale_for_ram(1920u, 1080u, 3072ULL) - 0.50f) < 1e-4f,
        "low-RAM 3 GB 1080p phone scales to 0.50x");
    CHECK(fabsf(fuel_android_pick_auto_res_scale_for_ram(2880u, 1800u, 8192ULL) - 0.75f) < 1e-4f,
        "8 GB tablet picks 0.75x at 2880x1800");
    CHECK(fabsf(fuel_android_pick_auto_res_scale_for_ram(1920u, 1080u, 6144ULL) - 1.0f) < 1e-4f,
        "6 GB 1080p device stays crisp 1.0x");
    CHECK(fuel_android_recommended_tex_cache_bytes(3072ULL) == 4u * 1024u * 1024u,
        "<=3 GB RAM caps texture cache at 4 MiB");
    CHECK(fuel_android_recommended_tex_cache_bytes(8192ULL) == 24u * 1024u * 1024u,
        "8 GB RAM allows 24 MiB texture cache");

    /* AAudio probe (live on Android ARM64; safe non-fatal return on Linux CI) */
    FuelAAudioProbe aa;
    bool aa_ok = fuel_aaudio_probe(false, &aa);
    if (aa.loader_found) {
        CHECK(aa_ok && aa.builder_created, "Android libaaudio.so stream builder verified");
        printf("Live Android AAudio Verified: sample_rate=%u ch=%u low_latency=%s\n",
            aa.sample_rate, aa.channels, aa.low_latency_supported ? "yes" : "no");
    } else {
        CHECK(!aa_ok, "non-Android CI skips AAudio safely");
    }

    /* Offline xLiveLess profile persistence */
    (void)mkdir("_output", 0755);
    FuelOfflineProfile wp;
    fuel_profile_defaults(&wp, "Pad6Driver");
    wp.fuel_points = 42000u;
    wp.unlocked_stars = 17u;
    wp.races_completed = 9u;
    CHECK(fuel_profile_save("_output", &wp), "save offline fuel_profile.cfg");

    FuelOfflineProfile rp;
    CHECK(fuel_profile_load("_output", &rp), "load offline fuel_profile.cfg");
    CHECK(strcmp(rp.profile_name, "Pad6Driver") == 0
        && rp.fuel_points == 42000u
        && rp.unlocked_stars == 17u
        && rp.races_completed == 9u,
        "offline profile roundtrip exact");
    (void)remove("_output/fuel_profile.cfg");
}

static void test_real_audio_and_bink(const char *asset_root) {
    if (!fuel_entrypoint_init(asset_root)) {
        printf("[INFO] PC assets not present in '%s'; skipping .sdx/.wav/.bik header tests.\n", asset_root);
        return;
    }

    char sdx_path[1024], wav_path[1024], bik_path[1024];
    if (fuel_resolve_asset_path(asset_root, "MUSIC\\DIALOG\\04.sdx", sdx_path, sizeof(sdx_path))) {
        FuelSdxBank bank;
        CHECK(fuel_sdx_open_bank(sdx_path, &bank), "open MUSIC/DIALOG/04.sdx");
        CHECK(bank.entry_count >= 1u && bank.entries[0].sample_rate == 22050u,
            "verified 04.sdx TOC & 22050 Hz rate");
        uint8_t *sample = NULL;
        size_t ssz = 0u;
        CHECK(fuel_sdx_read_entry_bounded(sdx_path, &bank, 0u, 512u * 1024u, &sample, &ssz) && ssz > 0u,
            "bounded read of 04.sdx sample 0");
        free(sample);
        fuel_sdx_free_bank(&bank);
    }

    if (fuel_resolve_asset_path(asset_root, "MUSIC\\freeride.wav", wav_path, sizeof(wav_path))) {
        FuelWavHeader wav;
        CHECK(fuel_wav_inspect_header(wav_path, &wav), "inspect MUSIC/freeride.wav RIFF header");
        CHECK(wav.sample_rate == 32000u && wav.channels == 2u && wav.bits_per_sample == 16u,
            "verified 32000 Hz stereo 16-bit PCM WAV");
    }

    if (fuel_resolve_asset_path(asset_root, "VIDEOS\\YellowStone.bik", bik_path, sizeof(bik_path))) {
        FuelBinkTrack bik;
        CHECK(fuel_bink_open_real(&bik, bik_path), "open VIDEOS/YellowStone.bik BIKi header");
        CHECK(bik.width == 1280u && bik.height == 720u && bik.frame_count > 10u,
            "verified 1280x720 Bink video metadata");
        fuel_bink_close(&bik);
    }
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1 && argv[1][0] != '-') ? argv[1] : ".";
    test_low_end_resource_budgets_and_profile();
    test_real_audio_and_bink(asset_root);

    if (g_ap_failures > 0) {
        fprintf(stderr, "FAILED %d Step 7B audio/profile/low-end assertions\n", g_ap_failures);
        return 1;
    }
    printf("ALL Phase 7 Step 7B AAudio / SDX / Bink / Profile / Low-End tests PASSED!\n");
    return 0;
}
