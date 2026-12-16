#pragma once

#include <array>
#include <cstdint>
#include "SynthSettings.h"

namespace aptum
{

/** One stereo filter slot of a voice. All topologies are zero-delay-feedback (TPT):
    Juno LP  4 trapezoidal one-poles in a ladder with tanh-limited feedback (IR3109 style)
    Juno HP  the Juno-106 HPF's 1-pole high-pass, made continuous, plus a resonant bump
    LP/BP/HP 12  = one state-variable filter (SVF)
             18  = SVF + one-pole
             24  = two SVFs (Butterworth-spaced Q, resonance on the second)

    Cutoff and resonance knobs are smoothed; modulation and key tracking act on the cutoff at
    control rate (every controlInterval samples), which TPT handles without zipper noise. */
class FilterSlot
{
public:
    static constexpr int controlInterval = 16;

    /** Cutoff knob glide. Longer than paramSmoothingSeconds: host / UI updates arrive once per
        block, and a short glide turns a knob sweep into audible steps. Modulation bypasses it. */
    static constexpr double cutoffSmoothingSeconds = 0.03;

    void prepare (double sampleRate);
    void reset() noexcept;

    /** In place on l/r (r may be nullptr). Applies drive and volume. Cutoff modulation (octaves,
        unsmoothed so envelopes stay snappy) is interpolated from modOctStart to modOctEnd. */
    void process (const FilterSettings&, float* l, float* r, int numSamples,
                  float modOctStart, float modOctEnd, float midiNote) noexcept;

    /** Linear small-signal impulse response (mono, no modulation, key at C4) for drawing the curve. */
    static void impulseResponse (const FilterSettings&, double sampleRate, float* out, int numSamples);

private:
    struct Svf { double k = 1.414, a1 = 0, a2 = 0, a3 = 0; };
    struct Chan
    {
        std::array<double, 4> ladder {};
        double svf1a = 0, svf2a = 0, svf1b = 0, svf2b = 0, onePole = 0;
    };

    void updateCoefficients (int type, double cutoffHz, double res) noexcept;
    double tick (Chan&, double x, int type) noexcept;

    static void setSvf (Svf&, double g, double k) noexcept;
    static double svfTick (const Svf&, double x, double& ic1, double& ic2, double& bp, double& hp) noexcept;
    double onePoleLp (double x, double& z) const noexcept;

    double fs = 48000.0;
    double g = 0.0, G = 0.0;          // prewarped cutoff, one-pole gain g/(1+g)
    double ladderK = 0.0;             // Juno LP feedback
    double humpGain = 0.0;            // Juno HP resonance bump
    Svf svfA, svfB;

    std::array<Chan, 2> chans {};
    double smoothedLog2Hz = 0.0, smoothedRes = 0.0, smoothCoeff = 0.1, cutoffCoeff = 0.02;
    float  currentVolume = 1.0f, smoothedDrive = 0.0f, volumeCoeff = 0.01f;
    float  driveGain = 1.0f, makeup = 1.0f;   // from smoothedDrive, refreshed per control tick
    bool   primed = false;            // first block jumps straight to the target (no glide on note start)
    int    controlCountdown = 0;
    uint32_t noiseState = 0x1234567;
    double noiseAmount = 2.0e-6;      // seeds Juno LP self-oscillation (off for the drawn response)
};

} // namespace aptum
