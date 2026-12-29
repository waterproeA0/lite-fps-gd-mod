# Lite FPS + Bismuth Mobile 0.4.6

Stability and configuration update based on the 0.4.5 source for Geometry Dash 2.2091 and Geode 6.x.

**Targets:** Windows x64, Android ARMv7, Android ARM64.  
**Android graphics API:** OpenGL ES. Vulkan is not required.

## 0.4.6 changes

- Added a language-aware in-game Help popup (English/Spanish) beside the existing ULDM control on online level information pages.
- Expanded every numeric setting description with the meaning of its minimum and maximum values, plus when the option is active.
- Added one-time activation feedback when a profile changes, in the language selected by the user.
- Made Balanced preset retain the original per-system particle cap while using its configurable particle budget (default 85%) for newly created systems.
- Kept Custom settings intact; presets affect runtime configuration rather than overwriting the user's saved individual settings.
- Added a documented feasibility decision for Frame Generation: not implemented because this mod does not own the full GD render/present pipeline or reliable per-object motion vectors.

## Profiles and their actual effect

- **Intelligent:** starts with the original visual pipeline. If frame-time remains over target, it moves through adaptive particle budgets. Higher tiers can throttle some particle drawing and cosmetic camera shake.
- **Balanced:** reduces particle capacity of newly created systems using `Balanced Budget` (default 85%). It does not retroactively resize existing systems.
- **Aggressive:** strongly reduces new particle capacity, skips some particle draw calls, and can hide trails/off-screen sprite drawing. It changes the visual appearance more noticeably.
- **Custom:** uses the individual saved options.

Presets are loaded at level initialization and re-read during gameplay at the existing low-frequency settings refresh. A preset may look almost identical in a level with few or no particle systems. That is expected; the mode does not manufacture a workload to demonstrate its effect.

## Language behavior

The `Language / Idioma` switch now selects Spanish or English for the in-game Help popup and diagnostic messages. Geode's native setting names/descriptions are loaded from static `mod.json` metadata and cannot be dynamically relabelled by this boolean setting; therefore those descriptions are provided bilingually. This limitation is stated in the setting itself and in the Help popup.

## Frame Generation decision

**Not implemented in 0.4.6.** The current mod hooks selected draw methods but does not capture the complete final frame or control the game's presentation loop. It also has no reliable motion vectors for Geometry Dash's independently moving objects, effects, particles, and triggers. A simple blend/duplicate-frame effect is not true frame generation: it can cause ghosting and input/music latency while adding GPU work. A proper motion-interpolation renderer would be a separate, high-risk graphics project and cannot currently be justified for this low-overhead Android mod.

This release does not claim AI frame generation, synthetic FPS, display-refresh unlocking, or a frame-rate gain.

## Bismuth Mobile status — important

The Android GLES source provides guarded capability detection and GL resource helpers only. The custom Bismuth renderer, object batching, and shader pipeline are **not connected to Geometry Dash's rendering path**. Batching remains disabled. Shader files are reference assets, not active optimizations.

## Trigger status

Trigger files remain documentation stubs. They do not replace or skip Geometry Dash's trigger processing. Move, Rotate, Scale, Pulse, Color, Alpha, Follow, Spawn, Stop, Toggle, Camera, and Area trigger execution remain original. No trigger speed-up is claimed in 0.4.6.

## Build

Set `GEODE_SDK` to the matching Geode SDK and build with CMake. The included GitHub Actions workflow provides Win64, Android32, and Android64 targets.

```bash
python3 tools/validate_project.py
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Static validation is not a substitute for compiling with the real Geode SDK or testing on a physical Android device.

## Validation still required

- Build with the exact Geode SDK installed on the target device.
- Install on Android64 and verify launch, settings, level load, editor, practice, retry, and long sessions.
- Compare identical scenes with the mod disabled, enabled with Intelligent, Balanced, and Aggressive.
- Record median, p95 and p99 frame time over repeat runs, not a single FPS counter.
- Verify the HELP/AYUDA button and language switch on an actual device.
- Check every culling option individually for missing HUD/effects or edge pop-in.

No FPS result is guaranteed. Performance depends on device, thermal state, refresh rate, level, and other active mods.
