#ifndef STRONGHOLD_TEST_XSDK_LOG_H
#define STRONGHOLD_TEST_XSDK_LOG_H
#include "xsdk/kernel.h"
NTSTATUS xsdk_log_open(void);
void xsdk_log_close(void);
void xsdk_log_write(const char *format, ...);
#endif
