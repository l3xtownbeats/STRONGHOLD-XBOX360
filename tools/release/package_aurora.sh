#!/usr/bin/env bash
# CLI: package_aurora.sh INPUT_DIRECTORY OUTPUT_ZIP
# INPUT_DIRECTORY must contain the single primary StrongholdHD.xex.
set -euo pipefail
if [[ $# -ne 2 ]]; then
  echo "usage: package_aurora.sh INPUT_DIRECTORY OUTPUT_ZIP" >&2
  exit 2
fi
input_dir="$(realpath "$1")"
output_zip="$(realpath -m "$2")"
repo_root="$(cd "$(dirname "$0")/../.." && pwd)"
test -d "$input_dir"
primary="$input_dir/StrongholdHD.xex"
test -f "$primary" && test ! -L "$primary" && test -s "$primary"
test "$(head -c 4 "$primary")" = "XEX2"

# When verified HD owner media has been staged locally, validate every payload
# hash before it is included in the Aurora folder ZIP. The manifest is optional:
# existing XEX-only and owner-provided data workflows remain valid.
if [[ -f "$input_dir/GameData/HD_MEDIA_SHA256.json" ]]; then
  python3 "$repo_root/tools/release/verify_hd_media_manifest.py" \
    "$input_dir/GameData" "$input_dir/GameData/HD_MEDIA_SHA256.json"
fi

if [[ -f "$input_dir/GameData/HD_GAME_DATA_SHA256.json" ]]; then
  python3 "$repo_root/tools/release/verify_hd_game_data_manifest.py" \
    "$input_dir/GameData" "$input_dir/GameData/HD_GAME_DATA_SHA256.json"
fi

# The Aurora folder is a release boundary: exactly one executable is allowed.
# Count regular files and symlinks so a disguised executable cannot bypass the gate.
mapfile -d '' executable_files < <(
  find "$input_dir" \( -type f -o -type l \) \( -iname '*.xex' -o -iname '*.xbe' -o -iname '*.elf' -o -iname '*.exe' -o -iname '*.dll' -o -iname '*.so' \) -print0
)
if [[ "${#executable_files[@]}" -ne 1 || "${executable_files[0]}" != "$primary" ]]; then
  printf 'FAIL: Aurora package must contain exactly one executable: %s\n' "$primary" >&2
  exit 1
fi

case "$output_zip" in
  "$input_dir"/*)
    echo "FAIL: output ZIP must be outside the input directory" >&2
    exit 2
    ;;
esac

mkdir -p "$(dirname "$output_zip")"
rm -f "$output_zip"
(cd "$(dirname "$input_dir")" && zip -qr "$output_zip" "$(basename "$input_dir")")
test -s "$output_zip"
echo "AURORA_PACKAGE_PASS output=$output_zip executable=StrongholdHD.xex"
