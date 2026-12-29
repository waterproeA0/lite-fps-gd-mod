# v0.6.0-beta release notes
# v0.6.0-beta release notes
# Lite FPS + Bismuth Mobile 0.6.0 Beta (Private)

## 0.6.0 Beta

This is the **third iteration** of the 0.6.0 series (following `v0.6.0-alpha.1` and `v0.6.0-alpha.2`). It adds Trigger Diagnostics refinements, Frame Lab research telemetry, and expands the private build matrix to Windows x64, Android32/64, macOS, and iOS. The mod remains measurement‑only; no native trigger replacement or live renderer integration exists yet.

A Geometry Dash 2.2091 / Geode 6.x performance and visual-workload mod. The Android path targets OpenGL ES; Vulkan is not required.

## What is included

- **Vanilla, Intelligent, Balanced, Aggressive, and Custom profiles**. A profile transition now writes its effective values back to Geode settings once, so the settings page and runtime agree. Editing a gameplay option from the guidebook or Geode settings switches to Custom.
- **A seven-page in-game guidebook** with page navigation, direct controls for SmoothFrame, FPS target, Trigger Diagnostics, visuals, Frame Lab, memory options, test profiles, and access to Geode settings.
- **English-only Geode configuration metadata.** The Language setting is an enum with `English` and `Spanish`; Spanish changes the in-game help copy and diagnostic messages only.
- **SmoothFrame sampling and diagnostics** for frame time and jitter. The adaptive controller uses sustained pressure and gradual recovery and only changes optional particle work.
- **FPS Generator Research / Frame Lab** with update-delta percentiles, jitter, estimated 1% low, target-budget adherence, and stutter telemetry. It is measurement-only: no intermediate frames are synthesized.
- **Trigger Diagnostics** covers Move, Rotate, Transform/Scale, Area, Follow, Dynamic Actions, Color updates, the effect-manager aggregate (color/opacity/pulse), and Spawn. It samples one in four calls for normal passes and one in 32 color-update calls, working in gameplay and editor. Native trigger algorithms remain unchanged.

## FPS Generator status — read before enabling

Frame Lab is an experimental measurement mode, **not a working frame generator yet**. It reports update-delta average, p50/p95/p99, jitter, estimated 1% low, target-budget adherence, and stutter/long-delay counts from a fixed ring buffer. These are not direct physical display-presentation timestamps or GPU timings. It does not capture or blend the final framebuffer, estimate motion, synthesize intermediate frames, alter presentation timing, or guarantee a smoother image or higher FPS. It is disabled by default.

A real interpolator would need a reliable final-frame capture path, motion estimation, an OpenGL ES image-processing path, and coordination with the EGL/presentation boundary. It would then need testing for latency, ghosting, music synchronization, GPU/RAM cost, and thermal stability. Simple frame duplication or blending is deliberately not advertised as frame generation.

## Important performance limits

- 60 FPS is a target budget of about 16.67 ms per frame, not a guarantee.
- Intelligent mode changes optional particle work; it does not reduce the level's total object count or optimize the original trigger engine.
- Trigger execution, physics, collisions, input, and audio timing are not replaced by a custom trigger engine. Alpha 2 removed an unnecessary `PlayLayer::get()` query from the diagnostics-disabled trigger path and expanded measurement coverage. This still does not replace the native trigger algorithms. See `TRIGGER_OPTIMIZATION_ALPHA2.md`.
- Android frame pacing and refresh-rate requests belong at the launcher/presentation layer. This mod does not claim to unlock FPS or change display Hz.
- The Android Bismuth files are still a capability scaffold. The full Bismuth renderer and batching path are not connected to Geometry Dash's draw pipeline yet. See `ENGINE_INTEGRATION_STATUS_0.6.0-ALPHA3.md`.

## Build

```bash
python3 tools/validate_project.py
python3 tools/test_shader_mapping.py
python3 tools/test_profile_presets.py
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

A matching Geode SDK is required. Static validation is not a substitute for a real SDK build or physical-device testing.

## Required validation on every target

The private workflow requests builds for Windows x64, Android32, Android64, macOS and iOS; successful workflow artifacts and device validation are still required. Test install/startup, gameplay/editor hooks, settings, and logs on each platform before treating a build as usable.

### Android64 performance and equivalence checks

1. Confirm the control panel fits the level-info screen in landscape and portrait layouts.
2. Open every help section and test English/Spanish switching.
3. Toggle Frame Lab from the in-game panel and from Geode settings; verify the warning appears on activation.
4. Confirm FPS Generator Research / Frame Lab logs update-delta statistics but does not change rendered output or game timing.
5. Enable Trigger Diagnostics and compare average/max CPU time and call counts on the same level. Disable it again for normal play.
6. Compare disabled / Intelligent / Balanced / Aggressive on the same levels.
7. Record average and p95/p99 frame time, jitter, input response, audio sync, memory, and thermal behavior.

No FPS gain, shader-renderer acceleration, or platform compatibility is claimed until tested with the matching Geode SDK and actual devices. The overdraw shader is a diagnostic resource and is not connected to the live Geometry Dash renderer.


## Trigger profiler status — 0.6.0 Alpha 3

The opt-in profiler covers Move, Rotate, Transform/Scale, Area, Area Effects, Follow, Advanced Follow, Dynamic Object Actions, per-object color updates, the effect-manager update, and Spawn Trigger updates. The per-object color path uses a 1-in-32 call sample. Area/effect-manager rows can overlap other timings, so do not add overlapping rows. The diagnostics-disabled hook path no longer queries `PlayLayer::get()` on every pass. Native trigger algorithms remain unchanged; this alpha does not claim to accelerate their internal work.



## Alpha 3 changes

- Opaque RGB project logo assets replace the previous branding images; PNG files have no alpha channel.
- Profile selection now applies persistent Geode settings as well as live runtime values. Switching to Custom preserves the current values for manual tuning.
- The in-game book and Geode settings identify Frame Lab as FPS Generator research, while explicitly stating that synthetic frame generation is not implemented.
- Private build matrix remains set up for Windows, Android32/64, macOS and iOS. Apple build targets compile shared Geode hooks; CMake now distinguishes iOS and macOS, but a custom Apple renderer is not enabled yet.

> **Private test build:** 0.6.0 Alpha 3 (`v0.6.0-alpha.3-private`) is not intended for public release. Vanilla-equivalence and Android / Windows / macOS / iOS build testing are still required.
