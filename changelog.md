# Changelog

## v0.4.6
- Added an English/Spanish in-game Help popup.
- Expanded slider descriptions with explicit minimum/maximum behavior and activation conditions.
- Added one-time log feedback when a preset becomes active.
- Clarified profile behavior and made Balanced's default particle budget apply as an explicit 85% capacity target for newly created systems.
- Documented why real Frame Generation is not feasible in the current draw-hook architecture and deliberately did not add a fake frame-blending option.
- Preserved original trigger execution and kept the Bismuth replacement renderer/batching disabled.

## v0.4.5
- Added conservative fast paths for draw hooks and avoided unnecessary culling calculations.
- Removed irreversible particle-capacity changes from temporary visual toggles.
- Removed the non-functional Unlock FPS option.
- Kept Bismuth batching disabled until a real renderer exists.
