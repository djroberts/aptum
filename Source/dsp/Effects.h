#pragma once

#include "FxTypes.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <memory>
#include <vector>

namespace aptum
{

//==============================================================================
/** Circular delay line with fractional (Hermite) reads. Capacity rounded up to a power of two. */
class FxDelayLine
{
public:
    void prepare (int maxSamples);
    void reset();
    void push (float x) noexcept { buf[(size_t) write] = x; write = (write + 1) & mask; }
    /** Delay in samples (>= 1 after push; 0 = the sample just pushed). */
    float read (float delay) const noexcept;
    float readInt (int delay) const noexcept { return buf[(size_t) ((write - 1 - delay) & mask)]; }
    int capacity() const noexcept { return mask + 1; }

private:
    std::vector<float> buf;
    int mask = 0, write = 0;
};

/** Base for one effect engine. process() writes the wet signal only; the rack does dry / wet. */
class Effect
{
public:
    virtual ~Effect() = default;
    virtual void prepare (double sampleRate) = 0;
    virtual void reset() = 0;
    virtual void process (const float* inL, const float* inR, float* wetL, float* wetR, int n,
                          const FxSlotSettings&, double bpm) = 0;
    /** Gain reduction in dB (>= 0) for effects with a meter, else 0. Read from the UI thread. */
    virtual float getReductionDb() const { return 0.0f; }
};

std::unique_ptr<Effect> createEffect (int type);

//==============================================================================
/** Six slots in series. Each slot owns one engine per type so a type change only resets that engine;
    on / off and type changes cross-fade over 10 ms. */
class FxRack
{
public:
    FxRack();

    void prepare (double sampleRate);
    void reset();

    /** In place on a mono or stereo buffer. */
    void process (juce::AudioBuffer<float>&, const std::array<FxSlotSettings, numFxSlots>&, double bpm);

    /** True if any slot is on with an effect (tail reporting). */
    /** Current gain reduction (dB) shown on a slot's LEDs; 0 when the slot has no meter or is off. */
    float getSlotReductionDb (int slot) const noexcept { return meters[(size_t) slot].load (std::memory_order_relaxed); }

    static bool anyActive (const std::array<FxSlotSettings, numFxSlots>&);

private:
    static constexpr int chunk = 64;

    struct Slot
    {
        std::array<std::unique_ptr<Effect>, NumFxTypes> engines;
        int current = FxNone;
        float fade = 0.0f;   // 0 = bypassed, 1 = fully on
        float mix = -1.0f;   // smoothed per chunk
    };

    void processSlot (int index, Slot&, const FxSlotSettings&, float* l, float* r, int n, double bpm);

    std::array<Slot, numFxSlots> slots;
    std::array<std::atomic<float>, numFxSlots> meters {};
    std::array<float, chunk> wetL {}, wetR {}, tmpR {};
    double sampleRate = 48000.0;
    float fadeStep = 0.002f;
};

} // namespace aptum
