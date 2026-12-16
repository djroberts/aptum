#pragma once

#include <array>
#include <cstdint>
#include "SynthSettings.h"

namespace aptum
{

/** Tempo-sync divisions: 8/1 .. 1/64, each straight, dotted (x1.5) and triplet (x2/3).
    Order is saved in state - append only. */
struct LfoDivision { const char* name; double beats; };   // beats (quarter notes) per LFO cycle

inline constexpr std::array<LfoDivision, 30> lfoDivisions {{
    { "8/1", 32.0 },  { "8/1 D", 48.0 },  { "8/1 T", 64.0 / 3.0 },
    { "4/1", 16.0 },  { "4/1 D", 24.0 },  { "4/1 T", 32.0 / 3.0 },
    { "2/1", 8.0 },   { "2/1 D", 12.0 },  { "2/1 T", 16.0 / 3.0 },
    { "1/1", 4.0 },   { "1/1 D", 6.0 },   { "1/1 T", 8.0 / 3.0 },
    { "1/2", 2.0 },   { "1/2 D", 3.0 },   { "1/2 T", 4.0 / 3.0 },
    { "1/4", 1.0 },   { "1/4 D", 1.5 },   { "1/4 T", 2.0 / 3.0 },
    { "1/8", 0.5 },   { "1/8 D", 0.75 },  { "1/8 T", 1.0 / 3.0 },
    { "1/16", 0.25 }, { "1/16 D", 0.375 },{ "1/16 T", 1.0 / 6.0 },
    { "1/32", 0.125 },{ "1/32 D", 0.1875 },{ "1/32 T", 1.0 / 12.0 },
    { "1/64", 0.0625 },{ "1/64 D", 0.09375 },{ "1/64 T", 1.0 / 24.0 },
}};

inline constexpr int lfoDefaultDivision = 15;   // 1/4

/** Effective rate in Hz (free rate, or tempo-synced division). */
double lfoRateHz (const LfoSettings&, double bpm) noexcept;

/** Beats per cycle of the selected division. */
double lfoBeatsPerCycle (int division) noexcept;

/** Raw waveform value (-1..1) at phase 0..1. rndA/rndB: the random values of the
    previous / current cycle (S&H holds rndB, smooth random glides rndA -> rndB). */
float lfoShapeValue (int shape, double phase, float rndA, float rndB) noexcept;

/** One LFO instance: used per voice (poly) and once in the processor (mono). Output -1..1. */
class Lfo
{
public:
    void prepare (double sampleRate, uint32_t seed);

    /** Note-on style trigger: restarts delay/fade, sets the phase, clears one-shot state. */
    void trigger (double startPhase) noexcept;

    /** Restart only the delay/fade (free-running LFOs keep their phase). */
    void restartDelay() noexcept { elapsed = 0.0; }

    /** Jump to a phase (host sync); wrapping past 1 draws a new random value. */
    void setPhase (double newPhase) noexcept;

    /** Returns the value at the current position, then advances numSamples. */
    float process (const LfoSettings&, double rateHz, int numSamples) noexcept;

    double getPhase() const noexcept { return phase; }
    float  getLastValue() const noexcept { return lastValue; }

private:
    void nextRandom() noexcept;

    double fs = 48000.0;
    double phase = 0.0;
    double elapsed = 1.0e9;   // seconds since trigger (large = delay long over)
    float rndA = 0.0f, rndB = 0.0f;
    float smoothed = 0.0f, lastValue = 0.0f;
    bool  smoothedValid = false, done = false;
    uint32_t rng = 1;
};

} // namespace aptum
