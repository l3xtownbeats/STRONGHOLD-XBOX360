#!/usr/bin/env python3
from pathlib import Path

source = Path("xbox360/main.c").read_text(encoding="utf-8")
start = source.index("const bool smooth_background =")
end = source.index("};", start)
sampler = source[start:end]

for path in (
    "sh1-background-720p.shbe",
    "startup-screen-hd.shbe",
    "frontend-background-720p.shbe",
):
    assert f'strstr(path, "{path}") != NULL' in sampler
assert ".mag_filter = smooth_background ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT" in sampler
assert ".min_filter = smooth_background ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT" in sampler
assert ".mip_filter = XSDK_FILTER_POINT" in sampler
assert '"game:/GameData/bake/sh1-background-720p.shbe"' in source
assert '"game:/GameData/bake/startup-screen-hd.shbe"' in source
assert '"game:/GameData/bake/frontend-background-720p.shbe"' in source

# The pinned public XSDK accepts a 720p frame and scales it to the dashboard's
# output timing; it does not expose a separate XSDK_DISPLAY_1080P enum.
assert "XSDK_DISPLAY_1080P" not in source
assert "VdQueryVideoMode(&output_mode)" in source
assert 'output_mode.display_width >= 1920u' in source
assert 'output_mode.display_height >= 1080u' in source
assert 'output_mode.is_interlaced == 0u' in source
assert 'mode=%s widescreen=%u' in source
assert "path=XSDK_720P_XENOS_SCALER" in source

print("XENOS_VISUAL_POLICY_PASS backgrounds=BILINEAR gameplay_UI=POINT output=1080P_IF_DASHBOARD_SUPPORTS")
