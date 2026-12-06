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
printf 'XEX2-test-payload\n' > "$tmp/xex/StrongholdHD.xex"
printf 'Test README — no proprietary data.\n' > "$tmp/README.md"

# Force the real F-1 packager to take its split branch, then restore and verify.
STRONGHOLD_RELEASE_SPLIT_CHUNK_BYTES=128 \
  bash "$script" "$tmp/xex" "$tmp/README.md" "$tmp/out" "test" "0123456789abcdef"

archive="StrongholdHD-XEX2-FreeBoot.zip"
test ! -e "$tmp/out/$archive"
test ! -e "$tmp/out/StrongholdHD.xex"
test -s "$tmp/out/RELEASE_ARCHIVE.json"
test -s "$tmp/out/RELEASE_ASSET_SHA256.txt"
test -s "$tmp/out/RELEASE_NOTES.md"
python3 "$repo_root/tools/release/verify_split_release.py" "$tmp/out" "$archive" --output "$tmp/restored.zip"
cp "$tmp/restored.zip" "$tmp/out/$archive"
(cd "$tmp/out" && sha256sum -c SHA256SUMS.txt)
unzip -t "$tmp/restored.zip" >/dev/null
unzip -Z1 "$tmp/restored.zip" > "$tmp/contents.txt"
xex_entries="$(grep -E '\\.xex \
  StrongholdHD/StrongholdHD.xex \
  StrongholdHD/README.md \
  StrongholdHD/CHANGELOG.md \
  StrongholdHD/SHA256SUMS.txt
do
  grep -Fxq "$required" "$tmp/contents.txt"
done
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/contents.txt"
python3 "$repo_root/tools/release/verify_release_assets.py" "$tmp/out"
(cd "$tmp/out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
grep -q 'this GitHub Actions staging artifact only' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not an official public Release' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not v1.0' "$tmp/out/RELEASE_NOTES.md"
grep -q 'Original archive SHA-256' "$tmp/out/RELEASE_NOTES.md"
grep -q 'cat StrongholdHD-XEX2-FreeBoot.zip.part-\* > StrongholdHD-XEX2-FreeBoot.zip' "$tmp/out/RELEASE_NOTES.md"
! grep -Eq '\\.xex
 "$tmp/contents.txt" || true)"
test "$xex_entries" = "StrongholdHD/StrongholdHD.xex"
for required in \
  StrongholdHD/StrongholdHD.xex \
  StrongholdHD/README.md \
  StrongholdHD/CHANGELOG.md \
  StrongholdHD/SHA256SUMS.txt
do
  grep -Fxq "$required" "$tmp/contents.txt"
done
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/contents.txt"
python3 "$repo_root/tools/release/verify_release_assets.py" "$tmp/out"
(cd "$tmp/out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
grep -q 'this GitHub Actions staging artifact only' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not an official public Release' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not v1.0' "$tmp/out/RELEASE_NOTES.md"
grep -q 'Original archive SHA-256' "$tmp/out/RELEASE_NOTES.md"
grep -q 'cat StrongholdHD-XEX2-FreeBoot.zip.part-\* > StrongholdHD-XEX2-FreeBoot.zip' "$tmp/out/RELEASE_NOTES.md"
echo "DISTRIBUTION_SPLIT_TEST_PASS: F-1 ZIP volumes, checksums, recovery, ZIP CRC and asset limit"
 "$tmp/out/RELEASE_ASSET_SHA256.txt"
echo "DISTRIBUTION_SPLIT_TEST_PASS: one embedded XEX, no standalone executable asset, volumes, checksums and ZIP CRC"
 "$tmp/contents.txt" || true)"
test "$xex_entries" = "StrongholdHD/StrongholdHD.xex"
for required in \
  StrongholdHD/StrongholdHD.xex \
  StrongholdHD/README.md \
  StrongholdHD/CHANGELOG.md \
  StrongholdHD/SHA256SUMS.txt
do
  grep -Fxq "$required" "$tmp/contents.txt"
done
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/contents.txt"
python3 "$repo_root/tools/release/verify_release_assets.py" "$tmp/out"
(cd "$tmp/out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
grep -q 'this GitHub Actions staging artifact only' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not an official public Release' "$tmp/out/RELEASE_NOTES.md"
grep -q 'not v1.0' "$tmp/out/RELEASE_NOTES.md"
grep -q 'Original archive SHA-256' "$tmp/out/RELEASE_NOTES.md"
grep -q 'cat StrongholdHD-XEX2-FreeBoot.zip.part-\* > StrongholdHD-XEX2-FreeBoot.zip' "$tmp/out/RELEASE_NOTES.md"
echo "DISTRIBUTION_SPLIT_TEST_PASS: F-1 ZIP volumes, checksums, recovery, ZIP CRC and asset limit"
