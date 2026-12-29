# Private test build 0.5.4-private.1

- This package is for local testing only. Do not publish it to the Geode index while vanilla-equivalence testing is incomplete.
- Added a seven-page in-game field guide styled as a parchment book. Pages can be changed with PREV/NEXT controls.
- The guidebook contains direct controls for SmoothFrame, target FPS reference, adaptive sensitivity, trigger diagnostics, visual options, Frame Lab, loading/memory options, profiles, and restoring Vanilla Fidelity.
- Added a Vanilla Fidelity preset and made it the default for this private branch. It disables culling, particle reduction, no-particle/no-trail/no-shake/no-death changes, Fast Load, adaptive SmoothFrame, and trigger FX trimming. It does not disable observation-only diagnostics.
- Added a short PlayLayer::postUpdate fast path when Vanilla Fidelity is active and all diagnostics are off. This avoids delta-time queries and diagnostic/adaptive bookkeeping in that configuration.
- Trigger execution functions remain the original Geometry Dash methods. No trigger caching, skipping, reordering, easing/timing changes, or unverified fast path was introduced.

## Validation

Static source and JSON validation only. This environment has no configured GEODE_SDK, so the project was not compiled and was not tested in Geometry Dash on Android. The new Popup UI must be compiled against the exact Geode 6.x SDK before use.
