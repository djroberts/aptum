#pragma once

#include <cstddef>
#include <vector>

namespace aptum
{

/**
    Minimum-phase band-limited step (minBLEP) residual, for hard sync.

    Prototype: windowed sinc (Blackman-Harris, +-8 zero crossings, cutoff at Nyquist), made
    minimum phase via the real cepstrum, integrated to a step. Being causal, a correction only
    touches samples after the discontinuity: no lookahead, no added latency.

    Used at the link oversampling rate (8x), where it only has to kill energy that would fold back below the
    decimator's stop band: the window's transition (~0.25..0.75 of the render rate) fits that.

    residual(x) = band-limited step - ideal unit step, at x samples after the step.
    A step of height h at fractional time t into [n, n+1) is corrected by adding
    h * residual((1 - t) + j) to sample n + 1 + j, for j = 0 .. length - 1.
*/
class MinBlep
{
public:
    static constexpr int length = 16;   // samples of correction after a step
    static constexpr int phases = 64;   // table points per sample

    /** Built on first use (off the audio thread: Osc1::prepare touches it). */
    static const MinBlep& instance();

    float residual (double x) const noexcept
    {
        if (x >= (double) length)
            return 0.0f;
        const double pos = (x < 0.0 ? 0.0 : x) * phases;
        const int i = (int) pos;
        const float frac = (float) (pos - i);
        return table[(std::size_t) i] + frac * (table[(std::size_t) i + 1] - table[(std::size_t) i]);
    }

private:
    MinBlep();
    std::vector<float> table;   // length * phases + 1 points, last = 0
};

} // namespace aptum
