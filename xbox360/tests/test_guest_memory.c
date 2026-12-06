#include "guest_memory.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t arena[16] = {0};
    StrongholdGuestMemory m;
    uint8_t b;
    uint16_t h;
    uint32_t w;
    uint64_t d;
    uint8_t bulk_source[5] = { 0x10u, 0x20u, 0x30u, 0x40u, 0x50u };
    uint8_t bulk_result[5] = { 0u };

    assert(stronghold_guest_memory_init(&m, arena, UINT32_C(0x00400000), sizeof(arena)));
    assert(stronghold_guest_write8(&m, 0x00400000u, 0xA5u));
    assert(stronghold_guest_write16(&m, 0x00400001u, 0xB6C7u));
    assert(stronghold_guest_write32(&m, 0x00400003u, UINT32_C(0x12345678)));
    assert(stronghold_guest_write64(&m, 0x00400007u, UINT64_C(0x0123456789ABCDEF)));
    assert(stronghold_guest_read8(&m, 0x00400000u, &b) && b == 0xA5u);
    assert(stronghold_guest_read16(&m, 0x00400001u, &h) && h == 0xB6C7u);
    assert(stronghold_guest_read32(&m, 0x00400003u, &w) && w == UINT32_C(0x12345678));
    /* Last write overlaps prior bytes by design; check exact little-endian 64-bit path. */
    assert(stronghold_guest_read64(&m, 0x00400007u, &d) && d == UINT64_C(0x0123456789ABCDEF));
    assert(stronghold_guest_write_bytes(
        &m, 0x0040000Bu, bulk_source, sizeof(bulk_source)));
    assert(stronghold_guest_read_bytes(
        &m, 0x0040000Bu, bulk_result, sizeof(bulk_result)));
    assert(memcmp(bulk_source, bulk_result, sizeof(bulk_source)) == 0);
    assert(!stronghold_guest_read_bytes(
        &m, 0x0040000Cu, bulk_result, sizeof(bulk_result)));
    assert(!stronghold_guest_write_bytes(
        &m, 0x0040000Cu, bulk_source, sizeof(bulk_source)));
    assert(stronghold_guest_read_bytes(&m, 0xFFFFFFFFu, NULL, 0u));
    assert(!stronghold_guest_read8(&m, 0x003FFFFFu, &b));
    assert(!stronghold_guest_read16(&m, 0x0040000Fu, &h));
    assert(!stronghold_guest_write32(&m, 0x0040000Eu, 0u));
    assert(!stronghold_guest_memory_init(&m, arena, UINT32_C(0xFFFFFFF0), 32u));
    assert(!stronghold_guest_memory_init(&m, NULL, 0u, sizeof(arena)));
    puts("guest_memory: PASS");
    return 0;
}
