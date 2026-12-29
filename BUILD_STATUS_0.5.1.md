# Build status — 0.5.1

## Implemented in source

- Added opt-in trigger CPU diagnostics for the original Move, Rotate, Transform/Scale, and Area processing passes.
- Kept all original trigger functions intact; wrappers call each original function exactly once with unchanged arguments.
- Added a Trigger Performance help page and an in-game toggle. Diagnostics are OFF by default.
- Added average/max timing and call counts, reported every five seconds. Pulse is explicitly excluded because it uses a separate effect-manager route that is not hooked in this build.
- Improved Frame Lab statistics with a bounded 120-sample ring buffer and p50/p95 update-delta values.
- Corrected Frame Lab/SmoothFrame wording so update-delta-derived reciprocal FPS is not presented as a direct measurement of physical display presentation cadence.
- Reworked the overdraw diagnostic shader's piecewise color ramp to avoid fragment-dependent branches; GPU speed impact remains unmeasured.
- Preserved GLES 3.0 compatibility and the conservative renderer fallback.

## Not implemented

- No custom Move, Rotate, Scale, Pulse, or Area trigger algorithm.
- No verified reduction in trigger CPU cost yet; the new profiler measures only.
- No live use of the shader resource files by the game renderer.
- No true frame interpolation, framebuffer capture, motion estimation, compositor, or Android presentation hook.
- No full Bismuth renderer or object batching.

## Verification status

- `mod.json` parses and settings references are checked.
- Static trigger-hook/metadata assertions pass.
- Shader resources pass source-level GLES version/interface checks; no real GLSL compiler is installed in this environment.
- ZIP integrity passes.
- Geode SDK compilation and Honor X6s testing have not been performed because the matching `GEODE_SDK` is not configured.

This is a source update, not a compiled Android `.geode` package.
