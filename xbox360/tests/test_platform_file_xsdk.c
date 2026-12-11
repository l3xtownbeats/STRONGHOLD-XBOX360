#include "platform_file.h"
#include "win32_hle.h"
#include "guest_memory.h"
#include "recomp_cpu.h"
#include "recomp_dispatch.h"
#include "win32_hle_registry.h"
#include "win32_imports.h"
#include "xsdk/kernel.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <stddef.h>

_Static_assert(sizeof(HANDLE) == 4u, "Xenon HANDLE must be 32-bit");
_Static_assert(sizeof(IO_STATUS_BLOCK) == 8u, "Xenon IO_STATUS_BLOCK ABI size");
_Static_assert(offsetof(IO_STATUS_BLOCK, status) == 0u, "IO_STATUS_BLOCK.Status offset");
_Static_assert(offsetof(IO_STATUS_BLOCK, information) == 4u, "IO_STATUS_BLOCK.Information offset");
_Static_assert(sizeof(FILE_NETWORK_OPEN_INFORMATION) == 56u, "FILE_NETWORK_OPEN_INFORMATION ABI size");
_Static_assert(offsetof(FILE_NETWORK_OPEN_INFORMATION, attributes) == 48u, "FILE_NETWORK_OPEN_INFORMATION.Attributes offset");
_Static_assert(offsetof(FILE_NETWORK_OPEN_INFORMATION, pad) == 52u, "FILE_NETWORK_OPEN_INFORMATION.Padding offset");
_Static_assert(sizeof(FILE_END_OF_FILE_INFORMATION) == 8u, "FILE_END_OF_FILE_INFORMATION ABI size");
_Static_assert(offsetof(FILE_DIRECTORY_INFORMATION, file_name) == 64u, "FILE_DIRECTORY_INFORMATION.FileName offset");

enum {
    FAKE_HANDLE = 0x100u,
    FAKE_DIRECTORY_HANDLE = 0x101u,
    FAKE_CREATED_DIRECTORY_HANDLE = 0x102u,
    FAKE_FILE_CAPACITY = 64u,
    EXPECTED_FILE_SIZE = 12u
};

typedef struct {
    char path[512];
    uint8_t bytes[FAKE_FILE_CAPACITY];
    size_t size;
    uint32_t create_calls;
    uint32_t read_calls;
    uint32_t write_calls;
    uint32_t set_size_calls;
    uint32_t flush_calls;
    uint32_t close_calls;
    uint32_t last_disposition;
    uint32_t last_options;
    uint32_t last_share;
    uint32_t last_access;
    uint32_t last_attributes;
    char created_directory_path[512];
    bool exists;
    bool open_active;
    bool directory_active;
    bool fail_directory_close;
    bool directory_query_started;
    bool malformed_directory_record;
    bool created_directory_exists;
    bool created_directory_active;
    bool fail_create;
} FakeKernelFile;

static FakeKernelFile fake_file = {
    .bytes = { 'S','T','R','O','N','G','H','O','L','D',0x00,0x01 },
    .size = EXPECTED_FILE_SIZE,
    .exists = true
};

static bool valid_handle(HANDLE handle)
{
    return handle == (HANDLE)FAKE_HANDLE && fake_file.open_active;
}


static uint32_t fake_delay_calls;
static int64_t fake_delay_interval;

NTSTATUS KeDelayExecutionThread(
    uint32_t wait_mode, uint32_t alertable, const int64_t *interval)
{
    ++fake_delay_calls;
    if (wait_mode != 0u || alertable != 0u || interval == NULL)
        return (NTSTATUS)0xC000000Du;
    fake_delay_interval = *interval;
    return STATUS_SUCCESS;
}

