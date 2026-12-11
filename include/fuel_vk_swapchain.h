#ifndef FUEL_VK_SWAPCHAIN_H
#define FUEL_VK_SWAPCHAIN_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FuelVkPresentStats {
    bool loader_opened;
    bool instance_created;
    bool has_surface;
    bool has_device;
    bool has_swapchain;
    bool tbdr_load_op_clear;
    uint32_t vk_format;
    uint32_t color_space;
    uint32_t present_mode;
    uint32_t extent_w;
    uint32_t extent_h;
    uint32_t image_count;
    uint32_t graphics_queue_family;
    uint64_t frames_presented;
    int32_t last_result;
    char device_name[256];
} FuelVkPresentStats;

typedef struct FuelVkRenderer {
    FuelVkPresentStats stats;
    void *loader_lib;
    void *vk_get_instance_proc_addr;
    void *vk_get_device_proc_addr;
    void *instance;
    void *phys_device;
    void *device;
    void *graphics_queue;
    void *native_window;
    uint64_t surface;
    uint64_t swapchain;
    uint64_t render_pass;
    uint64_t cmd_pool;
    uint64_t sem_available;
    uint64_t sem_finished;
    uint64_t in_flight_fence;
    uint64_t swap_images[8];
    uint64_t swap_views[8];
    uint64_t framebuffers[8];
    void *cmd_buffers[8];
    uint32_t acquired_images;
} FuelVkRenderer;

/*
 * Initialize Vulkan instance/device and (when native_window != NULL on Android)
 * create VK_KHR_android_surface + VkSwapchainKHR + single-subpass TBDR render pass.
 * When native_window == NULL or Vulkan ICD is absent, falls back safely without failing.
 */
bool fuel_vk_renderer_init(
    FuelVkRenderer *vk,
    void *native_window,
    uint32_t width,
    uint32_t height,
    uint32_t target_hz
);

bool fuel_vk_renderer_resize(
    FuelVkRenderer *vk,
    void *native_window,
    uint32_t width,
    uint32_t height
);

typedef void (*FuelVkRecordCmdFn)(
    void *cmd_buffer,
    uint32_t extent_w,
    uint32_t extent_h,
    void *user_data
);

bool fuel_vk_renderer_draw_frame(
    FuelVkRenderer *vk,
    float clear_r,
    float clear_g,
    float clear_b,
    float clear_a
);

bool fuel_vk_renderer_draw_with_callback(
    FuelVkRenderer *vk,
    float clear_r,
    float clear_g,
    float clear_b,
    float clear_a,
    FuelVkRecordCmdFn record_cb,
    void *user_data
);

void fuel_vk_renderer_destroy(FuelVkRenderer *vk);

void fuel_vk_get_iproc(const FuelVkRenderer *vk, const char *name, void *fn_out);
void fuel_vk_get_dproc(const FuelVkRenderer *vk, const char *name, void *fn_out);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_VK_SWAPCHAIN_H */
