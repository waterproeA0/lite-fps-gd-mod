# Shader audit — 0.6.0 Alpha 2

| Resource | Alpha 2 status | Reason |
|---|---|---|
| `basic.vert` | unchanged | One matrix transform; no redundant vertex math. |
| `basic.frag` | unchanged | Uniform solid color; no texture lookup. |
| `objectDrawing.vert` | unchanged | Minimal position/UV/color pass-through. |
| `objectDrawing.frag` | unchanged | One texture sample and color modulation. |
| `differenceMode.frag` | unchanged | Two texture samples are required to compare two frames. |
| `overdrawView.frag` | simplified | Replaces chained mix ramps with algebraically equivalent clamped channel ramps. |

The overdraw mapping is blue to green over [0,3], green to yellow over [3,7], yellow to orange over [7,12], then orange to red over [12,17], clamping to red beyond 17. The channel equations preserve this mapping:

- `blue = 1 - clamp(v / 3, 0, 1)`
- `red = clamp((v - 3) / 4, 0, 1)`
- `green = min(clamp(v / 3, 0, 1), clamp(1.7 - 0.1 * v, 0, 1))`

All resource files remain diagnostic/reference assets. They are not injected into the live Cocos2d/Geometry Dash renderer. Therefore this shader change does not claim a gameplay FPS improvement.
