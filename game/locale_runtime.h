#ifndef STRONGHOLD_LOCALE_RUNTIME_H
#define STRONGHOLD_LOCALE_RUNTIME_H

#include "tex_reader.h"

typedef struct {
    uint8_t *owned_bytes;
    size_t byte_count;
    StrongholdTexFile tex;
    uint32_t cyrillic_records;
    uint32_t empty_records;
    bool open;
} StrongholdLocaleRuntime;

/*
 * Takes ownership of bytes only on success. The little-endian TEX source
 * buffer (native UTF-16LE or CP1251 widened into UTF-16 words) and its index
 * remain resident until close; lookup performs no allocation.
 */
bool stronghold_locale_open_owned(
    StrongholdLocaleRuntime *runtime, uint8_t *bytes, size_t byte_count);
void stronghold_locale_close(StrongholdLocaleRuntime *runtime);

uint32_t stronghold_locale_record_count(const StrongholdLocaleRuntime *runtime);
uint32_t stronghold_locale_cyrillic_record_count(const StrongholdLocaleRuntime *runtime);
uint32_t stronghold_locale_empty_record_count(const StrongholdLocaleRuntime *runtime);
uint32_t stronghold_locale_section_record_count(
    const StrongholdLocaleRuntime *runtime, uint16_t section);

bool stronghold_locale_get_utf8(
    const StrongholdLocaleRuntime *runtime,
    uint16_t section,
    uint32_t index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

bool stronghold_locale_has_cyrillic(
    const StrongholdLocaleRuntime *runtime,
    uint16_t section,
    uint32_t index);

#endif
