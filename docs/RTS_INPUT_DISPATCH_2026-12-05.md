# RTS gamepad-to-selection dispatcher

## Scope

This change adds a portable, allocation-free adapter between the existing
gamepad-state and pad-command modules and the existing unit-selection and
control-group data structures.

Supported operations:
- LT+A drag selection; release of either button commits the rectangle.
- Select only live units owned by the local player.
- Cycle focus within the current selection.
- Select all live local units with the focused unit's type.
- Assign and recall control groups 1–4.
- Forward confirm, radial-menu and camera-zoom actions to the owning game
  layer instead of interpreting them as unit-selection operations.

Coordinates are supplied as world tile coordinates. The adapter does not
guess an isometric screen-to-world projection.

## Frame contract

Call gamepad update, then pad-command update (passing current selection count),
then this dispatcher once per game-logic input frame. The game loop must consume
the returned forwarded-action mask in its menu/order/camera layer.

## Verification and limits

The host test runs a native gamepad sample through the real edge normalizer,
gesture mapper and dispatcher against a deterministic unit roster. It covers
rectangle commit, ownership/liveness filtering, type selection, focus cycling,
control-group assignment/recall, action forwarding and capacity-failure
atomicity.

This is an input/selection integration milestone, not a playable mission.
The current diagnostic main.c does not call this dispatcher yet; the native
mission loop, world cursor projection, order execution and physical Xbox 360
acceptance remain separate required work.
