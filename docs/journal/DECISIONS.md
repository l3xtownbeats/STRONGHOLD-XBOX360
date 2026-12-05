# DECISIONS — append-only

## d0001 — 2026-12-05 — W01 artifact identity [DECIDED]
- **Question:** Which build output can satisfy W01?
- **Decision:** Only GATE-A output StrongholdHD.xex, built from the exact current branch HEAD and uploaded as a non-empty XEX2 artifact, is eligible. Xenia must consume that exact artifact and record its SHA-256.
- **Reason:** K4 is a controller-only diagnostic XEX; historical REV.91 packages and host-test binaries are not the current Stronghold HD executable.
- **Review condition:** Only if the workflow's documented artifact contract changes and source/HEAD identity remains verifiable.

## d0002 — 2026-12-05 — No gate bypass [DECIDED]
- **Decision:** A green asset-stage or K4 diagnostic build cannot substitute for GATE-A + Stronghold XEX2 + Xenia Canary on one exact HEAD.
- **Reason:** These gates prove different layers.
- **Review condition:** None; this is W01 acceptance.

## d0003 — 2026-12-05 — Minimal CI-unblocking fixes [DECIDED]
- **Decision:** A source change outside the immediate runtime critical path may be fixed only when it blocks the required W01 CI path; use the smallest type-correct change and keep its existing regression test.
- **Reason:** The atlas commit introduced a GCC -Werror failure from comparing a uint16_t field with UINT32_MAX. The check was impossible; removing it preserves the field's actual range and unblocks validation.
- **Review condition:** Revisit if the source field width or registry format changes.