NTSTATUS NtCreateFile(
    HANDLE *file_handle, uint32_t desired_access,
    const OBJECT_ATTRIBUTES *object_attributes, IO_STATUS_BLOCK *io_status,
    const uint64_t *allocation_size, uint32_t file_attributes,
    uint32_t share_access, uint32_t create_disposition, uint32_t create_options)
{
    (void)allocation_size;
    ++fake_file.create_calls;
    fake_file.last_attributes = file_attributes;
    fake_file.last_access = desired_access;
    fake_file.last_share = share_access;
    fake_file.last_disposition = create_disposition;
    fake_file.last_options = create_options;
    if (file_handle == NULL || object_attributes == NULL ||
        object_attributes->name == NULL ||
        object_attributes->name->pointer == NULL)
        return (NTSTATUS)0xC000000Du;
    (void)snprintf(fake_file.path, sizeof(fake_file.path), "%s",
                   object_attributes->name->pointer);
    if (io_status != NULL)
        io_status->information = 0u;
    *file_handle = 0u;
    if (fake_file.fail_create)
        return (NTSTATUS)0xC0000034u;
    if (strcmp(fake_file.path, "game:\\data\\maps") == 0 ||
        strcmp(fake_file.path, "game:\\data\\gm") == 0) {
        fake_file.directory_active = true;
        fake_file.directory_query_started = false;
        *file_handle = (HANDLE)FAKE_DIRECTORY_HANDLE;
        return STATUS_SUCCESS;
    }
    if (create_disposition == FILE_CREATE &&
        (create_options & FILE_DIRECTORY_FILE) != 0u &&
        file_attributes == 0x10u) {
        if (strcmp(fake_file.path, "game:\\data\\saves") != 0 &&
            strcmp(fake_file.path, "game:\\data\\guest-created") != 0)
            return (NTSTATUS)0xC0000034u;
        if (fake_file.created_directory_exists &&
            strcmp(fake_file.created_directory_path, fake_file.path) == 0)
            return (NTSTATUS)0xC0000035u; /* STATUS_OBJECT_NAME_COLLISION */
        (void)strcpy(fake_file.created_directory_path, fake_file.path);
        fake_file.created_directory_exists = true;
        fake_file.created_directory_active = true;
        *file_handle = (HANDLE)FAKE_CREATED_DIRECTORY_HANDLE;
        return STATUS_SUCCESS;
    }
    if (strcmp(fake_file.path, "game:\\data\\sample.dat") != 0)
        return (NTSTATUS)0xC0000034u;
    if (create_disposition == FILE_CREATE && fake_file.exists)
        return (NTSTATUS)0xC0000035u;
    if (create_disposition == FILE_OVERWRITE ||
        create_disposition == FILE_OVERWRITE_IF)
        fake_file.size = 0u;
    *file_handle = (HANDLE)FAKE_HANDLE;
    fake_file.open_active = true;
    return STATUS_SUCCESS;
}

NTSTATUS NtQueryInformationFile(
    HANDLE handle, IO_STATUS_BLOCK *io_status, void *information,
    uint32_t length, FILE_INFORMATION_CLASS information_class)
{
    if (!valid_handle(handle) || information == NULL ||
        length < sizeof(FILE_NETWORK_OPEN_INFORMATION) ||
        information_class != FILE_NETWORK_OPEN_INFORMATION_CLASS)
        return (NTSTATUS)0xC000000Du;
    FILE_NETWORK_OPEN_INFORMATION *const info =
        (FILE_NETWORK_OPEN_INFORMATION *)information;
    memset(info, 0, sizeof(*info));
    info->end_of_file = (uint64_t)fake_file.size;
    if (io_status != NULL)
        io_status->information = sizeof(*info);
    return STATUS_SUCCESS;
}

NTSTATUS NtReadFile(
    HANDLE handle, HANDLE event, void *apc_routine, void *apc_context,
    IO_STATUS_BLOCK *io_status, void *buffer, uint32_t length,
    const uint64_t *byte_offset)
{
    (void)event; (void)apc_routine; (void)apc_context;
    ++fake_file.read_calls;
    if (!valid_handle(handle))
        return (NTSTATUS)0xC0000008u;
    if (io_status == NULL || buffer == NULL ||
        byte_offset == NULL || *byte_offset > INT64_MAX)
        return (NTSTATUS)0xC000000Du;
    const uint64_t offset = *byte_offset;
    if (offset >= fake_file.size) {
        io_status->information = 0u;
        return (NTSTATUS)0xC0000011u;
    }
    size_t available = fake_file.size - (size_t)offset;
    size_t amount = length < available ? length : available;
    memcpy(buffer, fake_file.bytes + (size_t)offset, amount);
    io_status->information = amount;
    return STATUS_SUCCESS;
}

