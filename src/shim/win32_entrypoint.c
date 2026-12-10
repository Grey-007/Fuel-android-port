#define _POSIX_C_SOURCE 200809L

#include "fuel_core.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

/* Incremental Milestone 4A/4B/4C Win32/DLL shim surface derived from FUEL.exe imports.
 * Only Milestone 4A (entrypoint) essentials are marked active initially; menu and
 * gameplay shims are enabled one blocker at a time in subsequent milestones.
 */
static const FuelShimEntry kEntrypointShims[] = {
    {"KERNEL32.dll", "GetCommandLineA", FUEL_STAGE_ENTRYPOINT, true},
    {"KERNEL32.dll", "GetStartupInfoA", FUEL_STAGE_ENTRYPOINT, true},
    {"KERNEL32.dll", "GetModuleHandleA", FUEL_STAGE_ENTRYPOINT, true},
    {"KERNEL32.dll", "HeapAlloc / VirtualAlloc", FUEL_STAGE_ENTRYPOINT, true},
    {"KERNEL32.dll", "CreateFileA / ReadFile / SetFilePointer", FUEL_STAGE_ENTRYPOINT, true},
    {"KERNEL32.dll", "QueryPerformanceCounter / Frequency", FUEL_STAGE_ENTRYPOINT, true},
    {"KERNEL32.dll", "InitializeCriticalSection / TlsAlloc", FUEL_STAGE_ENTRYPOINT, true},
    {"WINMM.dll", "timeGetTime", FUEL_STAGE_ENTRYPOINT, true},
    {"USER32.dll", "CreateWindowExW / PeekMessageA", FUEL_STAGE_MENU, false},
    {"d3d9.dll", "Direct3DCreate9", FUEL_STAGE_MENU, false},
    {"d3dx9_39.dll", "D3DXCompileShaderFromFileA", FUEL_STAGE_MENU, false},
    {"binkw32.dll", "_BinkOpen@8 / _BinkDoFrame@4", FUEL_STAGE_MENU, false},
    {"DSOUND.dll", "DirectSoundCreate8 (Ordinal#1)", FUEL_STAGE_MENU, false},
    {"DINPUT8.dll", "DirectInput8Create", FUEL_STAGE_MENU, false},
    {"XINPUT1_3.dll", "XInputGetState (Ordinal#2)", FUEL_STAGE_GAMEPLAY, false},
    {"xlive.dll", "GFWL / xLiveLess offline stub", FUEL_STAGE_MENU, false},
};

static bool equals_ignore_case(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static bool find_child_ci(const char *dir_path, const char *target_name, char *matched, size_t cap) {
    DIR *dir = opendir(dir_path);
    if (!dir) {
        return false;
    }
    struct dirent *ent = NULL;
    while ((ent = readdir(dir)) != NULL) {
        if (equals_ignore_case(ent->d_name, target_name)) {
            int n = snprintf(matched, cap, "%s", ent->d_name);
            closedir(dir);
            return n > 0 && (size_t)n < cap;
        }
    }
    closedir(dir);
    return false;
}

bool fuel_resolve_asset_path(
    const char *asset_root,
    const char *win_rel_path,
    char *out_path,
    size_t out_cap
) {
    if (!asset_root || !win_rel_path || !out_path || out_cap == 0) {
        return false;
    }

    char current[1024];
    int n = snprintf(current, sizeof(current), "%s", asset_root);
    if (n <= 0 || (size_t)n >= sizeof(current)) {
        return false;
    }

    /* Strip trailing slashes from asset_root */
    size_t cur_len = strlen(current);
    while (cur_len > 1 && (current[cur_len - 1] == '/' || current[cur_len - 1] == '\\')) {
        current[--cur_len] = '\0';
    }

    char norm[512];
    if (strlen(win_rel_path) >= sizeof(norm)) {
        return false;
    }
    for (size_t i = 0; ; ++i) {
        char c = win_rel_path[i];
        norm[i] = (c == '\\') ? '/' : c;
        if (c == '\0') {
            break;
        }
    }

    char *cursor = norm;
    while (*cursor == '/') {
        cursor++;
    }

    while (*cursor != '\0') {
        char *slash = strchr(cursor, '/');
        char seg[256];
        size_t seg_len = slash ? (size_t)(slash - cursor) : strlen(cursor);
        if (seg_len == 0 || seg_len >= sizeof(seg)) {
            return false;
        }
        memcpy(seg, cursor, seg_len);
        seg[seg_len] = '\0';

        /* Reject path traversal */
        if (strcmp(seg, "..") == 0 || strcmp(seg, ".") == 0) {
            return false;
        }

        char real_seg[256];
        if (!find_child_ci(current, seg, real_seg, sizeof(real_seg))) {
            return false;
        }

        char next[1024];
        int written = snprintf(next, sizeof(next), "%s/%s", current, real_seg);
        if (written <= 0 || (size_t)written >= sizeof(next)) {
            return false;
        }
        memcpy(current, next, (size_t)written + 1);

        if (!slash) {
            break;
        }
        cursor = slash + 1;
        while (*cursor == '/') {
            cursor++;
        }
    }

    int final_len = snprintf(out_path, out_cap, "%s", current);
    return final_len > 0 && (size_t)final_len < out_cap;
}

bool fuel_entrypoint_init(const char *asset_root) {
    if (!asset_root) {
        return false;
    }
    struct stat st;
    if (stat(asset_root, &st) != 0 || !S_ISDIR(st.st_mode)) {
        return false;
    }

    char probe[1024];
    /* Verify key read-only baseline files exist via portable case-insensitive resolver */
    if (!fuel_resolve_asset_path(asset_root, "GameTsc\\Story\\VehiclesDef.tsc", probe, sizeof(probe))) {
        return false;
    }
    if (!fuel_resolve_asset_path(asset_root, "DATAS\\LMENU.DPC", probe, sizeof(probe))) {
        return false;
    }
    return true;
}

const FuelShimEntry *fuel_get_entrypoint_shims(size_t *out_count) {
    if (out_count) {
        *out_count = sizeof(kEntrypointShims) / sizeof(kEntrypointShims[0]);
    }
    return kEntrypointShims;
}

uint64_t fuel_monotonic_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ull + (uint64_t)ts.tv_nsec / 1000000ull;
}
