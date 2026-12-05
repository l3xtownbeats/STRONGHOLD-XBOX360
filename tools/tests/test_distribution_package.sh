#!/usr/bin/env bash
set -euo pipefail
if [[ $# -ne 1 ]]; then
  echo "usage: test_distribution_package.sh PATH_TO_PACKAGE_SCRIPT" >&2
  exit 2
fi
script="$(realpath "$1")"
repo_root="$(cd "$(dirname "$script")/../.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/xex" "$tmp/out"
printf 'XEX2-test-payload\n' > "$tmp/xex/default.xex"
printf 'Test README — no proprietary data.\n' > "$tmp/README.md"

# Force the real F-1 packager to take its split branch, then restore and verify.
STRONGHOLD_RELEASE_SPLIT_CHUNK_BYTES=128 \
  bash "$script" "$tmp/xex" "$tmp/README.md" "$tmp/out" "test" "0123456789abcdef"

archive="Stronghold360-XEX2-FreeBoot.zip"
test ! -e "$tmp/out/$archive"
test -s "$tmp/out/RELEASE_ARCHIVE.json"
test -s "$tmp/out/RELEASE_ASSET_SHA256.txt"
test -s "$tmp/out/RELEASE_NOTES.md"
python3 "$repo_root/tools/release/verify_split_release.py" "$tmp/out" "$archive" --output "$tmp/restored.zip"
unzip -t "$tmp/restored.zip" >/dev/null
unzip -Z1 "$tmp/restored.zip" > "$tmp/contents.txt"
for required in \
  Stronghold360/default.xex \
  Stronghold360/README.md \
  Stronghold360/CHANGELOG.md \
  Stronghold360/SHA256SUMS.txt
do
  grep -Fxq "$required" "$tmp/contents.txt"
done
# Exactly one XEX2 executable is deployable from the end-user package.
test "$(grep -Ec '^[^/]+/[^/]+\.xex
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/contents.txt"
python3 "$repo_root/tools/release/verify_release_assets.py" "$tmp/out"
(cd "$tmp/out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
grep -q 'this GitHub Actions staging artifact only' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not an official public Release' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not v1.0' "$tmp/out/RELEASE_NOTES.md"
grep -q 'Original archive SHA-256' "$tmp/out/RELEASE_NOTES.md"
grep -q 'cat Stronghold360-XEX2-FreeBoot.zip.part-\* > Stronghold360-XEX2-FreeBoot.zip' "$tmp/out/RELEASE_NOTES.md"
echo "DISTRIBUTION_SPLIT_TEST_PASS: F-1 ZIP volumes, checksums, recovery, ZIP CRC and asset limit"
 "$tmp/contents.txt")" -eq 1
grep -Fxq "Stronghold360/default.xex" "$tmp/contents.txt"
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/contents.txt"
python3 "$repo_root/tools/release/verify_release_assets.py" "$tmp/out"
(cd "$tmp/out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
grep -q 'this GitHub Actions staging artifact only' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not an official public Release' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not v1.0' "$tmp/out/RELEASE_NOTES.md"
grep -q 'Original archive SHA-256' "$tmp/out/RELEASE_NOTES.md"
grep -q 'cat Stronghold360-XEX2-FreeBoot.zip.part-\* > Stronghold360-XEX2-FreeBoot.zip' "$tmp/out/RELEASE_NOTES.md"
echo "DISTRIBUTION_SPLIT_TEST_PASS: F-1 ZIP volumes, checksums, recovery, ZIP CRC and asset limit"
