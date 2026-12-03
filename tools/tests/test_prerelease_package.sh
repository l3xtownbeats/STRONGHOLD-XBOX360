#!/usr/bin/env bash
set -euo pipefail
if [[ $# -ne 1 ]]; then echo "usage: test_prerelease_package.sh PATH_TO_SCRIPT" >&2; exit 2; fi
script="$(realpath "$1")"; tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/xex" "$tmp/out"
for name in StrongholdXbox360.xex default.xex StrongholdK1.xex; do printf 'XEX2-test-%s\n' "$name" > "$tmp/xex/$name"; done
cp "$tmp/xex/StrongholdXbox360.xex" "$tmp/xex/default.xex"
bash "$script" "$tmp/xex" "$tmp/out" "0123456789abcdef0123456789abcdef01234567" "123456789"
unzip -t "$tmp/out/Stronghold360-DIAG-pre-N.zip" >/dev/null
unzip -Z1 "$tmp/out/Stronghold360-DIAG-pre-N.zip" > "$tmp/files.txt"
for f in Stronghold360/StrongholdXbox360.xex Stronghold360/default.xex Stronghold360/StrongholdK1.xex Stronghold360/CHANGELOG.md Stronghold360/SHA256SUMS.txt; do grep -Fxq "$f" "$tmp/files.txt"; done
! grep -Eq '(^|/)data/|stronghold\.mlb|\.tgx$|\.gm1$|\.map$' "$tmp/files.txt"
(cd "$tmp/out" && sha256sum -c SHA256SUMS.txt)
grep -q 'not a playable-game claim' "$tmp/out/RELEASE_NOTES.md"
echo "PASS: diagnostic pre-N package, legal asset boundary and checksums"
