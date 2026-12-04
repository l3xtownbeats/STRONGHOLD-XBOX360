#include "locale_catalog.h"

#include <limits.h>
#include <string.h>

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

uint32_t stronghold_locale_crc32(const uint8_t *data, size_t byte_count)
{
    if (data == NULL && byte_count != 0u)
        return 0u;

    uint32_t crc = UINT32_MAX;
    for (size_t i = 0u; i < byte_count; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0u; bit < 8u; ++bit) {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static bool valid_utf8_translation(const uint8_t *text, size_t byte_count)
{
    size_t offset = 0u;
    while (offset < byte_count) {
        const uint8_t first = text[offset];
        uint32_t codepoint = 0u;
        size_t sequence_bytes = 0u;

        if (first <= 0x7Fu) {
            codepoint = first;
            sequence_bytes = 1u;
        } else if (first >= 0xC2u && first <= 0xDFu) {
            codepoint = (uint32_t)(first & 0x1Fu);
            sequence_bytes = 2u;
        } else if (first >= 0xE0u && first <= 0xEFu) {
            codepoint = (uint32_t)(first & 0x0Fu);
            sequence_bytes = 3u;
        } else if (first >= 0xF0u && first <= 0xF4u) {
            codepoint = (uint32_t)(first & 0x07u);
            sequence_bytes = 4u;
        } else {
            return false;
        }

        if (sequence_bytes > byte_count - offset)
            return false;
        for (size_t i = 1u; i < sequence_bytes; ++i) {
            const uint8_t continuation = text[offset + i];
            if ((continuation & 0xC0u) != 0x80u)
                return false;
            codepoint = (codepoint << 6) | (uint32_t)(continuation & 0x3Fu);
        }

        if ((sequence_bytes == 2u && codepoint < 0x80u) ||
            (sequence_bytes == 3u && codepoint < 0x800u) ||
            (sequence_bytes == 4u && codepoint < 0x10000u) ||
            codepoint > 0x10FFFFu ||
            (codepoint >= 0xD800u && codepoint <= 0xDFFFu) ||
            codepoint == 0xFFFDu ||
            (codepoint < 0x20u && codepoint != 0x09u &&
             codepoint != 0x0Au && codepoint != 0x0Du)) {
            return false;
        }

        offset += sequence_bytes;
    }
    return true;
}

static bool read_entry(
    const StrongholdLocaleCatalog *catalog,
    uint32_t index,
    uint32_t *key,
    uint32_t *payload_relative_offset,
    uint32_t *text_bytes)
{
    if (catalog == NULL || catalog->image == NULL || index >= catalog->entry_count)
        return false;

    const uint64_t entry_offset =
        (uint64_t)catalog->directory_offset +
        (uint64_t)index * STRONGHOLD_SHLC_ENTRY_BYTES;
    if (entry_offset > catalog->image_bytes ||
        catalog->image_bytes - (size_t)entry_offset < STRONGHOLD_SHLC_ENTRY_BYTES)
        return false;

    const uint8_t *entry = catalog->image + (size_t)entry_offset;
    if (key != NULL)
        *key = read_u32_be(entry);
    if (payload_relative_offset != NULL)
        *payload_relative_offset = read_u32_be(entry + 4u);
    if (text_bytes != NULL)
        *text_bytes = read_u32_be(entry + 8u);
    return true;
}

StrongholdShlcStatus stronghold_locale_catalog_open(
    const uint8_t *image,
    size_t image_bytes,
    StrongholdLocaleCatalog *catalog)
{
    if (image == NULL || catalog == NULL)
        return STRONGHOLD_SHLC_INVALID_ARGUMENT;
    *catalog = (StrongholdLocaleCatalog){0};

    if (image_bytes < STRONGHOLD_SHLC_HEADER_BYTES)
        return STRONGHOLD_SHLC_FILE_TOO_SMALL;
    if (image_bytes > STRONGHOLD_SHLC_MAX_FILE_BYTES)
        return STRONGHOLD_SHLC_FILE_TOO_LARGE;
    if (memcmp(image, "SHLC", 4u) != 0)
        return STRONGHOLD_SHLC_BAD_MAGIC;

    const uint16_t version = read_u16_be(image + 4u);
    const uint16_t header_bytes = read_u16_be(image + 6u);
    if (version != 1u)
        return STRONGHOLD_SHLC_UNSUPPORTED_VERSION;
    if (header_bytes != STRONGHOLD_SHLC_HEADER_BYTES)
        return STRONGHOLD_SHLC_INVALID_HEADER;

    const uint32_t entry_count = read_u32_be(image + 8u);
    const uint32_t directory_offset = read_u32_be(image + 12u);
    const uint32_t payload_offset = read_u32_be(image + 16u);
    const uint32_t payload_bytes = read_u32_be(image + 20u);
    const uint32_t expected_crc = read_u32_be(image + 24u);
    const uint32_t reserved = read_u32_be(image + 28u);

    if (reserved != 0u || directory_offset != header_bytes ||
        entry_count == 0u ||
        (uint64_t)entry_count * STRONGHOLD_SHLC_ENTRY_BYTES > UINT32_MAX)
        return STRONGHOLD_SHLC_INVALID_HEADER;

    const uint64_t directory_end =
        (uint64_t)directory_offset +
        (uint64_t)entry_count * STRONGHOLD_SHLC_ENTRY_BYTES;
    const uint64_t payload_end = (uint64_t)payload_offset + payload_bytes;
    if (directory_end != payload_offset || payload_end != image_bytes ||
        directory_end > image_bytes || payload_offset > image_bytes)
        return STRONGHOLD_SHLC_INVALID_DIRECTORY;

    const size_t crc_offset = (size_t)directory_offset;
    const size_t crc_bytes = image_bytes - crc_offset;
    if (stronghold_locale_crc32(image + crc_offset, crc_bytes) != expected_crc)
        return STRONGHOLD_SHLC_CRC_MISMATCH;

    StrongholdLocaleCatalog candidate = {
        .image = image,
        .image_bytes = image_bytes,
        .entry_count = entry_count,
        .directory_offset = directory_offset,
        .payload_offset = payload_offset,
        .payload_bytes = payload_bytes
    };

    uint32_t previous_key = 0u;
    uint32_t expected_payload_offset = 0u;
    for (uint32_t i = 0u; i < entry_count; ++i) {
        uint32_t key = 0u;
        uint32_t relative_offset = 0u;
        uint32_t text_bytes = 0u;
        if (!read_entry(&candidate, i, &key, &relative_offset, &text_bytes))
            return STRONGHOLD_SHLC_INVALID_DIRECTORY;
        if ((i != 0u && key <= previous_key) ||
            relative_offset != expected_payload_offset ||
            relative_offset > payload_bytes ||
            text_bytes == 0u ||
            (uint64_t)relative_offset + text_bytes >= payload_bytes)
            return STRONGHOLD_SHLC_INVALID_PAYLOAD;

        const uint8_t *text =
            image + payload_offset + relative_offset;
        if (text[text_bytes] != 0u)
            return STRONGHOLD_SHLC_INVALID_PAYLOAD;
        if (!valid_utf8_translation(text, text_bytes))
            return STRONGHOLD_SHLC_INVALID_UTF8;
        expected_payload_offset += text_bytes + 1u;
        previous_key = key;
    }
    if (expected_payload_offset != payload_bytes)
        return STRONGHOLD_SHLC_INVALID_PAYLOAD;

    *catalog = candidate;
    return STRONGHOLD_SHLC_OK;
}

bool stronghold_locale_catalog_get(
    const StrongholdLocaleCatalog *catalog,
    uint32_t key,
    const char **text,
    size_t *text_bytes)
{
    if (catalog == NULL || catalog->image == NULL || text == NULL ||
        text_bytes == NULL)
        return false;

    uint32_t low = 0u;
    uint32_t high = catalog->entry_count;
    while (low < high) {
        const uint32_t middle = low + (high - low) / 2u;
        uint32_t current_key = 0u;
        uint32_t relative_offset = 0u;
        uint32_t current_bytes = 0u;
        if (!read_entry(catalog, middle, &current_key, &relative_offset, &current_bytes))
            return false;
        if (current_key < key) {
            low = middle + 1u;
        } else if (current_key > key) {
            high = middle;
        } else {
            if (relative_offset > catalog->payload_bytes ||
                (uint64_t)relative_offset + current_bytes >= catalog->payload_bytes)
                return false;
            *text = (const char *)(catalog->image +
                catalog->payload_offset + relative_offset);
            *text_bytes = current_bytes;
            return true;
        }
    }
    return false;
}
