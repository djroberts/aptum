#include "Lfo.h"
#include <algorithm>
#include <cmath>

namespace aptum
{

double lfoBeatsPerCycle (int division) noexcept
{
    return lfoDivisions[(size_t) std::clamp (division, 0, (int) lfoDivisions.size() - 1)].beats;
}

double lfoRateHz (const LfoSettings& s, double bpm) noexcept
{
    if (s.sync)
        return (std::max (1.0, bpm) / 60.0) / lfoBeatsPerCycle (s.division);
    return std::max (0.0, (double) s.rateHz);
}

float lfoShapeValue (int shape, double p, float rndA, float rndB) noexcept
{
    constexpr double twoPi = 6.283185307179586;
    switch (shape)
    {
        case LfoSine:     return (float) std::sin (twoPi * p);
        case LfoTriangle: return (float) (p < 0.25 ? 4.0 * p : p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0);
        case LfoSawUp:    return (float) (2.0 * p - 1.0);
        case LfoSawDown:  return (float) (1.0 - 2.0 * p);
        case LfoSquare:   return p < 0.5 ? 1.0f : -1.0f;
        case LfoSampleHold: return rndB;
        case LfoSmoothRandom:
        {
            const float t = (float) (0.5 - 0.5 * std::cos (3.141592653589793 * p));
            return rndA + (rndB - rndA) * t;
        }
        default: return 0.0f;
    }
}

void Lfo::prepare (double sampleRate, uint32_t seed)
{
    fs = sampleRate;
    rng = seed != 0 ? seed : 1;
    nextRandom();
    nextRandom();
    smoothedValid = false;
}

void Lfo::nextRandom() noexcept
{
    rng = rng * 1664525u + 1013904223u;
    rndA = rndB;
    rndB = (float) (rng >> 8) / 8388608.0f - 1.0f;
}

void Lfo::trigger (double startPhase) noexcept
{
    phase = startPhase - std::floor (startPhase);
    elapsed = 0.0;
    done = false;
    nextRandom();
    smoothedValid = false;
}

void Lfo::setPhase (double newPhase) noexcept
{
    newPhase -= std::floor (newPhase);
    if (newPhase < phase - 0.5)   // wrapped
        nextRandom();
    phase = newPhase;
}

float Lfo::process (const LfoSettings& s, double rateHz, int numSamples) noexcept
{
    // A finished one-shot holds the last point of its cycle (phase is parked just below 1)
    double p = phase + s.phase;
    p -= std::floor (p);
    const float raw = lfoShapeValue (s.shape, p, rndA, rndB);

    // Output slew: up to a quarter cycle at smooth = 1
    if (! smoothedValid || s.smooth <= 0.0f || rateHz <= 0.0)
    {
        smoothed = raw;
        smoothedValid = true;
    }
    else
    {
        const double tau = (double) s.smooth * 0.25 / rateHz;
        smoothed += (raw - smoothed) * (float) (1.0 - std::exp (-(double) numSamples / (tau * fs)));
    }

    // Delay then linear fade-in
    float gain = 1.0f;
    if (elapsed < s.delay)
        gain = 0.0f;
    else if (s.fade > 0.0f)
        gain = (float) std::min (1.0, (elapsed - s.delay) / s.fade);

    lastValue = smoothed * gain;

    // Advance
    const double dt = numSamples / fs;
    elapsed = std::min (elapsed + dt, 1.0e9);
    if (! done)
    {
        phase += rateHz * dt;
        while (phase >= 1.0)
        {
            if (s.trigger == LfoOneShot)
            {
                done = true;
                phase = 1.0 - 1.0e-9;
                break;
            }
            phase -= 1.0;
            nextRandom();
        }
    }
    return lastValue;
}

} // namespace aptum
