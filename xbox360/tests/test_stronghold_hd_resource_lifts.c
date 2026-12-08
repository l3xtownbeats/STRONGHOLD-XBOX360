#include "stronghold_hd_resource_lifts.h"

/* Exact HD guest-address map; no host-pointer aliasing is used. */

#include "guest_memory.h"
#include "recomp_call.h"
#include "recomp_cpu.h"
#include "recomp_dispatch.h"
#include "win32_hle.h"
#include "win32_hle_registry.h"
#include "win32_imports.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    HD_IMAGE_BASE = 0x00400000u,
    HD_IMAGE_SIZE = 0x012AB000u,
    HD_HANDLE_COUNT_VA = 0x016420C8u,
    HD_HANDLE_PAGES_VA = 0x016420E0u,
    HD_HANDLE_PAGE_VA = 0x01650000u,
    HD_STD_HANDLE_FLAG_VA = 0x0063EA08u,
    HD_CLOSE_HANDLE_IAT_VA = 0x0055207Cu,
    HD_GET_LAST_ERROR_IAT_VA = 0x00552080u,
    HD_READ_FILE_IAT_VA = 0x0055216Cu,
    HD_SET_LAST_ERROR_IAT_VA = 0x005520ACu,
    HD_SET_STD_HANDLE_IAT_VA = 0x005520BCu,
    HD_SET_FILE_POINTER_IAT_VA = 0x00552118u,
    HD_STACK_VA = 0x00A00000u,
    HD_RETURN_VA = 0x0040F000u,
    HD_HANDLE_ENTRY_SIZE = 64u,
    HD_HANDLE_FLAGS_OFFSET = 4u,
    HD_HANDLE_LOCK_COUNT_OFFSET = 8u,
    HD_HANDLE_CS_OFFSET = 12u
};

typedef struct {
    uint32_t closed_handle;
    uint32_t close_calls;
    uint32_t close_error;
    bool close_success;
    uint32_t std_handle_type;
    uint32_t std_handle_value;
    uint32_t std_handle_calls;
    bool std_handle_success;
    uint32_t std_handle_error;
} HandleOpsFixture;

static uint8_t guest_image[HD_IMAGE_SIZE];

static uint32_t entry_va(uint32_t index)
{
    return HD_HANDLE_PAGE_VA + index * HD_HANDLE_ENTRY_SIZE;
}

static void write32(StrongholdGuestMemory *memory,
                    uint32_t address, uint32_t value)
{
    assert(stronghold_guest_write32(memory, address, value));
}

static uint32_t read32(StrongholdGuestMemory *memory, uint32_t address)
{
    uint32_t value = 0u;
    assert(stronghold_guest_read32(memory, address, &value));
    return value;
}

static bool fake_close_handle(void *user, uint32_t handle,
                              uint32_t *last_error)
{
    HandleOpsFixture *const fixture = (HandleOpsFixture *)user;
    fixture->closed_handle = handle;
    ++fixture->close_calls;
    *last_error = fixture->close_error;
    return fixture->close_success;
}

static bool fake_set_std_handle(void *user, uint32_t std_handle,
                                uint32_t handle, uint32_t *last_error)
{
    HandleOpsFixture *const fixture = (HandleOpsFixture *)user;
    fixture->std_handle_type = std_handle;
    fixture->std_handle_value = handle;
    ++fixture->std_handle_calls;
    *last_error = fixture->std_handle_error;
    return fixture->std_handle_success;
}

static uint32_t resolve_import(StrongholdWin32ImportTable *imports,
                               const char *name)
{
    StrongholdPe32Import probe = { 0 };
    uint32_t guest_stub_va = 0u;
    (void)strcpy(probe.module, "KERNEL32.dll");
    (void)strcpy(probe.name, name);
    assert(stronghold_win32_import_resolve(
        imports, &probe, &guest_stub_va));
    return guest_stub_va;
}

