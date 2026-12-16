#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>
#include <vector>

namespace aptum
{

/**
    Band-limited mip-mapped wavetables, generated once via inverse FFT.

    Every shape has `numLevels` tables. Level k contains (maxHarmonics >> k)
    harmonics, so level 0 is the brightest (1024 harmonics) and the last level
    is a pure sine. Tables are sample-rate independent: the level is picked from
    the phase increment so that no harmonic ever exceeds Nyquist.

    Pulse is not stored: it is derived as saw(p) - saw(p + width), which is
    band-limited for free and supports continuous pulse-width modulation.
*/
class WavetableBank
{
public:
    static constexpr int order        = 12;
    static constexpr int size         = 1 << order;   // 4096 samples per cycle
    static constexpr int maxHarmonics = 1024;
    static constexpr int numLevels    = 11;           // 1024, 512, ... , 1 harmonics

    enum class Shape : int { Saw = 0, Tri, Sine, Count };

    static const WavetableBank& instance();

    const float* get (Shape s, int level) const noexcept
    {
        return tables[(size_t) s][(size_t) level].data();
    }

    /** Picks the brightest table whose top harmonic stays below Nyquist.
        @param increment  phase increment in cycles per sample (freq / sampleRate) */
    static int levelFor (double increment) noexcept
    {
        const double needed = 2.0 * maxHarmonics * increment;
        if (needed <= 1.0)
            return 0;
        return juce::jlimit (0, numLevels - 1, (int) std::ceil (std::log2 (needed)));
    }

    /** Linear interpolated read. phase must be in [0, 1). */
    static float read (const float* table, double phase) noexcept
    {
        const double pos  = phase * size;
        const int    i    = (int) pos;
        const float  frac = (float) (pos - i);
        return table[i] + frac * (table[i + 1] - table[i]);
    }

private:
    WavetableBank();

    using Table = std::vector<float>;   // size + 1 (guard sample)
    std::array<std::array<Table, numLevels>, (size_t) Shape::Count> tables;
};

} // namespace aptum
