#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>

namespace aptum
{

/** Six FX slots in series after the synth (before master gain). Every slot has the same generic
    parameters (type, on, mode, mix, p1..p5 normalised 0..1); what p1..p4 mean depends on the type.
    Swapping two cards swaps all their parameter values. */
inline constexpr int numFxSlots  = 6;
inline constexpr int numFxParams = 5;

/** Effect types (choice parameter order - append only, indices are saved in state). */
enum FxType : int { FxNone = 0, FxReverb, FxChorus, FxDelay, FxPhaser, FxFlanger, FxRingMod, FxTremolo, FxDisperser, NumFxTypes };

enum FxReverbMode : int { ReverbSpring = 0, ReverbPlate, ReverbRoom, ReverbHall, ReverbVintageHall };
enum FxChorusMode : int { ChorusI = 0, ChorusII, ChorusI_II };
enum FxDelayMode  : int { DelayStereo = 0, DelayPingPong, DelayTape };
enum FxFlangerMode : int { FlangerPositive = 0, FlangerNegative };
enum FxWaveMode   : int { FxWaveSine = 0, FxWaveTriangle, FxWaveSquare };   // ring mod carrier, tremolo shape

struct FxSlotSettings
{
    int   type = FxNone;
    bool  on   = false;
    int   mode = 0;
    float mix  = 0.5f;
    std::array<float, numFxParams> p {};
};

//==============================================================================
/** Value mappings shared by the DSP and the UI text. */
namespace fxmap
{
    inline float expMap (float v, float lo, float hi) { return lo * std::pow (hi / lo, juce::jlimit (0.0f, 1.0f, v)); }
    inline float expInv (float x, float lo, float hi) { return std::log (x / lo) / std::log (hi / lo); }

    inline float reverbDecaySec (float v) { return expMap (v, 0.2f, 12.0f); }
    inline float reverbToneHz (float v)   { return expMap (v, 1200.0f, 18000.0f); }
    inline float reverbPreMs (float v)    { return 250.0f * v * v; }

    inline float delayTimeMs (float v)    { return expMap (v, 10.0f, 2000.0f); }
    inline float delayFeedback (float v)  { return 0.98f * v; }

    inline float modRateHz (float v)      { return expMap (v, 0.02f, 10.0f); }     // phaser, flanger
    inline float flangerDelayMs (float v) { return expMap (v, 0.1f, 10.0f); }

    inline float ringFreqHz (float v)     { return expMap (v, 20.0f, 5000.0f); }
    inline float ringLfoHz (float v)      { return expMap (v, 0.05f, 20.0f); }

    inline float tremRateHz (float v)     { return expMap (v, 0.1f, 20.0f); }

    inline int   disperserPoles (float v)    { return juce::jlimit (2, 100, juce::roundToInt (2.0f + 98.0f * v)); }
    inline float disperserFeedback (float v) { return 0.9f * v; }
    /** Allpass corner of the Disperser at 48 kHz (intensity: 0 = ~3 kHz, 1 = ~75 Hz). */
    inline float disperserCoeff (float v)    { return 0.2f - 0.195f * juce::jlimit (0.0f, 1.0f, v); }

    /** Tempo divisions for the stepped "Sync" knob (index 0 = off, use the free rate / time). */
    struct Division { const char* name; double beats; };
    inline constexpr std::array<Division, 16> divisions {{
        { "Off", 0.0 }, { "1/32", 0.125 }, { "1/16T", 1.0 / 6.0 }, { "1/16", 0.25 }, { "1/8T", 1.0 / 3.0 },
        { "1/16D", 0.375 }, { "1/8", 0.5 }, { "1/4T", 2.0 / 3.0 }, { "1/8D", 0.75 }, { "1/4", 1.0 },
        { "1/2T", 4.0 / 3.0 }, { "1/4D", 1.5 }, { "1/2", 2.0 }, { "1/2D", 3.0 }, { "1 bar", 4.0 }, { "2 bars", 8.0 } }};

