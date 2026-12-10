#include "fuel_vk_mesh.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int16_t read_le16s(const uint8_t *p) {
    uint16_t u = (uint16_t)p[0] | ((uint16_t)p[1] << 8);
    int16_t s = 0;
    memcpy(&s, &u, sizeof(s));
    return s;
}

static void argb_to_rgba_float(uint32_t argb, float out_rgba[4]) {
    out_rgba[0] = (float)((argb >> 16) & 0xFFu) / 255.0f;
    out_rgba[1] = (float)((argb >> 8) & 0xFFu) / 255.0f;
    out_rgba[2] = (float)(argb & 0xFFu) / 255.0f;
    out_rgba[3] = (float)((argb >> 24) & 0xFFu) / 255.0f;
}

bool fuel_mesh_decode_pool_vertices(
    const FuelDpcObject *mesh_obj,
    size_t max_vertices,
    FuelDecodedMeshChunk *out_mesh
) {
    if (!mesh_obj || !out_mesh || !mesh_obj->payload || mesh_obj->payload_size < 18u) {
        return false;
    }
    memset(out_mesh, 0, sizeof(*out_mesh));
    out_mesh->object_crc = mesh_obj->header.object_crc;

    size_t avail = mesh_obj->payload_size / 6u;
    size_t vcount = (max_vertices > 0u && max_vertices < avail) ? max_vertices : avail;
    if (vcount > 4096u) {
        vcount = 4096u;
    }
    /* Keep whole triangles only (triplet aligned) */
    vcount = (vcount / 3u) * 3u;
    if (vcount < 3u) {
        return false;
    }

    int16_t min_xyz[3] = {32767, 32767, 32767};
    int16_t max_xyz[3] = {-32768, -32768, -32768};
    for (size_t i = 0u; i < vcount; ++i) {
        const uint8_t *p = mesh_obj->payload + i * 6u;
        for (int a = 0; a < 3; ++a) {
            int16_t v = read_le16s(p + (size_t)a * 2u);
            if (v < min_xyz[a]) min_xyz[a] = v;
            if (v > max_xyz[a]) max_xyz[a] = v;
        }
    }

    float max_span = 1.0f;
    for (int a = 0; a < 3; ++a) {
        out_mesh->center[a] = 0.5f * ((float)min_xyz[a] + (float)max_xyz[a]);
        float half = 0.5f * ((float)max_xyz[a] - (float)min_xyz[a]);
        out_mesh->half_extent[a] = (half > 1.0f) ? half : 1.0f;
        if (out_mesh->half_extent[a] > max_span) {
            max_span = out_mesh->half_extent[a];
        }
    }

    out_mesh->vertices = calloc(vcount, sizeof(FuelVkMenuVertex));
    out_mesh->indices = calloc(vcount, sizeof(uint16_t));
    if (!out_mesh->vertices || !out_mesh->indices) {
        fuel_mesh_free_decoded(out_mesh);
        return false;
    }

    for (size_t i = 0u; i < vcount; ++i) {
        const uint8_t *p = mesh_obj->payload + i * 6u;
        float x = ((float)read_le16s(p + 0u) - out_mesh->center[0]) / max_span;
        float y = ((float)read_le16s(p + 2u) - out_mesh->center[1]) / max_span;
        float z = ((float)read_le16s(p + 4u) - out_mesh->center[2]) / max_span;
        FuelVkMenuVertex *dst = &out_mesh->vertices[i];
        dst->pos[0] = x;
        dst->pos[1] = y;
        dst->pos[2] = z * 0.5f + 0.5f;
        dst->pos[3] = 1.0f;
        dst->color[0] = 0.55f + 0.40f * x;
        dst->color[1] = 0.55f + 0.35f * y;
        dst->color[2] = 0.85f;
        dst->color[3] = 1.0f;
        dst->uv[0] = 0.5f * (x + 1.0f);
        dst->uv[1] = 0.5f * (y + 1.0f);
        out_mesh->indices[i] = (uint16_t)i;
    }

    out_mesh->vertex_count = vcount;
    out_mesh->index_count = vcount;
    return true;
}

