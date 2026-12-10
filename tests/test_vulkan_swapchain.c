#include "fuel_vk_swapchain.h"

#include <stdio.h>
#include <string.h>

static int g_vk_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_vk_failures++;                                                   \
        }                                                                      \
    } while (0)

int main(void) {
    FuelVkRenderer vk;
    bool ok = fuel_vk_renderer_init(&vk, NULL, 2880u, 1800u, 60u);

    if (ok && vk.stats.has_device) {
        CHECK(vk.stats.loader_opened && vk.stats.instance_created, "VkInstance created");
        CHECK(vk.stats.device_name[0] != '\0', "VkPhysicalDevice name populated");
        CHECK(!vk.stats.has_surface && !vk.stats.has_swapchain, "headless NULL window skips swapchain");
        CHECK(vk.cmd_pool != 0u && vk.sem_available != 0u && vk.in_flight_fence != 0u,
            "VkCommandPool and sync primitives allocated cleanly");
        printf("Vulkan device verified headless: '%s' (queue_family=%u)\n",
            vk.stats.device_name, vk.stats.graphics_queue_family);
    } else {
        CHECK(!vk.stats.has_swapchain, "CI/non-Vulkan fallback stays safe");
        printf("[INFO] Vulkan ICD unavailable; verified non-fatal headless fallback.\n");
    }

    CHECK(!fuel_vk_renderer_draw_frame(&vk, 0.1f, 0.2f, 0.3f, 1.0f),
        "draw_frame safely no-ops without swapchain");
    CHECK(!fuel_vk_renderer_resize(&vk, NULL, 1920u, 1080u),
        "resize safely no-ops without surface");

    fuel_vk_renderer_destroy(&vk);
    CHECK(vk.device == NULL && vk.instance == NULL && vk.cmd_pool == 0u,
        "destroy cleans all Vulkan handles");

    if (g_vk_failures > 0) {
        fprintf(stderr, "FAILED %d vulkan swapchain assertions\n", g_vk_failures);
        return 1;
    }
    printf("ALL Phase 6 Step 6A Vulkan swapchain/device tests PASSED!\n");
    return 0;
}
