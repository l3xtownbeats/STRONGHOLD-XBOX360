#include "stronghold_hd_resource_lifts.h"

#include "guest_memory.h"
#include "recomp_call.h"
#include "recomp_dispatch.h"
#include "win32_hle.h"

#include <stddef.h>
#include <stdint.h>

enum {
    HD_HANDLE_COUNT_VA = 0x016420C8u,
    HD_HANDLE_PAGES_VA = 0x016420E0u,
    HD_HANDLE_PAGE_SHIFT = 5u,
    HD_HANDLE_PAGE_MASK = 0x1Fu,
    HD_HANDLE_ENTRY_SHIFT = 6u,
    HD_HANDLE_ENTRY_SIZE = 64u,
    HD_HANDLE_FLAG_OFFSET = 4u,
    HD_HANDLE_LOCK_COUNT_OFFSET = 8u,
    HD_HANDLE_CRITICAL_SECTION_OFFSET = 12u,
    HD_STD_HANDLE_FLAG_VA = 0x0063EA08u,
    HD_CLOSE_HANDLE_IAT_VA = 0x0055207Cu,
    HD_GET_LAST_ERROR_IAT_VA = 0x00552080u,
    HD_SET_LAST_ERROR_IAT_VA = 0x005520ACu,
    HD_SET_STD_HANDLE_IAT_VA = 0x005520BCu,
    HD_SET_FILE_POINTER_IAT_VA = 0x00552118u,
    HD_RETURN_005428A0 = 0xFEE10030u,
    HD_RETURN_005357E1 = 0xFEE10001u,
    HD_RETURN_00535878 = 0xFEE10002u,
    HD_RETURN_HLE_INIT_CS = 0xFEE10010u,
    HD_RETURN_HLE_ENTER_CS = 0xFEE10011u,
    HD_RETURN_HLE_LEAVE_CS = 0xFEE10012u,
    HD_RETURN_00535F06_READ = 0xFEE10020u,
    HD_RETURN_00535945_READ = 0xFEE10021u,
    HD_READ_FILE_IAT_VA = 0x0055216Cu,
    HD_ENGINE_INVALID_HANDLE_LAST_ERROR = 9u,
    HD_ERROR_CALL_NOT_IMPLEMENTED = 120u
};

typedef struct {
    uint32_t entry_va;
    uint32_t index;
    uint8_t flags;
} StrongholdHdHandleEntry;

static bool hd_handle_fault(StrongholdX86CpuState *cpu)
{
    if (cpu != NULL)
        cpu->exception_code = UINT32_C(0xC0000005);
    return false;
}

static bool hd_handle_lookup(
    StrongholdX86CpuState *cpu,
    uint32_t index,
    StrongholdHdHandleEntry *entry)
{
    uint32_t count = 0u;
    uint32_t page_va = 0u;
    uint8_t flags = 0u;
    if (cpu == NULL || cpu->memory == NULL || entry == NULL ||
        !stronghold_guest_read32(cpu->memory, HD_HANDLE_COUNT_VA, &count))
        return hd_handle_fault(cpu);
    if (index >= count)
        return false;

    const uint32_t page_index = index >> HD_HANDLE_PAGE_SHIFT;
    const uint64_t page_slot_va =
        (uint64_t)HD_HANDLE_PAGES_VA + (uint64_t)page_index * 4u;
    if (page_slot_va > UINT32_MAX ||
        !stronghold_guest_read32(
            cpu->memory, (uint32_t)page_slot_va, &page_va) ||
        page_va == 0u)
        return hd_handle_fault(cpu);

    const uint64_t offset =
        (uint64_t)(index & HD_HANDLE_PAGE_MASK) << HD_HANDLE_ENTRY_SHIFT;
    const uint64_t entry_va = (uint64_t)page_va + offset;
    if (entry_va > UINT32_MAX ||
        entry_va + HD_HANDLE_ENTRY_SIZE > UINT64_C(0x100000000) ||
        !stronghold_guest_read8(
            cpu->memory,
            (uint32_t)entry_va + HD_HANDLE_FLAG_OFFSET, &flags))
        return hd_handle_fault(cpu);

    entry->entry_va = (uint32_t)entry_va;
    entry->index = index;
    entry->flags = (uint8_t)flags;
    return true;
}

