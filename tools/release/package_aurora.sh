#!/usr/bin/env bash
# CLI: package_aurora.sh INPUT_DIRECTORY OUTPUT_ZIP
# INPUT_DIRECTORY must contain byte-identical StrongholdXbox360.xex/default.xex.
set -euo pipefail
if [[ $# -ne 2 ]]; then
  echo "usage: package_aurora.sh INPUT_DIRECTORY OUTPUT_ZIP" >&2
  exit 2
fi
input_dir="$(realpath "$1")"
output_zip="$(realpath -m "$2")"
test -d "$input_dir"
test -s "$input_dir/StrongholdXbox360.xex"
test -s "$input_dir/default.xex"
cmp "$input_dir/StrongholdXbox360.xex" "$input_dir/default.xex"
mkdir -p "$(dirname "$output_zip")"
rm -f "$output_zip"
(cd "$(dirname "$input_dir")" && zip -qr "$output_zip" "$(basename "$input_dir")")
test -s "$output_zip"
echo "AURORA_PACKAGE_PASS output=$output_zip"