static void patch_handle_iat(StrongholdGuestMemory *memory,
                             StrongholdWin32ImportTable *imports)
{
    write32(memory, HD_CLOSE_HANDLE_IAT_VA,
            resolve_import(imports, "CloseHandle"));
    write32(memory, HD_GET_LAST_ERROR_IAT_VA,
            resolve_import(imports, "GetLastError"));
    write32(memory, HD_READ_FILE_IAT_VA,
            resolve_import(imports, "ReadFile"));
    write32(memory, HD_SET_LAST_ERROR_IAT_VA,
            resolve_import(imports, "SetLastError"));
    write32(memory, HD_SET_STD_HANDLE_IAT_VA,
            resolve_import(imports, "SetStdHandle"));
    write32(memory, HD_SET_FILE_POINTER_IAT_VA,
            resolve_import(imports, "SetFilePointer"));
}

static void init_handle_entry(StrongholdGuestMemory *memory,
                              uint32_t index, uint32_t handle)
{
    const uint32_t address = entry_va(index);
    write32(memory, address, handle);
    write32(memory, address + HD_HANDLE_FLAGS_OFFSET, 1u);
    write32(memory, address + HD_HANDLE_LOCK_COUNT_OFFSET, 0u);
    for (uint32_t offset = HD_HANDLE_CS_OFFSET;
         offset < HD_HANDLE_ENTRY_SIZE; offset += 4u)
        write32(memory, address + offset, 0u);
}

static void invoke_resource_release(StrongholdX86CpuState *cpu,
                                    StrongholdGuestMemory *memory,
                                    uint32_t index)
{
    cpu->eip = UINT32_C(0x00535878);
    cpu->gpr[STRONGHOLD_X86_ESP] = HD_STACK_VA;
    cpu->exception_code = 0u;
    write32(memory, HD_STACK_VA, HD_RETURN_VA);
    write32(memory, HD_STACK_VA + 4u, index);

    stronghold_hd_lift_00535878(cpu);

    assert(cpu->exception_code == 0u);
    assert(cpu->eip == HD_RETURN_VA);
    /* cdecl: the return address is consumed; caller-owned index remains. */
    assert(cpu->gpr[STRONGHOLD_X86_ESP] == HD_STACK_VA + 4u);
}


typedef struct {
    uint8_t bytes[8]; size_t size; uint32_t calls;
    uint32_t last_backend_handle; uint64_t last_offset; size_t last_requested;
} BackendReadFixture;

static bool fake_backend_read(
    void *user, uint32_t backend_handle, uint64_t offset,
    void *destination, size_t requested, size_t *bytes_read,
    uint32_t *last_error)
{
    BackendReadFixture *const f = (BackendReadFixture *)user;
    size_t available = 0u, amount = 0u;
    assert(f != NULL && destination != NULL && bytes_read != NULL && last_error != NULL);
    ++f->calls; f->last_backend_handle = backend_handle;
    f->last_offset = offset; f->last_requested = requested;
    *bytes_read = 0u; *last_error = 0u;
    if (backend_handle != 42u) { *last_error = 6u; return false; }
    if (offset >= f->size) return true;
    available = f->size - (size_t)offset;
    amount = requested < available ? requested : available;
    memcpy(destination, f->bytes + (size_t)offset, amount);
    *bytes_read = amount;
    return true;
}

static void invoke_file_read(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    uint32_t index,
    uint32_t destination_va,
    uint32_t requested)
{
    cpu->eip = UINT32_C(0x00535F06);
    cpu->gpr[STRONGHOLD_X86_ESP] = HD_STACK_VA;
    cpu->exception_code = 0u;
    write32(memory, HD_STACK_VA, HD_RETURN_VA);
    write32(memory, HD_STACK_VA + 4u, index);
    write32(memory, HD_STACK_VA + 8u, destination_va);
    write32(memory, HD_STACK_VA + 12u, requested);
    stronghold_hd_lift_00535F06(cpu);
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == HD_RETURN_VA);
    /* The wrapper is cdecl: only the return address is consumed. */
    assert(cpu->gpr[STRONGHOLD_X86_ESP] == HD_STACK_VA + 4u);
}