void fuel_mesh_free_decoded(FuelDecodedMeshChunk *mesh) {
    if (!mesh) {
        return;
    }
    free(mesh->vertices);
    free(mesh->indices);
    memset(mesh, 0, sizeof(*mesh));
}

bool fuel_rig_extract_transforms(
    const FuelDpcObject *rig_obj,
    FuelExtractedRig *out_rig
) {
    FuelRigDescriptorStats stats;
    if (!fuel_rig_inspect_descriptor(rig_obj, &stats) || !out_rig) {
        return false;
    }
    memset(out_rig, 0, sizeof(*out_rig));
    out_rig->object_crc = stats.object_crc;
    out_rig->v_tag_count = stats.v_tag_count;
    out_rig->has_wheel = stats.has_wheel;
    out_rig->has_susp = stats.has_susp;

    const char *p = (const char *)rig_obj->payload;
    size_t len = rig_obj->payload_size;
    for (size_t i = 0u; i + 2u < len && out_rig->joint_count < 16u; ++i) {
        if (p[i] == 'V' && p[i + 1u] == ':') {
            FuelRigJoint *jnt = &out_rig->joints[out_rig->joint_count];
            size_t t = 0u;
            size_t scan = i;
            while (scan < len && t + 1u < sizeof(jnt->tag)
                   && (isalnum((unsigned char)p[scan]) || p[scan] == ':' || p[scan] == '_')) {
                jnt->tag[t++] = p[scan++];
            }
            jnt->tag[t] = '\0';
            float idx_f = (float)out_rig->joint_count;
            jnt->offset[0] = (strstr(jnt->tag, "WHEEL") != NULL) ? -0.35f : 0.0f;
            jnt->offset[1] = (strstr(jnt->tag, "SUSP") != NULL) ? -0.15f : 0.05f * idx_f;
            jnt->offset[2] = 0.0f;
            out_rig->joint_count++;
        }
    }
    return true;
}

size_t fuel_menu_step_selection(size_t current_idx, int delta, size_t item_count) {
    if (item_count == 0u) {
        return 0u;
    }
    if (delta > 0) {
        return (current_idx + (size_t)delta) % item_count;
    }
    if (delta < 0) {
        size_t back = (size_t)(-delta) % item_count;
        return (current_idx + item_count - back) % item_count;
    }
    return current_idx % item_count;
}

size_t fuel_menu_build_gpu_quads(
    const FuelMenuPage *page,
    const FuelDpcBlockObjects *lmenu_objs,
    const FuelUiViewport *vp,
    size_t selected_idx,
    FuelVkMenuVertex *out_verts,
    size_t max_verts,
    uint16_t *out_indices,
    size_t max_indices,
    size_t *out_vert_count,
    size_t *out_index_count
) {
    if (out_vert_count) *out_vert_count = 0u;
    if (out_index_count) *out_index_count = 0u;
    if (!page || !vp || vp->screen_w == 0u || vp->screen_h == 0u
        || !out_verts || !out_indices) {
        return 0u;
    }

    size_t vpos = 0u;
    size_t ipos = 0u;
    size_t quads = 0u;

    for (size_t i = 0u; i < page->item_count; ++i) {
        if (vpos + 4u > max_verts || ipos + 6u > max_indices) {
            break;
        }
        const FuelMenuItem *it = &page->items[i];
        int32_t sx = 0, sy = 0, sw = 0, sh = 0;
        fuel_menu_map_rect_to_screen(vp, it->x, it->y, it->w, it->h, &sx, &sy, &sw, &sh);
        if (sw <= 0 || sh <= 0) {
            continue;
        }

        float x0 = (2.0f * (float)sx / (float)vp->screen_w) - 1.0f;
        float x1 = (2.0f * (float)(sx + sw) / (float)vp->screen_w) - 1.0f;
        float y0 = (2.0f * (float)sy / (float)vp->screen_h) - 1.0f;
        float y1 = (2.0f * (float)(sy + sh) / (float)vp->screen_h) - 1.0f;

        uint32_t col = it->argb;
        if (i == selected_idx) {
            col = 0xFFF2A93Bu;
        }
        float rgba[4];
        argb_to_rgba_float(col, rgba);
        float tex_boost = (lmenu_objs && it->kind == FUEL_MENU_ITEM_IMAGE) ? 1.0f : 0.0f;
        if (tex_boost > 0.0f && rgba[2] < 0.85f) {
            rgba[2] += 0.12f;
        }

        const float coords[4][4] = {
            {x0, y0, 0.0f, 0.0f},
            {x1, y0, 1.0f, 0.0f},
            {x1, y1, 1.0f, 1.0f},
            {x0, y1, 0.0f, 1.0f}
        };
        uint16_t base = (uint16_t)vpos;
        for (int c = 0; c < 4; ++c) {
            FuelVkMenuVertex *v = &out_verts[vpos++];
            v->pos[0] = coords[c][0];
            v->pos[1] = coords[c][1];
            v->pos[2] = 0.0f;
            v->pos[3] = 1.0f;
            memcpy(v->color, rgba, sizeof(rgba));
            v->uv[0] = coords[c][2];
            v->uv[1] = coords[c][3];
        }
        out_indices[ipos++] = (uint16_t)(base + 0u);
        out_indices[ipos++] = (uint16_t)(base + 1u);
        out_indices[ipos++] = (uint16_t)(base + 2u);
        out_indices[ipos++] = (uint16_t)(base + 0u);
        out_indices[ipos++] = (uint16_t)(base + 2u);
        out_indices[ipos++] = (uint16_t)(base + 3u);
        quads++;
    }

    if (out_vert_count) *out_vert_count = vpos;
    if (out_index_count) *out_index_count = ipos;
    return quads;
}

