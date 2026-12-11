#include "fuel_x86_vm.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum {
    CF_BIT = (1u << 0),
    PF_BIT = (1u << 2),
    ZF_BIT = (1u << 6),
    SF_BIT = (1u << 7),
    OF_BIT = (1u << 11)
};

static uint32_t parity_flag(uint8_t v) {
    v ^= v >> 4;
    v ^= v >> 2;
    v ^= v >> 1;
    return (v & 1u) == 0u ? PF_BIT : 0u;
}

static void set_szp32(FuelX86Vm *vm, uint32_t res) {
    vm->eflags &= ~(SF_BIT | ZF_BIT | PF_BIT);
    if (res == 0u) vm->eflags |= ZF_BIT;
    if ((res & 0x80000000u) != 0u) vm->eflags |= SF_BIT;
    vm->eflags |= parity_flag((uint8_t)(res & 0xFFu));
}

static void set_szp16(FuelX86Vm *vm, uint16_t res) {
    vm->eflags &= ~(SF_BIT | ZF_BIT | PF_BIT);
    if (res == 0u) vm->eflags |= ZF_BIT;
    if ((res & 0x8000u) != 0u) vm->eflags |= SF_BIT;
    vm->eflags |= parity_flag((uint8_t)(res & 0xFFu));
}

static void set_szp8(FuelX86Vm *vm, uint8_t res) {
    vm->eflags &= ~(SF_BIT | ZF_BIT | PF_BIT);
    if (res == 0u) vm->eflags |= ZF_BIT;
    if ((res & 0x80u) != 0u) vm->eflags |= SF_BIT;
    vm->eflags |= parity_flag(res);
}

static uint32_t alu32(FuelX86Vm *vm, int op, uint32_t a, uint32_t b, bool *writeback) {
    *writeback = true;
    uint32_t res = 0u;
    uint32_t cf_in = (vm->eflags & CF_BIT) ? 1u : 0u;
    bool cf = false, of = false;
    switch (op & 7) {
    case 0: /* ADD */ {
        uint64_t s = (uint64_t)a + (uint64_t)b;
        res = (uint32_t)s;
        cf = (s >> 32) != 0u;
        of = (((a ^ res) & (b ^ res)) & 0x80000000u) != 0u;
        break;
    }
    case 1: /* OR */
        res = a | b;
        break;
    case 2: /* ADC */ {
        uint64_t s = (uint64_t)a + (uint64_t)b + (uint64_t)cf_in;
        res = (uint32_t)s;
        cf = (s >> 32) != 0u;
        of = (((a ^ res) & (b ^ res)) & 0x80000000u) != 0u;
        break;
    }
    case 3: /* SBB */ {
        uint64_t sub = (uint64_t)b + (uint64_t)cf_in;
        res = a - (uint32_t)sub;
        cf = (uint64_t)a < sub;
        of = (((a ^ b) & (a ^ res)) & 0x80000000u) != 0u;
        break;
    }
    case 4: /* AND */
        res = a & b;
        break;
    case 5: /* SUB */
    case 7: /* CMP */
        res = a - b;
        cf = a < b;
        of = (((a ^ b) & (a ^ res)) & 0x80000000u) != 0u;
        if ((op & 7) == 7) *writeback = false;
        break;
    case 6: /* XOR */
        res = a ^ b;
        break;
    }
    vm->eflags &= ~(CF_BIT | OF_BIT);
    if (cf) vm->eflags |= CF_BIT;
    if (of) vm->eflags |= OF_BIT;
    set_szp32(vm, res);
    return res;
}

static uint16_t alu16(FuelX86Vm *vm, int op, uint16_t a, uint16_t b, bool *writeback) {
    *writeback = true;
    uint16_t res = 0u;
    uint32_t cf_in = (vm->eflags & CF_BIT) ? 1u : 0u;
    bool cf = false, of = false;
    switch (op & 7) {
    case 0: { uint32_t s = (uint32_t)a + b; res = (uint16_t)s; cf = (s >> 16) != 0u; of = (((a ^ res) & (b ^ res)) & 0x8000u) != 0u; break; }
    case 1: res = a | b; break;
    case 2: { uint32_t s = (uint32_t)a + b + cf_in; res = (uint16_t)s; cf = (s >> 16) != 0u; of = (((a ^ res) & (b ^ res)) & 0x8000u) != 0u; break; }
    case 3: { uint32_t sub = (uint32_t)b + cf_in; res = a - (uint16_t)sub; cf = (uint32_t)a < sub; of = (((a ^ b) & (a ^ res)) & 0x8000u) != 0u; break; }
    case 4: res = a & b; break;
    case 5: case 7: res = a - b; cf = a < b; of = (((a ^ b) & (a ^ res)) & 0x8000u) != 0u; if ((op & 7) == 7) *writeback = false; break;
    case 6: res = a ^ b; break;
    }
    vm->eflags &= ~(CF_BIT | OF_BIT);
    if (cf) vm->eflags |= CF_BIT;
    if (of) vm->eflags |= OF_BIT;
    set_szp16(vm, res);
    return res;
}

static uint32_t alu_w(FuelX86Vm *vm, bool is_16, int op, uint32_t a, uint32_t b, bool *wb) {
    if (is_16) return (uint32_t)alu16(vm, op, (uint16_t)a, (uint16_t)b, wb);
    return alu32(vm, op, a, b, wb);
}

static uint8_t alu8(FuelX86Vm *vm, int op, uint8_t a, uint8_t b, bool *writeback) {
    *writeback = true;
    uint8_t res = 0u;
    uint32_t cf_in = (vm->eflags & CF_BIT) ? 1u : 0u;
    bool cf = false, of = false;
    switch (op & 7) {
    case 0: { uint16_t s = (uint16_t)a + b; res = (uint8_t)s; cf = (s >> 8) != 0u; of = (((a ^ res) & (b ^ res)) & 0x80u) != 0u; break; }
    case 1: res = a | b; break;
    case 2: { uint16_t s = (uint16_t)a + b + cf_in; res = (uint8_t)s; cf = (s >> 8) != 0u; of = (((a ^ res) & (b ^ res)) & 0x80u) != 0u; break; }
    case 3: { uint16_t s = (uint16_t)b + cf_in; res = a - (uint8_t)s; cf = (uint16_t)a < s; of = (((a ^ b) & (a ^ res)) & 0x80u) != 0u; break; }
    case 4: res = a & b; break;
    case 5: case 7: res = a - b; cf = a < b; of = (((a ^ b) & (a ^ res)) & 0x80u) != 0u; if ((op & 7) == 7) *writeback = false; break;
    case 6: res = a ^ b; break;
    }
    vm->eflags &= ~(CF_BIT | OF_BIT);
    if (cf) vm->eflags |= CF_BIT;
    if (of) vm->eflags |= OF_BIT;
    set_szp8(vm, res);
    return res;
}

static bool eval_cc(const FuelX86Vm *vm, int cc) {
    bool cf = (vm->eflags & CF_BIT) != 0u;
    bool zf = (vm->eflags & ZF_BIT) != 0u;
    bool sf = (vm->eflags & SF_BIT) != 0u;
    bool of = (vm->eflags & OF_BIT) != 0u;
    bool pf = (vm->eflags & PF_BIT) != 0u;
    switch (cc & 0xF) {
    case 0x0: return of;
    case 0x1: return !of;
    case 0x2: return cf;
    case 0x3: return !cf;
    case 0x4: return zf;
    case 0x5: return !zf;
    case 0x6: return cf || zf;
    case 0x7: return !cf && !zf;
    case 0x8: return sf;
    case 0x9: return !sf;
    case 0xA: return pf;
    case 0xB: return !pf;
    case 0xC: return sf != of;
    case 0xD: return sf == of;
    case 0xE: return zf || (sf != of);
    case 0xF: return !zf && (sf == of);
    }
    return false;
}

static uint32_t fetch8(FuelX86Vm *vm, bool *ok) {
    uint8_t v = fuel_vm_r8(vm, vm->eip, ok);
    vm->eip += 1u;
    return v;
}

static uint16_t fetch16(FuelX86Vm *vm, bool *ok) {
    uint16_t v = fuel_vm_r16(vm, vm->eip, ok);
    vm->eip += 2u;
    return v;
}

static uint32_t fetch32(FuelX86Vm *vm, bool *ok) {
    uint32_t v = fuel_vm_r32(vm, vm->eip, ok);
    vm->eip += 4u;
    return v;
}

static void push32(FuelX86Vm *vm, uint32_t v, bool *ok) {
    vm->reg[4] -= 4u;
    fuel_vm_w32(vm, vm->reg[4], v, ok);
}

static uint32_t pop32(FuelX86Vm *vm, bool *ok) {
    uint32_t v = fuel_vm_r32(vm, vm->reg[4], ok);
    vm->reg[4] += 4u;
    return v;
}

static uint32_t get_reg8(const FuelX86Vm *vm, int idx) {
    int r = idx & 3;
    return (idx & 4) ? ((vm->reg[r] >> 8) & 0xFFu) : (vm->reg[r] & 0xFFu);
}

static void set_reg8(FuelX86Vm *vm, int idx, uint8_t v) {
    int r = idx & 3;
    if (idx & 4) {
        vm->reg[r] = (vm->reg[r] & 0xFFFF00FFu) | ((uint32_t)v << 8);
    } else {
        vm->reg[r] = (vm->reg[r] & 0xFFFFFF00u) | (uint32_t)v;
    }
}

typedef struct ModRmTarget {
    bool is_reg;
    uint8_t reg_field;
    uint8_t rm_idx;
    uint32_t ea;
} ModRmTarget;

static ModRmTarget decode_modrm(FuelX86Vm *vm, bool use_fs, bool *ok) {
    ModRmTarget t;
    memset(&t, 0, sizeof(t));
    uint8_t modrm = (uint8_t)fetch8(vm, ok);
    uint8_t mod = (modrm >> 6) & 3u;
    t.reg_field = (modrm >> 3) & 7u;
    uint8_t rm = modrm & 7u;
    t.rm_idx = rm;

    if (mod == 3u) {
        t.is_reg = true;
        return t;
    }

    uint32_t addr = 0u;
    if (rm == 4u) {
        uint8_t sib = (uint8_t)fetch8(vm, ok);
        uint8_t scale = (sib >> 6) & 3u;
        uint8_t idx = (sib >> 3) & 7u;
        uint8_t base = sib & 7u;
        if (base == 5u && mod == 0u) {
            addr = fetch32(vm, ok);
        } else {
            addr = vm->reg[base];
        }
        if (idx != 4u) {
            addr += (vm->reg[idx] << scale);
        }
    } else if (rm == 5u && mod == 0u) {
        addr = fetch32(vm, ok);
    } else {
        addr = vm->reg[rm];
    }

    if (mod == 1u) {
        int8_t d8 = (int8_t)fetch8(vm, ok);
        addr += (uint32_t)(int32_t)d8;
    } else if (mod == 2u) {
        addr += fetch32(vm, ok);
    }

    if (use_fs) {
        addr += vm->fs_base;
    }
    t.ea = addr;
    return t;
}

static uint32_t read_rm32(const FuelX86Vm *vm, const ModRmTarget *t, bool is_16, bool *ok) {
    if (t->is_reg) {
        return is_16 ? (vm->reg[t->rm_idx] & 0xFFFFu) : vm->reg[t->rm_idx];
    }
    return is_16 ? (uint32_t)fuel_vm_r16(vm, t->ea, ok) : fuel_vm_r32(vm, t->ea, ok);
}

static void write_rm32(FuelX86Vm *vm, const ModRmTarget *t, uint32_t v, bool is_16, bool *ok) {
    if (t->is_reg) {
        if (is_16) {
            vm->reg[t->rm_idx] = (vm->reg[t->rm_idx] & 0xFFFF0000u) | (v & 0xFFFFu);
        } else {
            vm->reg[t->rm_idx] = v;
        }
    } else {
        if (is_16) {
            fuel_vm_w16(vm, t->ea, (uint16_t)(v & 0xFFFFu), ok);
        } else {
            fuel_vm_w32(vm, t->ea, v, ok);
        }
    }
}

static uint8_t read_rm8(const FuelX86Vm *vm, const ModRmTarget *t, bool *ok) {
    return t->is_reg ? (uint8_t)get_reg8(vm, t->rm_idx) : fuel_vm_r8(vm, t->ea, ok);
}

static void write_rm8(FuelX86Vm *vm, const ModRmTarget *t, uint8_t v, bool *ok) {
    if (t->is_reg) {
        set_reg8(vm, t->rm_idx, v);
    } else {
        fuel_vm_w8(vm, t->ea, v, ok);
    }
}

static uint32_t shift32(FuelX86Vm *vm, int op, uint32_t v, uint32_t cnt) {
    cnt &= 31u;
    if (cnt == 0u) return v;
    bool cf = false;
    uint32_t res = v;
    switch (op & 7) {
    case 4: /* SHL */
        cf = ((v >> (32u - cnt)) & 1u) != 0u;
        res = v << cnt;
        break;
    case 5: /* SHR */
        cf = ((v >> (cnt - 1u)) & 1u) != 0u;
        res = v >> cnt;
        break;
    case 7: /* SAR */
        cf = ((((int32_t)v) >> (cnt - 1u)) & 1) != 0;
        res = (uint32_t)(((int32_t)v) >> cnt);
        break;
    case 0: /* ROL */
        res = (v << cnt) | (v >> (32u - cnt));
        cf = (res & 1u) != 0u;
        break;
    case 1: /* ROR */
        res = (v >> cnt) | (v << (32u - cnt));
        cf = (res & 0x80000000u) != 0u;
        break;
    default:
        break;
    }
    vm->eflags &= ~CF_BIT;
    if (cf) vm->eflags |= CF_BIT;
    set_szp32(vm, res);
    return res;
}

static void fpu_push(FuelX86Vm *vm, double v) {
    vm->fpu_top = (vm->fpu_top - 1) & 7;
    vm->fpu_st[vm->fpu_top] = v;
}

static double fpu_pop(FuelX86Vm *vm) {
    double v = vm->fpu_st[vm->fpu_top];
    vm->fpu_top = (vm->fpu_top + 1) & 7;
    return v;
}

