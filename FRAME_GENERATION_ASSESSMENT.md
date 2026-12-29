# Frame Generation feasibility assessment — 0.4.6

## Decision

Do not attempt Frame Generation in this release.

## Why

The current Lite FPS code intercepts selected particle, sprite, motion-streak, camera-shake, and death-effect calls. It does not own the complete Geometry Dash render graph, final framebuffer lifecycle, swap/present timing, or display compositor.

A useful interpolated frame needs temporal information. Per-object motion vectors would be ideal, but the current mod has no complete object-motion feed for all objects, particles, shaders, camera effects, and triggers. Screen-space optical flow would require extra image passes and GPU work, and can produce artifacts around fast-moving geometry, particles, flashes, alpha blending, and camera changes.

Simply blending or duplicating two rendered frames is not real Frame Generation. It can create ghosting, make motion look smeared, add latency, and increase GPU load without increasing the game's simulation/update rate. It can also make music-synchronised gameplay feel less responsive.

## What is feasible now

- Improve frame-time stability by reducing avoidable work in the mod's hooks.
- Use adaptive visual reductions based on measured frame time.
- Keep the original trigger/update pipeline intact.
- Measure frame-time percentiles on the target phone before and after each change.

## Requirements before reconsidering

A future experimental branch would need a verified way to capture the final frame and control presentation, a compatible GLES path across target GPUs, a motion-estimation strategy, and tests for input latency, music sync, blending, camera movement, particles, and thermal load. Until these exist, advertising Frame Generation would be misleading.
