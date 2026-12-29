# Lite FPS 0.3.5

Performance-focused Geode mod for Geometry Dash 2.2091 / Geode 6.0.0. Build targets: Windows x64 (`Win64`), Android ARMv7 (`Android32`) and Android ARM64 (`Android64`). Windows 32-bit and iOS are not targeted.

## Main changes

- **Intelligent preset rebuilt around a 24 FPS target by default.** It samples smoothed frame time and uses four quality states (normal, light, strong and maximum) with recovery hysteresis. The target can be changed from 20 to 60 FPS. It is a target, not a guarantee.
- **ULDM (Ultra Low Detail Mode).** A toggle is included in Lite FPS settings and as an extra toggle on online level-info pages. It suppresses particle/streak drawing, uses a tiny particle allocation budget, and trims selected cosmetic effects.
- **Particle memory cap.** New particle systems are capped by a configurable per-system budget and scaled down during level load/profile changes. Existing emitters are draw-throttled; their update and trigger logic is not skipped.
- **Safer culling.** Four transformed corners are tested with adjustable safety margins, including an optional editor pass for off-screen unbatched sprites. Culling hides drawing only; it does not delete editor objects.
- **Shorter setting names** to make the configuration page easier to read on phone screens. Language is a native two-value Geode selector (English / Español) for Lite FPS status messages; concise settings labels remain bilingual because Geode renders their names from static mod metadata.
- Removed the previous experimental content-scale slider. It was not real framebuffer downscaling and could alter asset/UI sizing, so it was not a reliable FPS control.

## Trigger safety

Move, Rotate, Pulse, Area Move/Rotate and other trigger execution are **not bypassed, paused or simplified**. Those functions control gameplay, camera movement and object positions; skipping them can break a level or change its timings. Lite FPS reduces only the visual work around them (particles, trails, selected shake effects and off-screen rendering). It does not rewrite Geometry Dash's shader programs.

## Editor behavior

Editor Culling skips drawing for off-screen unbatched sprites with a configurable margin. It does not erase, unload or make hidden objects unselectable. Geometry Dash batches many ordinary level objects, so this hook does not capture every batched object.

## Performance limits

A 24 FPS goal is more realistic than 60 FPS for very weak devices, but Lite FPS cannot guarantee that a specific event level or Ultra Violence will reach it. Very large levels can be limited by trigger/object CPU processing, texture decoding, memory bandwidth, GPU fill-rate, or the game's own renderer. The mod deliberately does not skip trigger logic or forcibly unload textures because those approaches can break gameplay or cause crashes.

The mod reduces particle allocations and some visual draw work, but it cannot transparently replace the game's shader system or fully lower framebuffer resolution.

## Build validation

The workflow validates metadata, setting IDs and the build-target matrix, then builds Win64, Android32 and Android64 in parallel and combines the resulting Geode packages. Static validation is not a C++ compilation: a successful GitHub Actions run and on-device testing are still required to confirm SDK/API compatibility and runtime stability.
