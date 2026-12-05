#include "guest_memory.h"
#include "recomp_cpu.h"
#include "recomp_dispatch.h"
#include "win32_hle.h"
#include "win32_hle_registry.h"
#include "win32_imports.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    GUEST_BASE = 0x00400000u,
    GUEST_SIZE = 0x00008000u,
    STACK_VA = 0x00401000u,
    RETURN_VA = 0x00402000u,
    VERSION_INFO_VA = 0x00403000u,
    OSVERSIONINFOA_BYTES = 148u,
    OSVERSIONINFOEXA_BYTES = 156u
};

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

static uint8_t read8(StrongholdGuestMemory *memory, uint32_t address)
{
    uint8_t value = 0xFFu;
    assert(stronghold_guest_read8(memory, address, &value));
    return value;
}

static uint32_t resolve_import(
    StrongholdWin32ImportTable *imports, const char *name)
{
    StrongholdPe32Import probe = {0};
    uint32_t address = 0u;
    (void)strcpy(probe.module, "KERNEL32.dll");
    (void)strcpy(probe.name, name);
    assert(stronghold_win32_import_resolve(imports, &probe, &address));
    return address;
}

static void invoke(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    const StrongholdRecompDispatch *dispatch,
    uint32_t import_va,
    uint32_t argument_count,
    const uint32_t *arguments)
{
    cpu->gpr[STRONGHOLD_X86_ESP] = STACK_VA;
    cpu->exception_code = 0u;
    write32(memory, STACK_VA, RETURN_VA);
    for (uint32_t i = 0u; i < argument_count; ++i)
        write32(memory, STACK_VA + 4u + i * 4u, arguments[i]);
    cpu->eip = import_va;
    assert(stronghold_recomp_step(dispatch, cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == RETURN_VA);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] ==
           STACK_VA + 4u + argument_count * 4u);
}

int main(void)
{
    uint8_t arena[GUEST_SIZE] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdWin32ImportBinding import_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdRecompDispatch dispatch;
    StrongholdX86CpuState cpu;
    size_t registered = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, GUEST_BASE, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    assert(stronghold_win32_import_table_init(
        &imports, import_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    assert(stronghold_recomp_dispatch_init(
        &dispatch, dispatch_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.host_context = &context;
    cpu.thread_id = 1u;

    assert(stronghold_win32_hle_register_implemented(
        &imports, &dispatch,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE, &registered) ==
        STRONGHOLD_WIN32_HLE_REGISTRY_OK);
    assert(registered == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);

    const uint32_t get_acp = resolve_import(&imports, "GetACP");
    const uint32_t get_oemcp = resolve_import(&imports, "GetOEMCP");
    const uint32_t user_lcid =
        resolve_import(&imports, "GetUserDefaultLCID");
    const uint32_t system_lcid =
        resolve_import(&imports, "GetSystemDefaultLCID");
    const uint32_t get_version = resolve_import(&imports, "GetVersionExA");
    const uint32_t is_debugger =
        resolve_import(&imports, "IsDebuggerPresent");

    invoke(&cpu, &memory, &dispatch, get_acp, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1251u);
    invoke(&cpu, &memory, &dispatch, get_oemcp, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 437u);
    invoke(&cpu, &memory, &dispatch, user_lcid, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x0419u);
    invoke(&cpu, &memory, &dispatch, system_lcid, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x0409u);
    invoke(&cpu, &memory, &dispatch, is_debugger, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    /* OSVERSIONINFOEXA: Windows 8 profile, with all optional fields cleared
     * except wProductType=VER_NT_WORKSTATION. */
    uint8_t version_buffer[OSVERSIONINFOEXA_BYTES];
    memset(version_buffer, 0xCC, sizeof(version_buffer));
    assert(stronghold_guest_write_bytes(
        &memory, VERSION_INFO_VA, version_buffer, sizeof(version_buffer)));
    write32(&memory, VERSION_INFO_VA, OSVERSIONINFOEXA_BYTES);
    const uint32_t version_args[1] = {VERSION_INFO_VA};
    invoke(&cpu, &memory, &dispatch, get_version, 1u, version_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, VERSION_INFO_VA) == OSVERSIONINFOEXA_BYTES);
    assert(read32(&memory, VERSION_INFO_VA + 4u) == 6u);
    assert(read32(&memory, VERSION_INFO_VA + 8u) == 2u);
    assert(read32(&memory, VERSION_INFO_VA + 12u) == 9200u);
    assert(read32(&memory, VERSION_INFO_VA + 16u) == 2u);
    for (uint32_t i = 20u; i < 148u; ++i)
        assert(read8(&memory, VERSION_INFO_VA + i) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 148u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 149u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 150u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 151u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 152u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 153u) == 0u);
    assert(read8(&memory, VERSION_INFO_VA + 154u) == 1u);
    assert(read8(&memory, VERSION_INFO_VA + 155u) == 0u);
    assert(context.tls_threads[0].last_error == 0u);

    /* Basic OSVERSIONINFOA is also a supported exact size. */
    write32(&memory, VERSION_INFO_VA, OSVERSIONINFOA_BYTES);
    invoke(&cpu, &memory, &dispatch, get_version, 1u, version_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, VERSION_INFO_VA + 4u) == 6u);
    assert(read32(&memory, VERSION_INFO_VA + 8u) == 2u);

    /* Unsupported sizes fail closed with ERROR_INSUFFICIENT_BUFFER (122). */
    write32(&memory, VERSION_INFO_VA, OSVERSIONINFOA_BYTES - 1u);
    invoke(&cpu, &memory, &dispatch, get_version, 1u, version_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 122u);

    /* A null pointer is a Win32 invalid parameter, not an unchecked write. */
    const uint32_t null_version_args[1] = {0u};
    invoke(&cpu, &memory, &dispatch, get_version, 1u, null_version_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 87u);

    puts("win32_hle_locale: PASS");
    return 0;
}
