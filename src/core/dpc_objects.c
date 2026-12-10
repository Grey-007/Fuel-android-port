#include "fuel_menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

bool fuel_dpc_load_block0_objects(const char *path, FuelDpcBlockObjects *out_objs) {
    if (!path || !out_objs) {
        return false;
    }
    memset(out_objs, 0, sizeof(*out_objs));

    FuelDpcHeader hdr;
    if (!fuel_dpc_open_header(path, &hdr)) {
        return false;
    }
    uint32_t raw_size = hdr.blocks[0].raw_size;
    uint64_t blk_off = hdr.blocks[0].file_offset;
    uint32_t est_count = hdr.blocks[0].object_count;
    fuel_dpc_free_header(&hdr);

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    if (fseek(fp, (long)blk_off, SEEK_SET) != 0) {
        fclose(fp);
        return false;
    }
    uint8_t *block0 = malloc(raw_size);
    if (!block0) {
        fclose(fp);
        return false;
    }
    if (fread(block0, 1u, raw_size, fp) != raw_size) {
        free(block0);
        fclose(fp);
        return false;
    }
    fclose(fp);

    size_t cap = est_count > 0u ? (size_t)est_count : 16u;
    out_objs->items = calloc(cap, sizeof(FuelDpcObject));
    if (!out_objs->items) {
        free(block0);
        return false;
    }

    size_t pos = 0;
    while (pos + 24u <= raw_size) {
        FuelObjectHeader obj_hdr;
        obj_hdr.data_size = read_le32(block0 + pos + 0u);
        obj_hdr.link_size = read_le32(block0 + pos + 4u);
        obj_hdr.decomp_size = read_le32(block0 + pos + 8u);
        obj_hdr.comp_size = read_le32(block0 + pos + 12u);
        obj_hdr.class_crc = read_le32(block0 + pos + 16u);
        obj_hdr.object_crc = read_le32(block0 + pos + 20u);

        if (obj_hdr.data_size == 0u && obj_hdr.class_crc == 0u && obj_hdr.object_crc == 0u) {
            break;
        }
        if (obj_hdr.link_size > obj_hdr.data_size || pos + 24u + obj_hdr.data_size > raw_size) {
            fuel_dpc_free_block_objects(out_objs);
            free(block0);
            return false;
        }

        if (out_objs->count == cap) {
            size_t new_cap = cap * 2u;
            FuelDpcObject *grown = realloc(out_objs->items, new_cap * sizeof(FuelDpcObject));
            if (!grown) {
                fuel_dpc_free_block_objects(out_objs);
                free(block0);
                return false;
            }
            out_objs->items = grown;
            cap = new_cap;
        }

        FuelDpcObject *dst = &out_objs->items[out_objs->count];
        memset(dst, 0, sizeof(*dst));
        dst->header = obj_hdr;

        if (obj_hdr.link_size > 0u) {
            dst->link_data = malloc(obj_hdr.link_size);
            if (!dst->link_data) {
                fuel_dpc_free_block_objects(out_objs);
                free(block0);
                return false;
            }
            memcpy(dst->link_data, block0 + pos + 24u, obj_hdr.link_size);
            dst->link_size = obj_hdr.link_size;
        }

        const uint8_t *raw_payload = block0 + pos + 24u + obj_hdr.link_size;
        size_t raw_payload_len = obj_hdr.data_size - obj_hdr.link_size;

        if (obj_hdr.comp_size > 0u) {
            if (!fuel_lzss_decompress_payload(
                    raw_payload, raw_payload_len, &dst->payload, &dst->payload_size)
                || dst->payload_size != obj_hdr.decomp_size) {
                out_objs->count++;
                fuel_dpc_free_block_objects(out_objs);
                free(block0);
                return false;
            }
        } else if (raw_payload_len > 0u) {
            dst->payload = malloc(raw_payload_len);
            if (!dst->payload) {
                out_objs->count++;
                fuel_dpc_free_block_objects(out_objs);
                free(block0);
                return false;
            }
            memcpy(dst->payload, raw_payload, raw_payload_len);
            dst->payload_size = raw_payload_len;
        }

        out_objs->count++;
        pos += 24u + obj_hdr.data_size;
    }

    free(block0);
    return true;
}

void fuel_dpc_free_block_objects(FuelDpcBlockObjects *objs) {
    if (!objs) {
        return;
    }
    if (objs->items) {
        for (size_t i = 0; i < objs->count; ++i) {
            free(objs->items[i].link_data);
            free(objs->items[i].payload);
        }
        free(objs->items);
    }
    memset(objs, 0, sizeof(*objs));
}

const FuelDpcObject *fuel_dpc_find_object(
    const FuelDpcBlockObjects *objs,
    uint32_t class_crc,
    uint32_t object_crc
) {
    if (!objs || !objs->items) {
        return NULL;
    }
    for (size_t i = 0; i < objs->count; ++i) {
        if (objs->items[i].header.class_crc == class_crc
            && (object_crc == 0u || objs->items[i].header.object_crc == object_crc)) {
            return &objs->items[i];
        }
    }
    return NULL;
}