NTSTATUS NtWriteFile(
    HANDLE handle, HANDLE event, void *apc_routine, void *apc_context,
    IO_STATUS_BLOCK *io_status, const void *buffer, uint32_t length,
    const uint64_t *byte_offset)
{
    (void)event; (void)apc_routine; (void)apc_context;
    ++fake_file.write_calls;
    if (!valid_handle(handle))
        return (NTSTATUS)0xC0000008u;
    if (io_status == NULL || (buffer == NULL && length != 0u) ||
        byte_offset == NULL || *byte_offset > INT64_MAX)
        return (NTSTATUS)0xC000000Du;
    const uint64_t offset = *byte_offset;
    if (offset > FAKE_FILE_CAPACITY ||
        length > FAKE_FILE_CAPACITY - (size_t)offset)
        return (NTSTATUS)0xC000007Fu;
    if (length != 0u)
        memcpy(fake_file.bytes + (size_t)offset, buffer, length);
    if ((size_t)offset + length > fake_file.size)
        fake_file.size = (size_t)offset + length;
    io_status->information = length;
    return STATUS_SUCCESS;
}

NTSTATUS NtSetInformationFile(
    HANDLE handle, IO_STATUS_BLOCK *io_status, const void *information,
    uint32_t length, FILE_INFORMATION_CLASS information_class)
{
    ++fake_file.set_size_calls;
    if (!valid_handle(handle) || information == NULL ||
        length != sizeof(FILE_END_OF_FILE_INFORMATION) ||
        information_class != FILE_END_OF_FILE_INFORMATION_CLASS)
        return (NTSTATUS)0xC000000Du;
    const FILE_END_OF_FILE_INFORMATION *const info =
        (const FILE_END_OF_FILE_INFORMATION *)information;
    if (info->end_of_file > FAKE_FILE_CAPACITY)
        return (NTSTATUS)0xC000007Fu;
    fake_file.size = (size_t)info->end_of_file;
    if (io_status != NULL)
        io_status->information = 0u;
    return STATUS_SUCCESS;
}

NTSTATUS NtFlushBuffersFile(HANDLE handle, IO_STATUS_BLOCK *io_status)
{
    ++fake_file.flush_calls;
    if (io_status != NULL)
        io_status->information = 0u;
    return valid_handle(handle) ? STATUS_SUCCESS : (NTSTATUS)0xC0000008u;
}

static void fake_write_utf16_name(char *destination, const char *ascii)
{
    const size_t length = strlen(ascii);
    for (size_t i = 0u; i < length; ++i) {
        destination[i * 2u] = ascii[i];
        destination[i * 2u + 1u] = 0;
    }
}