static bool hd_handle_get_raw(
    StrongholdX86CpuState *cpu,
    uint32_t index,
    StrongholdHdHandleEntry *entry,
    uint32_t *handle)
{
    if (handle == NULL || !hd_handle_lookup(cpu, index, entry))
        return false;
    if ((entry->flags & 1u) == 0u)
        return false;
    if (!stronghold_guest_read32(cpu->memory, entry->entry_va, handle))
        return hd_handle_fault(cpu);
    return true;
}

static bool hd_dispatch_target(
    StrongholdX86CpuState *cpu,
    uint32_t target_va)
{
    if (cpu == NULL || cpu->dispatch == NULL ||
        cpu->exception_code != 0u)
        return false;
    const StrongholdRecompDispatch *const dispatch = cpu->dispatch;
    if (dispatch->count > dispatch->capacity ||
        (dispatch->capacity != 0u && dispatch->entries == NULL))
        return false;
    for (size_t i = 0u; i < dispatch->count; ++i) {
        if (dispatch->entries[i].guest_va != target_va)
            continue;
        if (cpu->dispatch_depth >= 1024u) {
            cpu->exception_code = UINT32_C(0xC00000FD);
            return false;
        }
        ++cpu->dispatch_depth;
        dispatch->entries[i].function(cpu);
        --cpu->dispatch_depth;
        return cpu->exception_code == 0u;
    }
    cpu->exception_code = UINT32_C(0xE0000001);
    return false;
}

/* Invoke an imported stdcall function through its resolved PE IAT target.
 * cpu->win32_hle_context is installed only for the duration of the HLE call;
 * the game's audio/platform host_context remains untouched. */
static bool hd_call_iat_stdcall(
    StrongholdX86CpuState *cpu,
    uint32_t iat_va,
    const uint32_t *args,
    uint32_t arg_count,
    uint32_t return_va,
    uint32_t *return_value)
{
    uint32_t target_va = 0u;
    if (cpu == NULL || cpu->memory == NULL || cpu->win32_hle_context == NULL ||
        cpu->dispatch == NULL ||
        (arg_count != 0u && args == NULL) ||
        !stronghold_guest_read32(cpu->memory, iat_va, &target_va) ||
        target_va == 0u)
        return hd_handle_fault(cpu);

    const uint32_t original_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    void *const original_host_context = cpu->host_context;
    for (uint32_t i = arg_count; i > 0u; --i) {
        if (!stronghold_x86_push32(cpu, cpu->memory, args[i - 1u]))
            return hd_handle_fault(cpu);
    }
    cpu->eip = return_va;
    if (!stronghold_x86_call32(cpu, cpu->memory, target_va)) {
        cpu->host_context = original_host_context;
        return hd_handle_fault(cpu);
    }

    cpu->host_context = cpu->win32_hle_context;
    const bool dispatched = hd_dispatch_target(cpu, target_va);
    cpu->host_context = original_host_context;

    if (!dispatched || cpu->eip != return_va ||
        cpu->gpr[STRONGHOLD_X86_ESP] != original_esp)
        return false;
    if (return_value != NULL)
        *return_value = cpu->gpr[STRONGHOLD_X86_EAX];
    return true;
}

static bool hd_call_hle_stdcall_direct(
    StrongholdX86CpuState *cpu,
    StrongholdRecompFunction function,
    const uint32_t *args,
    uint32_t arg_count,
    uint32_t return_va)
{
    if (cpu == NULL || cpu->memory == NULL || cpu->win32_hle_context == NULL ||
        function == NULL || (arg_count != 0u && args == NULL))
        return hd_handle_fault(cpu);

    const uint32_t original_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    void *const original_host_context = cpu->host_context;
    for (uint32_t i = arg_count; i > 0u; --i) {
        if (!stronghold_x86_push32(cpu, cpu->memory, args[i - 1u]))
            return hd_handle_fault(cpu);
    }
    cpu->eip = return_va;
    if (!stronghold_x86_push32(cpu, cpu->memory, return_va))
        return hd_handle_fault(cpu);

    cpu->host_context = cpu->win32_hle_context;
    function(cpu);
    cpu->host_context = original_host_context;
    return cpu->exception_code == 0u &&
        cpu->eip == return_va &&
        cpu->gpr[STRONGHOLD_X86_ESP] == original_esp;
}

