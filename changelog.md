# Changelog

## 0.3.5
- Rebuilt Intelligent mode as a four-tier frame-time controller with hysteresis and 24 FPS default target.
- Added ULDM option in mod settings and a toggle on online level-info pages.
- Added per-system particle cap and stronger load-time particle budgeting.
- Added editor off-screen sprite culling with safety margin.
- Added draw throttling for existing particles under heavy load.
- Shortened setting labels and introduced English/Español enum selection.
- Removed misleading experimental content-scale slider.
- Kept Move/Rotate/Pulse/Area trigger execution and collision logic untouched.

## 0.3.4
- Added Android32 and Windows x64 build targets.
- Fixed null-safe frame-time sampling.
