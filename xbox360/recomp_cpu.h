#ifndef STRONGHOLD_RECOMP_CPU_H
#define STRONGHOLD_RECOMP_CPU_H

#include <stdbool.h>
#include <stdint.h>

struct StrongholdGuestMemory;
struct StrongholdRecompDispatch;

/* 128-bit XMM register with the lane views used by x86 SSE/SSE2. */
typedef union {
    float f32[4];
    uint32_t u32[4];
    uint64_t u64[2];
    int32_t i32[4];
    uint16_t u16[8];
    int16_t i16[8];
    uint8_t u8[16];
    int8_t i8[16];
    int64_t i64[2];
} StrongholdXmm;
typedef StrongholdXmm XMM;

/* Register numbering matches 32-bit x86 encoding: EAX, ECX, EDX, EBX,
 * ESP, EBP, ESI, EDI. The anonymous union provides both indexed access for
 * the runtime and named fields for pcrecomp-generated C. */
typedef enum {
    STRONGHOLD_X86_EAX = 0,
    STRONGHOLD_X86_ECX,
    STRONGHOLD_X86_EDX,
    STRONGHOLD_X86_EBX,
    STRONGHOLD_X86_ESP,
    STRONGHOLD_X86_EBP,
    STRONGHOLD_X86_ESI,
    STRONGHOLD_X86_EDI
} StrongholdX86Register;

enum {
    STRONGHOLD_X86_CF = 1u << 0,
    STRONGHOLD_X86_FIXED = 1u << 1,
    STRONGHOLD_X86_PF = 1u << 2,
    STRONGHOLD_X86_AF = 1u << 4,
    STRONGHOLD_X86_ZF = 1u << 6,
    STRONGHOLD_X86_SF = 1u << 7,
    STRONGHOLD_X86_TF = 1u << 8,
    STRONGHOLD_X86_IF = 1u << 9,
    STRONGHOLD_X86_DF = 1u << 10,
    STRONGHOLD_X86_OF = 1u << 11
};

typedef enum {
    STRONGHOLD_X86_CC_O = 0,
    STRONGHOLD_X86_CC_NO,
    STRONGHOLD_X86_CC_B,
    STRONGHOLD_X86_CC_AE,
    STRONGHOLD_X86_CC_E,
    STRONGHOLD_X86_CC_NE,
    STRONGHOLD_X86_CC_BE,
    STRONGHOLD_X86_CC_A,
    STRONGHOLD_X86_CC_S,
    STRONGHOLD_X86_CC_NS,
    STRONGHOLD_X86_CC_P,
    STRONGHOLD_X86_CC_NP,
    STRONGHOLD_X86_CC_L,
    STRONGHOLD_X86_CC_GE,
    STRONGHOLD_X86_CC_LE,
    STRONGHOLD_X86_CC_G
} StrongholdX86Condition;

enum {
    STRONGHOLD_X86_MAX_DISPATCH_DEPTH = 1024u,
    STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY = 64u,
    STRONGHOLD_X86_FS_WRITE_TRACE_CAPACITY = 32u,
    STRONGHOLD_X86_FS_READ_TRACE_CAPACITY = 32u,
    STRONGHOLD_X86_SEH_STORE_TRACE_CAPACITY = 512u,
    STRONGHOLD_X86_DISPATCH_TRACE_STACK_WORDS = 8u
};

typedef struct {
    uint32_t eip;
    uint32_t value;
    uint32_t esp;
    uint32_t ebp;
} StrongholdX86FsExceptionWriteTrace;

typedef struct {
    uint32_t eip;
    uint32_t value;
    uint32_t esp;
    uint32_t ebp;
} StrongholdX86FsExceptionReadTrace;

typedef struct {
    uint32_t eip;
    uint32_t address;
    uint32_t value;
    uint32_t esp;
    uint32_t ebp;
} StrongholdX86SehRegistrationStoreTrace;

