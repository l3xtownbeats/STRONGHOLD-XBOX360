#ifndef STRONGHOLD_PE32_IMAGE_H
#define STRONGHOLD_PE32_IMAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "guest_memory.h"
#include "guest_address_space.h"

enum {
    STRONGHOLD_PE32_MACHINE_I386 = 0x014Cu,
    STRONGHOLD_PE32_MAX_SECTIONS = 96u,
    STRONGHOLD_PE32_MAX_IMPORTS = 4096u,
    STRONGHOLD_PE32_MODULE_NAME_BYTES = 64u,
    STRONGHOLD_PE32_SYMBOL_NAME_BYTES = 128u
};

typedef struct {
    char name[9];
    uint32_t virtual_address;
    uint32_t virtual_size;
    uint32_t mapped_size;
    uint32_t raw_offset;
    uint32_t raw_size;
    uint32_t characteristics;
} StrongholdPe32Section;

typedef struct {
    uint16_t machine;
    uint16_t section_count;
    uint16_t optional_header_size;
    uint16_t subsystem;
    uint32_t image_base; /* Actual mapped guest base. */
    uint32_t preferred_image_base;
    uint32_t entry_point_rva;
    uint32_t entry_point_va;
    uint32_t section_alignment;
    uint32_t file_alignment;
    uint32_t size_of_image;
    uint32_t size_of_headers;
    uint32_t export_directory_rva;
    uint32_t export_directory_size;
    uint32_t import_directory_rva;
    uint32_t import_directory_size;
    uint32_t base_relocation_rva;
    uint32_t base_relocation_size;
    StrongholdPe32Section sections[STRONGHOLD_PE32_MAX_SECTIONS];
} StrongholdPe32Image;

typedef enum {
    STRONGHOLD_PE32_EXPORT_FOUND = 0,
    STRONGHOLD_PE32_EXPORT_NOT_FOUND,
    STRONGHOLD_PE32_EXPORT_FORWARDED,
    STRONGHOLD_PE32_EXPORT_INVALID
} StrongholdPe32ExportResult;

typedef struct {
    char module[STRONGHOLD_PE32_MODULE_NAME_BYTES];
    char name[STRONGHOLD_PE32_SYMBOL_NAME_BYTES];
    uint32_t iat_guest_va;
    uint32_t lookup_rva;
    uint16_t ordinal;
    bool by_ordinal;
} StrongholdPe32Import;

/* Read the fixed guest reservation range before mapping. This preflight
 * validates the PE32/i386 headers and section-table bounds; the full mapper
 * performs the remaining structural checks before it writes guest memory. */
bool stronghold_pe32_get_image_range(
    const uint8_t *file_data, size_t file_size,
    uint32_t *preferred_base, uint32_t *size_of_image);

/* Reserve the exact PE image VA range, then map at its preferred base.
 * The reservation is rolled back if the mapper rejects the image. */
bool stronghold_pe32_map_image_reserved(
    const uint8_t *file_data, size_t file_size,
    StrongholdGuestMemory *memory,
    StrongholdGuestAddressSpace *address_space,
    StrongholdPe32Image *image);

/* Map at the PE preferred ImageBase. */
bool stronghold_pe32_map_image(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGuestMemory *memory,
    StrongholdPe32Image *image);


/* Map at an explicit guest VA. IMAGE_REL_BASED_HIGHLOW relocations are
 * applied when load_base differs from the preferred ImageBase. Unsupported
 * relocation types and missing relocation data fail closed. The destination
 * arena is unchanged on any validation or relocation failure. */
bool stronghold_pe32_map_image_at(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGuestMemory *memory,
    uint32_t load_base,
    StrongholdPe32Image *image);

/* Enumerate the mapped PE import table without resolving or patching the IAT.
 * A NULL imports pointer performs a count-only pass. If capacity is too small,
 * false is returned and import_count receives the required element count. */
bool stronghold_pe32_collect_imports(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    StrongholdPe32Import *imports,
    size_t capacity,
    size_t *import_count);

/* Resolve an exported PE32 symbol to its guest VA. Forwarded exports are
 * reported separately and never returned as callable addresses. Lookups use
 * GetProcAddress-compatible case-sensitive symbol matching. */
StrongholdPe32ExportResult stronghold_pe32_find_export_by_name(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    const char *name,
    uint32_t *function_guest_va);

StrongholdPe32ExportResult stronghold_pe32_find_export_by_ordinal(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    uint32_t ordinal,
    uint32_t *function_guest_va);

#endif
