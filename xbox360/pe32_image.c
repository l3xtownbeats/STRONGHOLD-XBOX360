#include "pe32_image.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum {
    PE_DOS_HEADER_MIN_BYTES = 64u,
    PE_COFF_HEADER_BYTES = 20u,
    PE_OPTIONAL32_MIN_BYTES = 96u,
    PE_SECTION_HEADER_BYTES = 40u,
    PE_EXPORT_DIRECTORY_BYTES = 40u,
    PE_IMPORT_DESCRIPTOR_BYTES = 20u,
    PE_DIRECTORY_EXPORT = 0u,
    PE_DIRECTORY_IMPORT = 1u,
    PE_MAX_EXPORT_ENTRIES = 16384u,
    PE_DIRECTORY_BASERELOC = 5u,
    PE_ORDINAL_FLAG32 = 0x80000000u,
    PE_SCN_MEM_EXECUTE = 0x20000000u,
    PE_MAX_IMPORT_DESCRIPTORS = 1024u,
    PE_MAX_THUNKS_PER_DESCRIPTOR = 65536u
};

static uint16_t read_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static bool range_fits(size_t total, size_t offset, size_t length)
{
    return offset <= total && length <= total - offset;
}

static bool is_power_of_two(uint32_t value)
{
    return value != 0u && (value & (value - 1u)) == 0u;
}

static bool image_rva_fits(const StrongholdPe32Image *image,
                           uint32_t rva, size_t length)
{
    return image != NULL &&
        rva <= image->size_of_image &&
        length <= (size_t)image->size_of_image - (size_t)rva;
}

static bool image_rva_is_mapped(const StrongholdPe32Image *image,
                                  uint32_t rva, size_t length)
{
    if (!image_rva_fits(image, rva, length) || length == 0u)
        return false;
    const uint64_t end = (uint64_t)rva + length;
    if (rva < image->size_of_headers && end <= image->size_of_headers)
        return true;
    for (uint16_t i = 0u; i < image->section_count; ++i) {
        const StrongholdPe32Section *const section = &image->sections[i];
        const uint64_t section_end =
            (uint64_t)section->virtual_address + section->mapped_size;
        if (rva >= section->virtual_address && end <= section_end)
            return true;
    }
    return false;
}

static bool section_has_rva(const StrongholdPe32Section *section,
                            uint32_t rva, uint32_t required_flags)
{
    if (section == NULL || section->mapped_size == 0u ||
        (section->characteristics & required_flags) != required_flags ||
        rva < section->virtual_address)
        return false;
    return (uint64_t)rva <
        (uint64_t)section->virtual_address + section->mapped_size;
}

static bool read_image_u16(const StrongholdGuestMemory *memory,
                           const StrongholdPe32Image *image,
                           uint32_t rva, uint16_t *value)
{
    if (value == NULL || !image_rva_is_mapped(image, rva, 2u) ||
        (uint64_t)image->image_base + rva > UINT32_MAX)
        return false;
    if (!stronghold_guest_read16(memory, image->image_base + rva, value))
        return false;
    return true;
}

static bool read_image_u32(const StrongholdGuestMemory *memory,
                           const StrongholdPe32Image *image,
                           uint32_t rva, uint32_t *value)
{
    if (value == NULL || !image_rva_is_mapped(image, rva, 4u) ||
        (uint64_t)image->image_base + rva > UINT32_MAX)
        return false;
    if (!stronghold_guest_read32(memory, image->image_base + rva, value))
        return false;
    return true;
}

static bool read_image_string(const StrongholdGuestMemory *memory,
                              const StrongholdPe32Image *image,
                              uint32_t rva, char *out, size_t capacity)
{
    if (out == NULL || capacity < 2u || !image_rva_is_mapped(image, rva, 1u))
        return false;
    for (size_t i = 0u; i < capacity; ++i) {
        const uint64_t current = (uint64_t)rva + i;
        uint8_t byte = 0u;
        if (current > UINT32_MAX ||
            !image_rva_is_mapped(image, (uint32_t)current, 1u))
            return false;
        if ((uint64_t)image->image_base + current > UINT32_MAX ||
            !stronghold_guest_read8(
                memory, image->image_base + (uint32_t)current, &byte))
            return false;
        out[i] = (char)byte;
        if (byte == 0u) {
            if (i == 0u)
                return false;
            return true;
        }
        if (byte < 0x20u || byte > 0x7Eu)
            return false;
    }
    out[capacity - 1u] = '\0';
    return false;
}

