#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/SynthSettings.h"

namespace aptum
{

namespace ParamIDs
{
    // Osc 1 waveforms (each can be enabled independently and mixed)
    inline constexpr const char* sawOn       = "osc1_saw_on";
    inline constexpr const char* sawLevel    = "osc1_saw_level";
    inline constexpr const char* pulseOn     = "osc1_pulse_on";
    inline constexpr const char* pulseLevel  = "osc1_pulse_level";
    inline constexpr const char* pulseWidth  = "osc1_pulse_width";
    inline constexpr const char* sineOn      = "osc1_sine_on";
    inline constexpr const char* sineLevel   = "osc1_sine_level";
    inline constexpr const char* triOn       = "osc1_tri_on";
    inline constexpr const char* triLevel    = "osc1_tri_level";

    // Per-waveform phase offset (0..1 cycle) relative to the shared phase accumulator
    inline constexpr const char* sawPhase    = "osc1_saw_phase";
    inline constexpr const char* pulsePhase  = "osc1_pulse_phase";
    inline constexpr const char* sinePhase   = "osc1_sine_phase";
    inline constexpr const char* triPhase    = "osc1_tri_phase";

    // Osc 1 global
    inline constexpr const char* unison      = "osc1_unison";
    inline constexpr const char* detune      = "osc1_detune";
    inline constexpr const char* spread      = "osc1_spread";
    inline constexpr const char* octave      = "osc1_octave";
    inline constexpr const char* semi        = "osc1_semi";
    inline constexpr const char* fine        = "osc1_fine";
    inline constexpr const char* oscLevel    = "osc1_level";
    inline constexpr const char* oscModel    = "osc1_model";   // analog character model
    inline constexpr const char* oscDrift    = "osc1_drift";

    // Sub oscillators (index 0 = -1 oct, 1 = -2 oct)
    struct SubIDs { const char* on; const char* wave; const char* level; const char* phase; const char* width; const char* model; const char* env; const char* pan; const char* octave; const char* out; };
    inline constexpr SubIDs sub[2] {
        { "sub1_on", "sub1_wave", "sub1_level", "sub1_phase", "sub1_width", "sub1_model", "sub1_env", "sub1_pan", "sub1_octave", "sub1_out" },
        { "sub2_on", "sub2_wave", "sub2_level", "sub2_phase", "sub2_width", "sub2_model", "sub2_env", "sub2_pan", "sub2_octave", "sub2_out" },
    };

    /** Oscillator parameter ID (osc 0..2), e.g. oscID (1, "saw_on") -> "osc2_saw_on".
        Keys: <wave>_on / _level / _phase (wave = saw, pulse, sine, tri), pulse_width, unison, detune,
        spread, pan, octave, semi, fine, level, model, drift, env (which envelope is this osc's amp env), out (filter 1/2/3 or direct). */
    inline juce::String oscID (int osc, const juce::String& key) { return "osc" + juce::String (osc + 1) + "_" + key; }

    // Osc 3 -> Osc 2 link: hard sync and cross modulation (shown on the Osc 2 tab)
    inline constexpr const char* oscSync = "osc2_sync";
    inline constexpr const char* oscXMod = "osc2_xmod";

    // Noise (per voice, before the filters)
    // Noise 1 keeps the original "noise_*" IDs; noise 2 is "noise2_*"
    struct NoiseIDs { const char* on; const char* type; const char* level; const char* tone; const char* pan;
                      const char* env; const char* out; const char* key; const char* rate; };
    inline constexpr NoiseIDs noise[2] {
        { "noise_on",  "noise_type",  "noise_level",  "noise_tone",  "noise_pan",  "noise_env",  "noise_out",  "noise_key",  "noise_rate" },
        { "noise2_on", "noise2_type", "noise2_level", "noise2_tone", "noise2_pan", "noise2_env", "noise2_out", "noise2_key", "noise2_rate" },
    };

    /** Envelope parameter ID (env 0..3); key = attack / decay / sustain / release,
        attack_curve / decay_curve / release_curve (-1..1, 0 = straight), volume (0..1).
        Env 1 keeps the original "amp_*" IDs so saved state still loads. */
    inline juce::String envID (int env, const juce::String& key)
    {
        return env == 0 ? "amp_" + key : "env" + juce::String (env + 1) + "_" + key;
    }