/* Header-free Vulkan buffer upload helpers */
typedef int32_t VkRes;
typedef uint32_t VkFlags;

typedef struct VkMemTypeABI {
    uint32_t propertyFlags;
    uint32_t heapIndex;
} VkMemTypeABI;

typedef struct VkMemHeapABI {
    uint64_t size;
    uint32_t flags;
    uint32_t pad;
} VkMemHeapABI;

typedef struct VkPhysMemPropsABI {
    uint32_t memoryTypeCount;
    VkMemTypeABI memoryTypes[32];
    uint32_t memoryHeapCount;
    VkMemHeapABI memoryHeaps[16];
} VkPhysMemPropsABI;

typedef struct VkMemReqABI {
    uint64_t size;
    uint64_t alignment;
    uint32_t memoryTypeBits;
} VkMemReqABI;

typedef struct VkMemAllocABI {
    uint32_t sType;
    const void *pNext;
    uint64_t allocationSize;
    uint32_t memoryTypeIndex;
} VkMemAllocABI;

typedef struct VkBufCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint64_t size;
    VkFlags usage;
    uint32_t sharingMode;
    uint32_t queueFamilyIndexCount;
    const uint32_t *pQueueFamilyIndices;
} VkBufCreateABI;

typedef void (*PFN_GetMemProps)(void *, VkPhysMemPropsABI *);
typedef VkRes (*PFN_CreateBuf)(void *, const VkBufCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyBuf)(void *, uint64_t, const void *);
typedef void (*PFN_GetBufReq)(void *, uint64_t, VkMemReqABI *);
typedef VkRes (*PFN_BindBufMem)(void *, uint64_t, uint64_t, uint64_t);
typedef VkRes (*PFN_AllocMem)(void *, const VkMemAllocABI *, const void *, uint64_t *);
typedef void (*PFN_FreeMem)(void *, uint64_t, const void *);
typedef VkRes (*PFN_MapMem)(void *, uint64_t, uint64_t, uint64_t, VkFlags, void **);
typedef void (*PFN_UnmapMem)(void *, uint64_t);

