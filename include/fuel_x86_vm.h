#ifndef FUEL_X86_VM_H
#define FUEL_X86_VM_H

#include "fuel_android.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FUEL_VM_BASE_VA   0x00100000u
#define FUEL_VM_SIZE      (128u * 1024u * 1024u) /* 0x00100000 .. 0x08100000 */
#define FUEL_VM_TEB_VA    0x00100000u
#define FUEL_VM_PEB_VA    0x00102000u
#define FUEL_VM_CMD_VA    0x00104000u
#define FUEL_VM_STACK_TOP 0x003FF000u
#define FUEL_VM_HEAP_BASE 0x00C00000u
#define FUEL_VM_HEAP_END  0x07E00000u
#define FUEL_VM_COM_BASE  0x07E00000u
#define FUEL_VM_COM_END   0x08000000u
#define FUEL_VM_THUNK_BASE     0xFE000000u
#define FUEL_VM_COM_THUNK_BASE 0xFE010000u
#define FUEL_VM_HALT_RET       0xFFFF0000u

#define FUEL_MAX_IAT_IMPORTS 1024u
#define FUEL_MAX_TLS_SLOTS   64u
#define FUEL_MAX_VM_THREADS  4u

typedef struct FuelVmThread {
    bool active;
    bool exited;
    uint32_t tid;
    uint32_t reg[8];
    uint32_t eip;
    uint32_t eflags;
    uint32_t fs_base;
    double fpu_st[8];
    int fpu_top;
    uint8_t xmm[8][16];
} FuelVmThread;

typedef struct FuelVmImport {
    char dll_name[48];
    char func_name[64];
    uint32_t ordinal;
    uint32_t iat_va;
    uint32_t thunk_va;
    uint64_t call_count;
} FuelVmImport;

typedef struct FuelX86Vm {
    uint8_t *mem;
    size_t mem_size;
    uint32_t base_va;

    /* 32-bit General Registers: EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI */
    uint32_t reg[8];
    uint32_t eip;
    uint32_t eflags;
    uint32_t fs_base;
    uint32_t entry_va;
    uint32_t image_base;

    /* FPU x87 minimal stack + XMM registers */
    double fpu_st[8];
    int fpu_top;
    uint8_t xmm[8][16];

    /* Runtime state */
    uint32_t heap_cursor;
    uint32_t heap_free_head;
    uint32_t heap_live_bytes;
    uint32_t com_cursor;
    uint32_t tls_values[FUEL_MAX_TLS_SLOTS];
    uint32_t tls_next;
    uint32_t last_error;
    bool loaded;
    bool halted;
    bool exit_clean;
    char halt_reason[160];

    FuelVmImport imports[FUEL_MAX_IAT_IMPORTS];
    size_t import_count;

    uint64_t steps_executed;
    uint64_t win32_calls;
    uint32_t unknown_op_va;
    uint8_t unknown_op_bytes[4];
    char unimplemented_api[96];
    char last_msgbox[160];
    char last_dll_loaded[64];
    char last_proc_probe[64];
    char last_file_probe[96];
    uint16_t call_ring[16];
    uint32_t call_ring_pos;

    /* Direct3D 9 HLE milestones */
    bool d3d9_created;
    bool d3d9_device_created;
    uint32_t d3d9_draw_calls;
    uint32_t d3d9_present_calls;
    uint32_t d3d9_backbuf_surf;
    uint32_t d3d9_rt_surf[4];
    uint32_t d3d9_ds_surf;

    /* Cooperative Win32 worker threads */
    FuelVmThread threads[FUEL_MAX_VM_THREADS];
    uint32_t current_thread;
    uint32_t thread_count;
    bool yield_requested;

    /* Connected host systems */
    FuelAndroidRuntime *host_rt;
} FuelX86Vm;

bool fuel_vm_create(FuelX86Vm *vm, FuelAndroidRuntime *host_rt);
void fuel_vm_destroy(FuelX86Vm *vm);
void fuel_vm_reset_handles(void);

/* Read-only PE32 loader mapping FUEL.exe + populating Win32 IAT sentinels */
bool fuel_vm_load_pe32(FuelX86Vm *vm, const char *exe_path);

/* Guest memory helpers (strict bounds checked) */
bool fuel_vm_read(const FuelX86Vm *vm, uint32_t va, void *dst, size_t len);
bool fuel_vm_write(FuelX86Vm *vm, uint32_t va, const void *src, size_t len);
uint8_t fuel_vm_r8(const FuelX86Vm *vm, uint32_t va, bool *ok);
uint16_t fuel_vm_r16(const FuelX86Vm *vm, uint32_t va, bool *ok);
uint32_t fuel_vm_r32(const FuelX86Vm *vm, uint32_t va, bool *ok);
void fuel_vm_w8(FuelX86Vm *vm, uint32_t va, uint8_t v, bool *ok);
void fuel_vm_w16(FuelX86Vm *vm, uint32_t va, uint16_t v, bool *ok);
void fuel_vm_w32(FuelX86Vm *vm, uint32_t va, uint32_t v, bool *ok);
uint32_t fuel_vm_alloc_guest(FuelX86Vm *vm, size_t size);
uint32_t fuel_vm_alloc_com(FuelX86Vm *vm, size_t size);
void fuel_vm_free_guest(FuelX86Vm *vm, uint32_t ptr);
uint32_t fuel_vm_size_guest(const FuelX86Vm *vm, uint32_t ptr);

/* Execute up to max_steps x86 instructions starting at current EIP */
size_t fuel_vm_run_steps(FuelX86Vm *vm, size_t max_steps);

/* Win32 HLE thunk dispatcher called when EIP reaches FUEL_VM_THUNK_BASE+idx */
bool fuel_win32_hle_dispatch(FuelX86Vm *vm, size_t import_idx);

#ifdef __cplusplus
}
#endif

#endif /* FUEL_X86_VM_H */
