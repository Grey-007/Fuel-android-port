#ifndef FUEL_CORE_H
#define FUEL_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FUEL_SECTOR_SIZE 2048u
#define FUEL_VIRTUAL_UI_WIDTH 1280u
#define FUEL_VIRTUAL_UI_HEIGHT 720u

typedef struct FuelBlockRecord {
    uint32_t object_count;
    uint32_t aligned_size;
    uint32_t raw_size;
    uint32_t extra_size;
    uint32_t first_obj_crc;
    uint32_t reserved;
    uint64_t file_offset;
} FuelBlockRecord;

typedef struct FuelDpcHeader {
    char banner[64];
    char build_path[128];
    uint32_t version;
    uint32_t block_count;
    uint32_t total_blocks_aligned;
    uint32_t declared_file_size;
    uint32_t consts[3];
    FuelBlockRecord *blocks;
} FuelDpcHeader;

typedef struct FuelObjectHeader {
    uint32_t data_size;
    uint32_t link_size;
    uint32_t decomp_size;
    uint32_t comp_size;
    uint32_t class_crc;
    uint32_t object_crc;
} FuelObjectHeader;

typedef struct FuelUiViewport {
    uint32_t screen_w;
    uint32_t screen_h;
    float scale;
    float offset_x;
    float offset_y;
    float scaled_w;
    float scaled_h;
} FuelUiViewport;

typedef enum FuelShimStage {
    FUEL_STAGE_ENTRYPOINT = 0,
    FUEL_STAGE_MENU = 1,
    FUEL_STAGE_GAMEPLAY = 2
} FuelShimStage;

typedef struct FuelShimEntry {
    const char *dll_name;
    const char *symbol_name;
    FuelShimStage stage;
    bool implemented;
} FuelShimEntry;

/* Read-only .DPC Sector 0 parser & cleanup */
bool fuel_dpc_open_header(const char *path, FuelDpcHeader *out_hdr);
void fuel_dpc_free_header(FuelDpcHeader *hdr);

/* Asobo Adaptive 30-Bit LZSS decompression (bitstream after 8-byte subheader) */
bool fuel_lzss_decompress_stream(
    const uint8_t *stream,
    size_t stream_len,
    uint8_t *out_buf,
    size_t decomp_size
);

/* Decompress payload starting at 8-byte [decomp_size, comp_size] subheader */
bool fuel_lzss_decompress_payload(
    const uint8_t *payload,
    size_t payload_len,
    uint8_t **out_buf,
    size_t *out_size
);

/* Verify all LZSS-compressed objects in Block 0 of a .DPC archive read-only */
bool fuel_dpc_verify_block0_lzss(
    const char *path,
    uint32_t *out_ok_count,
    uint32_t *out_total_comp
);

/* Portable UI virtual canvas (1280x720) -> arbitrary target screen viewport */
FuelUiViewport fuel_compute_ui_viewport(uint32_t screen_w, uint32_t screen_h);

/* Milestone 4A entrypoint shim registry & portable game-path resolver */
bool fuel_entrypoint_init(const char *asset_root);
bool fuel_resolve_asset_path(
    const char *asset_root,
    const char *win_rel_path,
    char *out_path,
    size_t out_cap
);
const FuelShimEntry *fuel_get_entrypoint_shims(size_t *out_count);
uint64_t fuel_monotonic_ms(void);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_CORE_H */
