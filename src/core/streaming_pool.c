#include "fuel_gameplay.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t read_le32_sp(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

bool fuel_dpc_open_streaming_pool(const char *path, FuelStreamingPoolHeader *out_sp) {
    if (!path || !out_sp) {
        return false;
    }
    memset(out_sp, 0, sizeof(*out_sp));

    FuelDpcHeader hdr;
    if (!fuel_dpc_open_header(path, &hdr)) {
        return false;
    }
    uint64_t fsize = hdr.declared_file_size;
    uint64_t pool_off = (uint64_t)FUEL_SECTOR_SIZE + (uint64_t)hdr.total_blocks_aligned;
    fuel_dpc_free_header(&hdr);

    if (pool_off + 16u > fsize) {
        return false;
    }

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    if (fseek(fp, (long)pool_off, SEEK_SET) != 0) {
        fclose(fp);
        return false;
    }

    uint8_t sp_hdr[16];
    if (fread(sp_hdr, 1u, sizeof(sp_hdr), fp) != sizeof(sp_hdr)) {
        fclose(fp);
        return false;
    }
    fclose(fp);

    uint32_t chunk_sz = read_le32_sp(sp_hdr + 0u);
    uint32_t sect_sz = read_le32_sp(sp_hdr + 4u);
    uint32_t n_a = read_le32_sp(sp_hdr + 8u);
    uint32_t n_b = read_le32_sp(sp_hdr + 12u);

    if (sect_sz != FUEL_SECTOR_SIZE || chunk_sz == 0u || (chunk_sz % sect_sz) != 0u) {
        return false;
    }
    uint64_t lut_bytes = 16u + ((uint64_t)n_a + (uint64_t)n_b) * 4u;
    if (pool_off + lut_bytes > fsize) {
        return false;
    }

    uint64_t first_data_off = ((pool_off + lut_bytes) + (uint64_t)sect_sz - 1u) & ~((uint64_t)sect_sz - 1u);
    out_sp->file_size = fsize;
    out_sp->pool_offset = pool_off;
    out_sp->chunk_size = chunk_sz;
    out_sp->sector_size = sect_sz;
    out_sp->table_a_count = n_a;
    out_sp->table_b_count = n_b;
    out_sp->first_data_sector = (uint32_t)(first_data_off / (uint64_t)sect_sz);
    out_sp->max_sector = (uint32_t)(fsize / (uint64_t)sect_sz);
    return true;
}

void fuel_dpc_free_object(FuelDpcObject *obj) {
    if (!obj) {
        return;
    }
    free(obj->link_data);
    free(obj->payload);
    memset(obj, 0, sizeof(*obj));
}

bool fuel_dpc_read_pool_object(
    const char *path,
    uint32_t sector_idx,
    size_t max_bytes,
    FuelDpcObject *out_obj
) {
    if (!path || !out_obj || max_bytes == 0u) {
        return false;
    }
    memset(out_obj, 0, sizeof(*out_obj));

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    long fsize_l = ftell(fp);
    if (fsize_l < 0) {
        fclose(fp);
        return false;
    }
    uint64_t fsize = (uint64_t)fsize_l;
    uint64_t sec_off = (uint64_t)sector_idx * (uint64_t)FUEL_SECTOR_SIZE;
    if (sec_off + 24u > fsize) {
        fclose(fp);
        return false;
    }

    if (fseek(fp, (long)sec_off, SEEK_SET) != 0) {
        fclose(fp);
        return false;
    }
    uint8_t raw_hdr[24];
    if (fread(raw_hdr, 1u, sizeof(raw_hdr), fp) != sizeof(raw_hdr)) {
        fclose(fp);
        return false;
    }

    FuelObjectHeader hdr;
    hdr.data_size = read_le32_sp(raw_hdr + 0u);
    hdr.link_size = read_le32_sp(raw_hdr + 4u);
    hdr.decomp_size = read_le32_sp(raw_hdr + 8u);
    hdr.comp_size = read_le32_sp(raw_hdr + 12u);
    hdr.class_crc = read_le32_sp(raw_hdr + 16u);
    hdr.object_crc = read_le32_sp(raw_hdr + 20u);

    if (hdr.data_size == 0u || hdr.link_size > hdr.data_size
        || (uint64_t)hdr.data_size > max_bytes
        || (uint64_t)hdr.decomp_size > max_bytes
        || sec_off + 24u + (uint64_t)hdr.data_size > fsize) {
        fclose(fp);
        return false;
    }

    out_obj->header = hdr;
    if (hdr.link_size > 0u) {
        out_obj->link_data = malloc(hdr.link_size);
        if (!out_obj->link_data || fread(out_obj->link_data, 1u, hdr.link_size, fp) != hdr.link_size) {
            fuel_dpc_free_object(out_obj);
            fclose(fp);
            return false;
        }
        out_obj->link_size = hdr.link_size;
    }

    size_t body_len = (size_t)(hdr.data_size - hdr.link_size);
    if (body_len > 0u) {
        uint8_t *raw_body = malloc(body_len);
        if (!raw_body || fread(raw_body, 1u, body_len, fp) != body_len) {
            free(raw_body);
            fuel_dpc_free_object(out_obj);
            fclose(fp);
            return false;
        }
        if (hdr.comp_size > 0u) {
            if (!fuel_lzss_decompress_payload(raw_body, body_len, &out_obj->payload, &out_obj->payload_size)
                || out_obj->payload_size != hdr.decomp_size) {
                free(raw_body);
                fuel_dpc_free_object(out_obj);
                fclose(fp);
                return false;
            }
            free(raw_body);
        } else {
            out_obj->payload = raw_body;
            out_obj->payload_size = body_len;
        }
    }

    fclose(fp);
    return true;
}

bool fuel_dpc_find_pool_sector_by_class(
    const char *path,
    const FuelStreamingPoolHeader *sp,
    uint32_t target_class_crc,
    uint32_t max_scan_sectors,
    uint32_t *out_sector
) {
    if (!path || !sp || !out_sector || sp->first_data_sector >= sp->max_sector) {
        return false;
    }
    *out_sector = 0u;

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }

    uint32_t limit = sp->first_data_sector + max_scan_sectors;
    if (limit > sp->max_sector || limit < sp->first_data_sector) {
        limit = sp->max_sector;
    }

    for (uint32_t s = sp->first_data_sector; s < limit; ++s) {
        uint64_t off = (uint64_t)s * (uint64_t)sp->sector_size;
        if (off + 24u > sp->file_size) {
            break;
        }
        if (fseek(fp, (long)off, SEEK_SET) != 0) {
            break;
        }
        uint8_t raw_hdr[24];
        if (fread(raw_hdr, 1u, sizeof(raw_hdr), fp) != sizeof(raw_hdr)) {
            break;
        }
        uint32_t ds = read_le32_sp(raw_hdr + 0u);
        uint32_t ls = read_le32_sp(raw_hdr + 4u);
        uint32_t dec = read_le32_sp(raw_hdr + 8u);
        uint32_t cc = read_le32_sp(raw_hdr + 16u);
        if (cc == target_class_crc
            && ds > 0u && ds < (16u * 1024u * 1024u)
            && ls <= ds
            && dec <= (16u * 1024u * 1024u)
            && off + 24u + (uint64_t)ds <= sp->file_size) {
            *out_sector = s;
            fclose(fp);
            return true;
        }
    }

    fclose(fp);
    return false;
}
