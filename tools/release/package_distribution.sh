#!/usr/bin/env bash
# CLI: package_distribution.sh XEX_DIRECTORY README_TEMPLATE OUTPUT_DIRECTORY VERSION COMMIT
# Creates a legal XEX2 FreeBoot distribution; no original game data is copied.
set -euo pipefail
if [[ $# -ne 5 ]]; then
  echo "usage: package_distribution.sh XEX_DIRECTORY README_TEMPLATE OUTPUT_DIRECTORY VERSION COMMIT" >&2
  exit 2
fi
xex_dir="$(realpath "$1")"
readme_template="$(realpath "$2")"
output_dir="$(realpath -m "$3")"
version="$4"
commit="$5"
repo_root="$(cd "$(dirname "$0")/../.." && pwd)"
splitter="$repo_root/tools/release/split_release.py"
verifier="$repo_root/tools/release/verify_split_release.py"
asset_verifier="$repo_root/tools/release/verify_release_assets.py"

test -d "$xex_dir"
for name in StrongholdHD.xex; do
  test -s "$xex_dir/$name"
  test "$(head -c 4 "$xex_dir/$name")" = "XEX2"
done
test -s "$readme_template" && test -s "$splitter" && test -s "$verifier" && test -s "$asset_verifier"

rm -rf "$output_dir"
mkdir -p "$output_dir/stage/Stronghold360" "$output_dir/tmp"
stage="$output_dir/stage/Stronghold360"
install -m 0644 "$xex_dir/StrongholdHD.xex" "$stage/StrongholdHD.xex"
if [[ "$version" == "v1.0" ]]; then
  cat "$readme_template" > "$stage/README.md"
else
  {
    echo "# Stronghold Xbox 360 — $version (CI staging)"
    echo
    echo "> This is a temporary CI validation artifact, not an official GitHub Release and not v1.0."
    echo "> The authoritative release lock controls publication; do not treat this package as a complete playable game."
    echo
    cat "$readme_template"
  } > "$stage/README.md"
fi
cat >> "$stage/README.md" <<'EOF'

## Archive recovery

The XEX2 ZIP is published as one file while below 1900 MiB. If larger, the GitHub Release contains numbered .part-aa volumes and the original ZIP SHA-256 in the release notes.

Linux/macOS, in the directory containing all downloaded Release assets:
    cat Stronghold360-XEX2-FreeBoot.zip.part-* > Stronghold360-XEX2-FreeBoot.zip
    sha256sum -c SHA256SUMS.txt

Windows PowerShell:
    $parts = Get-ChildItem '.\Stronghold360-XEX2-FreeBoot.zip.part-*' | Sort-Object Name
    $dest = [System.IO.File]::Create('.\Stronghold360-XEX2-FreeBoot.zip')
    try { foreach ($part in $parts) { $src = [System.IO.File]::OpenRead($part.FullName); try { $src.CopyTo($dest) } finally { $src.Dispose() } } } finally { $dest.Dispose() }

After reconstruction, verify using SHA256SUMS.txt. The ZIP does not contain original game data and is not a complete game. CI validates the binary package autonomously; physical-console launch and GOD mounting remain unverified until there is actual console evidence and a source-locked reference container.
EOF

sha_main="$(sha256sum "$stage/StrongholdHD.xex" | awk '{print $1}')"
sha_readme="$(sha256sum "$stage/README.md" | awk '{print $1}')"
cat > "$stage/CHANGELOG.md" <<EOF
# Stronghold Xbox 360 — $version

- Commit: $commit
- Distribution: FreeBoot/RGH/JTAG XEX2 folder (F-1).
- Build path: pinned XSDK elf2xex.py; XEX2 section/import inventory and retail-import validation are CI artifacts.
- No original game data or proprietary assets are included in this binary-only package.
- GOD is not part of this package: M-GOD awaits a real source-locked reference container and console mount/launch evidence.
- The current native build is an incomplete port; physical-console launch and complete gameplay remain unverified.

## Payload SHA-256

$sha_main  StrongholdHD.xex
$sha_readme  README.md
EOF
(cd "$stage" && sha256sum StrongholdHD.xex README.md CHANGELOG.md > SHA256SUMS.txt)

archive_name="Stronghold360-XEX2-FreeBoot.zip"
archive_source="$output_dir/tmp/$archive_name"
(cd "$output_dir/stage" && zip -qr "$archive_source" Stronghold360)
test -s "$archive_source"
python3 "$splitter" "$archive_source" "$output_dir"
split_state_precheck="$(python3 -c 'import json,sys; print(str(json.load(open(sys.argv[1], encoding="utf-8"))["split"]).lower())' "$output_dir/RELEASE_ARCHIVE.json")"
if [[ "$split_state_precheck" == "true" ]]; then
  python3 "$verifier" "$output_dir" "$archive_name" --output "$output_dir/tmp/reconstructed-$archive_name"
  cmp "$archive_source" "$output_dir/tmp/reconstructed-$archive_name"
  rm -f "$output_dir/tmp/reconstructed-$archive_name"
else
  python3 "$verifier" "$output_dir" "$archive_name"
  cmp "$archive_source" "$output_dir/$archive_name"
fi

# Materialize the separate Release assets before hashing the outer manifest.
for name in StrongholdHD.xex CHANGELOG.md; do
  install -m 0644 "$stage/$name" "$output_dir/$name"
done

{
  cat "$output_dir/SHA256SUMS.txt"
  (cd "$output_dir" && sha256sum StrongholdHD.xex CHANGELOG.md RELEASE_ARCHIVE.json)
} > "$output_dir/SHA256SUMS.txt.tmp"
mv "$output_dir/SHA256SUMS.txt.tmp" "$output_dir/SHA256SUMS.txt"

split_state="$(python3 -c 'import json,sys; print(str(json.load(open(sys.argv[1], encoding="utf-8"))["split"]).lower())' "$output_dir/RELEASE_ARCHIVE.json")"
archive_sha="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1], encoding="utf-8"))["whole_sha256"])' "$output_dir/RELEASE_ARCHIVE.json")"
if [[ "$split_state" == "true" ]]; then
  # The whole-ZIP digest remains in SHA256SUMS.txt as the canonical archive
  # identity; split volumes are the published files. verify_split_release.py
  # reconstructs and verifies that digest from every volume.
  (cd "$output_dir" && sha256sum --ignore-missing -c SHA256SUMS.txt)
else
  (cd "$output_dir" && sha256sum -c SHA256SUMS.txt)
fi
if [[ "$split_state" == "true" ]]; then
  rm -f "$output_dir/$archive_name"
fi

: > "$output_dir/RELEASE_ASSET_SHA256.txt"
if [[ "$split_state" == "true" ]]; then
  while IFS= read -r -d '' part; do
    (cd "$output_dir" && sha256sum "$(basename "$part")" >> RELEASE_ASSET_SHA256.txt)
  done < <(find "$output_dir" -maxdepth 1 -type f -name "$archive_name.part-*" -print0 | sort -z)
else
  (cd "$output_dir" && sha256sum "$archive_name" >> RELEASE_ASSET_SHA256.txt)
fi
for name in StrongholdHD.xex CHANGELOG.md SHA256SUMS.txt RELEASE_ARCHIVE.json; do
  (cd "$output_dir" && sha256sum "$name" >> RELEASE_ASSET_SHA256.txt)
done
python3 "$asset_verifier" "$output_dir"
(cd "$output_dir" && sha256sum -c RELEASE_ASSET_SHA256.txt)
manifest_sha="$(sha256sum "$output_dir/RELEASE_ASSET_SHA256.txt" | cut -d ' ' -f1)"

if [[ "$version" == "v1.0" ]]; then
  release_title="Stronghold Xbox 360 — $version"
  download_source="this GitHub Release only."
  release_status="official v1.0 release; publication still requires RELEASE-LOCK authorization."
else
  release_title="Stronghold Xbox 360 — $version (CI staging)"
  download_source="this GitHub Actions staging artifact only; it is not an official public Release."
  release_status="CI staging only; not v1.0."
fi

{
  echo "# $release_title"
  echo
  echo "- Commit: $commit"
  echo "- Download source: $download_source"
  echo "- Status: $release_status"
  echo "- Release authorization: enforced separately by RELEASE-LOCK; staging artifacts do not grant publication permission."
  echo "- Format: F-1 XEX2 folder for FreeBoot/RGH/JTAG. GOD remains pending until M-GOD evidence is complete."
  echo "- Original archive SHA-256: $archive_sha"
  echo "- Multi-volume delivery: $split_state"
  echo "- No original game data are bundled; current package is not a complete playable game."
  echo
  echo "## SHA-256 — published assets"
  cat "$output_dir/RELEASE_ASSET_SHA256.txt"
  echo
  echo "SHA-256 of downloadable-assets manifest: $manifest_sha"
  echo
  echo "## Restore the original ZIP"
  echo
  echo "Linux/macOS:"
  echo "    cat $archive_name.part-* > $archive_name"
  echo "    sha256sum -c SHA256SUMS.txt"
  echo
  echo "Windows PowerShell:"
  echo "    \$parts = Get-ChildItem '.\\$archive_name.part-*' | Sort-Object Name"
  echo "    \$dest = [System.IO.File]::Create('.\\$archive_name')"
  echo "    try { foreach (\$part in \$parts) { \$src = [System.IO.File]::OpenRead(\$part.FullName); try { \$src.CopyTo(\$dest) } finally { \$src.Dispose() } } } finally { \$dest.Dispose() }"
  echo
  echo "The archive does not contain original game data; hardware launch is not claimed."
} > "$output_dir/RELEASE_NOTES.md"

python3 "$verifier" "$output_dir" "$archive_name"
python3 "$asset_verifier" "$output_dir"
(cd "$output_dir" && sha256sum -c RELEASE_ASSET_SHA256.txt)
echo "DISTRIBUTION_PACKAGE_PASS archive=$archive_name split=$split_state sha256=$archive_sha"
cat "$output_dir/RELEASE_ASSET_SHA256.txt"
