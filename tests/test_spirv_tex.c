#include "fuel_menu.h"
#include "fuel_spirv.h"

#include <stdio.h>
#include <string.h>

static int g_spv_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_spv_failures++;                                                  \
        }                                                                      \
    } while (0)

static void test_bounded_texture_cache(const char *asset_root) {
    /* Bounded 32 KiB cache holds exactly two 64x64 RGBA8 textures (16384 B each). */
    FuelTextureCache cache;
    fuel_tex_cache_init(&cache, 32768u);

    uint8_t bc1_blk[2048];
    memset(bc1_blk, 0xFFu, sizeof(bc1_blk));

    const uint8_t *p1 = NULL, *p2 = NULL, *p3 = NULL;
    size_t sz1 = 0u, sz2 = 0u, sz3 = 0u;
    CHECK(fuel_tex_cache_get_or_decode_bc1(&cache, 0x57b1f99eu, 1u, bc1_blk, sizeof(bc1_blk), 64u, 64u, &p1, &sz1),
        "decode & cache tex 1");
    CHECK(fuel_tex_cache_get_or_decode_bc1(&cache, 0x57b1f99eu, 1u, bc1_blk, sizeof(bc1_blk), 64u, 64u, &p1, &sz1),
        "cache hit tex 1");
    CHECK(cache.cache_hits == 1u && cache.cache_misses == 1u, "hit/miss counts exact");

    CHECK(fuel_tex_cache_get_or_decode_bc1(&cache, 0x57b1f99eu, 2u, bc1_blk, sizeof(bc1_blk), 64u, 64u, &p2, &sz2),
        "decode & cache tex 2");
    CHECK(fuel_tex_cache_get_or_decode_bc1(&cache, 0x57b1f99eu, 3u, bc1_blk, sizeof(bc1_blk), 64u, 64u, &p3, &sz3),
        "decode tex 3 triggers LRU eviction");
    CHECK(cache.evictions == 1u && cache.used_bytes <= 32768u, "LRU eviction kept budget bounded");

    /* Real LMENU.DPC texture decode through cache if assets present */
    if (fuel_entrypoint_init(asset_root)) {
        char lmenu_path[1024];
        CHECK(fuel_resolve_asset_path(asset_root, "DATAS\\LMENU.DPC", lmenu_path, sizeof(lmenu_path)),
            "resolve LMENU.DPC");
        FuelDpcBlockObjects objs;
        CHECK(fuel_dpc_load_block0_objects(lmenu_path, &objs), "load LMENU.DPC Block 0");
        const FuelDpcObject *tex = fuel_dpc_find_object(&objs, 0x57b1f99eu, 0x5531e9f1u);
        CHECK(tex != NULL, "find LMENU 0x5531e9f1 texture");
        if (tex) {
            const uint8_t *real_rgba = NULL;
            size_t real_sz = 0u;
            CHECK(fuel_tex_cache_get_or_decode_bc1(
                &cache, tex->header.class_crc, tex->header.object_crc,
                tex->payload, tex->payload_size, 64u, 64u, &real_rgba, &real_sz),
                "transcode real LMENU 64x64 BC1 into RGBA8 cache");
            CHECK(real_sz == 16384u, "real LMENU RGBA8 size 16384 B");
        }
        fuel_dpc_free_block_objects(&objs);
    }
    fuel_tex_cache_free(&cache);
}

static void test_spirv_and_live_adreno_pipeline(void) {
    size_t vw = 0u, fw = 0u;
    const uint32_t *vwords = fuel_spirv_get_2d_vert(&vw);
    const uint32_t *fwords = fuel_spirv_get_2d_frag(&fw);

    FuelSpirvCheck vchk, fchk;
    CHECK(fuel_spirv_validate_module(vwords, vw, &vchk), "validate 2D vert SPIR-V");
    CHECK(fuel_spirv_validate_module(fwords, fw, &fchk), "validate 2D frag SPIR-V");
    CHECK(vchk.adreno_v1_compat && fchk.adreno_v1_compat, "SPIR-V 1.0 compatible with Adreno Vulkan 1.1");

    FuelVkRenderer vk;
    (void)fuel_vk_renderer_init(&vk, NULL, 1280u, 720u, 60u);
    FuelVkPipelineReport rep;
    bool pipe_ok = fuel_vk_test_compile_2d_pipeline(&vk, &rep);

    if (vk.stats.has_device) {
        CHECK(rep.shaders_created, "real GPU compiled SPIR-V vert+frag VkShaderModules");
        CHECK(pipe_ok && rep.pipeline_created, "real GPU created VkGraphicsPipeline (Adreno driver accepted)");

        /* Real GPU RGBA8 staging + barrier + ImageView + Sampler upload */
        uint8_t rgba_4x4[64];
        memset(rgba_4x4, 0xCCu, sizeof(rgba_4x4));
        FuelVkTexResource gpu_tex;
        CHECK(fuel_vk_upload_rgba8_texture(&vk, rgba_4x4, 4u, 4u, &gpu_tex),
            "upload RGBA8 texture via VkBuffer staging + layout barriers");
        CHECK(gpu_tex.valid && gpu_tex.image != 0u && gpu_tex.image_view != 0u && gpu_tex.sampler != 0u,
            "GPU texture view & sampler valid");
        fuel_vk_destroy_texture(&vk, &gpu_tex);

        printf("Live Vulkan GPU Driver Verified ('%s'): SPIR-V shaders=%s pipeline=%s (vkResult=%d) & RGBA8 upload OK\n",
            vk.stats.device_name,
            rep.shaders_created ? "ok" : "fail",
            rep.pipeline_created ? "ok" : "fail",
            rep.last_vk_result);
    } else {
        CHECK(!pipe_ok && !rep.device_available, "CI/non-Vulkan pipeline check stayed safely non-fatal");
        printf("[INFO] No live Vulkan ICD (CI/QEMU); validated SPIR-V 1.0 binaries offline cleanly.\n");
    }

    fuel_vk_renderer_destroy(&vk);
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1 && argv[1][0] != '-') ? argv[1] : ".";
    test_bounded_texture_cache(asset_root);
    test_spirv_and_live_adreno_pipeline();

    if (g_spv_failures > 0) {
        fprintf(stderr, "FAILED %d Step 6B SPIR-V/tex assertions\n", g_spv_failures);
        return 1;
    }
    printf("ALL Phase 6 Step 6B SPIR-V/texture/GPU-pipeline tests PASSED!\n");
    return 0;
}
