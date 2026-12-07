#include "win32_hle.h"
#include "win32_hle_registry.h"
#include "win32_imports.h"
#include "recomp_cpu.h"
#include "recomp_dispatch.h"
#include "guest_memory.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    GUEST_BASE = 0x00400000u,
    GUEST_SIZE = 0x4000u,
    STACK_VA = 0x00401000u,
    RETURN_VA = 0x00402000u,
    PATH_VA = 0x00400100u,
    READ_BUFFER_VA = 0x00400300u,
    WRITE_BUFFER_VA = 0x00400400u,
    FIND_DATA_VA = 0x00400600u,
    BYTES_READ_VA = 0x00400500u,
    BYTES_WRITTEN_VA = 0x00400504u,
    FILE_BACKEND_HANDLE = 0xABCDEF01u,
    CONSOLE_STDOUT_HANDLE = 0xC0000001u,
    CONSOLE_STDERR_HANDLE = 0xC0000002u,
    CONSOLE_TEXT_VA = 0x00400800u,
    GENERIC_READ_WRITE = 0xC0000000u,
    OPEN_EXISTING = 3u,
    FILE_BEGIN = 0u,
    FILE_CURRENT = 1u,
    FILE_END = 2u,
    FILE_TYPE_DISK = 1u
};

typedef struct {
    char opened_path[STRONGHOLD_WIN32_HLE_MAX_FILE_PATH];
    uint8_t bytes[64];
    size_t size;
    uint32_t open_calls;
    uint32_t read_calls;
    uint32_t write_calls;
    uint32_t set_size_calls;
    uint32_t flush_calls;
    uint32_t close_calls;
    uint32_t create_directory_calls;
    char created_directory[STRONGHOLD_WIN32_HLE_MAX_FILE_PATH];
    uint32_t create_directory_error;
    uint32_t find_first_calls;
    uint32_t find_next_calls;
    uint32_t find_close_calls;
    uint32_t find_next_index;
    uint8_t console_output[128];
    size_t console_output_size;
    size_t console_write_limit;
    uint32_t console_write_calls;
    uint32_t console_write_error;
    bool fail_find_first;
    bool fail_find_close;
    bool fail_create_directory;
    bool fail_open;
} FakeFileSystem;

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

static bool fake_open_file(
    void *user, const char *path, uint32_t desired_access,
    uint32_t share_mode, uint32_t creation_disposition,
    uint32_t flags_attributes, uint32_t *backend_handle,
    uint64_t *file_size, uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->open_calls;
    (void)share_mode;
    (void)flags_attributes;
    (void)creation_disposition;
    if (fs->fail_open || strcmp(path, "game:/data/sample.dat") != 0) {
        *last_error = 2u; /* ERROR_FILE_NOT_FOUND */
        return false;
    }
    if ((desired_access & GENERIC_READ_WRITE) == 0u) {
        *last_error = 5u;
        return false;
    }
    (void)strcpy(fs->opened_path, path);
    *backend_handle = FILE_BACKEND_HANDLE;
    *file_size = fs->size;
    *last_error = 0u;
    return true;
}

static bool fake_read_file(
    void *user, uint32_t backend_handle, uint64_t offset,
    void *destination, size_t requested, size_t *bytes_read,
    uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->read_calls;
    if (backend_handle != FILE_BACKEND_HANDLE || offset > fs->size) {
        *last_error = 6u;
        return false;
    }
    size_t available = fs->size - (size_t)offset;
    size_t amount = requested < available ? requested : available;
    if (amount != 0u)
        memcpy(destination, fs->bytes + (size_t)offset, amount);
    *bytes_read = amount;
    *last_error = 0u;
    return true;
}

static bool fake_write_file(
    void *user, uint32_t backend_handle, uint64_t offset,
    const void *source, size_t requested, size_t *bytes_written,
    uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->write_calls;
    if (backend_handle != FILE_BACKEND_HANDLE ||
        offset > sizeof(fs->bytes) ||
        requested > sizeof(fs->bytes) - (size_t)offset) {
        *last_error = 112u; /* ERROR_DISK_FULL */
        return false;
    }
    if (requested != 0u)
        memcpy(fs->bytes + (size_t)offset, source, requested);
    *bytes_written = requested;
    if ((size_t)offset + requested > fs->size)
        fs->size = (size_t)offset + requested;
    *last_error = 0u;
    return true;
}


