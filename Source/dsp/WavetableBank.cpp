#include "WavetableBank.h"

#include <juce_dsp/juce_dsp.h>

namespace aptum
{

const WavetableBank& WavetableBank::instance()
{
    static const WavetableBank bank;   // thread-safe static init, built once per process
    return bank;
}

WavetableBank::WavetableBank()
{
    juce::dsp::FFT fft (order);
    std::vector<float> buffer ((size_t) size * 2);

    // Writes sine-phase harmonic amplitudes into the spectrum and inverse transforms.
    auto synthesise = [&] (auto&& amplitudeOf, int numHarmonics, Table& out)
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);

        for (int n = 1; n <= numHarmonics; ++n)
            buffer[(size_t) (2 * n + 1)] = amplitudeOf (n);   // imaginary part -> sine component

        fft.performRealOnlyInverseTransform (buffer.data());

        out.assign (buffer.begin(), buffer.begin() + size);
        out.push_back (out.front());   // guard sample for interpolation
    };

    // Calibrate the FFT engine's scale and sign: a unit sine must read +1 at a quarter cycle.
    Table reference;
    synthesise ([] (int) { return 1.0f; }, 1, reference);
    const float scale = 1.0f / reference[(size_t) size / 4];

    auto build = [&] (Shape shape, auto&& amplitudeOf)
    {
        for (int level = 0; level < numLevels; ++level)
        {
            auto& table = tables[(size_t) shape][(size_t) level];
            synthesise (amplitudeOf, maxHarmonics >> level, table);

            for (auto& s : table)
                s *= scale;
        }
    };

    constexpr float pi = juce::MathConstants<float>::pi;

    // Rising ramp -1 -> +1 with the reset at phase 0: sum -(2/pi) sin(n x) / n
    build (Shape::Saw, [] (int n) { return -2.0f / (pi * (float) n); });

    // Triangle, peak +1 at quarter cycle: odd harmonics, alternating, 1/n^2
    build (Shape::Tri, [] (int n)
    {
        if ((n & 1) == 0)
            return 0.0f;
        const float sign = ((n - 1) / 2) % 2 == 0 ? 1.0f : -1.0f;
        return sign * 8.0f / (pi * pi * (float) (n * n));
    });

    build (Shape::Sine, [] (int n) { return n == 1 ? 1.0f : 0.0f; });
}

} // namespace aptum
