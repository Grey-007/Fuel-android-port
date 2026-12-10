#ifndef FUEL_ASYNC_STREAM_H
#define FUEL_ASYNC_STREAM_H

#include "fuel_gameplay.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FUEL_ASYNC_QUEUE_CAP 32u

typedef struct FuelAsyncRequest {
    char archive_path[512];
    uint32_t sector_idx;
    size_t max_chunk_bytes;
} FuelAsyncRequest;

typedef struct FuelAsyncCacheSlot {
    bool valid;
    char archive_path[512];
    uint32_t sector_idx;
    FuelDpcObject obj;
    size_t approx_bytes;
    uint64_t last_used_seq;
} FuelAsyncCacheSlot;

typedef struct FuelAsyncPager FuelAsyncPager;

bool fuel_async_pager_create(size_t budget_bytes, FuelAsyncPager **out_pager);
void fuel_async_pager_destroy(FuelAsyncPager *pager);

/* Non-blocking request queue submission & O(1) non-blocking ready poll */
bool fuel_async_pager_request(
    FuelAsyncPager *pager,
    const char *archive_path,
    uint32_t sector_idx,
    size_t max_chunk_bytes
);

bool fuel_async_pager_poll(
    FuelAsyncPager *pager,
    const char *archive_path,
    uint32_t sector_idx,
    const FuelDpcObject **out_obj
);

size_t fuel_async_pager_used_bytes(FuelAsyncPager *pager);
size_t fuel_async_pager_budget_bytes(FuelAsyncPager *pager);
uint64_t fuel_async_pager_completed_count(FuelAsyncPager *pager);

/* Recommend <= 8 MiB (low-end <=4 GB), 32 MiB (6 GB), 64 MiB (8+ GB) streaming budget */
size_t fuel_async_recommended_budget_bytes(uint64_t system_ram_mb);

/* Verify identical 60 Hz vehicle simulation across arbitrary display refresh rates (60/90/120/144 Hz) */
bool fuel_sim_verify_refresh_invariance(
    const FuelVehicleSlot *slot_opt,
    uint32_t hz_a,
    uint32_t hz_b,
    double seconds,
    double *out_speed_delta
);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_ASYNC_STREAM_H */
