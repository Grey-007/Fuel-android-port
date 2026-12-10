#define _POSIX_C_SOURCE 200809L

#include "fuel_async_stream.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static int g_as_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_as_failures++;                                                  \
        }                                                                      \
    } while (0)

static void sleep_short_ms(unsigned ms) {
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = (long)ms * 1000000L;
    nanosleep(&ts, NULL);
}

static void test_budgets_and_60hz_invariance(void) {
    CHECK(fuel_async_recommended_budget_bytes(3072ULL) == 8u * 1024u * 1024u,
        "low-RAM <=4 GB picks 8 MiB async pager budget");
    CHECK(fuel_async_recommended_budget_bytes(8192ULL) == 64u * 1024u * 1024u,
        "8 GB tier picks 64 MiB max budget");

    FuelAsyncPager *pager = NULL;
    CHECK(fuel_async_pager_create(128u * 1024u * 1024u, &pager), "create async pager");
    CHECK(pager != NULL && fuel_async_pager_budget_bytes(pager) == 64u * 1024u * 1024u,
        "async pager enforces <= 64 MiB hard ceiling");
    CHECK(!fuel_async_pager_poll(pager, "NONEXISTENT.DPC", 0u, NULL),
        "empty poll returns false non-blocking");
    fuel_async_pager_destroy(pager);

    double dv_60_120 = 1.0;
    double dv_60_144 = 1.0;
    CHECK(fuel_sim_verify_refresh_invariance(NULL, 60u, 120u, 2.0, &dv_60_120),
        "deterministic 60 Hz physics lock identical between 60 Hz & 120 Hz");
    CHECK(fuel_sim_verify_refresh_invariance(NULL, 60u, 144u, 2.0, &dv_60_144),
        "deterministic 60 Hz physics lock identical between 60 Hz & 144 Hz");
}

static void test_async_world_paging_real(const char *asset_root) {
    if (!fuel_entrypoint_init(asset_root)) {
        printf("[INFO] PC assets not present in '%s'; skipping real async StreamingPool IO.\n", asset_root);
        return;
    }

    char usa1_path[1024], bike_path[1024];
    CHECK(fuel_resolve_asset_path(asset_root, "WORLD\\USA1.DPC", usa1_path, sizeof(usa1_path)),
        "resolve WORLD/USA1.DPC");
    CHECK(fuel_resolve_asset_path(asset_root, "DATAS\\BIKE.DPC", bike_path, sizeof(bike_path)),
        "resolve DATAS/BIKE.DPC");

    FuelStreamingPoolHeader sp_usa;
    CHECK(fuel_dpc_open_streaming_pool(usa1_path, &sp_usa), "open USA1 StreamingPool");
    uint32_t usa_sec = 0u;
    CHECK(fuel_dpc_find_pool_sector_by_class(usa1_path, &sp_usa, 0x57b1f99eu, 512u, &usa_sec),
        "locate USA1 world chunk sector");

    /* Use bounded 4 MiB cache budget simulating low-RAM device constraints */
    FuelAsyncPager *pager = NULL;
    CHECK(fuel_async_pager_create(4u * 1024u * 1024u, &pager), "create 4 MiB bounded async pager");
    CHECK(fuel_async_pager_request(pager, usa1_path, usa_sec, 2u * 1024u * 1024u),
        "queue async USA1 world chunk");
    CHECK(fuel_async_pager_request(pager, bike_path, 0x1df01u, 2u * 1024u * 1024u),
        "queue async BIKE 0x329ecce8 chunk");

    const FuelDpcObject *usa_obj = NULL;
    const FuelDpcObject *bike_obj = NULL;
    for (int iter = 0; iter < 150; ++iter) {
        if (!usa_obj) (void)fuel_async_pager_poll(pager, usa1_path, usa_sec, &usa_obj);
        if (!bike_obj) (void)fuel_async_pager_poll(pager, bike_path, 0x1df01u, &bike_obj);
        if (usa_obj && bike_obj) {
            break;
        }
        sleep_short_ms(10u);
    }

    CHECK(usa_obj != NULL && usa_obj->payload_size > 0u, "background worker paged USA1 chunk");
    CHECK(bike_obj != NULL && bike_obj->payload_size == 0x16852u, "background worker paged BIKE chunk");
    CHECK(fuel_async_pager_used_bytes(pager) <= fuel_async_pager_budget_bytes(pager),
        "async cache stayed strictly within bounded budget");
    CHECK(fuel_async_pager_completed_count(pager) >= 2u, "completed async reads >= 2");
    printf("Async StreamingPool Paged Live: USA1=%zu B BIKE=%zu B used=%zu/%zu B\n",
        usa_obj ? usa_obj->payload_size : 0u,
        bike_obj ? bike_obj->payload_size : 0u,
        fuel_async_pager_used_bytes(pager),
        fuel_async_pager_budget_bytes(pager));

    fuel_async_pager_destroy(pager);
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1 && argv[1][0] != '-') ? argv[1] : ".";
    test_budgets_and_60hz_invariance();
    test_async_world_paging_real(asset_root);

    if (g_as_failures > 0) {
        fprintf(stderr, "FAILED %d Step 7C async streaming assertions\n", g_as_failures);
        return 1;
    }
    printf("ALL Phase 7 Step 7C Async StreamingPool & 60 Hz Physics Lock tests PASSED!\n");
    return 0;
}