static bool hd_handle_enter_critical_section(
    StrongholdX86CpuState *cpu,
    const StrongholdHdHandleEntry *entry)
{
    uint32_t init_count = 0u;
    const uint32_t cs_va =
        entry->entry_va + HD_HANDLE_CRITICAL_SECTION_OFFSET;
    if (!stronghold_guest_read32(
            cpu->memory,
            entry->entry_va + HD_HANDLE_LOCK_COUNT_OFFSET, &init_count))
        return hd_handle_fault(cpu);
    if (init_count == 0u) {
        const uint32_t args[1] = { cs_va };
        if (!hd_call_hle_stdcall_direct(
                cpu, stronghold_win32_hle_initialize_critical_section,
                args, 1u, HD_RETURN_HLE_INIT_CS))
            return false;
        if (!stronghold_guest_write32(
                cpu->memory,
                entry->entry_va + HD_HANDLE_LOCK_COUNT_OFFSET, 1u))
            return hd_handle_fault(cpu);
    }

    const uint32_t args[1] = { cs_va };
    return hd_call_hle_stdcall_direct(
        cpu, stronghold_win32_hle_enter_critical_section,
        args, 1u, HD_RETURN_HLE_ENTER_CS);
}

static bool hd_handle_leave_critical_section(
    StrongholdX86CpuState *cpu,
    const StrongholdHdHandleEntry *entry)
{
    const uint32_t args[1] = {
        entry->entry_va + HD_HANDLE_CRITICAL_SECTION_OFFSET
    };
    return hd_call_hle_stdcall_direct(
        cpu, stronghold_win32_hle_leave_critical_section,
        args, 1u, HD_RETURN_HLE_LEAVE_CS);
}

static bool hd_handle_set_last_error(
    StrongholdX86CpuState *cpu,
    uint32_t error)
{
    return hd_call_iat_stdcall(
        cpu, HD_SET_LAST_ERROR_IAT_VA, &error, 1u,
        HD_RETURN_005357E1, NULL);
}

static bool hd_handle_get_last_error(
    StrongholdX86CpuState *cpu,
    uint32_t *error)
{
    return hd_call_iat_stdcall(
        cpu, HD_GET_LAST_ERROR_IAT_VA, NULL, 0u,
        HD_RETURN_005357E1, error);
}

static int32_t hd_handle_release_slot(
    StrongholdX86CpuState *cpu,
    const StrongholdHdHandleEntry *entry)
{
    uint32_t handle = 0u;
    uint32_t standard_handles = 0u;
    if (entry == NULL ||
        (entry->flags & 1u) == 0u ||
        !stronghold_guest_read32(cpu->memory, entry->entry_va, &handle) ||
        handle == UINT32_MAX) {
        (void)hd_handle_set_last_error(cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR);
        cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
        return -1;
    }

    if (!stronghold_guest_read32(
            cpu->memory, HD_STD_HANDLE_FLAG_VA, &standard_handles))
        return (int32_t)(hd_handle_fault(cpu), -1);

    if (standard_handles == 1u && entry->index <= 2u) {
        static const uint32_t std_handle_types[3] = {
            UINT32_C(0xFFFFFFF6), /* STD_INPUT_HANDLE */
            UINT32_C(0xFFFFFFF5), /* STD_OUTPUT_HANDLE */
            UINT32_C(0xFFFFFFF4)  /* STD_ERROR_HANDLE */
        };
        const uint32_t args[2] = { std_handle_types[entry->index], 0u };
        /* The original helper calls SetStdHandle and continues without
         * branching on its BOOL result. Preserve that behavior. */
        if (!hd_call_iat_stdcall(
                cpu, HD_SET_STD_HANDLE_IAT_VA, args, 2u,
                HD_RETURN_005357E1, NULL))
            return -1;
    }

    if (!stronghold_guest_write32(
            cpu->memory, entry->entry_va, UINT32_MAX) ||
        !stronghold_guest_write8(
            cpu->memory, entry->entry_va + HD_HANDLE_FLAG_OFFSET, 0u))
        return (int32_t)(hd_handle_fault(cpu), -1);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
    return 0;
}