static void invoke_handle_lookup(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    uint32_t index)
{
    cpu->eip = UINT32_C(0x005425D3);
    cpu->gpr[STRONGHOLD_X86_ESP] = HD_STACK_VA;
    cpu->exception_code = 0u;
    write32(memory, HD_STACK_VA, HD_RETURN_VA);
    write32(memory, HD_STACK_VA + 4u, index);
    stronghold_hd_lift_005425D3(cpu);
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == HD_RETURN_VA);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] == HD_STACK_VA + 4u);
}

static void invoke_file_seek(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    uint32_t index,
    uint32_t low_distance,
    uint32_t high_distance,
    uint32_t move_method)
{
    cpu->eip = UINT32_C(0x005428A0);
    cpu->gpr[STRONGHOLD_X86_ESP] = HD_STACK_VA;
    cpu->exception_code = 0u;
    write32(memory, HD_STACK_VA, HD_RETURN_VA);
    write32(memory, HD_STACK_VA + 4u, index);
    write32(memory, HD_STACK_VA + 8u, low_distance);
    write32(memory, HD_STACK_VA + 12u, high_distance);
    write32(memory, HD_STACK_VA + 16u, move_method);
    stronghold_hd_lift_005428A0(cpu);
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == HD_RETURN_VA);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] == HD_STACK_VA + 4u);
}

