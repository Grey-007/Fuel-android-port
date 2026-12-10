#ifndef FUEL_GAMEPLAY_H
#define FUEL_GAMEPLAY_H

#include "fuel_core.h"
#include "fuel_gfx.h"
#include "fuel_menu.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FUEL_VEHICLE_PP_MAX 679u

typedef struct FuelStreamingPoolHeader {
    uint64_t file_size;
    uint64_t pool_offset;
    uint32_t chunk_size;
    uint32_t sector_size;
    uint32_t table_a_count;
    uint32_t table_b_count;
    uint32_t first_data_sector;
    uint32_t max_sector;
} FuelStreamingPoolHeader;

typedef struct FuelVehicleSlot {
    char mesh_id[64];
    float params[FUEL_VEHICLE_PP_MAX];
    uint8_t present[FUEL_VEHICLE_PP_MAX];
    uint32_t param_count;
} FuelVehicleSlot;

typedef struct FuelVehicleCatalog {
    FuelVehicleSlot *items;
    size_t count;
} FuelVehicleCatalog;

typedef struct FuelCloneRule {
    char derived_class[64];
    char base_class[64];
} FuelCloneRule;

typedef struct FuelCloneTable {
    FuelCloneRule *rules;
    size_t count;
} FuelCloneTable;

/* Milestone 4C input & timer shims (DINPUT8, XINPUT1_3, WINMM) */
typedef struct FuelInputState {
    float throttle;
    float brake;
    float steer;
    bool handbrake;
    bool reset_vehicle;
    bool paused;
} FuelInputState;

typedef struct FuelXInputState {
    bool initialized;
    bool connected[4];
    uint16_t buttons[4];
    uint8_t left_trigger[4];
    uint8_t right_trigger[4];
    int16_t thumb_lx[4];
    int16_t thumb_ly[4];
    uint16_t left_motor_speed[4];
    uint16_t right_motor_speed[4];
} FuelXInputState;

typedef struct FuelDInput8State {
    bool initialized;
    uint32_t active_devices;
    uint8_t key_state[256];
} FuelDInput8State;

typedef struct FuelWinmmTimer {
    bool active;
    uint32_t period_ms;
    uint32_t timer_id;
    uint64_t start_ms;
} FuelWinmmTimer;

typedef struct FuelSimClock {
    double fixed_dt;
    double max_frame_dt;
    double accumulator;
    double sim_time_s;
    uint64_t total_steps;
    float resolution_scale;
} FuelSimClock;

typedef struct FuelVehicleSimState {
    char mesh_id[64];
    float mass_kg;
    float max_steer_param;
    double x;
    double y;
    double z;
    double heading_rad;
    double speed_mps;
    double suspension_comp;
} FuelVehicleSimState;

/* Bounded StreamingPool (.DPC) operations */
bool fuel_dpc_open_streaming_pool(const char *path, FuelStreamingPoolHeader *out_sp);

bool fuel_dpc_read_pool_object(
    const char *path,
    uint32_t sector_idx,
    size_t max_bytes,
    FuelDpcObject *out_obj
);

void fuel_dpc_free_object(FuelDpcObject *obj);

bool fuel_dpc_find_pool_sector_by_class(
    const char *path,
    const FuelStreamingPoolHeader *sp,
    uint32_t target_class_crc,
    uint32_t max_scan_sectors,
    uint32_t *out_sector
);

/* VehiclesParam.tsc & clone.tsc loaders */
bool fuel_vehicle_load_catalog(const char *path, FuelVehicleCatalog *out_cat);
const FuelVehicleSlot *fuel_vehicle_find_by_mesh(
    const FuelVehicleCatalog *cat,
    const char *mesh_id
);
void fuel_vehicle_free_catalog(FuelVehicleCatalog *cat);

bool fuel_clone_load_table(const char *path, FuelCloneTable *out_tbl);
const char *fuel_clone_resolve_base(const FuelCloneTable *tbl, const char *derived_class);
void fuel_clone_free_table(FuelCloneTable *tbl);

/* Input / timer shims */
bool fuel_dinput8_create(FuelDInput8State *di);
void fuel_dinput8_set_key(FuelDInput8State *di, uint8_t key_code, bool down);
void fuel_dinput8_release(FuelDInput8State *di);

bool fuel_xinput_init(FuelXInputState *xi);
bool fuel_xinput_get_state(
    const FuelXInputState *xi,
    uint32_t user_idx,
    FuelInputState *out_input
);
bool fuel_xinput_set_state(
    FuelXInputState *xi,
    uint32_t user_idx,
    uint16_t left_motor,
    uint16_t right_motor
);
void fuel_xinput_sample_merged(
    const FuelDInput8State *di,
    const FuelXInputState *xi,
    uint32_t user_idx,
    FuelInputState *out_input
);

bool fuel_winmm_time_set_event(FuelWinmmTimer *tm, uint32_t delay_ms);
void fuel_winmm_time_kill_event(FuelWinmmTimer *tm);

/* Timestep-accurate simulation & 3D software scene pass */
void fuel_sim_clock_init(FuelSimClock *clk, double fixed_hz, float resolution_scale);
void fuel_vehicle_sim_init(FuelVehicleSimState *sim, const FuelVehicleSlot *slot);
uint32_t fuel_sim_step_vehicle(
    FuelSimClock *clk,
    double frame_dt,
    const FuelInputState *input,
    FuelVehicleSimState *sim
);

size_t fuel_scene_render_3d_preview(
    FuelGfxContext *ctx,
    const FuelVehicleSimState *sim,
    float resolution_scale,
    const FuelDpcObject *world_tex_opt
);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_GAMEPLAY_H */
