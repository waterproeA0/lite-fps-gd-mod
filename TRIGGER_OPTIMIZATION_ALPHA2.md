# Trigger processing — 0.6.0 Alpha 2

## What is implemented in this alpha

The diagnostics-disabled path now performs only the diagnostics boolean check before calling the original routine. It no longer queries `PlayLayer::get()` for every trigger pass.

The opt-in profiler samples one in every four calls for normal passes and one in every 32 calls for per-object color updates; call-based sampling works in gameplay and editor. It measures the native entry points for Move, Rotate, Transform/Scale, Area, nested Area Effects, Follow, Advanced Follow, Dynamic Object Actions, per-object color updates, the effect-manager aggregate, and Spawn Trigger updates. The color callback is sampled more sparsely because it may be called for many objects.

## What is deliberately not rewritten yet

The native processing algorithms remain responsible for the actual trigger behavior. No mod-side cache substitutes for the game's group lookup tables; no actions are reordered or coalesced; no unchanged-value writes are skipped; no easing, timing, or interpolation values are approximated.

Those changes are only safe after inspecting the exact relevant `GJBaseGameLayer` / `GJEffectManager` data paths and building golden comparisons covering:

- simultaneous triggers and execution priority;
- group remapping and dynamic groups;
- easing modes, easing rate, duration, and frame subdivisions;
- player/camera locks and two-player state;
- reset, stop, spawn, toggle, and control-ID operations;
- editor preview, start positions, practice checkpoints, replay and reverse sequences;
- color channels, HSV copy, opacity, blending, pulse fade-in/hold/fade-out;
- area enter/exit, target groups, distance falloff, reset behavior.

A future optimized path must be opt-in at first, include a reliable fallback to the original function, and pass equivalence tests before it can become the default.

## Binding verification

Hook signatures were checked against the Geode bindings for Geometry Dash 2.2091. This verifies method names/signatures in the binding layer, not successful compilation or runtime behavior. SDK compilation is still required.
