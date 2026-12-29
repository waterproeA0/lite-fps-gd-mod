# FPS Generator / Frame Lab — Alpha 3 status

The current feature is still a measurement and research lab, not an actual frame generator. It records update-delta percentiles, jitter, budget adherence, stutter counts and long stalls. It does not capture the final framebuffer, estimate motion, synthesize intermediate frames, or submit extra presentation frames.

A real frame-generation path requires integration with the live render pipeline and the platform presentation boundary (EGL on Android, Metal/CAMetalLayer or supported OpenGL presentation on Apple, and the matching desktop swap path). It also requires temporal motion estimation, image history, safe GPU resource lifetime, and testing for visual artifacts, input latency, music sync, memory, and thermal behavior.

Until those pieces exist and have been validated, the UI calls this **FPS Generator Research / Frame Lab** and does not claim that FPS is multiplied or that intermediate frames are generated. The target-FPS value remains an adaptive-quality budget, not an FPS unlock.
