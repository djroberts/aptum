# Patches

Factory patches live in the repo under `Presets/<Category>/<Name>.aptpreset`.
Every build (the `AptumPresets` CMake target, a dependency of the plugin) copies them to the user
patch folder. It updates factory files but never deletes your own patches:

| OS      | User patch folder                              |
|---------|------------------------------------------------|
| macOS   | `~/Library/Audio/Presets/Gargoyle/Aptum/`      |
| Windows | `Documents\Gargoyle\Aptum\Presets\`            |
| Linux   | `~/.local/share/Gargoyle/Aptum/Presets/`       |

On macOS this is the standard Audio Presets folder that hosts and other plugins use.
Each sub-folder is a category. Patches saved from the plugin ("Save As...") go to `User/` by default.

In the plugin, the patch bar in the header shows `CATEGORY / Name`: click it for a menu by
category (plus Init, Save As, Show Patch Folder), or step through patches with `<` / `>`.
The loaded patch name is stored in the host session.

## Categories

Arps, Bass, Bells, Brass, FX, Keys, Leads, Pads, Plucks, Strings (25 factory patches each, 5 of them built around Cosmos, the Waveshaper and the VCA compressor: `tools/presets/cosmos.py`), plus **JN-60**
(30 Juno-style patches: Osc 1 saw/pulse + a sub, both on the Juno DCO model, one envelope driving amp and filter,
JN LP filter, chorus/delay/reverb; defined in `tools/presets/jn60.py`). and **OB-JP** (50 Jupiter-8 / Oberheim style patches: two oscs on the Curtis 3340 or OB SEM model,
JP-8 or SEM filters, Env 1 amp + Env 2 filter, some with arp, sync, cross-mod or PWM; `tools/presets/objp.py`). 335 in total.

The factory patches are generated from compact definitions in `tools/presets/` (`gen.py` plus `more.py`;
`gains.json` holds each patch's level-matching master gain). Edit those and run
`python3 tools/presets/gen.py Presets` to regenerate; hand-written `.aptpreset` files work just as well.

## Macros

Four macro knobs sit left of the sources card. Each is a global 0..1 mod source (`Macro 1..4`
in the matrix): drag its handle onto any knob to route it, double-click the handle to rename it.
Macro values are parameters (`macro1..4`, automatable); names are stored with the patch.
Factory patches label and route the macros only where it helps, typically
Bright (cutoff), Grit (drive), Attack / Release, Sub, Detune, or a patch-specific gesture.

## File format

Plain XML. Only parameters that differ from the default need to be listed; loading resets
everything else to its default first.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<AptumPreset name="Acid Squelch" category="Bass" author="Aptum Factory" version="1">
  <Description>One saw, an 18 dB resonant lowpass ...</Description>
  <Macro index="1" name="Cutoff"/>
  <Param id="filter1_type"   value="LP 18"/>
  <Param id="filter1_cutoff" value="330"/>
  <Param id="mod1_src"       value="Env 2"/>
  <Param id="mod1_dst"       value="Filter 1 Cutoff"/>
  <Param id="mod1_amt"       value="0.42"/>
  <Param id="fx5_on"         value="on"/>
  <Param id="mod2_src"       value="Macro 1"/>
  <Param id="mod2_dst"       value="Filter 1 Cutoff"/>
  <Param id="mod2_amt"       value="0.35"/>
</AptumPreset>
```

- `id` is the parameter ID (see `Source/Parameters.h`).
- Values are in the plain units shown on the knob: Hz, ms, semitones, cents, dB, 0..1 for percentages.
- Choices can be given by name, exactly as in the UI (`"MG LP 24"`, `"Juno DCO"`, `"Env 3"`,
  `"Legato"`, mod destinations like `"Osc 2 Pitch Sweep"`) or by index.
- Booleans: `on` / `off`.
- FX `p1..p5` are normalised 0..1; their meaning depends on the slot's effect type
  (`Source/dsp/FxTypes.h`). Default slot types: 1 Chorus, 2 Phaser, 3 Flanger, 4 Tremolo, 5 Delay, 6 Reverb.
  If you change a slot's `type`, set all its `p` values too.
- `name` should match the file name and `category` the folder; the tests check this.

## Sound design notes

- Env 1 is the amp envelope of every source by default; give a layer its own amp envelope via
  `oscN_env` / `noise_env` (e.g. the bark and tine layers of *Velvet EP*).
- Filter envelopes are mod-matrix routes, usually `Env 2 -> Filter 1 Cutoff`. Cutoff amounts are
  normalised over 20 Hz..20 kHz (~10 octaves), so `0.3` is about 3 octaves.
- `Voice Pitch` spans +-24 st, so vibrato amounts are tiny (`0.004` is about 0.2 st).
- Every factory patch assigns the mod wheel to something musical, and velocity to brightness.

## Tests

`AptumTests` loads every patch in `Presets/`, fails on any unknown parameter or unparsable value,
renders a note and checks the level is sane, and checks that save -> load round-trips.
