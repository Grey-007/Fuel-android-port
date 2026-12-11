#ifndef FUEL_VK_LIVE_H
#define FUEL_VK_LIVE_H

#include "fuel_gameplay.h"
#include "fuel_spirv.h"
#include "fuel_vk_mesh.h"
#include "fuel_vk_swapchain.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FUEL_VK_LIVE_MAX_VERTS 8192u
#define FUEL_VK_LIVE_MAX_INDICES 12288u

typedef struct FuelVkLiveScene {
    bool initialized;
    bool owns_render_pass;
    uint64_t render_pass;
    uint64_t vert_mod;
    uint64_t frag_mod;
    uint64_t dsl;
    uint64_t pipe_layout;
    uint64_t pipeline;
    uint64_t desc_pool;
    uint64_t desc_set;
    uint64_t lmenu_desc_set;
    FuelVkTexResource white_tex;
    FuelVkTexResource lmenu_tex;
    bool has_lmenu_tex;
    uint64_t vbuf;
    uint64_t vmem;
    uint64_t ibuf;
    uint64_t imem;
    void *mapped_v;
    void *mapped_i;
    uint32_t active_index_count;
    uint32_t solid_icount;
    uint32_t tex_icount;
    FuelDecodedMeshChunk bike_mesh;
    bool has_bike_mesh;
    FuelMenuPage menu_page;
    bool has_menu_page;

    /* CPU scratch staging copied directly into mapped GPU buffers each frame */
    FuelVkMenuVertex staging_verts[FUEL_VK_LIVE_MAX_VERTS];
    uint16_t staging_indices[FUEL_VK_LIVE_MAX_INDICES];
    size_t staging_vcount;
    size_t staging_icount;
} FuelVkLiveScene;

typedef struct FuelTouchRectNdc {
    int32_t x, y, w, h;
} FuelTouchRectNdc;

bool fuel_vk_live_scene_init(FuelVkLiveScene *sc, FuelVkRenderer *vk);
void fuel_vk_live_scene_destroy(FuelVkLiveScene *sc, FuelVkRenderer *vk);
void fuel_vk_live_try_load_bike_mesh(FuelVkLiveScene *sc, const char *asset_root);
void fuel_vk_live_try_load_assets(FuelVkLiveScene *sc, FuelVkRenderer *vk, const char *asset_root);

size_t fuel_vk_live_build_geometry(
    FuelVkLiveScene *sc,
    uint32_t screen_w,
    uint32_t screen_h,
    const FuelVehicleSimState *sim,
    const FuelInputState *input,
    bool show_touch_overlay,
    const FuelTouchRectNdc *steer_rect,
    const FuelTouchRectNdc *throttle_rect,
    const FuelTouchRectNdc *brake_rect,
    const FuelTouchRectNdc *handbrake_rect
);

bool fuel_vk_live_render_frame(
    FuelVkLiveScene *sc,
    FuelVkRenderer *vk
);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_VK_LIVE_H */
