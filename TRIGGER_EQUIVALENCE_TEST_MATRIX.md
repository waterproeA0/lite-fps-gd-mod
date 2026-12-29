# Vanilla-equivalence test matrix — 0.6.0 Alpha 2

The following checks are required before activating any custom trigger fast path. Compare a clean Geometry Dash 2.2091 run against the private build using the same device, refresh/FPS settings, level, start position, and playback conditions.

| Family | Required cases | Equality requirements |
|---|---|---|
| Move | multiple groups, overlapping commands, static/dynamic groups, player/camera locks | object positions, completion time, easing curve, order |
| Rotate | center/target groups, relative and absolute rotation, simultaneous rotations, player filters | angle, pivot, order and completion time |
| Transform / Scale | independent X/Y scale, relative rotation, overlapping transforms, reset | scale, rotation, pivot and timing |
| Color / HSV | main/detail channels, copy color, HSV, blending, color groups | RGB/HSV result, transition duration and blend |
| Fade / Opacity | opacity actions, area fade, enter/exit, reset and overlapping actions | opacity at every sampled point, start/end timing |
| Pulse | fade-in, hold, fade-out, exclusive/nonexclusive, copied color and priority | color/HSV curve and exact timing |
| Area effects | move, rotate, transform, tint and fade; distance falloff; target groups | affected objects, coordinates, values, reset and enter/exit timing |
| Follow | regular, advanced, player follow, control IDs, stop/reset | target tracking and update order |
| Spawn / Toggle / Stop | delays, group remapping, repeated activation, pause/resume | active state and action order |

Cross-cutting scenarios: editor preview, start positions, practice checkpoints, replay, reverse sequences, platformer mode, two-player mode, speed changes, level restart, pause/resume, and very high trigger density.

For every candidate optimization, keep a callable fallback to the original Geode-bound method until all cases pass. Compare both rendered frame captures and the relevant object/action state where observable. Any visual, timing, ordering, or gameplay mismatch blocks activation.

## Performance measurements

Use the profiler only to identify hot passes. Measure with diagnostics OFF for baseline performance, then ON to quantify profiler overhead. Report median and tail frame times, not only average FPS. Run repeated passes to avoid drawing conclusions from one noisy run.
