#!/usr/bin/env bash
# CLI: package_distribution.sh XEX_DIRECTORY README_TEMPLATE OUTPUT_DIRECTORY VERSION COMMIT
# Creates a legal XEX2-only FreeBoot distribution. No original game data is copied.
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

test -d "$xex_dir"
test -s "$xex_dir/StrongholdXbox360.xex"
test -s "$xex_dir/default.xex"
cmp "$xex_dir/StrongholdXbox360.xex" "$xex_dir/default.xex"
test -s "$readme_template"
mkdir -p "$output_dir"
rm -rf "$output_dir/stage"
mkdir -p "$output_dir/stage/Stronghold360"
stage="$output_dir/stage/Stronghold360"

install -m 0644 "$xex_dir/StrongholdXbox360.xex" "$stage/StrongholdXbox360.xex"
install -m 0644 "$xex_dir/default.xex" "$stage/default.xex"
install -m 0644 "$readme_template" "$stage/README.md"

sha_main="$(sha256sum "$stage/StrongholdXbox360.xex" | awk '{print $1}')"
sha_default="$(sha256sum "$stage/default.xex" | awk '{print $1}')"
sha_readme="$(sha256sum "$stage/README.md" | awk '{print $1}')"

cat > "$stage/CHANGELOG.md" <<EOF
# Stronghold Xbox 360 — $version

- Commit: \`$commit\`
- Distribution: FreeBoot/RGH/JTAG XEX2 (F-1).
- Build path: pinned XSDK \`elf2xex.py\`; XEX2 section/import inventory and retail-import validation are CI artifacts.
- \`default.xex\` is byte-identical to \`StrongholdXbox360.xex\`.
- No original game data, ripped assets, Aurora plugin, or third-party mirror is included.
- The optional GOD format (M-GOD) is not included until a scene GOD sample has been audited and the container has passed a real mount test.

## Payload SHA-256

\`\`\`text
$sha_main  StrongholdXbox360.xex
$sha_default  default.xex
$sha_readme  README.md
\`\`\`

The archive SHA-256 and the hashes of all published Release assets are recorded in the GitHub Release description and its attached checksum manifest. A checksum file cannot contain its own hash; the Release description is the external trust anchor for the archive and manifest.
EOF

(
  cd "$stage"
  sha256sum StrongholdXbox360.xex default.xex README.md CHANGELOG.md > SHA256SUMS.txt
)
zip_path="$output_dir/Stronghold360-XEX2-FreeBoot.zip"
rm -f "$zip_path"
(
  cd "$output_dir/stage"
  zip -qr "$zip_path" Stronghold360
)
test -s "$zip_path"

# Publish the two raw XEX files as convenience assets alongside the one canonical ZIP.
install -m 0644 "$stage/StrongholdXbox360.xex" "$output_dir/StrongholdXbox360.xex"
install -m 0644 "$stage/default.xex" "$output_dir/default.xex"
install -m 0644 "$stage/CHANGELOG.md" "$output_dir/CHANGELOG.md"
install -m 0644 "$stage/SHA256SUMS.txt" "$output_dir/SHA256SUMS.txt"

(
  cd "$output_dir"
  sha256sum Stronghold360-XEX2-FreeBoot.zip StrongholdXbox360.xex default.xex CHANGELOG.md SHA256SUMS.txt > RELEASE_ASSET_SHA256.txt
)

{
  echo "# Stronghold Xbox 360 — $version"
  echo
  echo "- Commit: \`$commit\`"
  echo "- Download source: this GitHub Release only."
  echo "- Format: F-1 XEX2 for FreeBoot/RGH/JTAG. GOD is not included; M-GOD remains blocked pending a real sample and mount verification."
  echo "- \`default.xex\` and \`StrongholdXbox360.xex\`: byte-identical (\`cmp=0\`)."
  echo "- No original game assets are bundled; copy data from your own licensed installation."
  echo
  echo "## SHA-256 — every published Release asset"
  echo
  echo "\`\`\`text"
  cat "$output_dir/RELEASE_ASSET_SHA256.txt"
  echo "\`\`\`"
  echo
  echo "The attached \`CHANGELOG.md\` lists hashes of the payload binaries and README inside the archive. The Release description is the external hash anchor for the ZIP, changelog, and checksum manifest."
  echo
  manifest_sha="$(sha256sum "$output_dir/RELEASE_ASSET_SHA256.txt" | cut -d ' ' -f1)"
  echo "SHA-256 of attached RELEASE_ASSET_SHA256.txt: $manifest_sha"
} > "$output_dir/RELEASE_NOTES.md"

echo "DISTRIBUTION_PACKAGE_PASS archive=$zip_path"
cat "$output_dir/RELEASE_ASSET_SHA256.txt"
