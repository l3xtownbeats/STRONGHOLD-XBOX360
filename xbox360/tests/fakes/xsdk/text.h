#ifndef STRONGHOLD_TEST_XSDK_TEXT_H
#define STRONGHOLD_TEST_XSDK_TEXT_H
#include <stdint.h>
#include "xsdk/kernel.h"
NTSTATUS xsdk_text_open(void);
void xsdk_text_close(void);
void xsdk_text_draw(int32_t x, int32_t y, uint32_t scale,
    uint32_t colour, const char *text);
#endif
