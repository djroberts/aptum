#include "Filter.h"
#include <algorithm>
#include <cmath>

namespace aptum
{

namespace
{
    constexpr double pi = 3.14159265358979323846;

    // Damping k = 1/Q of the Butterworth sections at zero resonance
    constexpr double kButter2   = 1.41421356;   // 12 dB
    constexpr double kButter3   = 1.0;          // 18 dB: SVF part of a 3rd-order Butterworth
    constexpr double kButter4lo = 1.84775907;   // 24 dB: low-Q section
    constexpr double kButter4hi = 0.76536686;   // 24 dB: high-Q section (gets the resonance)
    constexpr double kMin       = 0.025;        // Q = 40 at full resonance

    double resonantK (double base, double res) { return base + (kMin - base) * res; }

    float driveSample (float x, float driveGain, float makeup) noexcept
    {
        return driveGain > 1.0001f ? std::tanh (x * driveGain) * makeup : x;
    }
}

void FilterSlot::prepare (double sampleRate)
{
    fs = sampleRate;
    // Knob glide (cutoff, resonance, drive) evaluated once per control tick; volume per sample
    smoothCoeff = 1.0 - std::exp (-(double) controlInterval / (paramSmoothingSeconds * fs));
    cutoffCoeff = 1.0 - std::exp (-(double) controlInterval / (cutoffSmoothingSeconds * fs));
    volumeCoeff = (float) (1.0 - std::exp (-1.0 / (paramSmoothingSeconds * fs)));
    reset();
}

void FilterSlot::reset() noexcept
{
    for (auto& c : chans) c = {};
    primed = false;
    controlCountdown = 0;
}

void FilterSlot::setSvf (Svf& s, double gc, double k) noexcept
{
    s.k  = k;
    s.a1 = 1.0 / (1.0 + gc * (gc + k));
    s.a2 = gc * s.a1;
    s.a3 = gc * s.a2;
}

double FilterSlot::svfTick (const Svf& s, double x, double& ic1, double& ic2, double& bp, double& hp) noexcept
{
    const double v3 = x - ic2;
    const double v1 = s.a1 * ic1 + s.a2 * v3;
    const double v2 = ic2 + s.a2 * ic1 + s.a3 * v3;
    ic1 = 2.0 * v1 - ic1;
    ic2 = 2.0 * v2 - ic2;
    bp = v1;
    hp = x - s.k * v1 - v2;
    return v2;   // lowpass
}

double FilterSlot::onePoleLp (double x, double& z) const noexcept
{
    const double v = (x - z) * G;
    const double lp = v + z;
    z = lp + v;
    return lp;
}

void FilterSlot::updateCoefficients (int type, double cutoffHz, double res) noexcept
{
    cutoffHz = std::clamp (cutoffHz, 10.0, 0.45 * fs);
    g = std::tan (pi * cutoffHz / fs);
    G = g / (1.0 + g);

    switch (type)
    {
        case FilterJunoLp:
            ladderK = 4.15 * res;   // > 4: self-oscillates, the tanh sets the amplitude
            break;
        case FilterJunoHp:
            setSvf (svfA, g, resonantK (1.0, res * 0.85));
            humpGain = 2.0 * res;
            break;
        case FilterLp12: case FilterBp12: case FilterHp12:
            setSvf (svfA, g, resonantK (kButter2, res));
            break;
        case FilterLp18: case FilterBp18: case FilterHp18:
            setSvf (svfA, g, resonantK (kButter3, res));
            break;
        case FilterLp24: case FilterHp24:
            setSvf (svfA, g, kButter4lo);
            setSvf (svfB, g, resonantK (kButter4hi, res));
            break;
        case FilterBp24:
            setSvf (svfA, g, kButter2);
            setSvf (svfB, g, resonantK (kButter2, res));
            break;
        default: break;
    }
}

double FilterSlot::tick (Chan& c, double x, int type) noexcept
{
    double bp = 0, hp = 0;

    switch (type)
    {
        case FilterJunoLp:
        {
            // Solve the zero-delay feedback loop linearly, then limit the ladder input (OTA tanh)
            auto& z = c.ladder;
            const double s = 1.0 / (1.0 + g);
            const double S = (((z[0] * G + z[1]) * G + z[2]) * G + z[3]) * s;   // G^3 b0 + G^2 b1 + G b2 + b3, b = z/(1+g)
            const double G4 = G * G * G * G;
            // tiny noise lets the resonance start oscillating on its own, like the real thing
            noiseState = noiseState * 1664525u + 1013904223u;
            const double noise = ((double) (noiseState >> 9) / 8388608.0 - 0.5) * noiseAmount;
            const double comp = 1.0 + 0.5 * ladderK;   // Juno-style passband loss compensation
            double u = (x * comp + noise - ladderK * S) / (1.0 + ladderK * G4);
            u = std::tanh (u);
            double y = u;
            for (auto& stage : z)
                y = onePoleLp (y, stage);
            return y;
        }
        case FilterJunoHp:
        {
            const double hp1 = x - onePoleLp (x, c.onePole);
            svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp);
            return hp1 + humpGain * svfA.k * bp;
        }
        case FilterLp12: return svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp);
        case FilterLp18: return onePoleLp (svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp), c.onePole);
        case FilterLp24: return svfTick (svfB, svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp), c.svf1b, c.svf2b, bp, hp);

        case FilterBp12:
            svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp);
            return svfA.k * bp;
        case FilterBp18:
            svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp);
            return onePoleLp (svfA.k * bp, c.onePole);
        case FilterBp24:
        {
            svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp);
            const double first = svfA.k * bp;
            svfTick (svfB, first, c.svf1b, c.svf2b, bp, hp);
            return svfB.k * bp;
        }

        case FilterHp12:
            svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp);
            return hp;
        case FilterHp18:
        {
            svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp);
            const double h = hp;
            return h - onePoleLp (h, c.onePole);
        }
        case FilterHp24:
        {
            svfTick (svfA, x, c.svf1a, c.svf2a, bp, hp);
            const double first = hp;
            svfTick (svfB, first, c.svf1b, c.svf2b, bp, hp);
            return hp;
        }
        default: return x;
    }
}

