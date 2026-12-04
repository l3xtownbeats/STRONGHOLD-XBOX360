#include "crash_handler.h"

#include <assert.h>

int main(void)
{
    assert(sizeof(StrongholdPpcContextPrefix) == 280u);
    assert(sizeof(StrongholdExceptionRecord) == 80u);
    assert(sizeof(StrongholdExceptionPointers) == 8u);
    assert(offsetof(StrongholdPpcContextPrefix, gpr[1]) == 0x20u);
    assert(offsetof(StrongholdPpcContextPrefix, gpr[3]) == 0x30u);
    return 0;
}
