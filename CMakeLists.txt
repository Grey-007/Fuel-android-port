cmake_minimum_required(VERSION 3.16)
project(fuel_re_runtime C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(FUEL_USE_CCACHE "Use ccache compiler launcher if available" ON)
if(FUEL_USE_CCACHE)
    find_program(CCACHE_PROGRAM ccache)
    if(CCACHE_PROGRAM)
        set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
        message(STATUS "Enabled ccache: ${CCACHE_PROGRAM}")
    endif()
endif()

add_library(fuel_core STATIC
    src/core/dpc_reader.c
    src/core/viewport.c
    src/shim/win32_entrypoint.c
)
target_include_directories(fuel_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
if(MSVC)
    target_compile_options(fuel_core PRIVATE /W4)
else()
    target_compile_options(fuel_core PRIVATE -Wall -Wextra -Werror -pedantic)
    target_link_libraries(fuel_core PUBLIC m)
endif()

add_executable(fuel_entrypoint src/main_entrypoint.c)
target_link_libraries(fuel_entrypoint PRIVATE fuel_core)
if(NOT MSVC)
    target_compile_options(fuel_entrypoint PRIVATE -Wall -Wextra -Werror -pedantic)
endif()

enable_testing()
add_executable(test_fuel_core tests/test_core.c)
target_link_libraries(test_fuel_core PRIVATE fuel_core)
if(NOT MSVC)
    target_compile_options(test_fuel_core PRIVATE -Wall -Wextra -Werror -pedantic)
endif()

add_test(NAME fuel_core_unit COMMAND test_fuel_core "${CMAKE_CURRENT_SOURCE_DIR}")