static float rd_f32_guest(const FuelX86Vm *vm, uint32_t va, bool *ok) {
    uint32_t u = fuel_vm_r32(vm, va, ok);
    float f = 0.0f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static double rd_f64_guest(const FuelX86Vm *vm, uint32_t va, bool *ok) {
    uint32_t lo = fuel_vm_r32(vm, va, ok);
    uint32_t hi = fuel_vm_r32(vm, va + 4u, ok);
    uint64_t u = ((uint64_t)hi << 32) | (uint64_t)lo;
    double d = 0.0;
    memcpy(&d, &u, sizeof(d));
    return d;
}

static void wr_f32_guest(FuelX86Vm *vm, uint32_t va, float f, bool *ok) {
    uint32_t u = 0u;
    memcpy(&u, &f, sizeof(u));
    fuel_vm_w32(vm, va, u, ok);
}

static void wr_f64_guest(FuelX86Vm *vm, uint32_t va, double d, bool *ok) {
    uint64_t u = 0u;
    memcpy(&u, &d, sizeof(u));
    fuel_vm_w32(vm, va, (uint32_t)(u & 0xFFFFFFFFu), ok);
    fuel_vm_w32(vm, va + 4u, (uint32_t)(u >> 32), ok);
}

typedef struct VmOpenFileSlot {
    bool in_use;
    FILE *fp;
    const uint8_t *vbuf;
    uint32_t vpos;
    uint32_t size;
} VmOpenFileSlot;

static VmOpenFileSlot g_vm_files[32];

/* Clean default FUEL PC config.opt binary image (14 little-endian uint32 fields = 56 bytes) */
static const uint8_t kVirtualConfigOpt[56] = {
    1,0,0,0,    /* Version = 1 */
    0,0,0,0,    /* VideoResolution index = 0 (first enumerated mode, 1280x720) */
    0,0,0,0,    /* VideoMode = 0 */
    0,0,0,0,    /* VideoAdapter = 0 */
    0,0,0,0,    /* VideoMultisample = 0 */
    0,0,0,0,    /* VideoAnisotropic = 0 */
    1,0,0,0,    /* VideoHDRI = 1 */
    1,0,0,0,    /* VideoTextureQuality = 1 */
    1,0,0,0,    /* VideoTextureFiltering = 1 */
    0,0,0,0,    /* InvertYAxis = 0 */
    50,0,0,0,   /* MouseSensitivity = 50 */
    50,0,0,0,   /* PadsSensitivity = 50 */
    1,0,0,0,    /* NbPlayer = 1 */
    0x09,0x04,0,0 /* UserLanguageID = 0x0409 (en-US) */
};

void fuel_vm_reset_handles(void) {
    for (uint32_t i = 0u; i < 32u; ++i) {
        if (g_vm_files[i].in_use && g_vm_files[i].fp) {
            fclose(g_vm_files[i].fp);
        }
        g_vm_files[i].in_use = false;
        g_vm_files[i].fp = NULL;
        g_vm_files[i].vbuf = NULL;
        g_vm_files[i].vpos = 0u;
        g_vm_files[i].size = 0u;
    }
}

static bool guest_path_exists(const FuelX86Vm *vm, const char *win_path) {
    if (!win_path || !*win_path) return false;
    const char *rel = win_path;
    if (strlen(rel) >= 8 && (strncmp(rel, "C:\\FUEL\\", 8) == 0 || strncmp(rel, "c:\\fuel\\", 8) == 0)) {
        rel += 8;
    } else if (strlen(rel) >= 3 && rel[1] == ':' && (rel[2] == '\\' || rel[2] == '/')) {
        rel += 3;
    }
    if (*rel == '\0') return true;
    const char *root = (vm && vm->host_rt && vm->host_rt->asset_root[0]) ? vm->host_rt->asset_root : ".";
    char resolved[1024];
    if (!fuel_resolve_asset_path(root, rel, resolved, sizeof(resolved))) {
        return false;
    }
    FILE *fp = fopen(resolved, "rb");
    if (!fp) return false;
    fclose(fp);
    return true;
}

static uint32_t open_guest_file_readonly(const FuelX86Vm *vm, const char *win_path) {
    if (!win_path || !*win_path) {
        return 0xFFFFFFFFu;
    }
    if (strstr(win_path, "config.opt") != NULL) {
        for (uint32_t i = 0u; i < 32u; ++i) {
            if (!g_vm_files[i].in_use) {
                g_vm_files[i].in_use = true;
                g_vm_files[i].fp = NULL;
                g_vm_files[i].vbuf = kVirtualConfigOpt;
                g_vm_files[i].vpos = 0u;
                g_vm_files[i].size = (uint32_t)sizeof(kVirtualConfigOpt);
                return 0x100u + i;
            }
        }
        return 0xFFFFFFFFu;
    }
    const char *rel = win_path;
    if (strlen(rel) >= 8 && (strncmp(rel, "C:\\FUEL\\", 8) == 0 || strncmp(rel, "c:\\fuel\\", 8) == 0)) {
        rel += 8;
    } else if (strlen(rel) >= 3 && rel[1] == ':' && (rel[2] == '\\' || rel[2] == '/')) {
        rel += 3;
    }
    const char *root = (vm && vm->host_rt && vm->host_rt->asset_root[0]) ? vm->host_rt->asset_root : ".";
    char resolved[1024];
    if (!fuel_resolve_asset_path(root, rel, resolved, sizeof(resolved))) {
        return 0xFFFFFFFFu;
    }
    FILE *fp = fopen(resolved, "rb");
    if (!fp) {
        return 0xFFFFFFFFu;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return 0xFFFFFFFFu;
    }
    long sz = ftell(fp);
    rewind(fp);
    for (uint32_t i = 0u; i < 32u; ++i) {
        if (!g_vm_files[i].in_use) {
            g_vm_files[i].in_use = true;
            g_vm_files[i].fp = fp;
            g_vm_files[i].size = sz >= 0 ? (uint32_t)sz : 0u;
            return 0x100u + i;
        }
    }
    fclose(fp);
    return 0xFFFFFFFFu;
}

static void wr_utf16_str(FuelX86Vm *vm, uint32_t va, const char *s, uint32_t cap_wchars, bool *ok) {
    uint32_t i = 0u;
    for (; s[i] != '\0' && i + 1u < cap_wchars; ++i) {
        fuel_vm_w16(vm, va + i * 2u, (uint16_t)(uint8_t)s[i], ok);
    }
    if (cap_wchars > 0u) fuel_vm_w16(vm, va + i * 2u, 0u, ok);
}

static void rd_guest_ascii(const FuelX86Vm *vm, uint32_t va, char *out, size_t cap) {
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

static void rd_guest_wstr_ascii(const FuelX86Vm *vm, uint32_t va, char *out, size_t cap) {
    if (!out || cap == 0u) return;
    out[0] = '\0';
    for (size_t i = 0u; i + 1u < cap; ++i) {
        bool ok = true;
        uint16_t ch = fuel_vm_r16(vm, va + (uint32_t)i * 2u, &ok);
        if (!ok || ch == 0u) break;
        out[i] = (char)(ch & 0x7Fu);
        out[i + 1u] = '\0';
    }
}

static void vm_switch_next_thread(FuelX86Vm *vm) {
    if (!vm || vm->thread_count <= 1u) return;
    uint32_t cur = vm->current_thread;
    FuelVmThread *ct = &vm->threads[cur];
    memcpy(ct->reg, vm->reg, sizeof(vm->reg));
    ct->eip = vm->eip;
    ct->eflags = vm->eflags;
    ct->fs_base = vm->fs_base;
    memcpy(ct->fpu_st, vm->fpu_st, sizeof(vm->fpu_st));
    ct->fpu_top = vm->fpu_top;
    memcpy(ct->xmm, vm->xmm, sizeof(vm->xmm));

    for (uint32_t off = 1u; off < FUEL_MAX_VM_THREADS; ++off) {
        uint32_t nxt = (cur + off) % FUEL_MAX_VM_THREADS;
        FuelVmThread *nt = &vm->threads[nxt];
        if (nt->active && !nt->exited) {
            memcpy(vm->reg, nt->reg, sizeof(vm->reg));
            vm->eip = nt->eip;
            vm->eflags = nt->eflags;
            vm->fs_base = nt->fs_base;
            memcpy(vm->fpu_st, nt->fpu_st, sizeof(vm->fpu_st));
            vm->fpu_top = nt->fpu_top;
            memcpy(vm->xmm, nt->xmm, sizeof(vm->xmm));
            vm->current_thread = nxt;
            return;
        }
    }
}

bool fuel_win32_hle_dispatch(FuelX86Vm *vm, size_t import_idx) {
    if (!vm || import_idx >= vm->import_count) {
        return false;
    }
    FuelVmImport *imp = &vm->imports[import_idx];
    imp->call_count++;
    vm->win32_calls++;
    const char *raw_fn = imp->func_name;
    if (strcmp(raw_fn, "TlsGetValue") != 0 && strcmp(raw_fn, "GetLastError") != 0
        && strcmp(raw_fn, "SetLastError") != 0 && strcmp(raw_fn, "EnterCriticalSection") != 0
        && strcmp(raw_fn, "LeaveCriticalSection") != 0) {
        vm->call_ring[vm->call_ring_pos & 15u] = (uint16_t)import_idx;
        vm->call_ring_pos++;
    }

    bool ok = true;
    uint32_t ret_va = pop32(vm, &ok);
#ifdef FUEL_TRACE_WIN32
    if (vm->steps_executed >= 622500000u && strcmp(raw_fn, "TlsGetValue") != 0
        && strcmp(raw_fn, "GetLastError") != 0 && strcmp(raw_fn, "SetLastError") != 0
        && strcmp(raw_fn, "EnterCriticalSection") != 0 && strcmp(raw_fn, "LeaveCriticalSection") != 0
        && strcmp(raw_fn, "HeapFree") != 0 && strcmp(raw_fn, "HeapAlloc") != 0
        && strcmp(raw_fn, "HeapReAlloc") != 0 && strcmp(raw_fn, "GlobalMemoryStatus") != 0
        && strcmp(raw_fn, "SetEvent") != 0 && strcmp(raw_fn, "ResetEvent") != 0
        && strcmp(raw_fn, "Sleep") != 0 && strcmp(raw_fn, "WaitForSingleObject") != 0) {
        fprintf(stderr, "[TRACE %llu] %s!%s from 0x%08x\n", (unsigned long long)vm->steps_executed, imp->dll_name, raw_fn, ret_va);
    }
#endif
    uint32_t esp = vm->reg[4];
    uint32_t arg0 = fuel_vm_r32(vm, esp + 0u, &ok);
    uint32_t arg1 = fuel_vm_r32(vm, esp + 4u, &ok);
    uint32_t arg2 = fuel_vm_r32(vm, esp + 8u, &ok);
    const char *fn = imp->func_name;

    if (strcmp(fn, "GetSystemTimeAsFileTime") == 0) {
        /* LPFILETIME lpSystemTimeAsFileTime (stdcall 1 arg) */
        fuel_vm_w32(vm, arg0 + 0u, 0x12345678u, &ok);
        fuel_vm_w32(vm, arg0 + 4u, 0x01DB5000u, &ok);
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetCurrentProcessId") == 0) {
        vm->reg[0] = 1001u;
    } else if (strcmp(fn, "GetCurrentThreadId") == 0) {
        vm->reg[0] = 1002u;
    } else if (strcmp(fn, "GetTickCount") == 0) {
        vm->reg[0] = (uint32_t)fuel_monotonic_ms();
    } else if (strcmp(fn, "QueryPerformanceCounter") == 0) {
        uint64_t ms = fuel_monotonic_ms() * 1000ULL;
        fuel_vm_w32(vm, arg0 + 0u, (uint32_t)(ms & 0xFFFFFFFFu), &ok);
        fuel_vm_w32(vm, arg0 + 4u, (uint32_t)(ms >> 32), &ok);
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "QueryPerformanceFrequency") == 0) {
        fuel_vm_w32(vm, arg0 + 0u, 1000000u, &ok);
        fuel_vm_w32(vm, arg0 + 4u, 0u, &ok);
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetVersionExA") == 0) {
        /* OSVERSIONINFOA: Windows XP SP3 = 5.1 build 2600 */
        fuel_vm_w32(vm, arg0 + 4u, 5u, &ok);
        fuel_vm_w32(vm, arg0 + 8u, 1u, &ok);
        fuel_vm_w32(vm, arg0 + 12u, 2600u, &ok);
        fuel_vm_w32(vm, arg0 + 16u, 2u, &ok);
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "HeapCreate") == 0) {
        vm->reg[0] = 0x01000000u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "GetProcessHeap") == 0) {
        vm->reg[0] = 0x01000000u;
    } else if (strcmp(fn, "HeapAlloc") == 0) {
        /* HeapAlloc(hHeap, dwFlags, dwBytes) */
        uint32_t ptr = fuel_vm_alloc_guest(vm, arg2);
        if ((arg1 & 8u) != 0u && ptr != 0u) {
            uint8_t zero = 0u;
            for (uint32_t z = 0u; z < arg2 && z < (4u * 1024u * 1024u); ++z) {
                fuel_vm_w8(vm, ptr + z, zero, &ok);
            }
        }
        vm->reg[0] = ptr;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "HeapFree") == 0) {
        fuel_vm_free_guest(vm, arg2);
        vm->reg[0] = 1u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "HeapSize") == 0) {
        uint32_t sz = fuel_vm_size_guest(vm, arg2);
        vm->reg[0] = sz > 0u ? sz : 256u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "VirtualAlloc") == 0) {
        uint32_t ptr = (arg0 != 0u) ? arg0 : fuel_vm_alloc_guest(vm, arg1);
        vm->reg[0] = ptr;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "VirtualFree") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "TlsAlloc") == 0) {
        uint32_t slot = vm->tls_next < FUEL_MAX_TLS_SLOTS ? vm->tls_next++ : 0xFFFFFFFFu;
        vm->reg[0] = slot;
    } else if (strcmp(fn, "TlsSetValue") == 0) {
        if (arg0 < FUEL_MAX_TLS_SLOTS) vm->tls_values[arg0] = arg1;
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "TlsGetValue") == 0) {
        vm->reg[0] = (arg0 < FUEL_MAX_TLS_SLOTS) ? vm->tls_values[arg0] : 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "FlsAlloc") == 0) {
        uint32_t slot = vm->tls_next < FUEL_MAX_TLS_SLOTS ? vm->tls_next++ : 0xFFFFFFFFu;
        vm->reg[0] = slot;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "FlsSetValue") == 0) {
        if (arg0 < FUEL_MAX_TLS_SLOTS) vm->tls_values[arg0] = arg1;
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "FlsGetValue") == 0) {
        vm->reg[0] = (arg0 < FUEL_MAX_TLS_SLOTS) ? vm->tls_values[arg0] : 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "EncodePointer") == 0 || strcmp(fn, "DecodePointer") == 0) {
        vm->reg[0] = arg0;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "InitializeCriticalSectionAndSpinCount") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "InitializeCriticalSection") == 0
               || strcmp(fn, "EnterCriticalSection") == 0
               || strcmp(fn, "LeaveCriticalSection") == 0
               || strcmp(fn, "DeleteCriticalSection") == 0) {
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetModuleHandleA") == 0 || strcmp(fn, "GetModuleHandleW") == 0) {
        if (arg0 == 0u) {
            vm->reg[0] = vm->image_base;
        } else {
            char mod[64];
            if (fn[15] == 'W') rd_guest_wstr_ascii(vm, arg0, mod, sizeof(mod));
            else rd_guest_ascii(vm, arg0, mod, sizeof(mod));
            if (strstr(mod, "kernel32") || strstr(mod, "KERNEL32")) vm->reg[0] = 0x7C800000u;
            else vm->reg[0] = 0x70000000u;
        }
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "LoadLibraryA") == 0 || strcmp(fn, "LoadLibraryW") == 0
               || strcmp(fn, "LoadLibraryExA") == 0 || strcmp(fn, "LoadLibraryExW") == 0) {
        char mod[64];
        size_t sl = strlen(fn);
        if (fn[sl - 1u] == 'W') rd_guest_wstr_ascii(vm, arg0, mod, sizeof(mod));
        else rd_guest_ascii(vm, arg0, mod, sizeof(mod));
        snprintf(vm->last_dll_loaded, sizeof(vm->last_dll_loaded), "%s", mod);
#ifdef FUEL_TRACE_WIN32
        fprintf(stderr, "[TRACE %llu] %s(\"%s\") from 0x%08x\n", (unsigned long long)vm->steps_executed, fn, mod, ret_va);
#endif
        if (strstr(mod, "d3d9") || strstr(mod, "D3D9")) vm->reg[0] = 0x7D3D9000u;
        else if (strstr(mod, "xlive") || strstr(mod, "XLIVE")) vm->reg[0] = 0x784C0000u;
        else if (strstr(mod, "bink") || strstr(mod, "BINK")) vm->reg[0] = 0x7B140000u;
        else if (strstr(mod, "xinput") || strstr(mod, "XINPUT")) vm->reg[0] = 0x7A140000u;
        else vm->reg[0] = 0x71000000u;
        vm->reg[4] += (strstr(fn, "Ex") != NULL) ? 12u : 4u;
    } else if (strcmp(fn, "FreeLibrary") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetProcAddress") == 0) {
        vm->reg[0] = 0u;
        if (arg1 > 0xFFFFu) {
            char proc[64];
            rd_guest_ascii(vm, arg1, proc, sizeof(proc));
            snprintf(vm->last_proc_probe, sizeof(vm->last_proc_probe), "%s", proc);
#ifdef FUEL_TRACE_WIN32
            fprintf(stderr, "[TRACE %llu] GetProcAddress(0x%08x, \"%s\") from 0x%08x\n",
                (unsigned long long)vm->steps_executed, arg0, proc, ret_va);
#endif
            if (strcmp(proc, "Direct3DCreate9") == 0
                || strcmp(proc, "SHGetFolderPathA") == 0
                || strcmp(proc, "SHGetFolderPathW") == 0
                || strcmp(proc, "SHGetSpecialFolderPathA") == 0
                || strcmp(proc, "SHGetSpecialFolderPathW") == 0
                || strcmp(proc, "XInputGetState") == 0
                || strcmp(proc, "XInputSetState") == 0
                || strcmp(proc, "XInputGetCapabilities") == 0
                || strcmp(proc, "GlobalMemoryStatusEx") == 0
                || strcmp(proc, "IsDebuggerPresent") == 0) {
                /* Register or reuse dynamic IAT thunk */
                size_t found = vm->import_count;
                for (size_t i = 0u; i < vm->import_count; ++i) {
                    if (strcmp(vm->imports[i].func_name, proc) == 0) {
                        found = i;
                        break;
                    }
                }
                if (found == vm->import_count && vm->import_count < FUEL_MAX_IAT_IMPORTS) {
                    FuelVmImport *di = &vm->imports[vm->import_count];
                    memset(di, 0, sizeof(*di));
                    snprintf(di->dll_name, sizeof(di->dll_name), "dynamic");
                    snprintf(di->func_name, sizeof(di->func_name), "%s", proc);
                    di->thunk_va = FUEL_VM_THUNK_BASE + (uint32_t)vm->import_count;
                    vm->import_count++;
                }
                if (found < vm->import_count) vm->reg[0] = vm->imports[found].thunk_va;
            }
        }
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetCommandLineA") == 0) {
        vm->reg[0] = FUEL_VM_CMD_VA;
    } else if (strcmp(fn, "GetStartupInfoA") == 0) {
        uint8_t zero = 0u;
        for (uint32_t i = 0u; i < 68u; ++i) fuel_vm_w8(vm, arg0 + i, zero, &ok);
        fuel_vm_w32(vm, arg0, 68u, &ok);
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetACP") == 0 || strcmp(fn, "GetOEMCP") == 0) {
        vm->reg[0] = 1252u;
    } else if (strcmp(fn, "GetCPInfo") == 0) {
        fuel_vm_w32(vm, arg1 + 0u, 1u, &ok);
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetStdHandle") == 0) {
        vm->reg[0] = (arg0 == 0xFFFFFFF6u) ? 0x10u : 0x14u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetFileType") == 0) {
        vm->reg[0] = 2u; /* FILE_TYPE_CHAR */
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetLastError") == 0) {
        vm->reg[0] = vm->last_error;
    } else if (strcmp(fn, "SetLastError") == 0 || strcmp(fn, "SetHandleCount") == 0) {
        if (strcmp(fn, "SetLastError") == 0) vm->last_error = arg0;
        else vm->reg[0] = arg0;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetEnvironmentStrings") == 0 || strcmp(fn, "GetEnvironmentStringsW") == 0) {
        uint32_t env_ptr = fuel_vm_alloc_guest(vm, 16u);
        fuel_vm_w32(vm, env_ptr, 0u, &ok);
        vm->reg[0] = env_ptr;
    } else if (strcmp(fn, "FreeEnvironmentStringsA") == 0 || strcmp(fn, "FreeEnvironmentStringsW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "WideCharToMultiByte") == 0) {
        uint32_t wstr = arg2;
        uint32_t wlen = fuel_vm_r32(vm, esp + 12u, &ok);
        uint32_t dst = fuel_vm_r32(vm, esp + 16u, &ok);
        uint32_t dst_cap = fuel_vm_r32(vm, esp + 20u, &ok);
        uint32_t n = 0u;
        while ((wlen == 0xFFFFFFFFu || n < wlen) && n < 2048u) {
            uint16_t wc = fuel_vm_r16(vm, wstr + n * 2u, &ok);
            if (dst != 0u && n < dst_cap) {
                fuel_vm_w8(vm, dst + n, (uint8_t)(wc & 0xFFu), &ok);
            }
            n++;
            if (wlen == 0xFFFFFFFFu && wc == 0u) break;
        }
        vm->reg[0] = n;
        vm->reg[4] += 32u;
    } else if (strcmp(fn, "MultiByteToWideChar") == 0) {
        uint32_t src = arg2;
        uint32_t slen = fuel_vm_r32(vm, esp + 12u, &ok);
        uint32_t dst = fuel_vm_r32(vm, esp + 16u, &ok);
        uint32_t dst_cap = fuel_vm_r32(vm, esp + 20u, &ok);
        uint32_t n = 0u;
        while ((slen == 0xFFFFFFFFu || n < slen) && n < 2048u) {
            uint8_t ch = fuel_vm_r8(vm, src + n, &ok);
            if (dst != 0u && n < dst_cap) {
                fuel_vm_w16(vm, dst + n * 2u, (uint16_t)ch, &ok);
            }
            n++;
            if (slen == 0xFFFFFFFFu && ch == 0u) break;
        }
        vm->reg[0] = n;
        vm->reg[4] += 24u;
    } else if (strcmp(fn, "GetStringTypeW") == 0 || strcmp(fn, "GetStringTypeA") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "LCMapStringW") == 0 || strcmp(fn, "LCMapStringA") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 24u;
    } else if (strcmp(fn, "InterlockedIncrement") == 0) {
        uint32_t v = fuel_vm_r32(vm, arg0, &ok) + 1u;
        fuel_vm_w32(vm, arg0, v, &ok);
        vm->reg[0] = v;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "InterlockedDecrement") == 0) {
        uint32_t v = fuel_vm_r32(vm, arg0, &ok) - 1u;
        fuel_vm_w32(vm, arg0, v, &ok);
        vm->reg[0] = v;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "InterlockedExchange") == 0) {
        uint32_t oldv = fuel_vm_r32(vm, arg0, &ok);
        fuel_vm_w32(vm, arg0, arg1, &ok);
        vm->reg[0] = oldv;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "InterlockedCompareExchange") == 0) {
        uint32_t cur = fuel_vm_r32(vm, arg0, &ok);
        if (cur == arg2) fuel_vm_w32(vm, arg0, arg1, &ok);
        vm->reg[0] = cur;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "Sleep") == 0) {
        if (vm->thread_count > 1u) vm->yield_requested = true;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetModuleFileNameA") == 0) {
        static const char kExe[] = "C:\\FUEL\\FUEL.exe";
        uint32_t cap = arg2 > 0u ? arg2 : 1u;
        size_t copy_n = strlen(kExe);
        if (copy_n + 1u > cap) copy_n = cap - 1u;
        fuel_vm_write(vm, arg1, kExe, copy_n);
        fuel_vm_w8(vm, arg1 + (uint32_t)copy_n, 0u, &ok);
        vm->reg[0] = (uint32_t)copy_n;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "HeapReAlloc") == 0) {
        uint32_t bytes = fuel_vm_r32(vm, esp + 12u, &ok);
        uint32_t old_sz = (arg2 != 0u) ? fuel_vm_size_guest(vm, arg2) : 0u;
        if ((arg1 & 0x10u) != 0u) { /* HEAP_REALLOC_IN_PLACE_ONLY */
            uint32_t hdr = (arg2 >= FUEL_VM_HEAP_BASE + 16u && arg2 < vm->heap_cursor) ? (arg2 - 16u) : 0u;
            uint32_t cap = (hdr != 0u && fuel_vm_r32(vm, hdr, &ok) == 0x46485001u) ? fuel_vm_r32(vm, hdr + 4u, &ok) : 0u;
            if (hdr != 0u && bytes <= cap) {
                fuel_vm_w32(vm, hdr + 8u, bytes, &ok);
                vm->reg[0] = arg2;
            } else {
                vm->reg[0] = 0u; /* Fail cleanly without freeing arg2! */
            }
            vm->reg[4] += 16u;
        } else {
            uint32_t nptr = fuel_vm_alloc_guest(vm, bytes);
            if (arg2 != 0u && nptr != 0u) {
                uint8_t tmp[512];
                size_t copy_n = (old_sz > 0u && old_sz < bytes) ? old_sz : bytes;
                size_t left = copy_n < (4u * 1024u * 1024u) ? copy_n : (4u * 1024u * 1024u);
                uint32_t off = 0u;
                while (left > 0u) {
                    size_t chunk = left > sizeof(tmp) ? sizeof(tmp) : left;
                    if (!fuel_vm_read(vm, arg2 + off, tmp, chunk)) break;
                    fuel_vm_write(vm, nptr + off, tmp, chunk);
                    off += (uint32_t)chunk;
                    left -= chunk;
                }
                fuel_vm_free_guest(vm, arg2);
            }
            vm->reg[0] = nptr;
            vm->reg[4] += 16u;
        }
    } else if (strcmp(fn, "IsProcessorFeaturePresent") == 0) {
        vm->reg[0] = (arg0 == 10u) ? 1u : 0u; /* XMMI64 / SSE2 = 10 */
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "UnhandledExceptionFilter") == 0 || strcmp(fn, "SetUnhandledExceptionFilter") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "IsValidCodePage") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetLocaleInfoA") == 0 || strcmp(fn, "GetLocaleInfoW") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "GetSystemInfo") == 0) {
        uint8_t z = 0u;
        for (uint32_t i = 0u; i < 36u; ++i) fuel_vm_w8(vm, arg0 + i, z, &ok);
        fuel_vm_w32(vm, arg0 + 4u, 4096u, &ok);  /* dwPageSize */
        fuel_vm_w32(vm, arg0 + 20u, 4u, &ok);    /* dwNumberOfProcessors */
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetCurrentProcess") == 0) {
        vm->reg[0] = 0xFFFFFFFFu;
    } else if (strcmp(fn, "GetCurrentThread") == 0) {
        vm->reg[0] = 0xFFFFFFFEu;
    } else if (strcmp(fn, "GetConsoleCP") == 0) {
        vm->reg[0] = 1252u;
    } else if (strcmp(fn, "GetConsoleMode") == 0 || strcmp(fn, "SetConsoleMode") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "CoInitialize") == 0 || strcmp(fn, "CoUninitialize") == 0) {
        vm->reg[0] = 0u; /* S_OK */
        if (strcmp(fn, "CoInitialize") == 0) vm->reg[4] += 4u;
    } else if (strcmp(fn, "CoInitializeEx") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetStartupInfoW") == 0) {
        uint8_t z = 0u;
        for (uint32_t i = 0u; i < 68u; ++i) fuel_vm_w8(vm, arg0 + i, z, &ok);
        fuel_vm_w32(vm, arg0, 68u, &ok);
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetModuleFileNameW") == 0) {
        static const char kExe[] = "C:\\FUEL\\FUEL.exe";
        uint32_t cap = arg2 > 0u ? arg2 : 1u;
        wr_utf16_str(vm, arg1, kExe, cap, &ok);
        size_t len = strlen(kExe);
        if (len + 1u > cap) len = cap - 1u;
        vm->reg[0] = (uint32_t)len;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "GetModuleFileNameA") == 0) {
        static const char kExe[] = "C:\\FUEL\\FUEL.exe";
        size_t len = strlen(kExe);
        if (arg2 > 0u && arg1 != 0u) {
            size_t n = (len + 1u <= arg2) ? (len + 1u) : (size_t)arg2;
            fuel_vm_write(vm, arg1, kExe, n);
            if (n > 0u) fuel_vm_w8(vm, arg1 + (uint32_t)(n - 1u), 0u, &ok);
        }
        vm->reg[0] = (uint32_t)((len + 1u <= arg2) ? len : (arg2 > 0u ? arg2 - 1u : 0u));
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "GetCurrentDirectoryA") == 0) {
        static const char kDir[] = "C:\\FUEL";
        size_t len = strlen(kDir);
        if (arg0 > len && arg1 != 0u) {
            fuel_vm_write(vm, arg1, kDir, len + 1u);
        }
        vm->reg[0] = (uint32_t)len;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetCurrentDirectoryW") == 0) {
        static const char kDir[] = "C:\\FUEL";
        if (arg0 > 8u && arg1 != 0u) {
            wr_utf16_str(vm, arg1, kDir, arg0, &ok);
        }
        vm->reg[0] = 7u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "CreateFileA") == 0 || strcmp(fn, "CreateFileW") == 0) {
        char wp[512];
        if (fn[10] == 'W') rd_guest_wstr_ascii(vm, arg0, wp, sizeof(wp));
        else rd_guest_ascii(vm, arg0, wp, sizeof(wp));
        (void)snprintf(vm->last_file_probe, sizeof(vm->last_file_probe), "CF:%.90s", wp);
#ifdef FUEL_TRACE_WIN32
        fprintf(stderr, "[TRACE %llu] %s(\"%s\", acc=0x%08x) from 0x%08x\n",
            (unsigned long long)vm->steps_executed, fn, wp, arg1, ret_va);
#endif
        if ((arg1 & 0x40000000u) != 0u && (arg1 & 0x80000000u) == 0u) {
            vm->reg[0] = 0x250u; /* Virtual non-destructive sink handle for writes/logs */
        } else {
            vm->reg[0] = open_guest_file_readonly(vm, wp);
        }
        vm->reg[4] += 28u;
    } else if (strcmp(fn, "WriteFile") == 0) {
        uint32_t bytes_written_va = fuel_vm_r32(vm, esp + 12u, &ok);
        if (bytes_written_va != 0u) fuel_vm_w32(vm, bytes_written_va, arg2, &ok);
        vm->reg[0] = 1u;
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "FlushFileBuffers") == 0 || strcmp(fn, "SetEndOfFile") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "ReadFile") == 0) {
        uint32_t h = arg0;
        uint32_t buf_va = arg1;
        uint32_t to_read = arg2;
        uint32_t bytes_read_va = fuel_vm_r32(vm, esp + 12u, &ok);
        uint32_t got = 0u;
        if (h >= 0x100u && h < 0x120u && g_vm_files[h - 0x100u].in_use) {
            VmOpenFileSlot *slot = &g_vm_files[h - 0x100u];
            if (slot->vbuf != NULL) {
                uint32_t avail = (slot->vpos < slot->size) ? (slot->size - slot->vpos) : 0u;
                got = (to_read < avail) ? to_read : avail;
                if (got > 0u) {
                    fuel_vm_write(vm, buf_va, slot->vbuf + slot->vpos, got);
                    slot->vpos += got;
                }
            } else {
                uint8_t chunk[1024];
                FILE *fp = slot->fp;
                while (got < to_read) {
                    size_t want = (to_read - got) > sizeof(chunk) ? sizeof(chunk) : (size_t)(to_read - got);
                    size_t nr = fread(chunk, 1u, want, fp);
                    if (nr == 0u) break;
                    fuel_vm_write(vm, buf_va + got, chunk, nr);
                    got += (uint32_t)nr;
                }
            }
            vm->reg[0] = 1u;
        } else {
            vm->reg[0] = 0u;
        }
        if (bytes_read_va != 0u) fuel_vm_w32(vm, bytes_read_va, got, &ok);
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "GetFileSize") == 0) {
        if (arg0 >= 0x100u && arg0 < 0x120u && g_vm_files[arg0 - 0x100u].in_use) {
            vm->reg[0] = g_vm_files[arg0 - 0x100u].size;
        } else {
            vm->reg[0] = 0xFFFFFFFFu;
        }
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "SetFilePointer") == 0) {
        uint32_t method = fuel_vm_r32(vm, esp + 12u, &ok);
        if (arg0 >= 0x100u && arg0 < 0x120u && g_vm_files[arg0 - 0x100u].in_use) {
            VmOpenFileSlot *slot = &g_vm_files[arg0 - 0x100u];
            if (slot->vbuf != NULL) {
                int64_t base = (method == 1u) ? (int64_t)slot->vpos : ((method == 2u) ? (int64_t)slot->size : 0);
                int64_t np = base + (int32_t)arg1;
                if (np < 0) np = 0;
                if (np > (int64_t)slot->size) np = (int64_t)slot->size;
                slot->vpos = (uint32_t)np;
                vm->reg[0] = slot->vpos;
            } else {
                int whence = (method == 1u) ? SEEK_CUR : ((method == 2u) ? SEEK_END : SEEK_SET);
                FILE *fp = slot->fp;
                fseek(fp, (long)(int32_t)arg1, whence);
                vm->reg[0] = (uint32_t)ftell(fp);
            }
        } else {
            vm->reg[0] = 0xFFFFFFFFu;
        }
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "GetFileTime") == 0) {
        uint32_t ft_write = fuel_vm_r32(vm, esp + 12u, &ok);
        if (arg1 != 0u) { fuel_vm_w32(vm, arg1, 0x10000000u, &ok); fuel_vm_w32(vm, arg1 + 4u, 0x01DB0000u, &ok); }
        if (arg2 != 0u) { fuel_vm_w32(vm, arg2, 0x10000000u, &ok); fuel_vm_w32(vm, arg2 + 4u, 0x01DB0000u, &ok); }
        if (ft_write != 0u) { fuel_vm_w32(vm, ft_write, 0x10000000u, &ok); fuel_vm_w32(vm, ft_write + 4u, 0x01DB0000u, &ok); }
        vm->reg[0] = 1u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "GetFileSizeEx") == 0) {
        if (arg0 >= 0x100u && arg0 < 0x120u && g_vm_files[arg0 - 0x100u].in_use && arg1 != 0u) {
            fuel_vm_w32(vm, arg1, g_vm_files[arg0 - 0x100u].size, &ok);
            fuel_vm_w32(vm, arg1 + 4u, 0u, &ok);
            vm->reg[0] = 1u;
        } else {
            vm->reg[0] = 0u;
        }
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "CloseHandle") == 0) {
        if (arg0 >= 0x100u && arg0 < 0x120u && g_vm_files[arg0 - 0x100u].in_use) {
            if (g_vm_files[arg0 - 0x100u].fp) {
                fclose(g_vm_files[arg0 - 0x100u].fp);
            }
            g_vm_files[arg0 - 0x100u].fp = NULL;
            g_vm_files[arg0 - 0x100u].vbuf = NULL;
            g_vm_files[arg0 - 0x100u].vpos = 0u;
            g_vm_files[arg0 - 0x100u].in_use = false;
        }
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "CreateMutexA") == 0 || strcmp(fn, "CreateMutexW") == 0) {
        vm->reg[0] = 0x201u;
        vm->last_error = 0u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "CreateEventA") == 0 || strcmp(fn, "CreateEventW") == 0) {
        vm->reg[0] = 0x202u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "SetEvent") == 0 || strcmp(fn, "ResetEvent") == 0 || strcmp(fn, "ReleaseMutex") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "WaitForSingleObject") == 0) {
        if (arg0 >= 0x701u && arg0 < 0x700u + FUEL_MAX_VM_THREADS) {
            uint32_t tslot = arg0 - 0x700u;
            if (vm->threads[tslot].active && !vm->threads[tslot].exited && arg1 != 0u) {
                /* Let worker make progress before signaling */
                vm->yield_requested = true;
            }
        }
        vm->reg[0] = 0u; /* WAIT_OBJECT_0 */
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "timeBeginPeriod") == 0 || strcmp(fn, "timeEndPeriod") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "timeGetTime") == 0) {
        vm->reg[0] = (uint32_t)fuel_monotonic_ms();
    } else if (strcmp(fn, "GetSystemMetrics") == 0) {
        vm->reg[0] = (arg0 == 0u) ? 1280u : ((arg0 == 1u) ? 720u : 0u);
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "PathStripPathW") == 0) {
        uint16_t ch = 0u;
        uint32_t last_sep = 0u;
        for (uint32_t i = 0u; i < 512u; ++i) {
            ch = fuel_vm_r16(vm, arg0 + i * 2u, &ok);
            if (ch == 0u) break;
            if (ch == '\\' || ch == '/') last_sep = i + 1u;
        }
        if (last_sep > 0u) {
            for (uint32_t j = 0u; j < 512u; ++j) {
                uint16_t c = fuel_vm_r16(vm, arg0 + (last_sep + j) * 2u, &ok);
                fuel_vm_w16(vm, arg0 + j * 2u, c, &ok);
                if (c == 0u) break;
            }
        }
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "PathRemoveFileSpecW") == 0) {
        uint32_t last_sep = 0u;
        bool has_sep = false;
        for (uint32_t i = 0u; i < 512u; ++i) {
            uint16_t ch = fuel_vm_r16(vm, arg0 + i * 2u, &ok);
            if (ch == 0u) break;
            if (ch == '\\' || ch == '/') {
                last_sep = i;
                has_sep = true;
            }
        }
        if (has_sep) {
            fuel_vm_w16(vm, arg0 + last_sep * 2u, 0u, &ok);
            vm->reg[0] = 1u;
        } else {
            vm->reg[0] = 0u;
        }
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "PathFileExistsA") == 0 || strcmp(fn, "PathFileExistsW") == 0) {
        char wp[512];
        if (fn[14] == 'W') rd_guest_wstr_ascii(vm, arg0, wp, sizeof(wp));
        else rd_guest_ascii(vm, arg0, wp, sizeof(wp));
        vm->reg[0] = (strstr(wp, "config.opt") != NULL || guest_path_exists(vm, wp)) ? 1u : 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetFileAttributesA") == 0 || strcmp(fn, "GetFileAttributesW") == 0) {
        char wp[512];
        if (fn[17] == 'W') rd_guest_wstr_ascii(vm, arg0, wp, sizeof(wp));
        else rd_guest_ascii(vm, arg0, wp, sizeof(wp));
        (void)snprintf(vm->last_file_probe, sizeof(vm->last_file_probe), "GFA:%.90s", wp);
#ifdef FUEL_TRACE_WIN32
        fprintf(stderr, "[TRACE %llu] %s(\"%s\") from 0x%08x\n",
            (unsigned long long)vm->steps_executed, fn, wp, ret_va);
#endif
        if (strstr(wp, "config.opt") != NULL) {
            vm->reg[0] = 0x20u; /* FILE_ATTRIBUTE_ARCHIVE */
        } else if (strstr(wp, "\\Save") != NULL || strstr(wp, "\\Temp") != NULL || strcmp(wp, "C:\\FUEL") == 0) {
            vm->reg[0] = 0x10u; /* FILE_ATTRIBUTE_DIRECTORY */
        } else {
            vm->reg[0] = guest_path_exists(vm, wp) ? 0x20u : 0xFFFFFFFFu;
        }
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetCurrentDirectoryA") == 0 || strcmp(fn, "GetCurrentDirectoryW") == 0) {
        if (fn[19] == 'W') wr_utf16_str(vm, arg1, "C:\\FUEL", arg0 > 0u ? arg0 : 64u, &ok);
        else fuel_vm_write(vm, arg1, "C:\\FUEL", 8u);
        vm->reg[0] = 7u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "SetCurrentDirectoryA") == 0 || strcmp(fn, "SetCurrentDirectoryW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "CreateDirectoryA") == 0 || strcmp(fn, "CreateDirectoryW") == 0) {
        vm->reg[0] = 1u; /* Safe virtual directory success without modifying host files */
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "OpenFileMappingW") == 0 || strcmp(fn, "OpenFileMappingA") == 0) {
        vm->reg[0] = 0u; /* NULL = no duplicate instance */
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "CreateFileMappingW") == 0 || strcmp(fn, "CreateFileMappingA") == 0) {
        vm->reg[0] = 0x301u;
        vm->reg[4] += 24u;
    } else if (strcmp(fn, "MapViewOfFile") == 0) {
        uint32_t bytes = fuel_vm_r32(vm, esp + 16u, &ok);
        vm->reg[0] = fuel_vm_alloc_guest(vm, bytes > 0u ? bytes : 4096u);
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "UnmapViewOfFile") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "FindFirstFileA") == 0 || strcmp(fn, "FindFirstFileW") == 0) {
        vm->reg[0] = 0xFFFFFFFFu;
        vm->last_error = 2u; /* ERROR_FILE_NOT_FOUND */
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "FindNextFileA") == 0 || strcmp(fn, "FindNextFileW") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "FindClose") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "LoadCursorA") == 0 || strcmp(fn, "LoadCursorW") == 0
               || strcmp(fn, "LoadIconA") == 0 || strcmp(fn, "LoadIconW") == 0) {
        vm->reg[0] = 0x401u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "RegisterClassA") == 0 || strcmp(fn, "RegisterClassW") == 0
               || strcmp(fn, "RegisterClassExA") == 0 || strcmp(fn, "RegisterClassExW") == 0) {
        vm->reg[0] = 0xC001u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "CreateWindowExA") == 0 || strcmp(fn, "CreateWindowExW") == 0) {
        vm->reg[0] = 0x10001u; /* HWND */
        vm->reg[4] += 48u;
    } else if (strcmp(fn, "ShowWindow") == 0 || strcmp(fn, "GetWindowRect") == 0 || strcmp(fn, "GetClientRect") == 0) {
        if (strcmp(fn, "GetWindowRect") == 0 || strcmp(fn, "GetClientRect") == 0) {
            fuel_vm_w32(vm, arg1 + 0u, 0u, &ok);
            fuel_vm_w32(vm, arg1 + 4u, 0u, &ok);
            fuel_vm_w32(vm, arg1 + 8u, 1280u, &ok);
            fuel_vm_w32(vm, arg1 + 12u, 720u, &ok);
        }
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "UpdateWindow") == 0 || strcmp(fn, "SetFocus") == 0
               || strcmp(fn, "SetForegroundWindow") == 0 || strcmp(fn, "ShowCursor") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "DefWindowProcA") == 0 || strcmp(fn, "DefWindowProcW") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "PeekMessageA") == 0 || strcmp(fn, "PeekMessageW") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "GlobalMemoryStatusEx") == 0) {
        bool m_ok = true;
        uint32_t sz = fuel_vm_r32(vm, arg0, &m_ok);
        if (sz >= 64u) {
            uint64_t phys = 2ULL * 1024ULL * 1024ULL * 1024ULL;
            uint64_t avail_phys = 1536ULL * 1024ULL * 1024ULL;
            uint64_t total_pf = 4ULL * 1024ULL * 1024ULL * 1024ULL;
            uint64_t avail_pf = 3ULL * 1024ULL * 1024ULL * 1024ULL;
            uint64_t virt = 2ULL * 1024ULL * 1024ULL * 1024ULL;
            fuel_vm_w32(vm, arg0 + 4u, 25u, &m_ok); /* dwMemoryLoad */
            fuel_vm_w32(vm, arg0 + 8u, (uint32_t)phys, &m_ok);
            fuel_vm_w32(vm, arg0 + 12u, (uint32_t)(phys >> 32), &m_ok);
            fuel_vm_w32(vm, arg0 + 16u, (uint32_t)avail_phys, &m_ok);
            fuel_vm_w32(vm, arg0 + 20u, (uint32_t)(avail_phys >> 32), &m_ok);
            fuel_vm_w32(vm, arg0 + 24u, (uint32_t)total_pf, &m_ok);
            fuel_vm_w32(vm, arg0 + 28u, (uint32_t)(total_pf >> 32), &m_ok);
            fuel_vm_w32(vm, arg0 + 32u, (uint32_t)avail_pf, &m_ok);
            fuel_vm_w32(vm, arg0 + 36u, (uint32_t)(avail_pf >> 32), &m_ok);
            fuel_vm_w32(vm, arg0 + 40u, (uint32_t)virt, &m_ok);
            fuel_vm_w32(vm, arg0 + 44u, (uint32_t)(virt >> 32), &m_ok);
            fuel_vm_w32(vm, arg0 + 48u, (uint32_t)avail_phys, &m_ok);
            fuel_vm_w32(vm, arg0 + 52u, (uint32_t)(avail_phys >> 32), &m_ok);
            fuel_vm_w32(vm, arg0 + 56u, 0u, &m_ok);
            fuel_vm_w32(vm, arg0 + 60u, 0u, &m_ok);
        }
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GlobalMemoryStatus") == 0) {
        fuel_vm_w32(vm, arg0 + 0u, 32u, &ok);
        fuel_vm_w32(vm, arg0 + 4u, 25u, &ok);
        fuel_vm_w32(vm, arg0 + 8u, 0x40000000u, &ok);  /* TotalPhys 1GB */
        fuel_vm_w32(vm, arg0 + 12u, 0x30000000u, &ok); /* AvailPhys */
        fuel_vm_w32(vm, arg0 + 16u, 0x7FFF0000u, &ok); /* TotalPageFile ~2GB */
        fuel_vm_w32(vm, arg0 + 20u, 0x60000000u, &ok); /* AvailPageFile */
        fuel_vm_w32(vm, arg0 + 24u, 0x7FFF0000u, &ok);
        fuel_vm_w32(vm, arg0 + 28u, 0x60000000u, &ok);
        vm->reg[0] = 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetSystemInfo") == 0) {
        fuel_vm_w32(vm, arg0 + 0u, 0u, &ok);      /* x86 PROCESSOR_ARCHITECTURE_INTEL */
        fuel_vm_w32(vm, arg0 + 4u, 4096u, &ok);   /* dwPageSize */
        fuel_vm_w32(vm, arg0 + 8u, 0x00010000u, &ok);
        fuel_vm_w32(vm, arg0 + 12u, 0x7FFEFFFFu, &ok);
        fuel_vm_w32(vm, arg0 + 16u, 0x0Fu, &ok);  /* dwActiveProcessorMask */
        fuel_vm_w32(vm, arg0 + 20u, 4u, &ok);     /* dwNumberOfProcessors */
        fuel_vm_w32(vm, arg0 + 24u, 586u, &ok);   /* dwProcessorType */
        fuel_vm_w32(vm, arg0 + 28u, 65536u, &ok);
        fuel_vm_w32(vm, arg0 + 32u, 0x00060001u, &ok);
        vm->reg[0] = 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "Direct3DCreate9") == 0) {
        /* Allocate IDirect3D9 COM object + 17-method vtable at FUEL_VM_COM_THUNK_BASE+0..16 */
        uint32_t vtbl = fuel_vm_alloc_com(vm, 17u * 4u);
        uint32_t obj = fuel_vm_alloc_com(vm, 16u);
        for (uint32_t m = 0u; m < 17u; ++m) {
            fuel_vm_w32(vm, vtbl + m * 4u, FUEL_VM_COM_THUNK_BASE + m, &ok);
        }
        fuel_vm_w32(vm, obj, vtbl, &ok);
        fuel_vm_w32(vm, obj + 4u, 1u, &ok); /* RefCount */
        vm->d3d9_created = true;
        vm->reg[0] = obj;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "RegOpenKeyExA") == 0 || strcmp(fn, "RegOpenKeyExW") == 0) {
        vm->reg[0] = 2u; /* ERROR_FILE_NOT_FOUND */
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "RegQueryValueExA") == 0 || strcmp(fn, "RegQueryValueExW") == 0) {
        vm->reg[0] = 2u;
        vm->reg[4] += 24u;
    } else if (strcmp(fn, "RegCloseKey") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetDC") == 0) {
        vm->reg[0] = 0x5001u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "ReleaseDC") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetDeviceCaps") == 0) {
        vm->reg[0] = (arg1 == 8u) ? 1280u : ((arg1 == 10u) ? 720u : 32u);
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetUserDefaultLCID") == 0 || strcmp(fn, "GetUserDefaultUILanguage") == 0
               || strcmp(fn, "GetSystemDefaultUILanguage") == 0) {
        vm->reg[0] = 0x0409u; /* en-US */
    } else if (strcmp(fn, "SetThreadPriority") == 0 || strcmp(fn, "GetThreadPriority") == 0) {
        vm->reg[0] = (fn[0] == 'S') ? 1u : 0u;
        vm->reg[4] += (fn[0] == 'S') ? 8u : 4u;
    } else if (strcmp(fn, "LoadImageA") == 0 || strcmp(fn, "LoadImageW") == 0) {
        vm->reg[0] = 0x402u;
        vm->reg[4] += 24u;
    } else if (strcmp(fn, "AdjustWindowRect") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "AdjustWindowRectEx") == 0 || strcmp(fn, "SystemParametersInfoA") == 0
               || strcmp(fn, "SystemParametersInfoW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "SetWindowLongA") == 0 || strcmp(fn, "SetWindowLongW") == 0
               || strcmp(fn, "SetClassLongA") == 0 || strcmp(fn, "SetClassLongW") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "GetWindowLongA") == 0 || strcmp(fn, "GetWindowLongW") == 0) {
        vm->reg[0] = (arg1 == (uint32_t)-16) ? 0x10CF0000u : 0u; /* GWL_STYLE */
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "SetCursor") == 0 || strcmp(fn, "ClipCursor") == 0) {
        vm->reg[0] = 0x401u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetStockObject") == 0) {
        vm->reg[0] = 0x5101u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "SetWindowPos") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 28u;
    } else if (strcmp(fn, "MoveWindow") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 24u;
    } else if (strcmp(fn, "GetDesktopWindow") == 0 || strcmp(fn, "GetForegroundWindow") == 0
               || strcmp(fn, "GetActiveWindow") == 0) {
        vm->reg[0] = 0x10001u;
    } else if (strcmp(fn, "EnumDisplaySettingsA") == 0 || strcmp(fn, "EnumDisplaySettingsW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "MonitorFromWindow") == 0) {
        vm->reg[0] = 0x6001u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetMonitorInfoA") == 0 || strcmp(fn, "GetMonitorInfoW") == 0) {
        fuel_vm_w32(vm, arg1 + 4u, 0u, &ok);
        fuel_vm_w32(vm, arg1 + 8u, 0u, &ok);
        fuel_vm_w32(vm, arg1 + 12u, 1280u, &ok);
        fuel_vm_w32(vm, arg1 + 16u, 720u, &ok);
        fuel_vm_w32(vm, arg1 + 20u, 0u, &ok);
        fuel_vm_w32(vm, arg1 + 24u, 0u, &ok);
        fuel_vm_w32(vm, arg1 + 28u, 1280u, &ok);
        fuel_vm_w32(vm, arg1 + 32u, 720u, &ok);
        fuel_vm_w32(vm, arg1 + 36u, 1u, &ok); /* MONITORINFOF_PRIMARY */
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "EnumWindows") == 0 || strcmp(fn, "GetWindowThreadProcessId") == 0
               || strcmp(fn, "FindWindowA") == 0 || strcmp(fn, "FindWindowW") == 0) {
        if (strcmp(fn, "GetWindowThreadProcessId") == 0 && arg1 != 0u) {
            fuel_vm_w32(vm, arg1, 1001u, &ok);
        }
        vm->reg[0] = (fn[0] == 'E') ? 1u : ((fn[0] == 'F') ? 0u : 1002u);
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "IsWindow") == 0 || strcmp(fn, "IsWindowVisible") == 0
               || strcmp(fn, "IsIconic") == 0 || strcmp(fn, "DestroyWindow") == 0
               || strcmp(fn, "TranslateMessage") == 0 || strcmp(fn, "DispatchMessageA") == 0
               || strcmp(fn, "DispatchMessageW") == 0) {
        vm->reg[0] = (strcmp(fn, "IsIconic") == 0) ? 0u : 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "SendMessageA") == 0 || strcmp(fn, "SendMessageW") == 0
               || strcmp(fn, "PostMessageA") == 0 || strcmp(fn, "PostMessageW") == 0) {
        vm->reg[0] = (fn[0] == 'P') ? 1u : 0u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "GetKeyState") == 0 || strcmp(fn, "GetAsyncKeyState") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "SHGetFolderPathA") == 0 || strcmp(fn, "SHGetFolderPathW") == 0) {
        if (strcmp(fn, "SHGetFolderPathW") == 0) wr_utf16_str(vm, fuel_vm_r32(vm, esp + 16u, &ok), "C:\\FUEL\\Save", 64u, &ok);
        else fuel_vm_write(vm, fuel_vm_r32(vm, esp + 16u, &ok), "C:\\FUEL\\Save", 13u);
        vm->reg[0] = 0u; /* S_OK */
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "SHGetSpecialFolderPathA") == 0 || strcmp(fn, "SHGetSpecialFolderPathW") == 0) {
        if (strcmp(fn, "SHGetSpecialFolderPathW") == 0) wr_utf16_str(vm, arg1, "C:\\FUEL\\Save", 64u, &ok);
        else fuel_vm_write(vm, arg1, "C:\\FUEL\\Save", 13u);
        vm->reg[0] = 1u; /* TRUE */
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "CoCreateInstance") == 0) {
        uint32_t ppv = fuel_vm_r32(vm, esp + 16u, &ok);
        if (ppv != 0u) fuel_vm_w32(vm, ppv, 0u, &ok);
        vm->reg[0] = 0x80040154u; /* REGDB_E_CLASSNOTREG safely handled */
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "CoUninitialize") == 0) {
        vm->reg[0] = 0u;
    } else if (strcmp(fn, "SetEnvironmentVariableA") == 0 || strcmp(fn, "SetEnvironmentVariableW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetEnvironmentVariableA") == 0 || strcmp(fn, "GetEnvironmentVariableW") == 0) {
        vm->reg[0] = 0u;
        vm->last_error = 203u; /* ERROR_ENVVAR_NOT_FOUND */
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "SetErrorMode") == 0 || strcmp(fn, "GlobalFree") == 0
               || strcmp(fn, "GlobalUnlock") == 0 || strcmp(fn, "LocalFree") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GlobalLock") == 0) {
        vm->reg[0] = arg0;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GlobalAlloc") == 0 || strcmp(fn, "LocalAlloc") == 0) {
        vm->reg[0] = fuel_vm_alloc_guest(vm, arg1 > 0u ? arg1 : 64u);
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetSystemTime") == 0 || strcmp(fn, "GetLocalTime") == 0) {
        fuel_vm_w16(vm, arg0 + 0u, 2026u, &ok);
        fuel_vm_w16(vm, arg0 + 2u, 12u, &ok);
        fuel_vm_w16(vm, arg0 + 4u, 5u, &ok);
        fuel_vm_w16(vm, arg0 + 6u, 11u, &ok);
        fuel_vm_w16(vm, arg0 + 8u, 12u, &ok);
        fuel_vm_w16(vm, arg0 + 10u, 0u, &ok);
        fuel_vm_w16(vm, arg0 + 12u, 0u, &ok);
        fuel_vm_w16(vm, arg0 + 14u, 0u, &ok);
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "CreateThread") == 0) {
        uint32_t start_va = arg2;
        uint32_t param_va = fuel_vm_r32(vm, esp + 12u, &ok);
        uint32_t ptid_va = fuel_vm_r32(vm, esp + 20u, &ok);
        uint32_t slot = 0u;
        for (uint32_t i = 1u; i < FUEL_MAX_VM_THREADS; ++i) {
            if (!vm->threads[i].active || vm->threads[i].exited) {
                slot = i;
                break;
            }
        }
        if (slot != 0u && start_va >= 0x00400000u) {
            uint32_t teb = 0x00106000u + slot * 0x1000u;
            uint32_t wstack = 0x00360000u - (slot - 1u) * 0x00080000u;
            fuel_vm_w32(vm, teb + 0x00u, 0xFFFFFFFFu, &ok);
            fuel_vm_w32(vm, teb + 0x04u, wstack, &ok);
            fuel_vm_w32(vm, teb + 0x08u, wstack - 0x00060000u, &ok);
            fuel_vm_w32(vm, teb + 0x18u, teb, &ok);
            fuel_vm_w32(vm, teb + 0x20u, 1001u, &ok);
            fuel_vm_w32(vm, teb + 0x24u, 1002u + slot, &ok);
            fuel_vm_w32(vm, teb + 0x30u, FUEL_VM_PEB_VA, &ok);

            wstack -= 4u;
            fuel_vm_w32(vm, wstack, param_va, &ok);
            wstack -= 4u;
            fuel_vm_w32(vm, wstack, FUEL_VM_HALT_RET, &ok);

            FuelVmThread *wt = &vm->threads[slot];
            memset(wt, 0, sizeof(*wt));
            wt->active = true;
            wt->exited = false;
            wt->tid = 1002u + slot;
            wt->reg[4] = wstack;
            wt->eip = start_va;
            wt->eflags = 0x00000202u;
            wt->fs_base = teb;
            if (slot >= vm->thread_count) vm->thread_count = slot + 1u;
            if (ptid_va != 0u) fuel_vm_w32(vm, ptid_va, wt->tid, &ok);
            vm->yield_requested = true;
            vm->reg[0] = 0x700u + slot;
        } else {
            if (ptid_va != 0u) fuel_vm_w32(vm, ptid_va, 1003u, &ok);
            vm->reg[0] = 0x701u;
        }
        vm->reg[4] += 24u;
    } else if (strcmp(fn, "ExitThread") == 0) {
        if (vm->current_thread != 0u) {
            vm->threads[vm->current_thread].exited = true;
            vm_switch_next_thread(vm);
            return true;
        }
        vm->halted = true;
        vm->exit_clean = true;
        return true;
    } else if (strcmp(fn, "WaitForMultipleObjects") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "GetExitCodeThread") == 0) {
        if (arg1 != 0u) fuel_vm_w32(vm, arg1, 0u, &ok);
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetLogicalDriveStringsA") == 0) {
        static const char kDrives[5] = {'C', ':', '\\', '\0', '\0'};
        if (arg0 >= 5u && arg1 != 0u) fuel_vm_write(vm, arg1, kDrives, 5u);
        vm->reg[0] = 4u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetLogicalDriveStringsW") == 0) {
        if (arg0 >= 5u && arg1 != 0u) {
            wr_utf16_str(vm, arg1, "C:\\", 4u, &ok);
            fuel_vm_w16(vm, arg1 + 8u, 0u, &ok);
        }
        vm->reg[0] = 4u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetDriveTypeA") == 0 || strcmp(fn, "GetDriveTypeW") == 0) {
        vm->reg[0] = 3u; /* DRIVE_FIXED */
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "GetTempPathA") == 0 || strcmp(fn, "GetTempPathW") == 0) {
        if (fn[11] == 'W') wr_utf16_str(vm, arg1, "C:\\FUEL\\Temp\\", arg0 > 0u ? arg0 : 32u, &ok);
        else fuel_vm_write(vm, arg1, "C:\\FUEL\\Temp\\", 14u);
        vm->reg[0] = 13u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetDiskFreeSpaceExA") == 0 || strcmp(fn, "GetDiskFreeSpaceExW") == 0) {
        uint64_t free_b = 16ULL * 1024ULL * 1024ULL * 1024ULL;
        if (arg1 != 0u) {
            fuel_vm_w32(vm, arg1, (uint32_t)free_b, &ok);
            fuel_vm_w32(vm, arg1 + 4u, (uint32_t)(free_b >> 32), &ok);
        }
        if (arg2 != 0u) {
            fuel_vm_w32(vm, arg2, (uint32_t)free_b, &ok);
            fuel_vm_w32(vm, arg2 + 4u, (uint32_t)(free_b >> 32), &ok);
        }
        uint32_t p4 = fuel_vm_r32(vm, esp + 12u, &ok);
        if (p4 != 0u) {
            fuel_vm_w32(vm, p4, (uint32_t)free_b, &ok);
            fuel_vm_w32(vm, p4 + 4u, (uint32_t)(free_b >> 32), &ok);
        }
        vm->reg[0] = 1u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "GetVolumeInformationA") == 0 || strcmp(fn, "GetVolumeInformationW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 32u;
    } else if (strcmp(fn, "DeleteFileA") == 0 || strcmp(fn, "DeleteFileW") == 0) {
        vm->reg[0] = 1u; /* Safe virtual delete: never modifies host/PC game files */
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "MoveFileA") == 0 || strcmp(fn, "MoveFileW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "CopyFileA") == 0 || strcmp(fn, "CopyFileW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "SetPriorityClass") == 0 || strcmp(fn, "SetThreadAffinityMask") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetPriorityClass") == 0) {
        vm->reg[0] = 0x20u; /* NORMAL_PRIORITY_CLASS */
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "SetThreadIdealProcessor") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetProcessAffinityMask") == 0) {
        if (arg1 != 0u) fuel_vm_w32(vm, arg1, 0x0Fu, &ok);
        if (arg2 != 0u) fuel_vm_w32(vm, arg2, 0x0Fu, &ok);
        vm->reg[0] = 1u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "CoInitializeSecurity") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 36u;
    } else if (strcmp(fn, "IsDebuggerPresent") == 0) {
        vm->reg[0] = 0u;
    } else if (strcmp(fn, "CheckRemoteDebuggerPresent") == 0) {
        if (arg1 != 0u) fuel_vm_w32(vm, arg1, 0u, &ok);
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "OutputDebugStringA") == 0 || strcmp(fn, "OutputDebugStringW") == 0) {
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "XInputGetState") == 0 || strcmp(fn, "XInputSetState") == 0) {
        vm->reg[0] = 1167u; /* ERROR_DEVICE_NOT_CONNECTED cleanly if not active */
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "XInputGetCapabilities") == 0) {
        vm->reg[0] = 1167u;
        vm->reg[4] += 12u;
    } else if (strcmp(imp->dll_name, "COMCTL32.dll") == 0 && strcmp(fn, "ord#17") == 0) {
        vm->reg[0] = 0u; /* InitCommonControls(void) */
    } else if (strcmp(fn, "InitCommonControls") == 0) {
        vm->reg[0] = 0u;
    } else if (strcmp(fn, "InitCommonControlsEx") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "CreateDialogParamA") == 0 || strcmp(fn, "CreateDialogParamW") == 0) {
        vm->reg[0] = 0x10002u;
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "DialogBoxParamA") == 0 || strcmp(fn, "DialogBoxParamW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "SendDlgItemMessageA") == 0 || strcmp(fn, "SendDlgItemMessageW") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "GetDlgItem") == 0) {
        vm->reg[0] = 0x10003u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "EnableWindow") == 0 || strcmp(fn, "KillTimer") == 0
               || strcmp(fn, "EndDialog") == 0 || strcmp(fn, "SetWindowTextA") == 0
               || strcmp(fn, "SetWindowTextW") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "SetTimer") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "GetCursorPos") == 0) {
        if (arg0 != 0u) {
            fuel_vm_w32(vm, arg0 + 0u, 640u, &ok);
            fuel_vm_w32(vm, arg0 + 4u, 360u, &ok);
        }
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "SetCursorPos") == 0 || strcmp(fn, "ScreenToClient") == 0
               || strcmp(fn, "ClientToScreen") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetKeyboardState") == 0) {
        if (arg0 != 0u) {
            for (uint32_t i = 0u; i < 256u; ++i) fuel_vm_w8(vm, arg0 + i, 0u, &ok);
        }
        vm->reg[0] = 1u;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "MapVirtualKeyA") == 0 || strcmp(fn, "MapVirtualKeyW") == 0) {
        vm->reg[0] = arg0;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "GetKeyNameTextA") == 0 || strcmp(fn, "GetKeyNameTextW") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "GetKeyboardLayout") == 0 || strcmp(fn, "VkKeyScanA") == 0 || strcmp(fn, "VkKeyScanW") == 0) {
        vm->reg[0] = (fn[0] == 'G') ? 0x04090409u : arg0;
        vm->reg[4] += 4u;
    } else if (strcmp(fn, "D3DPERF_BeginEvent") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "D3DPERF_EndEvent") == 0) {
        vm->reg[0] = 0u;
    } else if (strcmp(fn, "timeSetEvent") == 0) {
        vm->reg[0] = 1u;
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "timeKillEvent") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 4u;
    } else if (strcmp(imp->dll_name, "binkw32.dll") == 0) {
        if (strcmp(fn, "_BinkOpen@8") == 0) {
            vm->reg[0] = 0u; /* cleanly skip opening cutscene so boot continues */
            vm->reg[4] += 8u;
        } else if (strcmp(fn, "_BinkGetError@0") == 0) {
            uint32_t eb = fuel_vm_alloc_guest(vm, 8u);
            fuel_vm_w32(vm, eb, 0u, &ok);
            vm->reg[0] = eb;
        } else if (strcmp(fn, "_BinkShouldSkip@4") == 0) {
            vm->reg[0] = 1u;
            vm->reg[4] += 4u;
        } else if (strcmp(fn, "_BinkCopyToBufferRect@44") == 0) {
            vm->reg[0] = 0u;
            vm->reg[4] += 44u;
        } else if (strcmp(fn, "_BinkSetVolume@12") == 0 || strcmp(fn, "_BinkGoto@12") == 0) {
            vm->reg[0] = 0u;
            vm->reg[4] += 12u;
        } else if (strcmp(fn, "_BinkSetSoundTrack@8") == 0 || strcmp(fn, "_BinkSetMemory@8") == 0
                   || strcmp(fn, "_BinkPause@8") == 0 || strcmp(fn, "_BinkSetSoundSystem@8") == 0) {
            vm->reg[0] = 0u;
            vm->reg[4] += 8u;
        } else {
            vm->reg[0] = 0u;
            vm->reg[4] += 4u;
        }
    } else if (strcmp(fn, "DirectSoundCreate") == 0 || strcmp(fn, "DirectSoundCreate8") == 0
               || (strcmp(imp->dll_name, "DSOUND.dll") == 0 && strcmp(fn, "ord#1") == 0)) {
        if (arg1 != 0u) fuel_vm_w32(vm, arg1, 0u, &ok);
        vm->reg[0] = 0x88780078u; /* DSERR_NODRIVER cleanly forces silent/no-op audio mixer */
        vm->reg[4] += 12u;
    } else if (strcmp(imp->dll_name, "DSOUND.dll") == 0 && strcmp(fn, "ord#9") == 0) { /* DirectSoundEnumerateA */
        vm->reg[0] = 0u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "DirectInput8Create") == 0) {
        uint32_t pp = fuel_vm_r32(vm, esp + 12u, &ok);
        if (pp != 0u) {
            uint32_t divtbl = fuel_vm_alloc_com(vm, 11u * 4u);
            uint32_t diobj = fuel_vm_alloc_com(vm, 16u);
            for (uint32_t m = 0u; m < 11u; ++m) fuel_vm_w32(vm, divtbl + m * 4u, FUEL_VM_COM_THUNK_BASE + 279u + m, &ok);
            fuel_vm_w32(vm, diobj + 0u, divtbl, &ok);
            fuel_vm_w32(vm, diobj + 4u, 1u, &ok);
            fuel_vm_w32(vm, pp, diobj, &ok);
        }
        vm->reg[0] = 0u; /* DI_OK */
        vm->reg[4] += 20u;
    } else if (strcmp(imp->dll_name, "XINPUT1_3.dll") == 0 && (strcmp(fn, "ord#2") == 0 || strcmp(fn, "ord#3") == 0)) {
        vm->reg[0] = 1167u; /* ERROR_DEVICE_NOT_CONNECTED */
        vm->reg[4] += 8u;
    } else if (strcmp(imp->dll_name, "xlive.dll") == 0) {
        if (strcmp(fn, "ord#5002") == 0 || strcmp(fn, "ord#5003") == 0
            || strcmp(fn, "ord#5008") == 0 || strcmp(fn, "ord#5310") == 0
            || strcmp(fn, "ord#5311") == 0) { /* 0-arg void/status GFWL lifecycle & render */
            vm->reg[0] = 0u;
        } else if (strcmp(fn, "ord#5030") == 0) { /* XLivePreTranslateMessage(pMsg) */
            vm->reg[0] = 0u;
            vm->reg[4] += 4u;
        } else if (strcmp(fn, "ord#5262") == 0) { /* XUserGetSigninState(dwUserIndex) */
            vm->reg[0] = (arg0 == 0u) ? 1u : 0u; /* SignedInLocally */
            vm->reg[4] += 4u;
        } else if (strcmp(fn, "ord#5263") == 0) { /* XUserGetName(idx, buf, cch) */
            if (arg1 != 0u && arg2 >= 8u) fuel_vm_write(vm, arg1, "Player1", 8u);
            vm->reg[0] = 0u;
            vm->reg[4] += 12u;
        } else if (strcmp(fn, "ord#5270") == 0) { /* XUserGetXUID(idx, pxuid) */
            if (arg1 != 0u) {
                fuel_vm_w32(vm, arg1, 0x00000001u, &ok);
                fuel_vm_w32(vm, arg1 + 4u, 0xE0000001u, &ok);
            }
            vm->reg[0] = 0u;
            vm->reg[4] += 8u;
        } else if (strcmp(fn, "ord#5315") == 0) { /* XOnlineGetNatType */
            vm->reg[0] = 1u; /* OPEN */
        } else if (strcmp(fn, "ord#5251") == 0) { /* XCloseHandle */
            vm->reg[0] = 1u;
            vm->reg[4] += 4u;
        } else {
            (void)snprintf(vm->unimplemented_api, sizeof(vm->unimplemented_api), "%.32s!%.60s", imp->dll_name, imp->func_name);
            (void)snprintf(vm->halt_reason, sizeof(vm->halt_reason), "Unimplemented Win32 API: %.95s", vm->unimplemented_api);
            vm->halted = true;
            return false;
        }
    } else if (strcmp(fn, "D3DXFillTexture") == 0) {
        vm->reg[0] = 0u;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "D3DXMatrixTranspose") == 0) {
        float m[16];
        for (uint32_t r = 0u; r < 4u; ++r)
            for (uint32_t c = 0u; c < 4u; ++c)
                m[r * 4u + c] = rd_f32_guest(vm, arg1 + (r * 4u + c) * 4u, &ok);
        for (uint32_t r = 0u; r < 4u; ++r)
            for (uint32_t c = 0u; c < 4u; ++c)
                wr_f32_guest(vm, arg0 + (c * 4u + r) * 4u, m[r * 4u + c], &ok);
        vm->reg[0] = arg0;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "D3DXMatrixLookAtLH") == 0 || strcmp(fn, "D3DXMatrixLookAtRH") == 0) {
        float eye[3], at[3], up[3];
        for (uint32_t i = 0u; i < 3u; ++i) {
            eye[i] = rd_f32_guest(vm, arg1 + i * 4u, &ok);
            at[i]  = rd_f32_guest(vm, arg2 + i * 4u, &ok);
            up[i]  = rd_f32_guest(vm, fuel_vm_r32(vm, esp + 12u, &ok) + i * 4u, &ok);
        }
        bool lh = (fn[16] == 'L');
        float z[3] = { lh ? (at[0] - eye[0]) : (eye[0] - at[0]),
                       lh ? (at[1] - eye[1]) : (eye[1] - at[1]),
                       lh ? (at[2] - eye[2]) : (eye[2] - at[2]) };
        float zl = sqrtf(z[0]*z[0] + z[1]*z[1] + z[2]*z[2]);
        if (zl > 1e-7f) { z[0] /= zl; z[1] /= zl; z[2] /= zl; } else { z[2] = 1.0f; }
        float x[3] = { up[1]*z[2] - up[2]*z[1], up[2]*z[0] - up[0]*z[2], up[0]*z[1] - up[1]*z[0] };
        float xl = sqrtf(x[0]*x[0] + x[1]*x[1] + x[2]*x[2]);
        if (xl > 1e-7f) { x[0] /= xl; x[1] /= xl; x[2] /= xl; } else { x[0] = 1.0f; }
        float y[3] = { z[1]*x[2] - z[2]*x[1], z[2]*x[0] - z[0]*x[2], z[0]*x[1] - z[1]*x[0] };
        float out[16] = {
            x[0], y[0], z[0], 0.0f,
            x[1], y[1], z[1], 0.0f,
            x[2], y[2], z[2], 0.0f,
            -(x[0]*eye[0] + x[1]*eye[1] + x[2]*eye[2]),
            -(y[0]*eye[0] + y[1]*eye[1] + y[2]*eye[2]),
            -(z[0]*eye[0] + z[1]*eye[1] + z[2]*eye[2]),
            1.0f
        };
        for (uint32_t i = 0u; i < 16u; ++i) wr_f32_guest(vm, arg0 + i * 4u, out[i], &ok);
        vm->reg[0] = arg0;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "D3DXMatrixInverse") == 0) {
        float m[16], inv[16];
        for (uint32_t i = 0u; i < 16u; ++i) m[i] = rd_f32_guest(vm, arg2 + i * 4u, &ok);
        inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
        inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
        inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
        inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
        inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
        inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
        inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
        inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
        inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
        inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
        inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
        inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
        inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
        inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
        inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
        inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];
        float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
        if (arg1 != 0u) wr_f32_guest(vm, arg1, det, &ok);
        if (fabsf(det) > 1e-12f) {
            float idet = 1.0f / det;
            for (uint32_t i = 0u; i < 16u; ++i) wr_f32_guest(vm, arg0 + i * 4u, inv[i] * idet, &ok);
            vm->reg[0] = arg0;
        } else {
            vm->reg[0] = 0u;
        }
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "D3DXPlaneTransform") == 0) {
        float p[4], m[16];
        for (uint32_t i = 0u; i < 4u; ++i) p[i] = rd_f32_guest(vm, arg1 + i * 4u, &ok);
        for (uint32_t i = 0u; i < 16u; ++i) m[i] = rd_f32_guest(vm, arg2 + i * 4u, &ok);
        for (uint32_t c = 0u; c < 4u; ++c) {
            float v = p[0]*m[c] + p[1]*m[4+c] + p[2]*m[8+c] + p[3]*m[12+c];
            wr_f32_guest(vm, arg0 + c * 4u, v, &ok);
        }
        vm->reg[0] = arg0;
        vm->reg[4] += 12u;
    } else if (strcmp(fn, "D3DXOptimizeFaces") == 0 || strcmp(fn, "D3DXOptimizeVertices") == 0) {
        uint32_t count_n = (fn[12] == 'F') ? arg1 : arg2;
        uint32_t remap = fuel_vm_r32(vm, esp + 16u, &ok);
        if (remap != 0u) {
            for (uint32_t i = 0u; i < count_n; ++i) fuel_vm_w32(vm, remap + i * 4u, i, &ok);
        }
        vm->reg[0] = 0u;
        vm->reg[4] += 20u;
    } else if (strcmp(fn, "D3DXCompileShaderFromFileA") == 0) {
        uint32_t pp_sh = fuel_vm_r32(vm, esp + 24u, &ok);
        uint32_t pp_err = fuel_vm_r32(vm, esp + 28u, &ok);
        uint32_t pp_ct = fuel_vm_r32(vm, esp + 32u, &ok);
        uint32_t bvtbl = fuel_vm_alloc_com(vm, 5u * 4u);
        uint32_t bobj = fuel_vm_alloc_com(vm, 16u);
        uint32_t bdat = fuel_vm_alloc_com(vm, 16u);
        for (uint32_t m = 0u; m < 5u; ++m) fuel_vm_w32(vm, bvtbl + m * 4u, FUEL_VM_COM_THUNK_BASE + 246u + m, &ok);
        fuel_vm_w32(vm, bdat, 0xFFFE0300u, &ok);
        fuel_vm_w32(vm, bdat + 4u, 0x0000FFFFu, &ok);
        fuel_vm_w32(vm, bobj + 0u, bvtbl, &ok);
        fuel_vm_w32(vm, bobj + 4u, 1u, &ok);
        fuel_vm_w32(vm, bobj + 8u, bdat, &ok);
        fuel_vm_w32(vm, bobj + 12u, 8u, &ok);
        if (pp_sh != 0u) fuel_vm_w32(vm, pp_sh, bobj, &ok);
        if (pp_err != 0u) fuel_vm_w32(vm, pp_err, 0u, &ok);
        if (pp_ct != 0u) {
            uint32_t ctvtbl = fuel_vm_alloc_com(vm, 27u * 4u);
            uint32_t ctobj = fuel_vm_alloc_com(vm, 16u);
            for (uint32_t m = 0u; m < 27u; ++m) fuel_vm_w32(vm, ctvtbl + m * 4u, FUEL_VM_COM_THUNK_BASE + 252u + m, &ok);
            fuel_vm_w32(vm, ctobj + 0u, ctvtbl, &ok);
            fuel_vm_w32(vm, ctobj + 4u, 1u, &ok);
            fuel_vm_w32(vm, pp_ct, ctobj, &ok);
        }
        vm->reg[0] = 0u;
        vm->reg[4] += 36u;
    } else if (strcmp(fn, "D3DXGetShaderConstantTable") == 0) {
        if (arg1 != 0u) {
            uint32_t ctvtbl = fuel_vm_alloc_com(vm, 27u * 4u);
            uint32_t ctobj = fuel_vm_alloc_com(vm, 16u);
            for (uint32_t m = 0u; m < 27u; ++m) fuel_vm_w32(vm, ctvtbl + m * 4u, FUEL_VM_COM_THUNK_BASE + 252u + m, &ok);
            fuel_vm_w32(vm, ctobj + 0u, ctvtbl, &ok);
            fuel_vm_w32(vm, ctobj + 4u, 1u, &ok);
            fuel_vm_w32(vm, arg1, ctobj, &ok);
        }
        vm->reg[0] = 0u;
        vm->reg[4] += 8u;
    } else if (strcmp(fn, "D3DXCreateTextureFromFileInMemory") == 0) {
        uint32_t pp = fuel_vm_r32(vm, esp + 12u, &ok);
        if (pp != 0u) {
            uint32_t tvtbl = fuel_vm_alloc_com(vm, 22u * 4u);
            uint32_t tobj = fuel_vm_alloc_com(vm, 32u);
            uint32_t tbak = fuel_vm_alloc_guest(vm, 64u * 64u * 4u);
            for (uint32_t m = 0u; m < 22u; ++m) fuel_vm_w32(vm, tvtbl + m * 4u, FUEL_VM_COM_THUNK_BASE + 177u + m, &ok);
            fuel_vm_w32(vm, tobj + 0u, tvtbl, &ok);
            fuel_vm_w32(vm, tobj + 4u, 1u, &ok);
            fuel_vm_w32(vm, tobj + 8u, tbak, &ok);
            fuel_vm_w32(vm, tobj + 12u, 64u * 64u * 4u, &ok);
            fuel_vm_w32(vm, tobj + 16u, 64u, &ok);
            fuel_vm_w32(vm, tobj + 20u, 64u, &ok);
            fuel_vm_w32(vm, tobj + 24u, 21u, &ok);
            fuel_vm_w32(vm, tobj + 28u, 256u, &ok);
            fuel_vm_w32(vm, pp, tobj, &ok);
        }
        vm->reg[0] = 0u;
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "MessageBoxA") == 0 || strcmp(fn, "MessageBoxW") == 0) {
        char text[96];
        char cap[48];
        if (fn[10] == 'W') {
            rd_guest_wstr_ascii(vm, arg1, text, sizeof(text));
            rd_guest_wstr_ascii(vm, arg2, cap, sizeof(cap));
        } else {
            rd_guest_ascii(vm, arg1, text, sizeof(text));
            rd_guest_ascii(vm, arg2, cap, sizeof(cap));
        }
        (void)snprintf(vm->last_msgbox, sizeof(vm->last_msgbox), "[%.40s] %.110s", cap, text);
        vm->reg[0] = 1u; /* IDOK */
        vm->reg[4] += 16u;
    } else if (strcmp(fn, "ExitProcess") == 0 || strcmp(fn, "TerminateProcess") == 0) {
        vm->halted = true;
        vm->exit_clean = (strcmp(fn, "ExitProcess") == 0);
        (void)snprintf(vm->halt_reason, sizeof(vm->halt_reason), "%.63s(code=0x%x) from 0x%08x", fn, arg1, ret_va);
        return true;
    } else {
        (void)snprintf(vm->unimplemented_api, sizeof(vm->unimplemented_api), "%.32s!%.60s", imp->dll_name, imp->func_name);
        (void)snprintf(vm->halt_reason, sizeof(vm->halt_reason), "Unimplemented Win32 API: %.95s", vm->unimplemented_api);
        vm->halted = true;
        return false;
    }

    vm->eip = ret_va;
    return ok;
}

