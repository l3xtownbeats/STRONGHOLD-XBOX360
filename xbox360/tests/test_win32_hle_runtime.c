#include "win32_hle_runtime.h"
#include "recomp_call.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t timer_callback_calls;

static void test_process_heap_command_line(void)
{
    enum {
        ARENA_SIZE = 0x04000000u,
        STACK_VA = 0x03010000u,
        RETURN_VA = 0x0040F100u
    };
    uint8_t *const arena = (uint8_t *)calloc(ARENA_SIZE, 1u);
    assert(arena != NULL);

    StrongholdGuestMemory memory;
    StrongholdWin32HleRuntime runtime;
    StrongholdX86CpuState cpu;
    assert(stronghold_guest_memory_init(
        &memory, arena, 0u, ARENA_SIZE));
    assert(stronghold_win32_hle_runtime_init(
        &runtime, &memory,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE) ==
        STRONGHOLD_WIN32_HLE_RUNTIME_OK);
    assert(stronghold_win32_hle_runtime_attach_process_heap(&runtime));
    assert(runtime.process_heap_initialized);
    assert(stronghold_win32_hle_set_main_module(
        &runtime.context, 0x00400000u, "Stronghold.exe"));

    StrongholdPe32Import imported = {0};
    uint32_t get_command_line_va = 0u;
    (void)strcpy(imported.module, "KERNEL32.dll");
    (void)strcpy(imported.name, "GetCommandLineA");
    assert(stronghold_win32_import_resolve(
        &runtime.imports, &imported, &get_command_line_va));

    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_win32_hle_runtime_attach_cpu(&runtime, &cpu));
    cpu.esp = STACK_VA;
    assert(stronghold_guest_write32(&memory, STACK_VA, RETURN_VA));
    cpu.eip = get_command_line_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == 0u);
    assert(cpu.eax != 0u);
    assert(cpu.eip == RETURN_VA);
    assert(cpu.esp == STACK_VA + 4u);

    char command_line[64] = {0};
    assert(stronghold_guest_read_bytes(
        &memory, cpu.eax, command_line, sizeof(command_line)));
    assert(strcmp(command_line, "\"game:\\Stronghold.exe\"") == 0);

    free(arena);
}

static void test_get_startup_info_a(void)
{
    enum {
        ARENA_SIZE = 0x10000u,
        STACK_VA = 0x8000u,
        STARTUP_INFO_VA = 0x4000u,
        INVALID_STARTUP_INFO_VA = ARENA_SIZE - 16u,
        RETURN_VA = 0x0040F200u,
        STARTUP_INFO_SIZE = 68u,
        STARTUP_INFO_FLAGS_OFFSET = 44u,
        STARTUP_INFO_STD_INPUT_OFFSET = 56u,
        STARTUP_INFO_STD_OUTPUT_OFFSET = 60u,
        STARTUP_INFO_STD_ERROR_OFFSET = 64u,
        STARTF_USESTDHANDLES = 0x00000100u,
        STD_INPUT_HANDLE_VALUE = 0x00000101u,
        STD_OUTPUT_HANDLE_VALUE = 0x00000102u,
        STD_ERROR_HANDLE_VALUE = 0x00000103u
    };
    uint8_t *const arena = (uint8_t *)calloc(ARENA_SIZE, 1u);
    assert(arena != NULL);

    StrongholdGuestMemory memory;
    StrongholdWin32HleRuntime runtime;
    StrongholdX86CpuState cpu;
    StrongholdPe32Import imported = {0};
    uint32_t get_startup_info_va = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0u, ARENA_SIZE));
    assert(stronghold_win32_hle_runtime_init(
        &runtime, &memory,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE) ==
        STRONGHOLD_WIN32_HLE_RUNTIME_OK);
    stronghold_win32_hle_set_standard_handles(
        &runtime.context,
        STD_INPUT_HANDLE_VALUE,
        STD_OUTPUT_HANDLE_VALUE,
        STD_ERROR_HANDLE_VALUE);

    (void)strcpy(imported.module, "KERNEL32.dll");
    (void)strcpy(imported.name, "GetStartupInfoA");
    assert(stronghold_win32_import_resolve(
        &runtime.imports, &imported, &get_startup_info_va));

    /* Poison the guest buffer first: GetStartupInfoA must clear all 68 bytes. */
    for (uint32_t i = 0u; i < STARTUP_INFO_SIZE; ++i) {
        assert(stronghold_guest_write8(
            &memory, STARTUP_INFO_VA + i, 0xA5u));
    }

    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_win32_hle_runtime_attach_cpu(&runtime, &cpu));
    cpu.esp = STACK_VA;
    assert(stronghold_guest_write32(&memory, STACK_VA, RETURN_VA));
    assert(stronghold_guest_write32(
        &memory, STACK_VA + 4u, STARTUP_INFO_VA));
    cpu.eip = get_startup_info_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == 0u);
    assert(cpu.eip == RETURN_VA);
    assert(cpu.esp == STACK_VA + 8u);

    uint32_t value = 0u;
    assert(stronghold_guest_read32(&memory, STARTUP_INFO_VA, &value));
    assert(value == STARTUP_INFO_SIZE);
    assert(stronghold_guest_read32(
        &memory, STARTUP_INFO_VA + STARTUP_INFO_FLAGS_OFFSET, &value));
    assert(value == STARTF_USESTDHANDLES);
    assert(stronghold_guest_read32(
        &memory, STARTUP_INFO_VA + STARTUP_INFO_STD_INPUT_OFFSET, &value));
    assert(value == STD_INPUT_HANDLE_VALUE);
    assert(stronghold_guest_read32(
        &memory, STARTUP_INFO_VA + STARTUP_INFO_STD_OUTPUT_OFFSET, &value));
    assert(value == STD_OUTPUT_HANDLE_VALUE);
    assert(stronghold_guest_read32(
        &memory, STARTUP_INFO_VA + STARTUP_INFO_STD_ERROR_OFFSET, &value));
    assert(value == STD_ERROR_HANDLE_VALUE);

    /* Fields not explicitly populated by the adapter must remain zero. */
    assert(stronghold_guest_read32(&memory, STARTUP_INFO_VA + 4u, &value));
    assert(value == 0u);
    assert(stronghold_guest_read32(&memory, STARTUP_INFO_VA + 40u, &value));
    assert(value == 0u);

    /* An out-of-range STARTUPINFOA must fail as a guest access violation. */
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_win32_hle_runtime_attach_cpu(&runtime, &cpu));
    cpu.esp = STACK_VA;
    assert(stronghold_guest_write32(&memory, STACK_VA, RETURN_VA));
    assert(stronghold_guest_write32(
        &memory, STACK_VA + 4u, INVALID_STARTUP_INFO_VA));
    cpu.eip = get_startup_info_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);

    free(arena);
}

