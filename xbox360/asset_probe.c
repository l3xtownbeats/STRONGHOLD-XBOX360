#include "asset_probe.h"

/*
 * The old probe used stdio/dirent and violated the Xbox runtime I/O contract.
 * Keep the UI contract explicit until the MLB/TEX probe is migrated to the
 * bounded Nt*-backed platform reader. Asset loading itself uses platform_file.c.
 * A zeroed result is deliberately NOT a readiness claim.
 */
StrongholdAssetProbe stronghold_asset_probe(void)
{
    const StrongholdAssetProbe unavailable = {0};
    return unavailable;
}
