#ifndef STRONGHOLD_GUEST_MODULE_REGISTRY_H
#define STRONGHOLD_GUEST_MODULE_REGISTRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pe32_image.h"
#include "win32_imports.h"

enum { STRONGHOLD_GUEST_MODULE_MAX_COUNT = 32u };

typedef struct {
    char name[STRONGHOLD_PE32_MODULE_NAME_BYTES];
    StrongholdPe32Image image;
} StrongholdGuestModule;

typedef struct {
    StrongholdGuestModule *modules;
    size_t count;
    size_t capacity;
} StrongholdGuestModuleRegistry;

typedef enum {
    STRONGHOLD_GUEST_MODULE_OK = 0,
    STRONGHOLD_GUEST_MODULE_INVALID,
    STRONGHOLD_GUEST_MODULE_FULL,
    STRONGHOLD_GUEST_MODULE_DUPLICATE,
    STRONGHOLD_GUEST_MODULE_NOT_FOUND,
    STRONGHOLD_GUEST_MODULE_EXPORT_NOT_FOUND,
    STRONGHOLD_GUEST_MODULE_FORWARDER_UNSUPPORTED,
    STRONGHOLD_GUEST_MODULE_MEMORY_ERROR
} StrongholdGuestModuleResult;

/* Registry entries are non-owning snapshots of already mapped PE32 images.
 * Mapping, dependency ordering, DLL initialization and unload are deliberately
 * separate lifecycle operations; this registry never executes a DLL entrypoint. */
bool stronghold_guest_module_registry_init(
    StrongholdGuestModuleRegistry *registry,
    StrongholdGuestModule *storage,
    size_t capacity);

StrongholdGuestModuleResult stronghold_guest_module_register(
    StrongholdGuestModuleRegistry *registry,
    const char *module_name,
    const StrongholdPe32Image *image);

const StrongholdPe32Image *stronghold_guest_module_find(
    const StrongholdGuestModuleRegistry *registry,
    const char *module_name);

static inline const StrongholdPe32Image *stronghold_guest_module_find_by_base(
    const StrongholdGuestModuleRegistry *registry,
    uint32_t module_base)
{
    if (registry == NULL || module_base == 0u ||
        registry->count > registry->capacity ||
        (registry->capacity != 0u && registry->modules == NULL))
        return NULL;
    for (size_t i = 0u; i < registry->count; ++i) {
        if (registry->modules[i].image.image_base == module_base)
            return &registry->modules[i].image;
    }
    return NULL;
}

/* Resolve imports from already-registered guest modules first, then fall back
 * to explicit native HLE bindings for modules not present in the registry.
 * The IAT is not modified unless every import resolves and every slot validates.
 * Forwarded exports fail closed until a forwarder-aware dependency resolver exists. */
StrongholdGuestModuleResult stronghold_guest_module_bind_imports(
    StrongholdGuestMemory *memory,
    const StrongholdPe32Image *importing_image,
    const StrongholdGuestModuleRegistry *registry,
    const StrongholdWin32ImportTable *hle_bindings,
    size_t *unresolved_index);

#endif
