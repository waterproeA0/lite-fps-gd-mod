# Trigger processing and profiler — 0.5.3

## What changed

- Kept the original Geometry Dash Move, Rotate, Transform/Scale, and Area routines intact.
- Removed the extra `processMoveActionsStep` timing hook. In the 2.2091 call path this method dispatches the inner trigger passes (including Transform, Rotate, Move, Follow, and Area), so timing it alongside those functions added nested overhead and made totals easier to misread.
- The diagnostic profiler still counts every observed call, but reads the high-resolution clock only on one frame out of four while diagnostics are enabled.
- Reports distinguish total observed calls from timed samples. Average and maximum durations are estimates based on the sampled calls.
- Profiling remains opt-in and off by default. With diagnostics disabled, the original functions are called directly.

## What this does and does not optimize

This release reduces the overhead and duplication introduced by our own trigger instrumentation. It does **not** yet accelerate Geometry Dash's internal Move/Rotate/Scale/Area algorithms, skip trigger work, cache action state, or change timing/easing/order. That deeper optimization needs the relevant engine state and safe invalidation rules, followed by frame-by-frame equivalence tests on levels that combine overlapping triggers, easing, groups, and area effects.

Pulse remains excluded because its effect-manager route has not been independently audited for a safe platform hook.
