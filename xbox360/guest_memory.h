#ifndef STRONGHOLD_GUEST_MEMORY_H
#define STRONGHOLD_GUEST_MEMORY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* x86 guest virtual addresses are 32-bit values. Never cast them directly to
 * host pointers: the Xenon runtime owns an explicit bounded guest arena. */
typedef struct StrongholdGuestMemory {
    uint8_t *bytes;
    uint32_t guest_base;
    size_t size;
} StrongholdGuestMemory;

bool stronghold_guest_memory_init(
    StrongholdGuestMemory *memory, void *bytes,
    uint32_t guest_base, size_t size);

/* Check whether a guest virtual-address range is backed by this arena. */
bool stronghold_guest_memory_contains(
    const StrongholdGuestMemory *memory,
    uint32_t address,
    size_t length);

bool stronghold_guest_read8(const StrongholdGuestMemory *memory,
                            uint32_t address, uint8_t *value);
bool stronghold_guest_read16(const StrongholdGuestMemory *memory,
                             uint32_t address, uint16_t *value);
bool stronghold_guest_read32(const StrongholdGuestMemory *memory,
                             uint32_t address, uint32_t *value);
bool stronghold_guest_read64(const StrongholdGuestMemory *memory,
                             uint32_t address, uint64_t *value);
bool stronghold_guest_read_bytes(const StrongholdGuestMemory *memory,
                                 uint32_t address, void *destination,
                                 size_t length);

bool stronghold_guest_write8(StrongholdGuestMemory *memory,
                             uint32_t address, uint8_t value);
bool stronghold_guest_write16(StrongholdGuestMemory *memory,
                              uint32_t address, uint16_t value);
bool stronghold_guest_write32(StrongholdGuestMemory *memory,
                              uint32_t address, uint32_t value);
bool stronghold_guest_write64(StrongholdGuestMemory *memory,
                              uint32_t address, uint64_t value);
bool stronghold_guest_write_bytes(StrongholdGuestMemory *memory,
                                  uint32_t address, const void *source,
                                  size_t length);


/* Atomic guest-word operations share one lock across the HLE and lifted-code
 * runtimes. Results use x86 semantics: return the old memory value. */
bool stronghold_guest_atomic_xadd32(StrongholdGuestMemory *memory,
                                    uint32_t address, uint32_t addend,
                                    uint32_t *old_value);
bool stronghold_guest_atomic_cmpxchg32(StrongholdGuestMemory *memory,
                                       uint32_t address, uint32_t expected,
                                       uint32_t replacement,
                                       uint32_t *old_value);
bool stronghold_guest_atomic_xchg32(StrongholdGuestMemory *memory,
                                    uint32_t address, uint32_t replacement,
                                    uint32_t *old_value);

#endif
