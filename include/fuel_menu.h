#ifndef FUEL_MENU_H
#define FUEL_MENU_H

#include "fuel_core.h"
#include "fuel_gfx.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FuelDpcObject {
    FuelObjectHeader header;
    uint8_t *link_data;
    size_t link_size;
    uint8_t *payload;
    size_t payload_size;
} FuelDpcObject;

typedef struct FuelDpcBlockObjects {
    FuelDpcObject *items;
    size_t count;
} FuelDpcBlockObjects;

typedef struct FuelShaderModule {
    char path[512];
    size_t total_lines;
    size_t include_count;
    bool uses_tex2d;
    bool uses_half_precision;
    bool uses_inline_asm;
    char entrypoints[16][48];
    size_t entrypoint_count;
} FuelShaderModule;

typedef enum FuelMenuItemKind {
    FUEL_MENU_ITEM_FILL_RECT = 0,
    FUEL_MENU_ITEM_IMAGE = 1,
    FUEL_MENU_ITEM_LABEL_TT = 2,
    FUEL_MENU_ITEM_LABEL_DYN = 3,
    FUEL_MENU_ITEM_OTHER = 4
} FuelMenuItemKind;

typedef struct FuelMenuItem {
    FuelMenuItemKind kind;
    char item_id[64];
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    uint32_t argb;
    char extra_ref[64];
} FuelMenuItem;

typedef struct FuelMenuPage {
    char page_name[64];
    char start_item[64];
    FuelMenuItem *items;
    size_t item_count;
} FuelMenuPage;

bool fuel_dpc_load_block0_objects(const char *path, FuelDpcBlockObjects *out_objs);
void fuel_dpc_free_block_objects(FuelDpcBlockObjects *objs);
const FuelDpcObject *fuel_dpc_find_object(
    const FuelDpcBlockObjects *objs,
    uint32_t class_crc,
    uint32_t object_crc
);

bool fuel_shader_load_hlsl(
    const char *shader_dir,
    const char *entry_file,
    FuelShaderModule *out_mod
);

bool fuel_menu_parse_tsc(const char *path, FuelMenuPage *out_page);
void fuel_menu_free_page(FuelMenuPage *page);

void fuel_menu_map_rect_to_screen(
    const FuelUiViewport *vp,
    int32_t vx,
    int32_t vy,
    int32_t vw,
    int32_t vh,
    int32_t *ox,
    int32_t *oy,
    int32_t *ow,
    int32_t *oh
);

size_t fuel_menu_render_page(
    FuelGfxContext *ctx,
    const FuelMenuPage *page,
    const FuelDpcBlockObjects *lmenu_objs
);

/* Milestone 4B minimal shims: binkw32, DSOUND, xlive */
typedef struct FuelBinkTrack {
    char path[512];
    uint32_t width;
    uint32_t height;
    uint32_t frame_num;
    uint32_t frame_count;
    int32_t volume;
    bool paused;
    bool is_open;
} FuelBinkTrack;

typedef struct FuelDSoundDevice {
    bool initialized;
    uint32_t coop_level;
    uint32_t active_buffers;
} FuelDSoundDevice;

typedef struct FuelXLiveState {
    bool initialized;
    bool signed_in;
    char user_name[64];
} FuelXLiveState;

bool fuel_bink_open(FuelBinkTrack *track, const char *path);
const char *fuel_bink_get_error(void);
void fuel_bink_set_volume(FuelBinkTrack *track, int32_t volume);
void fuel_bink_pause(FuelBinkTrack *track, bool pause);
bool fuel_bink_wait(const FuelBinkTrack *track);
bool fuel_bink_should_skip(const FuelBinkTrack *track);
bool fuel_bink_do_frame(FuelBinkTrack *track);
void fuel_bink_next_frame(FuelBinkTrack *track);
bool fuel_bink_copy_to_buffer_rect(
    const FuelBinkTrack *track,
    uint8_t *dst_rgba,
    uint32_t dst_w,
    uint32_t dst_h
);
void fuel_bink_close(FuelBinkTrack *track);

bool fuel_dsound_create8(FuelDSoundDevice *dev);
bool fuel_dsound_set_coop_level(FuelDSoundDevice *dev, uint32_t level);
bool fuel_dsound_create_buffer(FuelDSoundDevice *dev);
void fuel_dsound_release(FuelDSoundDevice *dev);

bool fuel_xlive_init(FuelXLiveState *xlive, const char *offline_profile);
uint32_t fuel_xlive_get_signin_state(const FuelXLiveState *xlive, uint32_t user_idx);
bool fuel_xlive_get_user_name(const FuelXLiveState *xlive, char *out_buf, size_t out_cap);
void fuel_xlive_uninit(FuelXLiveState *xlive);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_MENU_H */
