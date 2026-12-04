#include "locale_catalog.h"

#include <string.h>

enum {
    SHLC_DIRECTORY_OFFSET = STRONGHOLD_LOCALE_HEADER_BYTES
};

static uint16_t read_u16_be(const uint8_t *bytes)
{
    return (uint16_t)(((uint16_t)bytes[0] << 8) | (uint16_t)bytes[1]);
}

static uint32_t read_u32_be(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 24) |
           ((uint32_t)bytes[1] << 16) |
           ((uint32_t)bytes[2] << 8) |
           (uint32_t)bytes[3];
}

static uint32_t locale_crc32(const uint8_t *bytes, size_t length)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < length; ++i) {
        crc ^= bytes[i];
        for (uint32_t bit = 0u; bit < 8u; ++bit) {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static bool is_utf8_continuation(uint8_t byte)
{
    return (byte & 0xC0u) == 0x80u;
}

static bool valid_utf8(const uint8_t *bytes, size_t length)
{
    size_t index = 0u;
    while (index < length) {
        const uint8_t first = bytes[index];
        if (first <= 0x7Fu) {
            if (first < 0x20u && first != '\n' && first != '\r' && first != '\t')
                return false;
            ++index;
            continue;
        }
        if (first >= 0xC2u && first <= 0xDFu) {
            if (length - index < 2u || !is_utf8_continuation(bytes[index + 1u]))
                return false;
            index += 2u;
            continue;
        }
        if (first >= 0xE0u && first <= 0xEFu) {
            if (length - index < 3u ||
                !is_utf8_continuation(bytes[index + 1u]) ||
                !is_utf8_continuation(bytes[index + 2u]))
                return false;
            if ((first == 0xE0u && bytes[index + 1u] < 0xA0u) ||
                (first == 0xEDu && bytes[index + 1u] >= 0xA0u))
                return false;
            index += 3u;
            continue;
        }
        if (first >= 0xF0u && first <= 0xF4u) {
            if (length - index < 4u ||
                !is_utf8_continuation(bytes[index + 1u]) ||
                !is_utf8_continuation(bytes[index + 2u]) ||
                !is_utf8_continuation(bytes[index + 3u]))
                return false;
            if ((first == 0xF0u && bytes[index + 1u] < 0x90u) ||
                (first == 0xF4u && bytes[index + 1u] >= 0x90u))
                return false;
            index += 4u;
            continue;
        }
        return false;
    }
    return true;
}

bool stronghold_locale_catalog_open(
    StrongholdLocaleCatalog *catalog,
    const uint8_t *file_data,
    size_t file_size)
{
    if (catalog == NULL)
        return false;
    *catalog = (StrongholdLocaleCatalog){ 0 };

    if (file_data == NULL ||
        file_size < STRONGHOLD_LOCALE_HEADER_BYTES ||
        file_size > STRONGHOLD_LOCALE_MAX_FILE_BYTES ||
        memcmp(file_data, "SHLC", 4u) != 0 ||
        read_u16_be(file_data + 4u) != STRONGHOLD_LOCALE_VERSION ||
        read_u16_be(file_data + 6u) != STRONGHOLD_LOCALE_HEADER_BYTES)
        return false;

    const uint32_t entry_count = read_u32_be(file_data + 8u);
    const uint32_t directory_offset = read_u32_be(file_data + 12u);
    const uint32_t payload_offset = read_u32_be(file_data + 16u);
    const uint32_t payload_bytes = read_u32_be(file_data + 20u);
    const uint32_t expected_crc = read_u32_be(file_data + 24u);
    const uint32_t reserved = read_u32_be(file_data + 28u);

    if (entry_count == 0u ||
        directory_offset != SHLC_DIRECTORY_OFFSET ||
        reserved != 0u)
        return false;

    if ((size_t)entry_count >
        (file_size - STRONGHOLD_LOCALE_HEADER_BYTES) /
            STRONGHOLD_LOCALE_DIRECTORY_ENTRY_BYTES)
        return false;

    const size_t directory_bytes =
        (size_t)entry_count * STRONGHOLD_LOCALE_DIRECTORY_ENTRY_BYTES;
    if (directory_bytes > file_size - directory_offset ||
        payload_offset != directory_offset + directory_bytes ||
        payload_offset > file_size ||
        payload_bytes != file_size - payload_offset)
        return false;

    if (locale_crc32(file_data + directory_offset,
                     file_size - directory_offset) != expected_crc)
        return false;

    uint32_t previous_key = 0u;
    size_t expected_string_offset = 0u;
    for (uint32_t index = 0u; index < entry_count; ++index) {
        const size_t entry_offset = (size_t)directory_offset +
            (size_t)index * STRONGHOLD_LOCALE_DIRECTORY_ENTRY_BYTES;
        const uint32_t key = read_u32_be(file_data + entry_offset);
        const uint32_t string_offset = read_u32_be(file_data + entry_offset + 4u);
        const uint32_t string_bytes = read_u32_be(file_data + entry_offset + 8u);

        if ((index != 0u && key <= previous_key) ||
            string_bytes == 0u ||
            (size_t)string_offset != expected_string_offset ||
            (size_t)string_offset >= payload_bytes ||
            (size_t)string_bytes > payload_bytes - (size_t)string_offset - 1u)
            return false;

        const uint8_t *const string_data =
            file_data + payload_offset + string_offset;
        if (string_data[string_bytes] != 0u ||
            !valid_utf8(string_data, string_bytes))
            return false;

        expected_string_offset += (size_t)string_bytes + 1u;
        previous_key = key;
    }
    if (expected_string_offset != payload_bytes)
        return false;

    catalog->bytes = file_data;
    catalog->file_size = file_size;
    catalog->entry_count = entry_count;
    catalog->directory_offset = directory_offset;
    catalog->payload_offset = payload_offset;
    catalog->payload_bytes = payload_bytes;
    return true;
}

void stronghold_locale_catalog_close(StrongholdLocaleCatalog *catalog)
{
    if (catalog != NULL)
        *catalog = (StrongholdLocaleCatalog){ 0 };
}

const char *stronghold_locale_catalog_get(
    const StrongholdLocaleCatalog *catalog,
    uint32_t key)
{
    if (catalog == NULL || catalog->bytes == NULL || catalog->entry_count == 0u)
        return NULL;

    uint32_t low = 0u;
    uint32_t high = catalog->entry_count;
    while (low < high) {
        const uint32_t middle = low + (high - low) / 2u;
        const size_t offset = (size_t)catalog->directory_offset +
            (size_t)middle * STRONGHOLD_LOCALE_DIRECTORY_ENTRY_BYTES;
        const uint32_t candidate = read_u32_be(catalog->bytes + offset);
        if (candidate < key)
            low = middle + 1u;
        else
            high = middle;
    }

    if (low >= catalog->entry_count)
        return NULL;

    const size_t offset = (size_t)catalog->directory_offset +
        (size_t)low * STRONGHOLD_LOCALE_DIRECTORY_ENTRY_BYTES;
    if (read_u32_be(catalog->bytes + offset) != key)
        return NULL;

    const uint32_t payload_index = read_u32_be(catalog->bytes + offset + 4u);
    if (payload_index >= catalog->payload_bytes)
        return NULL;
    return (const char *)(catalog->bytes + catalog->payload_offset + payload_index);
}

uint32_t stronghold_locale_catalog_count(const StrongholdLocaleCatalog *catalog)
{
    return catalog != NULL && catalog->bytes != NULL
        ? catalog->entry_count : 0u;
}