static bool section_raw_overlap(const StrongholdPe32Section *a,
                                const StrongholdPe32Section *b)
{
    if (a->raw_size == 0u || b->raw_size == 0u)
        return false;
    return (uint64_t)a->raw_offset <
               (uint64_t)b->raw_offset + b->raw_size &&
           (uint64_t)b->raw_offset <
               (uint64_t)a->raw_offset + a->raw_size;
}

static bool section_virtual_overlap(const StrongholdPe32Section *a,
                                    const StrongholdPe32Section *b)
{
    if (a->mapped_size == 0u || b->mapped_size == 0u)
        return false;
    return (uint64_t)a->virtual_address <
               (uint64_t)b->virtual_address + b->mapped_size &&
           (uint64_t)b->virtual_address <
               (uint64_t)a->virtual_address + a->mapped_size;
}

static uint16_t staging_read_u16(const uint8_t *p)
{
    return read_u16(p);
}

static uint32_t staging_read_u32(const uint8_t *p)
{
    return read_u32(p);
}

static void staging_write_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static bool apply_base_relocations(uint8_t *staging,
                                   const StrongholdPe32Image *image,
                                   uint32_t load_base)
{
    if (staging == NULL || image == NULL)
        return false;
    const uint32_t delta = load_base - image->preferred_image_base;
    if (delta == 0u)
        return true;
    if (image->base_relocation_rva == 0u ||
        image->base_relocation_size < 8u ||
        !image_rva_is_mapped(image, image->base_relocation_rva,
                             image->base_relocation_size))
        return false;

    /* Track every byte covered by a HIGHLOW fixup. This rejects duplicate
     * and partially overlapping 4-byte targets before the staged image can
     * be committed to guest memory. A bitset costs only SizeOfImage / 8. */
    const size_t bitmap_bytes =
        (size_t)(image->size_of_image / 8u) +
        (image->size_of_image % 8u != 0u ? 1u : 0u);
    uint8_t *const relocated_bytes =
        (uint8_t *)calloc(bitmap_bytes, sizeof(*relocated_bytes));
    if (relocated_bytes == NULL)
        return false;

    bool valid = true;
    size_t consumed = 0u;
    while (consumed < image->base_relocation_size) {
        if ((size_t)image->base_relocation_size - consumed < 8u) {
            valid = false;
            break;
        }
        const uint32_t block_rva = image->base_relocation_rva + (uint32_t)consumed;
        const uint8_t *const block = staging + block_rva;
        const uint32_t page_rva = staging_read_u32(block);
        const uint32_t block_size = staging_read_u32(block + 4u);
        if (block_size < 8u || (block_size & 1u) != 0u ||
            block_size > image->base_relocation_size - consumed ||
            (page_rva & 0xFFFu) != 0u ||
            page_rva >= image->size_of_image) {
            valid = false;
            break;
        }
        const uint32_t entry_count = (block_size - 8u) / 2u;
        for (uint32_t i = 0u; i < entry_count; ++i) {
            const uint16_t entry = staging_read_u16(block + 8u + (size_t)i * 2u);
            const uint16_t type = (uint16_t)(entry >> 12);
            const uint32_t offset = (uint32_t)(entry & 0x0FFFu);
            if (type == 0u)
                continue; /* IMAGE_REL_BASED_ABSOLUTE padding. */
            if (type != 3u) {
                valid = false; /* Only IMAGE_REL_BASED_HIGHLOW is supported. */
                break;
            }
            const uint64_t target_rva64 = (uint64_t)page_rva + offset;
            if (target_rva64 > UINT32_MAX ||
                !image_rva_is_mapped(image, (uint32_t)target_rva64, 4u)) {
                valid = false;
                break;
            }
            const uint32_t target_rva = (uint32_t)target_rva64;
            for (uint32_t byte = 0u; byte < 4u; ++byte) {
                const size_t bit_index = (size_t)target_rva + byte;
                const uint8_t mask = (uint8_t)(1u << (bit_index & 7u));
                if ((relocated_bytes[bit_index >> 3u] & mask) != 0u) {
                    valid = false;
                    break;
                }
            }
            if (!valid)
                break;
            for (uint32_t byte = 0u; byte < 4u; ++byte) {
                const size_t bit_index = (size_t)target_rva + byte;
                relocated_bytes[bit_index >> 3u] |=
                    (uint8_t)(1u << (bit_index & 7u));
            }
            const uint32_t original = staging_read_u32(staging + target_rva);
            staging_write_u32(staging + target_rva, original + delta);
        }
        if (!valid)
            break;
        consumed += block_size;
    }

    free(relocated_bytes);
    return valid && consumed == image->base_relocation_size;
}

