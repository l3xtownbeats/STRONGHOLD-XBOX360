#include "text_encoding.h"

#include <string.h>

static uint16_t read_u16_le(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8));
}

static bool valid_utf16le(const uint8_t *text, uint32_t code_units)
{
    if (text == NULL && code_units != 0u)
        return false;
    for (uint32_t index = 0u; index < code_units; ++index) {
        const uint16_t unit = read_u16_le(text + (size_t)index * 2u);
        if (unit >= 0xD800u && unit <= 0xDBFFu) {
            if (index + 1u >= code_units)
                return false;
            const uint16_t low = read_u16_le(text + (size_t)(index + 1u) * 2u);
            if (low < 0xDC00u || low > 0xDFFFu)
                return false;
            ++index;
        } else if (unit >= 0xDC00u && unit <= 0xDFFFu) {
            return false;
        }
    }
    return true;
}

bool stronghold_utf16le_has_cyrillic(const uint8_t *text, uint32_t code_units)
{
    if (!valid_utf16le(text, code_units))
        return false;
    for (uint32_t index = 0u; index < code_units; ++index) {
        const uint16_t unit = read_u16_le(text + (size_t)index * 2u);
        if ((unit >= 0x0400u && unit <= 0x052Fu) ||
            (unit >= 0xA640u && unit <= 0xA69Fu))
            return true;
        if (unit >= 0xD800u && unit <= 0xDBFFu)
            ++index;
    }
    return false;
}

static bool append_utf8(
    char *output, size_t capacity, size_t *used, uint32_t codepoint)
{
    uint8_t encoded[4];
    size_t count = 0u;

    if (codepoint == 0u || codepoint > 0x10FFFFu ||
        (codepoint >= 0xD800u && codepoint <= 0xDFFFu))
        return false;

    if (codepoint <= 0x7Fu) {
        encoded[0] = (uint8_t)codepoint;
        count = 1u;
    } else if (codepoint <= 0x7FFu) {
        encoded[0] = (uint8_t)(0xC0u | (codepoint >> 6));
        encoded[1] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 2u;
    } else if (codepoint <= 0xFFFFu) {
        encoded[0] = (uint8_t)(0xE0u | (codepoint >> 12));
        encoded[1] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        encoded[2] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 3u;
    } else {
        encoded[0] = (uint8_t)(0xF0u | (codepoint >> 18));
        encoded[1] = (uint8_t)(0x80u | ((codepoint >> 12) & 0x3Fu));
        encoded[2] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        encoded[3] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 4u;
    }

    if (*used >= capacity || count > capacity - *used - 1u)
        return false;
    memcpy(output + *used, encoded, count);
    *used += count;
    output[*used] = '\0';
    return true;
}

bool stronghold_utf16le_to_utf8(
    const uint8_t *text,
    uint32_t code_units,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (output == NULL || output_capacity == 0u ||
        !valid_utf16le(text, code_units))
        return false;

    output[0] = '\0';
    size_t used = 0u;
    for (uint32_t index = 0u; index < code_units; ++index) {
        const uint16_t first = read_u16_le(text + (size_t)index * 2u);
        uint32_t codepoint = first;
        if (first >= 0xD800u && first <= 0xDBFFu) {
            const uint16_t second = read_u16_le(text + (size_t)(index + 1u) * 2u);
            codepoint = 0x10000u +
                (((uint32_t)first - 0xD800u) << 10) +
                ((uint32_t)second - 0xDC00u);
            ++index;
        }
        if (!append_utf8(output, output_capacity, &used, codepoint)) {
            output[0] = '\0';
            return false;
        }
    }
    if (written_bytes != NULL)
        *written_bytes = used;
    return true;
}
