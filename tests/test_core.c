#include "fuel_core.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_core_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_core_failures++;                                                 \
        }                                                                      \
    } while (0)

static void test_viewport_scaling(void) {
    FuelUiViewport vp16_9 = fuel_compute_ui_viewport(1920, 1080);
    CHECK(fabsf(vp16_9.scale - 1.5f) < 1e-4f, "1920x1080 scale == 1.5");
    CHECK(fabsf(vp16_9.offset_x) < 1e-4f, "1920x1080 offset_x == 0");
    CHECK(fabsf(vp16_9.offset_y) < 1e-4f, "1920x1080 offset_y == 0");

    /* Xiaomi Pad 6 primary benchmark display: 2880x1800 (16:10) */
    FuelUiViewport vp_pad6 = fuel_compute_ui_viewport(2880, 1800);
    CHECK(fabsf(vp_pad6.scale - 2.25f) < 1e-4f, "2880x1800 scale == 2.25");
    CHECK(fabsf(vp_pad6.scaled_w - 2880.0f) < 1e-3f, "2880x1800 scaled_w == 2880");
    CHECK(fabsf(vp_pad6.scaled_h - 1620.0f) < 1e-3f, "2880x1800 scaled_h == 1620");
    CHECK(fabsf(vp_pad6.offset_y - 90.0f) < 1e-3f, "2880x1800 offset_y == 90");

    /* 4:3 display fallback */
    FuelUiViewport vp4_3 = fuel_compute_ui_viewport(1024, 768);
    CHECK(fabsf(vp4_3.scale - 0.8f) < 1e-4f, "1024x768 scale == 0.8");
    CHECK(fabsf(vp4_3.scaled_h - 576.0f) < 1e-3f, "1024x768 scaled_h == 576");
}

static void test_lzss_synthetic_roundtrip_vector(void) {
    /* Verify Asobo LZSS mode=3 (5-bit len, 11-bit dist): "ABCABCABC" */
    /* Flags: 3 literals (0,0,0), 1 match (1) -> 0x10000003 */
    /* Match length=6 ((3<<3)=0x18), dist=3 (b1=2) -> 0x18, 0x02 */
    const uint8_t payload[] = {
        0x09, 0x00, 0x00, 0x00, /* decomp_size = 9 */
        0x11, 0x00, 0x00, 0x00, /* comp_size = 17 */
        0x10, 0x00, 0x00, 0x03, /* flags: 0,0,0,1 (mode=3) */
        'A', 'B', 'C',
        0x18, 0x02
    };
    uint8_t *out = NULL;
    size_t out_sz = 0;
    CHECK(fuel_lzss_decompress_payload(payload, sizeof(payload), &out, &out_sz),
        "synthetic LZSS decompress succeeds");
    CHECK(out_sz == 9u && out != NULL && memcmp(out, "ABCABCABC", 9u) == 0,
        "synthetic LZSS output matches ABCABCABC");
    free(out);
}

static void test_path_traversal_rejection(void) {
    char out[512];
    CHECK(!fuel_resolve_asset_path(".", "..\\etc\\passwd", out, sizeof(out)),
        "reject leading parent traversal");
    CHECK(!fuel_resolve_asset_path(".", "DATAS\\..\\FUEL.exe", out, sizeof(out)),
        "reject mid-path parent traversal");
}

int main(int argc, char **argv) {
    const char *asset_root = ".";
    bool require_assets = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--require-assets") == 0) {
            require_assets = true;
        } else if (argv[i][0] != '-') {
            asset_root = argv[i];
        }
    }

    test_viewport_scaling();
    test_lzss_synthetic_roundtrip_vector();
    test_path_traversal_rejection();

    if (fuel_entrypoint_init(asset_root)) {
        char path[1024];
        CHECK(fuel_resolve_asset_path(asset_root, "datas\\lmenu.dpc", path, sizeof(path)),
            "resolve LMENU.DPC case-insensitively");
        uint32_t ok = 0;
        uint32_t tot = 0;
        CHECK(fuel_dpc_verify_block0_lzss(path, &ok, &tot), "verify LMENU.DPC Block 0 LZSS");
        CHECK(ok == 4u && tot == 4u, "LMENU.DPC Block 0 has 4/4 LZSS objects");
    } else if (require_assets) {
        CHECK(false, "required FUEL game assets missing from asset_root");
    } else {
        printf("[INFO] real game assets not present in '%s'; ran core unit checks only.\n", asset_root);
    }

    if (g_core_failures > 0) {
        fprintf(stderr, "FAILED %d fuel_core assertions\n", g_core_failures);
        return 1;
    }
    printf("All fuel_core unit tests passed.\n");
    return 0;
}
