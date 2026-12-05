#!/usr/bin/env bash
# CLI: smoke-first.sh INPUT_GM1 ONE_MAP
# Fast host smoke: one real GM1 TYPE_TILE record + one MAP and one JTAG XEX.
set -euo pipefail
if [[ $# -ne 2 ]]; then
  echo "usage: smoke-first.sh INPUT_GM1 ONE_MAP" >&2
  exit 2
fi
gm1="$1"
map="$2"
test -s "$gm1"
test -s "$map"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 tools/gm1-reference/make_gm1_smoke.py "$gm1" "$tmp/tile_land8_one.gm1"
cc -std=c17 -Wall -Wextra -Werror -Ixbox360 \
  tools/gm1-reference/dump_c_tiles.c \
  xbox360/gm1_decode.c xbox360/tgx_decode.c -o "$tmp/dump_c_tiles"
mkdir -p "$tmp/c-tiles.rgba"
"$tmp/dump_c_tiles" "$tmp/tile_land8_one.gm1" "$tmp/c-tiles.rgba"
test -s "$tmp/c-tiles.rgba/c-manifest.csv"
mkdir -p "$tmp/package-smoke/data/maps"
printf 'XEX2-SMOKE' > "$tmp/package-smoke/StrongholdHD.xex"
test "$(find "$tmp/package-smoke" -type f -iname '*.xex' | wc -l)" -eq 1
cp "$map" "$tmp/package-smoke/data/maps/smoke.map"
PACKAGE_INPUT="$tmp/package-smoke"
PACKAGE_OUTPUT="$tmp/package-smoke.zip"
bash tools/release/package_aurora.sh "$PACKAGE_INPUT" "$PACKAGE_OUTPUT"
unzip -l "$tmp/package-smoke.zip" | grep -q 'data/maps/smoke.map'
zip_entries="$(unzip -Z1 "$tmp/package-smoke.zip")"
printf '%s\n' "$zip_entries" | grep -Fxq 'package-smoke/StrongholdHD.xex'
! printf '%s\n' "$zip_entries" | grep -Eiq 'StrongholdXbox360|StrongholdK[1-4]'
echo "SMOKE_FIRST_PASS gm1_records=1 maps=1 launch_xex=StrongholdHD.xex"