    inline int divisionIndex (float v) { return juce::jlimit (0, (int) divisions.size() - 1, juce::roundToInt (v * (float) (divisions.size() - 1))); }
    inline float divisionValue (int index) { return (float) index / (float) (divisions.size() - 1); }
}

//==============================================================================
struct FxTypeInfo
{
    juce::String name;
    juce::StringArray modes;
    int defaultMode = 0;
    std::array<juce::String, numFxParams> params;   // empty = unused knob
    std::array<float, numFxParams> defaults {};      // normalised
    float defaultMix = 0.5f;
    bool  averageMix = false;   // phaser / flanger: (dry + wet) / 2 at 50 %, like the classic boxes
    juce::String tooltip;
};

inline const std::array<FxTypeInfo, NumFxTypes>& fxTypes()
{
    using namespace fxmap;
    static const std::array<FxTypeInfo, NumFxTypes> types {{
        { "Empty", {}, 0, {}, {}, 0.5f, false, "Empty slot: pick an effect" },

        { "Reverb", { "Spring", "Plate", "Room", "Hall", "Vintage Hall" }, ReverbPlate,
          { "Decay", "Tone", "Pre-Delay", "Width", "Diffuse" },
          { expInv (2.0f, 0.2f, 12.0f), 0.6f, 0.25f, 1.0f, 0.8f }, 0.3f, false,
          "Diffuse sets the density of the input smearing (Room and Hall only). Spring: dispersive tank with drip. Plate: vintage plate, dense and bright. Room: short with early reflections. Hall: long, modulated tail. Vintage Hall: lush, blooming modulated hall" },

        { "Juno Chorus", { "I", "II", "I+II" }, ChorusI,
          { "Width", {}, {}, {} },
          { 1.0f, 0.0f, 0.0f, 0.0f }, 0.5f, false,
          "Juno-60 BBD chorus. I: 0.513 Hz, II: 0.863 Hz, both sweeping 1.66 - 5.35 ms with the right line inverted (stereo). "
          "I+II: fast 9.75 Hz shallow sweep (3.3 - 3.7 ms), mono, a Leslie-like vibrato. "
          "Width 100 % = the original stereo image, 0 % = mono. Mix 50 % = the original dry + wet balance" },

        { "Delay", { "Stereo", "Ping-Pong", "Tape" }, DelayStereo,
          { "Time", "Feedback", "Tone", "Sync", "Width" },
          { expInv (375.0f, 10.0f, 2000.0f), 0.35f, 0.5f, divisionValue (8), 0.0f }, 0.3f, false,
          "Sync overrides Time with a tempo division (Off = free time). Tape adds wow, flutter and saturation. "
          "Width offsets the right delay time against the left (Stereo and Tape modes)" },

        { "Phaser", { "4", "6", "8", "12" }, 1,
          { "Rate", "Depth", "Feedback", "Stereo" },
          { expInv (0.3f, 0.02f, 10.0f), 0.7f, 0.4f, 0.5f }, 0.5f, true,
          "Swept all-pass stages (mode = number of stages). Stereo offsets the right channel's sweep" },

        { "Flanger", { "Positive", "Negative" }, FlangerPositive,
          { "Rate", "Depth", "Feedback", "Delay" },
          { expInv (0.15f, 0.02f, 10.0f), 0.7f, 0.5f, 0.5f }, 0.5f, true,
          "Short swept delay with feedback (positive or negative polarity)" },

        { "Ring Mod", { "Sine", "Triangle", "Square" }, FxWaveSine,
          { "Freq", "Spread", "LFO Rate", "LFO Depth" },
          { expInv (440.0f, 20.0f, 5000.0f), 0.0f, expInv (0.5f, 0.05f, 20.0f), 0.0f }, 0.5f, false,
          "Multiplies the signal with a carrier. Spread detunes left / right, the LFO sweeps the carrier" },

        { "Tremolo", { "Sine", "Triangle", "Square" }, FxWaveSine,
          { "Rate", "Depth", "Stereo", "Sync" },
          { expInv (5.0f, 0.1f, 20.0f), 0.6f, 0.0f, 0.0f }, 1.0f, false,
          "Volume modulation. Stereo = phase offset of the right side (100 % = auto-pan). Sync overrides Rate" },

        { "Disperser", {}, 0,
          { "Intensity", "Feedback", "Poles", {} },
          { 0.93f, 0.0f, (65.0f - 2.0f) / 98.0f, 0.0f }, 1.0f, false,
          "Long cascade of first-order all-passes: the low end is delayed far more than the highs, so bass harmonics smear into a hard, metallic chirp. "
          "Intensity = how far down it reaches, Feedback = ringing resonance, Poles = number of stages" },
    }};
    return types;
}

inline const FxTypeInfo& fxInfo (int type) { return fxTypes()[(size_t) juce::jlimit (0, NumFxTypes - 1, type)]; }

inline juce::StringArray fxTypeNames()
{
    juce::StringArray names;
    for (const auto& t : fxTypes())
        names.add (t.name);
    return names;
}

/** Display text of generic parameter `index` (0..3) for an effect type. */
inline juce::String fxParamText (int type, int index, float v)
{
    using namespace fxmap;
    auto pct   = [] (float x) { return juce::String (juce::roundToInt (x * 100.0f)) + " %"; };
    auto hz    = [] (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, 2) + " kHz"
                                                    : juce::String (f, f < 1.0f ? 2 : (f < 10.0f ? 2 : (f < 100.0f ? 1 : 0))) + " Hz"; };
    auto ms    = [] (float t) { return t >= 1000.0f ? juce::String (t / 1000.0f, 2) + " s"
                                                    : juce::String (t, t < 10.0f ? 2 : (t < 100.0f ? 1 : 0)) + " ms"; };
    auto div   = [] (float x) { return juce::String (divisions[(size_t) divisionIndex (x)].name); };
    auto tilt  = [] (float x)
    {
        const int t = juce::roundToInt ((x * 2.0f - 1.0f) * 100.0f);
        return t == 0 ? juce::String ("Flat") : (t < 0 ? "Dark " : "Bright ") + juce::String (std::abs (t));
    };
    auto deg   = [] (float x) { return juce::String (juce::roundToInt (x * 180.0f)) + juce::String::fromUTF8 ("\xc2\xb0"); };

