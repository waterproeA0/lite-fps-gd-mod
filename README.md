# Lite FPS + Bismuth Mobile 0.5.1

A Geometry Dash 2.2091 / Geode 6.x performance and visual-workload mod. The Android path targets OpenGL ES; Vulkan is not required.

## What is included

- **Intelligent, Balanced, Aggressive, and Custom profiles** for optional particle workload.
- **A compact in-game control panel** with clearly separated Overview, Visuals & Memory, SmoothFrame, Trigger Performance, and Frame Lab sections, plus direct access to Geode settings.
- **English-only Geode configuration metadata.** The Language setting is an enum with `English` and `Spanish`; Spanish changes the in-game help copy and diagnostic messages only.
- **SmoothFrame sampling and diagnostics** for frame time and jitter. The adaptive controller uses sustained pressure and gradual recovery and only changes optional particle work.
- **Experimental Frame Lab** that records update-delta statistics and jitter for future research and displays a warning when enabled.
- **Trigger Diagnostics** for original Move, Rotate, Transform/Scale, and Area processing passes. It measures; it does not optimize or alter trigger execution. Pulse is not included yet.

## Frame Lab status — read before enabling

Frame Lab is an early research/telemetry mode, **not a frame generator**. It currently measures game update-delta intervals, including average and p50/p95 values, plus jitter; these are not direct physical display-presentation measurements. It does not capture or blend the final framebuffer, estimate motion, synthesize intermediate frames, alter presentation timing, or guarantee a smoother image or higher FPS. It is disabled by default.

A real interpolator would need a reliable final-frame capture path, motion estimation, an OpenGL ES image-processing path, and coordination with the EGL/presentation boundary. It would then need testing for latency, ghosting, music synchronization, GPU/RAM cost, and thermal stability. Simple frame duplication or blending is deliberately not advertised as frame generation.

## Important performance limits

- 60 FPS is a target budget of about 16.67 ms per frame, not a guarantee.
- Intelligent mode changes optional particle work; it does not reduce the level's total object count or optimize the original trigger engine.
- Trigger execution, physics, collisions, input, and audio timing are not replaced by a custom trigger engine. Trigger Diagnostics only times selected original processing passes; see `TRIGGER_PROFILING_0.5.1.md`. This adds a small instrumentation cost while enabled.
- Android frame pacing and refresh-rate requests belong at the launcher/presentation layer. This mod does not claim to unlock FPS or change display Hz.
- The Android Bismuth files are still a capability scaffold. The full Bismuth renderer and batching path are not connected to Geometry Dash's draw pipeline yet.

## Build

```bash
python3 tools/validate_project.py
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

A matching Geode SDK is required. Static validation is not a substitute for a real SDK build or physical-device testing.

## Required validation on Android64

1. Confirm the control panel fits the level-info screen in landscape and portrait layouts.
2. Open every help section and test English/Spanish switching.
3. Toggle Frame Lab from the in-game panel and from Geode settings; verify the warning appears on activation.
4. Confirm Frame Lab logs update-delta statistics but does not change rendered output or game timing.
5. Enable Trigger Diagnostics and compare average/max CPU time and call counts on the same level. Disable it again for normal play.
6. Compare disabled / Intelligent / Balanced / Aggressive on the same levels.
7. Record average and p95/p99 frame time, jitter, input response, audio sync, memory, and thermal behavior.

No FPS gain or device compatibility is claimed until tested with the matching Geode SDK and an actual device.


## Trigger Diagnostics 0.5.1

The opt-in profiler measures original Move, Rotate, Transform/Scale, and Area passes. Pulse remains outside the profiler for now. It does not optimize or alter any trigger. Disable it for normal play.
