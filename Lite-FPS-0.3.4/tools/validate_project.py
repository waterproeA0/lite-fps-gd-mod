#!/usr/bin/env python3
"""Static validation for Lite FPS. No Geode SDK is required."""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
errors = []

try:
    meta = json.loads((ROOT / "mod.json").read_text(encoding="utf-8"))
except Exception as exc:
    print(f"ERROR: mod.json is invalid: {exc}")
    sys.exit(1)

settings = meta.get("settings")
if not isinstance(settings, dict):
    errors.append("mod.json: 'settings' must be an object")
    settings = {}

cpp = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
workflow = (ROOT / ".github" / "workflows" / "build-multiplatform.yml").read_text(encoding="utf-8")

# Every setting fetched by C++ must exist in mod.json.
used = set(re.findall(r'getSettingValue\s*<[^>]+>\s*\(\s*"([^"]+)"\s*\)', cpp))
available = set(settings)
for key in sorted(used - available):
    errors.append(f"C++ reads setting '{key}', but mod.json does not define it")

# Validate simple setting shape/ranges.
for key, item in settings.items():
    if not isinstance(item, dict) or "type" not in item:
        errors.append(f"setting '{key}' must be an object with a type")
        continue
    typ = item["type"]
    if typ in ("int", "float"):
        if not isinstance(item.get("default"), (int, float)):
            errors.append(f"numeric setting '{key}' has no numeric default")
        if "min" in item and "max" in item and item["min"] > item["max"]:
            errors.append(f"setting '{key}' has min greater than max")

version = str(meta.get("version", "")).lstrip("v")
cmake_match = re.search(r'project\(\s*\w+\s+VERSION\s+([0-9.]+)', cmake)
if not cmake_match:
    errors.append("CMakeLists.txt: project VERSION was not found")
elif cmake_match.group(1) != version:
    errors.append(f"version mismatch: mod.json={version}, CMake={cmake_match.group(1)}")

if not re.search(r"cmake_minimum_required\(VERSION\s+3\.29", cmake):
    errors.append("CMakeLists.txt: Geode toolchain requires CMake 3.29 or newer")
if not re.search(r"set\(CMAKE_CXX_STANDARD\s+23\)", cmake):
    errors.append("CMakeLists.txt: Geode 5/6 requires C++23")

# Geode's official build action supports Win64, Android32 and Android64;
# there is no official Win32 target in the action's target list.
required_targets = {"Win64", "Android32", "Android64"}
for target in sorted(required_targets):
    if f"target: {target}" not in workflow:
        errors.append(f"workflow is missing supported target {target}")
if re.search(r'target:\s*Win32\b', workflow):
    errors.append("Win32 is not a supported target of geode-sdk/build-geode-mod")

# Keep the platform metadata broad enough for desktop Windows and Android.
if "win" not in meta.get("gd", {}):
    errors.append("mod.json gd section is missing 'win'")
if "android" not in meta.get("gd", {}):
    errors.append("mod.json gd section is missing 'android'")

if errors:
    print("Lite FPS validation FAILED:")
    for error in errors:
        print(f" - {error}")
    sys.exit(1)

print("Lite FPS validation passed")
print(f" - Mod version: {meta.get('version')}")
print(f" - Declared settings: {len(settings)}")
print(f" - C++ setting reads: {len(used)}")
print(" - Build targets: Win64, Android32, Android64")
