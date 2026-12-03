#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
  echo "usage: test_distribution_package.sh PATH_TO_PACKAGE_SCRIPT" >&2
  exit 2
fi
script="$(realpath "$1")"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

mkdir -p "$tmp/xex" "$tmp/out"
printf 'XEX2-test-payload\n' > "$tmp/xex/StrongholdXbox360.xex"
cp "$tmp/xex/StrongholdXbox360.xex" "$tmp/xex/default.xex"
cat > "$tmp/README.md" <<'EOF'
Test README — no proprietary data.
EOF

bash "$script" "$tmp/xex" "$tmp/README.md" "$tmp/out" "test" "0123456789abcdef"
archive="$tmp/out/Stronghold360-XEX2-FreeBoot.zip"
test -s "$archive"
unzip -t "$archive" >/dev/null
unzip -Z1 "$archive" > "$tmp/contents.txt"
for required in \
  Stronghold360/StrongholdXbox360.xex \
  Stronghold360/default.xex \
  Stronghold360/README.md \
  Stronghold360/CHANGELOG.md \
  Stronghold360/SHA256SUMS.txt
do
  grep -Fxq "$required" "$tmp/contents.txt"
done
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/contents.txt"
(
  cd "$tmp/out/stage/Stronghold360"
  sha256sum -c SHA256SUMS.txt
)
cmp "$tmp/out/stage/Stronghold360/StrongholdXbox360.xex" \
    "$tmp/out/stage/Stronghold360/default.xex"
grep -q 'this GitHub Release only' "$tmp/out/RELEASE_NOTES.md"
grep -q 'Stronghold360-XEX2-FreeBoot.zip' "$tmp/out/RELEASE_ASSET_SHA256.txt"
echo "PASS: XEX2 distribution package contains only XEX and documentation with checksums"