bool stronghold_pe32_map_image_at(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGuestMemory *memory,
    uint32_t load_base,
    StrongholdPe32Image *image)
{
    if (image == NULL)
        return false;
    memset(image, 0, sizeof(*image));

    if (file_data == NULL ||
        !range_fits(file_size, 0u, PE_DOS_HEADER_MIN_BYTES) ||
        read_u16(file_data) != 0x5A4Du)
        return false;

    const uint32_t nt_offset = read_u32(file_data + 0x3Cu);
    if (!range_fits(file_size, nt_offset, 4u + PE_COFF_HEADER_BYTES) ||
        read_u32(file_data + nt_offset) != 0x00004550u)
        return false;

    const size_t coff_offset = (size_t)nt_offset + 4u;
    const uint16_t machine = read_u16(file_data + coff_offset);
    const uint16_t section_count = read_u16(file_data + coff_offset + 2u);
    const uint16_t optional_size = read_u16(file_data + coff_offset + 16u);
    if (machine != STRONGHOLD_PE32_MACHINE_I386 ||
        section_count == 0u ||
        section_count > STRONGHOLD_PE32_MAX_SECTIONS ||
        optional_size < PE_OPTIONAL32_MIN_BYTES)
        return false;

    const size_t optional_offset = coff_offset + PE_COFF_HEADER_BYTES;
    if (!range_fits(file_size, optional_offset, optional_size) ||
        read_u16(file_data + optional_offset) != 0x010Bu)
        return false;

    const uint32_t entry_rva = read_u32(file_data + optional_offset + 16u);
    const uint32_t preferred_base = read_u32(file_data + optional_offset + 28u);
    const uint32_t section_alignment = read_u32(file_data + optional_offset + 32u);
    const uint32_t file_alignment = read_u32(file_data + optional_offset + 36u);
    const uint32_t size_of_image = read_u32(file_data + optional_offset + 56u);
    const uint32_t size_of_headers = read_u32(file_data + optional_offset + 60u);
    const uint16_t subsystem = read_u16(file_data + optional_offset + 68u);
    const uint32_t directory_count = read_u32(file_data + optional_offset + 92u);
    const uint32_t max_directories =
        (uint32_t)(optional_size - PE_OPTIONAL32_MIN_BYTES) / 8u;

    if (!is_power_of_two(section_alignment) ||
        !is_power_of_two(file_alignment) ||
        file_alignment < 512u || file_alignment > 65536u ||
        (section_alignment < 0x1000u &&
         section_alignment != file_alignment) ||
        size_of_image == 0u || size_of_headers == 0u ||
        size_of_headers > file_size || size_of_headers > size_of_image ||
        size_of_image % section_alignment != 0u ||
        size_of_headers % file_alignment != 0u ||
        (uint64_t)preferred_base + size_of_image > UINT64_C(0x100000000) ||
        (uint64_t)load_base + size_of_image > UINT64_C(0x100000000) ||
        (uint64_t)load_base + entry_rva > UINT32_MAX ||
        entry_rva >= size_of_image ||
        directory_count > max_directories)
        return false;

    const uint32_t export_rva = directory_count > PE_DIRECTORY_EXPORT
        ? read_u32(file_data + optional_offset + PE_OPTIONAL32_MIN_BYTES +
                   PE_DIRECTORY_EXPORT * 8u) : 0u;
    const uint32_t export_size = directory_count > PE_DIRECTORY_EXPORT
        ? read_u32(file_data + optional_offset + PE_OPTIONAL32_MIN_BYTES +
                   PE_DIRECTORY_EXPORT * 8u + 4u) : 0u;
    const uint32_t import_rva = directory_count > PE_DIRECTORY_IMPORT
        ? read_u32(file_data + optional_offset + PE_OPTIONAL32_MIN_BYTES +
                   PE_DIRECTORY_IMPORT * 8u) : 0u;
    const uint32_t import_size = directory_count > PE_DIRECTORY_IMPORT
        ? read_u32(file_data + optional_offset + PE_OPTIONAL32_MIN_BYTES +
                   PE_DIRECTORY_IMPORT * 8u + 4u) : 0u;
    const uint32_t reloc_rva = directory_count > PE_DIRECTORY_BASERELOC
        ? read_u32(file_data + optional_offset + PE_OPTIONAL32_MIN_BYTES +
                   PE_DIRECTORY_BASERELOC * 8u) : 0u;
    const uint32_t reloc_size = directory_count > PE_DIRECTORY_BASERELOC
        ? read_u32(file_data + optional_offset + PE_OPTIONAL32_MIN_BYTES +
                   PE_DIRECTORY_BASERELOC * 8u + 4u) : 0u;

    if ((export_rva == 0u) != (export_size == 0u) ||
        (export_size != 0u &&
         (export_size < PE_EXPORT_DIRECTORY_BYTES ||
          !((uint64_t)export_rva + export_size <= size_of_image))) ||
        (import_rva == 0u) != (import_size == 0u) ||
        (import_size != 0u &&
         (import_size < PE_IMPORT_DESCRIPTOR_BYTES ||
          (import_size % PE_IMPORT_DESCRIPTOR_BYTES) != 0u ||
          !((uint64_t)import_rva + import_size <= size_of_image))) ||
        (reloc_rva == 0u) != (reloc_size == 0u) ||
        (reloc_size != 0u &&
         !((uint64_t)reloc_rva + reloc_size <= size_of_image)) ||
        (load_base != preferred_base && reloc_size == 0u))
        return false;

    const size_t section_table_offset = optional_offset + optional_size;
    const size_t section_table_bytes =
        (size_t)section_count * PE_SECTION_HEADER_BYTES;
    if (!range_fits(file_size, section_table_offset, section_table_bytes) ||
        !range_fits(size_of_headers, section_table_offset, section_table_bytes))
        return false;

    StrongholdPe32Image parsed = { 0 };
    parsed.machine = machine;
    parsed.section_count = section_count;
    parsed.optional_header_size = optional_size;
    parsed.subsystem = subsystem;
    parsed.image_base = load_base;
    parsed.preferred_image_base = preferred_base;
    parsed.entry_point_rva = entry_rva;
    parsed.entry_point_va = load_base + entry_rva;
    parsed.section_alignment = section_alignment;
    parsed.file_alignment = file_alignment;
    parsed.size_of_image = size_of_image;
    parsed.size_of_headers = size_of_headers;
    parsed.export_directory_rva = export_rva;
    parsed.export_directory_size = export_size;
    parsed.import_directory_rva = import_rva;
    parsed.import_directory_size = import_size;
    parsed.base_relocation_rva = reloc_rva;
    parsed.base_relocation_size = reloc_size;

    bool entry_is_executable = false;
    for (uint16_t i = 0u; i < section_count; ++i) {
        const uint8_t *const raw =
            file_data + section_table_offset + (size_t)i * PE_SECTION_HEADER_BYTES;
        StrongholdPe32Section *const section = &parsed.sections[i];
        memcpy(section->name, raw, 8u);
        section->name[8] = '\0';
        section->virtual_size = read_u32(raw + 8u);
        section->virtual_address = read_u32(raw + 12u);
        section->raw_size = read_u32(raw + 16u);
        section->raw_offset = read_u32(raw + 20u);
        section->characteristics = read_u32(raw + 36u);
        section->mapped_size =
            section->virtual_size > section->raw_size
                ? section->virtual_size : section->raw_size;

        if (section->mapped_size == 0u ||
            section->virtual_address % section_alignment != 0u ||
            section->virtual_address < size_of_headers ||
            !image_rva_fits(&parsed, section->virtual_address,
                            section->mapped_size) ||
            (section->raw_size != 0u &&
             (section->raw_offset % file_alignment != 0u ||
              section->raw_offset < size_of_headers ||
              !range_fits(file_size, section->raw_offset, section->raw_size))))
            return false;

        if ((section->characteristics & PE_SCN_MEM_EXECUTE) != 0u &&
            section_has_rva(section, entry_rva, PE_SCN_MEM_EXECUTE))
            entry_is_executable = true;

        for (uint16_t j = 0u; j < i; ++j) {
            if (section_virtual_overlap(section, &parsed.sections[j]) ||
                section_raw_overlap(section, &parsed.sections[j]))
                return false;
        }
    }

    if (!entry_is_executable ||
        (export_rva != 0u &&
         !image_rva_is_mapped(&parsed, export_rva, export_size)) ||
        (import_rva != 0u &&
         !image_rva_is_mapped(&parsed, import_rva, import_size)) ||
        (reloc_rva != 0u &&
         !image_rva_is_mapped(&parsed, reloc_rva, reloc_size)) ||
        !stronghold_guest_memory_contains(
            memory, load_base, size_of_image))
        return false;

    const size_t image_memory_offset =
        (size_t)((uint64_t)load_base - (uint64_t)memory->guest_base);

    uint8_t *const staging = (uint8_t *)calloc(size_of_image, 1u);
    if (staging == NULL)
        return false;
    memcpy(staging, file_data, size_of_headers);
    for (uint16_t i = 0u; i < section_count; ++i) {
        const StrongholdPe32Section *const section = &parsed.sections[i];
        if (section->raw_size != 0u) {
            memcpy(staging + section->virtual_address,
                   file_data + section->raw_offset, section->raw_size);
        }
    }
    if (!apply_base_relocations(staging, &parsed, load_base)) {
        free(staging);
        return false;
    }

    memcpy(memory->bytes + image_memory_offset, staging, size_of_image);
    free(staging);
    *image = parsed;
    return true;
}

