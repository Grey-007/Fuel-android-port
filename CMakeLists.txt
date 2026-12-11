cmake_minimum_required(VERSION 3.16)
project(fuel_re_runtime C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(FUEL_USE_CCACHE "Use ccache compiler launcher if available" ON)
option(FUEL_BUILD_HARNESSES "Build CLI harnesses and unit tests" ON)

if(FUEL_USE_CCACHE)
    find_program(CCACHE_PROGRAM ccache)
    if(CCACHE_PROGRAM)
        set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
        message(STATUS "Enabled ccache: ${CCACHE_PROGRAM}")
    endif()
endif()

add_library(fuel_core STATIC
    src/core/asset_override.c
    src/core/async_stream.c
    src/core/dpc_reader.c
    src/core/dpc_objects.c
    src/core/mesh_inspect.c
    src/core/shader_loader.c
    src/core/streaming_pool.c
    src/core/tsc_menu.c
    src/core/vehicle_param.c
    src/core/viewport.c
    src/gfx/gfx_context.c
    src/gfx/scene_3d.c
    src/gfx/spirv_shaders.c
    src/gfx/tex_cache.c
    src/gfx/vk_live_draw.c
    src/gfx/vk_mesh_menu.c
    src/gfx/vulkan_probe.c
    src/gfx/vulkan_swapchain.c
    src/platform/android_bridge.c
    src/platform/android_input.c
    src/platform/asset_locator.c
    src/platform/audio_profile.c
    src/platform/telemetry.c
    src/shim/recomp_dispatch.c
    src/shim/win32_entrypoint.c
    src/shim/win32_menu_stubs.c
    src/shim/win32_gameplay_stubs.c
    src/shim/x86_pe_loader.c
    src/shim/x86_vm.c
)
target_include_directories(fuel_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
if(MSVC)
    target_compile_options(fuel_core PRIVATE /W4)
else()
    target_compile_options(fuel_core PRIVATE -Wall -Wextra -Werror -pedantic)
    find_package(Threads REQUIRED)
    target_link_libraries(fuel_core PUBLIC m ${CMAKE_DL_LIBS} Threads::Threads)
endif()

if(FUEL_BUILD_HARNESSES)
    add_executable(fuel_entrypoint src/main_entrypoint.c)
    target_link_libraries(fuel_entrypoint PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(fuel_entrypoint PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(fuel_menu_harness src/main_menu.c)
    target_link_libraries(fuel_menu_harness PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(fuel_menu_harness PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(fuel_gameplay_harness src/main_gameplay.c)
    target_link_libraries(fuel_gameplay_harness PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(fuel_gameplay_harness PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(fuel_ext_harness src/main_ext.c)
    target_link_libraries(fuel_ext_harness PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(fuel_ext_harness PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    enable_testing()
    add_executable(test_fuel_core tests/test_core.c)
    target_link_libraries(test_fuel_core PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_core PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_menu tests/test_menu.c)
    target_link_libraries(test_fuel_menu PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_menu PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_gameplay tests/test_gameplay.c)
    target_link_libraries(test_fuel_gameplay PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_gameplay PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_ext tests/test_ext.c)
    target_link_libraries(test_fuel_ext PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_ext PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_android_bridge tests/test_android_bridge.c)
    target_link_libraries(test_fuel_android_bridge PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_android_bridge PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_vulkan_swapchain tests/test_vulkan_swapchain.c)
    target_link_libraries(test_fuel_vulkan_swapchain PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_vulkan_swapchain PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_spirv_tex tests/test_spirv_tex.c)
    target_link_libraries(test_fuel_spirv_tex PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_spirv_tex PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_vk_mesh_menu tests/test_vk_mesh_menu.c)
    target_link_libraries(test_fuel_vk_mesh_menu PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_vk_mesh_menu PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_recomp_lift tests/test_recomp_lift.c)
    target_link_libraries(test_fuel_recomp_lift PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_recomp_lift PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_audio_profile tests/test_audio_profile.c)
    target_link_libraries(test_fuel_audio_profile PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_audio_profile PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_async_stream tests/test_async_stream.c)
    target_link_libraries(test_fuel_async_stream PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_async_stream PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_fuel_x86_vm tests/test_x86_vm.c)
    target_link_libraries(test_fuel_x86_vm PRIVATE fuel_core)
    if(NOT MSVC)
        target_compile_options(test_fuel_x86_vm PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_test(NAME fuel_core_unit COMMAND test_fuel_core "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_menu_unit COMMAND test_fuel_menu "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_gameplay_unit COMMAND test_fuel_gameplay "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_ext_unit COMMAND test_fuel_ext "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_android_bridge_unit COMMAND test_fuel_android_bridge "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_vulkan_swapchain_unit COMMAND test_fuel_vulkan_swapchain)
    add_test(NAME fuel_spirv_tex_unit COMMAND test_fuel_spirv_tex "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_vk_mesh_menu_unit COMMAND test_fuel_vk_mesh_menu "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_recomp_lift_unit COMMAND test_fuel_recomp_lift "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_audio_profile_unit COMMAND test_fuel_audio_profile "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_async_stream_unit COMMAND test_fuel_async_stream "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_x86_vm_unit COMMAND test_fuel_x86_vm "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME fuel_menu_harness_smoke COMMAND fuel_menu_harness "${CMAKE_CURRENT_SOURCE_DIR}" --backend headless --smoke)
    add_test(NAME fuel_gameplay_harness_smoke COMMAND fuel_gameplay_harness "${CMAKE_CURRENT_SOURCE_DIR}" --backend headless --frames 30 --smoke)
    add_test(NAME fuel_ext_harness_smoke COMMAND fuel_ext_harness "${CMAKE_CURRENT_SOURCE_DIR}" --smoke)
endif()
