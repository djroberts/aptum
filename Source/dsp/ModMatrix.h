#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include "SynthSettings.h"

namespace aptum
{

/** What a destination writes in the (per-voice) settings copy. */
enum class DestField
{
    OscPitch, OscFine, OscLevel, OscWaveLevel, OscWavePhase, OscPulseWidth, OscDetune, OscSpread, OscPan, OscDrift,
    SubLevel, SubWidth, SubPhase, SubPan,
    FilterCutoff, FilterRes, FilterDrive, FilterKey, FilterVolume,
    GlobalPitch, VoiceLevel,
    NoiseLevel, NoiseTone, NoisePan, NoiseKey, NoiseRate,
    EnvAttack, EnvDecay, EnvSustain, EnvRelease, EnvAttackCurve, EnvDecayCurve, EnvReleaseCurve, EnvVolume,
    LfoRate, LfoPhase, LfoDelay, LfoFade, LfoSmooth, LfoVolume,
    OscXMod, OscSweep, FilterPan
};

/** A modulation destination. Real ones mirror a parameter (modulation moves the knob
    within its own range); virtual ones (pitch, voice level) have no knob of their own. */
struct ModDest
{
    juce::String paramID;              // empty for virtual destinations
    juce::StringArray aliases;         // other knobs that drop onto this destination
    juce::String group, name;          // "Osc 1", "Saw Level"
    DestField field;
    int index = 0;                     // osc / sub / filter number
    int wave = 0;                      // waveform for OscWaveLevel / OscWavePhase
    float virtualMin = 0.0f, virtualMax = 1.0f;   // plain range of virtual destinations
    bool  overshoot = false;           // virtual: modulation may run up to one full range past the centre
                                       // either way (100 % amount = the whole range span, not clamped at its ends)
    int env = -1;                      // envelope this knob belongs to, -1 = none
    int lfo = -1;                      // LFO this knob belongs to, -1 = none

    bool isVirtual() const noexcept { return paramID.isEmpty(); }
    juce::String fullName() const { return group + " " + name; }
};

/** Stable, append-only list (indices are saved in state). */
const std::vector<ModDest>& modDestinations();

/** Destination for a knob's parameter ID (including aliases), or -1. */
int findModDest (const juce::String& paramID);

juce::StringArray modSourceNames();
bool modSourceIsBipolar (int source) noexcept;   // natural polarity of the source signal

/** True when a source routes to a knob of its own envelope / LFO (ignored: no self-modulation). */
bool isSelfModulation (int source, const ModDest&) noexcept;

/** Extra per-voice results that aren't plain settings fields. */
struct VoiceModExtras
{
    std::array<float, numOscs> pitchSemis {};      // Osc Pitch + Osc Pitch Sweep (summed)
    float globalPitch = 0.0f;
    float voiceLevel = 1.0f;
    std::array<float, numFilters> cutoffOct {};   // octaves on top of the (smoothed) knob cutoff
};

/** Writes a destination's modulated plain value into the voice's settings copy.
    base = the unmodulated plain value (knob position). */
void applyModDest (const ModDest&, float plainValue, float basePlain, SynthSettings&, VoiceModExtras&) noexcept;

/** Shared between processor (owner), voices (audio thread) and editor (display). */
struct ModContext
{
    explicit ModContext (size_t numDests)
        : ranges (numDests), baseNorm (numDests, 0.5f), basePlain (numDests, 0.0f), liveOffset (new std::atomic<float>[numDests])
    {
        for (size_t i = 0; i < numDests; ++i)
            liveOffset[i] = 0.0f;
        for (auto& a : uiLfoPhase) a = -1.0f;
        for (auto& a : uiLfoValue) a = 0.0f;
        for (auto& lfo : uiVoiceLfoPhase)
            for (auto& a : lfo) a = -1.0f;
        for (auto& env : uiVoiceEnvPos)
            for (auto& a : env) a = -1.0f;
        for (auto& a : uiVoiceSerial) a = 0u;
    }

    /** UI thread: which voices are among the `count` most recently started of those with
        pos >= 0 (displays only draw the last few notes, more just becomes clutter). */
    std::array<bool, 16> newestVoices (const std::array<float, 16>& pos, int count) const
    {
        std::array<bool, maxUiVoices> keep {};
        std::array<uint32_t, maxUiVoices> serials {};
        for (size_t v = 0; v < serials.size(); ++v)
            serials[v] = uiVoiceSerial[v].load (std::memory_order_relaxed);

        for (int n = 0; n < count; ++n)
        {
            int best = -1;
            for (size_t v = 0; v < pos.size(); ++v)
                if (pos[v] >= 0.0f && ! keep[v]
                    && (best < 0 || (int32_t) (serials[v] - serials[(size_t) best]) > 0))   // wrap-safe newer
                    best = (int) v;
            if (best < 0)
                break;
            keep[(size_t) best] = true;
        }
        return keep;
    }

    std::vector<juce::NormalisableRange<float>> ranges;   // per destination
    std::vector<float> baseNorm;                           // knob positions (0..1), refreshed per block
    std::vector<float> basePlain;                          // the same in plain units

    // Display: modulation of the most recently started voice, LFO phases (-1 = idle)
    std::unique_ptr<std::atomic<float>[]> liveOffset;
    std::array<std::atomic<float>, numLfos> uiLfoPhase, uiLfoValue;

    // Display: every voice's poly LFO phase, indexed by voice (-1 = voice idle or LFO is mono)
    static constexpr int maxUiVoices = 16;
    std::array<std::array<std::atomic<float>, maxUiVoices>, numLfos> uiVoiceLfoPhase;

    // Display: every voice's envelope position. pos = stage + progress (0..1 attack, 1..2 decay,
    // 2 = sustain, 3..4 release; -1 = voice idle / envelope done)
    std::array<std::array<std::atomic<float>, maxUiVoices>, numEnvs> uiVoiceEnvPos;

    // Display: every voice's note-on serial (higher = more recently started)
    std::array<std::atomic<uint32_t>, maxUiVoices> uiVoiceSerial;
    static_assert (maxUiVoices == 16, "newestVoices() is declared with 16 voices");
    static constexpr int maxDrawnVoices = 3;   // LFO / envelope displays: dots for the last 3 notes

    uint32_t noteSerial = 0;     // audio thread only: increments per note-on
};

} // namespace aptum
