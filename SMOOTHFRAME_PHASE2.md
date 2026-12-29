# SmoothFrame Phase 2 — v0.4.9

## Implemented in the Geode module
- Default adaptive frame-time budget changed to 60 FPS (16.67 ms). This is a quality-control target, not an FPS unlock.
- Frame-time EMA continues to measure the actual game update cadence.
- Adaptive visual workload now uses sustained-pressure escalation and slower recovery with a dead band, reducing rapid tier oscillation near the target.
- The adaptive controller only changes optional particle capacity/draw work already supported by Lite FPS. It does not change physics, trigger execution, collision, input, or audio timing.
- Diagnostic telemetry remains optional.

## Important limitations
- This does not guarantee 60 FPS. If CPU/GPU cost is dominated by level-object traversal, sprite batching, trigger execution, shaders, or other work, particle adaptation may have little effect.
- Particle capacity changes affect newly created particle systems; existing systems cannot necessarily be resized. Draw throttling changes visual appearance and is only used at stronger tiers.
- No EGL swap interception, Android Swappy integration, display-mode control, or true frame interpolation is included. Those require matching Android launcher source and testing at the actual presentation boundary.
- Bismuth batching remains disabled; no replacement renderer is enabled.

## Acceptance tests still required
1. Build with the exact Geode SDK/toolchain for GD 2.2091 Android64.
2. Compare the same levels with the mod disabled/enabled and each profile.
3. Record 1% low FPS, median/p95 frame time, input latency, audio sync, RAM and thermal state.
4. Reject any optimization that changes trigger timing, collisions, input, or causes crashes/artifacts.
5. Test on the Honor X6s and at least one other Android GPU before enabling more invasive GLES paths.