NTSTATUS NtQueryDirectoryFile(
    HANDLE handle, HANDLE event, void *apc_routine, void *apc_context,
    IO_STATUS_BLOCK *io_status, void *buffer, uint32_t length,
    const ANSI_STRING *file_name, uint32_t restart_scan)
{
    (void)event; (void)apc_routine; (void)apc_context;
    if (handle != (HANDLE)FAKE_DIRECTORY_HANDLE ||
        !fake_file.directory_active)
        return (NTSTATUS)0xC0000008u;
    if (io_status == NULL || buffer == NULL ||
        length < offsetof(FILE_DIRECTORY_INFORMATION, file_name) + 8u)
        return (NTSTATUS)0xC000000Du;

    if (restart_scan != 0u) {
        const bool maps = strcmp(fake_file.path, "game:\\data\\maps") == 0;
        const char *const expected_pattern = maps ? "*.map" : "*.gm1";
        /* FindFirstFileA now requests the unfiltered physical directory stream
         * and applies its guest wildcard after reverse alias lookup. Direct
         * MAP/GM1 visitors may still pass the native "*.map"/"*.gm1" filter. */
        if (file_name != NULL &&
            (file_name->pointer == NULL ||
             strcmp(file_name->pointer, expected_pattern) != 0))
            return (NTSTATUS)0xC000000Du;
        fake_file.directory_query_started = true;
    } else if (!fake_file.directory_query_started || file_name != NULL) {
        return (NTSTATUS)0xC000000Du;
    } else {
        io_status->information = 0u;
        return (NTSTATUS)0x80000006u; /* STATUS_NO_MORE_FILES */
    }

    const bool maps = strcmp(fake_file.path, "game:\\data\\maps") == 0;
    const char *const first_name = maps ? "alpha.map" : "terrain.gm1";
    const char *const second_name = maps ? "beta.map" : "ignore.txt";
    const size_t header_bytes = offsetof(FILE_DIRECTORY_INFORMATION, file_name);
    const size_t first_name_bytes = strlen(first_name) * 2u;
    const size_t second_name_bytes = strlen(second_name) * 2u;
    const size_t first_entry_bytes =
        (header_bytes + first_name_bytes + 3u) & ~(size_t)3u;
    const size_t total_bytes =
        first_entry_bytes + header_bytes + second_name_bytes;
    if (total_bytes > length)
        return (NTSTATUS)0xC000000Du;

    memset(buffer, 0, length);
    FILE_DIRECTORY_INFORMATION *const first =
        (FILE_DIRECTORY_INFORMATION *)buffer;
    first->next_entry_offset = fake_file.malformed_directory_record
        ? 4u : (uint32_t)first_entry_bytes;
    first->attributes = 0x20u;
    first->end_of_file = 12u;
    first->file_name_length = (uint32_t)first_name_bytes;
    fake_write_utf16_name(first->file_name, first_name);

    FILE_DIRECTORY_INFORMATION *const second =
        (FILE_DIRECTORY_INFORMATION *)((uint8_t *)buffer + first_entry_bytes);
    second->next_entry_offset = 0u;
    second->attributes = 0x20u;
    second->end_of_file = 24u;
    second->file_name_length = (uint32_t)second_name_bytes;
    fake_write_utf16_name(second->file_name, second_name);
    io_status->information = total_bytes;
    return STATUS_SUCCESS;
}
NTSTATUS NtClose(HANDLE handle)
{
    ++fake_file.close_calls;
    if (handle == (HANDLE)FAKE_DIRECTORY_HANDLE &&
        fake_file.directory_active) {
        if (fake_file.fail_directory_close)
            return (NTSTATUS)0xC0000001u; /* STATUS_UNSUCCESSFUL */
        fake_file.directory_active = false;
        return STATUS_SUCCESS;
    }
    if (handle == (HANDLE)FAKE_CREATED_DIRECTORY_HANDLE &&
        fake_file.created_directory_active) {
        fake_file.created_directory_active = false;
        return STATUS_SUCCESS;
    }
    if (!valid_handle(handle))
        return (NTSTATUS)0xC0000008u;
    fake_file.open_active = false;
    return STATUS_SUCCESS;
}

static void guest_write32(StrongholdGuestMemory *memory,
                           uint32_t address, uint32_t value)
{
    assert(stronghold_guest_write32(memory, address, value));
}

static uint32_t resolve_guest_import(
    StrongholdWin32ImportTable *imports, const char *name)
{
    StrongholdPe32Import probe = {0};
    uint32_t address = 0u;
    (void)strcpy(probe.module, "KERNEL32.dll");
    (void)strcpy(probe.name, name);
    assert(stronghold_win32_import_resolve(imports, &probe, &address));
    return address;
}

static void invoke_guest_import(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    const StrongholdRecompDispatch *dispatch,
    uint32_t import_va,
    uint32_t argument_count,
    const uint32_t *arguments)
{
    enum { STACK_VA = 0x00401000u, RETURN_VA = 0x00402000u };
    cpu->gpr[STRONGHOLD_X86_ESP] = STACK_VA;
    cpu->exception_code = 0u;
    guest_write32(memory, STACK_VA, RETURN_VA);
    for (uint32_t i = 0u; i < argument_count; ++i)
        guest_write32(memory, STACK_VA + 4u + i * 4u, arguments[i]);
    cpu->eip = import_va;
    assert(stronghold_recomp_step(dispatch, cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == RETURN_VA);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] ==
           STACK_VA + 4u + argument_count * 4u);
}

