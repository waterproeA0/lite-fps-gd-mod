# Stability audit — 0.4.7

## Source inspected
- User-provided `Lite-FPS-Bismuth-Mobile-0.4.6-source.zip`.
- Reviewed `src/main.cpp`, `mod.json`, `CMakeLists.txt`, validation script, and existing status docs.

## Findings addressed
1. Intelligent mode discarded any frame-time sample above 500 ms. At approximately 1 FPS, the adaptive system could therefore fail to react. Samples are now validated and clamped to 1.5 seconds instead of rejected.
2. Aggressive preset enabled sprite and particle bounds culling. Sprite bounds checks transform four corners for each sprite and can add substantial CPU work in very large levels. Aggressive now leaves those bounds-culling paths off and relies on particle draw throttling/cosmetic reductions.
3. Help was a single text alert and did not provide direct access to configuration. It is now split into three pages, with a SETTINGS shortcut that opens Geode's native settings popup.

## Important limitations
- The mod still does not own the complete renderer.
- Bismuth batching/shader pipeline is not integrated.
- Trigger execution is not optimized.
- No guaranteed improvement for Slay Moment or other 1 FPS levels.
- Geode SDK build and Android device testing remain required.

## Verification
- JSON parse and project static validator are run before packaging.
- ZIP integrity is checked after packaging.
