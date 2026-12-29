# Frame Lab — Experimental 0.5.1

**State: early development / update-delta telemetry only.**

Frame Lab now reports average and ring-buffer p50/p95 update-delta intervals, jitter, and sample count. The percentile window keeps the latest 120 samples without per-frame heap allocation.

These values are sampled from the game's update delta and are not a direct measurement of the panel's physical presentation timing. Frame Lab still does not capture the final framebuffer, estimate motion, synthesize intermediate images, alter EGL presentation, or promise more FPS or lower latency.

A real generator remains a separate project stage requiring renderer-level capture, motion estimation, compositing, and presentation-boundary integration, followed by latency, ghosting, audio-sync, memory, and thermal tests.
