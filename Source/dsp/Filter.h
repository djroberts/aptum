#pragma once

#include <array>
#include <cstdint>
#include "SynthSettings.h"
#include "Halfband.h"

namespace aptum
{

/** One stereo filter slot of a voice. All topologies are zero-delay-feedback (TPT):
    Juno LP  4 trapezoidal one-poles in a ladder with tanh-limited feedback (IR3109 style)
    Juno HP  the Juno-106 HPF's 1-pole high-pass, made continuous, plus a resonant bump
    LP/BP/HP 12  = one state-variable filter (SVF)
             18  = SVF + one-pole
             24  = two SVFs (Butterworth-spaced Q, resonance on the second)
    JP-4/JP-8    OTA ladder: 4 tanh-saturating trapezoidal stages + feedback from pole 4, solved
                 implicitly each sample (tanh(v) = v*T(v), T from the previous sample, then the
                 resulting linear loop is solved exactly - no unit delay anywhere).
                 JP-4 (BA662): hotter stages, less bass compensation, self-oscillates.
                 JP-8 (IR3109): cleaner, 12 dB taps pole 2, resonance just short of oscillation.
    SEM          2-pole state-variable with saturating OTA integrators, the same implicit tanh
                 linearisation and an exact loop solve; resonance only lowers the damping, so
                 the LP passband keeps its full bass and it never self-oscillates.
    JP-6         two resonant 2-pole SVF sections in series (LP+LP, LP+HP, HP+HP), OTA-limited inputs
    Moog         transistor ladder (Huovilainen model): input differential pair tanh(x - k y4) and a
                 tanh at every stage, all trapezoidal. Unlike the JP ladders the full nonlinear
                 system is solved each sample: the lagged-tanh linear solve gives the first guess,
                 then Newton-Raphson on all four stage voltages (the Jacobian is bidiagonal plus the
                 feedback corner, so each iteration is O(4)) until it converges. Exact ZDF, no
                 delayed nonlinearity: accurate self-oscillation pitch and stable under hard drive.
                 Partial bass compensation keeps some of the classic resonance thinning.
                 LP 12 taps pole 2; BP and HP are Xpander-style pole mixes of the same ladder.
    MS-20        Korg35 Sallen-Key 2-pole: LP = LP2(LP1(x) + HP3(fb)), HP = HP2(HP1(x) + LP3(fb)),
                 fb = clip(k*y) through the diode pair (same implicit tanh linearisation, exact loop
                 solve). Linear core s^2/(s^2+(2-k)s+1) style: k = 2 is the oscillation edge, the
                 passband never thins, and the clipper sets the scream's amplitude.
    Steiner      Steiner-Parker Synthacon 12 dB multimode. Two capacitors charged through a diode
                 bridge (tanh-limited integrators) around a summer with critically damped base
                 damping (d = 2, the soft Sallen-Key-like knee) and positive resonance feedback taken
                 from the band-pass node through a slightly mismatched diode pair: small-signal
                 damping 2 - k, so k = 2 is the oscillation edge and the diodes set the scream's
                 level and add the even-harmonic rasp. The 2x2 nonlinear system is Newton-solved
                 each sample (lagged-tanh linear predictor first): exact ZDF. LP keeps full bass.

    Nonlinear types (Juno LP, JP-*) and any slot with drive run at 2x through a polyphase IIR
    halfband, so the saturation doesn't alias; the linear types stay at the base rate. Once a
    voice's slot goes 2x it stays there until reset() so a drive sweep through 0 can't click.

    Cutoff and resonance knobs are smoothed; modulation and key tracking act on the cutoff at
    control rate (every controlInterval samples), which TPT handles without zipper noise. */
class FilterSlot
{
public:
    static constexpr int controlInterval = 16;
    static constexpr int maxDisperserPoles = 100;

    /** Cutoff knob glide. Longer than paramSmoothingSeconds: host / UI updates arrive once per
        block, and a short glide turns a knob sweep into audible steps. Modulation bypasses it. */
    static constexpr double cutoffSmoothingSeconds = 0.03;

    void prepare (double sampleRate);
    void reset() noexcept;

    /** In place on l/r (r may be nullptr). Applies drive and volume. Cutoff modulation (octaves,
        unsmoothed so envelopes stay snappy) is interpolated from modOctStart to modOctEnd. */
    void process (const FilterSettings&, float* l, float* r, int numSamples,
                  float modOctStart, float modOctEnd, float midiNote) noexcept;

    /** Volume and pan only (filter switched off): same smoothed gains as process(), no filtering. */
    void applyGain (const FilterSettings&, float* l, float* r, int numSamples) noexcept;

