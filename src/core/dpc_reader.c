#include "fuel_core.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

static uint32_t read_u32_be(const uint8_t *p) {
    return ((uint32_t)p[0] << 24)
        | ((uint32_t)p[1] << 16)
        | ((uint32_t)p[2] << 8)
        | (uint32_t)p[3];
}

bool fuel_dpc_open_header(const char *path, FuelDpcHeader *out_hdr) {
    if (!path || !out_hdr) {
        return false;
    }
    memset(out_hdr, 0, sizeof(*out_hdr));

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    long file_len_long = ftell(fp);
    if (file_len_long < (long)FUEL_SECTOR_SIZE) {
        fclose(fp);
        return false;
    }
    uint64_t file_size = (uint64_t)file_len_long;
    rewind(fp);

    uint8_t sec0[FUEL_SECTOR_SIZE];
    if (fread(sec0, 1, sizeof(sec0), fp) != sizeof(sec0)) {
        fclose(fp);
        return false;
    }
    fclose(fp);

    uint32_t declared = read_u32_le(sec0 + 0x073C);
    if ((uint64_t)declared != file_size) {
        return false;
    }

    uint32_t n_blocks = read_u32_le(sec0 + 0x0104);
    if (n_blocks == 0 || (size_t)(0x0120 + n_blocks * 24u) > 0x0720u) {
        return false;
    }

    memcpy(out_hdr->banner, sec0, sizeof(out_hdr->banner) - 1);
    out_hdr->banner[sizeof(out_hdr->banner) - 1] = '\0';
    memcpy(out_hdr->build_path, sec0 + 0x0740, sizeof(out_hdr->build_path) - 1);
    out_hdr->build_path[sizeof(out_hdr->build_path) - 1] = '\0';

    out_hdr->version = read_u32_le(sec0 + 0x0100);
    out_hdr->block_count = n_blocks;
    out_hdr->total_blocks_aligned = read_u32_le(sec0 + 0x0110);
    out_hdr->declared_file_size = declared;
    out_hdr->consts[0] = read_u32_le(sec0 + 0x0114);
    out_hdr->consts[1] = read_u32_le(sec0 + 0x0118);
    out_hdr->consts[2] = read_u32_le(sec0 + 0x011C);

    out_hdr->blocks = calloc(n_blocks, sizeof(FuelBlockRecord));
    if (!out_hdr->blocks) {
        return false;
    }

    uint64_t cursor = FUEL_SECTOR_SIZE;
    for (uint32_t i = 0; i < n_blocks; ++i) {
        const uint8_t *rec = sec0 + 0x0120 + i * 24u;
        FuelBlockRecord *b = &out_hdr->blocks[i];
        b->object_count = read_u32_le(rec + 0);
        b->aligned_size = read_u32_le(rec + 4);
        b->raw_size = read_u32_le(rec + 8);
        b->extra_size = read_u32_le(rec + 12);
        b->first_obj_crc = read_u32_le(rec + 16);
        b->reserved = read_u32_le(rec + 20);
        b->file_offset = cursor;

        if (b->raw_size > b->aligned_size || cursor + b->aligned_size > file_size) {
            fuel_dpc_free_header(out_hdr);
            return false;
        }
        cursor += b->aligned_size;
    }

    return true;
}

void fuel_dpc_free_header(FuelDpcHeader *hdr) {
    if (!hdr) {
        return;
    }
    free(hdr->blocks);
    hdr->blocks = NULL;
    hdr->block_count = 0;
}

