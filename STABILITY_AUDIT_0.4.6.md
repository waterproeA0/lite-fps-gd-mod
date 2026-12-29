# Stability audit — 0.4.6

## Input and scope

- Base source archive: `Lite-FPS-Bismuth-Mobile-0.4.5-source.zip`.
- Reviewed current source before editing; preserved original trigger execution and disabled Bismuth batching.
- Scope: presets, settings explanations, language-aware help, and Frame Generation feasibility documentation.
- No Geode SDK build or physical-device run was available in this workspace.

## Changes

1. Added a HELP/AYUDA button to the existing online LevelInfoLayer menu. The popup text and button label follow the saved Spanish/English toggle.
2. Expanded all numeric setting descriptions to state the minimum and maximum behavior and explain when each setting applies.
3. Added once-per-profile-change diagnostic messages, avoiding periodic log spam.
4. Clarified the preset behavior in code and documentation. Balanced applies its budget to newly created particle systems. Aggressive no longer multiplies its dedicated budget by the generic particle-quality setting a second time.
5. Preserved the user's saved individual settings when switching to Custom; presets only alter the runtime copy.
6. Decided not to implement Frame Generation. This codebase does not capture/control the complete final render/present path and has no reliable motion vectors for all Geometry Dash objects/effects. Frame blending would not be true frame generation and could add artifacts, latency, and GPU load.

## Known UI limitation

The language toggle changes the custom HELP/AYUDA popup and diagnostic log messages. Geode's built-in names and description buttons are static values loaded from `mod.json`; they remain bilingual rather than dynamically changing language when this toggle is flipped.

## Not implemented / not claimed

- No Frame Generation or synthetic FPS.
- No display refresh-rate unlock.
- No active replacement Bismuth renderer or object batching.
- No trigger execution optimization.
- No measured FPS or RAM improvement.

## Verification performed

- Parsed `mod.json` as valid JSON.
- Ran `python3 tools/validate_project.py` successfully.
- Checked the archive contents and integrity after packaging.

## Verification still required

- Compile with the exact Geode SDK used by the target installation.
- Install and test the HELP/AYUDA button on Android64.
- Confirm the language toggle switches the popup language.
- Test each preset in levels with sufficient particle systems to observe the intended differences.
- Compare mod-disabled vs. mod-enabled frame-time percentiles on the same device, level, and thermal conditions.
- Check editor, practice, retry, music synchronization, and long sessions.
