#include "localization_runtime.h"

#include <stdlib.h>

#include "platform_file.h"

enum {
    LOCALIZATION_TEX_MAX_BYTES = 512 * 1024,
    LOCALIZATION_MLB_MAX_BYTES = 256 * 1024
};

bool stronghold_runtime_localization_open(
    StrongholdRuntimeLocalization *runtime)
{
    if (runtime == NULL)
        return false;
    *runtime = (StrongholdRuntimeLocalization){0};

    runtime->tex_bytes = stronghold_platform_read_file(
        "game:/data/sh.tex",
        LOCALIZATION_TEX_MAX_BYTES,
        &runtime->tex_byte_count);
    if (runtime->tex_bytes == NULL)
        goto fail;

    runtime->mlb_bytes = stronghold_platform_read_file(
        "game:/data/stronghold.mlb",
        LOCALIZATION_MLB_MAX_BYTES,
        &runtime->mlb_byte_count);
    if (runtime->mlb_bytes == NULL)
        goto fail;

    if (stronghold_localization_open(
            runtime->tex_bytes, runtime->tex_byte_count,
            runtime->mlb_bytes, runtime->mlb_byte_count,
            &runtime->localization) != STRONGHOLD_LOCALIZATION_OK)
        goto fail;

    if (!stronghold_localization_audit(
            &runtime->localization, &runtime->audit))
        goto fail;

    runtime->ready = true;
    return true;

fail:
    stronghold_runtime_localization_close(runtime);
    return false;
}

void stronghold_runtime_localization_close(
    StrongholdRuntimeLocalization *runtime)
{
    if (runtime == NULL)
        return;
    stronghold_localization_close(&runtime->localization);
    free(runtime->tex_bytes);
    free(runtime->mlb_bytes);
    *runtime = (StrongholdRuntimeLocalization){0};
}