static void fill_d3d9_caps(FuelX86Vm *vm, uint32_t pcaps, bool *ok) {
    if (pcaps == 0u) return;
    for (uint32_t z = 0u; z < 0x130u; z += 4u) fuel_vm_w32(vm, pcaps + z, 0u, ok);
    fuel_vm_w32(vm, pcaps + 0x00u, 1u, ok);          /* D3DDEVTYPE_HAL */
    fuel_vm_w32(vm, pcaps + 0x08u, 0x00020000u, ok); /* Caps */
    fuel_vm_w32(vm, pcaps + 0x0Cu, 0xE0020000u, ok); /* Caps2 */
    fuel_vm_w32(vm, pcaps + 0x10u, 0x000003A0u, ok); /* Caps3 */
    fuel_vm_w32(vm, pcaps + 0x14u, 0x8000000Fu, ok); /* PresentationIntervals */
    fuel_vm_w32(vm, pcaps + 0x1Cu, 0x001BBEF0u, ok); /* DevCaps */
    fuel_vm_w32(vm, pcaps + 0x20u, 0x002FF3F2u, ok); /* PrimitiveMiscCaps */
    fuel_vm_w32(vm, pcaps + 0x24u, 0x07736191u, ok); /* RasterCaps */
    fuel_vm_w32(vm, pcaps + 0x28u, 0xFFu, ok);       /* ZCmpCaps */
    fuel_vm_w32(vm, pcaps + 0x2Cu, 0x3FFFu, ok);     /* SrcBlendCaps */
    fuel_vm_w32(vm, pcaps + 0x30u, 0x3FFFu, ok);     /* DestBlendCaps */
    fuel_vm_w32(vm, pcaps + 0x34u, 0xFFu, ok);       /* AlphaCmpCaps */
    fuel_vm_w32(vm, pcaps + 0x38u, 0x00084208u, ok); /* ShadeCaps */
    fuel_vm_w32(vm, pcaps + 0x3Cu, 0x0001ECE5u, ok); /* TextureCaps */
    fuel_vm_w32(vm, pcaps + 0x40u, 0x07030700u, ok); /* TextureFilterCaps */
    fuel_vm_w32(vm, pcaps + 0x44u, 0x07030700u, ok); /* CubeTextureFilterCaps */
    fuel_vm_w32(vm, pcaps + 0x48u, 0x07030700u, ok); /* VolumeTextureFilterCaps */
    fuel_vm_w32(vm, pcaps + 0x4Cu, 0x3Fu, ok);       /* TextureAddressCaps */
    fuel_vm_w32(vm, pcaps + 0x50u, 0x3Fu, ok);       /* VolumeTextureAddressCaps */
    fuel_vm_w32(vm, pcaps + 0x54u, 0x1Fu, ok);       /* LineCaps */
    fuel_vm_w32(vm, pcaps + 0x58u, 4096u, ok);       /* MaxTextureWidth */
    fuel_vm_w32(vm, pcaps + 0x5Cu, 4096u, ok);       /* MaxTextureHeight */
    fuel_vm_w32(vm, pcaps + 0x60u, 2048u, ok);       /* MaxVolumeExtent */
    fuel_vm_w32(vm, pcaps + 0x64u, 8192u, ok);       /* MaxTextureRepeat */
    fuel_vm_w32(vm, pcaps + 0x68u, 8192u, ok);       /* MaxTextureAspectRatio */
    fuel_vm_w32(vm, pcaps + 0x6Cu, 16u, ok);         /* MaxAnisotropy */
    fuel_vm_w32(vm, pcaps + 0x88u, 0x1FFu, ok);      /* StencilCaps */
    fuel_vm_w32(vm, pcaps + 0x8Cu, 0x00180008u, ok); /* FVFCaps */
    fuel_vm_w32(vm, pcaps + 0x90u, 0x03FFFFFFu, ok); /* TextureOpCaps */
    fuel_vm_w32(vm, pcaps + 0x94u, 8u, ok);          /* MaxTextureBlendStages */
    fuel_vm_w32(vm, pcaps + 0x98u, 8u, ok);          /* MaxSimultaneousTextures */
    fuel_vm_w32(vm, pcaps + 0x9Cu, 0x17Bu, ok);      /* VertexProcessingCaps */
    fuel_vm_w32(vm, pcaps + 0xA0u, 8u, ok);          /* MaxActiveLights */
    fuel_vm_w32(vm, pcaps + 0xA4u, 6u, ok);          /* MaxUserClipPlanes */
    fuel_vm_w32(vm, pcaps + 0xA8u, 4u, ok);          /* MaxVertexBlendMatrices */
    fuel_vm_w32(vm, pcaps + 0xB4u, 0x00FFFFFFu, ok); /* MaxPrimitiveCount */
    fuel_vm_w32(vm, pcaps + 0xB8u, 0x00FFFFFFu, ok); /* MaxVertexIndex */
    fuel_vm_w32(vm, pcaps + 0xBCu, 16u, ok);         /* MaxStreams */
    fuel_vm_w32(vm, pcaps + 0xC0u, 256u, ok);        /* MaxStreamStride */
    fuel_vm_w32(vm, pcaps + 0xC4u, 0xFFFE0300u, ok); /* VertexShaderVersion 3.0 */
    fuel_vm_w32(vm, pcaps + 0xC8u, 256u, ok);        /* MaxVertexShaderConst */
    fuel_vm_w32(vm, pcaps + 0xCCu, 0xFFFF0300u, ok); /* PixelShaderVersion 3.0 */
    fuel_vm_w32(vm, pcaps + 0xD0u, 0x477FFF00u, ok); /* PixelShader1xMaxValue */
    fuel_vm_w32(vm, pcaps + 0xD4u, 0x51u, ok);       /* DevCaps2 */
    fuel_vm_w32(vm, pcaps + 0xE4u, 4u, ok);          /* NumSimultaneousRTs */
    fuel_vm_w32(vm, pcaps + 0x124u, 512u, ok);
    fuel_vm_w32(vm, pcaps + 0x128u, 512u, ok);
}

