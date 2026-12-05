#!/usr/bin/env bash
set -euo pipefail
if [[ $# -ne 1 ]]; then echo "usage: test_prerelease_package.sh PATH_TO_SCRIPT" >&2; exit 2; fi
script="$(realpath "$1")"
root="$(cd "$(dirname "$script")/../.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/xex" "$tmp/out"
printf 'XEX2-test-payload-StrongholdHD\n' > "$tmp/xex/StrongholdHD.xex"
STRONGHOLD_RELEASE_SPLIT_CHUNK_BYTES=256 \
  bash "$script" "$tmp/xex" "$tmp/out" \
  "0123456789abcdef0123456789abcdef01234567" "123456789"

archive="Stronghold360-DIAG-pre-N.zip"
test ! -e "$tmp/out/$archive"
test -s "$tmp/out/RELEASE_ARCHIVE.json"
test -s "$tmp/out/RELEASE_ASSET_SHA256.txt"
python3 "$root/tools/release/verify_split_release.py" "$tmp/out" "$archive" --output "$tmp/restored.zip"
unzip -t "$tmp/restored.zip" >/dev/null
unzip -Z1 "$tmp/restored.zip" > "$tmp/files.txt"
for f in Stronghold360/StrongholdHD.xex \
         Stronghold360/CHANGELOG.md Stronghold360/README_DIAG.md Stronghold360/SHA256SUMS.txt; do
  grep -Fxq "$f" "$tmp/files.txt"
done
xex_count="$(grep -Eic '(^|/)Stronghold[^/]*\\.xex
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/files.txt"
grep -q 'not v1.0' "$tmp/out/RELEASE_NOTES.md"
grep -q 'cat Stronghold360-DIAG-pre-N.zip.part-\* > Stronghold360-DIAG-pre-N.zip' "$tmp/out/RELEASE_NOTES.md"
python3 "$root/tools/release/verify_release_assets.py" "$tmp/out"
(cd "$tmp/out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
echo "PREN_SPLIT_TEST_PASS: one StrongholdHD.xex; split package; volume hashes; reconstruction; ZIP CRC; asset limit"
 "$tmp/files.txt" || true)"
test "$xex_count" -eq 1
! grep -Eiq '(^|/)StrongholdK[1-4]\\.xex$|StrongholdXbox360\\.xex|default\\.xex' "$tmp/files.txt"
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/files.txt"
grep -q 'not v1.0' "$tmp/out/RELEASE_NOTES.md"
grep -q 'cat Stronghold360-DIAG-pre-N.zip.part-\* > Stronghold360-DIAG-pre-N.zip' "$tmp/out/RELEASE_NOTES.md"
python3 "$root/tools/release/verify_release_assets.py" "$tmp/out"
(cd "$tmp/out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
echo "PREN_SPLIT_TEST_PASS: K1-K4 included; split package; volume hashes; reconstruction; ZIP CRC; asset limit"
