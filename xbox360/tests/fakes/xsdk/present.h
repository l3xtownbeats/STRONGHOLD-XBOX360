#ifndef STRONGHOLD_TEST_XSDK_PRESENT_H
#define STRONGHOLD_TEST_XSDK_PRESENT_H
#include <stdint.h>
#include "xsdk/kernel.h"
typedef enum { XSDK_DISPLAY_720P = 0 } XsdkDisplayMode;
NTSTATUS xsdk_present_open(XsdkDisplayMode mode, uint32_t buffers,
    uint32_t swap_interval, uint32_t *width, uint32_t *height);
NTSTATUS xsdk_present_begin(uint32_t *address, uint32_t timeout_ms);
void xsdk_present_end(void);
void xsdk_present_close(void);
#endif
