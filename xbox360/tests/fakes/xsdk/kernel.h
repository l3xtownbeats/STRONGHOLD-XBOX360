#ifndef STRONGHOLD_TEST_XSDK_KERNEL_H
#define STRONGHOLD_TEST_XSDK_KERNEL_H
#include <stdint.h>
typedef int32_t NTSTATUS;
#define STATUS_SUCCESS ((NTSTATUS)0)
#define STATUS_IO_TIMEOUT ((NTSTATUS)0xC00000B5u)
#ifndef NT_SUCCESS
#ifndef NT_SUCCESS
#define NT_SUCCESS(status) ((NTSTATUS)(status) >= 0)
#endif
#endif
#endif