bool stronghold_pe32_map_image(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGuestMemory *memory,
    StrongholdPe32Image *image)
{
    if (file_data == NULL ||
        !range_fits(file_size, 0u, PE_DOS_HEADER_MIN_BYTES) ||
        read_u16(file_data) != 0x5A4Du)
        return false;
    const uint32_t nt_offset = read_u32(file_data + 0x3Cu);
    if (!range_fits(file_size, nt_offset, 4u + PE_COFF_HEADER_BYTES))
        return false;
    const size_t optional_offset = (size_t)nt_offset + 4u + PE_COFF_HEADER_BYTES;
    if (!range_fits(file_size, optional_offset, 32u))
        return false;
    const uint32_t preferred_base = read_u32(file_data + optional_offset + 28u);
    return stronghold_pe32_map_image_at(
        file_data, file_size, memory, preferred_base, image);
}

static bool walk_imports(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    StrongholdPe32Import *imports,
    size_t capacity,
    size_t *import_count)
{
    if (import_count == NULL || memory == NULL || image == NULL ||
        !stronghold_guest_memory_contains(
            memory, image->image_base, image->size_of_image))
        return false;
    *import_count = 0u;

    if (image->import_directory_rva == 0u &&
        image->import_directory_size == 0u)
        return true;
    if ((image->import_directory_rva & 3u) != 0u ||
        image->import_directory_size < PE_IMPORT_DESCRIPTOR_BYTES ||
        !image_rva_fits(image, image->import_directory_rva,
                        image->import_directory_size))
        return false;

    const uint32_t descriptor_count =
        image->import_directory_size / PE_IMPORT_DESCRIPTOR_BYTES;
    if (descriptor_count == 0u ||
        descriptor_count > PE_MAX_IMPORT_DESCRIPTORS)
        return false;

    bool found_terminator = false;
    for (uint32_t descriptor_index = 0u;
         descriptor_index < descriptor_count; ++descriptor_index) {
        const uint32_t descriptor_rva =
            image->import_directory_rva +
            descriptor_index * PE_IMPORT_DESCRIPTOR_BYTES;
        uint32_t original_thunk = 0u;
        uint32_t time_date_stamp = 0u;
        uint32_t forwarder_chain = 0u;
        uint32_t name_rva = 0u;
        uint32_t first_thunk = 0u;
        if (!read_image_u32(memory, image, descriptor_rva, &original_thunk) ||
            !read_image_u32(memory, image, descriptor_rva + 4u, &time_date_stamp) ||
            !read_image_u32(memory, image, descriptor_rva + 8u, &forwarder_chain) ||
            !read_image_u32(memory, image, descriptor_rva + 12u, &name_rva) ||
            !read_image_u32(memory, image, descriptor_rva + 16u, &first_thunk))
            return false;

        if (original_thunk == 0u && time_date_stamp == 0u &&
            forwarder_chain == 0u && name_rva == 0u && first_thunk == 0u) {
            found_terminator = true;
            break;
        }
        if (name_rva == 0u || first_thunk == 0u)
            return false;

        char module[STRONGHOLD_PE32_MODULE_NAME_BYTES];
        if (!read_image_string(memory, image, name_rva,
                               module, sizeof(module)))
            return false;

        const uint32_t lookup_rva =
            original_thunk != 0u ? original_thunk : first_thunk;
        /* PE32 IMAGE_THUNK_DATA and FirstThunk entries are DWORD-aligned.
         * Reject malformed tables before reading or exposing any IAT slot. */
        if ((lookup_rva & 3u) != 0u || (first_thunk & 3u) != 0u)
            return false;
        bool thunk_terminator = false;
        for (uint32_t thunk_index = 0u;
             thunk_index < PE_MAX_THUNKS_PER_DESCRIPTOR;
             ++thunk_index) {
            const uint64_t lookup_slot64 =
                (uint64_t)lookup_rva + (uint64_t)thunk_index * 4u;
            const uint64_t iat_slot64 =
                (uint64_t)first_thunk + (uint64_t)thunk_index * 4u;
            if (lookup_slot64 > UINT32_MAX || iat_slot64 > UINT32_MAX ||
                !image_rva_is_mapped(image, (uint32_t)lookup_slot64, 4u) ||
                !image_rva_is_mapped(image, (uint32_t)iat_slot64, 4u) ||
                (uint64_t)image->image_base + iat_slot64 > UINT32_MAX)
                return false;

            uint32_t thunk = 0u;
            if (!read_image_u32(memory, image, (uint32_t)lookup_slot64, &thunk))
                return false;
            if (thunk == 0u) {
                thunk_terminator = true;
                break;
            }

            StrongholdPe32Import item = { 0 };
            memcpy(item.module, module, sizeof(item.module));
            item.iat_guest_va =
                image->image_base + (uint32_t)iat_slot64;
            item.lookup_rva = (uint32_t)lookup_slot64;
            if ((thunk & PE_ORDINAL_FLAG32) != 0u) {
                if ((thunk & 0x7FFF0000u) != 0u)
                    return false;
                item.by_ordinal = true;
                item.ordinal = (uint16_t)(thunk & 0xFFFFu);
                if (item.ordinal == 0u)
                    return false;
            } else {
                uint16_t hint = 0u;
                if (thunk > UINT32_MAX - 2u ||
                    !read_image_u16(memory, image, thunk, &hint))
                    return false;
                (void)hint;
                if (!read_image_string(
                        memory, image, thunk + 2u,
                        item.name, sizeof(item.name)))
                    return false;
            }

            if (imports != NULL) {
                if (*import_count >= capacity)
                    return false;
                imports[*import_count] = item;
            }
            if (*import_count >= STRONGHOLD_PE32_MAX_IMPORTS)
                return false;
            ++(*import_count);
        }
        if (!thunk_terminator)
            return false;
    }

    if (!found_terminator)
        return false;
    return true;
}

