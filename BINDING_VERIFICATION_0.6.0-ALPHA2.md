# Geode binding verification — Geometry Dash 2.2091

The following method signatures were checked against the official `geode-sdk/bindings` repository, file `bindings/2.2091/GeometryDash.bro`, at commit `c08b8a394560899f74025c7eecb1c86ce4071845`.

- `GJBaseGameLayer::updateColor(...)` — line 9909.
- `GJBaseGameLayer::processAdvancedFollowActions(float)` — line 10162.
- `GJBaseGameLayer::processAreaEffects(...)` — line 10164.
- `GJBaseGameLayer::processDynamicObjectActions(int, float)` — line 10173.
- `GJBaseGameLayer::processFollowActions()` — line 10174.
- `GJBaseGameLayer::processMoveActions()` — line 10176.
- `GJBaseGameLayer::processRotationActions()` — line 10183.
- `GJBaseGameLayer::processTransformActions(bool)` — line 10189.
- `GJEffectManager::updateEffects(float)` — line 11224.
- `GJEffectManager::updateSpawnTriggers(float)` — line 11228.

Source: https://github.com/geode-sdk/bindings/blob/c08b8a394560899f74025c7eecb1c86ce4071845/bindings/2.2091/GeometryDash.bro

This is signature verification only. It does not prove that the `$modify` hooks compile against a particular Geode SDK binary or that they behave correctly at runtime. The project must still be built and tested for each target.