static int32_t hd_handle_close_index(
    StrongholdX86CpuState *cpu,
    uint32_t index)
{
    StrongholdHdHandleEntry entry;
    uint32_t handle = 0u;
    uint32_t close_error = 0u;
    bool should_close = true;

    if (!hd_handle_get_raw(cpu, index, &entry, &handle)) {
        if (cpu->exception_code == 0u)
            (void)hd_handle_set_last_error(cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR);
        cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
        return -1;
    }

    /* The real 0x5425D3 helper returns the entry's stored HANDLE value;
     * 0x005357E1 compares it with INVALID_HANDLE_VALUE before CloseHandle. */
    if (handle == UINT32_MAX) {
        /* The original 0x005357E1 skips CloseHandle, calls the release helper
         * (which records LastError=9 for this invalid HANDLE), clears the
         * entry's active byte, and returns EAX=0. */
        (void)hd_handle_release_slot(cpu, &entry);
        if (!stronghold_guest_write8(
                cpu->memory, entry.entry_va + HD_HANDLE_FLAG_OFFSET, 0u))
            return (int32_t)(hd_handle_fault(cpu), -1);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return 0;
    }

    /* The HD handle manager may keep the same OS HANDLE in both standard
     * slots 1 and 2. Closing one duplicate must not invalidate the other. */
    if (index == 1u || index == 2u) {
        const uint32_t other_index = index == 1u ? 2u : 1u;
        StrongholdHdHandleEntry other_entry;
        uint32_t other_handle = 0u;
        if (hd_handle_get_raw(cpu, other_index, &other_entry, &other_handle) &&
            other_handle == handle)
            should_close = false;
        else if (cpu->exception_code != 0u)
            return -1;
    }

    if (should_close) {
        uint32_t close_result = 0u;
        if (!hd_call_iat_stdcall(
                cpu, HD_CLOSE_HANDLE_IAT_VA, &handle, 1u,
                HD_RETURN_005357E1, &close_result))
            return -1;
        if (close_result == 0u) {
            if (!hd_handle_get_last_error(cpu, &close_error))
                return -1;
        }
    }

    const int32_t release_result = hd_handle_release_slot(cpu, &entry);
    if (release_result != 0)
        return -1;
    if (close_error != 0u) {
        (void)hd_handle_set_last_error(cpu, close_error);
        cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
        return -1;
    }

    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
    return 0;
}

void stronghold_hd_lift_005357E1(StrongholdX86CpuState *cpu)
{
    uint32_t index = 0u;
    if (cpu == NULL)
        return;
    if (cpu->memory == NULL ||
        cpu->gpr[STRONGHOLD_X86_ESP] > UINT32_MAX - 4u ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 4u, &index)) {
        (void)hd_handle_fault(cpu);
        return;
    }
    (void)hd_handle_close_index(cpu, index);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

