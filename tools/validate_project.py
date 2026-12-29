#!/usr/bin/env python3
"""Static validation for Lite FPS + Bismuth Mobile 0.6.0 Alpha 3."""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
ERRORS = []
VERSION = "0.6.0"
EXPECTED_META_VERSION = "v0.6.0-alpha.3-private"

try:
    meta = json.loads((ROOT / "mod.json").read_text(encoding="utf-8"))
except Exception as exc:
    print(f"ERROR: invalid mod.json: {exc}")
    sys.exit(1)

settings = meta.get("settings", {})
if not isinstance(settings, dict):
    ERRORS.append("settings must be an object")
    settings = {}
main = (ROOT / "src/main.cpp").read_text(encoding="utf-8")
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
platform = (ROOT / "src/common/platform.hpp").read_text(encoding="utf-8")
workflow = (ROOT / ".github/workflows/build-multiplatform.yml").read_text(encoding="utf-8")
shader = (ROOT / "resources/shaders/gles/overdrawView.frag").read_text(encoding="utf-8")

if meta.get("version") != EXPECTED_META_VERSION:
    ERRORS.append(f"mod.json version must be {EXPECTED_META_VERSION}")
if not re.search(rf"project\(\s*LiteFPSBismuth\s+VERSION\s+{re.escape(VERSION)}", cmake):
    ERRORS.append("CMake project version mismatch")
if "CMAKE_CXX_STANDARD 23" not in cmake:
    ERRORS.append("C++23 is not configured")
for target in ("win", "android", "mac", "ios"):
    if meta.get("gd", {}).get(target) != "2.2091":
        ERRORS.append(f"GD target {target} must remain 2.2091")
if meta.get("name") != "Lite FPS + Bismuth Mobile":
    ERRORS.append("Geode display name changed unexpectedly")
if "PRIVATE ALPHA 3" not in meta.get("description", "").upper():
    ERRORS.append("private alpha 3 status is missing from mod description")
if settings.get("profile", {}).get("default") != "Vanilla":
    ERRORS.append("private build must default to Vanilla Fidelity")
if settings.get("profile", {}).get("one-of") != ["Vanilla", "Intelligent", "Balanced", "Aggressive", "Custom"]:
    ERRORS.append("profile list must include Vanilla and the four test profiles")
if settings.get("ui-language", {}).get("one-of") != ["English", "Spanish"]:
    ERRORS.append("language setting must expose English and Spanish")
if settings.get("ui-language", {}).get("default") != "English":
    ERRORS.append("language setting must default to English")
if settings.get("frame-interpolation-lab", {}).get("default") is not False:
    ERRORS.append("Frame Lab must default to off")

for setting_id, spec in settings.items():
    if not isinstance(spec, dict):
        continue
    name = spec.get("name", "")
    desc = spec.get("description", "")
    if any(word in name for word in ("Español", "Idioma", "Recortar", "Sin ")):
        ERRORS.append(f"Geode setting {setting_id} contains a non-English name")
    if "ES:" in desc or "¿" in desc or "¡" in desc:
        ERRORS.append(f"Geode setting {setting_id} contains Spanish metadata")
    if spec.get("type") in ("int", "float"):
        if "minimum" not in desc.lower() and "mínimo" not in desc.lower():
            ERRORS.append(f"Setting {setting_id} must explain its minimum value")
        if "maximum" not in desc.lower() and "máximo" not in desc.lower():
            ERRORS.append(f"Setting {setting_id} must explain its maximum value")

setting_ids = {k for k, v in settings.items() if isinstance(v, dict) and "type" in v}
referenced = set(re.findall(r'getSettingValue<[^>]+>\("([^\"]+)"\)', main))
missing = sorted(referenced - setting_ids)
if missing:
    ERRORS.append("C++ references settings missing from mod.json: " + ", ".join(missing))

for required in (
    "class LiteFPSGuidebookPopup : public geode::Popup", "PREV", "NEXT >",
    "updatePage()", "rebuildControls()", "LiteFPSGuidebookPopup::onControl",
    "OPEN GUIDEBOOK", "makeVanillaFidelity", '"profile", "Vanilla"',
    '"smoothframe-enabled"', '"frame-interpolation-lab"',
    '"trigger-diagnostics"', '"max-particles"',
):
    if required not in main:
        ERRORS.append(f"guidebook/private control feature missing: {required}")

status = ROOT / "BUILD_STATUS_0.6.0-ALPHA3.md"
if not status.exists():
    ERRORS.append("Alpha 3 build-status document is missing")
else:
    status_text = status.read_text(encoding="utf-8").lower()
    if "do not publish" not in status_text:
        ERRORS.append("private distribution restriction is not documented")

for hook in (
    "processMoveActions", "processRotationActions", "processTransformActions",
    "processAreaActions", "processAreaEffects", "processFollowActions",
    "processAdvancedFollowActions", "processDynamicObjectActions", "updateColor",
    "updateEffects", "updateSpawnTriggers",
):
    if hook not in main:
        ERRORS.append(f"missing observational trigger/effect hook: {hook}")
if "if (!s_cfg.triggerDiagnostics)" not in main:
    ERRORS.append("trigger profiling must have a direct no-diagnostics fast path")
if "!PlayLayer::get()" in main[main.find("inline void profileTrigger"):main.find("void reportTriggerMetrics")]:
    ERRORS.append("profileTrigger must not query PlayLayer on every unprofiled call")
if "TRIGGER_PROFILE_CALL_MASK = 0x3u" not in main or "TRIGGER_PROFILE_COLOR_CALL_MASK = 0x1Fu" not in main or "metric.samples" not in main:
    ERRORS.append("trigger profiler must retain reduced-overhead call-based sampling")
