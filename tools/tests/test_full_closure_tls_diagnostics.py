#!/usr/bin/env python3
"""Guard early CRT TLS diagnostics against title-log truncation."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "xbox360/main.c"


def main() -> None:
    text = SOURCE.read_text(encoding="utf-8")
    early = text.index("FULL_CLOSURE_TLS_EARLY")
    verbose = text.index("FULL_CLOSURE_SEH_FS_WRITES")
    assert early < verbose, "TLS evidence must be emitted before verbose SEH traces"
    for marker in (
        "alloc_return=0x%08X",
        "FULL_CLOSURE_TLS_GUEST_GLOBAL ptd_index=",
        "FULL_CLOSURE_CRT_ONEXIT_TABLE begin=0x%08X/%u end=0x%08X/%u",
        "FULL_CLOSURE_CRT_INIT_ENTRY index=%u va=0x%08X",
        "api_cache_index=0x%08X",
        "FULL_CLOSURE_TLS_SLOT index=%u used=1 thread_found=%u value=0x%08X",
        "FULL_CLOSURE_CRT_PTD slot=%u slot_valid=%u thread_found=%u ",
        "FULL_CLOSURE_FLS_API alloc_calls=%u callback=0x%08X",
    ):
        assert marker in text, f"early TLS evidence missing: {marker}"
    closure_workflow = Path(
        ".github/workflows/pcrecomp-startup-closure-lift.yml"
    ).read_text(encoding="utf-8")
    assert "00539400:00539680" in closure_workflow
    assert "0053BF80:0053C200" in closure_workflow
    print("PASS: compact CRT TLS/API-cache evidence precedes verbose guest traces")


if __name__ == "__main__":
    main()
