# REV.86 — opaque MAP section profiling (1014 / 1091)

**Scope:** add byte-level profiling for original MAP sections 1014 and 1091 to the existing host-only MAP corpus probe. This is instrumentation, not a semantic decoder.

## Change
- The probe now visits section IDs 1014 and 1091.
- Both are treated as opaque byte streams (element width 1) and receive the existing bounded byte histogram, min/max, zero count, distinct-byte count and existing decode path; compressed sections enforce their inner CRC, while raw sections have no stored CRC.
- Existing sections retain their prior element-width handling.
- No section fields, record stride, tree IDs, pointer encoding, or gameplay meaning are inferred.
- The probe still enforces the 8 MiB per-section/file bound and rejects failed decompression/CRC.

## Evidence boundary
- Original Stronghold 1 inventory records section 1014 as 312,000 decoded bytes in each of 63 original maps. The quotient 312,000 / 156 = 2,000 is a candidate fixed-record count only; this patch does **not** promote 156 bytes to a proven record size.
- Section 1091 has variable decoded sizes across the audited original corpus. It is profiled bytewise without assuming a common header or record model.
- Sourcehold's cross-game wiki calls 1014 a tree array, but that is not sufficient proof of Stronghold 1 field semantics. The implementation therefore avoids that label.
- The earlier 115-map ED/private corpus is not merged into the 63-map original-install corpus. Reports must retain source-set identity.

## Validation status
- Source edit committed on `rev83-opaque-section-profiling`.
- Local compiler/host execution and CI run are **PENDING**; no PASS is claimed in this commit.
- CI must show successful bounded decode for 1014/1091 on all 63 original maps and CRC PASS for every compressed instance before any structural hypothesis is evaluated.
- `ARHIVE/` is unchanged. No proprietary asset bytes are added. No NAND/flash API or runtime dependency is introduced.

## Next evidence gate
Use the resulting per-map byte histograms and raw-section SHA-256 values to group 1014/1091 variants. Then compare aligned offsets and candidate 156-byte boundaries across all original maps. A candidate field is accepted only if it survives cross-map invariants and is independently correlated with original Stronghold 1 ground truth; contradictions reject the hypothesis.

## REV.84 integrity-report correction

The JSON probe distinguishes CRC applicability from successful decoding. For raw (compression == 0) directory sections, output is crc_applicable:false and crc_ok:null: the decoder internal success sentinel is not reported as a CRC match because the container stores no CRC field for raw sections. Compressed sections report crc_applicable:true and a boolean crc_ok. Raw sections remain subject to exact stored/uncompressed-size validation.

## REV.86 CI wiring

- Fast Track now runs for pull requests that touch this probe, its MAP decoder dependencies, or the workflow policy.
- The host probe and `map_directory.c` compile with GCC `-fanalyzer -Werror`.
- Pinned third-party Mark Adler `blast.c` is compiled separately with `-Wall -Wextra -Werror`; GCC's analyzer reports a false-positive negative-index path at its upstream `extra[symbol]` lookup, so the third-party source is not included in the project-owned `-fanalyzer` pass.
- This is a compile gate, not evidence that the 63-map corpus probe has run. Real corpus execution and semantic conclusions remain pending.

- `tools/research/run_map_corpus_probe.py` is the batch entry point: it enforces separate 63-map `original63`, 115-map `ed115` (private/reference), and 173-map `ed_archive173` (public ED archive) identities, hashes every input, runs unique MAP hashes concurrently, and caches successful JSON by source-set + probe SHA-256 + MAP SHA-256 in SQLite. It writes one corpus report and never modifies source MAPs.

## REV.86 typed profile: sections 1001–1007

- The probe visits all seven IDs in one invocation.
- Measured widths are encoded explicitly: 1001/1002 = 16-bit little-endian; 1003 = 32-bit little-endian; 1004/1005/1006 = 8-bit. Section 1007 is reported bytewise as an opaque stream; no size or field semantics are assumed.
- For 1001–1006, the measured shape gate is 80,400 elements at the corresponding width. Section 1007 has no inferred element count.
- The 32-bit statistics path uses a bounded allocation and sorted-value distinct counting; 8/16-bit paths are bounds-checked before histogram/seen indexing.
- Direct 1001-to-GM1 indexing remains disproved. This instrumentation does not assign GFX IDs to GM1 records and does not infer gameplay semantics.

## REV.87 corpus-runner hardening