if "MoveStep" in main or "processMoveActionsStep(float" in main:
    ERRORS.append("redundant nested Move-step hook must remain removed")
if "Area-effects timing overlaps the Area pass" not in main:
    ERRORS.append("nested Area profiling limitation must be documented")
if "manager row can overlap color/opacity/pulse work" not in main:
    ERRORS.append("effect-manager aggregate profiling limitation must be documented")
if "numeric_limits<uint64_t>::max()" not in main:
    ERRORS.append("trigger counters must remain overflow-safe")

for token in ("p50Ms", "p95Ms", "p99Ms", "overBudgetFrames", "severeStutterFrames", "longStallFrames", "frameTimeWindowCursor"):
    if token not in main:
        ERRORS.append(f"Frame Lab metric missing: {token}")
if "update-delta" not in main or "intermediate frames" not in main.lower():
    ERRORS.append("Frame Lab must describe its update timing and frame-generation limitation")
if "if (!adaptiveActive && !collectFrameData && !needTriggerDiagnostics)" not in main:
    ERRORS.append("Vanilla no-diagnostics PlayLayer fast path is missing")

if "TARGET_OS_IPHONE" not in platform or "TARGET_OS_OSX" not in platform:
    ERRORS.append("Apple iOS/macOS platform detection is missing")
if "elseif(APPLE)" not in cmake or "LFB_APPLE_TARGET \"IOS\"" not in cmake or "LFB_APPLE_TARGET \"MACOS\"" not in cmake:
    ERRORS.append("CMake must distinguish initial iOS and macOS shared-hook builds")
if "LFB_APPLE_RENDERER_AVAILABLE=0" not in cmake or "LFB_APPLE_RENDERER_AVAILABLE 0" not in platform:
    ERRORS.append("Apple renderer must remain explicitly disabled until its backend is implemented")
for target in ("target: MacOS", "target: iOS", "target: Android32", "target: Android64", "target: Win64"):
    if target not in workflow:
        ERRORS.append(f"multi-platform workflow missing {target}")
if "Create GitHub Release" in workflow or "contents: write" in workflow:
    ERRORS.append("private alpha workflow must not publish releases")

if "vec3 getColorForValue" in shader:
    ERRORS.append("overdraw shader still uses the old chained ramp implementation")
if "float blue =" not in shader or "float red =" not in shader or "float green =" not in shader:
    ERRORS.append("optimized overdraw shader channel equations are missing")
if not (ROOT / "resources/shaders/gles/objectDrawing.frag").exists():
    ERRORS.append("missing object drawing shader resource")
if not (ROOT / "tools/test_shader_mapping.py").exists():
    ERRORS.append("shader numerical-equivalence regression test is missing")
if not (ROOT / "resources/logo.png").exists():
    ERRORS.append("opaque logo is not included in packaged resources")
if not (ROOT / "TRIGGER_EQUIVALENCE_TEST_MATRIX.md").exists():
    ERRORS.append("trigger vanilla-equivalence test matrix is missing")
if "return false;" not in (ROOT / "src/bismuth/batching.cpp").read_text(encoding="utf-8"):
    ERRORS.append("Bismuth batching must remain disabled until implemented and tested")

# Preset behavior must write effective values back to Geode, not only change the label.
if "applyProfilePresetToSettings" not in main or "s_lastAppliedProfile" not in main:
    ERRORS.append("profile presets must be applied once on profile transitions")
if "mod->getSettingValue<std::string>(\"profile\") != \"Custom\"" not in main:
    ERRORS.append("manual gameplay-option edits must switch non-Custom profiles to Custom")
if not (ROOT / "tools/test_profile_presets.py").exists():
    ERRORS.append("profile preset regression test is missing")
for logo_name in ("logo.png", "logo-full.png", "logo-preview.jpg"):
    logo = ROOT / logo_name
    if not logo.exists() or logo.stat().st_size < 10000:
        ERRORS.append(f"project logo asset missing or unexpectedly small: {logo_name}")
if "FPS GENERATOR RESEARCH" not in meta.get("settings", {}).get("title-frame-lab", {}).get("name", "").upper():
    ERRORS.append("FPS Generator research status is missing from Geode settings")
if "does NOT generate frames" not in meta.get("settings", {}).get("frame-interpolation-lab", {}).get("description", ""):
    ERRORS.append("Frame Lab must not claim frame generation is implemented")

if ERRORS:
    print("Lite FPS + Bismuth Mobile Alpha 3 validation FAILED:")
    for error in ERRORS:
        print(f" - {error}")
    sys.exit(1)

print("Lite FPS + Bismuth Mobile 0.6.0 Alpha 3 static validation passed")
print(f" - Geode version: {meta.get('version')}")
print(f" - Settings: {len(settings)}")
print(" - Android, Windows, macOS and iOS build definitions: present")
print(" - Trigger/effect diagnostics: Move, Rotate, Transform/Scale, Area, Follow, Dynamic, Color, Effect Manager and Spawn")
print(" - Disabled-diagnostics trigger path no longer queries PlayLayer")
print(" - Overdraw diagnostic shader uses compact equivalent channel ramps")
print(" - Persistent Vanilla/Intelligent/Balanced/Aggressive/Custom preset application is enabled")
print(" - Opaque RGB logo assets are bundled")
print(" - FPS Generator remains measurement/research only; no synthetic frames claimed")
print(" - Vanilla Fidelity remains the default test profile")
print(" - Build status: static validation only; Geode SDK builds/device tests remain required")
