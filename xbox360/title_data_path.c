#include "title_data_path.h"

#include <string.h>

enum {
    STRONGHOLD_TITLE_PATH_MAX_BYTES = 512
};

static char ascii_lower(char value)
{
    if (value >= 'A' && value <= 'Z')
        return (char)(value + ('a' - 'A'));
    return value;
}

static bool prefix_equal_ascii_ci(
    const char *value,
    const char *prefix,
    size_t length)
{
    for (size_t i = 0u; i < length; ++i) {
        if (ascii_lower(value[i]) != ascii_lower(prefix[i]))
            return false;
    }
    return true;
}

bool stronghold_platform_normalize_title_path(
    const char *source,
    char *destination,
    size_t destination_capacity)
{
    static const char legacy_prefix[] = "game:\\data";
    static const char mapped_prefix[] = "game:\\GameData";
    enum {
        LEGACY_PREFIX_BYTES = sizeof(legacy_prefix) - 1u,
        MAPPED_PREFIX_BYTES = sizeof(mapped_prefix) - 1u
    };

    if (source == NULL || destination == NULL || destination_capacity == 0u)
        return false;

    const size_t source_length = strlen(source);
    if (source_length == 0u)
        return false;

    char normalized[STRONGHOLD_TITLE_PATH_MAX_BYTES];
    if (source_length >= sizeof(normalized))
        return false;

    for (size_t i = 0u; i < source_length; ++i) {
        normalized[i] = source[i] == '/' ? '\\' : source[i];
    }
    normalized[source_length] = '\0';

    const bool legacy_root =
        source_length >= LEGACY_PREFIX_BYTES &&
        prefix_equal_ascii_ci(
            normalized, legacy_prefix, LEGACY_PREFIX_BYTES) &&
        (source_length == LEGACY_PREFIX_BYTES ||
         normalized[LEGACY_PREFIX_BYTES] == '\\');

    const size_t output_length = legacy_root
        ? MAPPED_PREFIX_BYTES + source_length - LEGACY_PREFIX_BYTES
        : source_length;
    if (output_length + 1u > destination_capacity)
        return false;

    if (legacy_root) {
        memcpy(destination, mapped_prefix, MAPPED_PREFIX_BYTES);
        memcpy(
            destination + MAPPED_PREFIX_BYTES,
            normalized + LEGACY_PREFIX_BYTES,
            source_length - LEGACY_PREFIX_BYTES + 1u);
    } else {
        memcpy(destination, normalized, source_length + 1u);
    }
    return true;
}