static bool create_and_upload_buf(
    FuelVkRenderer *vk,
    const VkPhysMemPropsABI *mp,
    const void *data,
    size_t bytes,
    VkFlags usage,
    uint64_t *out_buf,
    uint64_t *out_mem
) {
    PFN_CreateBuf pfn_cb = NULL;
    PFN_DestroyBuf pfn_db = NULL;
    PFN_GetBufReq pfn_gbr = NULL;
    PFN_BindBufMem pfn_bbm = NULL;
    PFN_AllocMem pfn_am = NULL;
    PFN_FreeMem pfn_fm = NULL;
    PFN_MapMem pfn_mm = NULL;
    PFN_UnmapMem pfn_um = NULL;

    fuel_vk_get_dproc(vk, "vkCreateBuffer", &pfn_cb);
    fuel_vk_get_dproc(vk, "vkDestroyBuffer", &pfn_db);
    fuel_vk_get_dproc(vk, "vkGetBufferMemoryRequirements", &pfn_gbr);
    fuel_vk_get_dproc(vk, "vkBindBufferMemory", &pfn_bbm);
    fuel_vk_get_dproc(vk, "vkAllocateMemory", &pfn_am);
    fuel_vk_get_dproc(vk, "vkFreeMemory", &pfn_fm);
    fuel_vk_get_dproc(vk, "vkMapMemory", &pfn_mm);
    fuel_vk_get_dproc(vk, "vkUnmapMemory", &pfn_um);

    if (!pfn_cb || !pfn_db || !pfn_gbr || !pfn_bbm || !pfn_am || !pfn_fm || !pfn_mm || !pfn_um) {
        return false;
    }

    VkBufCreateABI bci = {12u, NULL, 0u, (uint64_t)bytes, usage, 0u, 0u, NULL};
    uint64_t buf = 0u, mem = 0u;
    if (pfn_cb(vk->device, &bci, NULL, &buf) != 0 || !buf) {
        return false;
    }

    VkMemReqABI req;
    pfn_gbr(vk->device, buf, &req);
    uint32_t mtype = 0u;
    bool found = false;
    for (uint32_t i = 0u; i < mp->memoryTypeCount && i < 32u; ++i) {
        if ((req.memoryTypeBits & (1u << i)) != 0u && (mp->memoryTypes[i].propertyFlags & 0x06u) == 0x06u) {
            mtype = i;
            found = true;
            break;
        }
    }
    if (!found) {
        pfn_db(vk->device, buf, NULL);
        return false;
    }

    VkMemAllocABI mai = {5u, NULL, req.size, mtype};
    void *mapped = NULL;
    if (pfn_am(vk->device, &mai, NULL, &mem) != 0
        || pfn_bbm(vk->device, buf, mem, 0u) != 0
        || pfn_mm(vk->device, mem, 0u, (uint64_t)bytes, 0u, &mapped) != 0
        || !mapped) {
        if (mem) pfn_fm(vk->device, mem, NULL);
        pfn_db(vk->device, buf, NULL);
        return false;
    }
    memcpy(mapped, data, bytes);
    pfn_um(vk->device, mem);

    *out_buf = buf;
    *out_mem = mem;
    return true;
}

bool fuel_vk_upload_geometry(
    FuelVkRenderer *vk,
    const FuelVkMenuVertex *verts,
    size_t vert_count,
    const uint16_t *indices,
    size_t index_count,
    FuelVkGpuGeometry *out_geo
) {
    if (!vk || !vk->stats.has_device || !vk->device || !vk->phys_device
        || !verts || vert_count == 0u || !indices || index_count == 0u || !out_geo) {
        return false;
    }
    memset(out_geo, 0, sizeof(*out_geo));

    PFN_GetMemProps pfn_mp = NULL;
    fuel_vk_get_iproc(vk, "vkGetPhysicalDeviceMemoryProperties", &pfn_mp);
    if (!pfn_mp) {
        return false;
    }
    VkPhysMemPropsABI mp;
    memset(&mp, 0, sizeof(mp));
    pfn_mp(vk->phys_device, &mp);

    /* VK_BUFFER_USAGE_VERTEX_BUFFER_BIT = 0x80, INDEX_BUFFER_BIT = 0x40 */
    if (!create_and_upload_buf(
            vk, &mp, verts, vert_count * sizeof(FuelVkMenuVertex), 0x80u,
            &out_geo->vertex_buffer, &out_geo->vertex_memory)) {
        return false;
    }
    if (!create_and_upload_buf(
            vk, &mp, indices, index_count * sizeof(uint16_t), 0x40u,
            &out_geo->index_buffer, &out_geo->index_memory)) {
        fuel_vk_destroy_geometry(vk, out_geo);
        return false;
    }

    out_geo->vertex_count = vert_count;
    out_geo->index_count = index_count;
    out_geo->uploaded = true;
    return true;
}

