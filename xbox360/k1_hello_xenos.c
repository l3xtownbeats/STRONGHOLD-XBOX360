// K1: headless XSDK runtime probe. This deliberately does not initialise Xenos,
// touch the framebuffer, or depend on libxenon. The log is opened before writes.
#include <stdint.h>

#include "xsdk/kernel.h"
#include "xsdk/log.h"

int main(void)
{
    const NTSTATUS log_status = xsdk_log_open();
    xsdk_log_write("STRONGHOLD360 K1 HELLO");
    xsdk_log_write("K1 logger open status=0x%08X path=%s",
                   (unsigned)log_status,
                   xsdk_log_path() != 0 ? xsdk_log_path() : "(none)");

    if (!NT_SUCCESS(log_status)) {
        xsdk_log_write("K1 WARNING: file/network log unavailable; inspect debugger output if enabled");
    }

    uint32_t tick = 0;
    const int64_t one_second = -10000000LL; /* relative NT interval: 100 ns units */

    for (;;) {
        xsdk_log_write("STRONGHOLD360 K1 tick=%u", (unsigned)tick++);
        const NTSTATUS delay_status = KeDelayExecutionThread(0, 0, &one_second);
        if (!NT_SUCCESS(delay_status)) {
            xsdk_log_write("K1 KeDelayExecutionThread status=0x%08X", (unsigned)delay_status);
        }
    }

    return 0;
}
