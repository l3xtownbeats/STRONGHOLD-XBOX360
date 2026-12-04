#!/usr/bin/env python3
"""Guard XSDK/Xenos vertex-location semantics used by the TGX textured quad."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
VERTEX_SHADER = ROOT / "xbox360" / "tgx.vert"
MAIN_SOURCE = ROOT / "xbox360" / "main.c"

shader = VERTEX_SHADER.read_text(encoding="utf-8")
main = MAIN_SOURCE.read_text(encoding="utf-8")
inputs = {
    name: int(location)
    for location, name in re.findall(
        r"layout\\s*\\(\\s*location\\s*=\\s*(\\d+)\\s*\\)\\s*in\\s+\\w+\\s+(\\w+)",
        shader,
    )
}
expected_inputs = {"a_position": 0, "a_uv": 2}
if inputs != expected_inputs:
    raise SystemExit(f"TGX vertex locations mismatch: expected {expected_inputs}, got {inputs}")

layout = re.search(
    r"static\\s+const\\s+XsdkVertexElement\\s+vertex_layout\\[\\]\\s*=\\s*\\{(.*?)\\};",
    main,
    re.S,
)
if layout is None:
    raise SystemExit("main.c has no TGX XsdkVertexElement layout")
declaration = layout.group(1)
if "XSDK_USAGE_POSITION" not in declaration or "XSDK_USAGE_TEXCOORD" not in declaration:
    raise SystemExit("TGX XSDK layout must bind POSITION and TEXCOORD0")
if "XSDK_USAGE_COLOR" in declaration:
    raise SystemExit("TGX layout must not reinterpret TEXCOORD0 as COLOR")
print("PASS: TGX shader location 0=POSITION, location 2=TEXCOORD0 matches XSDK")
