# GLES Shader Audit — 0.5.1

## Changes

- Reworked the overdraw diagnostic color ramp into a branchless `mix`/`step` formulation. Adjacent color ramps share endpoint colors so the segment boundaries retain the same visual result. This is an alternate shader formulation, not a measured speedup: it removes fragment-dependent branches but computes multiple ramps, so it must be benchmarked on Mali before claiming it is faster.
- Kept `objectDrawing.frag` to one texture sample plus vertex-color modulation.
- Kept the sprite fallback vertex shader attribute-based and GLES 3.0 compatible; it does not require compute shaders or SSBOs.
- Kept the basic shader path intentionally minimal.

## Limitation

These are shader resources only. The current mod does not yet compile or bind them into Geometry Dash's live renderer, so they do not currently reduce in-game GPU time. They are groundwork for a future renderer integration, not an active performance improvement in this release.
