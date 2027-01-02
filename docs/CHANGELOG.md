# Changelog

Changes between releases, for users of glbsketch-viewer. Versioning follows the pre-1.0 rules in
[TODO.md](TODO.md): breaking changes bump the MINOR, additions and fixes the PATCH.

## [0.1.1] — 02.01.2027

### Added

- **`glbsketch-window`, for those who develop glbsketch:** a window to walk about in a scene, to measure how long its picture takes, to compare versions of glbsketch, and to see why a line is where
  it is. With it comes `glbsketch-compare`, which compares them from a command line. For Windows and Linux (x64), in a package of its own; an assistant does not need it.

### Changed

- **A large scene is read two to three times faster,** and takes less memory.
- **A scene of too many triangles is told with numbers:** how many it has, and the limit.

## [0.1.0] — 31.12.2026

### Added

- **An MCP server for reviewing a 3D scene:** `scene` tells what is in a GLB file, `look` draws it and tells what is seen, `at` tells what is at points of the picture.
- **`check` finds what goes through what, and what hangs in the air,** counted from the shapes.
- **Several views on one sheet and things filled with colours,** so that one look is enough to compare sides and to tell small things apart.
- **Ready to run on Windows and Linux** (x64): one file, with nothing to install.
