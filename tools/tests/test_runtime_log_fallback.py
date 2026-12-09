#!/usr/bin/env python3
"""Guard the best-effort runtime crash-log volume fallback order."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]


def main() -> None:
    source = (ROOT / "xbox360/main.c").read_text(encoding="utf-8")
    start = source.index("static bool runtime_fault_log_open(void)")
    end = source.index("\nstatic bool runtime_fault_log_close(void)", start)
    body = source[start:end]

    cache_path = '"cache:\\\\StrongholdXbox360.log"'
    device_path = '"device:\\\\storage\\\\StrongholdXbox360.log"'
    assert cache_path in body, "cache-volume fallback is missing"
    assert device_path in body, "device-storage fallback was removed"
    assert body.index(cache_path) < body.index(device_path), (
        "the known-mounted cache volume must be tried before optional device storage"
    )
    assert "for (size_t path_index = 0u;" in body
    assert "if (NT_SUCCESS(last_status) && runtime_fault_log_handle != 0u)" in body
    assert "runtime_fault_log_handle = 0u;" in body
    assert "runtime log: NtCreateFile failed on all %u paths" in body
    assert 'runtime_log_line("INFO", "TITLE_START", STATUS_SUCCESS);' in body

    closure_workflow = (
        ROOT / ".github/workflows/pcrecomp-startup-closure-lift.yml"
    ).read_text(encoding="utf-8")
    assert '--cache_root="$CACHE_ROOT"' in closure_workflow
    assert "--mount_cache=true" in closure_workflow, (
        "full-closure Xenia invocation must explicitly mount cache:"
    )

    print("PASS: runtime crash logger cache fallback and Xenia cache mount are guarded")


if __name__ == "__main__":
    main()