/* Guest COM layout: [0]=vtbl, [4]=ref, [8]=backing, [12]=bytes, [16]=w, [20]=h, [24]=fmt, [28]=stride */
static uint32_t alloc_d3d9_subobj(FuelX86Vm *vm, uint32_t slot_base, uint32_t method_count,
                                  uint32_t w, uint32_t h, uint32_t fmt, uint32_t bytes,
                                  uint32_t stride, bool *ok) {
    uint32_t vtbl = fuel_vm_alloc_com(vm, method_count * 4u);
    uint32_t obj = fuel_vm_alloc_com(vm, 40u);
    uint32_t backing = (bytes > 0u) ? fuel_vm_alloc_guest(vm, bytes) : 0u;
    for (uint32_t i = 0u; i < method_count; ++i) {
        fuel_vm_w32(vm, vtbl + i * 4u, FUEL_VM_COM_THUNK_BASE + slot_base + i, ok);
    }
    fuel_vm_w32(vm, obj + 0u, vtbl, ok);
    fuel_vm_w32(vm, obj + 4u, 1u, ok);
    fuel_vm_w32(vm, obj + 8u, backing, ok);
    fuel_vm_w32(vm, obj + 12u, bytes, ok);
    fuel_vm_w32(vm, obj + 16u, w, ok);
    fuel_vm_w32(vm, obj + 20u, h, ok);
    fuel_vm_w32(vm, obj + 24u, fmt, ok);
    fuel_vm_w32(vm, obj + 28u, stride, ok);
    return obj;
}

