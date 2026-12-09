#!/usr/bin/env python3
"""Guard GitHub Actions expression limits for the full-closure workflow."""
from __future__ import annotations

import py_compile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
WORKFLOW = ROOT / ".github/workflows/pcrecomp-startup-closure-lift.yml"
BUILDER = ROOT / "tools/recon/build_stronghold_full_closure.py"
LIMIT = 21_000


def run_blocks(text: str) -> list[tuple[int, int]]:
    lines = text.splitlines()
    blocks: list[tuple[int, int]] = []
    for index, line in enumerate(lines):
        if line.strip() != "run: |":
            continue
        indent = len(line) - len(line.lstrip())
        end = index + 1
        while end < len(lines):
            candidate = lines[end]
            if candidate.strip() and len(candidate) - len(candidate.lstrip()) <= indent:
                break
            end += 1
        block = "\n".join(lines[index + 1 : end])
        blocks.append((index + 1, len(block)))
    return blocks


def main() -> None:
    text = WORKFLOW.read_text(encoding="utf-8")
    blocks = run_blocks(text)
    oversized = [(line, size) for line, size in blocks if size >= LIMIT]
    assert not oversized, f"GitHub Actions run block exceeds {LIMIT} chars: {oversized}"
    assert BUILDER.is_file(), "external full-closure builder is missing"
    assert "python tools/recon/build_stronghold_full_closure.py" in text
    assert text.index('Path("${{ runner.temp }}/startup-function-seeds.json")') < text.index("python tools/stronghold_hd_recomp_prepare.py")
    assert "tools/recon/build_stronghold_full_closure.py" in text.split("sparse-checkout: |", 1)[1]
    assert "${{ runner.temp }}" not in BUILDER.read_text(encoding="utf-8")
    py_compile.compile(str(BUILDER), doraise=True)
    largest = max(size for _, size in blocks)
    print(f"FULL_CLOSURE_WORKFLOW_EXPRESSION_LIMIT_PASS blocks={len(blocks)} largest={largest} limit={LIMIT}")


if __name__ == "__main__":
    main()
