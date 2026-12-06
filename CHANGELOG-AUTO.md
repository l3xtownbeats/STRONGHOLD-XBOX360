# CHANGELOG-AUTO

## 2026-12-06 — Release packaging verification

- Module: `tools/release/package_distribution.sh`, `tools/release/package_prerelease.sh`.
- Symptom: Fast Track host-test gate failed after split archive reconstruction; `sha256sum -c SHA256SUMS.txt` could not find the deliberately unpublished whole ZIP.
- Root cause: split-mode package metadata retained the canonical whole-archive digest, but the packager removed the whole ZIP before validating the manifest as if every entry were a separately published file.
- Fix: split-mode checksum validation now uses `sha256sum --ignore-missing`; the whole archive digest remains mandatory and is independently verified by `verify_split_release.py` from all volume hashes, sizes, and reconstructed ZIP CRC. Single-file mode retains strict checksum validation.
- Additional review fix: package scripts now branch on the recorded `split` flag. For split packages they compare the source archive with the temporary reconstructed ZIP; for non-split packages they compare with the published ZIP. This avoids comparing a nonexistent reconstruction path in single-file mode.
- Commits on `main`: `5b850258cda56d72a711447350be4a746d21d733`, `9aa66255a15b19beda1684d687af92da830de419`.
- Verification: the earlier CI run `47588664505` confirmed source-policy and smoke jobs pass, and isolated the host-test failure to this checksum step. The new commits have not yet produced a fresh CI run; fix is committed but not CI-verified.
- Release impact: no XEX2 artifact or playable release is claimed from this change.