static bool fake_write_console(
    void *user, uint32_t console_handle, const void *source,
    size_t requested, size_t *characters_written, uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->console_write_calls;
    if (console_handle != CONSOLE_STDOUT_HANDLE &&
        console_handle != CONSOLE_STDERR_HANDLE) {
        *last_error = 6u;
        return false;
    }
    if (fs->console_write_error != 0u) {
        *last_error = fs->console_write_error;
        return false;
    }
    size_t amount = requested;
    if (fs->console_write_limit != 0u &&
        amount > fs->console_write_limit)
        amount = fs->console_write_limit;
    if (amount > sizeof(fs->console_output) - fs->console_output_size) {
        *last_error = 112u;
        return false;
    }
    if (amount != 0u)
        memcpy(fs->console_output + fs->console_output_size, source, amount);
    fs->console_output_size += amount;
    *characters_written = amount;
    *last_error = 0u;
    return true;
}

static bool fake_set_file_size(
    void *user, uint32_t backend_handle, uint64_t new_size,
    uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->set_size_calls;
    if (backend_handle != FILE_BACKEND_HANDLE ||
        new_size > sizeof(fs->bytes)) {
        *last_error = 112u;
        return false;
    }
    fs->size = (size_t)new_size;
    *last_error = 0u;
    return true;
}

static bool fake_flush_file(
    void *user, uint32_t backend_handle, uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->flush_calls;
    *last_error = backend_handle == FILE_BACKEND_HANDLE ? 0u : 6u;
    return *last_error == 0u;
}

static bool fake_close_file(
    void *user, uint32_t backend_handle, uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->close_calls;
    *last_error = backend_handle == FILE_BACKEND_HANDLE ? 0u : 6u;
    return *last_error == 0u;
}

static bool fake_find_first(
    void *user, const char *path_pattern, uint32_t *backend_handle,
    StrongholdWin32HleFindData *data, uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->find_first_calls;
    if (fs->fail_find_first ||
        strcmp(path_pattern, "game:/data/maps/*.map") != 0) {
        *last_error = 2u;
        return false;
    }
    *backend_handle = UINT32_C(0xFA110001);
    fs->find_next_index = 0u;
    memset(data, 0, sizeof(*data));
    data->file_attributes = 0x20u;
    data->creation_time = UINT64_C(0x0102030405060708);
    data->last_access_time = UINT64_C(0x1112131415161718);
    data->last_write_time = UINT64_C(0x2122232425262728);
    data->file_size = UINT64_C(0x0000000200001234);
    (void)strcpy(data->file_name, "alpha.map");
    *last_error = 0u;
    return true;
}

static bool fake_find_next(
    void *user, uint32_t backend_handle,
    StrongholdWin32HleFindData *data, uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->find_next_calls;
    if (backend_handle != UINT32_C(0xFA110001)) {
        *last_error = 6u;
        return false;
    }
    if (fs->find_next_index != 0u) {
        *last_error = 18u;
        return false;
    }
    ++fs->find_next_index;
    memset(data, 0, sizeof(*data));
    data->file_attributes = 0x20u;
    data->file_size = 24u;
    (void)strcpy(data->file_name, "beta.map");
    *last_error = 0u;
    return true;
}

static bool fake_find_close(
    void *user, uint32_t backend_handle, uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->find_close_calls;
    if (backend_handle != UINT32_C(0xFA110001)) {
        *last_error = 6u;
        return false;
    }
    if (fs->fail_find_close) {
        *last_error = 5u; /* ERROR_ACCESS_DENIED */
        return false;
    }
    *last_error = 0u;
    return true;
}

static bool fake_create_directory(
    void *user, const char *path, uint32_t *last_error)
{
    FakeFileSystem *const fs = (FakeFileSystem *)user;
    ++fs->create_directory_calls;
    if (path == NULL || last_error == NULL ||
        strlen(path) >= sizeof(fs->created_directory)) {
        if (last_error != NULL)
            *last_error = 87u;
        return false;
    }
    (void)strcpy(fs->created_directory, path);
    if (fs->fail_create_directory) {
        *last_error = fs->create_directory_error;
        return false;
    }
    *last_error = 0u;
    return true;
}

static bool fake_path_exists(void *user, const char *path, bool directory)
{
    (void)user;
    if (directory)
        return strcmp(path, "game:/data") == 0;
    return strcmp(path, "game:/data/sample.dat") == 0;
}

