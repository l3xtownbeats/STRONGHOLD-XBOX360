#!/usr/bin/env bash
# CLI: package_prerelease.sh INPUT_XEX_DIR OUTPUT_DIR COMMIT RUN_ID
set -euo pipefail
if [[ $# -ne 4 ]]; then
  echo "usage: package_prerelease.sh INPUT_XEX_DIR OUTPUT_DIR COMMIT RUN_ID" >&2
  exit 2
fi
input="$(realpath "$1")"
out="$(realpath -m "$2")"
commit="$3"
run_id="$4"
repo_root="$(cd "$(dirname "$0")/../.." && pwd)"
splitter="$repo_root/tools/release/split_release.py"
verifier="$repo_root/tools/release/verify_split_release.py"
asset_verifier="$repo_root/tools/release/verify_release_assets.py"

[[ "$commit" =~ ^[0-9a-f]{40}$ ]] || { echo "invalid commit SHA" >&2; exit 2; }
[[ "$run_id" =~ ^[0-9]+$ ]] || { echo "invalid workflow run ID" >&2; exit 2; }
test -s "$splitter" && test -s "$verifier" && test -s "$asset_verifier"

for name in StrongholdXbox360.xex default.xex StrongholdK1.xex StrongholdK2.xex StrongholdK3.xex StrongholdK4.xex; do
  test -s "$input/$name"
  test "$(head -c 4 "$input/$name")" = "XEX2"
done
cmp "$input/StrongholdXbox360.xex" "$input/default.xex"

rm -rf "$out"
mkdir -p "$out/stage/Stronghold360" "$out/tmp"
stage="$out/stage/Stronghold360"
for name in StrongholdXbox360.xex default.xex StrongholdK1.xex StrongholdK2.xex StrongholdK3.xex StrongholdK4.xex; do
  install -m 0644 "$input/$name" "$stage/$name"
done

cat > "$stage/README_DIAG.md" <<'EOF'
# Stronghold Xbox 360 — diagnostic pre-N build

This is an incremental homebrew port diagnostic package, NOT a complete or playable game release.

Development delivery is F-1: the XEX folder for FreeBoot/RGH/JTAG. StrongholdXbox360.xex and default.xex are byte-identical.
StrongholdK1.xex is a separate headless XSDK logger probe.
StrongholdK2.xex is a separate GM1-to-Xenos rendering probe. It decodes the original 30x16 GM1 diamond tile pixels and presents a deterministic 40x40 test arrangement. That arrangement is a renderer test, not a decoded Stronghold campaign MAP.
StrongholdK3.xex is a separate MAP-preview-only diagnostic. It decodes the original MAP preview and does not interpret gameplay sections 1001/1036/1037.
StrongholdK4.xex is a separate SDL3 gamepad and Xenos frame-loop diagnostic; packaging does not imply a Xenia or hardware frame verdict.

The main XEX and K2 source are not claimed to have booted on a physical Xbox 360. GPU presentation, gameplay, audio, video, save/load, campaign completeness and performance remain unverified on hardware. Runtime game data are not included in this binary-only pre-N.

No proprietary game assets, extracted archives or third-party components are bundled. This package is generated from repository source and CI build artifacts only; it is not a complete game.

## Archive recovery

Only when this Release contains volumes named Stronghold360-DIAG-pre-N.zip.part-aa, restore the ZIP before extraction.

Linux/macOS:
    cat Stronghold360-DIAG-pre-N.zip.part-* > Stronghold360-DIAG-pre-N.zip
    sha256sum -c SHA256SUMS.txt

Windows PowerShell:
    $parts = Get-ChildItem '.\Stronghold360-DIAG-pre-N.zip.part-*' | Sort-Object Name
    $dest = [System.IO.File]::Create('.\Stronghold360-DIAG-pre-N.zip')
    try { foreach ($part in $parts) { $src = [System.IO.File]::OpenRead($part.FullName); try { $src.CopyTo($dest) } finally { $src.Dispose() } } } finally { $dest.Dispose() }

The SHA-256 manifest verifies the original ZIP after reconstruction, each volume, and separately published binaries/documentation. If the ZIP is published as a single file, verify it directly with the same manifest.
EOF

cat > "$stage/CHANGELOG.md" <<EOF
# Stronghold Xbox 360 [DIAG] pre-N

- Source commit: $commit
- CI evidence run: $run_id
- Package flavor: [DIAG] — incomplete native XEX2 port, standalone K1 logger, K2 GM1/Xenos renderer probe and K3 MAP-preview probe.
- Main XEX2 and default.xex are byte-identical (cmp=0).
- K1 is a headless XSDK logger probe; K2 decodes GM1 30x16 tile pixels and renders a deterministic diagnostic arrangement.
- K2's 40x40 tile arrangement is not a real MAP-derived terrain render.
- K3 decodes the MAP preview only; gameplay-layer semantics and terrain rendering remain unverified.
- K4 is a separate SDL3/Xenos frame-loop and gamepad executable; Xenia/physical-console frame evidence is not implied by packaging.
- Physical-console execution, Xenos runtime rendering, gameplay, audio, video and campaign remain unverified.
- No original game data or proprietary assets are included; this package is not a complete playable game.
- This pre-release is not v1.0.
EOF

(
  cd "$stage"
  sha256sum StrongholdXbox360.xex default.xex StrongholdK1.xex StrongholdK2.xex StrongholdK3.xex StrongholdK4.xex README_DIAG.md CHANGELOG.md > SHA256SUMS.txt
)
archive_name="Stronghold360-DIAG-pre-N.zip"
archive_source="$out/tmp/$archive_name"
(cd "$out/stage" && zip -qr "$archive_source" Stronghold360)
test -s "$archive_source"

python3 "$splitter" "$archive_source" "$out"
python3 "$verifier" "$out" "$archive_name" --output "$out/$archive_name"
cmp "$archive_source" "$out/$archive_name"

for name in StrongholdXbox360.xex default.xex StrongholdK1.xex StrongholdK2.xex StrongholdK3.xex StrongholdK4.xex CHANGELOG.md README_DIAG.md; do
  install -m 0644 "$stage/$name" "$out/$name"
done

{
  cat "$out/SHA256SUMS.txt"
  (cd "$out" && sha256sum StrongholdXbox360.xex default.xex StrongholdK1.xex StrongholdK2.xex StrongholdK3.xex StrongholdK4.xex CHANGELOG.md README_DIAG.md RELEASE_ARCHIVE.json)
} > "$out/SHA256SUMS.txt.tmp"
mv "$out/SHA256SUMS.txt.tmp" "$out/SHA256SUMS.txt"

split_state="$(python3 -c 'import json,sys; print(str(json.load(open(sys.argv[1], encoding="utf-8"))["split"]).lower())' "$out/RELEASE_ARCHIVE.json")"
archive_sha="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1], encoding="utf-8"))["whole_sha256"])' "$out/RELEASE_ARCHIVE.json")"
(cd "$out" && sha256sum -c SHA256SUMS.txt)
if [[ "$split_state" == "true" ]]; then
  rm -f "$out/$archive_name"
fi

: > "$out/RELEASE_ASSET_SHA256.txt"
if [[ "$split_state" == "true" ]]; then
  while IFS= read -r -d '' part; do
    (cd "$out" && sha256sum "$(basename "$part")" >> RELEASE_ASSET_SHA256.txt)
  done < <(find "$out" -maxdepth 1 -type f -name "$archive_name.part-*" -print0 | sort -z)
else
  (cd "$out" && sha256sum "$archive_name" >> RELEASE_ASSET_SHA256.txt)
fi
for name in StrongholdXbox360.xex default.xex StrongholdK1.xex StrongholdK2.xex StrongholdK3.xex StrongholdK4.xex CHANGELOG.md README_DIAG.md SHA256SUMS.txt RELEASE_ARCHIVE.json; do
  (cd "$out" && sha256sum "$name" >> RELEASE_ASSET_SHA256.txt)
done

python3 "$asset_verifier" "$out"
(cd "$out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
manifest_sha="$(sha256sum "$out/RELEASE_ASSET_SHA256.txt" | cut -d ' ' -f1)"

{
  cat "$out/CHANGELOG.md"
  echo
  echo "Original ZIP: $archive_name"
  echo "Original archive SHA-256: $archive_sha"
  echo "Multi-volume delivery: $split_state"
  echo
  echo "Linux/macOS restore command:"
  echo "    cat $archive_name.part-* > $archive_name"
  echo "    sha256sum -c SHA256SUMS.txt"
  echo
  echo "Windows PowerShell restore command:"
  echo "    \$parts = Get-ChildItem '.\\$archive_name.part-*' | Sort-Object Name"
  echo "    \$dest = [System.IO.File]::Create('.\\$archive_name')"
  echo "    try { foreach (\$part in \$parts) { \$src = [System.IO.File]::OpenRead(\$part.FullName); try { \$src.CopyTo(\$dest) } finally { \$src.Dispose() } } } finally { \$dest.Dispose() }"
  echo
  echo "SHA-256 of downloadable-assets manifest: $manifest_sha"
  echo "This is a diagnostic pre-release, not v1.0 or a complete game."
} > "$out/RELEASE_NOTES.md"

python3 "$verifier" "$out" "$archive_name"
python3 "$asset_verifier" "$out"
(cd "$out" && sha256sum -c RELEASE_ASSET_SHA256.txt)
echo "PRERELEASE_PACKAGE_PASS run_id=$run_id commit=$commit archive_sha256=$archive_sha split=$split_state"
cat "$out/RELEASE_ASSET_SHA256.txt"