    /** A/B switch for tests: false keeps every type at the base rate. */
    void setOversamplingAllowed (bool allowed) noexcept { oversamplingAllowed = allowed; }

    /** Linear small-signal impulse response (mono, no modulation, key at C4) for drawing the curve. */
    static void impulseResponse (const FilterSettings&, double sampleRate, float* out, int numSamples);

private:
    struct Svf { double k = 1.414, a1 = 0, a2 = 0, a3 = 0; };
    struct Chan
    {
        std::array<double, 4> ladder {};
        std::array<double, 5> otaEst {};   // OTA ladder: last input + stage outputs, for the tanh linearisation
        double svf1a = 0, svf2a = 0, svf1b = 0, svf2b = 0, onePole = 0;
        std::array<double, maxDisperserPoles> dispX {}, dispY {};   // Disperser all-pass states
        double dispLast = 0;
        std::array<float, 16384> delay {};   // comb delay line
        int    wpos = 0;
        double lpState = 0, shPhase = 0, shHold = 0;
    };

    void updateCoefficients (int type, double cutoffHz, double res) noexcept;
    double tick (Chan&, double x, int type) noexcept;

    static void setSvf (Svf&, double g, double k) noexcept;
    static double svfTick (const Svf&, double x, double& ic1, double& ic2, double& bp, double& hp) noexcept;
    double onePoleLp (double x, double& z) const noexcept;
    double otaLadderTick (Chan&, double x, bool tapPole2) noexcept;
    double semTick (Chan&, double x, int type) noexcept;
    double moogTick (Chan&, double x, int type) noexcept;
    static bool isMoog (int type) noexcept { return type >= FilterMoogLp24 && type <= FilterMoogHp; }
    double ms20Tick (Chan&, double x, bool highpass) noexcept;
    double steinerTick (Chan&, double x, int type) noexcept;
    static bool isSteiner (int type) noexcept { return type >= FilterSteinerLp && type <= FilterSteinerHp; }
    double oversampledTick (int channel, float x, int type) noexcept;   // drive + tick at 2x
    double disperserTick (Chan&, double x) noexcept;
    double combTick (Chan&, double x, int type) noexcept;
    double miscTick (Chan&, double x, int type) noexcept;
    double nextNoise() noexcept;

    /** Feedback gain at full resonance for the ladder types (0 for the others). */
    static double ladderMaxK (int type) noexcept;

    /** Types that saturate inside the loop (and so need oversampling even without drive). */
    static bool isNonlinear (int type) noexcept;

    double fs = 48000.0;
    double rate = 48000.0;            // rate the filter core runs at: fs, or 2 fs when oversampling
    bool   oversampling = false;
    bool   oversamplingAllowed = true;
    std::array<Halfband2x, 2> halfbands {};
    double g = 0.0, G = 0.0;          // prewarped cutoff, one-pole gain g/(1+g)
    double ladderK = 0.0;             // Juno LP / JP ladder feedback
    double ladderComp = 1.0;          // JP ladder input gain (passband loss compensation)
    double ladderInvSat = 1.0;        // JP ladder: 1 / OTA stage clip level
    double jp6InvSat = 1.0;           // JP-6: 1 / section input clip level
    double semK = 1.6;                // SEM damping (2 / Q)
    double moogK = 0.0;               // Moog ladder feedback (4 = linear self-oscillation)
    double moogComp = 1.0;            // Moog ladder input gain (partial bass compensation)
    double ms20K = 0.0;               // MS-20 feedback gain (2 = oscillation edge)
    double steinerK = 0.0;            // Steiner-Parker feedback gain (2 = oscillation edge)
    int    dispPoles = 48;
    double combDelay = 100.0, combFb = 0.0, shInc = 1.0;   // comb delay (samples), feedback; sample-hold increment
    Svf svfC, svfD;
    double dispA = 0.0, dispFb = 0.0;   // Disperser all-pass coefficient and feedback
    double humpGain = 0.0;            // Juno HP resonance bump
    Svf svfA, svfB;

    std::array<Chan, 2> chans {};
    double smoothedLog2Hz = 0.0, smoothedRes = 0.0, smoothCoeff = 0.1, cutoffCoeff = 0.02;
    float  currentPan = 0.0f, currentVolume = 1.0f, smoothedDrive = 0.0f, volumeCoeff = 0.01f;
    float  driveGain = 1.0f, makeup = 1.0f;   // from smoothedDrive, refreshed per control tick
    bool   primed = false;            // first block jumps straight to the target (no glide on note start)
    int    controlCountdown = 0;
    uint32_t noiseState = 0x1234567;
    double noiseAmount = 2.0e-6;      // seeds Juno LP self-oscillation (off for the drawn response)
};

} // namespace aptum