size_t fuel_vm_run_steps(FuelX86Vm *vm, size_t max_steps) {
    if (!vm || !vm->loaded || vm->halted) {
        return 0u;
    }
    size_t count = 0u;
    while (count < max_steps && !vm->halted) {
        if (vm->yield_requested) {
            vm->yield_requested = false;
            vm_switch_next_thread(vm);
        } else if (vm->thread_count > 1u && (vm->steps_executed & 4095u) == 0u && vm->steps_executed > 0u) {
            vm_switch_next_thread(vm);
        }
        if (vm->eip == FUEL_VM_HALT_RET) {
            if (vm->current_thread != 0u) {
                vm->threads[vm->current_thread].exited = true;
                vm_switch_next_thread(vm);
                continue;
            }
            vm->halted = true;
            vm->exit_clean = true;
            snprintf(vm->halt_reason, sizeof(vm->halt_reason), "Returned cleanly to halt sentinel");
            break;
        }
        if (vm->eip >= FUEL_VM_THUNK_BASE && vm->eip < FUEL_VM_THUNK_BASE + vm->import_count) {
            size_t idx = (size_t)(vm->eip - FUEL_VM_THUNK_BASE);
            if (!fuel_win32_hle_dispatch(vm, idx)) {
                break;
            }
            if (vm->yield_requested) {
                vm->yield_requested = false;
                vm_switch_next_thread(vm);
            }
            continue;
        }
        if (vm->eip >= FUEL_VM_COM_THUNK_BASE && vm->eip < FUEL_VM_COM_THUNK_BASE + 340u) {
            uint32_t slot = vm->eip - FUEL_VM_COM_THUNK_BASE;
            bool c_ok = true;
            uint32_t ret_va = fuel_vm_r32(vm, vm->reg[4], &c_ok);
            uint32_t sp = vm->reg[4] + 4u;
            vm->reg[4] = sp;
            vm->win32_calls++;
            /* IDirect3D9 slots: 0..16 */
            if (slot < 32u) {
                static const uint32_t kD3d9Pop[17] = {
                    12u, 4u, 4u, 8u, 4u, 16u, 12u, 20u, 12u, 24u, 28u, 28u, 24u, 20u, 16u, 8u, 28u
                };
                uint32_t pop = (slot < 17u) ? kD3d9Pop[slot] : 4u;
#ifdef FUEL_TRACE_WIN32
                fprintf(stderr, "[TRACE %llu] IDirect3D9::slot_%u from 0x%08x\n",
                    (unsigned long long)vm->steps_executed, slot, ret_va);
#endif
                uint32_t ret_val = 0u; /* S_OK */
                if (slot == 0u) {
                    ret_val = 0x80004002u;
                } else if (slot == 1u) {
                    ret_val = 2u;
                } else if (slot == 2u) {
                    ret_val = 1u;
                } else if (slot == 4u) {
                    ret_val = 1u;
                } else if (slot == 5u) {
                    uint32_t pid = fuel_vm_r32(vm, sp + 12u, &c_ok);
                    for (uint32_t z = 0u; z < 0x44Cu; z += 4u) fuel_vm_w32(vm, pid + z, 0u, &c_ok);
                    fuel_vm_write(vm, pid + 0x000u, "d3d9.dll", 9u);
                    fuel_vm_write(vm, pid + 0x200u, "Adreno 650 / Vulkan", 20u);
                    fuel_vm_write(vm, pid + 0x400u, "\\\\.\\DISPLAY1", 13u);
                    fuel_vm_w32(vm, pid + 0x420u, 1u, &c_ok);
                    fuel_vm_w32(vm, pid + 0x424u, 0x0006000Fu, &c_ok);
                    fuel_vm_w32(vm, pid + 0x428u, 0x10DEu, &c_ok);
                    fuel_vm_w32(vm, pid + 0x42Cu, 0x0615u, &c_ok);
                } else if (slot == 6u) {
                    ret_val = 3u;
                } else if (slot == 7u) {
                    uint32_t mode_idx = fuel_vm_r32(vm, sp + 12u, &c_ok);
                    uint32_t pmode = fuel_vm_r32(vm, sp + 16u, &c_ok);
                    static const uint32_t kW[3] = {1280u, 1024u, 800u};
                    static const uint32_t kH[3] = {720u, 768u, 600u};
                    uint32_t m = mode_idx < 3u ? mode_idx : 0u;
                    fuel_vm_w32(vm, pmode + 0u, kW[m], &c_ok);
                    fuel_vm_w32(vm, pmode + 4u, kH[m], &c_ok);
                    fuel_vm_w32(vm, pmode + 8u, 60u, &c_ok);
                    fuel_vm_w32(vm, pmode + 12u, 22u, &c_ok);
                } else if (slot == 8u) {
                    uint32_t pmode = fuel_vm_r32(vm, sp + 8u, &c_ok);
                    fuel_vm_w32(vm, pmode + 0u, 1280u, &c_ok);
                    fuel_vm_w32(vm, pmode + 4u, 720u, &c_ok);
                    fuel_vm_w32(vm, pmode + 8u, 60u, &c_ok);
                    fuel_vm_w32(vm, pmode + 12u, 22u, &c_ok);
                } else if (slot == 11u) {
                    uint32_t pql = fuel_vm_r32(vm, sp + 24u, &c_ok);
                    if (pql != 0u) fuel_vm_w32(vm, pql, 1u, &c_ok);
                } else if (slot == 14u) {
                    fill_d3d9_caps(vm, fuel_vm_r32(vm, sp + 12u, &c_ok), &c_ok);
                } else if (slot == 15u) {
                    ret_val = 0x6001u;
                } else if (slot == 16u) {
                    uint32_t pp_dev = fuel_vm_r32(vm, sp + 24u, &c_ok);
                    uint32_t dev_vtbl = fuel_vm_alloc_com(vm, 119u * 4u);
                    uint32_t dev_obj = fuel_vm_alloc_com(vm, 16u);
                    for (uint32_t m = 0u; m < 119u; ++m) {
                        fuel_vm_w32(vm, dev_vtbl + m * 4u, FUEL_VM_COM_THUNK_BASE + 32u + m, &c_ok);
                    }
                    fuel_vm_w32(vm, dev_obj, dev_vtbl, &c_ok);
                    fuel_vm_w32(vm, dev_obj + 4u, 1u, &c_ok);
                    fuel_vm_w32(vm, pp_dev, dev_obj, &c_ok);
                    vm->d3d9_device_created = true;
                }
                vm->reg[0] = ret_val;
                vm->reg[4] += pop;
                vm->eip = ret_va;
                continue;
            }
            /* IDirect3DDevice9 slots: 32..150 (method 0..118) */
            if (slot >= 32u && slot < 151u) {
                static const uint8_t kDevPop[119] = {
                    12,4,4,4,4,4,8,8,12,8,         /* 0..9 */
                    16,16,8,12,12,4,8,20,20,12,    /* 10..19 */
                    8,16,12,36,40,32,28,28,36,36,  /* 20..29 */
                    20,12,12,12,24,16,28,12,12,8,  /* 30..39 */
                    8,4,4,28,12,12,12,8,8,8,       /* 40..49 */
                    8,12,12,12,12,12,12,12,12,12,  /* 50..59 */
                    4,8,8,8,12,12,16,16,16,16,     /* 60..69 */
                    8,12,12,8,8,8,8,8,4,8,         /* 70..79 */
                    4,16,28,20,36,28,12,8,8,8,     /* 80..89 */
                    8,12,8,8,16,16,16,16,16,16,    /* 90..99 */
                    20,20,12,12,8,8,12,8,8,16,     /* 100..109 */
                    16,16,16,16,16,16,16,8,12      /* 110..118 */
                };
                uint32_t m = slot - 32u;
                uint32_t pop = kDevPop[m];
                uint32_t ret_val = 0u;
#ifdef FUEL_TRACE_WIN32
                if (m == 17u || m == 23u || m == 26u || m == 27u || m == 91u || m == 106u) {
                    fprintf(stderr, "[TRACE %llu] IDirect3DDevice9::method_%u from 0x%08x\n",
                        (unsigned long long)vm->steps_executed, m, ret_va);
                }
#endif
                if (m == 0u) ret_val = 0x80004002u;
                else if (m == 1u) ret_val = 2u;
                else if (m == 2u) ret_val = 1u;
                else if (m == 4u) ret_val = 512u * 1024u * 1024u;
                else if (m == 7u) fill_d3d9_caps(vm, fuel_vm_r32(vm, sp + 4u, &c_ok), &c_ok);
                else if (m == 8u) {
                    uint32_t pmode = fuel_vm_r32(vm, sp + 8u, &c_ok);
                    fuel_vm_w32(vm, pmode + 0u, 1280u, &c_ok);
                    fuel_vm_w32(vm, pmode + 4u, 720u, &c_ok);
                    fuel_vm_w32(vm, pmode + 8u, 60u, &c_ok);
                    fuel_vm_w32(vm, pmode + 12u, 22u, &c_ok);
                } else if (m == 15u) ret_val = 1u;
                else if (m == 18u || m == 38u || m == 40u) {
                    uint32_t pp = fuel_vm_r32(vm, sp + (m == 18u ? 16u : (m == 38u ? 8u : 4u)), &c_ok);
                    if (pp != 0u) {
                        uint32_t *cache_slot = &vm->d3d9_backbuf_surf;
                        uint32_t fmt = 22u;
                        if (m == 38u) {
                            uint32_t rt_idx = fuel_vm_r32(vm, sp + 4u, &c_ok) & 3u;
                            cache_slot = &vm->d3d9_rt_surf[rt_idx];
                        } else if (m == 40u) {
                            cache_slot = &vm->d3d9_ds_surf;
                            fmt = 75u;
                        }
                        if (*cache_slot == 0u) {
                            *cache_slot = alloc_d3d9_subobj(vm, 160u, 17u, 1280u, 720u, fmt, 0u, 1280u * 4u, &c_ok);
                        }
                        fuel_vm_w32(vm, pp, *cache_slot, &c_ok);
                    }
                } else if (m == 37u) {
                    uint32_t rt_idx = fuel_vm_r32(vm, sp + 4u, &c_ok) & 3u;
                    uint32_t psurf = fuel_vm_r32(vm, sp + 8u, &c_ok);
                    if (psurf != 0u) vm->d3d9_rt_surf[rt_idx] = psurf;
                } else if (m == 39u) {
                    uint32_t psurf = fuel_vm_r32(vm, sp + 4u, &c_ok);
                    if (psurf != 0u) vm->d3d9_ds_surf = psurf;
                } else if (m == 23u) { /* CreateTexture */
                    uint32_t w = fuel_vm_r32(vm, sp + 4u, &c_ok);
                    uint32_t h = fuel_vm_r32(vm, sp + 8u, &c_ok);
                    uint32_t fmt = fuel_vm_r32(vm, sp + 20u, &c_ok);
                    uint32_t pp = fuel_vm_r32(vm, sp + 28u, &c_ok);
                    uint32_t bsz = (w > 0u && h > 0u && w <= 4096u && h <= 4096u) ? (w * h * 4u) : 4096u;
                    if (bsz > 4u * 1024u * 1024u) bsz = 4u * 1024u * 1024u;
                    if (pp != 0u) fuel_vm_w32(vm, pp, alloc_d3d9_subobj(vm, 177u, 22u, w, h, fmt, bsz, w * 4u, &c_ok), &c_ok);
                } else if (m == 24u || m == 25u) {
                    uint32_t pp = fuel_vm_r32(vm, sp + (m == 24u ? 32u : 24u), &c_ok);
                    if (pp != 0u) fuel_vm_w32(vm, pp, alloc_d3d9_subobj(vm, 177u, 22u, 64u, 64u, 21u, 16384u, 256u, &c_ok), &c_ok);
                } else if (m == 26u || m == 27u) { /* CreateVertexBuffer / CreateIndexBuffer */
                    uint32_t len = fuel_vm_r32(vm, sp + 4u, &c_ok);
                    uint32_t fmt = fuel_vm_r32(vm, sp + 12u, &c_ok);
                    uint32_t pp = fuel_vm_r32(vm, sp + 20u, &c_ok);
                    uint32_t cap = (len > 0u && len <= 4u * 1024u * 1024u) ? len : 4096u;
                    uint32_t sbase = (m == 26u) ? 199u : 213u;
                    if (pp != 0u) fuel_vm_w32(vm, pp, alloc_d3d9_subobj(vm, sbase, 14u, len, 1u, fmt, cap, len, &c_ok), &c_ok);
                } else if (m == 28u || m == 29u || m == 36u) { /* CreateRT / CreateDS / CreateOffscreenSurface */
                    uint32_t w = fuel_vm_r32(vm, sp + 4u, &c_ok);
                    uint32_t h = fuel_vm_r32(vm, sp + 8u, &c_ok);
                    uint32_t fmt = fuel_vm_r32(vm, sp + 12u, &c_ok);
                    uint32_t pp = fuel_vm_r32(vm, sp + (m == 36u ? 20u : 28u), &c_ok);
                    if (pp != 0u) fuel_vm_w32(vm, pp, alloc_d3d9_subobj(vm, 160u, 17u, w, h, fmt, 0u, w * 4u, &c_ok), &c_ok);
                } else if (m == 17u) {
                    vm->d3d9_present_calls++;
                } else if (m == 81u || m == 82u || m == 83u || m == 84u) {
                    vm->d3d9_draw_calls++;
                } else if (m == 86u || m == 91u || m == 106u) { /* CreateVertexDecl / VS / PS */
                    uint32_t pp = fuel_vm_r32(vm, sp + 8u, &c_ok);
                    if (pp != 0u) fuel_vm_w32(vm, pp, alloc_d3d9_subobj(vm, 236u, 10u, 0u, 0u, 0u, 0u, 0u, &c_ok), &c_ok);
                } else if (m == 118u) { /* CreateQuery */
                    uint32_t pp = fuel_vm_r32(vm, sp + 8u, &c_ok);
                    if (pp != 0u) fuel_vm_w32(vm, pp, alloc_d3d9_subobj(vm, 227u, 9u, 0u, 0u, 0u, 0u, 0u, &c_ok), &c_ok);
                }
                vm->reg[0] = ret_val;
                vm->reg[4] += pop;
                vm->eip = ret_va;
                continue;
            }
            /* Subobject COM dispatch: Surface(160..176), Tex(177..198), VB(199..212), IB(213..226), Query(227..235), Misc(236..245), Buf(246..250), ConstTbl(252..278), DI8(279..289), DIDev8(290..321) */
            if (slot >= 160u && slot < 322u) {
                uint32_t self = fuel_vm_r32(vm, sp, &c_ok);
                uint32_t pop = 4u;
                uint32_t ret_val = 0u;
                if (slot >= 160u && slot <= 176u) { /* Surface */
                    static const uint8_t kSurfPop[17] = {12,4,4,8,20,16,8,8,4,4,4,12,8,16,4,8,8};
                    uint32_t sm = slot - 160u;
                    pop = kSurfPop[sm];
                    if (sm == 1u) ret_val = 2u;
                    else if (sm == 2u) ret_val = 1u;
                    else if (sm == 12u) { /* GetDesc */
                        uint32_t pd = fuel_vm_r32(vm, sp + 4u, &c_ok);
                        fuel_vm_w32(vm, pd + 0u, fuel_vm_r32(vm, self + 24u, &c_ok), &c_ok);
                        fuel_vm_w32(vm, pd + 4u, 1u, &c_ok);
                        fuel_vm_w32(vm, pd + 24u, fuel_vm_r32(vm, self + 16u, &c_ok), &c_ok);
                        fuel_vm_w32(vm, pd + 28u, fuel_vm_r32(vm, self + 20u, &c_ok), &c_ok);
                    } else if (sm == 13u) { /* LockRect */
                        uint32_t plr = fuel_vm_r32(vm, sp + 4u, &c_ok);
                        uint32_t backing = fuel_vm_r32(vm, self + 8u, &c_ok);
                        if (backing == 0u) {
                            uint32_t sw = fuel_vm_r32(vm, self + 16u, &c_ok);
                            uint32_t sh = fuel_vm_r32(vm, self + 20u, &c_ok);
                            uint32_t need = (sw > 0u && sh > 0u && sw <= 4096u && sh <= 4096u) ? (sw * sh * 4u) : 65536u;
                            if (need > 4u * 1024u * 1024u) need = 4u * 1024u * 1024u;
                            backing = fuel_vm_alloc_guest(vm, need);
                            fuel_vm_w32(vm, self + 8u, backing, &c_ok);
                        }
                        fuel_vm_w32(vm, plr + 0u, fuel_vm_r32(vm, self + 28u, &c_ok), &c_ok);
                        fuel_vm_w32(vm, plr + 4u, backing, &c_ok);
                    }
                } else if (slot >= 177u && slot <= 198u) { /* Texture */
                    static const uint8_t kTexPop[22] = {12,4,4,8,20,16,8,8,4,4,4,8,4,4,8,4,4,12,12,20,8,8};
                    uint32_t tm = slot - 177u;
                    pop = kTexPop[tm];
                    if (tm == 1u) ret_val = 2u;
                    else if (tm == 2u || tm == 13u) ret_val = 1u;
                    else if (tm == 10u) ret_val = 3u;
                    else if (tm == 17u) { /* GetLevelDesc */
                        uint32_t pd = fuel_vm_r32(vm, sp + 8u, &c_ok);
                        fuel_vm_w32(vm, pd + 0u, fuel_vm_r32(vm, self + 24u, &c_ok), &c_ok);
                        fuel_vm_w32(vm, pd + 4u, 3u, &c_ok);
                        fuel_vm_w32(vm, pd + 24u, fuel_vm_r32(vm, self + 16u, &c_ok), &c_ok);
                        fuel_vm_w32(vm, pd + 28u, fuel_vm_r32(vm, self + 20u, &c_ok), &c_ok);
                    } else if (tm == 18u) { /* GetSurfaceLevel */
                        uint32_t pp = fuel_vm_r32(vm, sp + 8u, &c_ok);
                        if (pp != 0u) {
                            uint32_t surf = fuel_vm_r32(vm, self + 32u, &c_ok);
                            if (surf == 0u) {
                                surf = alloc_d3d9_subobj(vm, 160u, 17u,
                                    fuel_vm_r32(vm, self + 16u, &c_ok), fuel_vm_r32(vm, self + 20u, &c_ok),
                                    fuel_vm_r32(vm, self + 24u, &c_ok), 0u, fuel_vm_r32(vm, self + 28u, &c_ok), &c_ok);
                                fuel_vm_w32(vm, surf + 8u, fuel_vm_r32(vm, self + 8u, &c_ok), &c_ok);
                                fuel_vm_w32(vm, surf + 12u, fuel_vm_r32(vm, self + 12u, &c_ok), &c_ok);
                                fuel_vm_w32(vm, self + 32u, surf, &c_ok);
                            }
                            fuel_vm_w32(vm, pp, surf, &c_ok);
                        }
                    } else if (tm == 19u) { /* LockRect */
                        uint32_t plr = fuel_vm_r32(vm, sp + 8u, &c_ok);
                        uint32_t backing = fuel_vm_r32(vm, self + 8u, &c_ok);
                        if (backing == 0u) {
                            uint32_t tw = fuel_vm_r32(vm, self + 16u, &c_ok);
                            uint32_t th = fuel_vm_r32(vm, self + 20u, &c_ok);
                            uint32_t need = (tw > 0u && th > 0u && tw <= 4096u && th <= 4096u) ? (tw * th * 4u) : 65536u;
                            if (need > 4u * 1024u * 1024u) need = 4u * 1024u * 1024u;
                            backing = fuel_vm_alloc_guest(vm, need);
                            fuel_vm_w32(vm, self + 8u, backing, &c_ok);
                        }
                        fuel_vm_w32(vm, plr + 0u, fuel_vm_r32(vm, self + 28u, &c_ok), &c_ok);
                        fuel_vm_w32(vm, plr + 4u, backing, &c_ok);
                    }
                } else if (slot >= 199u && slot <= 226u) { /* VB / IB */
                    static const uint8_t kBufPop[14] = {12,4,4,8,20,16,8,8,4,4,4,20,4,8};
                    uint32_t bm = (slot < 213u) ? (slot - 199u) : (slot - 213u);
                    pop = kBufPop[bm];
                    if (bm == 1u) ret_val = 2u;
                    else if (bm == 2u) ret_val = 1u;
                    else if (bm == 10u) ret_val = (slot < 213u) ? 6u : 7u;
                    else if (bm == 11u) { /* Lock(this, Offset, Size, ppData, Flags) */
                        uint32_t off = fuel_vm_r32(vm, sp + 4u, &c_ok);
                        uint32_t pp = fuel_vm_r32(vm, sp + 12u, &c_ok);
                        uint32_t backing = fuel_vm_r32(vm, self + 8u, &c_ok);
                        uint32_t bsz = fuel_vm_r32(vm, self + 12u, &c_ok);
                        if (pp != 0u) fuel_vm_w32(vm, pp, (off < bsz) ? (backing + off) : backing, &c_ok);
                    }
                } else if (slot >= 227u && slot <= 235u) { /* Query */
                    static const uint8_t kQPop[9] = {12,4,4,8,4,4,8,16,4};
                    uint32_t qm = slot - 227u;
                    pop = kQPop[qm];
                    if (qm == 1u) ret_val = 2u;
                    else if (qm == 2u) ret_val = 1u;
                    else if (qm == 7u) { /* GetData(this, pData, dwSize, dwFlags) */
                        uint32_t pd = fuel_vm_r32(vm, sp + 4u, &c_ok);
                        uint32_t sz = fuel_vm_r32(vm, sp + 8u, &c_ok);
                        if (pd != 0u && sz >= 4u) fuel_vm_w32(vm, pd, 1u, &c_ok);
                        ret_val = 0u; /* S_OK */
                    }
                } else if (slot >= 246u && slot <= 250u) { /* ID3DXBuffer */
                    static const uint8_t kBPop[5] = {12,4,4,4,4};
                    uint32_t bm = slot - 246u;
                    pop = kBPop[bm];
                    if (bm == 1u) ret_val = 2u;
                    else if (bm == 2u) ret_val = 1u;
                    else if (bm == 3u) ret_val = fuel_vm_r32(vm, self + 8u, &c_ok);
                    else if (bm == 4u) ret_val = fuel_vm_r32(vm, self + 12u, &c_ok);
                } else if (slot >= 252u && slot <= 278u) { /* ID3DXConstantTable */
                    static const uint8_t kCTPop[27] = {
                        12,4,4,4,4,8,16,8,12,12,12,8,20,16,20,16,20,16,20,16,20,16,20,20,16,20,20
                    };
                    uint32_t cm = slot - 252u;
                    pop = kCTPop[cm];
                    if (cm == 1u) ret_val = 2u;
                    else if (cm == 2u) ret_val = 1u;
                    else if (cm == 5u) { /* GetDesc */
                        uint32_t pdesc = fuel_vm_r32(vm, sp + 4u, &c_ok);
                        if (pdesc != 0u) {
                            fuel_vm_w32(vm, pdesc + 0u, 0u, &c_ok);
                            fuel_vm_w32(vm, pdesc + 4u, 0xFFFF0300u, &c_ok);
                            fuel_vm_w32(vm, pdesc + 8u, 0u, &c_ok); /* 0 constants */
                        }
                    } else if (cm == 6u) {
                        uint32_t pcnt = fuel_vm_r32(vm, sp + 12u, &c_ok);
                        if (pcnt != 0u) fuel_vm_w32(vm, pcnt, 0u, &c_ok);
                    }
                } else if (slot >= 279u && slot <= 289u) { /* IDirectInput8A */
                    static const uint8_t kDIPop[11] = {12,4,4,16,20,8,8,12,12,20,16};
                    uint32_t dm = slot - 279u;
                    pop = kDIPop[dm];
                    if (dm == 1u) ret_val = 2u;
                    else if (dm == 2u) ret_val = 1u;
                    else if (dm == 3u) { /* CreateDevice(this, rguid, lplpDirectInputDevice, pUnkOuter) */
                        uint32_t pp_dev = fuel_vm_r32(vm, sp + 8u, &c_ok);
                        if (pp_dev != 0u) {
                            fuel_vm_w32(vm, pp_dev, alloc_d3d9_subobj(vm, 290u, 32u, 0u, 0u, 0u, 0u, 0u, &c_ok), &c_ok);
                        }
                    }
                } else if (slot >= 290u && slot <= 321u) { /* IDirectInputDevice8A */
                    static const uint8_t kDIDPop[32] = {
                        12,4,4,8,16,20,24,4,4,12,16,8,8,12,12,12,12,8,20,8,12,12,8,12,8,4,12,16,8,8,12,8
                    };
                    uint32_t ddm = slot - 290u;
                    pop = kDIDPop[ddm];
                    if (ddm == 1u) ret_val = 2u;
                    else if (ddm == 2u) ret_val = 1u;
                    else if (ddm == 9u) { /* GetDeviceState(this, cbData, lpvData) */
                        uint32_t cb = fuel_vm_r32(vm, sp + 4u, &c_ok);
                        uint32_t pd = fuel_vm_r32(vm, sp + 8u, &c_ok);
                        if (pd != 0u && cb <= 1024u) {
                            for (uint32_t i = 0u; i < cb; ++i) fuel_vm_w8(vm, pd + i, 0u, &c_ok);
                        }
                    } else if (ddm == 10u) { /* GetDeviceData */
                        uint32_t pd_cnt = fuel_vm_r32(vm, sp + 12u, &c_ok);
                        if (pd_cnt != 0u) fuel_vm_w32(vm, pd_cnt, 0u, &c_ok);
                    }
                } else { /* Shader / VertexDecl / StateBlock */
                    static const uint8_t kMPop[10] = {12,4,4,8,12,8,4,4,4,4};
                    uint32_t mm = slot - 236u;
                    pop = kMPop[mm];
                    if (mm == 1u) ret_val = 2u;
                    else if (mm == 2u) ret_val = 1u;
                }
                vm->reg[0] = ret_val;
                vm->reg[4] += pop;
                vm->eip = ret_va;
                continue;
            }
            snprintf(vm->halt_reason, sizeof(vm->halt_reason), "Unknown COM slot %u from 0x%08x", slot, ret_va);
            vm->halted = true;
            break;
        }

        uint32_t ins_va = vm->eip;
        bool ok = true;
        bool is_16 = false;
        bool use_fs = false;
        int rep_mode = 0; /* 1=REPNE, 2=REP/REPE */

        uint8_t op = 0u;
        for (int p = 0; p < 4; ++p) {
            op = (uint8_t)fetch8(vm, &ok);
            if (!ok) break;
            if (op == 0x66u) is_16 = true;
            else if (op == 0x64u) use_fs = true;
            else if (op == 0xF2u) rep_mode = 1;
            else if (op == 0xF3u) rep_mode = 2;
            else if (op == 0x2Eu || op == 0x3Eu || op == 0x36u || op == 0x26u) continue;
            else break;
        }
        if (!ok) {
            vm->halted = true;
            snprintf(vm->halt_reason, sizeof(vm->halt_reason), "Memory read fault at EIP=0x%08x", ins_va);
            break;
        }

        switch (op) {
        /* ALU r/m8, r8 (00,08,10,18,20,28,30,38) & ALU r8, r/m8 (+2) */
        case 0x00u: case 0x08u: case 0x10u: case 0x18u: case 0x20u: case 0x28u: case 0x30u: case 0x38u:
        case 0x02u: case 0x0Au: case 0x12u: case 0x1Au: case 0x22u: case 0x2Au: case 0x32u: case 0x3Au: {
            int alu_op = (op >> 3) & 7;
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint8_t lhs = (op & 2u) ? (uint8_t)get_reg8(vm, t.reg_field) : read_rm8(vm, &t, &ok);
            uint8_t rhs = (op & 2u) ? read_rm8(vm, &t, &ok) : (uint8_t)get_reg8(vm, t.reg_field);
            bool wb = false;
            uint8_t r = alu8(vm, alu_op, lhs, rhs, &wb);
            if (wb) {
                if (op & 2u) set_reg8(vm, t.reg_field, r);
                else write_rm8(vm, &t, r, &ok);
            }
            break;
        }
        /* ALU r/m32, r32 (01..39) & ALU r32, r/m32 (03..3B) */
        case 0x01u: case 0x09u: case 0x11u: case 0x19u: case 0x21u: case 0x29u: case 0x31u: case 0x39u:
        case 0x03u: case 0x0Bu: case 0x13u: case 0x1Bu: case 0x23u: case 0x2Bu: case 0x33u: case 0x3Bu: {
            int alu_op = (op >> 3) & 7;
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t lhs = (op & 2u) ? vm->reg[t.reg_field] : read_rm32(vm, &t, is_16, &ok);
            uint32_t rhs = (op & 2u) ? read_rm32(vm, &t, is_16, &ok) : vm->reg[t.reg_field];
            bool wb = false;
            uint32_t r = alu_w(vm, is_16, alu_op, lhs, rhs, &wb);
            if (wb) {
                if (op & 2u) vm->reg[t.reg_field] = is_16 ? ((vm->reg[t.reg_field] & 0xFFFF0000u) | (r & 0xFFFFu)) : r;
                else write_rm32(vm, &t, r, is_16, &ok);
            }
            break;
        }
        /* ALU AL, imm8 & ALU EAX, imm32 */
        case 0x04u: case 0x0Cu: case 0x14u: case 0x1Cu: case 0x24u: case 0x2Cu: case 0x34u: case 0x3Cu: {
            bool wb = false;
            uint8_t imm = (uint8_t)fetch8(vm, &ok);
            uint8_t r = alu8(vm, (op >> 3) & 7, (uint8_t)(vm->reg[0] & 0xFFu), imm, &wb);
            if (wb) set_reg8(vm, 0, r);
            break;
        }
        case 0x05u: case 0x0Du: case 0x15u: case 0x1Du: case 0x25u: case 0x2Du: case 0x35u: case 0x3Du: {
            bool wb = false;
            uint32_t imm = is_16 ? fetch16(vm, &ok) : fetch32(vm, &ok);
            uint32_t r = alu_w(vm, is_16, (op >> 3) & 7, vm->reg[0], imm, &wb);
            if (wb) vm->reg[0] = is_16 ? ((vm->reg[0] & 0xFFFF0000u) | (r & 0xFFFFu)) : r;
            break;
        }
        /* INC / DEC reg32 */
        case 0x40u: case 0x41u: case 0x42u: case 0x43u: case 0x44u: case 0x45u: case 0x46u: case 0x47u: {
            uint32_t saved_cf = vm->eflags & CF_BIT;
            bool wb = false;
            uint32_t r = alu_w(vm, is_16, 0, vm->reg[op & 7u], 1u, &wb);
            vm->reg[op & 7u] = is_16 ? ((vm->reg[op & 7u] & 0xFFFF0000u) | (r & 0xFFFFu)) : r;
            vm->eflags = (vm->eflags & ~CF_BIT) | saved_cf;
            break;
        }
        case 0x48u: case 0x49u: case 0x4Au: case 0x4Bu: case 0x4Cu: case 0x4Du: case 0x4Eu: case 0x4Fu: {
            uint32_t saved_cf = vm->eflags & CF_BIT;
            bool wb = false;
            uint32_t r = alu_w(vm, is_16, 5, vm->reg[op & 7u], 1u, &wb);
            vm->reg[op & 7u] = is_16 ? ((vm->reg[op & 7u] & 0xFFFF0000u) | (r & 0xFFFFu)) : r;
            vm->eflags = (vm->eflags & ~CF_BIT) | saved_cf;
            break;
        }
        /* PUSH / POP reg32 */
        case 0x50u: case 0x51u: case 0x52u: case 0x53u: case 0x54u: case 0x55u: case 0x56u: case 0x57u:
            push32(vm, vm->reg[op & 7u], &ok);
            break;
        case 0x58u: case 0x59u: case 0x5Au: case 0x5Bu: case 0x5Cu: case 0x5Du: case 0x5Eu: case 0x5Fu:
            vm->reg[op & 7u] = pop32(vm, &ok);
            break;
        case 0x60u: /* PUSHAD */ {
            uint32_t old_esp = vm->reg[4];
            for (int r = 0; r < 8; ++r) push32(vm, r == 4 ? old_esp : vm->reg[r], &ok);
            break;
        }
        case 0x61u: /* POPAD */
            for (int r = 7; r >= 0; --r) {
                uint32_t v = pop32(vm, &ok);
                if (r != 4) vm->reg[r] = v;
            }
            break;
        case 0x68u: /* PUSH imm32 */
            push32(vm, fetch32(vm, &ok), &ok);
            break;
        case 0x6Au: /* PUSH imm8 sext */
            push32(vm, (uint32_t)(int32_t)(int8_t)fetch8(vm, &ok), &ok);
            break;
        case 0x69u: case 0x6Bu: /* IMUL r32, r/m32, imm */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            int32_t rhs = (int32_t)read_rm32(vm, &t, is_16, &ok);
            int32_t imm = (op == 0x6Bu) ? (int32_t)(int8_t)fetch8(vm, &ok) : (int32_t)fetch32(vm, &ok);
            vm->reg[t.reg_field] = (uint32_t)((int64_t)rhs * (int64_t)imm);
            break;
        }
        /* Jcc short (0x70..0x7F) */
        case 0x70u: case 0x71u: case 0x72u: case 0x73u: case 0x74u: case 0x75u: case 0x76u: case 0x77u:
        case 0x78u: case 0x79u: case 0x7Au: case 0x7Bu: case 0x7Cu: case 0x7Du: case 0x7Eu: case 0x7Fu: {
            int8_t rel = (int8_t)fetch8(vm, &ok);
            if (eval_cc(vm, op & 0xF)) vm->eip += (uint32_t)(int32_t)rel;
            break;
        }
        case 0x80u: /* Grp1 r/m8, imm8 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint8_t imm = (uint8_t)fetch8(vm, &ok);
            bool wb = false;
            uint8_t r = alu8(vm, t.reg_field, read_rm8(vm, &t, &ok), imm, &wb);
            if (wb) write_rm8(vm, &t, r, &ok);
            break;
        }
        case 0x81u: case 0x83u: /* Grp1 r/m32, imm */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t imm = (op == 0x83u)
                ? (uint32_t)(int32_t)(int8_t)fetch8(vm, &ok)
                : (is_16 ? fetch16(vm, &ok) : fetch32(vm, &ok));
            bool wb = false;
            uint32_t r = alu_w(vm, is_16, t.reg_field, read_rm32(vm, &t, is_16, &ok), imm, &wb);
            if (wb) write_rm32(vm, &t, r, is_16, &ok);
            break;
        }
        case 0x84u: /* TEST r/m8, r8 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint8_t r = read_rm8(vm, &t, &ok) & (uint8_t)get_reg8(vm, t.reg_field);
            vm->eflags &= ~(CF_BIT | OF_BIT);
            set_szp8(vm, r);
            break;
        }
        case 0x85u: /* TEST r/m32, r32 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t r = read_rm32(vm, &t, is_16, &ok) & vm->reg[t.reg_field];
            vm->eflags &= ~(CF_BIT | OF_BIT);
            if (is_16) set_szp16(vm, (uint16_t)r);
            else set_szp32(vm, r);
            break;
        }
        case 0x86u: /* XCHG r8, r/m8 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint8_t a = (uint8_t)get_reg8(vm, t.reg_field);
            uint8_t b = read_rm8(vm, &t, &ok);
            set_reg8(vm, t.reg_field, b);
            write_rm8(vm, &t, a, &ok);
            break;
        }
        case 0x87u: /* XCHG r32, r/m32 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t a = vm->reg[t.reg_field];
            uint32_t b = read_rm32(vm, &t, is_16, &ok);
            vm->reg[t.reg_field] = is_16 ? ((a & 0xFFFF0000u) | (b & 0xFFFFu)) : b;
            write_rm32(vm, &t, a, is_16, &ok);
            break;
        }
        case 0x88u: /* MOV r/m8, r8 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            write_rm8(vm, &t, (uint8_t)get_reg8(vm, t.reg_field), &ok);
            break;
        }
        case 0x89u: /* MOV r/m32, r32 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            write_rm32(vm, &t, vm->reg[t.reg_field], is_16, &ok);
            break;
        }
        case 0x8Au: /* MOV r8, r/m8 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            set_reg8(vm, t.reg_field, read_rm8(vm, &t, &ok));
            break;
        }
        case 0x8Bu: /* MOV r32, r/m32 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t v = read_rm32(vm, &t, is_16, &ok);
            vm->reg[t.reg_field] = is_16 ? ((vm->reg[t.reg_field] & 0xFFFF0000u) | (v & 0xFFFFu)) : v;
            break;
        }
        case 0x8Cu: /* MOV r/m16, Sreg */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t s = (t.reg_field == 4u) ? 0x3Bu : 0x23u;
            write_rm32(vm, &t, s, true, &ok);
            break;
        }
        case 0x8Du: /* LEA r32, m */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            vm->reg[t.reg_field] = t.ea;
            break;
        }
        case 0x8Eu: /* MOV Sreg, r/m16 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            (void)read_rm32(vm, &t, true, &ok);
            break;
        }
        case 0x8Fu: /* POP r/m32 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t v = pop32(vm, &ok);
            write_rm32(vm, &t, v, is_16, &ok);
            break;
        }
        case 0x90u: /* NOP */
            break;
        case 0x91u: case 0x92u: case 0x93u: case 0x94u: case 0x95u: case 0x96u: case 0x97u: /* XCHG EAX, r32 */ {
            uint32_t tmp = vm->reg[0];
            vm->reg[0] = vm->reg[op & 7u];
            vm->reg[op & 7u] = tmp;
            break;
        }
        case 0x98u: /* CWDE / CBW */
            vm->reg[0] = is_16
                ? ((vm->reg[0] & 0xFFFF0000u) | ((uint32_t)(uint16_t)(int16_t)(int8_t)(vm->reg[0] & 0xFFu)))
                : (uint32_t)(int32_t)(int16_t)(vm->reg[0] & 0xFFFFu);
            break;
        case 0x99u: /* CDQ */
            vm->reg[2] = (vm->reg[0] & 0x80000000u) ? 0xFFFFFFFFu : 0u;
            break;
        case 0x9Bu: /* FWAIT */
            break;
        case 0x9Cu: /* PUSHFD */
            push32(vm, vm->eflags, &ok);
            break;
        case 0x9Du: /* POPFD */
            vm->eflags = (pop32(vm, &ok) & 0x0003FFFFu) | 0x202u;
            break;
        case 0x9Eu: /* SAHF */
            vm->eflags = (vm->eflags & 0xFFFFFF00u) | ((vm->reg[0] >> 8) & 0xD5u) | 0x02u;
            break;
        case 0x9Fu: /* LAHF */
            set_reg8(vm, 4, (uint8_t)(vm->eflags & 0xFFu));
            break;
        case 0xA0u: case 0xA1u: case 0xA2u: case 0xA3u: /* MOV AL/EAX <-> moffs32 */ {
            uint32_t addr = fetch32(vm, &ok) + (use_fs ? vm->fs_base : 0u);
            if (op == 0xA0u) set_reg8(vm, 0, fuel_vm_r8(vm, addr, &ok));
            else if (op == 0xA1u) vm->reg[0] = fuel_vm_r32(vm, addr, &ok);
            else if (op == 0xA2u) fuel_vm_w8(vm, addr, (uint8_t)get_reg8(vm, 0), &ok);
            else fuel_vm_w32(vm, addr, vm->reg[0], &ok);
            break;
        }
        case 0xA4u: case 0xA5u: /* MOVSB / MOVSD */ {
            uint32_t step = (op == 0xA4u) ? 1u : (is_16 ? 2u : 4u);
            uint32_t cnt = (rep_mode != 0) ? vm->reg[1] : 1u;
            for (uint32_t i = 0u; i < cnt && ok; ++i) {
                if (step == 1u) fuel_vm_w8(vm, vm->reg[7], fuel_vm_r8(vm, vm->reg[6], &ok), &ok);
                else fuel_vm_w32(vm, vm->reg[7], fuel_vm_r32(vm, vm->reg[6], &ok), &ok);
                vm->reg[6] += step;
                vm->reg[7] += step;
            }
            if (rep_mode != 0) vm->reg[1] = 0u;
            break;
        }
        case 0xA6u: case 0xA7u: /* CMPSB / CMPSD */ {
            uint32_t step = (op == 0xA6u) ? 1u : (is_16 ? 2u : 4u);
            uint32_t cnt = (rep_mode != 0) ? vm->reg[1] : 1u;
            bool wb = false;
            while (cnt > 0u && ok) {
                if (step == 1u) {
                    (void)alu8(vm, 7, fuel_vm_r8(vm, vm->reg[6], &ok), fuel_vm_r8(vm, vm->reg[7], &ok), &wb);
                } else {
                    (void)alu32(vm, 7, fuel_vm_r32(vm, vm->reg[6], &ok), fuel_vm_r32(vm, vm->reg[7], &ok), &wb);
                }
                vm->reg[6] += step;
                vm->reg[7] += step;
                cnt--;
                if (rep_mode == 2 && !(vm->eflags & ZF_BIT)) break;
                if (rep_mode == 1 && (vm->eflags & ZF_BIT)) break;
            }
            if (rep_mode != 0) vm->reg[1] = cnt;
            break;
        }
        case 0xAAu: case 0xABu: /* STOSB / STOSD */ {
            uint32_t step = (op == 0xAAu) ? 1u : (is_16 ? 2u : 4u);
            uint32_t cnt = (rep_mode != 0) ? vm->reg[1] : 1u;
            for (uint32_t i = 0u; i < cnt && ok; ++i) {
                if (step == 1u) fuel_vm_w8(vm, vm->reg[7], (uint8_t)(vm->reg[0] & 0xFFu), &ok);
                else fuel_vm_w32(vm, vm->reg[7], vm->reg[0], &ok);
                vm->reg[7] += step;
            }
            if (rep_mode != 0) vm->reg[1] = 0u;
            break;
        }
        case 0xAEu: case 0xAFu: /* SCASB / SCASD */ {
            uint32_t step = (op == 0xAEu) ? 1u : (is_16 ? 2u : 4u);
            uint32_t cnt = (rep_mode != 0) ? vm->reg[1] : 1u;
            bool wb = false;
            while (cnt > 0u && ok) {
                if (step == 1u) {
                    (void)alu8(vm, 7, (uint8_t)get_reg8(vm, 0), fuel_vm_r8(vm, vm->reg[7], &ok), &wb);
                } else {
                    (void)alu32(vm, 7, vm->reg[0], fuel_vm_r32(vm, vm->reg[7], &ok), &wb);
                }
                vm->reg[7] += step;
                cnt--;
                if (rep_mode == 2 && !(vm->eflags & ZF_BIT)) break;
                if (rep_mode == 1 && (vm->eflags & ZF_BIT)) break;
            }
            if (rep_mode != 0) vm->reg[1] = cnt;
            break;
        }
        case 0xA8u: /* TEST AL, imm8 */ {
            uint8_t r = (uint8_t)(vm->reg[0] & 0xFFu) & (uint8_t)fetch8(vm, &ok);
            vm->eflags &= ~(CF_BIT | OF_BIT);
            set_szp8(vm, r);
            break;
        }
        case 0xA9u: /* TEST EAX, imm32 */ {
            uint32_t r = is_16 ? ((vm->reg[0] & 0xFFFFu) & fetch16(vm, &ok)) : (vm->reg[0] & fetch32(vm, &ok));
            vm->eflags &= ~(CF_BIT | OF_BIT);
            if (is_16) set_szp16(vm, (uint16_t)r);
            else set_szp32(vm, r);
            break;
        }
        case 0xB0u: case 0xB1u: case 0xB2u: case 0xB3u: case 0xB4u: case 0xB5u: case 0xB6u: case 0xB7u:
            set_reg8(vm, op & 7u, (uint8_t)fetch8(vm, &ok));
            break;
        case 0xB8u: case 0xB9u: case 0xBAu: case 0xBBu: case 0xBCu: case 0xBDu: case 0xBEu: case 0xBFu:
            vm->reg[op & 7u] = is_16 ? ((vm->reg[op & 7u] & 0xFFFF0000u) | fetch16(vm, &ok)) : fetch32(vm, &ok);
            break;
        case 0xC0u: case 0xC1u: case 0xD0u: case 0xD1u: case 0xD2u: case 0xD3u: /* shifts */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t cnt = (op == 0xC0u || op == 0xC1u)
                ? fetch8(vm, &ok)
                : ((op == 0xD2u || op == 0xD3u) ? (vm->reg[1] & 31u) : 1u);
            if (op == 0xC0u || op == 0xD0u || op == 0xD2u) {
                uint8_t v = read_rm8(vm, &t, &ok);
                write_rm8(vm, &t, (uint8_t)shift32(vm, t.reg_field, v, cnt & 7u), &ok);
            } else {
                write_rm32(vm, &t, shift32(vm, t.reg_field, read_rm32(vm, &t, is_16, &ok), cnt), is_16, &ok);
            }
            break;
        }
        case 0xC2u: /* RET imm16 */ {
            uint16_t imm = fetch16(vm, &ok);
            vm->eip = pop32(vm, &ok);
            vm->reg[4] += imm;
            break;
        }
        case 0xC3u: /* RET */
            vm->eip = pop32(vm, &ok);
            break;
        case 0xC6u: /* MOV r/m8, imm8 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            write_rm8(vm, &t, (uint8_t)fetch8(vm, &ok), &ok);
            break;
        }
        case 0xC7u: /* MOV r/m32, imm32 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            write_rm32(vm, &t, is_16 ? fetch16(vm, &ok) : fetch32(vm, &ok), is_16, &ok);
            break;
        }
        case 0xC9u: /* LEAVE */
            vm->reg[4] = vm->reg[5];
            vm->reg[5] = pop32(vm, &ok);
            break;
        case 0xE8u: /* CALL rel32 */ {
            int32_t rel = (int32_t)fetch32(vm, &ok);
            push32(vm, vm->eip, &ok);
            vm->eip += (uint32_t)rel;
            break;
        }
        case 0xE9u: /* JMP rel32 */
            vm->eip += fetch32(vm, &ok);
            break;
        case 0xEBu: /* JMP rel8 */ {
            int8_t rel = (int8_t)fetch8(vm, &ok);
            vm->eip += (uint32_t)(int32_t)rel;
            break;
        }
        case 0xF8u: /* CLC */
            vm->eflags &= ~CF_BIT;
            break;
        case 0xF9u: /* STC */
            vm->eflags |= CF_BIT;
            break;
        case 0xFCu: /* CLD */
            vm->eflags &= ~(1u << 10);
            break;
        case 0xFDu: /* STD */
            vm->eflags |= (1u << 10);
            break;
        case 0xE2u: /* LOOP rel8 */ {
            int8_t rel = (int8_t)fetch8(vm, &ok);
            vm->reg[1] -= 1u;
            if (vm->reg[1] != 0u) vm->eip += (uint32_t)(int32_t)rel;
            break;
        }
        /* Minimal x87 FPU (D8..DF) supporting MSVC CRT _fpmath, doubles, floats, int32 conversions */
        case 0xD8u: case 0xD9u: case 0xDAu: case 0xDBu:
        case 0xDCu: case 0xDDu: case 0xDEu: case 0xDFu: {
            uint8_t next_b = fuel_vm_r8(vm, vm->eip, &ok);
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            if (!t.is_reg) {
                if (op == 0xD8u) {
                    float m = rd_f32_guest(vm, t.ea, &ok);
                    double *st0 = &vm->fpu_st[vm->fpu_top];
                    if (t.reg_field == 0u) *st0 += (double)m;
                    else if (t.reg_field == 1u) *st0 *= (double)m;
                    else if (t.reg_field == 4u) *st0 -= (double)m;
                    else if (t.reg_field == 6u) *st0 /= (double)m;
                } else if (op == 0xD9u) {
                    if (t.reg_field == 0u) fpu_push(vm, (double)rd_f32_guest(vm, t.ea, &ok));
                    else if (t.reg_field == 2u) wr_f32_guest(vm, t.ea, (float)vm->fpu_st[vm->fpu_top], &ok);
                    else if (t.reg_field == 3u) wr_f32_guest(vm, t.ea, (float)fpu_pop(vm), &ok);
                    else if (t.reg_field == 5u) (void)fuel_vm_r16(vm, t.ea, &ok); /* FLDCW */
                    else if (t.reg_field == 7u) fuel_vm_w16(vm, t.ea, 0x027Fu, &ok); /* FNSTCW */
                } else if (op == 0xDBu) {
                    if (t.reg_field == 0u) fpu_push(vm, (double)(int32_t)fuel_vm_r32(vm, t.ea, &ok));
                    else if (t.reg_field == 2u) fuel_vm_w32(vm, t.ea, (uint32_t)(int32_t)vm->fpu_st[vm->fpu_top], &ok);
                    else if (t.reg_field == 3u) fuel_vm_w32(vm, t.ea, (uint32_t)(int32_t)fpu_pop(vm), &ok);
                } else if (op == 0xDCu) {
                    double m = rd_f64_guest(vm, t.ea, &ok);
                    double *st0 = &vm->fpu_st[vm->fpu_top];
                    if (t.reg_field == 0u) *st0 += m;
                    else if (t.reg_field == 1u) *st0 *= m;
                    else if (t.reg_field == 4u) *st0 -= m;
                    else if (t.reg_field == 6u) *st0 /= m;
                } else if (op == 0xDDu) {
                    if (t.reg_field == 0u) fpu_push(vm, rd_f64_guest(vm, t.ea, &ok));
                    else if (t.reg_field == 2u) wr_f64_guest(vm, t.ea, vm->fpu_st[vm->fpu_top], &ok);
                    else if (t.reg_field == 3u) wr_f64_guest(vm, t.ea, fpu_pop(vm), &ok);
                    else if (t.reg_field == 7u) fuel_vm_w16(vm, t.ea, 0u, &ok); /* FNSTSW */
                } else if (op == 0xDFu) {
                    if (t.reg_field == 5u) {
                        uint64_t lo = fuel_vm_r32(vm, t.ea, &ok);
                        uint64_t hi = fuel_vm_r32(vm, t.ea + 4u, &ok);
                        fpu_push(vm, (double)(int64_t)((hi << 32) | lo));
                    } else if (t.reg_field == 7u) {
                        int64_t iv = (int64_t)fpu_pop(vm);
                        fuel_vm_w32(vm, t.ea, (uint32_t)((uint64_t)iv & 0xFFFFFFFFu), &ok);
                        fuel_vm_w32(vm, t.ea + 4u, (uint32_t)((uint64_t)iv >> 32), &ok);
                    }
                }
            } else {
                /* Register FPU ops */
                int st_idx = (vm->fpu_top + (next_b & 7u)) & 7;
                if (op == 0xD9u && next_b == 0xE8u) fpu_push(vm, 1.0);
                else if (op == 0xD9u && next_b == 0xEEu) fpu_push(vm, 0.0);
                else if (op == 0xD9u && next_b == 0xE0u) vm->fpu_st[vm->fpu_top] = -vm->fpu_st[vm->fpu_top];
                else if (op == 0xDBu && next_b == 0xE3u) vm->fpu_top = 0; /* FNINIT */
                else if (op == 0xDDu && (next_b & 0xF8u) == 0xD8u) (void)fpu_pop(vm); /* FSTP ST(i) */
                else if (op == 0xDEu && (next_b & 0xF8u) == 0xC0u) {
                    vm->fpu_st[st_idx] += vm->fpu_st[vm->fpu_top]; (void)fpu_pop(vm);
                } else if (op == 0xDEu && (next_b & 0xF8u) == 0xC8u) {
                    vm->fpu_st[st_idx] *= vm->fpu_st[vm->fpu_top]; (void)fpu_pop(vm);
                } else if (op == 0xDFu && next_b == 0xE0u) {
                    vm->reg[0] &= 0xFFFF0000u; /* FNSTSW AX */
                }
            }
            break;
        }
        case 0xF6u: /* Grp3 r/m8 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint8_t v = read_rm8(vm, &t, &ok);
            if (t.reg_field == 0u || t.reg_field == 1u) {
                uint8_t r = v & (uint8_t)fetch8(vm, &ok);
                vm->eflags &= ~(CF_BIT | OF_BIT);
                set_szp8(vm, r);
            } else if (t.reg_field == 2u) {
                write_rm8(vm, &t, (uint8_t)~v, &ok);
            } else if (t.reg_field == 3u) {
                bool wb = false;
                write_rm8(vm, &t, alu8(vm, 5, 0u, v, &wb), &ok);
            } else {
                goto unsupported_op;
            }
            break;
        }
        case 0xF7u: /* Grp3 r/m32 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t v = read_rm32(vm, &t, is_16, &ok);
            if (t.reg_field == 0u || t.reg_field == 1u) {
                uint32_t r = v & (is_16 ? fetch16(vm, &ok) : fetch32(vm, &ok));
                vm->eflags &= ~(CF_BIT | OF_BIT);
                if (is_16) set_szp16(vm, (uint16_t)r);
                else set_szp32(vm, r);
            } else if (t.reg_field == 2u) {
                write_rm32(vm, &t, ~v, is_16, &ok);
            } else if (t.reg_field == 3u) {
                bool wb = false;
                write_rm32(vm, &t, alu_w(vm, is_16, 5, 0u, v, &wb), is_16, &ok);
            } else if (t.reg_field == 4u) {
                uint64_t p = (uint64_t)vm->reg[0] * (uint64_t)v;
                vm->reg[0] = (uint32_t)(p & 0xFFFFFFFFu);
                vm->reg[2] = (uint32_t)(p >> 32);
            } else if (t.reg_field == 5u) {
                int64_t p = (int64_t)(int32_t)vm->reg[0] * (int64_t)(int32_t)v;
                vm->reg[0] = (uint32_t)(uint64_t)p;
                vm->reg[2] = (uint32_t)((uint64_t)p >> 32);
            } else if (t.reg_field == 6u && v != 0u) {
                uint64_t num = ((uint64_t)vm->reg[2] << 32) | vm->reg[0];
                vm->reg[0] = (uint32_t)(num / v);
                vm->reg[2] = (uint32_t)(num % v);
            } else if (t.reg_field == 7u && v != 0u) {
                int64_t num = (int64_t)(((uint64_t)vm->reg[2] << 32) | vm->reg[0]);
                vm->reg[0] = (uint32_t)(num / (int32_t)v);
                vm->reg[2] = (uint32_t)(num % (int32_t)v);
            } else {
                goto unsupported_op;
            }
            break;
        }
        case 0xFEu: /* Grp4 INC/DEC r/m8 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t saved_cf = vm->eflags & CF_BIT;
            bool wb = false;
            if (t.reg_field == 0u) {
                write_rm8(vm, &t, alu8(vm, 0, read_rm8(vm, &t, &ok), 1u, &wb), &ok);
            } else if (t.reg_field == 1u) {
                write_rm8(vm, &t, alu8(vm, 5, read_rm8(vm, &t, &ok), 1u, &wb), &ok);
            } else {
                goto unsupported_op;
            }
            vm->eflags = (vm->eflags & ~CF_BIT) | saved_cf;
            break;
        }
        case 0xFFu: /* Grp5 r/m32 */ {
            ModRmTarget t = decode_modrm(vm, use_fs, &ok);
            uint32_t saved_cf = vm->eflags & CF_BIT;
            bool wb = false;
            if (t.reg_field == 0u) {
                write_rm32(vm, &t, alu_w(vm, is_16, 0, read_rm32(vm, &t, is_16, &ok), 1u, &wb), is_16, &ok);
                vm->eflags = (vm->eflags & ~CF_BIT) | saved_cf;
            } else if (t.reg_field == 1u) {
                write_rm32(vm, &t, alu_w(vm, is_16, 5, read_rm32(vm, &t, is_16, &ok), 1u, &wb), is_16, &ok);
                vm->eflags = (vm->eflags & ~CF_BIT) | saved_cf;
            } else if (t.reg_field == 2u) {
                uint32_t target = read_rm32(vm, &t, false, &ok);
                push32(vm, vm->eip, &ok);
                vm->eip = target;
            } else if (t.reg_field == 4u) {
                vm->eip = read_rm32(vm, &t, false, &ok);
            } else if (t.reg_field == 6u) {
                push32(vm, read_rm32(vm, &t, false, &ok), &ok);
            } else {
                goto unsupported_op;
            }
            break;
        }
        case 0x0Fu: {
            uint8_t op2 = (uint8_t)fetch8(vm, &ok);
            if (op2 >= 0x80u && op2 <= 0x8Fu) {
                int32_t rel = (int32_t)fetch32(vm, &ok);
                if (eval_cc(vm, op2 & 0xF)) vm->eip += (uint32_t)rel;
            } else if (op2 == 0x31u) { /* RDTSC */
                uint64_t t = fuel_monotonic_ms() * 1000000ULL;
                vm->reg[0] = (uint32_t)(t & 0xFFFFFFFFu);
                vm->reg[2] = (uint32_t)(t >> 32);
            } else if (op2 == 0xA2u) { /* CPUID */
                if (vm->reg[0] == 0u) {
                    vm->reg[0] = 1u;
                    vm->reg[3] = 0x756E6547u; /* "Genu" */
                    vm->reg[2] = 0x49656E69u; /* "ineI" */
                    vm->reg[1] = 0x6C65746Eu; /* "ntel" */
                } else {
                    vm->reg[0] = 0x000006F8u;
                    vm->reg[3] = 0u;
                    vm->reg[1] = 0x00000201u; /* SSE3 */
                    vm->reg[2] = (1u << 25) | (1u << 26) | (1u << 0); /* SSE + SSE2 + FPU */
                }
            } else if (op2 >= 0x90u && op2 <= 0x9Fu) {
                ModRmTarget t = decode_modrm(vm, use_fs, &ok);
                write_rm8(vm, &t, eval_cc(vm, op2 & 0xF) ? 1u : 0u, &ok);
            } else if (op2 >= 0x40u && op2 <= 0x4Fu) {
                ModRmTarget t = decode_modrm(vm, use_fs, &ok);
                uint32_t rhs = read_rm32(vm, &t, is_16, &ok);
                if (eval_cc(vm, op2 & 0xF)) vm->reg[t.reg_field] = rhs;
            } else if (op2 == 0xA4u || op2 == 0xA5u || op2 == 0xACu || op2 == 0xADu) { /* SHLD / SHRD */
                ModRmTarget t = decode_modrm(vm, use_fs, &ok);
                uint32_t cnt = ((op2 & 1u) ? vm->reg[1] : fetch8(vm, &ok)) & 31u;
                uint32_t dst = read_rm32(vm, &t, is_16, &ok);
                uint32_t src = vm->reg[t.reg_field];
                if (cnt != 0u) {
                    bool cf = false;
                    uint32_t res = dst;
                    if (op2 < 0xA8u) { /* SHLD */
                        cf = ((dst >> (32u - cnt)) & 1u) != 0u;
                        res = (dst << cnt) | (src >> (32u - cnt));
                    } else { /* SHRD */
                        cf = ((dst >> (cnt - 1u)) & 1u) != 0u;
                        res = (dst >> cnt) | (src << (32u - cnt));
                    }
                    vm->eflags = (vm->eflags & ~CF_BIT) | (cf ? CF_BIT : 0u);
                    set_szp32(vm, res);
                    write_rm32(vm, &t, res, is_16, &ok);
                }
            } else if (op2 == 0xA3u || op2 == 0xABu || op2 == 0xB3u || op2 == 0xBBu) {
                /* BT / BTS / BTR / BTC r/m32, r32 */
                ModRmTarget t = decode_modrm(vm, use_fs, &ok);
                uint32_t val = 0u, bit = 0u, ea = t.ea;
                if (t.is_reg) {
                    bit = vm->reg[t.reg_field] & (is_16 ? 15u : 31u);
                    val = read_rm32(vm, &t, is_16, &ok);
                } else {
                    int32_t boff = is_16 ? (int32_t)(int16_t)vm->reg[t.reg_field]
                                         : (int32_t)vm->reg[t.reg_field];
                    int32_t shift = is_16 ? 16 : 32;
                    int32_t words = (boff >= 0) ? (boff / shift) : ((boff - (shift - 1)) / shift);
                    bit = (uint32_t)(boff - words * shift);
                    ea = t.ea + (uint32_t)(words * (is_16 ? 2 : 4));
                    val = is_16 ? (uint32_t)fuel_vm_r16(vm, ea, &ok) : fuel_vm_r32(vm, ea, &ok);
                }
                uint32_t mask = 1u << bit;
                vm->eflags = (vm->eflags & ~CF_BIT) | ((val & mask) ? CF_BIT : 0u);
                if (op2 == 0xABu) val |= mask;
                else if (op2 == 0xB3u) val &= ~mask;
                else if (op2 == 0xBBu) val ^= mask;
                if (op2 != 0xA3u) {
                    if (t.is_reg) write_rm32(vm, &t, val, is_16, &ok);
                    else if (is_16) fuel_vm_w16(vm, ea, (uint16_t)val, &ok);
                    else fuel_vm_w32(vm, ea, val, &ok);
                }
            } else if (op2 == 0xBAu) { /* BT/BTS/BTR/BTC r/m32, imm8 */
                ModRmTarget t = decode_modrm(vm, use_fs, &ok);
                uint8_t bit = (uint8_t)(fetch8(vm, &ok) & (is_16 ? 15u : 31u));
                uint32_t val = read_rm32(vm, &t, is_16, &ok);
                uint32_t mask = 1u << bit;
                vm->eflags = (vm->eflags & ~CF_BIT) | ((val & mask) ? CF_BIT : 0u);
                if (t.reg_field == 5u) val |= mask;
                else if (t.reg_field == 6u) val &= ~mask;
                else if (t.reg_field == 7u) val ^= mask;
                else if (t.reg_field != 4u) goto unsupported_op;
                if (t.reg_field != 4u) write_rm32(vm, &t, val, is_16, &ok);
            } else if (op2 == 0xBCu || op2 == 0xBDu) { /* BSF / BSR */
                ModRmTarget t = decode_modrm(vm, use_fs, &ok);
                uint32_t v = read_rm32(vm, &t, is_16, &ok);
                if (v == 0u) {
                    vm->eflags |= ZF_BIT;
                } else {
                    vm->eflags &= ~ZF_BIT;
                    uint32_t idx = (op2 == 0xBCu) ? 0u : 31u;
                    while (((v >> idx) & 1u) == 0u) idx += (op2 == 0xBCu) ? 1u : (uint32_t)-1;
                    vm->reg[t.reg_field] = idx;
                }
            } else if (op2 == 0xAFu) { /* IMUL r32, r/m32 */
                ModRmTarget t = decode_modrm(vm, use_fs, &ok);
                int64_t p = (int64_t)(int32_t)vm->reg[t.reg_field] * (int64_t)(int32_t)read_rm32(vm, &t, is_16, &ok);
                vm->reg[t.reg_field] = (uint32_t)p;
            } else if (op2 == 0xB6u || op2 == 0xB7u) { /* MOVZX */
                ModRmTarget t = decode_modrm(vm, use_fs, &ok);
                vm->reg[t.reg_field] = (op2 == 0xB6u) ? (uint32_t)read_rm8(vm, &t, &ok) : read_rm32(vm, &t, true, &ok);
            } else if (op2 == 0xBEu || op2 == 0xBFu) { /* MOVSX */
                ModRmTarget t = decode_modrm(vm, use_fs, &ok);
                vm->reg[t.reg_field] = (op2 == 0xBEu)
                    ? (uint32_t)(int32_t)(int8_t)read_rm8(vm, &t, &ok)
                    : (uint32_t)(int32_t)(int16_t)read_rm32(vm, &t, true, &ok);
            } else {
                goto unsupported_op;
            }
            break;
        }
        default:
        unsupported_op:
            vm->unknown_op_va = ins_va;
            fuel_vm_read(vm, ins_va, vm->unknown_op_bytes, sizeof(vm->unknown_op_bytes));
            vm->halted = true;
            snprintf(vm->halt_reason, sizeof(vm->halt_reason),
                "Unimplemented x86 opcode at 0x%08x: %02x %02x %02x %02x",
                ins_va,
                vm->unknown_op_bytes[0], vm->unknown_op_bytes[1],
                vm->unknown_op_bytes[2], vm->unknown_op_bytes[3]);
            return count;
        }

        if (!ok) {
            vm->halted = true;
            snprintf(vm->halt_reason, sizeof(vm->halt_reason), "Fault executing instruction at 0x%08x", ins_va);
            break;
        }
        vm->steps_executed++;
        count++;
    }
    return count;
}
