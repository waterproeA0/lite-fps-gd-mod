# Profile preset behavior — Alpha 3

The profile setting is no longer only a label. On each profile transition, the mod applies the preset to Geode's persistent setting values exactly once; then `refreshSettings()` reads those stored values into the runtime snapshot.

| Profile | Applied settings | Intended behavior |
|---|---|---|
| Vanilla | Disables culling, particle reductions, trails/shake/death suppression, Fast Load and adaptive work | Vanilla visual baseline |
| Intelligent | Enables SmoothFrame; restores full particle capacity and normal visual toggles | Adaptive optional particle workload under sustained pressure |
| Balanced | Enables particle-capacity reduction using Balanced Budget; leaves trails and culling normal | Moderate reduction for newly created particle systems |
| Aggressive | Enables particle reduction, hides trails, caps newly created systems at 128 | Strong visual/per-system reduction; not intended for equivalence testing |
| Custom | Does not overwrite individual settings | User-owned values are preserved |

Editing a gameplay option from the guidebook first selects Custom. Changes made directly from Geode settings are detected during the next settings refresh and also switch to Custom, so a preset cannot silently overwrite the edit. Switching from a preset to Custom retains the last applied values as the starting point for manual adjustment.

Profiles do not mutate already-created particle systems retroactively. They do not change physics, collisions, audio, input, trigger ordering, or the engine's frame cap.
