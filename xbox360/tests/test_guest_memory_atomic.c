#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    uint8_t bytes[32] = { 0 };
    StrongholdGuestMemory memory;
    uint32_t old_value = 0u, current = 0u;
    const uint32_t address = 0x1008u;

    assert(stronghold_guest_memory_init(&memory, bytes, 0x1000u,
                                        sizeof(bytes)));
    assert(stronghold_guest_write32(&memory, address, 10u));

    assert(stronghold_guest_atomic_xadd32(
        &memory, address, 5u, &old_value));
    assert(old_value == 10u);
    assert(stronghold_guest_read32(&memory, address, &current));
    assert(current == 15u);

    assert(stronghold_guest_atomic_cmpxchg32(
        &memory, address, 15u, 99u, &old_value));
    assert(old_value == 15u);
    assert(stronghold_guest_read32(&memory, address, &current));
    assert(current == 99u);

    assert(stronghold_guest_atomic_cmpxchg32(
        &memory, address, 15u, 7u, &old_value));
    assert(old_value == 99u);
    assert(stronghold_guest_read32(&memory, address, &current));
    assert(current == 99u);

    assert(stronghold_guest_atomic_xchg32(
        &memory, address, 7u, &old_value));
    assert(old_value == 99u);
    assert(stronghold_guest_read32(&memory, address, &current));
    assert(current == 7u);

    assert(!stronghold_guest_atomic_xadd32(
        &memory, 0x2000u, 1u, &old_value));
    assert(!stronghold_guest_atomic_xchg32(
        &memory, address, 1u, NULL));

    puts("guest_memory_atomic: PASS");
    return 0;
}
