#!/usr/bin/env python3
"""Machine-check project workflow invariants that must not drift from REV.78."""
from pathlib import Path

workflow_path = Path(".github/workflows/fast-track.yml")
workflow = workflow_path.read_text(encoding="utf-8")

expected_concurrency = (
    "concurrency:\n"
    "  group: stronghold-fast-track-v3-${{ github.ref }}\n"
    "  cancel-in-progress: false\n"
)
assert expected_concurrency in workflow, "REV.78 must preserve active CI runs across new pushes"
assert "cancel-in-progress: true" not in workflow, "new push must not cancel an active evidence run"
assert "python3 tools/tests/test_workflow_policy.py" in workflow
assert '"tools/release/build_dual_delivery.py"' in workflow
assert '"tools/tests/test_dual_delivery.py"' in workflow
assert '"tools/tests/test_xverter_contract.py"' in workflow
assert '"tools/release/create_source_manifest.py"' in workflow
assert '"tools/tests/test_source_manifest.py"' in workflow
assert "python3 tools/tests/test_source_manifest.py" in workflow
assert "blank-query/xverter.git@41e4bc75977a2e864c2faca0fa1e7943de7daf28" in workflow
assert "python3 tools/tests/test_xverter_contract.py" in workflow
assert "python3 tools/tests/test_dual_delivery.py" in workflow
assert "D3_USB" in Path("tools/release/build_dual_delivery.py").read_text(encoding="utf-8")
assert "validate_fat32_payload" in Path("tools/release/build_dual_delivery.py").read_text(encoding="utf-8")
delivery_tool = Path("tools/release/build_dual_delivery.py").read_text(encoding="utf-8")
assert "xverter_api.convert" in delivery_tool and "verify_only=True" in delivery_tool
assert "god_title_root" in delivery_tool and 'f"{TITLE_ID:08X}"' in delivery_tool
assert "public_upload_allowed" in delivery_tool and "0x00007000" in delivery_tool
assert "xbox360/title-id.cmake" in delivery_tool and "read_project_title_id" in delivery_tool
assert "TITLE_ID = 0x53545250" not in delivery_tool, "TitleID must not be duplicated outside title-id.cmake"
assert '"delete.ani"' in delivery_tool and '"sword.ani"' in delivery_tool
assert '"help"' in delivery_tool and '.bik' in delivery_tool and '.wav' in delivery_tool
assert "pull_request:\n    branches: [main]" in workflow, "MAP probe PRs must execute the full Fast Track"
assert '"tools/research/map_corpus_probe.c"' in workflow
assert "-fanalyzer -Ixbox360" in workflow
assert "xbox360/third_party/zlib_blast/blast.c -o /tmp/blast_probe.o" in workflow
assert "map_corpus_probe.o /tmp/map_directory_probe.o /tmp/blast_probe.o" in workflow
assert "python3 tools/release/scan_console_safety.py" in workflow
assert "python3 tools/release/inspect_xex2.py" in workflow
assert "XENIA Canary — real XEX runtime profile" in workflow
present_source = Path("xbox360/xenia_headless_present.c").read_text(encoding="utf-8")
present_header = Path("xbox360/xenia_headless_present.h").read_text(encoding="utf-8")
assert "STRONGHOLD_XENIA_PRESENT_BUFFERS = 2u" in present_source
assert "buffers[2]" in present_header and "fence_pending[2]" in present_header
assert "test_xenia_headless_present_fast" in workflow, "two-buffer Xenia presenter regression must run in Fast Track"
assert 'find "$HOME" -type f -name StrongholdXeniaProfile.log' in workflow, "Xenia cache: profile guest-log fallback is not collected"
assert 'XENIA_GUEST_LOG_FOUND:' in workflow, "Xenia guest-log provenance is not reported"

print("PASS: Fast Track preserves active runs and wires R101, retail-import and Xenia gates")
