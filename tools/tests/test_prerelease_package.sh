#!/usr/bin/env bash
set -euo pipefail
if [[ $# -ne 1 ]]; then echo "usage: test_prerelease_package.sh PATH_TO_SCRIPT" >&2; exit 2; fi
script="$(realpath "$1")"
root="$(cd "$(dirname "$script")/../.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/xex" "$tmp/out"
for name in StrongholdHD.xex; do
  printf 'XEX2-test-payload-%s\n' "$name" > "$tmp/xex/$name"
done
STRONGHOLD_RELEASE_SPLIT_CHUNK_BYTES=256 \
  bash "$script" "$tmp/xex" "$tmp/out" \
  "0123456789abcdef0123456789abcdef01234567" "123456789"

archive="StrongholdHD-DIAG-pre-N.zip"
test ! -e "$tmp/out/$archive"
test -s "$tmp/out/RELEASE_ARCHIVE.json"
test -s "$tmp/out/RELEASE_ASSET_SHA256.txt"
python3 "$root/tools/release/verify_split_release.py" "$tmp/out" "$archive" --output "$tmp/restored.zip"
unzip -t "$tmp/restored.zip" >/dev/null
unzip -Z1 "$tmp/restored.zip" > "$tmp/files.txt"
xex_entries="$(grep -E '\\.xexfor f in StrongholdHD/StrongholdHD.xex \
         StrongholdHD/CHANGELOG.md StrongholdHD/README_DIAG.md StrongholdHD/SHA256SUMS.txt; do
  grep -Fxq "$f" "$tmp/files.txt"
done
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/files.txt"
grep -q 'not v1.0' "$tmp/out/RELEASE_NOTES.md"
grep -q 'cat StrongholdHD-DIAG-pre-N.zip.part-\* > StrongholdHD-DIAG-pre-N.zip' "$tmp/out/RELEASE_NOTES.md"
python3 "$root/tools/release/verify_release_assets.py" "$tmp/out"
(cd "$tmp/out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
echo "PREN_SPLIT_TEST_PASS: single StrongholdHD.xex; split package; volume hashes; reconstruction; ZIP CRC; asset limit"
 "$tmp/files.txt" || true)"
test "$xex_entries" = "StrongholdHD/StrongholdHD.xex"
for f in StrongholdHD/StrongholdHD.xex \
         StrongholdHD/CHANGELOG.md StrongholdHD/README_DIAG.md StrongholdHD/SHA256SUMS.txt; do
  grep -Fxq "$f" "$tmp/files.txt"
done
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/files.txt"
grep -q 'not v1.0' "$tmp/out/RELEASE_NOTES.md"
grep -q 'cat StrongholdHD-DIAG-pre-N.zip.part-\* > StrongholdHD-DIAG-pre-N.zip' "$tmp/out/RELEASE_NOTES.md"
python3 "$root/tools/release/verify_release_assets.py" "$tmp/out"
(cd "$tmp/out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
echo "PREN_SPLIT_TEST_PASS: single StrongholdHD.xex; split package; volume hashes; reconstruction; ZIP CRC; asset limit"