void stronghold_hd_lift_00535878(StrongholdX86CpuState *cpu)
{
    uint32_t index = 0u;
    StrongholdHdHandleEntry entry;

    if (cpu == NULL)
        return;
    if (cpu->memory == NULL || cpu->win32_hle_context == NULL ||
        cpu->gpr[STRONGHOLD_X86_ESP] > UINT32_MAX - 4u ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 4u, &index)) {
        (void)hd_handle_fault(cpu);
        return;
    }

    /* -2 is the engine's invalid/special pseudo-handle. */
    if (index == UINT32_C(0xFFFFFFFE)) {
        (void)hd_handle_set_last_error(cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR);
        cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
        if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    if (!hd_handle_lookup(cpu, index, &entry) ||
        (entry.flags & 1u) == 0u) {
        if (cpu->exception_code == 0u)
            (void)hd_handle_set_last_error(cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR);
        cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
        if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    if (!hd_handle_enter_critical_section(cpu, &entry))
        goto handle_unlock_fault;

    /* Revalidate after acquiring the per-entry critical section. */
    StrongholdHdHandleEntry current;
    uint32_t current_handle = 0u;
    if (!hd_handle_get_raw(cpu, index, &current, &current_handle)) {
        (void)hd_handle_set_last_error(cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR);
        cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
    } else {
        /* cdecl nested call: the caller retains and then removes its argument. */
        const uint32_t original_esp = cpu->gpr[STRONGHOLD_X86_ESP];
        if (!stronghold_x86_push32(cpu, cpu->memory, index))
            goto handle_unlock_fault;
        cpu->eip = HD_RETURN_00535878;
        if (!stronghold_x86_call32(
                cpu, cpu->memory, UINT32_C(0x005357E1)))
            goto handle_unlock_fault;
        stronghold_hd_lift_005357E1(cpu);
        if (cpu->exception_code != 0u ||
            cpu->eip != HD_RETURN_00535878 ||
            cpu->gpr[STRONGHOLD_X86_ESP] != original_esp - 4u)
            goto handle_unlock_fault;
        cpu->gpr[STRONGHOLD_X86_ESP] += 4u;
    }

    if (!hd_handle_leave_critical_section(cpu, &entry))
        goto handle_unlock_fault;
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
    return;

handle_unlock_fault:
    /* Best effort only: keep the original guest fault and do not claim a
     * successful release when the critical-section adapter is unavailable. */
    if (cpu->exception_code == 0u)
        cpu->exception_code = UINT32_C(0xE0000001);
}

/* Invoke the HD file-reader core as a cdecl guest function. The caller owns
 * its three arguments; the guest callee consumes only the return address. */
static bool hd_call_guest_cdecl3(
    StrongholdX86CpuState *cpu,
    uint32_t target_va,
    const uint32_t args[3],
    uint32_t return_va,
    uint32_t *return_value)
{
    if (cpu == NULL || cpu->memory == NULL || args == NULL ||
        target_va == 0u || cpu->exception_code != 0u)
        return false;

    const uint32_t original_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    for (uint32_t i = 3u; i > 0u; --i) {
        if (!stronghold_x86_push32(cpu, cpu->memory, args[i - 1u]))
            return hd_handle_fault(cpu);
    }

    cpu->eip = return_va;
    if (!stronghold_x86_call32(cpu, cpu->memory, target_va))
        return hd_handle_fault(cpu);

    if (!hd_dispatch_target(cpu, target_va))
        return false;
    if (cpu->eip != return_va ||
        cpu->gpr[STRONGHOLD_X86_ESP] != original_esp - 12u) {
        cpu->exception_code = UINT32_C(0xE0000001);
        return false;
    }

    /* cdecl: only the return address was popped by the guest callee. */
    cpu->gpr[STRONGHOLD_X86_ESP] = original_esp;
    if (return_value != NULL)
        *return_value = cpu->gpr[STRONGHOLD_X86_EAX];
    return true;
}

static void hd_file_read_return(
    StrongholdX86CpuState *cpu,
    uint32_t result)
{
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

/*
 * Bounded, disassembly-backed lift of Stronghold HD VA 0x00535945.
 *
 * The binary-mode path is complete: validate the HD handle-table slot, call
 * the resolved Kernel32 ReadFile IAT with a NULL OVERLAPPED pointer, preserve
 * partial-read counts, and return the byte count using the original cdecl
 * stack contract. The PE's 0x80 text-mode branch performs CR/LF and UTF-8/
 * UTF-16 conversion through a dynamically resolved MultiByteToWideChar
 * pointer; that branch remains fail-closed until its complete state machine
 * and CRT error bookkeeping are lifted.
 */
static void hd_reader_return(
    StrongholdX86CpuState *cpu,
    uint32_t result)
{
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
    cpu->eip = UINT32_C(0x00535F05); /* original function RET */
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

void stronghold_hd_lift_00535945(StrongholdX86CpuState *cpu)
{
    uint32_t index = 0u;
    uint32_t destination_va = 0u;
    uint32_t requested = 0u;
    uint32_t handle = UINT32_MAX;
    uint32_t read_success = 0u;
    uint32_t bytes_read = 0u;
    uint32_t read_error = 0u;
    uint32_t scratch_va = 0u;
    StrongholdHdHandleEntry entry;
    uint32_t saved_ebx = 0u;
    uint32_t saved_esi = 0u;
    uint32_t saved_edi = 0u;
    uint32_t saved_ebp = 0u;
    const uint32_t original_esp = cpu != NULL
        ? cpu->gpr[STRONGHOLD_X86_ESP] : 0u;

    if (cpu == NULL)
        return;
    cpu->eip = UINT32_C(0x00535945);
    if (cpu->memory == NULL || original_esp > UINT32_MAX - 12u ||
        !stronghold_guest_read32(
            cpu->memory, original_esp + 4u, &index) ||
        !stronghold_guest_read32(
            cpu->memory, original_esp + 8u, &destination_va) ||
        !stronghold_guest_read32(
            cpu->memory, original_esp + 12u, &requested)) {
        (void)hd_handle_fault(cpu);
        return;
    }

    saved_ebx = cpu->gpr[STRONGHOLD_X86_EBX];
    saved_esi = cpu->gpr[STRONGHOLD_X86_ESI];
    saved_edi = cpu->gpr[STRONGHOLD_X86_EDI];
    saved_ebp = cpu->gpr[STRONGHOLD_X86_EBP];

    if (index == UINT32_C(0xFFFFFFFE)) {
        if (!hd_handle_set_last_error(
                cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR))
            return;
        goto invalid_read;
    }

    if (!hd_handle_get_raw(cpu, index, &entry, &handle)) {
        if (cpu->exception_code != 0u)
            return;
        if (!hd_handle_set_last_error(
                cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR))
            return;
        goto invalid_read;
    }

    if (requested > INT32_MAX) {
        if (!hd_handle_set_last_error(cpu, 22u))
            return;
        goto invalid_read;
    }

    /* The original reader returns zero before touching the destination for
     * zero-length and non-readable handles. */
    if (requested == 0u || (entry.flags & 0x02u) != 0u)
        goto empty_read;

    if (destination_va == 0u) {
        if (!hd_handle_set_last_error(cpu, 22u))
            return;
        goto invalid_read;
    }

    if ((entry.flags & 0x80u) != 0u) {
        /* Text mode has a distinct 8-bit/16-bit CRLF and code-page path. */
        cpu->exception_code = UINT32_C(0xE0000001);
        return;
    }

    if (original_esp < 4u) {
        (void)hd_handle_fault(cpu);
        return;
    }
    scratch_va = original_esp - 4u;
    if (!stronghold_guest_write32(cpu->memory, scratch_va, 0u)) {
        (void)hd_handle_fault(cpu);
        return;
    }

    /* Reserve one DWORD below the guest call frame for lpNumberOfBytesRead.
     * ReadFile is synchronous in the original call (lpOverlapped == NULL). */
    cpu->gpr[STRONGHOLD_X86_ESP] = scratch_va;
    const uint32_t read_args[5] = {
        handle, destination_va, requested, scratch_va, 0u
    };
    const bool read_called = hd_call_iat_stdcall(
        cpu, HD_READ_FILE_IAT_VA, read_args, 5u,
        HD_RETURN_00535945_READ, &read_success);
    cpu->gpr[STRONGHOLD_X86_ESP] = original_esp;
    if (!read_called)
        return;

    if (read_success == 0u) {
        if (!hd_handle_get_last_error(cpu, &read_error) ||
            !hd_handle_set_last_error(cpu, read_error))
            return;
        goto invalid_read;
    }
    if (!stronghold_guest_read32(
            cpu->memory, scratch_va, &bytes_read) ||
        bytes_read > requested) {
        (void)hd_handle_fault(cpu);
        return;
    }

    cpu->gpr[STRONGHOLD_X86_EBX] = saved_ebx;
    cpu->gpr[STRONGHOLD_X86_ESI] = saved_esi;
    cpu->gpr[STRONGHOLD_X86_EDI] = saved_edi;
    cpu->gpr[STRONGHOLD_X86_EBP] = saved_ebp;
    hd_reader_return(cpu, bytes_read);
    return;

empty_read:
    cpu->gpr[STRONGHOLD_X86_EBX] = saved_ebx;
    cpu->gpr[STRONGHOLD_X86_ESI] = saved_esi;
    cpu->gpr[STRONGHOLD_X86_EDI] = saved_edi;
    cpu->gpr[STRONGHOLD_X86_EBP] = saved_ebp;
    hd_reader_return(cpu, 0u);
    return;

invalid_read:
    cpu->gpr[STRONGHOLD_X86_EBX] = saved_ebx;
    cpu->gpr[STRONGHOLD_X86_ESI] = saved_esi;
    cpu->gpr[STRONGHOLD_X86_EDI] = saved_edi;
    cpu->gpr[STRONGHOLD_X86_EBP] = saved_ebp;
    hd_reader_return(cpu, UINT32_MAX);
    return;
}

/*
 * Exact wrapper at 0x00535F06 from the locked PE32 image.
 *
 * Its three cdecl arguments are (HD handle-table index, destination guest VA,
 * requested byte count). The wrapper serializes the read and delegates to
 * the bounded binary-mode lift at 0x00535945; text-mode reads remain fail-closed.
 */
void stronghold_hd_lift_00535F06(StrongholdX86CpuState *cpu)
{
    uint32_t index = 0u;
    uint32_t destination_va = 0u;
    uint32_t requested = 0u;
    StrongholdHdHandleEntry entry;

    if (cpu == NULL)
        return;
    if (cpu->memory == NULL ||
        cpu->gpr[STRONGHOLD_X86_ESP] > UINT32_MAX - 16u ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 4u, &index) ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 8u, &destination_va) ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 12u, &requested)) {
        (void)hd_handle_fault(cpu);
        return;
    }

    if (index == UINT32_C(0xFFFFFFFE)) {
        if (!hd_handle_set_last_error(
                cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR))
            return;
        hd_file_read_return(cpu, UINT32_MAX);
        return;
    }

    if (!hd_handle_lookup(cpu, index, &entry) ||
        (entry.flags & 1u) == 0u) {
        if (cpu->exception_code != 0u)
            return;
        if (!hd_handle_set_last_error(
                cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR))
            return;
        hd_file_read_return(cpu, UINT32_MAX);
        return;
    }

    if (requested > INT32_MAX) {
        if (!hd_handle_set_last_error(cpu, 22u)) /* exact engine error literal observed in the PE */
            return;
        hd_file_read_return(cpu, UINT32_MAX);
        return;
    }

    /* The original wrapper returns zero before locking for these cases. */
    if (requested == 0u || (entry.flags & 0x02u) != 0u) {
        hd_file_read_return(cpu, 0u);
        return;
    }
    if (destination_va == 0u) {
        if (!hd_handle_set_last_error(cpu, 22u))
            return;
        hd_file_read_return(cpu, UINT32_MAX);
        return;
    }

    if (!hd_handle_enter_critical_section(cpu, &entry)) {
        if (cpu->exception_code == 0u)
            cpu->exception_code = UINT32_C(0xE0000001);
        return;
    }

    /* Match the source's post-lock active-byte revalidation. */
    StrongholdHdHandleEntry current;
    if (!hd_handle_lookup(cpu, index, &current) ||
        (current.flags & 1u) == 0u) {
        const uint32_t failure = cpu->exception_code;
        if (failure != 0u)
            return;
        if (!hd_handle_set_last_error(
                cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR))
            return;
        if (!hd_handle_leave_critical_section(cpu, &entry))
            return;
        hd_file_read_return(cpu, UINT32_MAX);
        return;
    }

    const uint32_t args[3] = { index, destination_va, requested };
    uint32_t bytes_read = 0u;
    if (!hd_call_guest_cdecl3(
            cpu, UINT32_C(0x00535945), args,
            HD_RETURN_00535F06_READ, &bytes_read)) {
        /* Preserve the original guest fault. A best-effort unlock keeps the
         * per-handle lock from being stranded by a missing/failed inner lift. */
        const uint32_t failure = cpu->exception_code != 0u
            ? cpu->exception_code : UINT32_C(0xE0000001);
        cpu->exception_code = 0u;
        const bool unlocked = hd_handle_leave_critical_section(cpu, &current);
        cpu->exception_code = failure;
        if (!unlocked && cpu->exception_code == 0u)
            cpu->exception_code = UINT32_C(0xE0000001);
        return;
    }

    if (!hd_handle_leave_critical_section(cpu, &current)) {
        if (cpu->exception_code == 0u)
            cpu->exception_code = UINT32_C(0xE0000001);
        return;
    }
    hd_file_read_return(cpu, bytes_read);
}


