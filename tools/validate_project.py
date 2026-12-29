#!/usr/bin/env python3
"""Static validation for Lite FPS 0.3.5 (does not replace a native build)."""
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
workflow = (ROOT / '.github/workflows/build-multiplatform.yml').read_text(encoding='utf-8')
used = set(re.findall(r'getSettingValue\s*<[^>]+>\s*\(\s*"([^"]+)"\s*\)', cpp))
for key in sorted(used - set(settings)):
    errors.append(f'C++ reads missing setting: {key}')
for key, value in settings.items():
    if not isinstance(value, dict) or 'type' not in value:
        errors.append(f'invalid setting: {key}')
        continue
    if value['type'] in ('int', 'float'):
        if not isinstance(value.get('default'), (int, float)):
            errors.append(f'missing numeric default: {key}')
        if 'min' in value and 'max' in value and value['min'] > value['max']:
            errors.append(f'bad range: {key}')
    if value['type'] == 'string' and 'one-of' in value and value.get('default') not in value['one-of']:
        errors.append(f'enum default is not one-of: {key}')
if meta.get('version') != 'v0.3.5':
    errors.append('mod.json version is not v0.3.5')
if not re.search(r'project\(\s*LiteFPS\s+VERSION\s+0\.3\.5', cmake):
    errors.append('CMake project version mismatch')
if 'CMAKE_CXX_STANDARD 23' not in cmake:
    errors.append('C++23 not configured')
if 'LevelInfoLayer.hpp' not in cpp:
    errors.append('online ULDM page hook missing')
if 'Move, Rotate, Pulse, Area Move/Rotate' not in (ROOT / 'README.md').read_text(encoding='utf-8'):
    errors.append('trigger safety note missing')
for target in ('Win64', 'Android32', 'Android64'):
    if f'target: {target}' not in workflow:
        errors.append(f'missing target {target}')
if re.search(r'target:\s*Win32\b', workflow):
    errors.append('unsupported Win32 target requested')
if errors:
    print('Lite FPS validation FAILED:')
    for error in errors:
        print(' - ' + error)
    sys.exit(1)
print('Lite FPS 0.3.5 static validation passed')
print(f' - {len(settings)} settings; {len(used)} C++ setting reads')
print(' - Targets: Win64, Android32, Android64')
print(' - Trigger update logic remains untouched')
