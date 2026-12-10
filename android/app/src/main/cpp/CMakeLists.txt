cmake_minimum_required(VERSION 3.16)
project(fuel_android_app C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(FUEL_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../..")
set(FUEL_BUILD_HARNESSES OFF CACHE BOOL "" FORCE)
add_subdirectory("${FUEL_ROOT_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/fuel_core_build" EXCLUDE_FROM_ALL)

# Official Android NDK native_app_glue static helper
add_library(native_app_glue STATIC
    "${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c"
)
target_include_directories(native_app_glue PUBLIC
    "${ANDROID_NDK}/sources/android/native_app_glue"
)

add_library(fuel_android SHARED android_main.c)
target_link_libraries(fuel_android PRIVATE
    fuel_core
    native_app_glue
    android
    log
    m
    dl
)
target_compile_options(fuel_android PRIVATE -Wall -Wextra -Werror -pedantic)
