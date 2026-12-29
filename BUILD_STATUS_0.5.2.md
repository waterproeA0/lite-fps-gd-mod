# Build status — 0.5.2

## Included
- Trigger diagnostics now separately measure the Move pass and its nested Move step.
- Trigger metric counters use saturating arithmetic to prevent long-session integer wraparound.
- Updated mod metadata and documentation.
- Existing trigger execution remains the Geometry Dash original implementation.

## Not included / not claimed
- No accelerated Move/Rotate/Scale/Pulse implementation.
- Pulse timing is not hooked yet.
- No live shader replacement or proven gameplay shader speedup.
- No real frame generation or Bismuth renderer replacement.

## Validation
- Source archive integrity and metadata JSON validation are required before distribution.
- Geode SDK compilation and Android device testing have not been performed in this environment.
