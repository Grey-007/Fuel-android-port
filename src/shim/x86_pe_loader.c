#include "fuel_x86_vm.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

bool fuel_vm_create(FuelX86Vm *vm, FuelAndroidRuntime *host_rt) {
    if (!vm) {
        return false;
    }
    memset(vm, 0, sizeof(*vm));
    vm->mem = calloc(1u, FUEL_VM_SIZE);
    if (!vm->mem) {
        return false;
    }
    vm->mem_size = FUEL_VM_SIZE;
    vm->base_va = FUEL_VM_BASE_VA;
    vm->host_rt = host_rt;
    vm->heap_cursor = FUEL_VM_HEAP_BASE;
    vm->com_cursor = FUEL_VM_COM_BASE;
    vm->fs_base = FUEL_VM_TEB_VA;
    vm->eflags = 0x00000202u;
    vm->reg[4] = FUEL_VM_STACK_TOP; /* ESP */
    vm->tls_next = 1u;
    vm->current_thread = 0u;
    vm->thread_count = 1u;
    vm->threads[0].active = true;
    vm->threads[0].tid = 1002u;

    /* Minimal TEB + PEB structures expected by MSVC 8 CRT */
    bool ok = true;
    fuel_vm_w32(vm, FUEL_VM_TEB_VA + 0x00u, 0xFFFFFFFFu, &ok); /* SEH list sentinel */
    fuel_vm_w32(vm, FUEL_VM_TEB_VA + 0x04u, FUEL_VM_STACK_TOP, &ok);
    fuel_vm_w32(vm, FUEL_VM_TEB_VA + 0x08u, 0x00200000u, &ok);
    fuel_vm_w32(vm, FUEL_VM_TEB_VA + 0x18u, FUEL_VM_TEB_VA, &ok); /* Self pointer */
    fuel_vm_w32(vm, FUEL_VM_TEB_VA + 0x20u, 1001u, &ok);          /* PID */
    fuel_vm_w32(vm, FUEL_VM_TEB_VA + 0x24u, 1002u, &ok);          /* TID */
    fuel_vm_w32(vm, FUEL_VM_TEB_VA + 0x30u, FUEL_VM_PEB_VA, &ok); /* PEB ptr */
    fuel_vm_w32(vm, FUEL_VM_PEB_VA + 0x08u, 0x00400000u, &ok);    /* ImageBaseAddress */
    fuel_vm_w32(vm, FUEL_VM_PEB_VA + 0x18u, 0x01000000u, &ok);    /* ProcessHeap */
    static const char kCmd[] = "\"FUEL.exe\"";
    fuel_vm_write(vm, FUEL_VM_CMD_VA, kCmd, sizeof(kCmd));
    return ok;
}

void fuel_vm_destroy(FuelX86Vm *vm) {
    fuel_vm_reset_handles();
    if (!vm) {
        return;
    }
    free(vm->mem);
    memset(vm, 0, sizeof(*vm));
}

bool fuel_vm_read(const FuelX86Vm *vm, uint32_t va, void *dst, size_t len) {
    if (!vm || !vm->mem || !dst || va < vm->base_va) {
        return false;
    }
    size_t off = (size_t)(va - vm->base_va);
    if (off > vm->mem_size || len > vm->mem_size - off) {
        return false;
    }
    memcpy(dst, vm->mem + off, len);
    return true;
}

bool fuel_vm_write(FuelX86Vm *vm, uint32_t va, const void *src, size_t len) {
    if (!vm || !vm->mem || !src || va < vm->base_va) {
        return false;
    }
    size_t off = (size_t)(va - vm->base_va);
    if (off > vm->mem_size || len > vm->mem_size - off) {
        return false;
    }
    memcpy(vm->mem + off, src, len);
    return true;
}

uint8_t fuel_vm_r8(const FuelX86Vm *vm, uint32_t va, bool *ok) {
    uint8_t v = 0u;
    bool res = fuel_vm_read(vm, va, &v, 1u);
    if (ok) *ok = (*ok && res);
    return v;
}

uint16_t fuel_vm_r16(const FuelX86Vm *vm, uint32_t va, bool *ok) {
    uint8_t b[2] = {0, 0};
    bool res = fuel_vm_read(vm, va, b, 2u);
    if (ok) *ok = (*ok && res);
    return rd_le16(b);
}

uint32_t fuel_vm_r32(const FuelX86Vm *vm, uint32_t va, bool *ok) {
    uint8_t b[4] = {0, 0, 0, 0};
    bool res = fuel_vm_read(vm, va, b, 4u);
    if (ok) *ok = (*ok && res);
    return rd_le32(b);
}

void fuel_vm_w8(FuelX86Vm *vm, uint32_t va, uint8_t v, bool *ok) {
    bool res = fuel_vm_write(vm, va, &v, 1u);
    if (ok) *ok = (*ok && res);
}

