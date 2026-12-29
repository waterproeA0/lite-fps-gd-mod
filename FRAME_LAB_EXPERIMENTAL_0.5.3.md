# Frame Lab — Experimental 0.5.3

## Measurements

Frame Lab continues to collect Geometry Dash update-delta intervals in a fixed 120-sample ring buffer. Each reporting window now includes:

- Average interval and reciprocal-FPS estimate.
- p50, p95, and p99 update intervals.
- Jitter as the mean absolute difference between adjacent sampled intervals.
- Estimated 1% low, derived from p99 (not a direct FPS-counter reading).
- Percentage of updates that stay within the configured target frame-time budget.
- Counts of intervals above 1.5x and 2x the target budget, plus intervals of at least 100 ms.

The target budget comes from the mod's Target FPS setting. It is a diagnostic reference for update cadence and does not unlock the game FPS cap or change Android display refresh rate.

## Measurement limits

These are update-loop measurements, not physical panel presentation timestamps or GPU execution times. Frame Lab does not capture the final framebuffer, estimate motion, synthesize intermediate images, control EGL presentation, or promise higher real FPS, lower input latency, or smoother output.

A future frame generator would require renderer-level GLES capture, motion estimation, compositing, and presentation-boundary integration, followed by latency, visual-artifact, memory, thermal, and audio-sync testing. None of that is implemented in 0.5.3.
