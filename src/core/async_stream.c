#define _POSIX_C_SOURCE 200809L

#include "fuel_async_stream.h"

#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#define FUEL_ASYNC_CACHE_SLOTS 16u

struct FuelAsyncPager {
    pthread_mutex_t mu;
    pthread_cond_t cv;
    pthread_t worker;
    bool worker_started;
    bool stop_requested;

    size_t budget_bytes;
    size_t used_bytes;
    uint64_t seq_counter;
    uint64_t completed_count;

    FuelAsyncRequest queue[FUEL_ASYNC_QUEUE_CAP];
    size_t q_head;
    size_t q_tail;
    size_t q_count;

    FuelAsyncCacheSlot slots[FUEL_ASYNC_CACHE_SLOTS];
};

static void copy_path_safe(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0u) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t len = strlen(src);
    if (len >= cap) {
        len = cap - 1u;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void evict_oldest_slot_locked(FuelAsyncPager *p) {
    size_t victim = FUEL_ASYNC_CACHE_SLOTS;
    for (size_t i = 0u; i < FUEL_ASYNC_CACHE_SLOTS; ++i) {
        if (!p->slots[i].valid) {
            continue;
        }
        if (victim == FUEL_ASYNC_CACHE_SLOTS
            || p->slots[i].last_used_seq < p->slots[victim].last_used_seq) {
            victim = i;
        }
    }
    if (victim < FUEL_ASYNC_CACHE_SLOTS) {
        if (p->used_bytes >= p->slots[victim].approx_bytes) {
            p->used_bytes -= p->slots[victim].approx_bytes;
        } else {
            p->used_bytes = 0u;
        }
        fuel_dpc_free_object(&p->slots[victim].obj);
        memset(&p->slots[victim], 0, sizeof(p->slots[victim]));
    }
}

static size_t find_slot_locked(const FuelAsyncPager *p, const char *path, uint32_t sector_idx) {
    for (size_t i = 0u; i < FUEL_ASYNC_CACHE_SLOTS; ++i) {
        if (p->slots[i].valid
            && p->slots[i].sector_idx == sector_idx
            && strcmp(p->slots[i].archive_path, path) == 0) {
            return i;
        }
    }
    return FUEL_ASYNC_CACHE_SLOTS;
}

static void *pager_worker_main(void *arg) {
    FuelAsyncPager *p = (FuelAsyncPager *)arg;
    while (1) {
        pthread_mutex_lock(&p->mu);
        while (!p->stop_requested && p->q_count == 0u) {
            pthread_cond_wait(&p->cv, &p->mu);
        }
        if (p->stop_requested && p->q_count == 0u) {
            pthread_mutex_unlock(&p->mu);
            break;
        }
        FuelAsyncRequest req = p->queue[p->q_head];
        p->q_head = (p->q_head + 1u) % FUEL_ASYNC_QUEUE_CAP;
        p->q_count--;

        if (find_slot_locked(p, req.archive_path, req.sector_idx) < FUEL_ASYNC_CACHE_SLOTS) {
            pthread_mutex_unlock(&p->mu);
            continue;
        }
        pthread_mutex_unlock(&p->mu);

        /* Perform bounded read + LZSS decompression outside the mutex lock */
        FuelDpcObject decoded;
        memset(&decoded, 0, sizeof(decoded));
        size_t max_cap = (req.max_chunk_bytes > 0u && req.max_chunk_bytes <= p->budget_bytes)
            ? req.max_chunk_bytes
            : p->budget_bytes;
        bool ok = fuel_dpc_read_pool_object(req.archive_path, req.sector_idx, max_cap, &decoded);
        if (!ok) {
            fuel_dpc_free_object(&decoded);
            continue;
        }
        size_t bytes = decoded.link_size + decoded.payload_size + 64u;
        if (bytes > p->budget_bytes) {
            fuel_dpc_free_object(&decoded);
            continue;
        }

        pthread_mutex_lock(&p->mu);
        while (p->used_bytes + bytes > p->budget_bytes) {
            size_t before = p->used_bytes;
            evict_oldest_slot_locked(p);
            if (p->used_bytes == before) {
                break;
            }
        }
        size_t dst = FUEL_ASYNC_CACHE_SLOTS;
        for (size_t i = 0u; i < FUEL_ASYNC_CACHE_SLOTS; ++i) {
            if (!p->slots[i].valid) {
                dst = i;
                break;
            }
        }
        if (dst == FUEL_ASYNC_CACHE_SLOTS) {
            evict_oldest_slot_locked(p);
            for (size_t i = 0u; i < FUEL_ASYNC_CACHE_SLOTS; ++i) {
                if (!p->slots[i].valid) {
                    dst = i;
                    break;
                }
            }
        }
        if (dst < FUEL_ASYNC_CACHE_SLOTS) {
            p->slots[dst].valid = true;
            copy_path_safe(p->slots[dst].archive_path, sizeof(p->slots[dst].archive_path), req.archive_path);
            p->slots[dst].sector_idx = req.sector_idx;
            p->slots[dst].obj = decoded;
            p->slots[dst].approx_bytes = bytes;
            p->slots[dst].last_used_seq = ++p->seq_counter;
            p->used_bytes += bytes;
            p->completed_count++;
        } else {
            fuel_dpc_free_object(&decoded);
        }
        pthread_mutex_unlock(&p->mu);
    }
    return NULL;
}

bool fuel_async_pager_create(size_t budget_bytes, FuelAsyncPager **out_pager) {
    if (!out_pager) {
        return false;
    }
    *out_pager = NULL;

    size_t cap = budget_bytes;
    if (cap == 0u) {
        cap = 16u * 1024u * 1024u;
    } else if (cap > 64u * 1024u * 1024u) {
        cap = 64u * 1024u * 1024u; /* Hard ceiling <= 64 MiB per docs/plan.md Step 7C */
    }

    FuelAsyncPager *p = calloc(1u, sizeof(FuelAsyncPager));
    if (!p) {
        return false;
    }
    p->budget_bytes = cap;
    pthread_mutex_init(&p->mu, NULL);
    pthread_cond_init(&p->cv, NULL);
    if (pthread_create(&p->worker, NULL, pager_worker_main, p) != 0) {
        pthread_cond_destroy(&p->cv);
        pthread_mutex_destroy(&p->mu);
        free(p);
        return false;
    }
    p->worker_started = true;
    *out_pager = p;
    return true;
}

void fuel_async_pager_destroy(FuelAsyncPager *pager) {
    if (!pager) {
        return;
    }
    if (pager->worker_started) {
        pthread_mutex_lock(&pager->mu);
        pager->stop_requested = true;
        pthread_cond_broadcast(&pager->cv);
        pthread_mutex_unlock(&pager->mu);
        pthread_join(pager->worker, NULL);
    }
    for (size_t i = 0u; i < FUEL_ASYNC_CACHE_SLOTS; ++i) {
        if (pager->slots[i].valid) {
            fuel_dpc_free_object(&pager->slots[i].obj);
        }
    }
    pthread_cond_destroy(&pager->cv);
    pthread_mutex_destroy(&pager->mu);
    free(pager);
}

bool fuel_async_pager_request(
    FuelAsyncPager *pager,
    const char *archive_path,
    uint32_t sector_idx,
    size_t max_chunk_bytes
) {
    if (!pager || !archive_path || !*archive_path) {
        return false;
    }
    pthread_mutex_lock(&pager->mu);
    if (find_slot_locked(pager, archive_path, sector_idx) < FUEL_ASYNC_CACHE_SLOTS) {
        pthread_mutex_unlock(&pager->mu);
        return true;
    }
    if (pager->q_count >= FUEL_ASYNC_QUEUE_CAP) {
        pthread_mutex_unlock(&pager->mu);
        return false;
    }
    FuelAsyncRequest *r = &pager->queue[pager->q_tail];
    copy_path_safe(r->archive_path, sizeof(r->archive_path), archive_path);
    r->sector_idx = sector_idx;
    r->max_chunk_bytes = max_chunk_bytes;
    pager->q_tail = (pager->q_tail + 1u) % FUEL_ASYNC_QUEUE_CAP;
    pager->q_count++;
    pthread_cond_signal(&pager->cv);
    pthread_mutex_unlock(&pager->mu);
    return true;
}

bool fuel_async_pager_poll(
    FuelAsyncPager *pager,
    const char *archive_path,
    uint32_t sector_idx,
    const FuelDpcObject **out_obj
) {
    if (out_obj) *out_obj = NULL;
    if (!pager || !archive_path || !*archive_path) {
        return false;
    }
    pthread_mutex_lock(&pager->mu);
    size_t idx = find_slot_locked(pager, archive_path, sector_idx);
    bool hit = (idx < FUEL_ASYNC_CACHE_SLOTS);
    if (hit) {
        pager->slots[idx].last_used_seq = ++pager->seq_counter;
        if (out_obj) {
            *out_obj = &pager->slots[idx].obj;
        }
    }
    pthread_mutex_unlock(&pager->mu);
    return hit;
}

size_t fuel_async_pager_used_bytes(FuelAsyncPager *pager) {
    if (!pager) return 0u;
    pthread_mutex_lock(&pager->mu);
    size_t v = pager->used_bytes;
    pthread_mutex_unlock(&pager->mu);
    return v;
}

size_t fuel_async_pager_budget_bytes(FuelAsyncPager *pager) {
    return pager ? pager->budget_bytes : 0u;
}

uint64_t fuel_async_pager_completed_count(FuelAsyncPager *pager) {
    if (!pager) return 0u;
    pthread_mutex_lock(&pager->mu);
    uint64_t v = pager->completed_count;
    pthread_mutex_unlock(&pager->mu);
    return v;
}

size_t fuel_async_recommended_budget_bytes(uint64_t system_ram_mb) {
    if (system_ram_mb > 0ULL && system_ram_mb <= 4096ULL) {
        return 8u * 1024u * 1024u;  /* Low-end <=4 GB: 8 MiB async pager budget */
    }
    if (system_ram_mb > 0ULL && system_ram_mb <= 6144ULL) {
        return 32u * 1024u * 1024u; /* 6 GB tier: 32 MiB */
    }
    return 64u * 1024u * 1024u;     /* 8+ GB tier: 64 MiB cap per plan.md Step 7C */
}

bool fuel_sim_verify_refresh_invariance(
    const FuelVehicleSlot *slot_opt,
    uint32_t hz_a,
    uint32_t hz_b,
    double seconds,
    double *out_speed_delta
) {
    if (hz_a == 0u || hz_b == 0u || seconds <= 0.0) {
        return false;
    }
    FuelSimClock clk_a, clk_b;
    FuelVehicleSimState sim_a, sim_b;
    fuel_sim_clock_init(&clk_a, 60.0, 1.0f);
    fuel_sim_clock_init(&clk_b, 60.0, 1.0f);
    fuel_vehicle_sim_init(&sim_a, slot_opt);
    fuel_vehicle_sim_init(&sim_b, slot_opt);

    FuelInputState in;
    memset(&in, 0, sizeof(in));
    in.throttle = 0.85f;
    in.steer = 0.15f;

    uint32_t frames_a = (uint32_t)(seconds * (double)hz_a + 0.5);
    uint32_t frames_b = (uint32_t)(seconds * (double)hz_b + 0.5);
    double dt_a = 1.0 / (double)hz_a;
    double dt_b = 1.0 / (double)hz_b;

    for (uint32_t i = 0u; i < frames_a; ++i) {
        (void)fuel_sim_step_vehicle(&clk_a, dt_a, &in, &sim_a);
    }
    for (uint32_t i = 0u; i < frames_b; ++i) {
        (void)fuel_sim_step_vehicle(&clk_b, dt_b, &in, &sim_b);
    }

    double dv = fabs(sim_a.speed_mps - sim_b.speed_mps);
    if (out_speed_delta) {
        *out_speed_delta = dv;
    }
    return clk_a.total_steps == clk_b.total_steps && dv < 1e-4;
}
