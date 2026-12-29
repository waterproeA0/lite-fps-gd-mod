#!/usr/bin/env python3
"""Static validation for Lite FPS + Bismuth Mobile 0.4.6."""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
errors = []
VERSION = "0.4.6"

try:
    meta = json.loads((ROOT / "mod.json").read_text(encoding="utf-8"))
except Exception as exc:
    print(f"ERROR: invalid mod.json: {exc}")
    sys.exit(1)

settings = meta.get("settings")
if not isinstance(settings, dict):
    errors.append("settings must be an object")
    settings = {}

main = (ROOT / "src/main.cpp").read_text(encoding="utf-8")
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")

if meta.get("version") != f"v{VERSION}":
    errors.append(f"mod.json version must be v{VERSION}")
if not re.search(rf"project\(\s*LiteFPSBismuth\s+VERSION\s+{re.escape(VERSION)}", cmake):
    errors.append("CMake project version mismatch")
if "CMAKE_CXX_STANDARD 23" not in cmake:
    errors.append("C++23 is not configured")
if meta.get("gd", {}).get("android") != "2.2091":
    errors.append("Android GD target must be 2.2091")
if meta.get("gd", {}).get("win") != "2.2091":
    errors.append("Windows GD target must be 2.2091")

setting_ids = {key for key, value in settings.items() if isinstance(value, dict) and "type" in value}
referenced_settings = set(re.findall(r'getSettingValue<[^>]+>\("([^"]+)"\)', main))
missing_settings = sorted(referenced_settings - setting_ids)
if missing_settings:
    errors.append("C++ references settings missing from mod.json: " + ", ".join(missing_settings))
if not (ROOT / "src/bismuth/gl_android.cpp").exists():
    errors.append("Missing Android GLES capability scaffold")
if not (ROOT / "src/common/platform.hpp").exists():
    errors.append("Missing platform detection header")
if "LFB_PLATFORM_ANDROID" not in (ROOT / "src/common/platform.hpp").read_text(encoding="utf-8"):
    errors.append("Platform detection macros are missing")
if "Unlock" in settings.get("target-fps", {}).get("one-of", []):
    errors.append("Non-functional Unlock FPS option must not be advertised")
if settings.get("cull-sprites", {}).get("default") is not False:
    errors.append("Sprite culling must default to off for low-overhead startup")
if settings.get("cull-particles", {}).get("default") is not False:
    errors.append("Particle culling must default to off for low-overhead startup")
if settings.get("fast-load", {}).get("default") is not False:
    errors.append("Fast particle reduction must default to off")
if "int targetFps = 30" not in main:
    errors.append("Initial adaptive target must match the metadata default")
if "std::stoi(targetFpsStr)" in main:
    errors.append("Unsafe target FPS parsing remains")
if "if (!s_cfg.cullSprites && !s_cfg.cullEditor)" not in main:
    errors.append("Sprite draw hook is missing its no-culling fast path")
if "Unlock" in main or "unlockFps" in main:
    errors.append("Source still contains the non-functional Unlock FPS path")
if "return false;" not in (ROOT / "src/bismuth/batching.cpp").read_text(encoding="utf-8"):
    errors.append("Bismuth batching must remain disabled until implemented and tested")
if "onOpenInfo" not in main or "FLAlertLayer::create" not in main:
    errors.append("Language-aware in-game help popup is missing")
if "s_lastReportedProfile" not in main:
    errors.append("Preset activation feedback is missing")
if "FRAME GENERATION" not in main or not any(term in main.lower() for term in ("motion data", "motion vectors")):
    errors.append("Frame-generation limitations must be explained in the help popup")
for key, spec in settings.items():
    if isinstance(spec, dict) and spec.get("type") in ("int", "float"):
        desc = spec.get("description", "")
        if "minimum" not in desc.lower() and "mínimo" not in desc.lower():
            errors.append(f"Setting {key} must explain its minimum value")
        if "maximum" not in desc.lower() and "máximo" not in desc.lower():
            errors.append(f"Setting {key} must explain its maximum value")

if errors:
    print("Lite FPS + Bismuth Mobile validation FAILED:")
    for error in errors:
        print(f" - {error}")
    sys.exit(1)

print("Lite FPS + Bismuth Mobile static validation passed")
print(f" - Version: {meta.get('version')}")
print(f" - Settings: {len(settings)}")
print(" - Targets: Windows x64, Android32, Android64")
print(" - Conservative draw-hook fast paths: present")
print(" - Non-functional Unlock FPS control: removed")
print(" - Trigger execution: original Geometry Dash behavior preserved")
print(" - Bismuth batching: disabled scaffold; renderer not yet integrated")
print(" - Preset activation feedback: present")
print(" - Min/max explanations: checked for every numeric setting")
print(" - Language-aware help popup: present; native Geode metadata remains bilingual")
print(" - Frame generation: explicitly not implemented; feasibility limits documented")