static void test_guest_timer_callback(StrongholdX86CpuState *cpu)
{
    ++timer_callback_calls;
    if (cpu == NULL || cpu->memory == NULL ||
        !stronghold_x86_ret32(cpu, cpu->memory, 20u)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
    }
}


enum {
    TEST_PE_FILE_BYTES = 0x600,
    TEST_PE_IMAGE_BYTES = 0x3000,
    TEST_PE_BASE = 0x00400000u,
    TEST_PE_NT_OFFSET = 0x80u,
    TEST_PE_OPTIONAL_OFFSET = 0x98u,
    TEST_PE_SECTION_TABLE_OFFSET = 0x178u
};

static void put_u16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void put_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static uint8_t *make_test_pe32(size_t *size_out)
{
    uint8_t *file = (uint8_t *)calloc(TEST_PE_FILE_BYTES, 1u);
    assert(file != NULL);
    *size_out = TEST_PE_FILE_BYTES;
    put_u16(file, 0x5A4Du);
    put_u32(file + 0x3Cu, TEST_PE_NT_OFFSET);
    put_u32(file + TEST_PE_NT_OFFSET, 0x00004550u);

    uint8_t *coff = file + TEST_PE_NT_OFFSET + 4u;
    put_u16(coff, STRONGHOLD_PE32_MACHINE_I386);
    put_u16(coff + 2u, 2u);
    put_u16(coff + 16u, 224u);

    uint8_t *optional = file + TEST_PE_OPTIONAL_OFFSET;
    put_u16(optional, 0x010Bu);
    put_u32(optional + 16u, 0x1000u);
    put_u32(optional + 20u, 0x1000u);
    put_u32(optional + 24u, 0x2000u);
    put_u32(optional + 28u, TEST_PE_BASE);
    put_u32(optional + 32u, 0x1000u);
    put_u32(optional + 36u, 0x200u);
    put_u32(optional + 56u, TEST_PE_IMAGE_BYTES);
    put_u32(optional + 60u, 0x200u);
    put_u16(optional + 68u, 2u);
    put_u32(optional + 92u, 16u);
    put_u32(optional + 96u + 8u, 0x2000u);
    put_u32(optional + 96u + 12u, 0x28u);

    uint8_t *text = file + TEST_PE_SECTION_TABLE_OFFSET;
    memcpy(text, ".text", 5u);
    put_u32(text + 8u, 0x100u);
    put_u32(text + 12u, 0x1000u);
    put_u32(text + 16u, 0x200u);
    put_u32(text + 20u, 0x200u);
    put_u32(text + 36u, 0x60000020u);
    file[0x200u] = 0xC3u;

    uint8_t *idata = text + 40u;
    memcpy(idata, ".idata", 6u);
    put_u32(idata + 8u, 0x100u);
    put_u32(idata + 12u, 0x2000u);
    put_u32(idata + 16u, 0x200u);
    put_u32(idata + 20u, 0x400u);
    put_u32(idata + 36u, 0xC0000040u);

    put_u32(file + 0x400u, 0x2040u);
    put_u32(file + 0x40Cu, 0x2030u);
    put_u32(file + 0x410u, 0x2060u);
    memcpy(file + 0x430u, "KERNEL32.dll", 13u);
    put_u32(file + 0x440u, 0x2070u);
    put_u32(file + 0x444u, 0x80000007u);
    put_u32(file + 0x460u, 0x2070u);
    put_u32(file + 0x464u, 0x80000007u);
    put_u16(file + 0x470u, 2u);
    memcpy(file + 0x472u, "GetTickCount", 13u);
    return file;
}

