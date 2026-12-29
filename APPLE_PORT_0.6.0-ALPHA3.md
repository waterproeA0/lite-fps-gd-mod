# Initial Apple port — macOS and iOS

Alpha 3 keeps the shared Geode runtime/hooks portable and includes MacOS and iOS targets in the private CI matrix and `mod.json` GD compatibility list. The build workflow uses the Geode build action's `MacOS` and `iOS` targets on macOS runners.

The present Apple path is an initial shared-code port only: SmoothFrame, diagnostics, settings, and hook source are common C++; it does not yet include a custom Apple Bismuth renderer. Apple graphics APIs and context handling must be implemented separately and validated on real macOS/iOS installations. iOS also requires careful compatibility with Geode's patchless environment; avoid runtime code generation and raw executable-memory patching.

A successful CI build is required before calling the source port buildable, and a device/app test is required before calling either platform supported.

CMake now emits a distinct initial target status and compile definition for iOS vs macOS. Both explicitly set `LFB_APPLE_RENDERER_AVAILABLE=0` so other code cannot assume that the Apple Bismuth backend exists.