- Every successful C-probe response is now checked against the exact 12-section REV.86 inventory; present sections must have `decode_ok:true`.
- Compression metadata is validated: raw sections must report CRC as not applicable; compressed sections must report an actual successful CRC.
- The C-reported input path and byte length must match the runner's selected MAP.
- The MAP is SHA-256 hashed again after probe execution. If it changed during execution, the result is rejected and is not cached.
- Added a hermetic integration test with 63 deterministic fixture paths. It exercises SHA-256 deduplication, SQLite cache reuse, source-set count isolation, and rejection of an input modified by the probe.
- Fast Track now executes that integration test and the path filter includes the test itself.

**Evidence boundary:** these are runner and workflow safeguards. The fake-probe integration test does not decode real Stronghold MAP data. Real original63/ed115/ed_archive173 corpus execution remains pending, as do semantic interpretation and Xbox 360 hardware acceptance.

- REV.87 also revalidates every SQLite cache hit against the current MAP path, size, hash, 12-section schema and CRC-applicability rules; corrupted cache rows fail closed.
- The runner hashes its own probe executable again before report publication and rejects a mid-run executable change.
- Integration coverage includes deliberate cache-row corruption and confirms the runner refuses the stale/invalid result.
- The fixture matrix now includes valid raw + compressed sections, an invalid raw CRC-applicability declaration, and a compressed section with a failed CRC; only the valid profile is accepted.


## REV.88 batch size-hypothesis report

The corpus runner now emits `opaque_section_profiles` in the same whole-corpus JSON report:
- Section 1014: per-map decoded byte counts, size frequencies, divisibility by the candidate 156-byte stride, and candidate quotient counts. This is arithmetic evidence only; it does not establish a record layout or field semantics.
- Section 1091: per-map decoded byte counts and distinct-size frequencies only. It remains an opaque stream.
- Missing sections remain explicitly marked absent. No bytes are interpreted as fields, no CRC rule changes, and no proprietary asset is uploaded.
- The Fast Track path filter includes the runner and its integration test, so edits to this batch analysis trigger the CI gate.

## REV.87 archive-audit correction

- The first immutable-source security run scanned all 63 pinned RAR volumes with ClamAV and passed RAR integrity tests plus extraction of both original and ED sets.
- Its subsequent cabinet expansion step failed on `data1.cab`: the generic fallback treated an extension-matched file as a 7-Zip CAB after a successful test, but extraction returned “Is not archive”. The complete MAP probes were correctly skipped after that failure.
- The scanner now classifies cabinet formats by their four-byte signatures: InstallShield `ISc(` is routed to Unshield; Microsoft CAB `MSCF` is routed to 7-Zip. Unknown signatures are recorded with path, size, SHA-256 and magic bytes, not falsely reported as expanded.
- Unsupported/unexpanded cabinet records are emitted to `cab-unpack-audit.json`; extracted-directory ClamAV status is labelled separately from cabinet-expansion completeness.
- The archive audit now runs for relevant PR changes as well as manual dispatch and pushes to main. Workflow-policy regression checks guard the signature branches and the `None` extraction filtering.
- These changes have not yet been executed against the source archives. The prior CAB expansion attempt remains a failure; the corrected run is pending.

## REV.87 public ED corpus count correction

- The corrected archive-audit run `47321366632` completed source-volume ClamAV, original + ED RAR integrity tests/extraction, extracted-tree ClamAV, CAB expansion, and native probe compilation successfully.
- It then failed before invoking either MAP probe because the public ED archive root contained **173 MAP files**, while the workflow still requested 115. The root finder correctly refused to silently truncate or merge sets.
- The 115-map `ed115` set belongs to a distinct private/reference corpus and remains a supported runner identity. The pinned public archive is now `ed_archive173`; the runner accepts all three explicit counts: original63=63, ed115=115, ed_archive173=173.
- The archive workflow now discovers exactly 173 ED MAPs and runs them as `ed_archive173`, preserving the 63 original maps as a separate `original63` run. Integration tests assert both 115 and 173 count boundaries.
- The failed run did **not** execute either corpus probe. The corrected rerun is pending; no 63/173 per-map decode/CRC totals are claimed yet.


## REV.90 source-set distinction

The pinned `ARHIVE/MAP + GM1 + TGX ED` multi-volume archive extraction produced 173 MAP file paths in CI. This is not the same input set as the previously measured 115-map ED/private corpus. The corpus runner therefore now has a third explicit key, `ed_archive173`, alongside `ed115` and `original63`. No 173-map archive result is relabelled as ED115; the 115-map set remains a distinct corpus and must be run only against its own source root.
