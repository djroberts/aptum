#pragma once

#include <cmath>
#include <cstdint>
#include "SynthSettings.h"

namespace aptum
{

/** Per-voice noise source: white, pink (Paul Kellet) or arcade (C64 SID 23-bit LFSR),
    with key-tracked rate, followed by a one-pole tone control (dark = lowpass, bright = highpass, 0 = flat)
    and equal-power pan. Adds into the voice's stereo buffer, scaled by an amp envelope. */
class NoiseGen
{
public:
    void prepare (double sr, uint32_t seed) noexcept
    {
        sampleRate = sr;
        rng = seed != 0 ? seed : 0x1234567u;
        reset();
    }

    void reset() noexcept
    {
        b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0f;
        lfsr = 0x7FFFF8u;
        clockPhase = 0.0;
        ratePhase = 0.0;
        prevPoint = nextPoint = 0.0f;
        arcadeValue = lfsrOutput();
        lp = 0.0f;
        primed = false;
    }

    /** Reference note for the rate (C4): semis passed to render() are relative to it. */
    static constexpr double refNote = 60.0;
    /** White / pink run at full bandwidth from this many semitones above refNote (C7) and up. */
    static constexpr double fullRateSemis = 36.0;

    /** semis = played pitch relative to refNote (note + bend + pitch mod - 60). s.keyTrack scales how much it counts:
        Arcade: the LFSR clocks at 16x the tracked pitch, as on the SID (at 0 % every note clocks like C4, 4.2 kHz).
        White / pink: new noise points at fs * 2^(keyTrack * (semis - 36) / 12), capped at fs, linearly
        interpolated - lower notes give darker, slower noise; at 0 % it is plain full-band noise.
        s.rate shifts the whole thing by semitones on top, independent of key tracking. */
    void render (const NoiseSettings& s, double semis, float* l, float* r, int n, const float* env) noexcept
    {
        // Gain / pan ramp across the call so modulation and knob moves do not click
        float gl1, gr1;
        equalPower (s.pan, gl1, gr1);
        gl1 *= s.level;
        gr1 *= s.level;
        if (! primed)
        {
            gainL = gl1; gainR = gr1;
            primed = true;
        }
        const float inv = 1.0f / (float) n;
        const float dL = (gl1 - gainL) * inv, dR = (gr1 - gainR) * inv;

        // Tone: coefficient computed once per call from the target value
        const float t = s.tone;
        const bool dark = t < -1.0e-3f, bright = t > 1.0e-3f;
        float a = 0.0f;
        if (dark)   a = onePole (20000.0 * std::pow (150.0 / 20000.0, (double) -t));   // 20 kHz -> 150 Hz
        if (bright) a = onePole (20.0 * std::pow (6000.0 / 20.0, (double) t));        // 20 Hz -> 6 kHz

        const double k = (double) s.keyTrack;
        const double rate = (double) s.rate;
        const double clockInc = 16.0 * 440.0 * std::pow (2.0, (semis * k + rate + refNote - 69.0) / 12.0) / sampleRate;
        const double rateInc  = std::fmin (1.0, std::pow (2.0, ((semis - fullRateSemis) * k + rate) / 12.0));

        for (int i = 0; i < n; ++i)
        {
            float x;
            switch (s.type)
            {
                case NoiseArcade: x = arcade (clockInc); break;
                case NoisePink:   x = rated (rateInc, true); break;
                case NoiseWhite:
                default:          x = rated (rateInc, false); break;
            }

            if (dark || bright)
            {
                lp += a * (x - lp);
                x = dark ? lp : x - lp;
            }
            else
            {
                lp = x;   // keep the filter tracking so turning tone on is seamless
            }

            gainL += dL;
            gainR += dR;
            const float e = env[i];
            l[i] += x * gainL * e;
            r[i] += x * gainR * e;
        }
        gainL = gl1;
        gainR = gr1;
    }

private:
    static void equalPower (float pan, float& gl, float& gr) noexcept
    {
        const float p = (std::fmin (1.0f, std::fmax (-1.0f, pan)) + 1.0f) * 0.25f * 3.14159265f;
        gl = std::cos (p);
        gr = std::sin (p);
    }

    float onePole (double fc) const noexcept
    {
        fc = std::fmin (fc, 0.45 * sampleRate);
        return (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * fc / sampleRate));
    }

    float white() noexcept
    {
        // xorshift32 -> -1..1
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return (float) (int32_t) rng * (1.0f / 2147483648.0f);
    }

    float pink() noexcept
    {
        const float w = white();
        b0 = 0.99886f * b0 + w * 0.0555179f;
        b1 = 0.99332f * b1 + w * 0.0750759f;
        b2 = 0.96900f * b2 + w * 0.1538520f;
        b3 = 0.86650f * b3 + w * 0.3104856f;
        b4 = 0.55000f * b4 + w * 0.5329522f;
        b5 = -0.7616f * b5 - w * 0.0168980f;
        const float out = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
        b6 = w * 0.115926f;
        return out * 0.2f;   // roughly matches white's loudness
    }

    // White / pink at a reduced rate: new points every 1/rateInc samples, straight lines between them
    float rated (double rateInc, bool isPink) noexcept
    {
        ratePhase += rateInc;
        while (ratePhase >= 1.0)
        {
            ratePhase -= 1.0;
            prevPoint = nextPoint;
            nextPoint = isPink ? pink() : white();
        }
        return prevPoint + (float) ratePhase * (nextPoint - prevPoint);
    }

    // SID noise: 23-bit LFSR (taps 22, 17), clocked when accumulator bit 19 rises = 16x the osc frequency.
    // The 8-bit output is taken from bits 22, 20, 16, 13, 11, 7, 4, 2 and held between clocks.
    float arcade (double clockInc) noexcept
    {
        clockPhase += clockInc;
        while (clockPhase >= 1.0)
        {
            clockPhase -= 1.0;
            const uint32_t fb = ((lfsr >> 22) ^ (lfsr >> 17)) & 1u;
            lfsr = ((lfsr << 1) | fb) & 0x7FFFFFu;
            arcadeValue = lfsrOutput();
        }
        return arcadeValue;
    }

    float lfsrOutput() const noexcept
    {
        const uint32_t v = (((lfsr >> 22) & 1u) << 7) | (((lfsr >> 20) & 1u) << 6) | (((lfsr >> 16) & 1u) << 5)
                         | (((lfsr >> 13) & 1u) << 4) | (((lfsr >> 11) & 1u) << 3) | (((lfsr >> 7) & 1u) << 2)
                         | (((lfsr >> 4) & 1u) << 1)  | ((lfsr >> 2) & 1u);
        return ((float) v - 127.5f) * (1.0f / 127.5f) * 0.7f;   // bipolar, trimmed toward white's level
    }

    double sampleRate = 44100.0;
    uint32_t rng = 0x1234567u;
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    uint32_t lfsr = 0x7FFFF8u;
    double clockPhase = 0.0, ratePhase = 0.0;
    float prevPoint = 0.0f, nextPoint = 0.0f;
    float arcadeValue = 0.0f;
    float lp = 0.0f;
    float gainL = 0.0f, gainR = 0.0f;
    bool primed = false;
};

} // namespace aptum
