#pragma once

#include <juce_core/juce_core.h>
#include "AnalogModels.h"
#include "WavetableBank.h"
#include <memory>
#include <vector>

namespace aptum
{

/**
    Frequency-banded, band-limited wavetables for every analog model.

    For each model and shape there is one table per half-octave band (16 Hz .. 32 kHz).
    A band's table is *drawn at that band's frequency* (so reset time, slew, curvature
    and AC-coupling droop are correct for that pitch), then band-limited so its top
    harmonic stays below Nyquist up to the next band. Oscillators crossfade between the
    two neighbouring bands, which also gives smooth timbre on pitch sweeps.

    Pipeline per table: draw 16384-point cycle (time-domain effects + saturation)
    -> FFT -> apply coupling high-pass / buffer low-pass per harmonic -> truncate
    -> inverse FFT to a 4096-point table.

    Shapes:
      Saw       modelled ramp core (curvature, flyback, reset spike)
      PulseSaw  linear ramp through the model's filters; pulse = PulseSaw(p) - PulseSaw(p + w)
                (filters are linear, so this equals the filtered ideal pulse - PWM stays continuous)
      Tri, Sine modelled triangle / sine shaper

    Banks depend on sample rate only; they're shared between plugin instances.
*/
class AnalogBank
{
public:
    enum class Shape : int { Saw = 0, PulseSaw, Tri, Sine, Count };

    static constexpr int size     = WavetableBank::size;   // 4096
    static constexpr int numBands = 23;                    // 16 Hz * 2^(b/2), b = 0..22
    static constexpr double baseHz = 16.0;

    struct Band
    {
        int   index = 0;
        float frac  = 0.0f;   // crossfade towards index + 1
    };

    /** Returns the (cached) bank for a sample rate. Builds it on first use - call off the audio thread. */
    static std::shared_ptr<const AnalogBank> forSampleRate (double sampleRate);

    static Band bandFor (double hz) noexcept
    {
        const double x = 2.0 * std::log2 (juce::jmax (hz, 1.0) / baseHz);
        if (x <= 0.0)
            return { 0, 0.0f };
        const int b = (int) x;
        if (b >= numBands - 1)
            return { numBands - 1, 0.0f };
        return { b, (float) (x - b) };
    }

    const float* get (int model, Shape shape, int band) const noexcept
    {
        return tables.data() + index (model, shape, band) * (size_t) (size + 1);
    }

    /** Two neighbouring band tables + crossfade, resolved once per block. */
    struct Pair
    {
        const float* a = nullptr;
        const float* b = nullptr;
        float frac = 0.0f;

        float read (double phase) const noexcept
        {
            const float x = WavetableBank::read (a, phase);
            return x + frac * (WavetableBank::read (b, phase) - x);
        }
    };

    Pair pair (int model, Shape shape, Band band) const noexcept
    {
        model = juce::jlimit (0, NumModels - 1, model);
        return { get (model, shape, band.index),
                 get (model, shape, juce::jmin (band.index + 1, numBands - 1)),
                 band.frac };
    }

    float read (int model, Shape shape, double hz, double phase) const noexcept
    {
        return pair (model, shape, bandFor (hz)).read (phase);
    }

    double getSampleRate() const noexcept { return sampleRate; }

    explicit AnalogBank (double sampleRate);

private:
    static size_t index (int model, Shape shape, int band) noexcept
    {
        return ((size_t) model * (size_t) Shape::Count + (size_t) shape) * (size_t) numBands + (size_t) band;
    }

    double sampleRate;
    std::vector<float> tables;
};

} // namespace aptum
