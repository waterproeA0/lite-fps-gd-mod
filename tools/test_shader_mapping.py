#!/usr/bin/env python3
"""Numerically compare the legacy and simplified overdraw color ramps."""
import math


def clamp(value: float) -> float:
    return max(0.0, min(1.0, value))


def mix(a: float, b: float, t: float) -> float:
    t = clamp(t)
    return a + (b - a) * t


def legacy(value: float):
    v = max(value, 0.0)
    blue_to_green = (0.0, mix(0.0, 1.0, v / 3.0), mix(1.0, 0.0, v / 3.0))
    green_to_yellow = (mix(0.0, 1.0, (v - 3.0) / 4.0), 1.0, 0.0)
    yellow_to_orange = (1.0, mix(1.0, 0.5, (v - 7.0) / 5.0), 0.0)
    orange_to_red = (1.0, mix(0.5, 0.0, (v - 12.0) / 5.0), 0.0)
    lower = tuple(mix(blue_to_green[i], green_to_yellow[i], 1.0 if v >= 3.0 else 0.0) for i in range(3))
    upper = tuple(mix(yellow_to_orange[i], orange_to_red[i], 1.0 if v >= 12.0 else 0.0) for i in range(3))
    return tuple(mix(lower[i], upper[i], 1.0 if v >= 7.0 else 0.0) for i in range(3))


def simplified(value: float):
    v = max(value, 0.0)
    blue = 1.0 - clamp(v / 3.0)
    red = clamp((v - 3.0) * 0.25)
    green = min(clamp(v / 3.0), clamp(1.7 - v * 0.1))
    return red, green, blue


def main():
    max_error = 0.0
    samples = 250_001
    for i in range(samples):
        value = i / 1000.0
        expected, actual = legacy(value), simplified(value)
        max_error = max(max_error, *(abs(a - b) for a, b in zip(expected, actual)))
    if not math.isfinite(max_error) or max_error > 1e-12:
        raise SystemExit(f"Shader ramp equivalence FAILED: max error={max_error:.12g}")
    print(f"Shader ramp equivalence passed: {samples} samples, max channel error={max_error:.3g}")


if __name__ == "__main__":
    main()
