# Build status — 0.5.0

## Implemented in source

- Reorganized the level-info controls into a compact category panel: Overview, Visuals & Memory, SmoothFrame, and Frame Lab.
- Added a dedicated Experimental Frame Lab toggle to the panel and Geode settings.
- Added an activation warning. The first activation is explained as early-stage telemetry, not actual frame generation.
- Added a cadence/jitter telemetry line while Frame Lab is enabled. The line explicitly reports that synthetic frames are OFF.
- Converted the Geode Language setting from a boolean to an enum: `English` / `Spanish`.
- Made all Geode setting names and descriptions English-only. Spanish remains available for the in-game help and log messages.
- Expanded the help content with clearer descriptions, known limits, and a staged interpolation roadmap.
- Updated the mod metadata description, tags, display name, and developer label for Geode's mod listing.
- Corrected the adaptive controller so disabling SmoothFrame also disables its adaptive particle tier changes.

## Not implemented

- No synthetic/interpolated frames.
- No final framebuffer capture, motion vectors, optical-flow estimator, or frame compositor.
- No EGL/Swappy presentation integration or refresh-rate forcing.
- No full Bismuth renderer or object batching integration.
- No replacement or optimization of Geometry Dash's original trigger execution engine.

## Verification status

- `mod.json` parses successfully.
- Static project validator passes.
- Source archive integrity is checked after packaging.
- Geode SDK compilation and on-device tests have **not** been performed in this environment because the matching `GEODE_SDK` is not configured.

This is a source update, not a compiled Android `.geode` package.