int main(void)
{
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext hle_context;
    StrongholdX86CpuState cpu;
    StrongholdWin32ImportBinding import_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS + 6u];
    StrongholdRecompDispatch dispatch;
    HandleOpsFixture ops = {
        .close_success = true,
        .std_handle_success = true
    };
    size_t registered = 0u;

    memset(guest_image, 0, sizeof(guest_image));
    assert(stronghold_guest_memory_init(
        &memory, guest_image, HD_IMAGE_BASE, sizeof(guest_image)));
    assert(stronghold_win32_hle_context_init(&hle_context, &memory));
    BackendReadFixture backend_read_fixture = {
        .bytes = { 0x53u, 0x48u, 0x44u, 0x52u }, .size = 4u
    };
    stronghold_win32_hle_set_file_ops(
        &hle_context, NULL, fake_backend_read, NULL,
        NULL, NULL, NULL, &backend_read_fixture);
    stronghold_win32_hle_set_handle_ops(
        &hle_context, fake_close_handle, fake_set_std_handle, &ops);

    assert(stronghold_win32_import_table_init(
        &imports, import_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    assert(stronghold_recomp_dispatch_init(
        &dispatch, dispatch_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS + 6u));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.win32_hle_context = &hle_context;

    assert(stronghold_win32_hle_register_implemented(
        &imports, &dispatch, STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE, &registered) ==
        STRONGHOLD_WIN32_HLE_REGISTRY_OK);
    assert(registered == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);
    assert(imports.count == registered && dispatch.count == registered);

    patch_handle_iat(&memory, &imports);
    write32(&memory, HD_HANDLE_COUNT_VA, 32u);
    write32(&memory, HD_HANDLE_PAGES_VA, HD_HANDLE_PAGE_VA);
    write32(&memory, HD_STD_HANDLE_FLAG_VA, 0u);

    init_handle_entry(&memory, 7u, 0x11112222u);
    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x005357E1),
        stronghold_hd_lift_005357E1) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x00535878),
        stronghold_hd_lift_00535878) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x00535F06),
        stronghold_hd_lift_00535F06) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    /* Test seam for the still-separate inner cdecl file-reader routine. */
    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x00535945),
        stronghold_hd_lift_00535945) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x005425D3),
        stronghold_hd_lift_005425D3) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x005428A0),
        stronghold_hd_lift_005428A0) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    invoke_resource_release(&cpu, &memory, 7u);
    assert(ops.close_calls == 1u);
    assert(ops.closed_handle == 0x11112222u);
    assert(read32(&memory, entry_va(7u)) == UINT32_MAX);
    uint8_t released_flags = 0xFFu;
    assert(stronghold_guest_read8(
        &memory, entry_va(7u) + HD_HANDLE_FLAGS_OFFSET, &released_flags));
    assert(released_flags == 0u);
    assert(read32(&memory, entry_va(7u) + HD_HANDLE_LOCK_COUNT_OFFSET) == 1u);
    assert(hle_context.critical_sections[0].active);
    assert(hle_context.critical_sections[0].owner_thread_id == 0u);
    assert(hle_context.critical_sections[0].recursion_count == 0u);

    /* A failed OS CloseHandle still releases the HD table slot, but preserves
     * the operating-system failure via the guest LastError contract. */
    init_handle_entry(&memory, 9u, 0x33334444u);
    ops.close_success = false;
    ops.close_error = 6u;
    invoke_resource_release(&cpu, &memory, 9u);
    assert(ops.close_calls == 2u && ops.closed_handle == 0x33334444u);
    assert(read32(&memory, entry_va(9u)) == UINT32_MAX);
    released_flags = 0xFFu;
    assert(stronghold_guest_read8(
        &memory, entry_va(9u) + HD_HANDLE_FLAGS_OFFSET, &released_flags));
    assert(released_flags == 0u);
    assert(hle_context.tls_threads[0].active);
    /* The OS CloseHandle adapter reported ERROR_INVALID_HANDLE (6). */
    assert(hle_context.tls_threads[0].last_error == 6u);
    assert(hle_context.critical_sections[1].owner_thread_id == 0u);
    assert(hle_context.critical_sections[1].recursion_count == 0u);

    /* Invalid and special pseudo handles fail closed without calling the OS. */
    ops.close_success = true;
    const uint32_t close_calls_before_invalid = ops.close_calls;
    invoke_resource_release(&cpu, &memory, 99u);
    assert(cpu.eax == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 9u);
    assert(ops.close_calls == close_calls_before_invalid);
    invoke_resource_release(&cpu, &memory, UINT32_C(0xFFFFFFFE));
    assert(cpu.eax == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 9u);
    assert(ops.close_calls == close_calls_before_invalid);

    /* An active HD slot whose stored HANDLE is INVALID_HANDLE_VALUE follows
     * the source's 0x005357E1 path: no OS close, clear active byte, return 0. */
    init_handle_entry(&memory, 13u, UINT32_MAX);
    invoke_resource_release(&cpu, &memory, 13u);
    assert(cpu.eax == 0u);
    assert(ops.close_calls == close_calls_before_invalid);
    assert(read32(&memory, entry_va(13u)) == UINT32_MAX);
    released_flags = 0xFFu;
    assert(stronghold_guest_read8(
        &memory, entry_va(13u) + HD_HANDLE_FLAGS_OFFSET, &released_flags));
    assert(released_flags == 0u);
    assert(hle_context.tls_threads[0].last_error == 9u);

    /* Standard output slot: when HD redirects standard handles, clear it via
     * SetStdHandle before releasing the table entry. */
    init_handle_entry(&memory, 1u, 0x55556666u);
    write32(&memory, HD_STD_HANDLE_FLAG_VA, 1u);
    const uint32_t close_calls_before_std = ops.close_calls;
    invoke_resource_release(&cpu, &memory, 1u);
    assert(ops.std_handle_calls == 1u);
    assert(ops.std_handle_type == UINT32_C(0xFFFFFFF5));
    assert(ops.std_handle_value == 0u);
    assert(ops.close_calls == close_calls_before_std + 1u);
    assert(read32(&memory, entry_va(1u)) == UINT32_MAX);
    released_flags = 0xFFu;
    assert(stronghold_guest_read8(
        &memory, entry_va(1u) + HD_HANDLE_FLAGS_OFFSET, &released_flags));
    assert(released_flags == 0u);

    /* Duplicate stdout/stderr handles are not closed twice. */
    init_handle_entry(&memory, 1u, 0x77778888u);
    init_handle_entry(&memory, 2u, 0x77778888u);
    const uint32_t close_calls_before_duplicate = ops.close_calls;
    invoke_resource_release(&cpu, &memory, 1u);
    assert(ops.close_calls == close_calls_before_duplicate);
    assert(ops.std_handle_type == UINT32_C(0xFFFFFFF5));
    assert(read32(&memory, entry_va(1u)) == UINT32_MAX);
    assert(read32(&memory, entry_va(2u)) == 0x77778888u);
    released_flags = 0xFFu;
    assert(stronghold_guest_read8(
        &memory, entry_va(1u) + HD_HANDLE_FLAGS_OFFSET, &released_flags));
    assert(released_flags == 0u);


    /* Binary-mode reader path: real ReadFile HLE, partial read, then EOF. */
    const uint32_t hle_file_handle_for_read = UINT32_C(0x12344321);
    hle_context.file_handles[0] = (StrongholdWin32HleFileHandle){
        .guest_handle = hle_file_handle_for_read, .backend_handle = 42u,
        .size = 4u, .position = 0u, .writable = false, .active = true
    };
    init_handle_entry(&memory, 11u, hle_file_handle_for_read);
    invoke_file_read(&cpu, &memory, 11u, 0x00800000u, 8u);
    assert(backend_read_fixture.calls == 1u);
    assert(backend_read_fixture.last_backend_handle == 42u);
    assert(backend_read_fixture.last_offset == 0u);
    assert(backend_read_fixture.last_requested == 8u);
    assert(hle_context.file_handles[0].position == 4u && cpu.eax == 4u);
    static const uint8_t expected_read[] = { 0x53u, 0x48u, 0x44u, 0x52u };
    for (uint32_t i = 0u; i < sizeof(expected_read); ++i) {
        uint8_t value = 0u;
        assert(stronghold_guest_read8(&memory, 0x00800000u + i, &value));
        assert(value == expected_read[i]);
    }
    invoke_file_read(&cpu, &memory, 11u, 0x00800010u, 8u);
    assert(cpu.eax == 0u && backend_read_fixture.calls == 2u);
    assert(hle_context.file_handles[0].position == 4u);
    assert(read32(&memory, entry_va(11u) + HD_HANDLE_LOCK_COUNT_OFFSET) == 1u);
    bool file_cs_found = false;
    for (size_t i = 0u; i < 64u; ++i) {
        if (hle_context.critical_sections[i].guest_address ==
                entry_va(11u) + HD_HANDLE_CS_OFFSET) {
            file_cs_found = true;
            assert(hle_context.critical_sections[i].active);
            assert(hle_context.critical_sections[i].owner_thread_id == 0u);
            assert(hle_context.critical_sections[i].recursion_count == 0u);
        }
    }
    assert(file_cs_found);

    /* A zero-length read and a handle flagged as non-readable both return
     * zero without entering the guest file-reader core. */
    const uint32_t reads_before_shortcuts = backend_read_fixture.calls;
    invoke_file_read(&cpu, &memory, 11u, 0u, 0u);
    assert(cpu.eax == 0u && backend_read_fixture.calls == reads_before_shortcuts);
    init_handle_entry(&memory, 12u, 0x12344322u);
    assert(stronghold_guest_write8(
        &memory, entry_va(12u) + HD_HANDLE_FLAGS_OFFSET, 0x03u));
    invoke_file_read(&cpu, &memory, 12u, 0x00800000u, 8u);
    assert(cpu.eax == 0u && backend_read_fixture.calls == reads_before_shortcuts);
    assert(read32(&memory, entry_va(12u) + HD_HANDLE_LOCK_COUNT_OFFSET) == 0u);

    /* Invalid/special handles and oversized/null-buffer requests fail closed
     * with the same Win32 LastError values observed in the PE disassembly. */
    invoke_file_read(&cpu, &memory, 99u, 0x00800000u, 8u);
    assert(cpu.eax == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 9u);
    invoke_file_read(&cpu, &memory, UINT32_C(0xFFFFFFFE), 0x00800000u, 8u);
    assert(cpu.eax == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 9u);
    invoke_file_read(&cpu, &memory, 11u, 0x00800000u, UINT32_C(0x80000000));
    assert(cpu.eax == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 22u);
    invoke_file_read(&cpu, &memory, 11u, 0u, 1u);
    assert(cpu.eax == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 22u);


    /* Exact 0x005425D3 handle-table lookup and 0x005428A0 SetFilePointer
     * wrapper. The HLE file handle is backed by the same guest handle value. */
    const uint32_t hle_file_handle = UINT32_C(0xE1000042);
    hle_context.file_handles[0] = (StrongholdWin32HleFileHandle){
        .guest_handle = hle_file_handle,
        .backend_handle = 42u,
        .size = UINT64_C(0x200000100),
        .position = 10u,
        .writable = false,
        .active = true
    };
    init_handle_entry(&memory, 14u, hle_file_handle);
    invoke_handle_lookup(&cpu, &memory, 14u);
    assert(cpu.eax == hle_file_handle);
    invoke_handle_lookup(&cpu, &memory, 99u);
    assert(cpu.eax == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 9u);
    invoke_handle_lookup(&cpu, &memory, UINT32_C(0xFFFFFFFE));
    assert(cpu.eax == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 9u);

    init_handle_entry(&memory, 16u, hle_file_handle);
    assert(stronghold_guest_write8(
        &memory, entry_va(16u) + HD_HANDLE_FLAGS_OFFSET, 0x03u));
    invoke_file_seek(&cpu, &memory, 16u, 5u, 0u, 1u); /* FILE_CURRENT */
    assert(cpu.eax == 15u && cpu.edx == 0u);
    assert(hle_context.file_handles[0].position == 15u);
    uint8_t seek_flags = 0u;
    assert(stronghold_guest_read8(
        &memory, entry_va(16u) + HD_HANDLE_FLAGS_OFFSET, &seek_flags));
    assert(seek_flags == 0x01u);

    /* A non-zero initial high DWORD is passed by address to the HLE API and
     * returned in EDX, matching the original wrapper's EDX:EAX result. */
    assert(stronghold_guest_write8(
        &memory, entry_va(16u) + HD_HANDLE_FLAGS_OFFSET, 0x03u));
    invoke_file_seek(&cpu, &memory, 16u, 0u, 1u, 0u); /* FILE_BEGIN + 2^32 */
    assert(cpu.eax == 0u && cpu.edx == 1u);
    assert(hle_context.file_handles[0].position == UINT64_C(0x100000000));

    /* Invalid move method is reported by the real SetFilePointer HLE; the
     * guest wrapper still clears its transient seek flag and returns -1. */
    assert(stronghold_guest_write8(
        &memory, entry_va(16u) + HD_HANDLE_FLAGS_OFFSET, 0x03u));
    invoke_file_seek(&cpu, &memory, 16u, 0u, 0u, 3u);
    assert(cpu.eax == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 87u);
    assert(stronghold_guest_read8(
        &memory, entry_va(16u) + HD_HANDLE_FLAGS_OFFSET, &seek_flags));
    assert(seek_flags == 0x01u);

    invoke_file_seek(&cpu, &memory, 99u, 0u, 0u, 0u);
    assert(cpu.eax == UINT32_MAX && cpu.edx == UINT32_MAX);
    assert(hle_context.tls_threads[0].last_error == 9u);

    puts("stronghold_hd_resource_lifts: PASS");
    return 0;
}
