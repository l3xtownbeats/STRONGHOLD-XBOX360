#!/usr/bin/env python3
"""Machine-check project workflow invariants that must not drift from REV.78."""
from pathlib import Path

workflow_path = Path(".github/workflows/fast-track.yml")
workflow = workflow_path.read_text(encoding="utf-8")
audit_workflow = Path(".github/workflows/original-map-corpus-audit.yml").read_text(encoding="utf-8")
assert "pull_request:" in audit_workflow and "workflow_dispatch:" in audit_workflow
assert '"unshield"' in audit_workflow and '"-O"' in audit_workflow
assert "CAB_SKIP_INSTALLSHIELD_CONTINUATION" in audit_workflow
assert "roots.extend(path for path in extracted if path is not None)" in audit_workflow
assert "find_map_root 173 project/work/ed" in audit_workflow
assert "--source-set ed_archive173" in audit_workflow
assert "ed-archive173-map-probe-report.json" in audit_workflow

expected_concurrency = (
    "concurrency:\n"
    "  group: stronghold-fast-track-v3-${{ github.ref }}\n"
    "  cancel-in-progress: false\n"
)
assert expected_concurrency in workflow, "REV.78 must preserve active CI runs across new pushes"
assert "cancel-in-progress: true" not in workflow, "new push must not cancel an active evidence run"
assert "python3 tools/tests/test_workflow_policy.py" in workflow
assert "pull_request:\n    branches: [main]" in workflow, "MAP probe PRs must execute the full Fast Track"
assert '"tools/research/map_corpus_probe.c"' in workflow
assert '"tools/research/run_map_corpus_probe.py"' in workflow
assert "run_map_corpus_probe.py --help" in workflow
assert "python3 tools/tests/test_map_corpus_runner.py" in workflow
assert '"tools/tests/test_map_corpus_runner.py"' in workflow
runner = Path("tools/research/run_map_corpus_probe.py").read_text(encoding="utf-8")
assert '"original63": 63' in runner and '"ed115": 115' in runner and '"ed_archive173": 173' in runner and '"ed173": 173' in runner
assert 'choices=("original63", "ed115", "ed173", "ed_archive173")' in runner
assert "probe_sha256" in runner and "map_sha256" in runner and "sqlite3" in runner
assert "-fanalyzer -Ixbox360" in workflow
assert "xbox360/third_party/zlib_blast/blast.c -o /tmp/blast_probe.o" in workflow
assert "map_corpus_probe.o /tmp/map_directory_probe.o /tmp/blast_probe.o" in workflow
probe = Path("tools/research/map_corpus_probe.c").read_text(encoding="utf-8")
assert "entry->compression == 0u || crc_matches" in probe, "raw MAP sections must not depend on a non-applicable CRC"
assert "crc_applicable" in probe and "crc_ok" in probe, "raw MAP section CRC applicability must be explicit"
for section_id in range(1001, 1008):
    assert f"{section_id}u" in probe, f"MAP section {section_id} missing from the batch probe"
assert "if (id == 1003u)" in probe and "section_expected_bytes" in probe
assert "python3 tools/release/scan_console_safety.py" in workflow
assert "python3 tools/release/inspect_xex2.py" in workflow
assert "XENIA Canary — real XEX runtime profile" in workflow
assert 'find "$HOME" -type f -name StrongholdXeniaProfile.log' in workflow, "Xenia cache: profile guest-log fallback is not collected"
assert 'XENIA_GUEST_LOG_FOUND:' in workflow, "Xenia guest-log provenance is not reported"

print("PASS: Fast Track preserves active runs and wires R101, retail-import and Xenia gates")
