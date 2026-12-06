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

## 2026-12-06 — FIX-CI / public asset exposure containment

- Module: public source policy, ARHIVE inventory, CI policy tests.
- Symptom: 44 original Stronghold HD and HD VIDEO RAR volumes were tracked in the public Git tree; CI explicitly allowed them under ARHIVE.
- Root cause: `test_public_asset_exclusion.py` and `ARHIVE_LOCK.json` encoded a public-archive exception, contrary to the code-only repository requirement.
- Fix: remove all 44 RAR payloads from the current public tree; replace the allow-list with a deny-all public payload policy; update CI checks and ARHIVE documentation. Source archives remain in the user's Library and are not deleted there.
- Verification: Fast Track CI triggered by this commit.
- Limitation: this GitHub integration cannot rewrite repository history or create/configure a new private repository. Historical blobs remain reachable until an authorized Git remote credential and private destination are available.

## 2026-12-06 — FIX-CI cycle 1: policy fixture failure

- Module: `tools/tests/test_verify_archive_lock.py`.
- Symptom: the first CI run after removing the 44 public RAR volumes failed in the old synthetic archive-lock test.
- Root cause: the fixture still created and expected an allow-listed public RAR archive and asserted the retired `.github/workflows/archive-lock.yml` workflow.
- Fix: replace the old allow-list fixture with a code-only acceptance test and a synthetic RAR rejection test against the new public-source policy.
- Verification: rerun Fast Track CI on the follow-up commit.

## 2026-12-06 — FIX-CI cycle 2: distribution package identity mismatch

- Module: FreeBoot distribution and diagnostic prerelease packagers.
- Symptom: host test suite failed at `verify_release_assets.py` with `RELEASE_ARCHIVE.json does not describe the requested archive`.
- Root cause: the release tests had been renamed to `StrongholdHD`, but both packager scripts still created a `Stronghold360/` directory and generated `Stronghold360-*.zip` archive metadata.
- Fix: align the staged directory, archive names and restore instructions with the single canonical `StrongholdHD` project identity.
- Verification: Fast Track CI rerun on this commit; XEX2 step remains gated on host tests.