void FilterSlot::process (const FilterSettings& p, float* l, float* r, int numSamples,
                          float modOctStart, float modOctEnd, float midiNote) noexcept
{
    const int type = std::clamp (p.type, 0, NumFilterTypes - 1);
    const double targetLog2 = std::log2 (std::max (10.0f, p.cutoff));
    const double targetRes = std::clamp ((double) p.res, 0.0, 1.0);
    const double keyOct = (double) p.keyTrack * ((double) midiNote - 60.0) / 12.0;

    if (! primed)
    {
        smoothedLog2Hz = targetLog2;
        smoothedRes = targetRes;
        smoothedDrive = std::clamp (p.drive, 0.0f, 1.0f);
        currentVolume = p.volume;
        controlCountdown = 0;
        primed = true;
    }

    const float targetDrive = std::clamp (p.drive, 0.0f, 1.0f);

    for (int i = 0; i < numSamples; ++i)
    {
        if (--controlCountdown < 0)
        {
            controlCountdown = controlInterval - 1;
            smoothedLog2Hz += (targetLog2 - smoothedLog2Hz) * cutoffCoeff;
            smoothedRes    += (targetRes - smoothedRes) * smoothCoeff;
            smoothedDrive  += (targetDrive - smoothedDrive) * (float) smoothCoeff;
            driveGain = 1.0f + 9.0f * smoothedDrive;
            makeup = 1.0f / std::sqrt (driveGain);   // small signals gain sqrt(driveGain): up to +10 dB
            const double t = numSamples > 1 ? (double) i / (double) numSamples : 0.0;
            const double modOct = modOctStart + (modOctEnd - modOctStart) * t;
            updateCoefficients (type, std::exp2 (smoothedLog2Hz + modOct + keyOct), smoothedRes);
        }

        currentVolume += (p.volume - currentVolume) * volumeCoeff;
        l[i] = (float) tick (chans[0], driveSample (l[i], driveGain, makeup), type) * currentVolume;
        if (r != nullptr)
            r[i] = (float) tick (chans[1], driveSample (r[i], driveGain, makeup), type) * currentVolume;
    }
}

void FilterSlot::impulseResponse (const FilterSettings& p, double sampleRate, float* out, int numSamples)
{
    FilterSlot f;
    f.prepare (sampleRate);
    f.noiseAmount = 0.0;
    auto q = p;
    q.res = std::min (q.res, 0.97f);   // keep the drawn curve finite at self-oscillation
    constexpr float amp = 1.0e-4f;     // small signal: drive and ladder tanh stay linear
    std::fill (out, out + numSamples, 0.0f);
    out[0] = amp;
    f.process (q, out, nullptr, numSamples, 0.0f, 0.0f, 60);
    for (int i = 0; i < numSamples; ++i)
        out[i] /= amp;
}

} // namespace aptum
