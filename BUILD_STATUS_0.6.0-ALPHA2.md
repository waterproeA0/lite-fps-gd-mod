# Lite FPS + Bismuth Mobile — 0.6.0 Alpha 2 (private)

## Scope

This is the second private alpha of the planned 0.6.0 / 1.0 Alpha track. Do not publish it to the Geode index or create a public release while vanilla-equivalence and platform validation are incomplete.

## Trigger/effect processing coverage

The runtime continues to call Geometry Dash's original implementations. This alpha adds low-overhead instrumentation and removes an unnecessary `PlayLayer::get()` query from the diagnostics-disabled path.

Observed entry points:

- `GJBaseGameLayer::processMoveActions`
- `GJBaseGameLayer::processRotationActions`
- `GJBaseGameLayer::processTransformActions`
- `GJBaseGameLayer::processAreaActions`
- `GJBaseGameLayer::processAreaEffects` (overlaps the Area pass)
- `GJBaseGameLayer::processFollowActions`
- `GJBaseGameLayer::processAdvancedFollowActions`
- `GJBaseGameLayer::processDynamicObjectActions`
- `GJBaseGameLayer::updateColor` (per-object, sparse sample)
- `GJEffectManager::updateEffects` (aggregate including color/opacity/pulse processing)
- `GJEffectManager::updateSpawnTriggers`

The profiler times one in every four calls for normal passes and one in every 32 calls for high-frequency per-object color updates. Call-based sampling works in gameplay and editor and does not rely on the PlayLayer frame counter. Call counts remain separate from timed sample counts. Area/effect-manager rows may overlap other processing and must not be summed as independent work.

**Important limitation:** this is not yet a replacement or rewrite of Geometry Dash's internal trigger algorithms. The game logic is proprietary and only exposed through Geode bindings. Changing group caches, easing, trigger ordering, interpolation, or state mutation without a complete implementation and reference tests would risk changing levels. This alpha prepares the hot paths for measurement and reduces mod-side overhead; it does not claim that every native trigger has already been accelerated.

## Shader work

- Simplified the GLES 3.0 overdraw diagnostic color ramp from chained vector mixes to three direct channel ramps.
- Preserved the same piecewise linear mapping for the original 0..255 overdraw input range; the math was checked over a dense input sample.
- The object drawing shader remains a single texture sample multiplied by vertex color; it is already minimal for its interface.
- The difference shader retains two samples because it compares two independent frame textures.
- These resources are still not connected to Geometry Dash's live renderer. No gameplay shader speedup is claimed.

## Platform preparation

- `mod.json` declares GD 2.2091 for Windows, Android, macOS and iOS.
- CMake accepts Windows, Android, and Apple targets.
- CI matrix includes `Win64`, `Android32`, `Android64`, `MacOS` and `iOS`.
- Apple builds currently compile shared hooks/diagnostics only; no Apple-specific custom renderer is enabled.
- GitHub workflow uploads private test artifacts and deliberately does not create releases.

## Validation status

- JSON and project structure: static validator passed.
- Python tooling: `py_compile` passed for both validation scripts.
- Overdraw shader equation: maximum sampled channel error was below 2.3e-16 over 250,001 input values.
- Geode SDK compilation: not run in this environment because `GEODE_SDK` is not configured (`GEODE_SDK` is unset).
- Device / game tests: not run.
- Vanilla equivalence: not certified.

Required next tests include compilation for all five targets, clean install, gameplay and editor runs, dense trigger stress levels, color/fade/pulse visual comparisons, and frame-time comparisons with diagnostics off and on.
