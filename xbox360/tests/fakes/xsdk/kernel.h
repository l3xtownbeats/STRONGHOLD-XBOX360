#ifndef STRONGHOLD_TEST_XSDK_KERNEL_H
#define STRONGHOLD_TEST_XSDK_KERNEL_H
#include <stdint.h>
typedef int32_t NTSTATUS;
#define STATUS_SUCCESS ((NTSTATUS)0)
#define STATUS_IO_TIMEOUT ((NTSTATUS)0xC00000B5u)
#ifndef NT_SUCCESS
#define NT_SUCCESS(status) ((NTSTATUS)(status) >= 0)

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
enum {
    STATUS_NOT_IMPLEMENTED = (int32_t)0xC0000002u,
    GENERIC_WRITE = 0x40000000u,
    SYNCHRONIZE = 0x00100000u,
    FILE_ATTRIBUTE_NORMAL = 0x00000080u,
    FILE_SHARE_READ = 0x00000001u,
    FILE_OVERWRITE_IF = 0x00000005u,
    FILE_SYNCHRONOUS_IO_NONALERT = 0x00000020u,
    FILE_NON_DIRECTORY_FILE = 0x00000040u,
    OB_DOS_DEVICES = 0u
};
NTSTATUS NtCreateFile(HANDLE *file_handle, uint32_t desired_access,
    const OBJECT_ATTRIBUTES *object_attributes, IO_STATUS_BLOCK *io_status,
    const uint64_t *allocation_size, uint32_t file_attributes,
    uint32_t share_access, uint32_t create_disposition, uint32_t create_options);
NTSTATUS NtWriteFile(HANDLE file_handle, HANDLE event, void *apc_routine,
    void *apc_context, IO_STATUS_BLOCK *io_status, const void *buffer,
    uint32_t length, const int64_t *byte_offset);
NTSTATUS NtClose(HANDLE handle);
#endif
#endif
