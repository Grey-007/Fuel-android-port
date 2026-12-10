#include "fuel_ext.h"

#include <string.h>

static uint32_t crc32_bytes(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static int16_t read_le16s(const uint8_t *p) {
    uint16_t u = (uint16_t)p[0] | ((uint16_t)p[1] << 8);
    int16_t s = 0;
    memcpy(&s, &u, sizeof(s));
    return s;
}

bool fuel_mesh_inspect_chunk(
    const FuelDpcObject *mesh_obj,
    FuelMeshChunkStats *out_stats
) {
    if (!mesh_obj || !out_stats || !mesh_obj->payload || mesh_obj->payload_size < 6u) {
        return false;
    }
    memset(out_stats, 0, sizeof(*out_stats));
    out_stats->object_crc = mesh_obj->header.object_crc;
    out_stats->byte_size = mesh_obj->payload_size;
    out_stats->payload_crc32 = crc32_bytes(mesh_obj->payload, mesh_obj->payload_size);

    size_t triplets = mesh_obj->payload_size / 6u;
    out_stats->int16_triplet_count = triplets;
    size_t sample_n = triplets > 256u ? 256u : triplets;

    for (int a = 0; a < 3; ++a) {
        out_stats->min_xyz[a] = 32767;
        out_stats->max_xyz[a] = -32768;
    }
    for (size_t i = 0; i < sample_n; ++i) {
        const uint8_t *p = mesh_obj->payload + i * 6u;
        for (int a = 0; a < 3; ++a) {
            int16_t v = read_le16s(p + (size_t)a * 2u);
            if (v < out_stats->min_xyz[a]) out_stats->min_xyz[a] = v;
            if (v > out_stats->max_xyz[a]) out_stats->max_xyz[a] = v;
        }
    }
    return true;
}

static bool scan_ascii_token(const uint8_t *buf, size_t len, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0u || len < nlen) {
        return false;
    }
    for (size_t i = 0; i + nlen <= len; ++i) {
        if (memcmp(buf + i, needle, nlen) == 0) {
            return true;
        }
    }
    return false;
}

bool fuel_rig_inspect_descriptor(
    const FuelDpcObject *rig_obj,
    FuelRigDescriptorStats *out_stats
) {
    if (!rig_obj || !out_stats || !rig_obj->payload || rig_obj->payload_size == 0u) {
        return false;
    }
    memset(out_stats, 0, sizeof(*out_stats));
    out_stats->object_crc = rig_obj->header.object_crc;
    out_stats->byte_size = rig_obj->payload_size;

    const uint8_t *b = rig_obj->payload;
    size_t len = rig_obj->payload_size;
    for (size_t i = 0; i + 2u <= len; ++i) {
        if (b[i] == 'V' && b[i + 1] == ':') {
            out_stats->v_tag_count++;
        }
    }
    out_stats->has_wheel = scan_ascii_token(b, len, "WHEEL");
    out_stats->has_susp = scan_ascii_token(b, len, "SUSP");
    return true;
}
