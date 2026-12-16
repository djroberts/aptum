#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "SynthSettings.h"
#include "AnalogBank.h"
#include <array>

namespace aptum
{

/**
    Per-voice oscillator + two sub oscillators. The synth runs three of these (Osc 1..3);
    only Osc 1 is given active subs, Osc 2/3 get an all-off sub array.

    Phase model
    -----------
    A single *base accumulator* (undetuned note pitch, starts at 0) is the master clock:
      - the centre unison voice (unison off, or odd voice counts) reads it directly,
      - the subs derive their phase from it plus a wrap counter, so they can never drift:
            sub -n oct: (cycle % 2^n + base) / 2^n      (n = 0..3; n = 0 is the base itself)
        A sub's phase offset is then applied in the sub's own cycle (0.5 on sub -1 = half a
        sub cycle = one full Osc 1 cycle).
    Detuned unison voices run their own accumulators (they drift by design).

    All four Osc 1 waveforms can sound at once; each has its own phase offset.
    Output is stereo (unison voices are panned across the spread around the osc pan; each sub has its own pan).

    Waveforms come from AnalogBank: per analog model, per half-octave band, crossfaded
    between the two bands around each voice's frequency. Osc 1 and each sub have their own model.
*/
class Osc1
{
public:
    static constexpr int maxUnison = 7;

    Osc1();

    void prepare (double sampleRate, const AnalogBank* bank);

    /** Call on note start: snaps smoothers, resets the base clock, randomises unison phases. */
    void noteOn (const Osc1Settings& osc, const std::array<SubSettings, numSubs>& subs);

    /** Adds the oscillator output into left/right.
        oscEnv / subEnv: optional per-sample gain (the amp envelope chosen for the osc / each sub);
        nullptr = unity. subLeft/subRight: optional per-sub destinations (nullptr = left/right). */
    void render (const Osc1Settings& osc, const std::array<SubSettings, numSubs>& subs,
                 double noteHz, float* left, float* right, int numSamples,
                 const float* oscEnv = nullptr, std::array<const float*, numSubs> subEnv = {},
                 std::array<float*, numSubs> subLeft = {}, std::array<float*, numSubs> subRight = {}) noexcept;

    /** Exposed for tests: current base accumulator phase and wrap counter (0..7). */
    double getBasePhase() const noexcept { return basePhase; }
    int getBaseCycle() const noexcept    { return baseCycle; }

private:
    double sampleRate = 44100.0;
    const AnalogBank* bank = nullptr;

    // Fixed per-unison-voice pitch tolerance (-1..1), scaled by drift. Centre voice has none (locked to subs).
    std::array<float, maxUnison> unisonTolerance {};

    double basePhase = 0.0;   // master clock, [0, 1)
    int    baseCycle = 0;     // counts base wraps mod 8 (for sub phase derivation)
    std::array<double, maxUnison> phases {};

    std::array<juce::SmoothedValue<float>, NumWaves> levels;
    std::array<juce::SmoothedValue<float>, NumWaves> phaseOffsets;
    juce::SmoothedValue<float> pulseWidth;

    std::array<juce::SmoothedValue<float>, numSubs> subLevels, subPhases, subWidths, subPans;
    juce::SmoothedValue<float> pan, spread;   // unison stack placement (gains interpolated per sample)

    juce::Random random;
};

} // namespace aptum
