#include "fuel_x86_vm.h"

#include <stdio.h>
#include <string.h>

static int g_vm_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));  \
            g_vm_failures++;                                                  \
        }                                                                      \
    } while (0)

static void test_synthetic_vm(void) {
    FuelX86Vm vm;
    CHECK(fuel_vm_create(&vm, NULL), "create 32 MiB x86 VM");
    vm.loaded = true;
    /* Synthetic x86 function: mov eax, 21; add eax, 21; ret */
    const uint8_t prog[] = {0xB8u, 21u, 0, 0, 0, 0x83u, 0xC0u, 21u, 0xC3u};
    bool ok = true;
    vm.reg[4] -= 4u;
    fuel_vm_w32(&vm, vm.reg[4], FUEL_VM_HALT_RET, &ok);
    CHECK(fuel_vm_write(&vm, 0x00401000u, prog, sizeof(prog)), "write synthetic x86 code");
    vm.eip = 0x00401000u;
    size_t ran = fuel_vm_run_steps(&vm, 32u);
    CHECK(ran >= 3u && vm.exit_clean && vm.reg[0] == 42u, "x86 VM computed EAX==42 & halted cleanly");
    fuel_vm_destroy(&vm);
}

static void test_real_fuel_exe_execution(const char *asset_root, size_t max_steps) {
    char exe_path[1024];
    if (!fuel_resolve_asset_path(asset_root, "FUEL.exe", exe_path, sizeof(exe_path))) {
        printf("[INFO] FUEL.exe absent in '%s'; skipping live x86 execution trace (CI safe).\n", asset_root);
        return;
    }

    FuelX86Vm vm;
    CHECK(fuel_vm_create(&vm, NULL), "create x86 VM for FUEL.exe");
    CHECK(fuel_vm_load_pe32(&vm, exe_path), "map real FUEL.exe PE32 sections & IAT into VM");
    CHECK(vm.entry_va == 0x008b476au && vm.import_count > 100u, "mapped FUEL.exe entrypoint & IAT");

    (void)fuel_vm_run_steps(&vm, max_steps);
    printf("FUEL.exe Live x86 Trace: steps=%llu win32_calls=%llu heap=%uKB eip=0x%08x stop='%s' dll='%s' proc='%s' file='%s' d3d9=%d dev=%d draws=%u presents=%u msgbox='%s'\n",
        (unsigned long long)vm.steps_executed,
        (unsigned long long)vm.win32_calls,
        (unsigned)((vm.heap_cursor - FUEL_VM_HEAP_BASE) / 1024u),
        vm.eip,
        vm.halt_reason,
        vm.last_dll_loaded,
        vm.last_proc_probe,
        vm.last_file_probe,
        vm.d3d9_created ? 1 : 0,
        vm.d3d9_device_created ? 1 : 0,
        vm.d3d9_draw_calls,
        vm.d3d9_present_calls,
        vm.last_msgbox);
    printf("Recent Win32 calls:");
    for (uint32_t i = 0u; i < 16u; ++i) {
        uint16_t idx = vm.call_ring[(vm.call_ring_pos + i) & 15u];
        if (idx < vm.import_count) {
            printf(" %s!%s", vm.imports[idx].dll_name, vm.imports[idx].func_name);
        }
    }
    printf("\n");
    printf("Regs: EAX=%08x ECX=%08x EDX=%08x EBX=%08x ESP=%08x EBP=%08x ESI=%08x EDI=%08x\n",
        vm.reg[0], vm.reg[1], vm.reg[2], vm.reg[3], vm.reg[4], vm.reg[5], vm.reg[6], vm.reg[7]);
    for (size_t i = 0u; i < vm.import_count; ++i) {
        if (strcmp(vm.imports[i].func_name, "CreateThread") == 0 && vm.imports[i].call_count > 0u) {
            printf("  CreateThread calls: %llu\n", (unsigned long long)vm.imports[i].call_count);
        }
    }
    CHECK(vm.steps_executed > 50u && vm.win32_calls >= 5u,
        "FUEL.exe executed real __security_init_cookie + CRT startup Win32 calls");
    fuel_vm_destroy(&vm);
}

int main(int argc, char **argv) {
    const char *asset_root = (argc > 1 && argv[1][0] != '-') ? argv[1] : ".";
    size_t max_steps = 2000000u;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--full") == 0) max_steps = 1200000000u;
    }
    test_synthetic_vm();
    test_real_fuel_exe_execution(asset_root, max_steps);

    if (g_vm_failures > 0) {
        fprintf(stderr, "FAILED %d x86 VM assertions\n", g_vm_failures);
        return 1;
    }
    printf("ALL x86 PE32 VM tests PASSED!\n");
    return 0;
}
