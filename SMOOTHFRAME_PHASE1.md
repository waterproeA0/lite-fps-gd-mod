# SmoothFrame — Phase 1 (v0.4.8)

## Implemented
- Low-overhead frame-time sampling inside the existing PlayLayer postUpdate path.
- Optional diagnostics: average FPS, average/min/max frame time, and mean absolute frame-time change (jitter proxy).
- Diagnostics are disabled by default; telemetry can be disabled entirely.
- Existing gameplay update, trigger execution, input, and rendering paths are not replaced.

## Not implemented (intentionally)
- No FPS unlock, display refresh-rate request, EGL swap interception, sleeping, frame duplication, or frame interpolation.
- No claim that this Geode module can control Android presentation cadence. True Android frame pacing requires coordinated changes in the launcher/render thread, likely using Android Frame Pacing (Swappy) at the EGL swap boundary.
- Adaptive Sync and Low Latency remain design targets until launcher source and a compatible build environment are integrated.

## Next engineering stage
1. Integrate the matching Android launcher source and inspect its GLSurfaceView/EGL renderer lifecycle.
2. Add an opt-in Swappy path at the actual swap boundary, with a compile-time fallback to the original renderer.
3. Verify refresh-rate requests against supported display modes; do not assume the device accepts 90 Hz.
4. Benchmark frame-time distribution and input latency with identical levels and settings.
5. Prototype interpolation separately; reject it if GPU/memory overhead or latency exceeds its visual benefit.

## Validation status
Static project validation and archive integrity can be checked locally. This source has not been compiled against the matching Geode SDK and has not been tested on a physical Android device.