    // Amp envelope (= envelope 1)
    inline constexpr const char* ampAttack   = "amp_attack";
    inline constexpr const char* ampDecay    = "amp_decay";
    inline constexpr const char* ampSustain  = "amp_sustain";
    inline constexpr const char* ampRelease  = "amp_release";

    /** Filter parameter ID (filter 0..2), e.g. filterID (0, "cutoff") -> "filter1_cutoff".
        Keys: on, type, cutoff, res, drive, key, volume. */
    inline juce::String filterID (int filter, const juce::String& key) { return "filter" + juce::String (filter + 1) + "_" + key; }

    /** LFO parameter ID (lfo 0..3). Keys: shape, rate, sync, division, trigger, mono, phase, delay, fade, smooth, volume. */
    inline juce::String lfoID (int lfo, const juce::String& key) { return "lfo" + juce::String (lfo + 1) + "_" + key; }

    /** Mod matrix slot parameter ID (slot 0..15). Keys: src, dst (0 = none, d + 1 = destination d), amt, bipolar, on. */
    inline juce::String modID (int slot, const juce::String& key) { return "mod" + juce::String (slot + 1) + "_" + key; }

    /** Filters 2 and 3: series (F1 -> F2 -> F3) or parallel (F1 -> F2 + F3). */
    inline constexpr const char* filterRouting = "filter_routing";

    // Voicing
    inline constexpr const char* voiceMode   = "voice_mode";
    inline constexpr const char* glideTime   = "voice_glide";
    inline constexpr const char* glideAlways = "voice_glide_always";
    inline constexpr const char* bendUp      = "voice_bend_up";     // pitch wheel range, semitones
    inline constexpr const char* bendDown    = "voice_bend_down";

    // Arpeggiator
    inline constexpr const char* arpOn       = "arp_on";
    inline constexpr const char* arpMode     = "arp_mode";
    inline constexpr const char* arpOctaves  = "arp_octaves";
    inline constexpr const char* arpRate     = "arp_rate";
    inline constexpr const char* arpGate     = "arp_gate";
    inline constexpr const char* arpSwing    = "arp_swing";
    inline constexpr const char* arpRepeats  = "arp_repeats";
    inline constexpr const char* arpLatch    = "arp_latch";
    inline constexpr const char* arpVelocity = "arp_velocity";
    inline constexpr const char* arpSteps    = "arp_steps";
    /** Step pattern (step 0..15): on = play, off = rest; accent = louder. */
    inline juce::String arpStepID (int step)   { return "arp_step" + juce::String (step + 1); }
    inline juce::String arpAccentID (int step) { return "arp_accent" + juce::String (step + 1); }

    /** FX slot parameter ID (slot 0..5), e.g. fxID (0, "type") -> "fx1_type".
        Keys: type, on, mode, mix, p1..p5 (generic 0..1, meaning depends on the type - see dsp/FxTypes.h). */
    inline juce::String fxID (int slot, const juce::String& key) { return "fx" + juce::String (slot + 1) + "_" + key; }
    inline const juce::StringArray fxKeys { "type", "on", "mode", "mix", "p1", "p2", "p3", "p4", "p5" };

    /** Plugin-state property holding a slot's waveshaper curve ("x,y;x,y;..."); absent = linear. */
    inline juce::String fxCurveProp (int slot) { return "fx" + juce::String (slot + 1) + "_curve"; }

    /** Macro knob (macro 0..3): a global 0..1 mod source. */
    inline juce::String macroID (int m) { return "macro" + juce::String (m + 1); }

    // Master
    inline constexpr const char* masterGain  = "master_gain";
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Display names of aptum::FilterType, in enum order. */
inline juce::StringArray filterTypeNames()
{
    return { "JN LP", "JN HP", "LP 12", "LP 18", "LP 24", "BP 12", "BP 18", "BP 24", "HP 12", "HP 18", "HP 24",
             "JP-4 LP", "JP-6 LP", "JP-6 BP", "JP-6 HP", "JP-8 LP 12", "JP-8 LP 24",
             "SM LP", "SM BP", "SM Notch", "SM HP", "MS LP", "MS HP",
             "MG LP 24", "MG LP 12", "MG BP", "MG HP",
             "SP LP", "SP BP", "SP HP",
             "Disperser", "Comb +", "Comb -", "Comb FF", "Dist Comb", "Notch", "Dual BP", "Dual Notch",
             "Formant A", "Formant I", "Formant U", "Samp Hold" };
}

} // namespace aptum
