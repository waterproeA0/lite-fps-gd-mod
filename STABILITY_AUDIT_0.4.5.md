# 0.4.5 Stability Audit

## Base inspected
- Input: `lite-fps-gd-mod-0.4.3.zip`
- Archive integrity: passed `unzip -t` before modification.
- Scope: source inspection and static corrections; no Geode SDK build or device run was available in this workspace.

## Findings corrected

1. **Profile transition instability:** the previous code tried to infer Custom mode by comparing a mix of metadata values and preset-overridden runtime values. This could cause the first refresh or later refresh to switch profiles unexpectedly. 0.4.5 removes that heuristic. Users select Custom explicitly.
2. **Draw-hook overhead:** the sprite hook calculated scale/content bounds and queried scene layers even when culling was not useful. 0.4.5 adds a direct original-draw path when both culling options are off and makes culling opt-in by default.
3. **Particle draw overhead:** particle world-space bounds are now calculated only when culling is enabled. The common path calls the original draw directly.
4. **Irreversible particle capacity:** temporary No Particles / ULDM toggles no longer force a newly created system to one particle. Visual hiding remains in the draw path; particle capacity reduction is controlled separately.
5. **False FPS unlock label:** source inspection found only a setting flag; there was no engine/display refresh-rate implementation. The `Unlock` choice was removed rather than claiming it works.
6. **False batching availability:** the Bismuth batch scaffold previously returned true despite having no renderer. It now reports unavailable, preventing accidental activation of an unimplemented path.
7. **GLES detection:** capability detection now waits for an EGL context, parses GLES major/minor correctly, and does not assume indirect drawing from GLES 3.1 alone.
8. **Platform selection:** non-Windows platforms are no longer all assumed to be Android.

## Not implemented / not claimed
- No trigger execution optimization. All trigger files remain stubs and Geometry Dash retains original processing.
- No active Bismuth replacement renderer or object batching.
- No proof of FPS gain, reduced RAM, or thermal improvement.
- No Unlock FPS implementation.

## Required manual/device tests
1. Build Win64, Android32, and Android64 with the exact installed Geode SDK.
2. On Android64, compare mod disabled vs. enabled with Intelligent defaults on the same level and thermal state.
3. Record median, p95 and p99 frame time over repeat runs rather than relying on a single FPS counter.
4. Test levels with many sprites, particles, Area triggers, camera triggers and simultaneous triggers.
5. Verify editor selection, practice checkpoints, retries, music sync, and long-level stability.
6. Enable culling options individually and check for missing HUD/effects or popping at screen edges.

A source-level static pass is not a compile or runtime certification.
