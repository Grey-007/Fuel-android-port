#ifndef FUEL_VK_MESH_H
#define FUEL_VK_MESH_H

#include "fuel_ext.h"
#include "fuel_spirv.h"
#include "fuel_vk_swapchain.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Matches SPIR-V 2D/UI shader layout (stride = 40 bytes: pos4 + color4 + uv2) */
typedef struct FuelVkMenuVertex {
    float pos[4];
    float color[4];
    float uv[2];
} FuelVkMenuVertex;

typedef struct FuelDecodedMeshChunk {
    uint32_t object_crc;
    FuelVkMenuVertex *vertices;
    size_t vertex_count;
    uint16_t *indices;
    size_t index_count;
    float center[3];
    float half_extent[3];
} FuelDecodedMeshChunk;

typedef struct FuelRigJoint {
    char tag[24];
    float offset[3];
} FuelRigJoint;

typedef struct FuelExtractedRig {
    uint32_t object_crc;
    uint32_t v_tag_count;
    bool has_wheel;
    bool has_susp;
    FuelRigJoint joints[16];
    size_t joint_count;
} FuelExtractedRig;

typedef struct FuelVkGpuGeometry {
    uint64_t vertex_buffer;
    uint64_t vertex_memory;
    uint64_t index_buffer;
    uint64_t index_memory;
    size_t vertex_count;
    size_t index_count;
    bool uploaded;
} FuelVkGpuGeometry;

/* Decode packed StreamingPool 0x329ecce8 int16 vertex buffer into normalized vertices/indices */
bool fuel_mesh_decode_pool_vertices(
    const FuelDpcObject *mesh_obj,
    size_t max_vertices,
    FuelDecodedMeshChunk *out_mesh
);
void fuel_mesh_free_decoded(FuelDecodedMeshChunk *mesh);

/* Extract rig joints & suspension/wheel slots from 0x52f79f96 descriptor */
bool fuel_rig_extract_transforms(
    const FuelDpcObject *rig_obj,
    FuelExtractedRig *out_rig
);

/* Build NDC vertex/index quads for FuelMenuPage + LMENU.DPC across any FuelUiViewport */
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
);

size_t fuel_menu_step_selection(size_t current_idx, int delta, size_t item_count);

/* Upload vertex + index buffers to live VkDevice (HOST_VISIBLE | HOST_COHERENT) */
bool fuel_vk_upload_geometry(
    FuelVkRenderer *vk,
    const FuelVkMenuVertex *verts,
    size_t vert_count,
    const uint16_t *indices,
    size_t index_count,
    FuelVkGpuGeometry *out_geo
);
void fuel_vk_destroy_geometry(FuelVkRenderer *vk, FuelVkGpuGeometry *geo);

/* Render interactive menu + decoded 3D mesh/rig preview onto FuelGfxContext */
size_t fuel_render_menu_and_mesh_preview(
    FuelGfxContext *ctx,
    const FuelMenuPage *page,
    const FuelDpcBlockObjects *lmenu_objs,
    size_t selected_idx,
    const FuelDecodedMeshChunk *mesh_opt,
    const FuelExtractedRig *rig_opt
);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_VK_MESH_H */
