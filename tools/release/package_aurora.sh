#!/usr/bin/env bash
# CLI: package_aurora.sh INPUT_DIRECTORY OUTPUT_ZIP
# INPUT_DIRECTORY must contain exactly one XEX2: StrongholdHD.xex for Aurora/JTAG.
set -euo pipefail
if [[ $# -ne 2 ]]; then
  echo "usage: package_aurora.sh INPUT_DIRECTORY OUTPUT_ZIP" >&2
  exit 2
fi
input_dir="$(realpath "$1")"
output_zip="$(realpath -m "$2")"
test -d "$input_dir"
test -s "$input_dir/StrongholdHD.xex"
test "$(head -c 4 "$input_dir/StrongholdHD.xex")" = "XEX2"
xex_count="$(find "$input_dir" -type f -iname '*.xex' | wc -l)"
test "$xex_count" -eq 1
mkdir -p "$(dirname "$output_zip")"
rm -f "$output_zip"
(cd "$(dirname "$input_dir")" && zip -qr "$output_zip" "$(basename "$input_dir")")
test -s "$output_zip"
echo "AURORA_PACKAGE_PASS output=$output_zip"