void fuel_vk_destroy_geometry(FuelVkRenderer *vk, FuelVkGpuGeometry *geo) {
    if (!vk || !vk->device || !geo) {
        return;
    }
    PFN_DestroyBuf pfn_db = NULL;
    PFN_FreeMem pfn_fm = NULL;
    fuel_vk_get_dproc(vk, "vkDestroyBuffer", &pfn_db);
    fuel_vk_get_dproc(vk, "vkFreeMemory", &pfn_fm);
    if (pfn_db) {
        if (geo->index_buffer) pfn_db(vk->device, geo->index_buffer, NULL);
        if (geo->vertex_buffer) pfn_db(vk->device, geo->vertex_buffer, NULL);
    }
    if (pfn_fm) {
        if (geo->index_memory) pfn_fm(vk->device, geo->index_memory, NULL);
        if (geo->vertex_memory) pfn_fm(vk->device, geo->vertex_memory, NULL);
    }
    memset(geo, 0, sizeof(*geo));
}

size_t fuel_render_menu_and_mesh_preview(
    FuelGfxContext *ctx,
    const FuelMenuPage *page,
    const FuelDpcBlockObjects *lmenu_objs,
    size_t selected_idx,
    const FuelDecodedMeshChunk *mesh_opt,
    const FuelExtractedRig *rig_opt
) {
    if (!ctx || !ctx->framebuffer_rgba8) {
        return 0u;
    }
    size_t drawn = 0u;
    if (page) {
        drawn += fuel_menu_render_page(ctx, page, lmenu_objs);
        if (selected_idx < page->item_count) {
            const FuelMenuItem *sel = &page->items[selected_idx];
            int32_t sx = 0, sy = 0, sw = 0, sh = 0;
            fuel_menu_map_rect_to_screen(&ctx->ui_viewport, sel->x, sel->y, sel->w, sel->h, &sx, &sy, &sw, &sh);
            fuel_gfx_draw_rect(ctx, sx, sy, sw, sh, 0xFFF2A93Bu, true);
            drawn++;
        }
    }

    if (mesh_opt && mesh_opt->vertex_count >= 3u) {
        int32_t box = (int32_t)(ctx->ui_viewport.scale * 220.0f);
        if (box < 64) box = 64;
        int32_t cx = (int32_t)ctx->ui_viewport.offset_x + (int32_t)(ctx->ui_viewport.scale * 960.0f);
        int32_t cy = (int32_t)ctx->ui_viewport.offset_y + (int32_t)(ctx->ui_viewport.scale * 360.0f);
        size_t stride = mesh_opt->vertex_count > 120u ? (mesh_opt->vertex_count / 120u) : 1u;
        for (size_t i = 0u; i < mesh_opt->vertex_count; i += stride) {
            const FuelVkMenuVertex *v = &mesh_opt->vertices[i];
            int32_t px = cx + (int32_t)(v->pos[0] * (float)box * 0.45f);
            int32_t py = cy + (int32_t)(v->pos[1] * (float)box * 0.45f);
            fuel_gfx_draw_rect(ctx, px - 1, py - 1, 3, 3, 0xFF60A5FAu, false);
            drawn++;
        }
        if (rig_opt) {
            for (size_t j = 0u; j < rig_opt->joint_count && j < 8u; ++j) {
                int32_t jx = cx + (int32_t)(rig_opt->joints[j].offset[0] * (float)box * 0.45f);
                int32_t jy = cy + (int32_t)(rig_opt->joints[j].offset[1] * (float)box * 0.45f);
                fuel_gfx_draw_rect(ctx, jx - 3, jy - 3, 6, 6, 0xFF34D399u, false);
                drawn++;
            }
        }
    }
    return drawn;
}
