#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "SynthSettings.h"
#include "AnalogBank.h"
#include "MinBlep.h"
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

    Oscillator link (Osc 3 -> Osc 2, see renderLinked)
    --------------------------------------------------
    The master writes its base clock's wrap times (sub-sample exact) and its waveform into a
    LinkBuffer; the slave reads them in the same chunk. Sync resets every slave unison voice
    (and its base clock) at the master's wrap, with a minBLEP correction of the measured step
    height, so it works for any model / wave mix. Cross mod scales every slave voice's
    frequency by 2^(depth * xmodOctaves * m) (exponential, like the Jupiter-8); the slave's
    tables then follow its instantaneous frequency per sample. Both run at 2x the sample rate;
    the caller decimates.
*/
class Osc1
{
public:
    static constexpr int maxUnison = 7;

    /** Cross mod, Jupiter-8 style: the master's waveform drives the slave's exponential (V/oct)
        input. In "10 V" units saw and pulse are unipolar (0..1: pitch only goes up), sine and
        tri bipolar (+-0.5). Depth 1 = xmodOctaves per unit (JP-8 calibration: +10 V square ->
        +3 octaves at half depth). */
    static constexpr double xmodOctaves = 6.0;

    /** Master -> slave data for one chunk (rendered at the oversampled rate). */
    struct LinkBuffer
    {
        static constexpr int maxSamples = 256;   // one mod block (32) at 8x
        std::array<float, maxSamples> mod {};      // master waveform (pre level / envelope), "10 V" units (see xmodOctaves)
        std::array<float, maxSamples> wrapAt {};   // -1 = no master wrap in [n, n+1), else t in (0, 1]
    };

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

    /** Linked render (no subs, no envelope) at `oversample` x the prepared rate: numSamples are
        oversampled samples (<= LinkBuffer::maxSamples). Master: pass linkOut (its clock keeps
        running even when silent). Slave: pass linkIn + sync / xmod depth. */
    void renderLinked (const Osc1Settings& osc, double noteHz, int oversample, float* left, float* right, int numSamples,
                       LinkBuffer* linkOut, const LinkBuffer* linkIn, bool sync, float xmod) noexcept;

    /** Exposed for tests: current base accumulator phase and wrap counter (0..7). */
    double getBasePhase() const noexcept { return basePhase; }
    int getBaseCycle() const noexcept    { return baseCycle; }

private:
    void renderImpl (const Osc1Settings& osc, const std::array<SubSettings, numSubs>& subs,
                     double noteHz, int oversample, float* left, float* right, int numSamples,
                     const float* oscEnv, std::array<const float*, numSubs> subEnv,
                     std::array<float*, numSubs> subLeft, std::array<float*, numSubs> subRight,
                     LinkBuffer* linkOut, const LinkBuffer* linkIn, bool sync, float xmod) noexcept;

    double sampleRate = 44100.0;
    double smootherRate = 0.0;   // rate the smoothers are currently timed for
    void setSmootherRate (double rate) noexcept;

    // Sync corrections (minBLEP + landing fixes) for the coming samples, per unison voice (ring, shared position)
    static constexpr int blepRingSize = 32;
    std::array<std::array<float, blepRingSize>, maxUnison> blepRing {};
    int blepPos = 0;
    juce::SmoothedValue<float> xmodDepth;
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