bool stronghold_pe32_collect_imports(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    StrongholdPe32Import *imports,
    size_t capacity,
    size_t *import_count)
{
    if (import_count == NULL)
        return false;
    size_t required = 0u;
    if (!walk_imports(memory, image, NULL, 0u, &required))
        return false;
    *import_count = required;
    /* NULL requests a successful count-only pass, including nonempty imports. */
    if (imports == NULL)
        return true;
    if (capacity < required)
        return false;

    size_t written = 0u;
    if (!walk_imports(memory, image, imports, capacity, &written))
        return false;
    *import_count = written;
    return written == required;
}



typedef struct {
    uint32_t ordinal_base;
    uint32_t function_count;
    uint32_t name_count;
    uint32_t functions_rva;
    uint32_t names_rva;
    uint32_t ordinals_rva;
} StrongholdPe32ExportView;

static StrongholdPe32ExportResult read_export_view(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    StrongholdPe32ExportView *view)
{
    if (memory == NULL || image == NULL || view == NULL)
        return STRONGHOLD_PE32_EXPORT_INVALID;
    memset(view, 0, sizeof(*view));

    if (image->export_directory_rva == 0u &&
        image->export_directory_size == 0u)
        return STRONGHOLD_PE32_EXPORT_NOT_FOUND;
    if (image->export_directory_rva == 0u ||
        image->export_directory_size < PE_EXPORT_DIRECTORY_BYTES ||
        !image_rva_is_mapped(image, image->export_directory_rva,
                             PE_EXPORT_DIRECTORY_BYTES))
        return STRONGHOLD_PE32_EXPORT_INVALID;

    const uint32_t directory = image->export_directory_rva;
    uint32_t ordinal_base = 0u;
    uint32_t function_count = 0u;
    uint32_t name_count = 0u;
    uint32_t functions_rva = 0u;
    uint32_t names_rva = 0u;
    uint32_t ordinals_rva = 0u;
    if (!read_image_u32(memory, image, directory + 16u, &ordinal_base) ||
        !read_image_u32(memory, image, directory + 20u, &function_count) ||
        !read_image_u32(memory, image, directory + 24u, &name_count) ||
        !read_image_u32(memory, image, directory + 28u, &functions_rva) ||
        !read_image_u32(memory, image, directory + 32u, &names_rva) ||
        !read_image_u32(memory, image, directory + 36u, &ordinals_rva))
        return STRONGHOLD_PE32_EXPORT_INVALID;

    if (function_count > PE_MAX_EXPORT_ENTRIES ||
        name_count > function_count ||
        (uint64_t)ordinal_base + function_count >
            (uint64_t)UINT32_MAX + UINT64_C(1))
        return STRONGHOLD_PE32_EXPORT_INVALID;
    if (function_count == 0u)
        return name_count == 0u
            ? STRONGHOLD_PE32_EXPORT_NOT_FOUND
            : STRONGHOLD_PE32_EXPORT_INVALID;
    if (functions_rva == 0u ||
        !image_rva_is_mapped(image, functions_rva,
                             (size_t)function_count * sizeof(uint32_t)))
        return STRONGHOLD_PE32_EXPORT_INVALID;
    if (name_count != 0u &&
        (names_rva == 0u || ordinals_rva == 0u ||
         !image_rva_is_mapped(image, names_rva,
                              (size_t)name_count * sizeof(uint32_t)) ||
         !image_rva_is_mapped(image, ordinals_rva,
                              (size_t)name_count * sizeof(uint16_t))))
        return STRONGHOLD_PE32_EXPORT_INVALID;

    view->ordinal_base = ordinal_base;
    view->function_count = function_count;
    view->name_count = name_count;
    view->functions_rva = functions_rva;
    view->names_rva = names_rva;
    view->ordinals_rva = ordinals_rva;
    return STRONGHOLD_PE32_EXPORT_FOUND;
}

