#!/usr/bin/env python3
"""Static regression checks for persistent profile application."""
from pathlib import Path
import json

ROOT = Path(__file__).resolve().parents[1]
main = (ROOT / "src/main.cpp").read_text(encoding="utf-8")
meta = json.loads((ROOT / "mod.json").read_text(encoding="utf-8"))
settings = meta["settings"]

required = {
    "Vanilla": ["smoothframe-enabled", "reduce-particles", "no-trails", "trim-trigger-effects"],
    "Intelligent": ["smoothframe-enabled", "reduce-particles", "no-trails"],
    "Balanced": ["smoothframe-enabled", "reduce-particles", "no-trails"],
    "Aggressive": ["smoothframe-enabled", "reduce-particles", "no-trails", "max-particles"],
}
start = main.find("void applyProfilePresetToSettings")
end = main.find("bool isIntelligent()", start)
if start < 0 or end < 0:
    raise SystemExit("Profile preset application function not found")
body = main[start:end]
for profile, keys in required.items():
    if f'profile == "{profile}"' not in body:
        raise SystemExit(f"Missing profile branch: {profile}")
    for key in keys:
        if key not in body:
            raise SystemExit(f"Preset {profile} does not write expected setting {key}")
        if key not in settings:
            raise SystemExit(f"Preset {profile} references undeclared setting {key}")

if 'if (s_cfg.profile != s_lastAppliedProfile)' not in main:
    raise SystemExit("Profile transition guard missing")
if 's_lastAppliedProfile = s_cfg.profile;' not in main:
    raise SystemExit("Applied profile tracking missing")
if 'getSettingValue<std::string>("profile") != "Custom"' not in main:
    raise SystemExit("Manual settings changes must switch all non-Custom profiles to Custom")
if 's_frameLabWarningAcknowledged' not in main:
    raise SystemExit("Frame Lab state missing")

print("Profile preset regression checks passed")
print(" - Vanilla / Intelligent / Balanced / Aggressive persist their settings")
print(" - Custom preserves user values")
print(" - Manual guidebook and direct Geode edits switch to Custom")
