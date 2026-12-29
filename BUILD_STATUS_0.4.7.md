# Build status — 0.4.7

- Based on the supplied 0.4.6 source ZIP.
- Added three help pages and a direct Geode settings popup shortcut.
- Improved Intelligent sampling for very slow frames.
- Removed expensive sprite/particle bounds culling from the Aggressive preset; manual culling options remain available in Custom.
- Updated project and metadata version to 0.4.7.
- Static validation and ZIP integrity are checked during packaging.
- Geode compilation was not performed: matching Geode SDK is not available in this workspace.
- No physical Android test or FPS measurement was performed.

This is a source release, not a compiled `.geode` file. Heavy-level performance remains unverified; original object rendering and trigger execution are not optimized by this source.