static StrongholdPe32ExportResult resolve_export_index(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    const StrongholdPe32ExportView *view,
    uint32_t index,
    uint32_t *function_guest_va)
{
    if (function_guest_va != NULL)
        *function_guest_va = 0u;
    if (memory == NULL || image == NULL || view == NULL ||
        function_guest_va == NULL || index >= view->function_count)
        return STRONGHOLD_PE32_EXPORT_INVALID;

    const uint64_t slot_rva64 =
        (uint64_t)view->functions_rva + (uint64_t)index * 4u;
    if (slot_rva64 > UINT32_MAX)
        return STRONGHOLD_PE32_EXPORT_INVALID;
    uint32_t function_rva = 0u;
    if (!read_image_u32(memory, image, (uint32_t)slot_rva64,
                        &function_rva))
        return STRONGHOLD_PE32_EXPORT_INVALID;
    if (function_rva == 0u)
        return STRONGHOLD_PE32_EXPORT_NOT_FOUND;

    const uint64_t export_end =
        (uint64_t)image->export_directory_rva +
        image->export_directory_size;
    if ((uint64_t)function_rva >= image->export_directory_rva &&
        (uint64_t)function_rva < export_end)
        return STRONGHOLD_PE32_EXPORT_FORWARDED;
    if (!image_rva_is_mapped(image, function_rva, 1u) ||
        (uint64_t)image->image_base + function_rva > UINT32_MAX)
        return STRONGHOLD_PE32_EXPORT_INVALID;

    *function_guest_va = image->image_base + function_rva;
    return STRONGHOLD_PE32_EXPORT_FOUND;
}

