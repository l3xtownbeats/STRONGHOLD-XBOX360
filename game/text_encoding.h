#ifndef STRONGHOLD_TEXT_ENCODING_H
#define STRONGHOLD_TEXT_ENCODING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Strict byte-wise UTF-16LE decoding; input is never host-endian cast. */
bool stronghold_utf16le_has_cyrillic(const uint8_t *text, uint32_t code_units);
bool stronghold_utf16le_to_utf8(
    const uint8_t *text,
    uint32_t code_units,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

#endif
