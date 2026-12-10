#include "fuel_recomp.h"

#include <stdio.h>
#include <string.h>

static int g_rl_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_rl_failures++;                                                  \
        }                                                                      \
    } while (0)

static void test_iat_dispatch_and_synthetic_pe(void) {
    FuelAndroidRuntime rt;
    CHECK(fuel_android_init(&rt, ".", 0.0f), "init android runtime");
    fuel_android_on_window_created(&rt, 1280u, 720u, FUEL_GFX_BACKEND_HEADLESS);
    fuel_android_on_resume(&rt);

    FuelRecompRuntimeBridge br;
    fuel_recomp_bridge_init(&br, &rt, "RecompDriver");

    /* Dispatch lifted Win32 IAT sequence: Direct3DCreate9 -> DINPUT8 -> DSOUND -> XLive -> Bink */
    CHECK(fuel_recomp_dispatch_iat(&br, 0x008e948cu), "dispatch Direct3DCreate9");
    CHECK(fuel_recomp_dispatch_iat(&br, 0x008e9050u), "dispatch DirectInput8Create");
    CHECK(fuel_recomp_dispatch_iat(&br, 0x008e9058u), "dispatch DirectSoundCreate8");
    CHECK(fuel_recomp_dispatch_iat(&br, 0x008e94dcu), "dispatch XLiveInitialize");
    CHECK(fuel_recomp_dispatch_iat(&br, 0x008e9448u), "dispatch BinkOpen");
    CHECK(fuel_recomp_dispatch_iat(&br, 0x008e9454u), "dispatch BinkClose");
    CHECK(br.d3d9_created && br.calls_d3d9 == 1u && br.calls_audio == 1u && br.calls_bink == 2u,
        "bridge tracked dispatched subsystem calls");

    fuel_android_apply_gamepad_axes(&rt.xinput, 0u, 0.0f, 0.9f, 0.0f);
    size_t drawn = 0u;
    for (int f = 0; f < 10; ++f) {
        drawn = fuel_recomp_step_lifted_loop(&br, 1.0 / 60.0);
    }
    CHECK(drawn > 10u && br.lifted_ticks == 10u && rt.vehicle_sim.speed_mps > 0.1,
        "lifted loop stepped WINMM/XInput/60Hz vehicle & render");

    CHECK(!fuel_recomp_dispatch_iat(&br, 0xDEADBEEFu), "unknown IAT VA rejected safely");
    fuel_bink_close(&br.bink);
    fuel_dsound_release(&br.dsound);
    fuel_xlive_uninit(&br.xlive);
    fuel_android_shutdown(&rt);
}

static void test_real_fuel_exe_pe32(const char *asset_root) {
    char exe_path[1024];
    if (!fuel_resolve_asset_path(asset_root, "FUEL.exe", exe_path, sizeof(exe_path))) {
        printf("[INFO] FUEL.exe not present in '%s'; skipping real PE32 inspection (CI safe).\n", asset_root);
        return;
    }

    FuelPeHeaderSummary pe;
    CHECK(fuel_pe_inspect_exe(exe_path, &pe), "parse real FUEL.exe PE32 read-only");
    CHECK(pe.valid && pe.is_pe32 && pe.is_x86, "verified PE32 i386 executable");
    CHECK(pe.image_base == 0x00400000u && pe.entry_rva == 0x004b476au && pe.entry_va == 0x008b476au,
        "verified FUEL.exe ImageBase=0x00400000 & EntryVA=0x008b476a");
    CHECK(pe.section_count == 5u && strcmp(pe.sections[0].name, ".text") == 0,
        "verified 5 sections with .text first");
    printf("Verified real FUEL.exe PE32: EntryVA=0x%08x .textVA=0x%08x (sections=%u)\n",
        pe.entry_va, pe.image_base + pe.sections[0].virtual_address, pe.section_count);
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1 && argv[1][0] != '-') ? argv[1] : ".";
    test_iat_dispatch_and_synthetic_pe();
    test_real_fuel_exe_pe32(asset_root);

    if (g_rl_failures > 0) {
        fprintf(stderr, "FAILED %d Phase 7 Step 7A recomp lift assertions\n", g_rl_failures);
        return 1;
    }
    printf("ALL Phase 7 Step 7A PE32 recompilation & IAT dispatch tests PASSED!\n");
    return 0;
}
