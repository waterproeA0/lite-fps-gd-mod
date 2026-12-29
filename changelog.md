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
