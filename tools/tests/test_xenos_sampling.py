#!/usr/bin/env python3
from pathlib import Path

source = Path("xbox360/main.c").read_text(encoding="utf-8")
start = source.index("const XsdkSampler sampler = {")
end = source.index("};", start)
sampler = source[start:end]
for filter_name in ("mag_filter", "min_filter", "mip_filter"):
    expected = f".{filter_name} = XSDK_FILTER_POINT"
    assert expected in sampler, f"{filter_name} must use point sampling"
assert "XSDK_FILTER_LINEAR" not in sampler
print("XENOS_SAMPLING_POLICY_PASS mag=min=mip=POINT")
