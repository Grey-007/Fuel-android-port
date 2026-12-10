#include "fuel_core.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_viewport_scaling(void) {
    FuelUiViewport vp16_9 = fuel_compute_ui_viewport(1920, 1080);
    assert(fabsf(vp16_9.scale - 1.5f) < 1e-4f);
    assert(fabsf(vp16_9.offset_x) < 1e-4f);
    assert(fabsf(vp16_9.offset_y) < 1e-4f);

    /* Xiaomi Pad 6 primary benchmark display: 2880x1800 (16:10) */
    FuelUiViewport vp_pad6 = fuel_compute_ui_viewport(2880, 1800);
    assert(fabsf(vp_pad6.scale - 2.25f) < 1e-4f);
    assert(fabsf(vp_pad6.scaled_w - 2880.0f) < 1e-3f);
    assert(fabsf(vp_pad6.scaled_h - 1620.0f) < 1e-3f);
    assert(fabsf(vp_pad6.offset_y - 90.0f) < 1e-3f);

    /* 4:3 display fallback */
    FuelUiViewport vp4_3 = fuel_compute_ui_viewport(1024, 768);
    assert(fabsf(vp4_3.scale - 0.8f) < 1e-4f);
    assert(fabsf(vp4_3.scaled_h - 576.0f) < 1e-3f);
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
    assert(fuel_lzss_decompress_payload(payload, sizeof(payload), &out, &out_sz));
    assert(out_sz == 9);
    assert(memcmp(out, "ABCABCABC", 9) == 0);
    free(out);
}

static void test_path_traversal_rejection(void) {
    char out[512];
    assert(!fuel_resolve_asset_path(".", "..\\etc\\passwd", out, sizeof(out)));
    assert(!fuel_resolve_asset_path(".", "DATAS\\..\\FUEL.exe", out, sizeof(out)));
}

int main(int argc, char **argv) {
    test_viewport_scaling();
    test_lzss_synthetic_roundtrip_vector();
    test_path_traversal_rejection();

    if (argc > 1 && fuel_entrypoint_init(argv[1])) {
        char path[1024];
        assert(fuel_resolve_asset_path(argv[1], "datas\\lmenu.dpc", path, sizeof(path)));
        uint32_t ok = 0;
        uint32_t tot = 0;
        assert(fuel_dpc_verify_block0_lzss(path, &ok, &tot));
        assert(ok == 4 && tot == 4);
    }

    printf("All fuel_core unit tests passed.\n");
    return 0;
}
