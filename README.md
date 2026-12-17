# Aptum

A polyphonic synth by **Gargoyle**, forged for sounds that hit hard and sit right in the mix. Aptum pairs a
clean, bright, white-based interface with a voice that moves from glassy digital tones to gritty analog-style growl.

- **Version:** 1.2.1
- **Formats:** VST3, AU (macOS), CLAP
- **Platforms:** macOS (universal: Apple Silicon + Intel), Windows (VST3, CLAP)
- **Built with:** JUCE 8

| Light | Dark |
| --- | --- |
| ![Aptum, light mode](docs/screenshot-light.png) | ![Aptum, dark mode](docs/screenshot-dark.png) |

## Download

Download the latest version from the releases page:

**https://github.com/djroberts/aptum/releases/latest**

Each release contains an installer per platform:

| File | Platform | Installs |
|------|----------|----------|
| `Aptum-macOS-Installer.pkg` | macOS (Apple Silicon + Intel) | VST3, AU, CLAP (selectable) to `/Library/Audio/Plug-Ins/{VST3,Components,CLAP}` |
| `Aptum-Windows-Installer.exe` | Windows (64-bit) | VST3, CLAP (selectable) to `C:\Program Files\Common Files\{VST3,CLAP}` |
| `Aptum-Linux.tar.gz` | Linux (x86-64) | VST3, CLAP, presets via `install.sh` to `~/.vst3`, `~/.clap` (untested by the author) |

### macOS

1. Open `Aptum-macOS-Installer.pkg` and pick the formats you want.
2. The installer is not yet signed or notarized, so Gatekeeper will block it on first open:
   right-click the `.pkg` → Open, or allow it in System Settings → Privacy & Security.
3. Rescan plugins in your host.

### Windows

1. Run `Aptum-Windows-Installer.exe` and pick the formats you want. SmartScreen may warn because the
   installer is unsigned: choose More info → Run anyway.
2. Rescan plugins in your host.

## Factory patches

Aptum ships with 100 factory patches, ten in each category: **Arps, Bass, Bells, Brass, FX, Keys, Leads,
Pads, Plucks, Strings**.

Factory patches are copied to your user patch folder on every build and on install:

