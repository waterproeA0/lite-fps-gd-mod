# Build status — 0.6.0 Alpha 3 (Private)

## Implemented in source
- Opaque RGB logos: `logo.png` (512x512), `logo-full.png` (1024x1024), and `logo-preview.jpg` (640x640). PNGs use RGB with no alpha channel.
- Profile transitions apply their complete preset to persistent Geode settings once, then the runtime reads those values. Manual gameplay-option edits from either the guidebook or Geode settings leave preset mode and select Custom.
- FPS Generator Research is named honestly in Geode and the guidebook. The current Frame Lab measures update cadence only.
- Private build workflow targets Win64, Android32, Android64, MacOS and iOS.

## Engine integration status
- SmoothFrame is connected to the PlayLayer update path and adjusts optional particle work.
- Culling / particle controls are connected to existing Cocos draw and particle creation hooks.
- Trigger hooks preserve and call the original Geometry Dash methods; current work is diagnostic/low-overhead wrapper behavior, not replacement algorithms.
- GLES shader files remain reference/diagnostic assets. No shader replacement is wired into the live GD renderer.
- Android Bismuth capability helpers exist, but full object batching and renderer replacement are still disabled.
- macOS/iOS build targets compile the shared Geode hooks. A platform-specific Apple Bismuth renderer is not yet included.

## Validation performed in this workspace
- JSON parsing, source validator, preset regression test, shader ramp numerical regression test, logo format checks, ZIP integrity and SHA-256 generation.
- No Geode SDK build was run here. No device run, FPS benchmark, audio/input latency test, or Vanilla-equivalence gameplay test was run here.

**Do not publish.** This is a private beta test package and may contain bugs. Treat platform support as build-prepared, not device-certified, until CI and physical-device tests pass.