/* Exact cdecl leaf at 0x005425D3: resolve an HD table index to its stored
 * Win32 handle. The guest table remains the source of truth. */
void stronghold_hd_lift_005425D3(StrongholdX86CpuState *cpu)
{
    uint32_t index = 0u;
    uint32_t handle = UINT32_MAX;
    StrongholdHdHandleEntry entry;

    if (cpu == NULL)
        return;
    if (cpu->memory == NULL ||
        cpu->gpr[STRONGHOLD_X86_ESP] > UINT32_MAX - 8u ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 4u, &index)) {
        (void)hd_handle_fault(cpu);
        return;
    }

    if (!hd_handle_get_raw(cpu, index, &entry, &handle)) {
        if (cpu->exception_code != 0u)
            return;
        if (!hd_handle_set_last_error(
                cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR))
            return;
        handle = UINT32_MAX;
    }

    cpu->gpr[STRONGHOLD_X86_EAX] = handle;
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

/*
 * Exact wrapper at 0x005428A0:
 *   (HD handle-table index, low distance, initial high distance, move method)
 * It calls KERNEL32!SetFilePointer through the guest IAT and returns the
 * resulting low/high DWORD pair in EDX:EAX.
 */
void stronghold_hd_lift_005428A0(StrongholdX86CpuState *cpu)
{
    uint32_t index = 0u;
    uint32_t low_distance = 0u;
    uint32_t high_distance = 0u;
    uint32_t move_method = 0u;
    StrongholdHdHandleEntry entry;
    uint32_t handle = 0u;

    if (cpu == NULL)
        return;
    if (cpu->memory == NULL ||
        cpu->gpr[STRONGHOLD_X86_ESP] > UINT32_MAX - 20u ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 4u, &index) ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 8u, &low_distance) ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 12u, &high_distance) ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 16u, &move_method)) {
        (void)hd_handle_fault(cpu);
        return;
    }

    if (!hd_handle_get_raw(cpu, index, &entry, &handle)) {
        if (cpu->exception_code != 0u)
            return;
        if (!hd_handle_set_last_error(
                cpu, HD_ENGINE_INVALID_HANDLE_LAST_ERROR))
            return;
        cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
        cpu->gpr[STRONGHOLD_X86_EDX] = UINT32_MAX;
        if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* The original helper passes a pointer to a stack-local high DWORD to
     * SetFilePointer; preserve that ABI and retrieve the updated high word. */
    const uint32_t original_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (!stronghold_x86_push32(cpu, cpu->memory, high_distance)) {
        (void)hd_handle_fault(cpu);
        return;
    }
    const uint32_t high_distance_va = cpu->gpr[STRONGHOLD_X86_ESP];
    const uint32_t args[4] = {
        handle, low_distance, high_distance_va, move_method
    };
    uint32_t new_low = UINT32_MAX;
    if (!hd_call_iat_stdcall(
            cpu, HD_SET_FILE_POINTER_IAT_VA, args, 4u,
            HD_RETURN_005428A0, &new_low))
        return;

    uint32_t new_high = 0u;
    if (!stronghold_guest_read32(
            cpu->memory, high_distance_va, &new_high)) {
        (void)hd_handle_fault(cpu);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_ESP] = original_esp;

    /* The source clears the handle's transient seek flag after the API call,
     * including the SetFilePointer failure path. */
    uint8_t flags = 0u;
    if (!stronghold_guest_read8(
            cpu->memory, entry.entry_va + HD_HANDLE_FLAG_OFFSET, &flags) ||
        !stronghold_guest_write8(
            cpu->memory, entry.entry_va + HD_HANDLE_FLAG_OFFSET,
            (uint8_t)(flags & (uint8_t)~0x02u))) {
        (void)hd_handle_fault(cpu);
        return;
    }

    cpu->gpr[STRONGHOLD_X86_EAX] = new_low;
    cpu->gpr[STRONGHOLD_X86_EDX] = new_high;
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}
