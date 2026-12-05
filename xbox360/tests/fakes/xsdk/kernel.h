#ifndef STRONGHOLD_TEST_XSDK_KERNEL_H
#define STRONGHOLD_TEST_XSDK_KERNEL_H
#include <stdint.h>
typedef int32_t NTSTATUS;
#define STATUS_SUCCESS ((NTSTATUS)0)
#define STATUS_IO_TIMEOUT ((NTSTATUS)0xC00000B5u)
#ifndef NT_SUCCESS
#define NT_SUCCESS(status) ((NTSTATUS)(status) >= 0)
#endif

#include <stddef.h>
typedef uintptr_t HANDLE;
typedef struct {
    uint16_t length;
    uint16_t maximum_length;
    const char *pointer;
} ANSI_STRING;
typedef struct {
    HANDLE root_directory;
    const ANSI_STRING *name;
    uint32_t attributes;
} OBJECT_ATTRIBUTES;
typedef struct { uintptr_t information; NTSTATUS status; } IO_STATUS_BLOCK;
typedef union {
    struct { uint32_t low_part; int32_t high_part; } u;
    int64_t QuadPart;
} LARGE_INTEGER, *PLARGE_INTEGER;
typedef uint32_t FILE_INFORMATION_CLASS;
typedef struct {
    LARGE_INTEGER creation_time;
    LARGE_INTEGER last_access_time;
    LARGE_INTEGER last_write_time;
    LARGE_INTEGER change_time;
    LARGE_INTEGER allocation_size;
    LARGE_INTEGER end_of_file;
    uint32_t attributes;
} FILE_NETWORK_OPEN_INFORMATION;
typedef struct { LARGE_INTEGER end_of_file; } FILE_END_OF_FILE_INFORMATION;
typedef struct {
    uint32_t next_entry_offset;
    uint32_t file_index;
    LARGE_INTEGER creation_time;
    LARGE_INTEGER last_access_time;
    LARGE_INTEGER last_write_time;
    LARGE_INTEGER change_time;
    LARGE_INTEGER end_of_file;
    LARGE_INTEGER allocation_size;
    uint32_t attributes;
    uint32_t file_name_length;
    char file_name[1];
} FILE_DIRECTORY_INFORMATION;
#define FILE_NETWORK_OPEN_INFORMATION_CLASS ((FILE_INFORMATION_CLASS)34u)
#define FILE_END_OF_FILE_INFORMATION_CLASS ((FILE_INFORMATION_CLASS)20u)

enum {
    STATUS_NOT_IMPLEMENTED = (int32_t)0xC0000002u,
    GENERIC_READ = 0x80000000u,
    GENERIC_WRITE = 0x40000000u,
    SYNCHRONIZE = 0x00100000u,
    FILE_ATTRIBUTE_NORMAL = 0x00000080u,
    FILE_SHARE_READ = 0x00000001u,
    FILE_SHARE_WRITE = 0x00000002u,
    FILE_SHARE_DELETE = 0x00000004u,
    FILE_SUPERSEDE = 0x00000000u,
    FILE_OPEN = 0x00000001u,
    FILE_CREATE = 0x00000002u,
    FILE_OPEN_IF = 0x00000003u,
    FILE_OVERWRITE = 0x00000004u,
    FILE_OVERWRITE_IF = 0x00000005u,
    FILE_SYNCHRONOUS_IO_NONALERT = 0x00000020u,
    FILE_DIRECTORY_FILE = 0x00000001u,
    FILE_WRITE_THROUGH = 0x00000002u,
    FILE_NO_INTERMEDIATE_BUFFERING = 0x00000008u,
    FILE_DELETE_ON_CLOSE = 0x00001000u,
    FILE_NON_DIRECTORY_FILE = 0x00000040u,
    FILE_ATTRIBUTE_DIRECTORY = 0x00000010u,
    OB_DOS_DEVICES = 0u
};
NTSTATUS NtCreateFile(HANDLE *file_handle, uint32_t desired_access,
    const OBJECT_ATTRIBUTES *object_attributes, IO_STATUS_BLOCK *io_status,
    const LARGE_INTEGER *allocation_size, uint32_t file_attributes,
    uint32_t share_access, uint32_t create_disposition, uint32_t create_options);
NTSTATUS NtWriteFile(HANDLE file_handle, HANDLE event, void *apc_routine,
    void *apc_context, IO_STATUS_BLOCK *io_status, const void *buffer,
    uint32_t length, const LARGE_INTEGER *byte_offset);
NTSTATUS NtQueryInformationFile(HANDLE handle, IO_STATUS_BLOCK *io_status,
    void *information, uint32_t length, FILE_INFORMATION_CLASS information_class);
NTSTATUS NtReadFile(HANDLE handle, HANDLE event, void *apc_routine,
    void *apc_context, IO_STATUS_BLOCK *io_status, void *buffer,
    uint32_t length, const LARGE_INTEGER *byte_offset);
NTSTATUS NtSetInformationFile(HANDLE handle, IO_STATUS_BLOCK *io_status,
    const void *information, uint32_t length,
    FILE_INFORMATION_CLASS information_class);
NTSTATUS NtFlushBuffersFile(HANDLE handle, IO_STATUS_BLOCK *io_status);
NTSTATUS NtQueryDirectoryFile(HANDLE handle, HANDLE event, void *apc_routine,
    void *apc_context, IO_STATUS_BLOCK *io_status, void *buffer,
    uint32_t length, const ANSI_STRING *file_name, uint32_t restart_scan);
NTSTATUS KeDelayExecutionThread(uint32_t wait_mode, uint32_t alertable,
    const int64_t *interval);
NTSTATUS NtClose(HANDLE handle);
#endif