StrongholdPe32ExportResult stronghold_pe32_find_export_by_name(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    const char *name,
    uint32_t *function_guest_va)
{
    if (function_guest_va != NULL)
        *function_guest_va = 0u;
    if (memory == NULL || image == NULL || name == NULL ||
        function_guest_va == NULL || name[0] == '\0' ||
        strlen(name) >= STRONGHOLD_PE32_SYMBOL_NAME_BYTES)
        return STRONGHOLD_PE32_EXPORT_INVALID;

    StrongholdPe32ExportView view;
    const StrongholdPe32ExportResult view_result =
        read_export_view(memory, image, &view);
    if (view_result != STRONGHOLD_PE32_EXPORT_FOUND)
        return view_result;

    for (uint32_t i = 0u; i < view.name_count; ++i) {
        const uint64_t name_slot64 =
            (uint64_t)view.names_rva + (uint64_t)i * 4u;
        const uint64_t ordinal_slot64 =
            (uint64_t)view.ordinals_rva + (uint64_t)i * 2u;
        if (name_slot64 > UINT32_MAX || ordinal_slot64 > UINT32_MAX)
            return STRONGHOLD_PE32_EXPORT_INVALID;

        uint32_t name_rva = 0u;
        uint16_t function_index = 0u;
        if (!read_image_u32(memory, image, (uint32_t)name_slot64,
                            &name_rva) ||
            !read_image_u16(memory, image, (uint32_t)ordinal_slot64,
                            &function_index) ||
            function_index >= view.function_count)
            return STRONGHOLD_PE32_EXPORT_INVALID;

        char candidate[STRONGHOLD_PE32_SYMBOL_NAME_BYTES];
        if (!read_image_string(memory, image, name_rva,
                               candidate, sizeof(candidate)))
            return STRONGHOLD_PE32_EXPORT_INVALID;
        if (strcmp(candidate, name) == 0)
            return resolve_export_index(memory, image, &view,
                                         function_index,
                                         function_guest_va);
    }
    return STRONGHOLD_PE32_EXPORT_NOT_FOUND;
}

