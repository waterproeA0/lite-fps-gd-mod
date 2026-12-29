# GLES shader audit — 0.5.2

The GLES 3.0 shader sources remain diagnostic/reference assets and are not wired into Geometry Dash's live Cocos2d renderer. Therefore this release does not claim a gameplay shader speedup.

- `objectDrawing.frag`: one texture sample and one color modulation.
- `basic.frag`: one uniform color output.
- `overdrawView.frag`: branchless diagnostic color ramp.
- `differenceMode.frag`: two texture samples for visual comparison; intended for offline/debug comparison, not a gameplay fast path.

No shader was substituted into the game's render pipeline. Any future shader optimization must be benchmarked on GLES 3.0 devices, especially tile-based mobile GPUs, and visually compared against the original output.
