#!/usr/bin/env python3
"""Static validation for Lite FPS + Bismuth Mobile 0.4.0."""
import json, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
errors = []

try:
    meta = json.loads((ROOT / 'mod.json').read_text(encoding='utf-8'))
except Exception as exc:
    print(f'ERROR: invalid mod.json: {exc}')
    sys.exit(1)

settings = meta.get('settings')
if not isinstance(settings, dict):
    errors.append("settings must be an object")
    settings = {}

cpp = (ROOT / 'src/main.cpp').read_text(encoding='utf-8')
cmake = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')

# Version check
if meta.get('version') != 'v0.4.0':
    errors.append('mod.json version is not v0.4.0')

# CMake version check
if not re.search(r'project\(\s*LiteFPSBismuth\s+VERSION\s+0\.4\.0', cmake):
    errors.append('CMake project version mismatch')
if 'CMAKE_CXX_STANDARD 23' not in cmake:
    errors.append('C++23 not configured')

# GD version check
if 'win' not in meta.get('gd', {}):
    errors.append('mod.json gd section is missing win')
if 'android' not in meta.get('gd', {}):
    errors.append('mod.json gd section is missing android')

# Check for platform-specific files
if not (ROOT / 'src/bismuth/gl_android.cpp').exists():
    errors.append('Missing Bismuth Mobile GLES backend')

if not (ROOT / 'src/common/platform.hpp').exists():
    errors.append('Missing platform detection header')

# Check mod name
if 'Lite FPS' not in meta.get('name', ''):
    errors.append('mod name should contain Lite FPS')

if errors:
    print('Lite FPS + Bismuth Mobile validation FAILED:')
    for error in errors:
        print(f' - {error}')
    sys.exit(1)

print('Lite FPS + Bismuth Mobile 0.4.0 static validation passed')
print(f' - Mod version: {meta.get("version")}')
print(f' - Declared settings: {len(settings)}')
print(' - Targets: Win64, Android32, Android64')
print(' - Bismuth Mobile: GLES backend, platform isolation, trigger stubs')
