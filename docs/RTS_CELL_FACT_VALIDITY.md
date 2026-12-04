# RTS cell-fact validity contract

**Status:** fail-closed integration slice; not gameplay enablement.

Zero is not proof that a field was read successfully. `StrongholdRtsCellFacts`
now has an explicit `known_mask`. Build validation requires both the terrain
height and complete placement flags. Missing facts return
`STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN`; unknown flag values return
`STRONGHOLD_RTS_BUILD_UNKNOWN_FLAGS`.

The new MAP adapter accepts an already-decoded 80,400-byte, one-byte section
1045 payload and a supported mission size (160, 200, 300 or 400). It returns
only terrain height as known. Water, blocked terrain, occupancy, buildings and
ownership are left unknown. Thus the adapter can never authorize placement.

The smaller-map coordinate conversion currently uses the project's centred
square origin candidate. That origin is still provisional: corner/edge samples
from real mission MAPs must validate it before this adapter can be used by a
production simulation or renderer.

The section-1045 semantic label comes from cross-game Sourcehold reference
material; it is not independently certified across Stronghold 2001 and HD.
This module does not decode a MAP container, bind a mission, enable simulation,
or change the XAM shadow-only policy.

Fast Track host coverage checks full-facts compatibility, partial-facts
rejection, section ID/layout, coordinate bounds and fail-closed placement.
These portable tests are not Xenia gameplay or physical Xbox 360 validation.
