cmake_minimum_required(VERSION 3.16)
project(fuel_android_app C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(FUEL_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../..")
set(FUEL_BUILD_HARNESSES OFF CACHE BOOL "" FORCE)
add_subdirectory("${FUEL_ROOT_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/fuel_core_build" EXCLUDE_FROM_ALL)

if(NOT ANDROID_NDK AND DEFINED ENV{ANDROID_NDK_LATEST_HOME})
    set(ANDROID_NDK "$ENV{ANDROID_NDK_LATEST_HOME}")
elseif(NOT ANDROID_NDK AND DEFINED ENV{ANDROID_NDK_HOME})
    set(ANDROID_NDK "$ENV{ANDROID_NDK_HOME}")
endif()

# Official Android NDK native_app_glue static helper (compile with C extensions enabled)
add_library(native_app_glue STATIC
    "${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c"
)
target_include_directories(native_app_glue PUBLIC
    "${ANDROID_NDK}/sources/android/native_app_glue"
)
set_target_properties(native_app_glue PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
target_compile_options(native_app_glue PRIVATE -Wno-strict-prototypes)

# Export ANativeActivity_onCreate cleanly from native_app_glue
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -u ANativeActivity_onCreate")

add_library(fuel_android SHARED android_main.c)
target_link_libraries(fuel_android PRIVATE
    fuel_core
    native_app_glue
    android
    log
    m
    dl
)
# NDK r30 android_native_app_glue.h declares void app_dummy() without (void)
target_compile_options(fuel_android PRIVATE -Wall -Wextra -Werror -pedantic -Wno-strict-prototypes)
