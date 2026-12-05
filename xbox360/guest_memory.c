#include "guest_memory.h"

#include <limits.h>
#include <string.h>

static bool guest_range(const StrongholdGuestMemory *memory,
                        uint32_t address, size_t length, size_t *offset)
{
    uint64_t delta;
    if (memory == NULL || memory->bytes == NULL || offset == NULL ||
        address < memory->guest_base)
        return false;
    delta = (uint64_t)address - (uint64_t)memory->guest_base;
    if (delta > (uint64_t)memory->size ||
        (uint64_t)length > (uint64_t)memory->size - delta)
        return false;
    *offset = (size_t)delta;
    return true;
}

bool stronghold_guest_memory_contains(
    const StrongholdGuestMemory *memory,
    uint32_t address,
    size_t length)
{
    size_t ignored_offset = 0u;
    return guest_range(memory, address, length, &ignored_offset);
}

bool stronghold_guest_memory_init(StrongholdGuestMemory *memory, void *bytes,
                                  uint32_t guest_base, size_t size)
{
    uint64_t end;
    if (memory == NULL || bytes == NULL || size == 0u)
        return false;
    end = (uint64_t)guest_base + (uint64_t)size;
    if (end > UINT64_C(0x100000000))
        return false;
    memory->bytes = (uint8_t *)bytes;
    memory->guest_base = guest_base;
    memory->size = size;
    return true;
}

bool stronghold_guest_read8(const StrongholdGuestMemory *m, uint32_t a, uint8_t *v)
{
    size_t o;
    if (v == NULL || !guest_range(m, a, 1u, &o)) return false;
    *v = m->bytes[o];
    return true;
}

bool stronghold_guest_read16(const StrongholdGuestMemory *m, uint32_t a, uint16_t *v)
{
    size_t o;
    if (v == NULL || !guest_range(m, a, 2u, &o)) return false;
    *v = (uint16_t)((uint16_t)m->bytes[o] |
                    ((uint16_t)m->bytes[o + 1u] << 8));
    return true;
}

bool stronghold_guest_read32(const StrongholdGuestMemory *m, uint32_t a, uint32_t *v)
{
    size_t o;
    if (v == NULL || !guest_range(m, a, 4u, &o)) return false;
    *v = (uint32_t)m->bytes[o] |
         ((uint32_t)m->bytes[o + 1u] << 8) |
         ((uint32_t)m->bytes[o + 2u] << 16) |
         ((uint32_t)m->bytes[o + 3u] << 24);
    return true;
}

bool stronghold_guest_read64(const StrongholdGuestMemory *m, uint32_t a, uint64_t *v)
{
    uint32_t lo, hi;
    if (v == NULL || !stronghold_guest_read32(m, a, &lo) ||
        a > UINT32_MAX - 4u ||
        !stronghold_guest_read32(m, a + 4u, &hi)) return false;
    *v = (uint64_t)lo | ((uint64_t)hi << 32);
    return true;
}

bool stronghold_guest_write8(StrongholdGuestMemory *m, uint32_t a, uint8_t v)
{
    size_t o;
    if (!guest_range(m, a, 1u, &o)) return false;
    m->bytes[o] = v;
    return true;
}

bool stronghold_guest_write16(StrongholdGuestMemory *m, uint32_t a, uint16_t v)
{
    size_t o;
    if (!guest_range(m, a, 2u, &o)) return false;
    m->bytes[o] = (uint8_t)v;
    m->bytes[o + 1u] = (uint8_t)(v >> 8);
    return true;
}

bool stronghold_guest_write32(StrongholdGuestMemory *m, uint32_t a, uint32_t v)
{
    size_t o;
    if (!guest_range(m, a, 4u, &o)) return false;
    m->bytes[o] = (uint8_t)v;
    m->bytes[o + 1u] = (uint8_t)(v >> 8);
    m->bytes[o + 2u] = (uint8_t)(v >> 16);
    m->bytes[o + 3u] = (uint8_t)(v >> 24);
    return true;
}

bool stronghold_guest_write64(StrongholdGuestMemory *m, uint32_t a, uint64_t v)
{
    size_t o;
    if (!guest_range(m, a, 8u, &o)) return false;
    m->bytes[o] = (uint8_t)v;
    m->bytes[o + 1u] = (uint8_t)(v >> 8);
    m->bytes[o + 2u] = (uint8_t)(v >> 16);
    m->bytes[o + 3u] = (uint8_t)(v >> 24);
    m->bytes[o + 4u] = (uint8_t)(v >> 32);
    m->bytes[o + 5u] = (uint8_t)(v >> 40);
    m->bytes[o + 6u] = (uint8_t)(v >> 48);
    m->bytes[o + 7u] = (uint8_t)(v >> 56);
    return true;
}

bool stronghold_guest_read_bytes(
    const StrongholdGuestMemory *memory,
    uint32_t address,
    void *destination,
    size_t length)
{
    size_t offset = 0u;
    if (length == 0u)
        return true;
    if (destination == NULL ||
        !guest_range(memory, address, length, &offset))
        return false;
    memcpy(destination, memory->bytes + offset, length);
    return true;
}

bool stronghold_guest_write_bytes(
    StrongholdGuestMemory *memory,
    uint32_t address,
    const void *source,
    size_t length)
{
    size_t offset = 0u;
    if (length == 0u)
        return true;
    if (source == NULL ||
        !guest_range(memory, address, length, &offset))
        return false;
    memcpy(memory->bytes + offset, source, length);
    return true;
}

static volatile uint32_t guest_memory_atomic_lock;

static void guest_memory_lock(void)
{
    while (__sync_lock_test_and_set(&guest_memory_atomic_lock, 1u) != 0u) {
    }
}

static void guest_memory_unlock(void)
{
    __sync_lock_release(&guest_memory_atomic_lock);
}

bool stronghold_guest_atomic_xadd32(StrongholdGuestMemory *memory,
                                    uint32_t address, uint32_t addend,
                                    uint32_t *old_value)
{
    uint32_t old = 0u;
    if (old_value == NULL)
        return false;
    guest_memory_lock();
    const bool read_ok = stronghold_guest_read32(memory, address, &old);
    const bool write_ok = read_ok &&
        stronghold_guest_write32(memory, address, old + addend);
    guest_memory_unlock();
    if (!write_ok)
        return false;
    *old_value = old;
    return true;
}

bool stronghold_guest_atomic_cmpxchg32(StrongholdGuestMemory *memory,
                                       uint32_t address, uint32_t expected,
                                       uint32_t replacement,
                                       uint32_t *old_value)
{
    uint32_t old = 0u;
    if (old_value == NULL)
        return false;
    guest_memory_lock();
    const bool read_ok = stronghold_guest_read32(memory, address, &old);
    const bool write_ok = read_ok &&
        (old != expected ||
         stronghold_guest_write32(memory, address, replacement));
    guest_memory_unlock();
    if (!write_ok)
        return false;
    *old_value = old;
    return true;
}

bool stronghold_guest_atomic_xchg32(StrongholdGuestMemory *memory,
                                    uint32_t address, uint32_t replacement,
                                    uint32_t *old_value)
{
    uint32_t old = 0u;
    if (old_value == NULL)
        return false;
    guest_memory_lock();
    const bool read_ok = stronghold_guest_read32(memory, address, &old);
    const bool write_ok = read_ok &&
        stronghold_guest_write32(memory, address, replacement);
    guest_memory_unlock();
    if (!write_ok)
        return false;
    *old_value = old;
    return true;
}
