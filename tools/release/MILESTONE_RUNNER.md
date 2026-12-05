# Final milestone runner contract

Entry point: \`scripts/release-lock-milestones.sh\`; implementation: \`tools/release/milestone_runner.py\`.

## Fail-closed requirements

The GitHub Actions release-lock job first verifies that every cited gate run completed successfully. The runner then requires:

- G1–G9 (including G5b) closed in \`gates.status\`, with numeric run IDs.
- A commit-bound \`evidence/final-milestone.json\` and SHA-256-verified report for every gate.
- At least three independent Stronghold 1 paired terrain edits, two independently identified visual outcomes, a held-out pair, and an independent offline render comparison.
- A 512-entry GM1 comparison with a positive pixel count and zero mismatches.
- At least 10,000 fuzz cases with ASAN and UBSAN passing.
- All systems marked PASS: terrain, MAP, GM1, graphics, buildings, units, menus, input, save/load, audio and video.
- Real FreeBoot/RGH/JTAG console results for hello-xenos, FreeBoot folder launch, Aurora, XeXMenu, DashLaunch Default, controller and dashboard return; a 1080p test; at least eight soak hours; zero errors/crashes; hashed screenshot/log evidence.
- Hashed F-1 XEX2 artifacts: the single \`StrongholdHD.xex\` launch image and \`Stronghold360-XEX2-FreeBoot.zip\`. The staged XEX must match the executable inside the ZIP byte-for-byte. A GOD asset is rejected while M-GOD is pending.

Evidence paths must resolve inside the repository checkout. Missing files, path traversal, stale commit IDs, hash mismatches, omitted systems, or incomplete hardware evidence block v1.0.

## Manifest schema (version 1)

- \`commit\`: exact 40-character SHA of the evaluated commit.
- \`gate_evidence\`: keys G1, G2, G3, G4, G5, G5b, G6, G7, G8, G9. Each contains \`run_id\` matching \`gates.status\` and \`report: {"path": "...", "sha256": "..."}\`.
- \`systems\`: each of the eleven system keys above set to \`PASS\`.
- \`terrain_mapping\`: \`status: PASS\`, \`paired_map_edits >= 3\`, \`distinct_visible_outcomes >= 2\`, \`held_out_pairs >= 1\`, \`offline_render_comparisons >= 1\`.
- \`gm1\`: \`status: PASS\`, \`entries: 512\`, \`compared_pixels > 0\`, \`mismatches: 0\`.
- \`fuzz\`: \`status: PASS\`, \`cases >= 10000\`, \`asan: PASS\`, \`ubsan: PASS\`.
- \`console\`: \`status: PASS\`; recorded model, kernel/dashboard builds, and mod type; all listed launch/interaction fields PASS; resolutions include \`1080p\`; \`soak_hours >= 8\`; zero soak errors/crashes; hashed \`evidence_files\`.
- \`artifacts\`: hashed file references for the single \`StrongholdHD.xex\` executable and the canonical ZIP.
- \`release\`: \`xex_cmp: 0\` (staged StrongholdHD.xex equals the ZIP's StrongholdHD.xex payload), \`format: F-1-XEX2\` while M-GOD is pending.

The manifest is not generated automatically and must never be filled with fabricated PASS values. Current gates G2 and G4–G9 are pending, so the runner must remain blocked until real evidence has been produced and retained.
