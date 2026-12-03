#!/usr/bin/env bash
# CLI: package_prerelease.sh INPUT_XEX_DIR OUTPUT_DIR COMMIT RUN_ID
set -euo pipefail
if [[ $# -ne 4 ]]; then echo "usage: package_prerelease.sh INPUT_XEX_DIR OUTPUT_DIR COMMIT RUN_ID" >&2; exit 2; fi
input="$(realpath "$1")"
out="$(realpath -m "$2")"
commit="$3"; run_id="$4"
[[ "$commit" =~ ^[0-9a-f]{40}$ ]] || { echo "invalid commit SHA" >&2; exit 2; }
[[ "$run_id" =~ ^[0-9]+$ ]] || { echo "invalid workflow run ID" >&2; exit 2; }
for name in StrongholdXbox360.xex default.xex StrongholdK1.xex; do
  test -s "$input/$name"
  test "$(head -c 4 "$input/$name")" = "XEX2"
done
cmp "$input/StrongholdXbox360.xex" "$input/default.xex"
rm -rf "$out"; mkdir -p "$out/stage/Stronghold360"
stage="$out/stage/Stronghold360"
for name in StrongholdXbox360.xex default.xex StrongholdK1.xex; do install -m 0644 "$input/$name" "$stage/$name"; done
cat > "$stage/README_DIAG.md" <<'EOF'
# Stronghold Xbox 360 — diagnostic pre-N build

This is an incremental homebrew port diagnostic package, NOT a complete or playable game release.

Copy the Stronghold360 folder to Hdd1:\Games\Stronghold360\ and launch default.xex from Aurora or XeXMenu on FreeBoot/RGH/JTAG.

The main XEX is an incomplete port build. StrongholdK1.xex is a separate headless XSDK logger probe; it does not draw graphics. The package does not claim that either XEX has been launched on physical hardware.

Supply original game data only from your own legally obtained installation. No proprietary assets are bundled.

CI verifies host tests, smoke fixture, XEX2 build/import inspection and packaging. It does not verify physical-console boot, GPU presentation, gameplay, audio, video, or campaign completeness.
EOF
cat > "$stage/CHANGELOG.md" <<EOF
# Stronghold Xbox 360 [DIAG] pre-N

- Source commit: $commit
- CI evidence run: $run_id
- Package flavor: [DIAG] — incomplete native XEX2 port and standalone K1 logger probe.
- Main XEX2 and default.xex are byte-identical (cmp=0).
- K1 is a headless XSDK logging probe; physical-console runtime remains unverified.
- No proprietary game assets, extracted data, or third-party components are bundled.
- This pre-release is not v1.0 and is not a playable-game claim.
EOF
(cd "$stage" && sha256sum StrongholdXbox360.xex default.xex StrongholdK1.xex README_DIAG.md CHANGELOG.md > SHA256SUMS.txt)
zip_path="$out/Stronghold360-DIAG-pre-N.zip"
(cd "$out/stage" && zip -qr "$zip_path" Stronghold360)
for name in StrongholdXbox360.xex default.xex StrongholdK1.xex CHANGELOG.md; do install -m 0644 "$stage/$name" "$out/$name"; done
(cd "$out" && sha256sum Stronghold360-DIAG-pre-N.zip StrongholdXbox360.xex default.xex StrongholdK1.xex CHANGELOG.md > SHA256SUMS.txt)
manifest_sha="$(sha256sum "$out/SHA256SUMS.txt" | cut -d ' ' -f1)"
{
  cat "$out/CHANGELOG.md"
  echo
  echo "## SHA-256 — published assets"
  echo
  cat "$out/SHA256SUMS.txt"
  echo "SHA256SUMS.txt SHA-256: $manifest_sha"
  echo "This is a diagnostic pre-release, not v1.0."
} > "$out/RELEASE_NOTES.md"
unzip -t "$zip_path" >/dev/null
(cd "$stage" && sha256sum -c SHA256SUMS.txt)
echo "PRERELEASE_PACKAGE_PASS run_id=$run_id commit=$commit"
cat "$out/SHA256SUMS.txt"
echo "SHA256SUMS.txt  $manifest_sha"
