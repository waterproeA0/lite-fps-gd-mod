# Changelog

## v0.3.4
- Corrected particle preset logic so Aggressive/Balanced/Intelligent particle budgets are not bypassed by a blanket particle-draw disable.
- Made loading fast-out apply explicitly to particle, streak and sprite draw hooks during PlayLayer initialization.
- Combined loading and profile particle multipliers with safe bounds.
- Guarded frame-time sampling when the Cocos2d director is unavailable.
- Added a pre-build validator for JSON, settings IDs, project versions and target matrix.
- Updated GitHub Actions to build supported Geode targets: Win64, Android32 and Android64.
- Documented that Win32 is not a supported target of the official Geode build action; no unsupported Win32 build is requested.
- Set CMake project version to 0.3.4, CMake minimum 3.29 and C++23 (required by the Geode 5/6 toolchain).

## v0.3.3
- Added Android32 ARMv7 target.
- Added configurable culling margins and adaptive settings.
