# Changelog

All notable changes to Aptum are recorded here. Versions follow [Semantic Versioning](https://semver.org/).
The version lives in `project(Aptum VERSION ...)` in `CMakeLists.txt`.

## [2.0.1] - 2026-12-19

### Fixed
- The oscillator wave display now follows modulation: phase, pulse width and level changes from LFOs and envelopes (including the subs on Osc 1) redraw the waveform live.

## [2.0.0] - 2026-12-18

### Added
- Cosmos effect: Nephilim's ambient reverb (16-line modulated network with in-loop diffusion), with Decay, Swell, Pre-Delay, Motion and Tone.
- About 55 new factory presets (Bass, Brass, Bells, FX, Keys, Leads, Pads, Plucks, Strings, Arps), five of them built around Cosmos, the Waveshaper and the VCA compressor.

### Changed
- **Breaking:** the Reverb "Hall" mode is removed (it sounded the same as Vintage Hall). Reverb modes are renumbered, so presets and projects saved with Hall now load as Vintage Hall, and Vintage Hall is mode 3 instead of 4.
- Dark mode: secondary text is lighter for better contrast.

## [1.3.1] - 2026-12-17

### Fixed
- Linux (GCC) build: `Halfband.h` and `MinBlep.h` now include `<cstddef>` and use `std::size_t`, fixing a compile error on Linux. No change to the sound or behaviour on macOS or Windows.

## [1.3.0] - 2026-12-17

### Added
- Linux (x86-64) build: a GitHub Action produces `Aptum-Linux.tar.gz` with VST3, CLAP, the factory presets and an `install.sh` that installs for the current user. Built on Ubuntu 22.04; not yet tested on real Linux hosts.

## [1.2.1] - 2026-12-17

### Changed
- README shows light and dark mode screenshots side by side; version line updated.

## [1.2.0] - 2026-12-17

### Added
- Dark mode: a "Dark" switch in the header (under "Keys") swaps the whole UI to a deep blue-slate palette with off-white text and brightened section accents. The choice is remembered for all Aptum instances.

### Fixed
- Grouped model / choice menus (two-level sub-menus) now select and display the correct item; the parameter is bound by item id instead of menu position.

## [1.1.8] - 2026-12-17

### Fixed
- Installers now include the factory presets (they were missing, so a fresh install had an empty preset list). Windows: new "Factory presets" component installs to `Documents\Gargoyle\Aptum\Presets` (follows OneDrive-redirected Documents). macOS: new "Factory presets" package copies them to `~/Library/Audio/Presets/Gargoyle/Aptum`. Existing files are never overwritten.

## [1.1.7] - 2026-12-17

### Changed
- Mono mode: overlapping (legato-played) notes now only glide in pitch without retriggering the envelopes; a note played after the previous one was released restarts all envelopes from zero.
- Build: silenced third-party deprecation warnings on macOS, removed the JUCE splash-screen define, and fixed a few compiler warnings (float comparisons, shadowed names).

## [1.1.6] - 2026-12-17

### Fixed
- CI: installers are now published to the GitHub release on every push to `main` (release tag taken from the version in `CMakeLists.txt`), so the README download link has files without manually pushing a tag.

## [1.1.5] - 2026-12-17

### Changed
- README: Download section now describes the macOS `.pkg` and Windows `.exe` installers (formats, install locations, unsigned-installer warnings) instead of loose plugin files.

## [1.1.4] - 2026-12-17

### Changed
- CI: macOS and Windows now build in two independent workflows (`build-macos.yml`, `build-windows.yml`) instead of one.
- CI: both produce installers instead of zips: a macOS `.pkg` (VST3 / AU / CLAP, selectable) and a Windows Inno Setup `.exe` (VST3 / CLAP, selectable).
- CI: on a `v*` tag each workflow attaches its own installer to the GitHub release as soon as it finishes; neither waits for the other.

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