bool fuel_lzss_decompress_stream(
    const uint8_t *stream,
    size_t stream_len,
    uint8_t *out_buf,
    size_t decomp_size
) {
    if (!stream || !out_buf) {
        return false;
    }

    size_t pos = 0;
    size_t out_len = 0;

    while (out_len < decomp_size) {
        if (pos + 4 > stream_len) {
            return false;
        }
        uint32_t flags = read_u32_be(stream + pos);
        pos += 4;

        uint32_t len_shift = 6u - (flags & 3u);
        uint32_t dist_hi_mask = (1u << len_shift) - 1u;

        for (uint32_t bit = 0; bit < 30u && out_len < decomp_size; ++bit) {
            if ((flags >> (31u - bit)) & 1u) {
                if (pos + 2 > stream_len) {
                    return false;
                }
                uint8_t b0 = stream[pos];
                uint8_t b1 = stream[pos + 1];
                pos += 2;

                size_t length = (size_t)(b0 >> len_shift) + 3u;
                size_t dist = (((size_t)(b0 & dist_hi_mask) << 8) | (size_t)b1) + 1u;
                if (dist > out_len || out_len + length > decomp_size) {
                    return false;
                }
                for (size_t k = 0; k < length; ++k) {
                    out_buf[out_len] = out_buf[out_len - dist];
                    out_len++;
                }
            } else {
                if (pos >= stream_len) {
                    return false;
                }
                out_buf[out_len++] = stream[pos++];
            }
        }
    }

    return pos == stream_len;
}

bool fuel_lzss_decompress_payload(
    const uint8_t *payload,
    size_t payload_len,
    uint8_t **out_buf,
    size_t *out_size
) {
    if (!payload || payload_len < 8 || !out_buf || !out_size) {
        return false;
    }
    uint32_t dec_sz = read_u32_le(payload);
    uint32_t cmp_sz = read_u32_le(payload + 4);
    if ((size_t)cmp_sz != payload_len || dec_sz == 0) {
        return false;
    }

    uint8_t *dst = malloc(dec_sz);
    if (!dst) {
        return false;
    }

    if (!fuel_lzss_decompress_stream(payload + 8, payload_len - 8, dst, dec_sz)) {
        free(dst);
        return false;
    }

    *out_buf = dst;
    *out_size = dec_sz;
    return true;
}

bool fuel_dpc_verify_block0_lzss(
    const char *path,
    uint32_t *out_ok_count,
    uint32_t *out_total_comp
) {
    if (!path || !out_ok_count || !out_total_comp) {
        return false;
    }
    *out_ok_count = 0;
    *out_total_comp = 0;

    FuelDpcHeader hdr;
    if (!fuel_dpc_open_header(path, &hdr)) {
        return false;
    }

    uint32_t raw_size = hdr.blocks[0].raw_size;
    uint64_t blk_off = hdr.blocks[0].file_offset;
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
    if (fread(block0, 1, raw_size, fp) != raw_size) {
        free(block0);
        fclose(fp);
        return false;
    }
    fclose(fp);

    size_t pos = 0;
    while (pos + 24u <= raw_size) {
        FuelObjectHeader obj;
        obj.data_size = read_u32_le(block0 + pos + 0);
        obj.link_size = read_u32_le(block0 + pos + 4);
        obj.decomp_size = read_u32_le(block0 + pos + 8);
        obj.comp_size = read_u32_le(block0 + pos + 12);
        obj.class_crc = read_u32_le(block0 + pos + 16);
        obj.object_crc = read_u32_le(block0 + pos + 20);

        if (obj.data_size == 0 && obj.class_crc == 0 && obj.object_crc == 0) {
            break;
        }
        if (obj.link_size > obj.data_size || pos + 24u + obj.data_size > raw_size) {
            free(block0);
            return false;
        }

        if (obj.comp_size > 0) {
            (*out_total_comp)++;
            const uint8_t *payload = block0 + pos + 24u + obj.link_size;
            size_t payload_len = obj.data_size - obj.link_size;
            uint8_t *decoded = NULL;
            size_t decoded_len = 0;
            if (!fuel_lzss_decompress_payload(payload, payload_len, &decoded, &decoded_len)
                || decoded_len != obj.decomp_size) {
                free(decoded);
                free(block0);
                return false;
            }
            free(decoded);
            (*out_ok_count)++;
        }

        pos += 24u + obj.data_size;
    }

    free(block0);
    return true;
}
