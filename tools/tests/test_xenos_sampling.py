#!/usr/bin/env python3
from pathlib import Path

source = Path("xbox360/main.c").read_text(encoding="utf-8")
start = source.index("const XsdkSampler sampler = {")
end = source.index("};", start)
sampler = source[start:end]

assert '.mag_filter = smooth_background ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT' in sampler
assert '.min_filter = smooth_background ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT' in sampler
assert '.mip_filter = XSDK_FILTER_POINT' in sampler
assert 'strstr(path, "frontend-background-720p.shbe")' in source
assert 'strstr(path, "sh1-background-720p.shbe")' in source
assert 'strstr(path, "startup-screen-hd.shbe")' in source
assert "Nearest-neighbour sampling" in source

print("XENOS_SAMPLING_POLICY_PASS HD_background=BILINEAR pixel_art_and_atlas=POINT")
