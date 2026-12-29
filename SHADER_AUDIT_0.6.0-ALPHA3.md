# Shader and renderer audit — 0.6.0 Alpha 3

## What is present
- `basic.vert` / `basic.frag`: minimal GLES 3.0 solid-color program resources.
- `objectDrawing.vert` / `objectDrawing.frag`: attribute-based sprite sample and color modulation resources.
- `differenceMode.frag`: two-frame diagnostic difference view.
- `overdrawView.frag`: diagnostic overdraw ramp whose piecewise RGB mapping is checked numerically by `tools/test_shader_mapping.py`.

## Runtime connection
These shader files are still not installed as replacements for Geometry Dash's live Cocos renderer. They are not advertised as gameplay acceleration. The Android GL helper only detects GLES capabilities and provides guarded resource helpers; `src/bismuth/batching.cpp` deliberately reports batching as unavailable. The macOS/iOS port only builds shared Geode hooks and has no custom Apple renderer.

## Alpha 3 decision
Keep the vanilla Cocos shader path unchanged. Replacing it before state, blending, texture, stencil, batching, and render-order equivalence tests would risk visual differences and crashes. Renderer integration remains a subsequent private-alpha milestone.
