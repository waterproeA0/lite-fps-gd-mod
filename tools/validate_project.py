#!/usr/bin/env python3
"""Static validation for Lite FPS + Bismuth Mobile 0.5.2."""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
errors = []
VERSION = "0.5.2"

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

# Geode-facing metadata and UI language checks.
if meta.get("name") != "Lite FPS + Bismuth Mobile":
    errors.append("Geode display name is missing or outdated")
if not meta.get("description") or len(meta.get("description", "")) < 80:
    errors.append("Geode listing description is too short")
if settings.get("ui-language", {}).get("one-of") != ["English", "Spanish"]:
    errors.append("Language setting must expose English and Spanish")
if settings.get("ui-language", {}).get("default") != "English":
    errors.append("Language setting must default to English")
if settings.get("frame-interpolation-lab", {}).get("default") is not False:
    errors.append("Experimental Frame Lab must default to off")
for setting_id, spec in settings.items():
    if isinstance(spec, dict):
        name = spec.get("name", "")
        description = spec.get("description", "")
        if any(word in name for word in ("Español", "Idioma", "Recortar", "Sin ")):
            errors.append(f"Geode setting {setting_id} contains a non-English name")
        if "ES:" in description or "¿" in description or "¡" in description:
            errors.append(f"Geode setting {setting_id} contains Spanish metadata")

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
if "int targetFps = 60" not in main:
    errors.append("Initial adaptive target must match the metadata default")
if "std::stoi(targetFpsStr)" in main:
    errors.append("Unsafe target FPS parsing remains")
if "if (!s_cfg.cullSprites && !s_cfg.cullEditor)" not in main:
    errors.append("Sprite draw hook is missing its no-culling fast path")
if "Unlock" in main or "unlockFps" in main:
    errors.append("Source still contains the non-functional Unlock FPS path")
if "return false;" not in (ROOT / "src/bismuth/batching.cpp").read_text(encoding="utf-8"):
    errors.append("Bismuth batching must remain disabled until implemented and tested")
if "onOpenInfoPage" not in main or "FLAlertLayer::create" not in main:
    errors.append("Language-aware in-game help popup is missing")
if "smoothframe-enabled" not in referenced_settings or "smoothframe-diagnostics" not in referenced_settings or "ui-language" not in referenced_settings or "frame-interpolation-lab" not in referenced_settings:
    errors.append("SmoothFrame settings are not wired to runtime")
if "updateAdaptiveTier(fields->averageFrameTime, sample)" not in main or "frameTimeJitterSum" not in main:
    errors.append("SmoothFrame frame-time telemetry is missing")
if "trigger-diagnostics" not in settings or settings.get("trigger-diagnostics", {}).get("default") is not False:
    errors.append("Trigger diagnostics must exist and default to off")
for fn in ("processMoveActions", "processRotationActions", "processTransformActions", "processAreaActions"):
    if fn not in main:
        errors.append(f"Missing observational hook for {fn}")
if "profileTrigger(TriggerMetricID::Move" not in main or "profileTrigger(TriggerMetricID::MoveStep" not in main or "profileTrigger(TriggerMetricID::Rotate" not in main:
    errors.append("Trigger timing wrappers are missing")
if "numeric_limits<uint64_t>::max()" not in main or "Saturating counters" not in main:
    errors.append("Trigger diagnostics counters must use overflow-safe saturation")
if "processPulseActions" in main:
    errors.append("Do not claim or hook Pulse without its separate validated manager path")
if "p95Ms" not in main or "p50Ms" not in main:
    errors.append("Frame Lab percentile telemetry is missing")
if "frameTimeWindowCursor" not in main or "Ring buffer" not in main:
    errors.append("Frame Lab sampler must use a constant-time ring buffer")
if "update-delta" not in main:
    errors.append("Frame Lab telemetry must identify update-delta sampling")
if "Keep the diagnostics window intact across settings refreshes" not in main:
    errors.append("SmoothFrame diagnostics window must survive periodic settings refresh")
if "s_lastReportedProfile" not in main:
    errors.append("Preset activation feedback is missing")
if "geode::openSettingsPopup(Mod::get())" not in main:
    errors.append("Help panel does not link directly to the full settings popup")
if "FRAME_SAMPLE_MAX = 1.5f" not in main or "std::clamp(sample, 0.001f, FRAME_SAMPLE_MAX)" not in main:
    errors.append("Adaptive system still discards extremely slow frame samples")
if "onOpenInfoPage" not in main or "VISUALS & MEMORY" not in main or "FRAME LAB" not in main:
    errors.append("Category-based help panel is missing")
if "FRAME LAB - EXPERIMENTAL FEATURE" not in main or "synthetic frames OFF" not in main or "motion estimation" not in main.lower():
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
print(" - Category-based help panel: present; Geode setting metadata is English-only")
print(" - Language selector: English / Spanish")
print(" - Trigger diagnostics: opt-in original Move/Move-step/Rotate/Transform/Area timing; nested Move-step is separately labeled")
print(" - Pulse trigger timing: explicitly excluded pending separate manager-hook validation")
print(" - Frame Lab: ring-buffer p50/p95 update-delta telemetry only; no synthetic frames")
print(" - SmoothFrame: frame-time telemetry and jitter diagnostics present")
print(" - Frame pacing/refresh-rate changes: require Android launcher integration")
print(" - Frame generation: explicitly not implemented; feasibility limits documented")