typedef struct StrongholdX86CpuState {
    union {
        struct {
            uint32_t eax, ecx, edx, ebx, esp, ebp, esi, edi;
        };
        uint32_t gpr[8];
    };
    uint32_t eip;

    /* Eagerly maintained x86 condition bits used by lifted code. */
    uint32_t cf, zf, sf, of, pf, af;

    /* pcrecomp-compatible x87/SSE execution state. The x87 register payload
     * is also retained in x87_raw as ten-byte extended-precision snapshots. */
    int fpu_top;
    StrongholdXmm xmm[8];
    uint32_t fpu_sw;
    uint8_t x87_raw[8][10];
    uint8_t x87_top;
    uint8_t x87_valid; /* one occupancy bit per physical 80-bit register */
    uint16_t x87_cw;   /* x87 control word; reset value 0x037F */

    union {
        struct { uint16_t cs, ds, es, fs, gs, ss; };
        uint16_t segment[6];
    };
    uint32_t fs_base; /* guest VA of the simulated TIB, never a host pointer */
    /* Dedicated guest-memory scratch arena for SEH EXCEPTION_RECORD/CONTEXT.
     * It must never alias the active NT_TIB stack or a live registration frame. */
    uint32_t seh_scratch_base;
    uint32_t seh_scratch_size;
    uint32_t seh_scratch_top;
    /* Bounded provenance for guest writes to the TIB ExceptionList (FS:[0]).
     * The first 32 writes are retained in execution order; total count continues. */
    uint32_t fs_exception_list_trace_count;
    StrongholdX86FsExceptionWriteTrace fs_exception_list_trace[
        STRONGHOLD_X86_FS_WRITE_TRACE_CAPACITY];
    uint32_t fs_exception_list_write_count;
    /* Reads of FS:[0] and writes to active/just-being-built SEH records.
     * Retain a large prefix: early startup nests many CRT frames before the
     * fault site, and truncating at 64 hides the final frame's Next-pointer writes. */
    uint32_t fs_exception_list_read_trace_count;
    StrongholdX86FsExceptionReadTrace fs_exception_list_read_trace[
        STRONGHOLD_X86_FS_READ_TRACE_CAPACITY];
    uint32_t seh_registration_store_trace_count;
    StrongholdX86SehRegistrationStoreTrace seh_registration_store_trace[
        STRONGHOLD_X86_SEH_STORE_TRACE_CAPACITY];
    uint32_t fs_exception_list_last_write_eip;
    uint32_t fs_exception_list_last_write_value;
    uint32_t fs_exception_list_last_write_esp;
    uint32_t fs_exception_list_last_write_ebp;
    uint32_t fs_exception_list_previous_write_eip;
    uint32_t fs_exception_list_previous_write_value;
    uint32_t fs_exception_list_previous_write_esp;
    uint32_t fs_exception_list_previous_write_ebp;

    /* Packed compatibility cache; cf/zf/sf/of/pf/af are authoritative. */
    uint32_t eflags;
    uint32_t exception_code;
    uint32_t thread_id;
    uint32_t dispatch_depth;
    uint32_t dispatch_trace[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_total;
    /* Per-call guest stack/register snapshots for bounded runtime fault diagnosis. */
    uint32_t dispatch_trace_esp_before[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_ebp_before[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_esp_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_ebp_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_eip_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_eax_before[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_ecx_before[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_edx_before[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_ebx_before[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_esi_before[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_edi_before[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_eax_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_ecx_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_edx_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_ebx_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_esi_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_edi_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_stack_words_before[
        STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY]
        [STRONGHOLD_X86_DISPATCH_TRACE_STACK_WORDS];
    uint32_t dispatch_trace_stack_read_mask_before[
        STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_trace_exception_after[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    /* Active nested guest call stack (last 64 levels, indexed by depth). */
    uint32_t dispatch_active_trace[STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
    uint32_t dispatch_fault_va;
    uint32_t dispatch_fault_depth;
    struct StrongholdGuestMemory *memory;
    const struct StrongholdRecompDispatch *dispatch;
    void *host_context; /* host-only HLE context; never a guest address */
    void *win32_hle_context; /* optional Win32 HLE context for native HD adapters */
} StrongholdX86CpuState;

typedef StrongholdX86CpuState CPU;

#define STRONGHOLD_X86_STATUS_ACCESS_VIOLATION UINT32_C(0xC0000005)
#define STRONGHOLD_X86_STATUS_UNSUPPORTED_IO UINT32_C(0xC0E90001)
#define STRONGHOLD_X86_STATUS_UNSUPPORTED UINT32_C(0xE0000001)

/* Bounded FS-relative reads/writes used by generated SEH/TIB prologues.
 * fs_base is a guest VA; no host segment register or pointer is dereferenced. */
bool stronghold_x86_fs_read8(StrongholdX86CpuState *cpu,
                             uint32_t offset, uint8_t *value);
bool stronghold_x86_fs_read16(StrongholdX86CpuState *cpu,
                              uint32_t offset, uint16_t *value);
bool stronghold_x86_fs_read32(StrongholdX86CpuState *cpu,
                              uint32_t offset, uint32_t *value);
bool stronghold_x86_fs_write8(StrongholdX86CpuState *cpu,
                              uint32_t offset, uint8_t value);
bool stronghold_x86_fs_write16(StrongholdX86CpuState *cpu,
                               uint32_t offset, uint16_t value);
bool stronghold_x86_fs_write32(StrongholdX86CpuState *cpu,
                               uint32_t offset, uint32_t value);
/* Record a guest dword write to the TIB ExceptionList, including writes made
 * through generic lifted-memory stores rather than an FS segment operand. */
void stronghold_x86_note_fs_exception_list_write(
    StrongholdX86CpuState *cpu, uint32_t value);
void stronghold_x86_note_fs_exception_list_read(
    StrongholdX86CpuState *cpu, uint32_t value);
void stronghold_x86_note_seh_registration_store(
    StrongholdX86CpuState *cpu, uint32_t address, uint32_t value);

void stronghold_x86_cpu_reset(StrongholdX86CpuState *cpu);
bool stronghold_x86_cpu_bind_runtime(
    StrongholdX86CpuState *cpu,
    struct StrongholdGuestMemory *memory,
    const struct StrongholdRecompDispatch *dispatch);
uint32_t stronghold_x86_eflags_pack(const StrongholdX86CpuState *cpu);
bool stronghold_x86_insb(StrongholdX86CpuState *cpu);
void stronghold_x86_eflags_unpack(StrongholdX86CpuState *cpu, uint32_t value);

/* Deterministic 32-bit guest arithmetic primitives. */
uint32_t stronghold_x86_add32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right);
uint32_t stronghold_x86_sub32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right);
uint32_t stronghold_x86_logic32(StrongholdX86CpuState *cpu, uint32_t result);
uint32_t stronghold_x86_inc32(StrongholdX86CpuState *cpu, uint32_t value);
uint32_t stronghold_x86_dec32(StrongholdX86CpuState *cpu, uint32_t value);
bool stronghold_x86_condition(const StrongholdX86CpuState *cpu,
                              StrongholdX86Condition condition);

#endif