static void test_guest_import_stub(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL || cpu->memory == NULL ||
        !stronghold_x86_ret32(cpu, cpu->memory, 0u)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
    }
}

static void test_runtime_pe_load_and_import_audit(void)
{
    size_t file_size = 0u;
    uint8_t *const file = make_test_pe32(&file_size);
    enum {
        TEST_PE_RUNTIME_ARENA_BYTES = 0x04000000u,
        TEST_RUNTIME_STACK_LIMIT = 0x01000000u,
        TEST_RUNTIME_STACK_BASE = 0x01100000u
    };
    uint8_t *const arena =
        (uint8_t *)calloc(TEST_PE_RUNTIME_ARENA_BYTES, 1u);
    assert(arena != NULL);

    StrongholdGuestMemory memory;
    StrongholdGuestAddressSpace address_space;
    StrongholdWin32HleRuntime runtime;
    StrongholdPe32Image image = { 0 };
    StrongholdPe32Import unresolved_imports[2] = { 0 };
    size_t unresolved_index = SIZE_MAX;
    size_t unresolved_count = 0u;

    /* Keep the guest arena larger than the image so its separately
     * reserved NT_TIB page lives outside the mapped PE range. */
    assert(stronghold_guest_memory_init(
        &memory, arena, 0u, TEST_PE_RUNTIME_ARENA_BYTES));
    stronghold_guest_address_space_init(&address_space);
    assert(stronghold_win32_hle_runtime_init(
        &runtime, &memory, STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE) ==
        STRONGHOLD_WIN32_HLE_RUNTIME_OK);

    /* Name import resolves; ordinal import is intentionally missing first. */
    assert(stronghold_win32_hle_runtime_load_image(
        &runtime, file, file_size, &address_space,
        &image, &unresolved_index) == STRONGHOLD_PE32_LOAD_IMPORTS_FAILED);
    assert(unresolved_index == 1u);
    assert(runtime.tib_initialized && runtime.tib_address_reserved);
    assert(runtime.tib_guest_va == 0x00001000u);
    assert(address_space.count == 2u);
    assert(address_space.regions[0].start == runtime.tib_guest_va);
    assert(address_space.regions[0].kind == STRONGHOLD_GUEST_REGION_RUNTIME);
    assert(address_space.regions[1].start == TEST_PE_BASE);
    assert(address_space.regions[1].kind == STRONGHOLD_GUEST_REGION_HD_IMAGE);
    assert(image.entry_point_va == TEST_PE_BASE + 0x1000u);

    assert(stronghold_win32_hle_runtime_audit_image_imports(
        &runtime, &image, unresolved_imports, 2u,
        &unresolved_count) == STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved_count == 1u);
    assert(unresolved_imports[0].by_ordinal);
    assert(unresolved_imports[0].ordinal == 7u);
    assert(strcmp(unresolved_imports[0].module, "KERNEL32.dll") == 0);

    const uint32_t ordinal_stub = 0xF1000000u;
    assert(stronghold_win32_import_bind_ordinal(
        &runtime.imports, "KERNEL32.dll", 7u, ordinal_stub) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_win32_hle_runtime_register_guest_function(
        &runtime, ordinal_stub, test_guest_import_stub) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_win32_hle_runtime_bind_image(
        &runtime, &image, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved_index == SIZE_MAX);

    StrongholdPe32Import get_tick_count = { 0 };
    (void)strcpy(get_tick_count.module, "KERNEL32.dll");
    (void)strcpy(get_tick_count.name, "GetTickCount");
    uint32_t get_tick_stub = 0u;
    assert(stronghold_win32_import_resolve(
        &runtime.imports, &get_tick_count, &get_tick_stub));
    uint32_t iat_value = 0u;
    assert(stronghold_guest_read32(
        &memory, TEST_PE_BASE + 0x2060u, &iat_value));
    assert(iat_value == get_tick_stub);
    assert(stronghold_guest_read32(
        &memory, TEST_PE_BASE + 0x2064u, &iat_value));
    assert(iat_value == ordinal_stub);
    assert(address_space.count == 2u);
    assert(stronghold_win32_hle_runtime_install_builtin_modules(
        &runtime, &address_space) == STRONGHOLD_WIN32_HLE_RUNTIME_OK);
    assert(runtime.builtin_modules_installed);
    assert(address_space.count == 8u);
    assert(runtime.module_registry.count == 7u);
    assert(stronghold_guest_module_find(&runtime.module_registry,"KERNEL32.dll") != NULL);
    assert(stronghold_guest_module_find(&runtime.module_registry,"USER32.dll") != NULL);
    assert(stronghold_guest_module_find(&runtime.module_registry,"WINMM.dll") != NULL);
    assert(stronghold_guest_module_find(&runtime.module_registry,"DDRAW.dll") != NULL);
    assert(stronghold_guest_module_find(&runtime.module_registry,"GDI32.dll") != NULL);
    assert(stronghold_guest_module_find(&runtime.module_registry,"NTDLL.dll") != NULL);

    /* The PE loader publishes the main-module base/name to GetModuleHandleA. */
    StrongholdPe32Import get_module_handle = { 0 };
    (void)strcpy(get_module_handle.module, "KERNEL32.dll");
    (void)strcpy(get_module_handle.name, "GetModuleHandleA");
    uint32_t get_module_handle_va = 0u;
    assert(stronghold_win32_import_resolve(
        &runtime.imports, &get_module_handle, &get_module_handle_va));
    StrongholdPe32Import load_library = { 0 };
    (void)strcpy(load_library.module, "KERNEL32.dll");
    (void)strcpy(load_library.name, "LoadLibraryA");
    uint32_t load_library_va = 0u;
    assert(stronghold_win32_import_resolve(
        &runtime.imports, &load_library, &load_library_va));
    StrongholdPe32Import free_library = { 0 };
    (void)strcpy(free_library.module, "KERNEL32.dll");
    (void)strcpy(free_library.name, "FreeLibrary");
    uint32_t free_library_va = 0u;
    assert(stronghold_win32_import_resolve(
        &runtime.imports, &free_library, &free_library_va));
    StrongholdPe32Import get_module_file_name = { 0 };
    (void)strcpy(get_module_file_name.module, "KERNEL32.dll");
    (void)strcpy(get_module_file_name.name, "GetModuleFileNameA");
    uint32_t get_module_file_name_va = 0u;
    assert(stronghold_win32_import_resolve(
        &runtime.imports, &get_module_file_name, &get_module_file_name_va));
    StrongholdX86CpuState guest_cpu;
    stronghold_x86_cpu_reset(&guest_cpu);
    assert(stronghold_win32_hle_runtime_attach_cpu(&runtime, &guest_cpu));
    assert(guest_cpu.fs_base == runtime.tib_guest_va);
    uint32_t tib_exception_list = 0u;
    uint32_t tib_self = 0u;
    uint32_t tib_stack_base = UINT32_MAX;
    uint32_t tib_stack_limit = UINT32_MAX;
    assert(stronghold_guest_read32(
        &memory, guest_cpu.fs_base + 0x00u, &tib_exception_list));
    assert(stronghold_guest_read32(
        &memory, guest_cpu.fs_base + 0x18u, &tib_self));
    assert(stronghold_guest_read32(
        &memory, guest_cpu.fs_base + 0x04u, &tib_stack_base));
    assert(stronghold_guest_read32(
        &memory, guest_cpu.fs_base + 0x08u, &tib_stack_limit));
    assert(tib_exception_list == STRONGHOLD_WIN32_HLE_RUNTIME_TIB_EXCEPTION_CHAIN_END);
    assert(tib_self == guest_cpu.fs_base);
    /* Generic CPU attachment leaves stack ownership explicit. Once the caller
     * supplies a verified committed range, both NT_TIB fields are published. */
    assert(tib_stack_base == 0u && tib_stack_limit == 0u);
    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x100u;
    assert(stronghold_win32_hle_runtime_set_stack_bounds(
        &runtime, TEST_RUNTIME_STACK_BASE, TEST_RUNTIME_STACK_LIMIT));
    assert(stronghold_guest_read32(
        &memory, guest_cpu.fs_base + STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_BASE_OFFSET,
        &tib_stack_base));
    assert(stronghold_guest_read32(
        &memory, guest_cpu.fs_base + STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_LIMIT_OFFSET,
        &tib_stack_limit));
    assert(tib_stack_base == TEST_RUNTIME_STACK_BASE && tib_stack_limit == TEST_RUNTIME_STACK_LIMIT);
    assert(runtime.tib_stack_bounds_initialized);
    assert(runtime.tib_stack_base == tib_stack_base);
    assert(runtime.tib_stack_limit == tib_stack_limit);
    assert(stronghold_win32_hle_runtime_set_stack_bounds(
        &runtime, TEST_RUNTIME_STACK_BASE, TEST_RUNTIME_STACK_LIMIT));
    assert(!stronghold_win32_hle_runtime_set_stack_bounds(
        &runtime, 0x01200000u, 0x01100000u));
    assert(!stronghold_win32_hle_runtime_set_stack_bounds(
        &runtime, TEST_RUNTIME_STACK_BASE, TEST_RUNTIME_STACK_BASE));
    uint32_t fs_chain_value = 0u;
    assert(stronghold_x86_fs_write32(&guest_cpu, 0x00u, 0x00402000u));
    assert(stronghold_x86_fs_read32(&guest_cpu, 0x00u, &fs_chain_value));
    assert(fs_chain_value == 0x00402000u);
    assert(stronghold_x86_fs_write32(
        &guest_cpu, 0x00u,
        STRONGHOLD_WIN32_HLE_RUNTIME_TIB_EXCEPTION_CHAIN_END));

    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x100u;
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp, 0x0040F000u));
    assert(stronghold_guest_write32(&memory, guest_cpu.esp + 4u, 0u));
    guest_cpu.eip = get_module_handle_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(guest_cpu.eax == TEST_PE_BASE);
    assert(guest_cpu.eip == 0x0040F000u);
    assert(guest_cpu.esp == TEST_RUNTIME_STACK_BASE - 0x0F8u);

    static const char module_path[] = "C:\\Games\\Stronghold.exe";
    const uint32_t module_path_va = TEST_PE_BASE + 0x2200u;
    for (size_t i = 0u; i < sizeof(module_path); ++i)
        assert(stronghold_guest_write8(
            &memory, module_path_va + (uint32_t)i,
            (uint8_t)module_path[i]));
    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x0F0u;
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp, 0x0040F010u));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 4u, module_path_va));
    guest_cpu.eip = get_module_handle_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(guest_cpu.eax == TEST_PE_BASE);
    assert(guest_cpu.eip == 0x0040F010u);

    static const char gdi_module_name[] = "GDI32.dll";
    const uint32_t gdi_module_name_va = TEST_PE_BASE + 0x2280u;
    for (size_t i = 0u; i < sizeof(gdi_module_name); ++i)
        assert(stronghold_guest_write8(
            &memory, gdi_module_name_va + (uint32_t)i,
            (uint8_t)gdi_module_name[i]));

    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x0E8u;
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp, 0x0040F018u));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 4u, gdi_module_name_va));
    guest_cpu.eip = get_module_handle_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(guest_cpu.eax == STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
           4u * STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE);
    assert(guest_cpu.eip == 0x0040F018u);
    assert(guest_cpu.esp == TEST_RUNTIME_STACK_BASE - 0x0E0u);

    /* LoadLibraryA and FreeLibrary must share the same GDI32 module handle
     * that GetModuleHandleA and GetModuleFileNameA expose. */
    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x0D8u;
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp, 0x0040F028u));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 4u, gdi_module_name_va));
    guest_cpu.eip = load_library_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(guest_cpu.eax == STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
           4u * STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE);
    assert(runtime.context.builtin_module_refcounts[4] == 2u);
    assert(guest_cpu.eip == 0x0040F028u);
    assert(guest_cpu.esp == TEST_RUNTIME_STACK_BASE - 0x0D0u);

    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x0C8u;
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp, 0x0040F038u));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 4u,
        STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
            4u * STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE));
    guest_cpu.eip = free_library_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(guest_cpu.eax == 1u);
    assert(runtime.context.builtin_module_refcounts[4] == 1u);
    assert(guest_cpu.eip == 0x0040F038u);
    assert(guest_cpu.esp == TEST_RUNTIME_STACK_BASE - 0x0C0u);

    const uint32_t gdi_module_path_va = TEST_PE_BASE + 0x2300u;
    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x0B8u;
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp, 0x0040F048u));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 4u,
        STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
            4u * STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 8u, gdi_module_path_va));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 12u, 128u));
    guest_cpu.eip = get_module_file_name_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    static const char expected_gdi_module_path[] =
        "C:\\Windows\\System32\\gdi32.dll";
    assert(guest_cpu.eax == sizeof(expected_gdi_module_path) - 1u);
    assert(guest_cpu.eip == 0x0040F048u);
    assert(guest_cpu.esp == TEST_RUNTIME_STACK_BASE - 0x0A8u);
    char actual_gdi_module_path[128] = { 0 };
    for (size_t i = 0u; i < sizeof(actual_gdi_module_path); ++i) {
        uint8_t value = 0u;
        assert(stronghold_guest_read8(
            &memory, gdi_module_path_va + (uint32_t)i, &value));
        actual_gdi_module_path[i] = (char)value;
        if (value == 0u)
            break;
    }
    assert(strcmp(actual_gdi_module_path, expected_gdi_module_path) == 0);

    /* The original resolver can consume a real guest HMODULE and resolve a
     * name to a dispatch-backed VA inside the synthetic GDI32 PE image. */
    StrongholdPe32Import get_proc_address = { 0 };
    (void)strcpy(get_proc_address.module, "KERNEL32.dll");
    (void)strcpy(get_proc_address.name, "GetProcAddress");
    uint32_t get_proc_address_va = 0u;
    assert(stronghold_win32_import_resolve(
        &runtime.imports, &get_proc_address, &get_proc_address_va));
    static const char get_device_caps_name[] = "GetDeviceCaps";
    const uint32_t get_device_caps_name_va = TEST_PE_BASE + 0x2380u;
    assert(stronghold_guest_write_bytes(
        &memory, get_device_caps_name_va, get_device_caps_name,
        sizeof(get_device_caps_name)));
    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x0A0u;
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp, 0x0040F058u));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 4u,
        STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
            4u * STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 8u, get_device_caps_name_va));
    guest_cpu.eip = get_proc_address_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(guest_cpu.exception_code == 0u);
    const uint32_t get_device_caps_va = guest_cpu.eax;
    assert(get_device_caps_va >=
        STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
        4u * STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE +
        STRONGHOLD_WIN32_HLE_SYNTHETIC_STUB_RVA);
    assert(get_device_caps_va <
        STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
        5u * STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE);
    bool get_device_caps_is_bound = false;
    for (size_t i = 0u; i < runtime.dispatch.count; ++i) {
        if (runtime.dispatch.entries[i].guest_va == get_device_caps_va) {
            get_device_caps_is_bound = true;
            break;
        }
    }
    assert(get_device_caps_is_bound);


    /* The early ntdll.dll!LdrUnloadDll probe resolves from a guest-readable
     * PE export table and executes with the NTSTATUS/stdcall ABI. */
    static const char ntdll_name[] = "ntdll.dll";
    static const char ldr_unload_name[] = "LdrUnloadDll";
    const uint32_t ntdll_name_va = TEST_PE_BASE + 0x23C0u;
    const uint32_t ldr_unload_name_va = TEST_PE_BASE + 0x2400u;
    assert(stronghold_guest_write_bytes(
        &memory, ntdll_name_va, ntdll_name, sizeof(ntdll_name)));
    assert(stronghold_guest_write_bytes(
        &memory, ldr_unload_name_va, ldr_unload_name, sizeof(ldr_unload_name)));
    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x090u;
    assert(stronghold_guest_write32(&memory, guest_cpu.esp, 0x0040F060u));
    assert(stronghold_guest_write32(&memory, guest_cpu.esp + 4u, ntdll_name_va));
    guest_cpu.eip = get_module_handle_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    const uint32_t ntdll_base = STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
        5u * STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE;
    assert(guest_cpu.eax == ntdll_base);

    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x088u;
    assert(stronghold_guest_write32(&memory, guest_cpu.esp, 0x0040F068u));
    assert(stronghold_guest_write32(&memory, guest_cpu.esp + 4u, ntdll_base));
    assert(stronghold_guest_write32(&memory, guest_cpu.esp + 8u, ldr_unload_name_va));
    guest_cpu.eip = get_proc_address_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    const uint32_t ldr_unload_va = guest_cpu.eax;
    assert(ldr_unload_va >= ntdll_base + STRONGHOLD_WIN32_HLE_SYNTHETIC_STUB_RVA);
    assert(ldr_unload_va < ntdll_base + STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE);

    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x080u;
    assert(stronghold_guest_write32(&memory, guest_cpu.esp, 0x0040F070u));
    assert(stronghold_guest_write32(&memory, guest_cpu.esp + 4u, ntdll_base));
    guest_cpu.eip = ldr_unload_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(guest_cpu.eax == 0u); /* STATUS_SUCCESS */
    assert(guest_cpu.eip == 0x0040F070u);
    assert(guest_cpu.esp == TEST_RUNTIME_STACK_BASE - 0x078u);
    assert(runtime.context.builtin_module_refcounts[5] == 1u);

    static const char unknown_module[] = "other.dll";
    const uint32_t unknown_module_va = TEST_PE_BASE + 0x2240u;
    for (size_t i = 0u; i < sizeof(unknown_module); ++i)
        assert(stronghold_guest_write8(
            &memory, unknown_module_va + (uint32_t)i,
            (uint8_t)unknown_module[i]));
    guest_cpu.esp = TEST_RUNTIME_STACK_BASE - 0x0E0u;
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp, 0x0040F020u));
    assert(stronghold_guest_write32(
        &memory, guest_cpu.esp + 4u, unknown_module_va));
    guest_cpu.eip = get_module_handle_va;
    assert(stronghold_recomp_step(&runtime.dispatch, &guest_cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(guest_cpu.eax == 0u);
    assert(runtime.context.tls_threads[0].last_error == 126u);

    free(arena);
    free(file);
}


static void test_delay_import_stub_write(
    StrongholdGuestMemory *memory,uint32_t stub,uint32_t wrapper,
    uint32_t handle_slot,uint32_t slot,uint32_t procedure_va,uint32_t module_va)
{
    uint8_t code[37]={0};
    code[0]=0x68u;put_u32(code+1u,wrapper);
    code[5]=0xFFu;code[6]=0x35u;put_u32(code+7u,handle_slot);
    code[11]=0x68u;put_u32(code+12u,slot);
    code[16]=0x68u;put_u32(code+17u,procedure_va);
    code[21]=0x68u;put_u32(code+22u,module_va);
    code[26]=0xE8u;
    put_u32(code+27u,(uint32_t)(int32_t)(0x0053163Du-(stub+31u)));
    code[31]=0xFFu;code[32]=0x25u;put_u32(code+33u,slot);
    assert(stronghold_guest_write_bytes(memory,stub,code,sizeof(code)));
}
static void test_stronghold_delay_import_patch(void)
{
    enum{ARENA_BYTES=0x04000000u};
    uint8_t *arena=(uint8_t *)calloc(ARENA_BYTES,1u);assert(arena!=NULL);
    StrongholdGuestMemory memory;StrongholdWin32HleRuntime runtime;
    StrongholdPe32Image image={0};
    assert(stronghold_guest_memory_init(&memory,arena,0u,ARENA_BYTES));
    assert(stronghold_win32_hle_runtime_init(
        &runtime,&memory,STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE)==STRONGHOLD_WIN32_HLE_RUNTIME_OK);
    static const char kernel32[]="kernel32.dll",user32[]="user32.dll";
    static const char multi_byte[]="MultiByteToWideChar",set_window[]="SetWindowLongA";
    assert(stronghold_guest_write_bytes(&memory,0x0055C058u,kernel32,sizeof(kernel32)));
    assert(stronghold_guest_write_bytes(&memory,0x0055C07Cu,multi_byte,sizeof(multi_byte)));
    assert(stronghold_guest_write_bytes(&memory,0x0055C090u,user32,sizeof(user32)));
    assert(stronghold_guest_write_bytes(&memory,0x0055C09Cu,set_window,sizeof(set_window)));
    assert(stronghold_guest_write32(&memory,0x0063FE08u,0x00531201u));
    assert(stronghold_guest_write32(&memory,0x0063FE14u,0x00531226u));
    test_delay_import_stub_write(&memory,0x00531201u,0x00531863u,0x016420B8u,
        0x0063FE08u,0x0055C07Cu,0x0055C058u);
    test_delay_import_stub_write(&memory,0x00531226u,0x005318D0u,0x016420B4u,
        0x0063FE14u,0x0055C09Cu,0x0055C090u);
    image.machine=STRONGHOLD_PE32_MACHINE_I386;
    image.image_base=0x00400000u;
    image.size_of_image=STRONGHOLD_HD_SIZE_OF_IMAGE;
    image.entry_point_va=0x005394D4u;
    StrongholdPe32Import symbol={0};
    uint32_t multi_byte_stub=0u,set_window_stub=0u,actual=0u;
    (void)strcpy(symbol.module,"KERNEL32.dll");
    (void)strcpy(symbol.name,"MultiByteToWideChar");
    assert(stronghold_win32_import_resolve(&runtime.imports,&symbol,&multi_byte_stub));
    (void)strcpy(symbol.module,"USER32.dll");
    (void)strcpy(symbol.name,"SetWindowLongA");
    assert(stronghold_win32_import_resolve(&runtime.imports,&symbol,&set_window_stub));
    /* Validation is all-or-nothing: a corrupt second slot must not patch the first. */
    assert(stronghold_guest_write32(&memory,0x0063FE14u,0xDEADBEEFu));
    assert(!stronghold_win32_hle_runtime_patch_stronghold_delayed_imports(
        &runtime,&image));
    assert(stronghold_guest_read32(&memory,0x0063FE08u,&actual)&&actual==0x00531201u);
    assert(stronghold_guest_write32(&memory,0x0063FE14u,0x00531226u));
    assert(stronghold_win32_hle_runtime_patch_stronghold_delayed_imports(
        &runtime,&image));
    assert(stronghold_guest_read32(&memory,0x0063FE08u,&actual)&&actual==multi_byte_stub);
    assert(stronghold_guest_read32(&memory,0x0063FE14u,&actual)&&actual==set_window_stub);
    assert(stronghold_win32_hle_runtime_patch_stronghold_delayed_imports(
        &runtime,&image));
    free(arena);
}

int main(void)
{
    /* NT_TIB needs one guest page; keep a low guard page before it. */
    uint8_t arena[0x4000u] = { 0u };
    StrongholdGuestMemory memory;
    StrongholdWin32HleRuntime runtime;
    StrongholdPe32Image empty_image = { 0 };
    StrongholdX86CpuState cpu;
    StrongholdPe32Import imports[2];
    StrongholdPe32Import missing[2];
    size_t missing_count = 0u;
    size_t unresolved = SIZE_MAX;
    const uint32_t base = STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE;
    const uint32_t stride = STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE;

    assert(stronghold_guest_memory_init(&memory, arena, 0x1000u,
                                        sizeof(arena)));
    assert(stronghold_win32_hle_runtime_init(
        &runtime, &memory, base, stride) == STRONGHOLD_WIN32_HLE_RUNTIME_OK);
    assert(runtime.imports.count == STRONGHOLD_WIN32_HLE_RUNTIME_EXPORTS);
    assert(runtime.imports.capacity ==
           STRONGHOLD_WIN32_HLE_RUNTIME_MAX_IMPORT_BINDINGS);
    assert(runtime.dispatch.count == STRONGHOLD_WIN32_HLE_RUNTIME_EXPORTS);
    assert(runtime.dispatch.capacity ==
           STRONGHOLD_WIN32_HLE_RUNTIME_MAX_DISPATCH_ENTRIES);

    empty_image.image_base = 0x1000u;
    assert(stronghold_win32_hle_runtime_bind_image(
        &runtime, &empty_image, &unresolved) == STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved == SIZE_MAX);

    memset(imports, 0, sizeof(imports));
    (void)strcpy(imports[0].module, "KERNEL32.dll");
    (void)strcpy(imports[0].name, "GetLastError");
    imports[0].iat_guest_va = 0x1020u;
    (void)strcpy(imports[1].module, "KERNEL32.dll");
    (void)strcpy(imports[1].name, "CreateProcessA");
    imports[1].iat_guest_va = 0x1024u;
    assert(stronghold_guest_write32(&memory, 0x1020u, 0xAAAAAAAAu));
    assert(stronghold_guest_write32(&memory, 0x1024u, 0xBBBBBBBBu));

    /* Unsupported import fails closed; first IAT slot is not partially bound. */
    assert(stronghold_win32_hle_runtime_bind_imports(
        &runtime, imports, 2u, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_UNRESOLVED);
    assert(unresolved == 1u);
    {
        uint32_t value = 0u;
        assert(stronghold_guest_read32(&memory, 0x1020u, &value));
        assert(value == 0xAAAAAAAAu);
        assert(stronghold_guest_read32(&memory, 0x1024u, &value));
        assert(value == 0xBBBBBBBBu);
    }

    /* USER32 CreateWindowExA is implemented; only ordinal 77 remains missing. */
    memset(imports, 0, sizeof(imports));
    (void)strcpy(imports[0].module, "USER32.dll");
    (void)strcpy(imports[0].name, "CreateWindowExA");
    (void)strcpy(imports[1].module, "KERNEL32.dll");
    imports[1].by_ordinal = true;
    imports[1].ordinal = 77u;
    assert(stronghold_win32_audit_pe_imports(
        imports, 2u, &runtime.imports, missing, 2u, &missing_count) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(missing_count == 1u);
    assert(missing[0].by_ordinal && missing[0].ordinal == 77u);

    memset(imports, 0, sizeof(imports));
    (void)strcpy(imports[0].module, "KERNEL32.dll");
    (void)strcpy(imports[0].name, "GetLastError");
    imports[0].iat_guest_va = 0x1020u;
    assert(stronghold_win32_hle_runtime_bind_imports(
        &runtime, imports, 1u, &unresolved) == STRONGHOLD_WIN32_IMPORT_OK);
    {
        uint32_t value = 0u;
        assert(stronghold_guest_read32(&memory, 0x1020u, &value));
        assert(value == base);
    }

    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_win32_hle_runtime_attach_cpu(&runtime, &cpu));
    assert(runtime.context.clock_read != NULL);
    assert(runtime.context.invoke_guest_timer ==
           stronghold_clock_hle_guest_dispatch_timer);
    assert(runtime.context.timer_user == &runtime.timer_dispatcher);
    size_t callbacks_dispatched = 99u;
    assert(stronghold_win32_hle_runtime_pump_timers(
        &runtime, &callbacks_dispatched));
    assert(callbacks_dispatched == 0u);

    /* The same dispatch table has headroom for recovered game functions and
     * executes WinMM guest callbacks on a private CPU snapshot. */
    const uint32_t timer_callback_va = 0x00407000u;
    assert(stronghold_win32_hle_runtime_register_guest_function(
        &runtime, timer_callback_va,
        test_guest_timer_callback) == STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_win32_hle_runtime_register_guest_function(
        &runtime, timer_callback_va,
        test_guest_timer_callback) == STRONGHOLD_RECOMP_DISPATCH_DUPLICATE);
    timer_callback_calls = 0u;
    runtime.context.timers[0] = (StrongholdWin32HleTimer){
        .id = 1u,
        .callback_va = timer_callback_va,
        .user = 0xAABBCCDDu,
        .delay_ms = 50u,
        .next_due_us = 0u,
        .active = true
    };
    cpu.esp = 0x1080u;
    assert(stronghold_win32_hle_runtime_pump_timers(
        &runtime, &callbacks_dispatched));
    assert(callbacks_dispatched == 1u);
    assert(timer_callback_calls == 1u);
    assert(cpu.esp == 0x1080u);
    assert(cpu.exception_code == 0u);
    runtime.context.last_error = 0x12345678u;
    cpu.esp = 0x1008u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00401234u));
    cpu.eip = base;
    assert(stronghold_recomp_step(&runtime.dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 0x12345678u);
    assert(cpu.eip == 0x00401234u);
    assert(cpu.esp == 0x100Cu);
    assert(cpu.exception_code == 0u);

    /* The composed runtime now dispatches the platform-backed clock API. */
    cpu.esp = 0x1008u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00405678u));
    cpu.eip = base + STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS * stride;
    assert(stronghold_recomp_step(&runtime.dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax != 0u);
    assert(cpu.eip == 0x00405678u);
    assert(cpu.esp == 0x100Cu);
    assert(cpu.exception_code == 0u);

    test_runtime_pe_load_and_import_audit();
    test_stronghold_delay_import_patch();
    test_process_heap_command_line();
    test_get_startup_info_a();

    puts("win32_hle_runtime: PASS");
    return 0;
}
