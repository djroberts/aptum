# Changelog

All notable changes to Aptum are recorded here. Versions follow [Semantic Versioning](https://semver.org/).
The version lives in `project(Aptum VERSION ...)` in `CMakeLists.txt`.

## [1.1.3] - 2026-12-17

### Added
- CI: pushing a `v*` tag now publishes a GitHub release with zipped VST3 / AU / CLAP (macOS) and VST3 / CLAP (Windows) builds.

## [1.1.2] - 2026-12-17

### Fixed
- CI: macOS job now runs on `macos-15` (the `macos-14` runner config was rejected).

## [1.1.1] - 2026-12-17

### Changed
- README now shows a screenshot of the editor.

## [1.1.0] - 2026-12-17

### Added
- FX: **VCA Compressor** (peak/RMS, soft knee, stereo-linked, parallel via Mix) with gain-reduction LEDs.
- FX: **Waveshaper** with a drawable level-domain transfer curve (smooth, floor, pre/post gain, optional DC block); curve is saved with the plugin state.
- Fifth generic FX parameter per slot (`fxN_p5`).

### Changed
- Envelope display and FX panel UI reworked.
- Updated the "1999 Hit" OB-JP preset and the README intro.

## [1.0.0] - 2026-12-17

- First tracked release of Aptum.
- Formats: VST3, AU (macOS), CLAP.
- CI builds for macOS and Windows (`.github/workflows/build.yml`).
