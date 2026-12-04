#!/usr/bin/env python3
from pathlib import Path

source = Path("xbox360/main.c").read_text(encoding="utf-8")
start = source.index("const XsdkSampler sampler = {")
end = source.index("};", start)
sampler = source[start:end]

assert '.mag_filter = XSDK_FILTER_POINT' in sampler
assert '.min_filter = XSDK_FILTER_POINT' in sampler
assert '.mip_filter = XSDK_FILTER_POINT' in sampler
assert "smooth_background" not in sampler
assert "XSDK_FILTER_LINEAR" not in sampler
assert '"game:/data/bake/sh1-background-720p.shbe"' in source
assert '"game:/data/bake/startup-screen-hd.shbe"' in source

print("XENOS_SAMPLING_POLICY_PASS all_runtime_textures=POINT")
