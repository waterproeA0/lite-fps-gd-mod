# Engine integration status — 0.6.0 Alpha 3

| Feature | Connection to live game | Alpha 3 status |
|---|---|---|
| SmoothFrame adaptive | `PlayLayer::postUpdate`, optional particle draw/capacity hooks | Connected; only changes optional particle work |
| Vanilla / Intelligent / Balanced / Aggressive / Custom presets | Geode stored settings + `RuntimeSettings` snapshot | Connected; profile writes values on transition and detects manual overrides |
| Particle culling / sprite culling / ULDM / trails / death FX | Cocos draw and player visual hooks | Connected; visual-only and may differ from Vanilla when enabled |
| Trigger Diagnostics | Original `GJBaseGameLayer` / `GJEffectManager` methods wrapped and called | Connected as measurement only; no native trigger algorithm replaced |
| FPS Generator Research / Frame Lab | PlayLayer update-delta sampler and warning | Connected as diagnostics only; not a frame generator |
| GLES shader resources | Resource files + offline equivalence check | Not connected to live Cocos rendering |
| Bismuth batching / renderer | Android GL capability scaffold | Disabled; no validated replacement renderer |
| macOS / iOS port | Shared Geode hooks + separate CMake target definitions + CI targets | Initial build preparation; CI/device validation still required |

No performance uplift or Vanilla-equivalence claim is made without in-game A/B testing on the same level, game version, device, and settings.
