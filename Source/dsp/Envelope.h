#pragma once

#include <cmath>
#include "SynthSettings.h"

namespace aptum
{

/** Curve shaping shared by the DSP and the display.
    t: progress through a stage 0..1. curve: -1..1, 0 = straight.
    Positive curves move fast at the start of a stage and slow down towards its end
    (snappy attack, analog-style decay / release); negative curves do the opposite. */
inline float envCurve (float t, float curve) noexcept
{
    constexpr float maxSteepness = 7.0f;
    const float k = curve * maxSteepness;
    if (std::abs (k) < 1.0e-3f)
        return t;
    return (1.0f - std::exp (-k * t)) / (1.0f - std::exp (-k));
}

/** ADSR with a curve per timed stage. Release starts from the current level. */
class Envelope
{
public:
    enum Stage { Idle = 0, Attack, Decay, Sustain, Release };

    void setSampleRate (double sr) noexcept { sampleRate = sr; }

    void setParameters (const EnvSettings& s) noexcept
    {
        params = s;
        auto inc = [this] (float seconds) { return seconds * sampleRate > 1.0 ? (float) (1.0 / (seconds * sampleRate)) : 1.0f; };
        attackInc  = inc (s.attack);
        decayInc   = inc (s.decay);
        releaseInc = inc (s.release);
    }

    void reset() noexcept { stage = Idle; level = 0.0f; t = 0.0f; }

    void noteOn() noexcept
    {
        attackFrom = level;
        stage = Attack;
        t = 0.0f;
    }

    void noteOff() noexcept
    {
        if (stage == Idle)
            return;
        releaseFrom = level;
        stage = Release;
        t = 0.0f;
    }

    bool isActive() const noexcept { return stage != Idle; }
    Stage getStage() const noexcept { return stage; }
    float getLevel() const noexcept { return level; }
    float getStageProgress() const noexcept { return t; }

    float getNextSample() noexcept
    {
        switch (stage)
        {
            case Attack:
                t += attackInc;
                if (t >= 1.0f) { level = 1.0f; stage = Decay; t = 0.0f; break; }
                level = attackFrom + (1.0f - attackFrom) * envCurve (t, params.attackCurve);
                break;

            case Decay:
                t += decayInc;
                if (t >= 1.0f) { level = params.sustain; stage = Sustain; t = 0.0f; break; }
                level = 1.0f - (1.0f - params.sustain) * envCurve (t, params.decayCurve);
                break;

            case Sustain:
                level = params.sustain;
                break;

            case Release:
                t += releaseInc;
                if (t >= 1.0f) { reset(); break; }
                level = releaseFrom * (1.0f - envCurve (t, params.releaseCurve));
                break;

            case Idle:
            default:
                break;
        }
        return level;
    }

private:
    EnvSettings params;
    double sampleRate = 44100.0;
    float attackInc = 1.0f, decayInc = 1.0f, releaseInc = 1.0f;
    Stage stage = Idle;
    float level = 0.0f, t = 0.0f;
    float attackFrom = 0.0f, releaseFrom = 0.0f;
};

} // namespace aptum
