# Lite FPS + Bismuth Mobile 0.4.0

Integrated performance mod combining **Lite FPS** optimizations with **Bismuth Mobile** rendering for Geometry Dash 2.2091.

**Build targets:** Windows x64 (`Win64`), Android ARMv7 (`Android32`), Android ARM64 (`Android64`).

**Geode:** 6.0.0 | **GD:** 2.2091

---

## What's integrated

### From Lite FPS 0.3.5
- Ultra Low Detail Mode (ULDM)
- Adaptive FPS tiering (frame-time based)
- Particle culling and memory budgets
- Sprite culling (gameplay + editor)
- Language selector (English / Español)
- Trigger safety (no gameplay changes)
- RAM optimization and cache management

### From Bismuth 1.1.1-alpha
- Object batching architecture (GLES-compatible)
- Shader optimization framework
- Buffer management and reuse
- GLES capability detection
- Platform isolation (WGL/OpenCL excluded from Android)

### New in 0.4.0 (Integration)
- **Bismuth Mobile GLES backend**: EGL/GLES function loading, capability detection
- **Platform isolation**: WGL/OpenCL code excluded from Android target via `#ifdef`
- **Compute shader fallback**: GLES 3.1+ detection, graceful fallback for older devices
- **Unified memory management**: Combined Lite FPS + Bismuth memory pools
- **Trigger optimization stubs**: All trigger families identified, awaiting equivalence testing
- **Integrated settings**: Single configuration page combining both mods

---

## Architecture

```
src/
├── main.cpp              # Entry point integrado
├── common/               # Platform detection, memory management
│   ├── platform.hpp
│   ├── platform.cpp
│   └── memory.cpp
├── litefps/              # Lite FPS optimizations
│   ├── culling.cpp
│   ├── uldm.cpp
│   ├── adaptive.cpp
│   └── memory.cpp
├── bismuth/              # Bismuth Mobile (GLES-compatible)
│   ├── gl_android.cpp    # EGL/GLES backend
│   ├── gl_windows.cpp    # Windows WGL (isolated)
│   └── cl_windows.cpp    # Windows OpenCL (isolated)
└── triggers/             # Trigger optimization stubs (fallback to original)
    ├── move.cpp, rotate.cpp, scale.cpp, pulse.cpp, ...
    └── area_*.cpp
```

---

## Trigger safety

Move, Rotate, Scale, Pulse, Color, Alpha, Follow, Spawn, Stop, Toggle, Camera triggers, Area Move/Rotate/Scale/Fade/Tint and other Geometry Dash 2.2 triggers are **not bypassed, paused or simplified**. Lite FPS reduces only visual work (particles, trails, off-screen rendering). 

**Phase 3 audit**: All 16 trigger families identified. Each has a stub with fallback to original behavior. Trigger optimizations require verification of equivalence before activation. The Bismuth decomp code uses internal GD structures not available via Geode 6.x public API, so optimizations are limited to:
- Caching of group lookups (conservative)
- Avoiding redundant dirtify calls
- No changes to trigger calculation, easing, timing, or execution order

See `PHASE3_LOG.md` for detailed audit results.

---

## Build

### GitHub Actions (recommended)
Push a tag `v*.*.*` to trigger automatic build + release.

### Manual
```bash
export GEODE_SDK=/path/to/geode/sdk
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Validation
```bash
python3 tools/validate_project.py
```

---

## Performance limits

No specific FPS is guaranteed. Optimization depends on device, level complexity, and trigger density. The mod prioritizes stability over raw performance.

---

## License

See upstream projects for licensing. Lite FPS and Bismuth are separate projects integrated for this release.