StrongholdPe32ExportResult stronghold_pe32_find_export_by_ordinal(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    uint32_t ordinal,
    uint32_t *function_guest_va)
{
    if (function_guest_va != NULL)
        *function_guest_va = 0u;
    if (memory == NULL || image == NULL || function_guest_va == NULL)
        return STRONGHOLD_PE32_EXPORT_INVALID;

    StrongholdPe32ExportView view;
    const StrongholdPe32ExportResult view_result =
        read_export_view(memory, image, &view);
    if (view_result != STRONGHOLD_PE32_EXPORT_FOUND)
        return view_result;
    if (ordinal < view.ordinal_base)
        return STRONGHOLD_PE32_EXPORT_NOT_FOUND;
    const uint32_t index = ordinal - view.ordinal_base;
    if (index >= view.function_count)
        return STRONGHOLD_PE32_EXPORT_NOT_FOUND;
    return resolve_export_index(memory, image, &view,
                                 index, function_guest_va);
}

bool stronghold_pe32_get_image_range(
    const uint8_t *file_data, size_t file_size,
    uint32_t *preferred_base, uint32_t *size_of_image)
{
    if (file_data == NULL || preferred_base == NULL || size_of_image == NULL ||
        !range_fits(file_size, 0u, PE_DOS_HEADER_MIN_BYTES) ||
        read_u16(file_data) != 0x5A4Du)
        return false;

    const uint32_t nt_offset = read_u32(file_data + 0x3Cu);
    if (!range_fits(file_size, nt_offset, 4u + PE_COFF_HEADER_BYTES) ||
        read_u32(file_data + nt_offset) != 0x00004550u)
        return false;

    const size_t coff_offset = (size_t)nt_offset + 4u;
    const uint16_t machine = read_u16(file_data + coff_offset);
    const uint16_t section_count = read_u16(file_data + coff_offset + 2u);
    const uint16_t optional_size = read_u16(file_data + coff_offset + 16u);
    if (machine != STRONGHOLD_PE32_MACHINE_I386 || section_count == 0u ||
        section_count > STRONGHOLD_PE32_MAX_SECTIONS ||
        optional_size < PE_OPTIONAL32_MIN_BYTES)
        return false;

    const size_t optional_offset = coff_offset + PE_COFF_HEADER_BYTES;
    if (!range_fits(file_size, optional_offset, optional_size) ||
        read_u16(file_data + optional_offset) != 0x010Bu)
        return false;

    const uint32_t base = read_u32(file_data + optional_offset + 28u);
    const uint32_t image_size = read_u32(file_data + optional_offset + 56u);
    const uint32_t headers_size = read_u32(file_data + optional_offset + 60u);
    const uint32_t section_alignment = read_u32(file_data + optional_offset + 32u);
    const uint32_t file_alignment = read_u32(file_data + optional_offset + 36u);
    const size_t section_table = optional_offset + optional_size;
    const size_t section_table_size =
        (size_t)section_count * PE_SECTION_HEADER_BYTES;

    if (!is_power_of_two(section_alignment) || !is_power_of_two(file_alignment) ||
        image_size == 0u || headers_size == 0u ||
        headers_size > file_size || headers_size > image_size ||
        image_size % section_alignment != 0u ||
        !range_fits(file_size, section_table, section_table_size) ||
        !range_fits(headers_size, section_table, section_table_size) ||
        (uint64_t)base + image_size > UINT64_C(0x100000000))
        return false;

    *preferred_base = base;
    *size_of_image = image_size;
    return true;
}


bool stronghold_pe32_map_image_reserved(
    const uint8_t *file_data, size_t file_size,
    StrongholdGuestMemory *memory,
    StrongholdGuestAddressSpace *address_space,
    StrongholdPe32Image *image)
{
    uint32_t preferred_base = 0u;
    uint32_t image_size = 0u;
    if (memory == NULL || address_space == NULL || image == NULL ||
        !stronghold_pe32_get_image_range(
            file_data, file_size, &preferred_base, &image_size) ||
        !stronghold_guest_memory_contains(
            memory, preferred_base, image_size) ||
        !stronghold_guest_address_space_reserve(
            address_space, preferred_base, image_size,
            STRONGHOLD_GUEST_REGION_HD_IMAGE))
        return false;

    if (!stronghold_pe32_map_image(
            file_data, file_size, memory, image)) {
        (void)stronghold_guest_address_space_release(
            address_space, preferred_base, image_size,
            STRONGHOLD_GUEST_REGION_HD_IMAGE);
        return false;
    }
    return true;
}
