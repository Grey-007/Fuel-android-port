#ifndef FUEL_EXT_H
#define FUEL_EXT_H

#include "fuel_core.h"
#include "fuel_gameplay.h"
#include "fuel_gfx.h"
#include "fuel_menu.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FuelVulkanDeviceInfo {
    bool loader_opened;
    bool instance_created;
    bool device_found;
    uint32_t device_count;
    uint32_t api_version;
    uint32_t driver_version;
    uint32_t vendor_id;
    uint32_t device_id;
    uint32_t device_type;
    char device_name[256];
    uint32_t graphics_queue_count;
    bool supports_etc2;
    bool supports_astc_ldr;
    bool supports_bc;
    bool supports_anisotropy;
} FuelVulkanDeviceInfo;

typedef struct FuelObjectSwapRule {
    uint32_t orig_class_crc;
    uint32_t orig_object_crc;
    uint32_t new_class_crc;
    uint32_t new_object_crc;
    char override_source[256];
} FuelObjectSwapRule;

typedef struct FuelVehicleCloneRule {
    char new_mesh_id[64];
    char source_mesh_id[64];
} FuelVehicleCloneRule;

typedef struct FuelVehicleParamOverride {
    char mesh_id[64];
    uint32_t pp_index;
    float value;
} FuelVehicleParamOverride;

typedef struct FuelOverrideTable {
    FuelObjectSwapRule *object_swaps;
    size_t object_swap_count;
    FuelVehicleCloneRule *vehicle_clones;
    size_t vehicle_clone_count;
    FuelVehicleParamOverride *param_overrides;
    size_t param_override_count;
} FuelOverrideTable;

typedef struct FuelMeshChunkStats {
    uint32_t object_crc;
    size_t byte_size;
    size_t int16_triplet_count;
    int16_t min_xyz[3];
    int16_t max_xyz[3];
    uint32_t payload_crc32;
} FuelMeshChunkStats;

typedef struct FuelRigDescriptorStats {
    uint32_t object_crc;
    size_t byte_size;
    uint32_t v_tag_count;
    bool has_wheel;
    bool has_susp;
} FuelRigDescriptorStats;

typedef struct FuelRecompStageSummary {
    FuelShimStage stage;
    size_t total_entries;
    size_t active_entries;
} FuelRecompStageSummary;

/* Live Vulkan physical device / GPU capability probe via dlopen */
bool fuel_vulkan_probe_device(FuelVulkanDeviceInfo *out_info);

/* Data-driven non-destructive object swap & vehicle override manifest */
bool fuel_override_load_file(const char *path, FuelOverrideTable *out_tbl);
bool fuel_override_parse_line(FuelOverrideTable *tbl, const char *line);
void fuel_override_free(FuelOverrideTable *tbl);

void fuel_override_resolve_object(
    const FuelOverrideTable *tbl,
    uint32_t orig_class_crc,
    uint32_t orig_object_crc,
    uint32_t *out_class_crc,
    uint32_t *out_object_crc,
    const char **out_source
);

bool fuel_vehicle_apply_overrides(
    const FuelVehicleCatalog *base_cat,
    const FuelOverrideTable *overrides,
    const char *target_mesh_id,
    FuelVehicleSlot *out_slot
);

/* StreamingPool 0x329ecce8 & Block 0 0x52f79f96 diagnostics */
bool fuel_mesh_inspect_chunk(
    const FuelDpcObject *mesh_obj,
    FuelMeshChunkStats *out_stats
);

bool fuel_rig_inspect_descriptor(
    const FuelDpcObject *rig_obj,
    FuelRigDescriptorStats *out_stats
);

/* Ghidra-aligned Win32 thunk lookup & stage readiness summary */
const FuelShimEntry *fuel_recomp_lookup_thunk(const char *dll_name, const char *symbol_hint);
void fuel_recomp_summarize_stages(FuelRecompStageSummary out_stages[3]);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_EXT_H */
