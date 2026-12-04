#ifndef STRONGHOLD_CRASH_HANDLER_H
#define STRONGHOLD_CRASH_HANDLER_H

#include <stddef.h>
#include <stdint.h>

/* Xbox 360 XAM PPC CONTEXT prefix and EXCEPTION_POINTERS ABI. */
typedef struct {
    uint32_t context_flags;
    uint32_t msr;
    uint32_t iar;
    uint32_t lr;
    uint64_t ctr;
    uint64_t gpr[32];
} StrongholdPpcContextPrefix;

typedef struct {
    uint32_t exception_code;
    uint32_t exception_flags;
    uint32_t nested_record;
    uint32_t exception_address;
    uint32_t number_parameters;
    uint32_t exception_information[15];
} StrongholdExceptionRecord;

typedef struct {
    uint32_t exception_record;
    uint32_t context_record;
} StrongholdExceptionPointers;

typedef int32_t (*StrongholdUnhandledExceptionFilter)(
    StrongholdExceptionPointers *exception_info);

enum {
    STRONGHOLD_EXCEPTION_CONTINUE_SEARCH = 0,
    STRONGHOLD_EXCEPTION_MAX_PARAMETERS = 15
};

/* XAM xam.xex ordinal 0x7D4; injected into the pinned XSDK import catalogue. */
StrongholdUnhandledExceptionFilter SetUnhandledExceptionFilter(
    StrongholdUnhandledExceptionFilter filter);

_Static_assert(offsetof(StrongholdPpcContextPrefix, iar) == 0x08u,
               "PPC CONTEXT IAR offset mismatch");
_Static_assert(offsetof(StrongholdPpcContextPrefix, lr) == 0x0Cu,
               "PPC CONTEXT LR offset mismatch");
_Static_assert(offsetof(StrongholdPpcContextPrefix, gpr) == 0x18u,
               "PPC CONTEXT GPR bank offset mismatch");
_Static_assert(offsetof(StrongholdPpcContextPrefix, gpr[1]) == 0x20u,
               "PPC CONTEXT SP offset mismatch");
_Static_assert(offsetof(StrongholdPpcContextPrefix, gpr[3]) == 0x30u,
               "PPC CONTEXT arg-register offset mismatch");
_Static_assert(sizeof(StrongholdExceptionRecord) == 80u,
               "Xbox 360 EXCEPTION_RECORD ABI size mismatch");
_Static_assert(sizeof(StrongholdExceptionPointers) == 8u,
               "Xbox 360 EXCEPTION_POINTERS ABI size mismatch");

#endif
