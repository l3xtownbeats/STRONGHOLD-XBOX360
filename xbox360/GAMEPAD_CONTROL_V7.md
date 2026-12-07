# Stronghold HD — Xbox 360 Gamepad Compatibility V7

## Physical input path
- Xbox XAM/XInput samples are normalized once into the shared C17 controller state.
- Left stick moves the virtual pointer/focus cursor; right stick holds Win32 arrow keys for camera panning. D-pad remains arrow navigation.
- A sends WM_LBUTTONDOWN/UP at the virtual cursor.
- Right trigger held sends WM_RBUTTONDOWN/UP at the virtual cursor. This preserves the original mouse-based context/order operation.
- B and Back send Escape key state; Start sends Enter; X sends Space; Y sends Tab.
- LT short tap and LT+right-stick-Y fine zoom are forwarded as WM_MOUSEWHEEL messages to the original PE's USER32 queue. Adjacent wheel deltas are coalesced with signed-16-bit saturation, so sustained input cannot overflow the bounded message queue.

## Verification
- Added host USER32 tests for WM_MOUSEWHEEL delta, cursor coordinates, accumulated delta coalescing and negative zoom.
- Fast Track includes the modified USER32, main-loop and host-test paths; full-closure workflow recompiles the main-loop XEX.
- This is the low-level PC mouse/keyboard compatibility layer. Full Stronghold build catalogue, economy placement, unit-order transactions, visible remapping UI, and end-to-end Xenia campaign input still require runtime validation. No 100% gameplay acceptance is claimed by this commit.
