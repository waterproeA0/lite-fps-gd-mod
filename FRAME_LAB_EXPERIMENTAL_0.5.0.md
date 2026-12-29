# Frame Lab — Experimental 0.5.0

**State: early development / telemetry-only preview.**

## Current behavior

When enabled, Frame Lab samples frame duration, average cadence, and adjacent-frame timing variation (jitter). It reports a compact diagnostic line to the Geode log at intervals. The setting is off by default and displays an explicit warning on activation.

## What it does not do

Frame Lab does not capture the final framebuffer, estimate object or screen-space motion, blend two images, synthesize an intermediate frame, control EGL presentation, change display refresh rate, or increase the game's real simulation/update rate. It does not promise smoother visuals or higher FPS.

## Why this is only a first phase

Geometry Dash's existing hooks in this project do not own the complete render graph or final presentation boundary. Interpolation needs valid temporal image data and a way to present the generated frame at the right point in the display cycle. A low-cost implementation must also be measured against the GPU and memory budget of low-end Android hardware.

## Development gates before true frame generation

1. Identify and validate final-frame capture on the target Android/OpenGL ES path.
2. Preserve color, alpha blending, camera effects, HUD, particles, and layer order.
3. Evaluate motion-vector or optical-flow options, including disocclusion and fast-motion artifacts.
4. Integrate with the renderer/presentation boundary rather than duplicating frames from a gameplay callback.
5. Measure input latency, music synchronization, GPU time, memory, dropped frames, and temperature.
6. Keep a reliable disable/fallback path and test on more than one GPU family.

The app used as a conceptual reference is Lossless Scaling / LSFG. Its PC implementation is not a drop-in Android/Geode module.