void fuel_vm_w16(FuelX86Vm *vm, uint32_t va, uint16_t v, bool *ok) {
    uint8_t b[2] = {(uint8_t)(v & 0xFFu), (uint8_t)((v >> 8) & 0xFFu)};
    bool res = fuel_vm_write(vm, va, b, 2u);
    if (ok) *ok = (*ok && res);
}

void fuel_vm_w32(FuelX86Vm *vm, uint32_t va, uint32_t v, bool *ok) {
    uint8_t b[4] = {
        (uint8_t)(v & 0xFFu),
        (uint8_t)((v >> 8) & 0xFFu),
        (uint8_t)((v >> 16) & 0xFFu),
        (uint8_t)((v >> 24) & 0xFFu)
    };
    bool res = fuel_vm_write(vm, va, b, 4u);
    if (ok) *ok = (*ok && res);
}

#define FUEL_HEAP_MAGIC_USED 0x46485001u
#define FUEL_HEAP_MAGIC_FREE 0x46485000u

uint32_t fuel_vm_alloc_guest(FuelX86Vm *vm, size_t size) {
    if (!vm) {
        return 0u;
    }
    size_t req = size > 0u ? size : 1u;
    size_t aligned = (req + 15u) & ~(size_t)15u;
    if (aligned < 16u) aligned = 16u;
    if (aligned > 0x02000000u) return 0u;

    size_t total = 16u + aligned;
    if (total > (size_t)(FUEL_VM_HEAP_END - vm->heap_cursor)) {
        return 0u;
    }
    uint32_t hdr = vm->heap_cursor;
    vm->heap_cursor += (uint32_t)total;
    bool ok = true;
    fuel_vm_w32(vm, hdr + 0u, FUEL_HEAP_MAGIC_USED, &ok);
    fuel_vm_w32(vm, hdr + 4u, (uint32_t)aligned, &ok);
    fuel_vm_w32(vm, hdr + 8u, (uint32_t)req, &ok);
    fuel_vm_w32(vm, hdr + 12u, 0u, &ok);
    vm->heap_live_bytes += (uint32_t)aligned;
    uint32_t payload_va = hdr + 16u;
    memset(vm->mem + (size_t)(payload_va - vm->base_va), 0, aligned);
    return payload_va;
}

void fuel_vm_free_guest(FuelX86Vm *vm, uint32_t ptr) {
    if (!vm || ptr < FUEL_VM_HEAP_BASE + 16u || ptr >= vm->heap_cursor) {
        return;
    }
    uint32_t hdr = ptr - 16u;
    bool ok = true;
    if (fuel_vm_r32(vm, hdr + 0u, &ok) != FUEL_HEAP_MAGIC_USED || !ok) {
        return;
    }
    uint32_t cap = fuel_vm_r32(vm, hdr + 4u, &ok);
    if (vm->heap_live_bytes >= cap) vm->heap_live_bytes -= cap;
    fuel_vm_w32(vm, hdr + 0u, FUEL_HEAP_MAGIC_FREE, &ok);
    if (hdr + 16u + cap == vm->heap_cursor) {
        vm->heap_cursor = hdr;
    }
}

uint32_t fuel_vm_size_guest(const FuelX86Vm *vm, uint32_t ptr) {
    if (!vm || ptr < FUEL_VM_HEAP_BASE + 16u || ptr >= vm->heap_cursor) {
        return 0u;
    }
    uint32_t hdr = ptr - 16u;
    bool ok = true;
    if (fuel_vm_r32(vm, hdr + 0u, &ok) != FUEL_HEAP_MAGIC_USED || !ok) {
        return 0u;
    }
    return fuel_vm_r32(vm, hdr + 8u, &ok);
}

uint32_t fuel_vm_alloc_com(FuelX86Vm *vm, size_t size) {
    if (!vm) return 0u;
    size_t aligned = (size + 15u) & ~(size_t)15u;
    if (aligned < 16u) aligned = 16u;
    if (aligned > (size_t)(FUEL_VM_COM_END - vm->com_cursor)) {
        return 0u;
    }
    uint32_t ptr = vm->com_cursor;
    vm->com_cursor += (uint32_t)aligned;
    return ptr;
}

static void read_guest_cstr(const FuelX86Vm *vm, uint32_t va, char *out, size_t cap) {
    if (!out || cap == 0u) return;
    out[0] = '\0';
    for (size_t i = 0u; i + 1u < cap; ++i) {
        bool ok = true;
        uint8_t ch = fuel_vm_r8(vm, va + (uint32_t)i, &ok);
        if (!ok || ch == 0u) break;
        out[i] = (char)ch;
        out[i + 1u] = '\0';
    }
}

