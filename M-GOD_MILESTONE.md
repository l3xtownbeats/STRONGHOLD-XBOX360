# M-GOD — GOD package milestone

Status: **PENDING / LOCAL DUAL-DELIVERY BUILDER IMPLEMENTED; NO COMPLETE PACKAGE OR HARDWARE ACCEPTANCE**.

## Required evidence

- Owner-approved GOD install path (2026-12-04): `Content/0000000000000000/53545250/00007000/`. The TitleID `53545250` is sourced only from `xbox360/title-id.cmake`; `00007000` (`0x00007000`) is the Games on Demand content-type directory. This fixes the target parent path, not the package's internal STFS metadata or file layout.
- Expected GOD package shape to verify against the source-locked sample: a Content ID header file alongside a matching `.data/` directory containing `DataNNNN` payloads and their hash structures. Do not place a loose `default.xex` directly in the `00007000/` directory or fabricate these files. References: https://consolemods.org/wiki/Xbox_360:Playing_Game_Backups and https://rrock.dev/posts/2026/09/xbox360_god_to_xex_converter/.
1. Confirm the project's single TitleID from `xbox360/title-id.cmake`; no duplicate TitleID constants may be introduced.
2. Obtain a real, lawfully available reference GOD package from a comparable scene/project. Preserve the reference file hash and document its provenance.
3. Inspect and document the actual STFS/GOD container structure and metadata from that reference. Do not invent header fields, content IDs, file-table layout, padding or naming conventions.
4. A local fail-closed builder now exists at `tools/release/build_dual_delivery.py`. It invokes the MIT-licensed xVerter 1.5.0 API at the pinned commit, targets the source-verified project TitleID `53545250` and GOD content type `00007000`, performs a full GOD hash-tree readback, extracts the newly built GOD, and compares every file path and SHA-256 with the standalone XEX tree. It refuses to run unless the complete original resource tree and its independently pinned SHA256SUMS manifest are present. This is a local candidate builder, not an accepted release writer.
5. Run the builder with the full original 2001 data tree and a source manifest. Preserve the resulting package hash and parity report privately.
6. Mount the built GOD package on an actual Xbox 360 dashboard/Aurora. Record the title tile and mount/launch results.
7. Extract the mounted container's XEX and prove byte identity with the standalone `default.xex` using `cmp`.
8. Preserve the sample hash, parser report, built package hash, mount evidence, extraction proof, and a successful CI evidence run. Only then may M-GOD be marked CLOSED.

## Release policy while pending

F-1 XEX2 remains the only production/release-authorized format until M-GOD closes. The new D1/D2 packager may create a private local candidate only after the complete original asset tree passes source-manifest and inventory gates. No placeholder GOD, renamed ZIP, invented metadata, or GOD candidate may be published as a verified release. Once M-GOD closes, GOD can be added as a second authorized delivery while standalone XEX remains available.
## Independent implementation reference (source review only)

A code-level reference is pinned in `SOURCE_LOCK.json`:

- Repository: `blank-query/xverter`
- Commit: `41e4bc75977a2e864c2faca0fa1e7943de7daf28`
- License: MIT
- Relevant sources: `xverter/formats/god.py` and `xverter/formats/stfs.py`
- Purpose: independently compare SVOD part layout, subpart hashing, backward master-hash-table chaining, STFS/GOD metadata and read-after-write verification.

The reviewed GoD implementation describes 4 KiB data blocks, 204 data blocks per subpart, up to 203 subparts per `DataNNNN` part, a 4 KiB master hash table at the start of each part, 4 KiB subpart hash tables and a master-hash chain sealed by the GOD header. Its header parser/writer also documents content type `0x00007000`, the little-endian part count at `0x3A0`, and the header/MHT digests. These are comparative source observations, not yet the project's accepted binary-format contract.

**Evidence boundary remains unchanged:** xVerter source is not a real GOD container. M-GOD remains OPEN until a lawful reference container is pinned by SHA-256 and provenance, the generated output is compared against it, and actual Xbox 360 FreeBoot/Aurora mount + launch + extracted-XEX byte-identity are recorded. No GOD writer is enabled in the release pipeline before those gates pass.


## REV.90 — dual-delivery local candidate builder

- Added `tools/release/build_dual_delivery.py` and `docs/DUAL_DELIVERY_LOCAL.md`.
- Both formats originate from one game tree containing the same built XEX and original `data/` payload.
- D1 uses xVerter's pinned MIT API and reads back the complete GoD hash tree; the resulting GOD is extracted and compared against the D2 directory by file path and SHA-256.
- D2 has `default.xex`, byte-identical `StrongholdXbox360.xex`, and the same `data/` tree.
- The builder refuses incomplete source trees, missing original `stronghold.mlb` / `sh.tex` / `fx` / `binks`, insufficient historical resource counts, bad source-manifest hashes, wrong XEX TitleID, wrong GOD content type, xVerter version drift, failed GOD readback, or file-tree mismatch.
- Output is staged in a temporary sibling directory and atomically renamed only after readback and SHA256SUMS verification. The source tree is not modified.
- Outputs contain proprietary game data and are for local private use; public CI/release upload is explicitly disabled.
- This tooling does not close M-GOD. Full-source manifest, real GOD reference sample, physical Aurora/Freeboot mount+launch, and mounted inner-XEX `cmp=0` remain required. No package was generated in this revision because the current library asset set is partial.


## REV.96 — additional USB/FAT32 loose tree

- The local builder now also creates optional D3 USB/FAT32 loose content under the same title/content path, containing the same `default.xex` + `data/` payload as D2.
- It computes a path+SHA-256 tree parity report against D2 and refuses any single file larger than 4,294,967,295 bytes. It does not split content without runtime segment support.
- This is an additional local copy method; the required distribution targets remain D1 GOD and D2 standalone XEX. D3 does not close M-GOD and is not a physical USB mount test.