    switch (type)
    {
        case FxReverb:
            switch (index) { case 0: return juce::String (reverbDecaySec (v), 2) + " s"; case 1: return hz (reverbToneHz (v));
                             case 2: return ms (reverbPreMs (v)); default: return pct (v); }
        case FxChorus:
            return pct (v);
        case FxDelay:
            switch (index) { case 0: return ms (delayTimeMs (v)); case 1: return pct (v); case 2: return tilt (v); case 3: return div (v); default: return pct (v); }
        case FxPhaser:
            switch (index) { case 0: return hz (modRateHz (v)); case 3: return deg (v); default: return pct (v); }
        case FxFlanger:
            switch (index) { case 0: return hz (modRateHz (v)); case 3: return ms (flangerDelayMs (v)); default: return pct (v); }
        case FxRingMod:
            switch (index) { case 0: return hz (ringFreqHz (v));
                             case 1: return juce::String (juce::roundToInt (v * 1200.0f)) + " ct";
                             case 2: return hz (ringLfoHz (v)); default: return pct (v); }
        case FxTremolo:
            switch (index) { case 0: return hz (tremRateHz (v)); case 1: return pct (v); case 2: return pct (v); default: return div (v); }
        case FxDisperser:
            switch (index) { case 2: return juce::String (disperserPoles (v)); default: return pct (v); }
        default:
            return pct (v);
    }
}

/** Index of the "Sync" knob for a type (overrides knob 0), or -1. */
inline int fxSyncParam (int type) { return type == FxDelay || type == FxTremolo ? 3 : -1; }

} // namespace aptum