| OS      | User patch folder                              |
|---------|------------------------------------------------|
| macOS   | `~/Library/Audio/Presets/Gargoyle/Aptum/`      |
| Windows | `Documents\Gargoyle\Aptum\Presets\`            |
| Linux   | `~/.local/share/Gargoyle/Aptum/Presets/`       |

Updates overwrite factory files but never delete your own patches. Patches you save from the plugin
go to `User/` by default. See [docs/PRESETS.md](docs/PRESETS.md) for the file format.

## Features

### Oscillators

- **Osc 1, 2 and 3.** Each oscillator mixes four waveforms: saw, pulse (with pulse width), sine and
  triangle. Each waveform has its own on/off switch, level and phase offset.
- **Band-limited tables.** Waveforms are built with inverse FFT at 23 half-octave bands from 16 Hz to
  32 kHz, so high notes stay free of aliasing.
- **Analog models.** Each oscillator can use one of six models: Ideal, Mini D (Moog-style), Curtis 3340
  (Prophet-5 rev3-style), SSM 2030 (Prophet-5 rev2-style), OB SEM (Oberheim-style) and Juno DCO
  (Roland-style). These are informed approximations rather than measurements, and they change ramp
  shape, reset behaviour, drift, and low-note droop.
- **Unison (Osc 1).** Up to 7 voices with detune, stereo spread and a choice of random start phase.
- **Drift.** A per-voice tolerance and slow random wander that makes the oscillators breathe like
  hardware. Subs stay phase-locked to Osc 1.
- **Octave, semitone and fine tuning** per oscillator, plus per-oscillator level.

### Sub oscillators

- Two subs at −1 and −2 octaves.
- Waveforms: sine, triangle, pulse (with width) and saw.
- Each sub has level, phase, pan, output routing and its own envelope choice.

### Noise

- Two noise sources with white, pink and arcade noise types.
- Tone control, level, pan, output routing, and a key-tracked rate.

### Filters

- Filter types include Juno and Jupiter ladder and HP models, Moog-style 12/18/24 dB LP, BP and HP
  filters, Jupiter-6 SVF modes, and Oberheim SEM SVF modes (LP, BP, notch and HP).
- Serial or parallel routing between the filters.
- Each filter has its own cutoff, resonance, drive and key tracking.

### Envelopes and LFOs

- Four ADSR envelopes. Each oscillator and sub picks which envelope shapes its amplitude.
- Attack and release curves.
- Two LFOs (in the mod matrix as LFO 1 to 4) with sine, triangle, saw up/down, square, sample-and-hold
  and smooth random shapes. They can run free, retrigger, or one-shot.

### Modulation matrix

- Sources: Env 1 to 4, LFO 1 to 4, velocity, note, mod wheel, aftertouch, pitch bend, random and four
  macros.
- Destinations include pitch, detune, pulse width, levels, filter cutoff and resonance, drive, pan,
  and FX parameters.
- Each route has an amount from −100 % to +100 % of the destination's range.
- Four macro knobs, each a global 0..1 source, that you can drag onto any knob. Macro values are
  automatable and names are saved with the patch.

### Voicing

- Polyphonic (16 voices), mono, and legato modes.
- Velocity and pitch-bend response, with a configurable bend range.
- Voice stealing.

### Arpeggiator

- Modes: Up, Down, Up/Down, Down/Up, Up and Down, Converge, Diverge, As Played, Random and Chord.
- Rates from 1/1 to 1/32, with dotted and triplet variants.

### Effects

Each effects slot has one of the following, with per-effect modes:

- **Reverb:** Spring, Plate, Room, Hall, Vintage Hall.
- **Chorus:** Chorus I, II and I+II.
- **Delay:** stereo, ping-pong and tape.
- **Phaser** and **Flanger** (positive and negative feedback).
- **Ring modulator** with sine, triangle and square carriers.
- **Tremolo** with sine, triangle and square shapes.
- **Disperser.**

### Interface

- Light, bright layout: header, subs, oscillator tabs (1 to 3), envelope tabs (1 to 4), filter,
  effects, modulation and arpeggiator panels, and an on-screen keyboard.
- Patch bar in the header shows `CATEGORY / Name`. Click it for a patch menu, or step through patches
  with `<` and `>`. The loaded patch is stored in your host session.

## Building from source

Requirements: CMake 3.22 or newer, a C++20 compiler (Xcode on macOS, Visual Studio 2022 on Windows),
and JUCE 8.0.12. If `~/projects/audio/JUCE` is not present, CMake fetches JUCE for you.

### macOS

```sh
./build.sh            # Release VST3, installed to ~/Library/Audio/Plug-Ins/VST3/
./build.sh debug      # Debug build
UNIVERSAL=1 ./build.sh  # arm64 + x86_64
```

To build AU and CLAP too:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Aptum_VST3 Aptum_AU Aptum_CLAP
```

Bundles are written to `build/Aptum_artefacts/Release/`.

### Windows

```sh
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Output is in `build\Aptum_artefacts\Release\`.

### Tests

```sh
cmake -S . -B build-tests -DCMAKE_BUILD_TYPE=Release -DAPTUM_BUILD_TESTS=ON
cmake --build build-tests --target AptumTests -j
build-tests/AptumTests_artefacts/Release/AptumTests /tmp/aptum.png
```

The tests check wavetable shape and scale, aliasing guards, render sanity (finite output, sane peaks,
silence when all waves are off) and the light theme. The optional argument writes an editor screenshot.

## Continuous integration

Two independent workflows build on every push and pull request, each producing an installer:

- `.github/workflows/build-macos.yml`: universal `.pkg` installer (VST3, AU, CLAP, selectable).
- `.github/workflows/build-windows.yml`: Inno Setup `.exe` installer (VST3, CLAP, selectable).
- `.github/workflows/build-linux.yml`: `Aptum-Linux.tar.gz` (VST3, CLAP, presets, `install.sh`), x86-64, built on Ubuntu 22.04.

Every push to `main` publishes the installers to the GitHub release named after the version in
`CMakeLists.txt` (e.g. `v1.1.6`); each workflow attaches its own installer as soon as it finishes
(neither waits for the other). Pushing a `v*` tag does the same for that tag.

## Versioning

The version is set once in `CMakeLists.txt` (`project(Aptum VERSION ...)`). Release notes live in
[CHANGELOG.md](CHANGELOG.md).

## Credits

Aptum by Gargoyle. Built with [JUCE](https://juce.com) and
[clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions).
