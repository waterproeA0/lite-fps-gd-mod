# Trigger profiling — 0.5.2

This release improves the observability and safety of trigger timing; it does not replace Geometry Dash trigger algorithms.

## Measured passes

- Move pass (`GJBaseGameLayer::processMoveActions`)
- Move step (`processMoveActionsStep`) — nested inside Move; do not add this value to the Move pass total
- Rotate pass (`processRotationActions`)
- Transform/Scale pass (`processTransformActions`)
- Area actions pass (`processAreaActions`)

## Safety

- Profiling is opt-in and disabled by default.
- With profiling disabled, each hook calls the original Geometry Dash implementation directly.
- No trigger is skipped, reordered, cached, merged, or time-adjusted.
- Timing accumulators use saturating arithmetic to avoid integer wraparound in long sessions.
- Pulse is still not profiled because its processing entry point needs a separate platform-specific hook audit.

## Why this is not yet trigger optimization

Move, Rotate, Scale/Transform, and Pulse depend on engine-owned action state, easing, group membership, simultaneous commands, and update ordering. A safe fast path needs a verified cache invalidation strategy and equivalence tests against the original implementation. This release deliberately does not add speculative caches or alter those semantics.
