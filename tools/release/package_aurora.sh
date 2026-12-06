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
test -d "$input_dir"
test -s "$input_dir/StrongholdHD.xex"

# The Aurora folder is a release boundary: exactly one executable is allowed.
# Reject alternate XEX names and other executable formats before archiving.
mapfile -d '' executable_files < <(
  find "$input_dir" -type f \\( \\
    -iname '*.xex' -o -iname '*.xbe' -o -iname '*.elf' -o \\
    -iname '*.exe' -o -iname '*.dll' -o -iname '*.so' \\
  \\) -print0
)
if [[ "${#executable_files[@]}" -ne 1 || "${executable_files[0]}" != "$input_dir/StrongholdHD.xex" ]]; then
  printf 'FAIL: Aurora package must contain exactly one executable: %s\\n' \
    "$input_dir/StrongholdHD.xex" >&2
  exit 1
fi

mkdir -p "$(dirname "$output_zip")"
rm -f "$output_zip"
(cd "$(dirname "$input_dir")" && zip -qr "$output_zip" "$(basename "$input_dir")")
test -s "$output_zip"
echo "AURORA_PACKAGE_PASS output=$output_zip"
