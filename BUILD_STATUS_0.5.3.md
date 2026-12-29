# Build status — 0.5.3

## Included

- Trigger diagnostic overhead reduced: redundant nested Move-step timing hook removed.
- Trigger profiler counts all calls but times only one in every four frames while enabled; logs total calls and timed sample count separately.
- Frame Lab now logs p50/p95/p99, jitter, estimated 1% low, target-budget adherence, 1.5x/2x stutter counts, and >=100 ms update intervals.
- Help text, Geode metadata, and project documentation updated.

## Not included / not claimed

- No replacement or acceleration of Geometry Dash's internal trigger algorithms yet.
- No Pulse timing hook.
- No true frame generation, direct display-presentation measurement, GPU timing, or frame pacing integration.
- No full Bismuth renderer replacement; Android path remains OpenGL ES scaffolding.

## Validation

Static project validation, JSON parsing, source-archive integrity, and source consistency checks are required before distribution. Geode SDK compilation and Android device tests have not been performed in this environment.