bool fuel_vm_load_pe32(FuelX86Vm *vm, const char *exe_path) {
    if (!vm || !vm->mem || !exe_path || !*exe_path) {
        return false;
    }
    FILE *fp = fopen(exe_path, "rb");
    if (!fp) {
        return false;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    long fsize_l = ftell(fp);
    if (fsize_l <= 0x200 || fsize_l > (long)(16u * 1024u * 1024u)) {
        fclose(fp);
        return false;
    }
    size_t fsize = (size_t)fsize_l;
    rewind(fp);
    uint8_t *raw = malloc(fsize);
    if (!raw || fread(raw, 1u, fsize, fp) != fsize) {
        free(raw);
        fclose(fp);
        return false;
    }
    fclose(fp);

    if (raw[0] != 'M' || raw[1] != 'Z') {
        free(raw);
        return false;
    }
    uint32_t pe_off = rd_le32(raw + 0x3Cu);
    if ((size_t)pe_off + 24u + 112u > fsize || memcmp(raw + pe_off, "PE\0\0", 4u) != 0) {
        free(raw);
        return false;
    }
    uint16_t machine = rd_le16(raw + pe_off + 4u);
    uint16_t num_sec = rd_le16(raw + pe_off + 6u);
    uint16_t opt_size = rd_le16(raw + pe_off + 20u);
    size_t opt_off = (size_t)pe_off + 24u;
    if (machine != 0x014Cu || rd_le16(raw + opt_off) != 0x010Bu) {
        free(raw);
        return false;
    }

    uint32_t entry_rva = rd_le32(raw + opt_off + 16u);
    uint32_t image_base = rd_le32(raw + opt_off + 28u);
    uint32_t size_headers = rd_le32(raw + opt_off + 60u);
    uint32_t imp_rva = rd_le32(raw + opt_off + 104u);

    if (size_headers > fsize) size_headers = 0x1000u;
    (void)fuel_vm_write(vm, image_base, raw, size_headers);

    size_t sec_off = opt_off + (size_t)opt_size;
    for (uint16_t i = 0u; i < num_sec; ++i) {
        size_t so = sec_off + (size_t)i * 40u;
        if (so + 40u > fsize) break;
        uint32_t vaddr = rd_le32(raw + so + 12u);
        uint32_t rsize = rd_le32(raw + so + 16u);
        uint32_t roff = rd_le32(raw + so + 20u);
        if (roff < fsize && rsize > 0u) {
            size_t copy_n = (roff + rsize <= fsize) ? (size_t)rsize : (fsize - (size_t)roff);
            (void)fuel_vm_write(vm, image_base + vaddr, raw + roff, copy_n);
        }
    }
    free(raw);

    /* Resolve every Import Directory descriptor and bind IAT slots to FUEL_VM_THUNK_BASE+idx */
    vm->import_count = 0u;
    if (imp_rva > 0u) {
        uint32_t desc_va = image_base + imp_rva;
        while (vm->import_count < FUEL_MAX_IAT_IMPORTS) {
            bool ok = true;
            uint32_t oft = fuel_vm_r32(vm, desc_va + 0u, &ok);
            uint32_t name_rva = fuel_vm_r32(vm, desc_va + 12u, &ok);
            uint32_t ft = fuel_vm_r32(vm, desc_va + 16u, &ok);
            if (!ok || (name_rva == 0u && ft == 0u)) {
                break;
            }
            char dll_name[48];
            read_guest_cstr(vm, image_base + name_rva, dll_name, sizeof(dll_name));

            uint32_t thunk_src = image_base + (oft != 0u ? oft : ft);
            uint32_t iat_slot = image_base + ft;
            for (;;) {
                bool tok = true;
                uint32_t entry = fuel_vm_r32(vm, thunk_src, &tok);
                if (!tok || entry == 0u || vm->import_count >= FUEL_MAX_IAT_IMPORTS) {
                    break;
                }
                size_t idx = vm->import_count++;
                FuelVmImport *imp = &vm->imports[idx];
                memset(imp, 0, sizeof(*imp));
                memcpy(imp->dll_name, dll_name, sizeof(imp->dll_name));
                imp->iat_va = iat_slot;
                imp->thunk_va = FUEL_VM_THUNK_BASE + (uint32_t)idx;
                if ((entry & 0x80000000u) != 0u) {
                    imp->ordinal = entry & 0xFFFFu;
                    snprintf(imp->func_name, sizeof(imp->func_name), "ord#%u", imp->ordinal);
                } else {
                    read_guest_cstr(vm, image_base + entry + 2u, imp->func_name, sizeof(imp->func_name));
                }
                fuel_vm_w32(vm, iat_slot, imp->thunk_va, &tok);
                thunk_src += 4u;
                iat_slot += 4u;
            }
            desc_va += 20u;
        }
    }

    /* Push halt return address onto stack so returning cleanly halts VM */
    vm->reg[4] = FUEL_VM_STACK_TOP;
    bool ok = true;
    vm->reg[4] -= 4u;
    fuel_vm_w32(vm, vm->reg[4], FUEL_VM_HALT_RET, &ok);

    vm->image_base = image_base;
    vm->entry_va = image_base + entry_rva;
    vm->eip = vm->entry_va;
    fuel_vm_w32(vm, FUEL_VM_PEB_VA + 0x08u, image_base, &ok);
    vm->loaded = true;
    vm->halted = false;
    return true;
}
