# M-GOD — GOD package milestone

Status: **PENDING / NOT IMPLEMENTED**.

## Required evidence

- Proposed GOD/STFS container content type: 0x00040000, as specified for this project patch. This value is a target to verify against the real sample, not a validated container field; the builder must not emit a GOD package until the sample confirms the structure and metadata.
1. Confirm the project's single TitleID from `xbox360/title-id.cmake`; no duplicate TitleID constants may be introduced.
2. Obtain a real, lawfully available reference GOD package from a comparable scene/project. Preserve the reference file hash and document its provenance.
3. Inspect and document the actual STFS/GOD container structure and metadata from that reference. Do not invent header fields, content IDs, file-table layout, padding or naming conventions.
4. Implement a builder that emits the required GOD content container (target package type/content metadata to be derived from the reference, not assumed).
5. Mount the built GOD package on an actual Xbox 360 dashboard/Aurora. Record the title tile and mount/launch results.
6. Extract the mounted container's XEX and prove byte identity with the F-1 `StrongholdXbox360.xex` using `cmp`.
7. Preserve the sample hash, parser report, built package hash, mount evidence, extraction proof, and a successful CI evidence run. Only then may M-GOD be marked CLOSED.

## Release policy while pending

F-1 XEX2 is the only supported package format until M-GOD closes. No placeholder GOD, renamed ZIP, invented metadata, or “almost ready” GOD file may be published. Once closed, GOD can be added as a second GitHub Release asset while XEX2 remains available.