typedef struct {
    char path[512];
    uint32_t calls;
} DirectoryVisitFixture;

static bool capture_directory_path(const char *path, void *user)
{
    DirectoryVisitFixture *const fixture = (DirectoryVisitFixture *)user;
    ++fixture->calls;
    (void)snprintf(fixture->path, sizeof(fixture->path), "%s", path);
    return true;
}

int main(void)
{
    StrongholdWin32HleContext hle_context = {0};
    assert(!stronghold_platform_bind_win32_hle_file_ops(NULL));
    assert(stronghold_platform_bind_win32_hle_file_ops(&hle_context));
    assert(hle_context.open_file == stronghold_platform_win32_file_open);
    assert(hle_context.read_file == stronghold_platform_win32_file_read);
    assert(hle_context.write_file == stronghold_platform_win32_file_write);
    assert(hle_context.set_file_size == stronghold_platform_win32_file_set_size);
    assert(hle_context.flush_file == stronghold_platform_win32_file_flush);
    assert(hle_context.close_file == stronghold_platform_win32_file_close);
    assert(hle_context.file_ops_user == NULL);
    assert(hle_context.delay_ms == stronghold_platform_delay_ms);
    assert(hle_context.delay_user == NULL);
    const uint32_t delay_calls_before = fake_delay_calls;
    assert(hle_context.delay_ms(hle_context.delay_user, 250u));
    assert(fake_delay_calls == delay_calls_before + 1u);
    assert(fake_delay_interval == -INT64_C(2500000));
    assert(hle_context.delay_ms(hle_context.delay_user, 0u));
    assert(fake_delay_interval == 0);
    uint32_t backend_handle = 0u;
    uint64_t file_size = 0u;
    uint32_t last_error = UINT32_MAX;
    size_t bytes_read = 0u;
    size_t bytes_written = 0u;
    uint8_t read_buffer[4] = { 0u };
    static const uint8_t replacement[2] = { 'X', 'Y' };

    assert(hle_context.open_file(
        NULL, "game:/data/sample.dat", 0xC0000000u, 3u, 3u, 0x80u,
        &backend_handle, &file_size, &last_error));
    assert(backend_handle == FAKE_HANDLE);
    assert(file_size == EXPECTED_FILE_SIZE);
    assert(last_error == 0u);
    assert(strcmp(fake_file.path, "game:\\data\\sample.dat") == 0);
    assert(fake_file.last_share == 3u);
    assert(fake_file.last_disposition == FILE_OPEN);
    assert((fake_file.last_options & FILE_SYNCHRONOUS_IO_NONALERT) != 0u);
    assert((fake_file.last_options & FILE_NON_DIRECTORY_FILE) != 0u);

    assert(hle_context.read_file(
        NULL, backend_handle, 0u, read_buffer, 0u,
        &bytes_read, &last_error));
    assert(bytes_read == 0u && last_error == 0u);

    assert(stronghold_platform_win32_file_read(
        NULL, backend_handle, 2u, read_buffer, sizeof(read_buffer),
        &bytes_read, &last_error));
    assert(bytes_read == 4u && memcmp(read_buffer, "RONG", 4u) == 0);
    const uint32_t reads_before_invalid_offset = fake_file.read_calls;
    assert(!stronghold_platform_win32_file_read(
        NULL, backend_handle, UINT64_MAX, read_buffer, sizeof(read_buffer),
        &bytes_read, &last_error));
    assert(bytes_read == 0u && last_error == 87u);
    assert(fake_file.read_calls == reads_before_invalid_offset);

    assert(stronghold_platform_win32_file_read(
        NULL, backend_handle, 999u, read_buffer, sizeof(read_buffer),
        &bytes_read, &last_error));
    assert(bytes_read == 0u && last_error == 0u);

    assert(hle_context.write_file(
        NULL, backend_handle, 10u, replacement, sizeof(replacement),
        &bytes_written, &last_error));
    assert(bytes_written == 2u);
    assert(fake_file.bytes[10] == 'X' && fake_file.bytes[11] == 'Y');
    const uint32_t writes_before_invalid_offset = fake_file.write_calls;
    assert(!stronghold_platform_win32_file_write(
        NULL, backend_handle, UINT64_MAX, replacement, sizeof(replacement),
        &bytes_written, &last_error));
    assert(bytes_written == 0u && last_error == 87u);
    assert(fake_file.write_calls == writes_before_invalid_offset);

    assert(hle_context.set_file_size(
        NULL, backend_handle, 11u, &last_error));
    assert(fake_file.size == 11u && fake_file.set_size_calls == 1u);
    const uint32_t set_size_calls_before_invalid = fake_file.set_size_calls;
    assert(!stronghold_platform_win32_file_set_size(
        NULL, backend_handle, UINT64_MAX, &last_error));
    assert(last_error == 87u);
    assert(fake_file.set_size_calls == set_size_calls_before_invalid);

    assert(hle_context.flush_file(
        NULL, backend_handle, &last_error));
    assert(fake_file.flush_calls == 1u);

    assert(!hle_context.open_file(
        NULL, "other:/outside.dat", 0x80000000u, 1u, 3u, 0u,
        &backend_handle, &file_size, &last_error));
    assert(last_error == 123u);

    assert(!stronghold_platform_win32_file_open(
        NULL, "game:/data/sample.dat", 0x80000000u, 1u, 3u,
        0x40000000u, &backend_handle, &file_size, &last_error));
    assert(last_error == 50u);

    assert(hle_context.close_file(
        NULL, FAKE_HANDLE, &last_error));
    assert(fake_file.close_calls == 1u && last_error == 0u);

    assert(!hle_context.read_file(
        NULL, FAKE_HANDLE, 0u, read_buffer, sizeof(read_buffer),
        &bytes_read, &last_error));
    assert(last_error == 6u);
    assert(!stronghold_platform_win32_file_read(
        NULL, FAKE_HANDLE, 0u, NULL, 0u, &bytes_read, &last_error));
    assert(last_error == 6u);

    /* Full guest import -> Win32 HLE -> Nt* platform backend path. */
    enum {
        GUEST_BASE = 0x00400000u,
        GUEST_SIZE = 0x00004000u,
        GUEST_PATH_VA = 0x00400100u,
        GUEST_CREATE_DIRECTORY_PATH_VA = 0x00400200u,
        GUEST_READ_VA = 0x00400300u,
        GUEST_BYTES_READ_VA = 0x00400400u
    };
    uint8_t guest_arena[GUEST_SIZE] = {0};
    StrongholdGuestMemory guest_memory;
    StrongholdWin32HleContext guest_hle;
    StrongholdWin32ImportBinding import_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdWin32ImportTable import_table;
    StrongholdRecompEntry dispatch_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdRecompDispatch dispatch;
    StrongholdX86CpuState guest_cpu;
    size_t registered = 0u;

    assert(stronghold_guest_memory_init(
        &guest_memory, guest_arena, GUEST_BASE, sizeof(guest_arena)));
    assert(stronghold_win32_hle_context_init(&guest_hle, &guest_memory));
    assert(stronghold_platform_bind_win32_hle_file_ops(&guest_hle));
    assert(stronghold_win32_import_table_init(
        &import_table, import_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    assert(stronghold_recomp_dispatch_init(
        &dispatch, dispatch_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    stronghold_x86_cpu_reset(&guest_cpu);
    assert(stronghold_x86_cpu_bind_runtime(
        &guest_cpu, &guest_memory, &dispatch));
    guest_cpu.host_context = &guest_hle;
    assert(stronghold_win32_hle_register_implemented(
        &import_table, &dispatch,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE, &registered) ==
        STRONGHOLD_WIN32_HLE_REGISTRY_OK);
    assert(registered == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);

    const uint32_t create_va =
        resolve_guest_import(&import_table, "CreateFileA");
    const uint32_t read_va =
        resolve_guest_import(&import_table, "ReadFile");
    const uint32_t close_va =
        resolve_guest_import(&import_table, "CloseHandle");
    const uint32_t create_directory_va =
        resolve_guest_import(&import_table, "CreateDirectoryA");
    static const char guest_path[] = "game:/data/sample.dat";
    assert(stronghold_guest_write_bytes(
        &guest_memory, GUEST_PATH_VA, guest_path, sizeof(guest_path)));

    const uint32_t create_args[7] = {
        GUEST_PATH_VA, 0xC0000000u, 3u, 0u, 3u, 0x80u, 0u
    };
    const uint32_t guest_create_calls_before = fake_file.create_calls;
    invoke_guest_import(
        &guest_cpu, &guest_memory, &dispatch,
        create_va, 7u, create_args);
    const uint32_t guest_handle = guest_cpu.gpr[STRONGHOLD_X86_EAX];
    assert(guest_handle == UINT32_C(0xE1000000));
    assert(guest_hle.file_handles[0].active);
    assert(guest_hle.file_handles[0].backend_handle == FAKE_HANDLE);
    /* One guest CreateFileA must cross the platform adapter exactly once. */
    assert(fake_file.create_calls == guest_create_calls_before + 1u);

    const uint32_t read_args[5] = {
        guest_handle, GUEST_READ_VA, 6u, GUEST_BYTES_READ_VA, 0u
    };
    invoke_guest_import(
        &guest_cpu, &guest_memory, &dispatch,
        read_va, 5u, read_args);
    assert(guest_cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    uint32_t bytes_read_guest = 0u;
    assert(stronghold_guest_read32(
        &guest_memory, GUEST_BYTES_READ_VA, &bytes_read_guest));
    assert(bytes_read_guest == 6u);
    uint8_t guest_readback[6] = {0};
    assert(stronghold_guest_read_bytes(
        &guest_memory, GUEST_READ_VA, guest_readback,
        sizeof(guest_readback)));
    assert(memcmp(guest_readback, "STRONG", 6u) == 0);

    const uint32_t close_args[1] = { guest_handle };
    invoke_guest_import(
        &guest_cpu, &guest_memory, &dispatch,
        close_va, 1u, close_args);
    assert(guest_cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(!guest_hle.file_handles[0].active);
    assert(fake_file.close_calls == 2u);

    /* CreateDirectoryA guest import -> bounded game:/ path -> NtCreateFile
     * FILE_CREATE/FILE_DIRECTORY_FILE -> NtClose. */
    static const char guest_directory[] = "data\\guest-created";
    assert(stronghold_guest_write_bytes(
        &guest_memory, GUEST_CREATE_DIRECTORY_PATH_VA,
        guest_directory, sizeof(guest_directory)));
    const uint32_t directory_args[] = {
        GUEST_CREATE_DIRECTORY_PATH_VA, 0u
    };
    const uint32_t directory_calls_before = fake_file.create_calls;
    const uint32_t directory_closes_before = fake_file.close_calls;
    invoke_guest_import(
        &guest_cpu, &guest_memory, &dispatch,
        create_directory_va, 2u, directory_args);
    assert(guest_cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(guest_hle.tls_threads[0].last_error == 0u);
    assert(fake_file.create_calls == directory_calls_before + 1u);
    assert(strcmp(
        fake_file.created_directory_path, "game:\\data\\guest-created") == 0);
    assert(fake_file.last_disposition == FILE_CREATE);
    assert((fake_file.last_options & FILE_DIRECTORY_FILE) != 0u);
    assert(fake_file.last_attributes == 0x10u);
    assert(!fake_file.created_directory_active);
    assert(fake_file.close_calls == directory_closes_before + 1u);

    /* Recreating the same NT directory must map NAME_COLLISION to
     * ERROR_ALREADY_EXISTS and must not leak the native handle. */
    invoke_guest_import(
        &guest_cpu, &guest_memory, &dispatch,
        create_directory_va, 2u, directory_args);
    assert(guest_cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(guest_hle.tls_threads[0].last_error == 183u);
    assert(!fake_file.created_directory_active);

    /* The platform adapter independently rejects traversal and does not
     * call NtCreateFile for a path outside the mounted game:/ root. */
    const uint32_t nt_create_calls_before_escape = fake_file.create_calls;
    uint32_t directory_last_error = 0u;
    assert(!stronghold_platform_create_directory(
        NULL, "game:/../outside", &directory_last_error));
    assert(directory_last_error == 123u);
    assert(fake_file.create_calls == nt_create_calls_before_escape);

    /* Native NtQueryDirectoryFile search returns both matching MAPs and EOF. */
    StrongholdWin32HleFindData find_data = {0};
    uint32_t find_backend = 0u;
    last_error = UINT32_MAX;
    assert(hle_context.find_first != NULL && hle_context.find_next != NULL &&
           hle_context.find_close != NULL);
    assert(hle_context.find_first(
        NULL, "game:/data/maps/*.map", &find_backend,
        &find_data, &last_error));
    assert(find_backend != 0u);
    assert(strcmp(find_data.file_name, "alpha.map") == 0);
    assert(find_data.file_attributes == 0x20u);
    assert(find_data.file_size == 12u);
    assert(last_error == 0u);
    assert(hle_context.find_next(NULL, find_backend, &find_data, &last_error));
    assert(strcmp(find_data.file_name, "beta.map") == 0);
    assert(find_data.file_size == 24u);
    assert(!hle_context.find_next(NULL, find_backend, &find_data, &last_error));
    assert(last_error == 18u);

    /* FindFirstFileA wildcard filtering is performed after enumeration now.
     * The unfiltered GM1 directory also contains ignore.txt, which must not
     * escape to the guest's "*.gm1" search. */
    assert(hle_context.find_first(
        NULL, "game:/data/gm/*.gm1", &find_backend,
        &find_data, &last_error));
    assert(strcmp(find_data.file_name, "terrain.gm1") == 0);
    assert(!hle_context.find_next(NULL, find_backend, &find_data, &last_error));
    assert(last_error == 18u);
    assert(hle_context.find_close(NULL, find_backend, &last_error));
    assert(last_error == 0u);

    /* Open a fresh native search handle before exercising a transient close
     * failure; the malformed-record path above already closed its own handle. */
    assert(hle_context.find_first(
        NULL, "game:/data/maps/*.map", &find_backend,
        &find_data, &last_error));
    assert(strcmp(find_data.file_name, "alpha.map") == 0);

    /* The XDK backend must preserve the native search state if NtClose fails. */
    fake_file.fail_directory_close = true;
    assert(!hle_context.find_close(NULL, find_backend, &last_error));
    assert(last_error != 0u && fake_file.directory_active);
    fake_file.fail_directory_close = false;
    assert(hle_context.find_close(NULL, find_backend, &last_error));
    assert(last_error == 0u && !fake_file.directory_active);
    assert(!hle_context.find_next(NULL, find_backend, &find_data, &last_error));
    assert(last_error == 6u);

    /* Malformed NextEntryOffset must fail closed instead of looping or
     * returning a partial filename from the next record. */
    fake_file.malformed_directory_record = true;
    assert(!hle_context.find_first(
        NULL, "game:/data/maps/*.map", &find_backend,
        &find_data, &last_error));
    assert(last_error == 31u);
    assert(!fake_file.directory_active);
    fake_file.malformed_directory_record = false;

    const uint32_t opens_before_bad_pattern = fake_file.create_calls;
    assert(!hle_context.find_first(
        NULL, "game:/../outside/*.map", &find_backend,
        &find_data, &last_error));
    assert(last_error == 123u);
    assert(fake_file.create_calls == opens_before_bad_pattern);

    DirectoryVisitFixture map_visit = {0};
    assert(stronghold_platform_visit_maps(
        capture_directory_path, &map_visit));
    assert(map_visit.calls == 1u);
    assert(strcmp(map_visit.path, "game:/data/maps/alpha.map") == 0);

    DirectoryVisitFixture gm1_visit = {0};
    assert(stronghold_platform_visit_gm1(
        capture_directory_path, &gm1_visit));
    assert(gm1_visit.calls == 1u);
    assert(strcmp(gm1_visit.path, "game:/data/gm/terrain.gm1") == 0);
    assert(!fake_file.directory_active);


    puts("platform_file_xsdk: PASS");
    return 0;
}