static uint32_t resolve_import(
    StrongholdWin32ImportTable *imports, const char *name)
{
    StrongholdPe32Import probe = { 0 };
    uint32_t stub_va = 0u;
    (void)strcpy(probe.module, "KERNEL32.dll");
    (void)strcpy(probe.name, name);
    assert(stronghold_win32_import_resolve(imports, &probe, &stub_va));
    return stub_va;
}

static void invoke(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    const StrongholdRecompDispatch *dispatch,
    uint32_t guest_stub_va,
    uint32_t argument_count,
    const uint32_t *arguments)
{
    cpu->gpr[STRONGHOLD_X86_ESP] = STACK_VA;
    cpu->exception_code = 0u;
    write32(memory, STACK_VA, RETURN_VA);
    for (uint32_t i = 0u; i < argument_count; ++i)
        write32(memory, STACK_VA + 4u + i * 4u, arguments[i]);
    cpu->eip = guest_stub_va;
    assert(stronghold_recomp_step(dispatch, cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == RETURN_VA);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] ==
           STACK_VA + 4u + argument_count * 4u);
}

int main(void)
{
    uint8_t arena[GUEST_SIZE] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    StrongholdWin32ImportBinding imports_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdRecompDispatch dispatch;
    FakeFileSystem fs = {
        .bytes = { 'S','T','R','O','N','G','H','O','L','D',0x00,0x01 },
        .size = 12u
    };
    size_t registered = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, GUEST_BASE, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    stronghold_win32_hle_set_file_ops(
        &context, fake_open_file, fake_read_file, fake_write_file,
        fake_set_file_size, fake_flush_file, fake_close_file, &fs);
    stronghold_win32_hle_set_console_write(
        &context, fake_write_console, &fs);
    stronghold_win32_hle_set_standard_handles(
        &context, 0xC0000000u, CONSOLE_STDOUT_HANDLE, CONSOLE_STDERR_HANDLE);
    stronghold_win32_hle_set_path_exists(
        &context, fake_path_exists, &fs);
    stronghold_win32_hle_set_create_directory(
        &context, fake_create_directory, &fs);
    stronghold_win32_hle_set_find_ops(
        &context, fake_find_first, fake_find_next, fake_find_close, &fs);
    assert(stronghold_win32_import_table_init(
        &imports, imports_storage, STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    assert(stronghold_recomp_dispatch_init(
        &dispatch, dispatch_storage, STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.host_context = &context;

    assert(stronghold_win32_hle_register_implemented(
        &imports, &dispatch, STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE, &registered) ==
        STRONGHOLD_WIN32_HLE_REGISTRY_OK);
    assert(registered == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);

    const uint32_t create_va = resolve_import(&imports, "CreateFileA");
    const uint32_t create_w_va = resolve_import(&imports, "CreateFileW");
    const uint32_t set_current_directory_va =
        resolve_import(&imports, "SetCurrentDirectoryA");
    const uint32_t read_va = resolve_import(&imports, "ReadFile");
    const uint32_t write_va = resolve_import(&imports, "WriteFile");
    const uint32_t write_console_va = resolve_import(&imports, "WriteConsoleA");
    const uint32_t write_console_w_va = resolve_import(&imports, "WriteConsoleW");
    const uint32_t seek_va = resolve_import(&imports, "SetFilePointer");
    const uint32_t end_va = resolve_import(&imports, "SetEndOfFile");
    const uint32_t flush_va = resolve_import(&imports, "FlushFileBuffers");
    const uint32_t type_va = resolve_import(&imports, "GetFileType");
    const uint32_t close_va = resolve_import(&imports, "CloseHandle");
    const uint32_t attributes_va =
        resolve_import(&imports, "GetFileAttributesA");
    const uint32_t create_directory_va =
        resolve_import(&imports, "CreateDirectoryA");
    const uint32_t find_first_va =
        resolve_import(&imports, "FindFirstFileA");
    const uint32_t find_next_va =
        resolve_import(&imports, "FindNextFileA");
    const uint32_t find_close_va =
        resolve_import(&imports, "FindClose");

    static const char title_root[] = "game:\\";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA + 0x100u, title_root, sizeof(title_root)));
    const uint32_t current_directory_args[1] = { PATH_VA + 0x100u };
    invoke(&cpu, &memory, &dispatch, set_current_directory_va,
           1u, current_directory_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(context.current_directory_valid);

    /* GetFileAttributesA is backed by an injected, volume-aware path check. */
    static const char data_directory[] = "game:/data";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA, data_directory, sizeof(data_directory)));
    const uint32_t attributes_args[1] = { PATH_VA };
    invoke(&cpu, &memory, &dispatch, attributes_va, 1u, attributes_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x10u); /* FILE_ATTRIBUTE_DIRECTORY */
    assert(context.tls_threads[0].last_error == 0u);

    static const char data_file[] = "game:/data/sample.dat";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA, data_file, sizeof(data_file)));
    invoke(&cpu, &memory, &dispatch, attributes_va, 1u, attributes_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x20u); /* FILE_ATTRIBUTE_ARCHIVE */
    assert(context.tls_threads[0].last_error == 0u);

    static const char missing_file[] = "game:/data/missing.dat";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA, missing_file, sizeof(missing_file)));
    invoke(&cpu, &memory, &dispatch, attributes_va, 1u, attributes_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
    assert(context.tls_threads[0].last_error == 2u); /* ERROR_FILE_NOT_FOUND */

    /* CreateDirectoryA forwards guest path + optional security attributes to
     * the backend and reports BOOL/LastError without claiming an open handle. */
    /* CreateDirectoryA resolves a relative Windows path against game:\\,
     * normalizes it to game:/, and reports BOOL/LastError without inventing
     * a guest file handle. */
    static const char new_directory[] = "data\\new-folder";
    static const char normalized_new_directory[] = "game:/data/new-folder";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA, new_directory, sizeof(new_directory)));
    const uint32_t create_directory_args[] = {PATH_VA, 0u};
    invoke(&cpu, &memory, &dispatch, create_directory_va, 2u,
           create_directory_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(fs.create_directory_calls == 1u);
    assert(strcmp(fs.created_directory, normalized_new_directory) == 0);
    assert(context.tls_threads[0].last_error == 0u);

    fs.fail_create_directory = true;
    fs.create_directory_error = 183u; /* ERROR_ALREADY_EXISTS */
    invoke(&cpu, &memory, &dispatch, create_directory_va, 2u,
           create_directory_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(fs.create_directory_calls == 2u);
    assert(context.tls_threads[0].last_error == 183u);
    fs.fail_create_directory = false;

    /* A path which climbs above the game:/ title root never reaches the
     * platform backend, even when CreateDirectoryA has a valid callback. */
    static const char escaping_directory[] = "..\\..\\outside";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA, escaping_directory, sizeof(escaping_directory)));
    const uint32_t directory_calls_before_escape = fs.create_directory_calls;
    invoke(&cpu, &memory, &dispatch, create_directory_va, 2u,
           create_directory_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(fs.create_directory_calls == directory_calls_before_escape);
    assert(context.tls_threads[0].last_error == 5u); /* ERROR_ACCESS_DENIED */

    /* A Windows-relative path is resolved against game:\\ and normalized
     * to the forward-slash game:/ VFS namespace before the backend sees it. */
    static const char path[] = "data\\sample.dat";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA, path, sizeof(path)));
    const uint32_t create_args[7] = {
        PATH_VA, GENERIC_READ_WRITE, 1u, 0u, OPEN_EXISTING, 0u, 0u
    };
    invoke(&cpu, &memory, &dispatch, create_va, 7u, create_args);
    const uint32_t file_handle = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(file_handle == UINT32_C(0xE1000000));
    assert(strcmp(fs.opened_path, "game:/data/sample.dat") == 0);
    assert(context.file_handles[0].active);
    assert(context.file_handles[0].size == 12u);

    /* Read five bytes; guest memory receives an exact bounded copy. */
    const uint32_t read_args[5] = {
        file_handle, READ_BUFFER_VA, 5u, BYTES_READ_VA, 0u
    };
    invoke(&cpu, &memory, &dispatch, read_va, 5u, read_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, BYTES_READ_VA) == 5u);
    uint8_t prefix[5] = { 0 };
    assert(stronghold_guest_read_bytes(
        &memory, READ_BUFFER_VA, prefix, sizeof(prefix)));
    assert(memcmp(prefix, "STRON", 5u) == 0);
    assert(context.file_handles[0].position == 5u);

    /* Seek to byte 2, then read three bytes using the shared file cursor. */
    const uint32_t seek_start_args[4] = {
        file_handle, 2u, 0u, FILE_BEGIN
    };
    invoke(&cpu, &memory, &dispatch, seek_va, 4u, seek_start_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 2u);
    const uint32_t read_again_args[5] = {
        file_handle, READ_BUFFER_VA + 16u, 3u, BYTES_READ_VA, 0u
    };
    invoke(&cpu, &memory, &dispatch, read_va, 5u, read_again_args);
    assert(read32(&memory, BYTES_READ_VA) == 3u);
    uint8_t middle[3] = { 0 };
    assert(stronghold_guest_read_bytes(
        &memory, READ_BUFFER_VA + 16u, middle, sizeof(middle)));
    assert(memcmp(middle, "RON", 3u) == 0);

    /* SetFilePointer from end with a negative signed distance, then write. */
    const uint32_t seek_end_args[4] = {
        file_handle, UINT32_C(0xFFFFFFFE), 0u, FILE_END
    };
    invoke(&cpu, &memory, &dispatch, seek_va, 4u, seek_end_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 10u);
    static const uint8_t replacement[2] = { 'X','Y' };
    assert(stronghold_guest_write_bytes(
        &memory, WRITE_BUFFER_VA, replacement, sizeof(replacement)));
    const uint32_t write_args[5] = {
        file_handle, WRITE_BUFFER_VA, 2u, BYTES_WRITTEN_VA, 0u
    };
    invoke(&cpu, &memory, &dispatch, write_va, 5u, write_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, BYTES_WRITTEN_VA) == 2u);
    assert(fs.bytes[10] == 'X' && fs.bytes[11] == 'Y');
    assert(context.file_handles[0].position == 12u);

    /* Truncate at current position, flush and verify the disk file type. */
    const uint32_t one_arg[1] = { file_handle };
    invoke(&cpu, &memory, &dispatch, end_va, 1u, one_arg);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u && fs.set_size_calls == 1u);
    invoke(&cpu, &memory, &dispatch, flush_va, 1u, one_arg);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u && fs.flush_calls == 1u);
    invoke(&cpu, &memory, &dispatch, type_va, 1u, one_arg);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == FILE_TYPE_DISK);

    invoke(&cpu, &memory, &dispatch, close_va, 1u, one_arg);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(fs.close_calls == 1u);
    assert(!context.file_handles[0].active);


    /* CreateFileW converts a representable Russian/ASCII path to the
     * existing CP1251 VFS path, and rejects characters outside that profile. */
    {
        enum { WIDE_PATH_VA = 0x00400900u };
        const uint16_t wide_path[] = {
            'd','a','t','a','\\','s','a','m','p','l','e','.','d','a','t',0
        };
        for (size_t i = 0u; i < sizeof(wide_path) / sizeof(wide_path[0]); ++i)
            assert(stronghold_guest_write16(
                &memory, WIDE_PATH_VA + (uint32_t)(i * 2u), wide_path[i]));
        const uint32_t create_w_args[7] = {
            WIDE_PATH_VA, GENERIC_READ_WRITE, 1u, 0u, OPEN_EXISTING, 0u, 0u
        };
        invoke(&cpu, &memory, &dispatch, create_w_va, 7u, create_w_args);
        const uint32_t wide_file_handle = cpu.gpr[STRONGHOLD_X86_EAX];
        assert(wide_file_handle != UINT32_MAX);
        assert(strcmp(fs.opened_path, "game:/data/sample.dat") == 0);
        const uint32_t close_w_args[1] = {wide_file_handle};
        invoke(&cpu, &memory, &dispatch, close_va, 1u, close_w_args);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(fs.close_calls == 2u);

        const uint16_t unsupported_path[] = {
            'd','a','t','a','\\',0x2603u,0
        };
        for (size_t i = 0u; i < sizeof(unsupported_path) / sizeof(unsupported_path[0]); ++i)
            assert(stronghold_guest_write16(
                &memory, WIDE_PATH_VA + (uint32_t)(i * 2u), unsupported_path[i]));
        const uint32_t opens_before = fs.open_calls;
        invoke(&cpu, &memory, &dispatch, create_w_va, 7u, create_w_args);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
        assert(context.tls_threads[0].last_error == 1113u);
        assert(fs.open_calls == opens_before);
    }

    /* FindFirst/FindNext/FindClose use synthetic guest handles and the
     * exact x86 WIN32_FIND_DATAA layout, never the backend HANDLE value. */
    static const char search_pattern[] = "game:/data/maps/*.map";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA, search_pattern, sizeof(search_pattern)));
    const uint32_t find_first_args[] = {PATH_VA, FIND_DATA_VA};
    invoke(&cpu, &memory, &dispatch, find_first_va, 2u, find_first_args);
    const uint32_t find_handle = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(find_handle == UINT32_C(0xE3000000));
    assert(fs.find_first_calls == 1u);
    assert(read32(&memory, FIND_DATA_VA) == 0x20u);
    assert(read32(&memory, FIND_DATA_VA + 28u) == 2u);
    assert(read32(&memory, FIND_DATA_VA + 32u) == 0x1234u);
    char find_name[16] = {0};
    assert(stronghold_guest_read_bytes(
        &memory, FIND_DATA_VA + 44u, find_name, sizeof(find_name)));
    assert(strcmp(find_name, "alpha.map") == 0);

    const uint32_t find_next_args[] = {find_handle, FIND_DATA_VA};
    invoke(&cpu, &memory, &dispatch, find_next_va, 2u, find_next_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, FIND_DATA_VA + 32u) == 24u);
    memset(find_name, 0, sizeof(find_name));
    assert(stronghold_guest_read_bytes(
        &memory, FIND_DATA_VA + 44u, find_name, sizeof(find_name)));
    assert(strcmp(find_name, "beta.map") == 0);

    invoke(&cpu, &memory, &dispatch, find_next_va, 2u, find_next_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 18u);
    const uint32_t find_close_args[] = {find_handle};
    fs.fail_find_close = true;
    invoke(&cpu, &memory, &dispatch, find_close_va, 1u, find_close_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 5u);
    assert(context.find_handles[0].active);
    fs.fail_find_close = false;
    invoke(&cpu, &memory, &dispatch, find_close_va, 1u, find_close_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(context.tls_threads[0].last_error == 0u);
    assert(fs.find_close_calls == 2u);
    assert(!context.find_handles[0].active);
    invoke(&cpu, &memory, &dispatch, find_close_va, 1u, find_close_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 6u);

    fs.fail_find_first = true;
    invoke(&cpu, &memory, &dispatch, find_first_va, 2u, find_first_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
    assert(context.tls_threads[0].last_error == 2u);
    fs.fail_find_first = false;

        /* Relative traversal cannot escape the mounted title root. */
    static const char escape_path[] = "..\\..\\etc\\hosts";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA, escape_path, sizeof(escape_path)));
    invoke(&cpu, &memory, &dispatch, create_va, 7u, create_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
    assert(fs.open_calls == 1u);
    assert(context.tls_threads[0].last_error == 5u); /* ERROR_ACCESS_DENIED */

    /* Restore the valid relative path: the previous test intentionally
     * left an escaping path in guest memory to verify root confinement. */
    static const char valid_relative_path[] = "data\\sample.dat";
    assert(stronghold_guest_write_bytes(
        &memory, PATH_VA, valid_relative_path, sizeof(valid_relative_path)));

    /* Failed backend open returns INVALID_HANDLE_VALUE and records LastError. */
    fs.fail_open = true;
    invoke(&cpu, &memory, &dispatch, create_va, 7u, create_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
    assert(fs.open_calls == 3u);
    assert(context.tls_threads[0].last_error == 2u);


    static const char console_message[] = "Stronghold RU";
    assert(stronghold_guest_write_bytes(
        &memory, CONSOLE_TEXT_VA, console_message, sizeof(console_message) - 1u));
    const uint32_t write_console_args[5] = {
        CONSOLE_STDOUT_HANDLE, CONSOLE_TEXT_VA,
        (uint32_t)(sizeof(console_message) - 1u), BYTES_WRITTEN_VA, 0u
    };
    invoke(&cpu, &memory, &dispatch, write_console_va, 5u, write_console_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, BYTES_WRITTEN_VA) == sizeof(console_message) - 1u);
    assert(fs.console_write_calls == 1u);
    assert(fs.console_output_size == sizeof(console_message) - 1u);
    assert(memcmp(fs.console_output, console_message,
                  sizeof(console_message) - 1u) == 0);

    fs.console_write_limit = 4u;
    invoke(&cpu, &memory, &dispatch, write_console_va, 5u, write_console_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, BYTES_WRITTEN_VA) == 4u);
    assert(fs.console_write_calls == 2u);
    fs.console_write_limit = 0u;

    fs.console_write_error = 5u;
    invoke(&cpu, &memory, &dispatch, write_console_va, 5u, write_console_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 5u);
    assert(read32(&memory, BYTES_WRITTEN_VA) == 0u);
    fs.console_write_error = 0u;

    const uint32_t invalid_console_args[5] = {
        0xC00000FFu, CONSOLE_TEXT_VA,
        (uint32_t)(sizeof(console_message) - 1u), BYTES_WRITTEN_VA, 0u
    };
    invoke(&cpu, &memory, &dispatch, write_console_va, 5u, invalid_console_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 6u);
    assert(fs.console_write_calls == 3u);

    const uint32_t invalid_reserved_args[5] = {
        CONSOLE_STDERR_HANDLE, CONSOLE_TEXT_VA, 1u, BYTES_WRITTEN_VA, 1u
    };
    invoke(&cpu, &memory, &dispatch, write_console_va, 5u, invalid_reserved_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 87u);

    stronghold_win32_hle_set_console_write(&context, NULL, NULL);
    const uint32_t unsupported_console_args[5] = {
        CONSOLE_STDOUT_HANDLE, CONSOLE_TEXT_VA, 1u, BYTES_WRITTEN_VA, 0u
    };
    invoke(&cpu, &memory, &dispatch, write_console_va, 5u,
           unsupported_console_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.tls_threads[0].last_error == 120u);

    const uint32_t empty_console_args[5] = {
        CONSOLE_STDOUT_HANDLE, 0u, 0u, BYTES_WRITTEN_VA, 0u
    };
    invoke(&cpu, &memory, &dispatch, write_console_va, 5u, empty_console_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(read32(&memory, BYTES_WRITTEN_VA) == 0u);


    /* WriteConsoleW converts six Russian UTF-16 units to six CP1251 bytes.
     * The injected sink reports a count in output code units (one byte each). */
    stronghold_win32_hle_set_console_write(&context, fake_write_console, &fs);
    {
        enum { WIDE_CONSOLE_VA = 0x00400A00u };
        const uint16_t message[] = {
            0x041Fu,0x0440u,0x0438u,0x0432u,0x0435u,0x0442u
        };
        const uint8_t expected[] = {
            0xCFu,0xF0u,0xE8u,0xE2u,0xE5u,0xF2u
        };
        for (size_t i = 0u; i < sizeof(message) / sizeof(message[0]); ++i)
            assert(stronghold_guest_write16(
                &memory, WIDE_CONSOLE_VA + (uint32_t)(i * 2u), message[i]));
        const uint32_t write_w_args[5] = {
            CONSOLE_STDOUT_HANDLE, WIDE_CONSOLE_VA, 6u, BYTES_WRITTEN_VA, 0u
        };
        invoke(&cpu, &memory, &dispatch, write_console_w_va, 5u, write_w_args);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(read32(&memory, BYTES_WRITTEN_VA) == 6u);
        assert(fs.console_write_calls == 4u);
        assert(fs.console_output_size == 23u);
        assert(memcmp(
            fs.console_output + fs.console_output_size - sizeof(expected),
            expected, sizeof(expected)) == 0);

        /* A UTF-16 surrogate pair is outside CP1251; it must not reach sink. */
        assert(stronghold_guest_write16(&memory,WIDE_CONSOLE_VA,0xD83Du));
        assert(stronghold_guest_write16(&memory,WIDE_CONSOLE_VA+2u,0xDE00u));
        const uint32_t before = fs.console_write_calls;
        const uint32_t invalid_w_args[5] = {
            CONSOLE_STDOUT_HANDLE, WIDE_CONSOLE_VA, 2u, BYTES_WRITTEN_VA, 0u
        };
        invoke(&cpu,&memory,&dispatch,write_console_w_va,5u,invalid_w_args);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(context.tls_threads[0].last_error == 1113u);
        assert(read32(&memory, BYTES_WRITTEN_VA) == 0u);
        assert(fs.console_write_calls == before);
    }

    puts("win32_hle_file: PASS");
    return 0;
}
