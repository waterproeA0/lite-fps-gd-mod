# Trigger Diagnostics — 0.5.1

## Scope

This release adds opt-in timing around the existing Geometry Dash 2.2091 processing functions:

- `GJBaseGameLayer::processMoveActions` — Move command pass.
- `GJBaseGameLayer::processRotationActions` — Rotate command pass.
- `GJBaseGameLayer::processTransformActions` — Transform/Scale pass.
- `GJBaseGameLayer::processAreaActions` — Area Move/Rotate/Scale and related area effects.

The wrappers invoke the original method exactly once and do not modify arguments, state, ordering, easing, timing, or group membership. Profiling is OFF by default and only measures while a PlayLayer exists.

## Important exclusions

Pulse processing uses a separate `GJEffectManager` path and is not timed by this version. No trigger execution algorithm has been replaced or accelerated yet. The profiler provides evidence for deciding which pass deserves an optimization in a future release. Timing itself adds a small measurement cost while enabled.

## How to use the data

Compare the same level, same FPS cap, same device conditions, and repeated attempts. Look at average and maximum microseconds as well as call counts. A high value identifies a pass worth investigating; it does not prove that a particular trigger instance caused the whole cost. Disable diagnostics for normal play.

## Required equivalence gates before optimizing

1. Capture per-frame object transforms and colors in reference levels.
2. Compare easing, duration, delay, simultaneous commands, group remapping, spawn/touch activation, and editor/practice behavior.
3. Verify Move, Rotate, Scale/Transform, Area, and Pulse independently.
4. Preserve an immediate vanilla fallback and reject any optimization that changes a result.
