# M-GOD — GOD package milestone

Status: **PENDING / NOT IMPLEMENTED**.

## Required evidence

- Owner-approved GOD install path (2026-12-04): `Content/0000000000000000/53545250/00007000/`. The TitleID `53545250` is sourced only from `xbox360/title-id.cmake`; `00007000` (`0x00007000`) is the Games on Demand content-type directory. This fixes the target parent path, not the package's internal STFS metadata or file layout.
- Expected GOD package shape to verify against the source-locked sample: a Content ID header file alongside a matching `.data/` directory containing `DataNNNN` payloads and their hash structures. Do not place a loose `default.xex` directly in the `00007000/` directory or fabricate these files. References: https://consolemods.org/wiki/Xbox_360:Playing_Game_Backups and https://rrock.dev/posts/2026/09/xbox360_god_to_xex_converter/.
1. Confirm the project's single TitleID from `xbox360/title-id.cmake`; no duplicate TitleID constants may be introduced.
2. Obtain a real, lawfully available reference GOD package from a comparable scene/project. Preserve the reference file hash and document its provenance.
3. Inspect and document the actual STFS/GOD container structure and metadata from that reference. Do not invent header fields, content IDs, file-table layout, padding or naming conventions.
4. Implement a builder that emits the required GOD content container (target package type/content metadata to be derived from the reference, not assumed).
5. Mount the built GOD package on an actual Xbox 360 dashboard/Aurora. Record the title tile and mount/launch results.
6. Extract the mounted container's XEX and prove byte identity with the F-1 `StrongholdXbox360.xex` using `cmp`.
7. Preserve the sample hash, parser report, built package hash, mount evidence, extraction proof, and a successful CI evidence run. Only then may M-GOD be marked CLOSED.

## Release policy while pending

F-1 XEX2 is the only supported package format until M-GOD closes. No placeholder GOD, renamed ZIP, invented metadata, or “almost ready” GOD file may be published. Once closed, GOD can be added as a second GitHub Release asset while XEX2 remains available.
