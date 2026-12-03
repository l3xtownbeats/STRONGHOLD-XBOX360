# G2 — paired Stronghold 1 MAP experiment protocol

## Purpose and evidence boundary

This protocol turns the unresolved G2 question into a reproducible experiment: which serialized tile layer(s) change when a known terrain operation is performed in the original Stronghold 1 editor, and whether those changes can be correlated with the independently visible terrain/texture outcome.

The repository tool `diff_stronghold_maps` compares two original-format MAP files. It reports exact per-tile changes in known tile-sized sections, with special attention to sections 1036 and 1037. It does **not** infer terrain semantics, produce a GM1 lookup table, or close G2 on its own.

The C implementation validates both MAP containers and decompresses sections through the project's checked parser. Candidate section widths are the audited 80,400-value layouts. An unavailable or wrong-sized section is reported as unavailable; it is not guessed or coerced.

## Required source maps

Use original Stronghold 1 (2001) map files and the original Stronghold 1 in-game map editor for the experimental edits. Do not substitute a Crusader or Crusader Extreme map, a Definitive Edition editor, or an external editor's interpretation of section semantics.

For each experiment, preserve:
- `baseline.map`: a byte-for-byte copy of the starting SH1 map before the controlled edit.
- `edited.map`: the same map after exactly one controlled terrain/texture operation.
- A screenshot from the SH1 editor or game showing the edited region and the resulting visible terrain.
- A short record of the exact operation, terrain type, editor/game version, map name, and the edited screen-tile coordinates or brush bounds.

Do not overwrite the baseline. Verify and record both input SHA-256 hashes before analysis.

## Experimental design

1. Start from a known SH1 map and make a byte-for-byte baseline copy.
2. Open a separate copy in the original SH1 editor. Keep map size, orientation, and all unrelated settings unchanged.
3. Perform exactly one isolated operation in a small, unambiguous region. Examples are one deliberate terrain/texture change or one controlled terrain-variation change. Do not combine terrain, height, vegetation, building placement, and map-property edits in one pair.
4. Save as a new MAP file. Capture an editor/game screenshot before making another operation.
5. Repeat with independent edits in different regions and, where possible, a second starting SH1 map. Include repeated instances of the same visible outcome and at least two distinct terrain/texture outcomes.
6. Reserve at least one independently edited map pair as a held-out check. Do not use it to devise the candidate mapping; use it only after the mapping rule has been proposed.
7. For every run, preserve the original pair, input hashes, command line, three CSV reports, and visual evidence together.

The operation's visible result must be identified from the SH1 screenshot/editor state, not inferred from the values in sections 1036/1037. This avoids circularly labelling a numeric class using the same numeric class being investigated.

## Run the comparator

Build the host tool from the repository root:

```sh
gcc -std=c17 -Wall -Wextra -Werror -Ixbox360 \\
  xbox360/map_directory.c xbox360/map_tiles.c \\
  xbox360/third_party/zlib_blast/blast.c \\
  xbox360/tools/diff_stronghold_maps.c \\
  -o diff_stronghold_maps
```

Run it with a new output prefix inside an existing directory:

```sh
mkdir -p g2-results/experiment-01
sha256sum baseline.map edited.map \\
  | tee g2-results/experiment-01/input-sha256.txt
./diff_stronghold_maps baseline.map edited.map \\
  g2-results/experiment-01/pair
```

The comparator writes:

- `pair.sections.csv` — presence/layout result and exact changed-tile/changed-byte counts for each candidate layer.
- `pair.changed.csv` — every serialized tile where any comparable candidate layer changed; includes serialized row/column and screen coordinates, section IDs, and before/after values.
- `pair.focus.csv` — the subset of changed tiles where section 1036 or 1037 changed, with before/after values for every comparable candidate layer.

The tool returns non-zero if both maps cannot be parsed, a report cannot be written, or there are no comparable candidate layers. `MISSING_*` and `DECODE_OR_SIZE_MISMATCH` statuses are evidence gaps, not zeros.

## Candidate layers included

The report includes tile-sized sections 1001, 1002, 1003, 1004, 1005, 1006, 1007, 1008, 1009, 1010, 1012, 1020, 1021, 1026, 1028, 1029, 1030, 1033, 1036, 1037, 1043, 1045, and 1049 with their audited element widths. This wider comparison is intentional: it can reveal that an operation changes a supporting terrain/height/cache layer rather than 1036/1037 alone.

## Acceptance criteria for a G2 mapping proposal

A candidate mapping is not accepted from one pair, a raw correlation, or a section-size match. Before proposing closure, the evidence bundle must show:

- Multiple independent SH1 edits with exact, localized per-tile differences.
- Repeated results for the same independently identified visible terrain outcome.
- Distinct outcomes that produce distinguishable and repeatable value changes.
- A documented treatment of secondary changes in layers such as 1001, 1002, 1003, 1005, and 1008.
- A proposed 1036/1037-to-resource or GM1 relationship that predicts the observed outcome, rather than a post-hoc lookup fitted to all samples.
- A held-out SH1 map pair where the proposed mapping predicts the independently observed outcome without refitting.
- Screenshots, map hashes, raw MAP pairs, reports, and a successful reproducible CI evidence run.

The current Sourcehold/Crusader wiki notes are background clues only. They are not a substitute for Stronghold 1 ground truth. Until these criteria pass, G2 stays OPEN and no terrain lookup table may be used in production rendering.

 
## Automated evidence-bundle integrity gate

`tools/release/validate_g2_evidence.py` validates a submitted `g2-evidence.json` bundle before it can be considered for G2 review. It checks SHA-256 of both original MAP inputs, the presence of the screenshot and all three comparator reports, independent labels/operation metadata, minimum repeated training samples, at least two outcomes, and a held-out prediction record. It does not infer terrain semantics or automatically close G2; the held-out prediction must still be reviewed against the independently captured Stronghold 1 editor screenshot.

Run:

```sh
python3 tools/release/validate_g2_evidence.py g2-evidence/
```

The validator intentionally fails closed. Synthetic fixtures in host CI test its integrity checks but are not G2 evidence and do not count toward gate closure.


## REV.29 — holdout lifecycle (R16)

A held-out pair is used exactly once, only after the mapping rule has been frozen and the prediction recorded. Immediately after its outcome is revealed, mark its pair ID as consumed, move that pair into the training set for subsequent analysis, and never reuse it as a future held-out sample. Every later validation cycle must use a newly created independent pair from the original Stronghold 1 editor. Preserve a small holdout history (pair ID, first-use revision, predicted outcome, revealed outcome, and promotion-to-training revision) with the evidence bundle. Do not tune a rule against a consumed holdout and then report that same pair as independent validation.


### R16 validator enforcement — REV.29 follow-up

The manifest must include `holdout_history: []` before any held-out pair has been consumed. After a holdout is revealed, move that experiment to `role: "training"` and append one immutable history row containing `experiment_id`, `first_use_revision`, `predicted_outcome`, `revealed_outcome`, and `promoted_to_training_revision`. The validator rejects a consumed ID that remains `held_out`, is absent from the current training set, is duplicated in history, or lacks audit values. A later holdout must use a new experiment ID and new original-editor MAP pair. This is a structural anti-reuse check; provenance and the authenticity of editor evidence still require human review.
