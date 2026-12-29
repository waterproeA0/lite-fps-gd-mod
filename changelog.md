# tweak to trigger rebuild
## 0.5.1
- Added opt-in CPU diagnostics for original Move, Rotate, Transform/Scale, and Area processing passes.
- Added a Trigger Performance help page and in-game diagnostics toggle. Pulse path remains unprofiled.
- Improved Frame Lab with bounded-window p50/p95 update-delta telemetry and clarified that it is not display-presentation timing.
- Reworked the GLES overdraw debug shader into a branchless color ramp.
- No trigger execution algorithm or live renderer shader path was replaced.

# Changelog

## 0.5.0

- Rebuilt the in-game help/controls into a cleaner category-based panel.
- Expanded the help into Overview, Visuals & Memory, SmoothFrame, and Frame Lab sections.
- Added the experimental Frame Lab toggle, activation warning, and cadence/jitter telemetry.
- Switched Geode's Language setting to `English` / `Spanish` and made all Geode configuration labels English-only.
- Updated the Geode listing description and tags.
- Fixed SmoothFrame's adaptive controller so it respects the SmoothFrame enable switch.
- Kept real frame generation, the full Bismuth renderer, and trigger-engine replacement explicitly out of scope until their required render integration exists.

## 0.4.9

- Added sustained-pressure adaptive particle workload control.
- Added frame-time telemetry and jitter diagnostics.
- Preserved original gameplay timing and trigger execution.


## v0.5.2 — Trigger Diagnostics refinement
- Added separate timing for the nested Move step to help isolate Move-pass cost.
- Added saturating metric counters to prevent integer wraparound during long sessions.
- Updated trigger profiling and GLES shader audit documentation.
- Trigger execution remains unchanged; this is not yet a trigger fast-path release.


## 0.5.4-private.1 — private test branch
- Replaced individual help alerts with a seven-page parchment-style guidebook and page navigation.
- Added direct in-book controls for major performance/diagnostic parameters.
- Added Vanilla Fidelity as the default test baseline and a one-action restore button.
- Added a low-workload PlayLayer update fast path when Vanilla Fidelity and all diagnostics are active/off as appropriate.
- No original trigger algorithm has been altered.


## v0.6.0-alpha.2-private — second private alpha

- Expanded trigger/effect diagnostics to Move, Rotate, Transform/Scale, Area, Follow, Advanced Follow, Dynamic Object Actions, Color updates, Effect Manager updates, and Spawn Triggers.
- Removed `PlayLayer::get()` from the diagnostics-disabled hot path.
- Added 1-in-32 call sampling for high-frequency per-object color updates and clarified overlapping profiler rows. Sampling now works in gameplay and editor without relying on the PlayLayer frame counter.
- Simplified the GLES overdraw diagnostic shader with equivalent clamped channel equations.
- Added macOS and iOS Geode target metadata, CMake platform acceptance, and a private multi-platform Actions matrix.
- Kept Vanilla Fidelity as the default. Native trigger algorithms and the live Geometry Dash renderer are not replaced yet; build/device and vanilla-equivalence tests remain required.


## 0.6.0 Alpha 3 — Private

- Replaced the project logo set with an opaque navy-backed RGB logo (no transparent PNG background).
- Fixed profile templates: selecting Vanilla, Intelligent, Balanced or Aggressive now writes the effective configuration into Geode's saved settings and updates the runtime snapshot. Custom keeps current values.
- Editing individual gameplay options from any non-Custom profile now moves to Custom before applying the edit.
- Renamed the in-game research heading to FPS Generator Research / Frame Lab and clarified that it currently measures cadence only; it does not synthesize frames.
- Updated the private multi-platform workflow and validation for Alpha 3. Shared Geode hooks are prepared for macOS/iOS builds; the Apple-specific renderer remains disabled.
- No unverified native trigger replacement or shader renderer override is advertised as complete.
