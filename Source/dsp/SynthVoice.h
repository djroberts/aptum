#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Osc1.h"
#include "AnalogBank.h"
#include "SynthSettings.h"
#include "Filter.h"
#include "Lfo.h"
#include "ModMatrix.h"
#include "Envelope.h"
#include "Noise.h"
#include "Halfband.h"

namespace aptum
{

class SynthSound final : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

/** One poly voice: 3 oscillators (+ subs) -> F1 -> F2/F3 -> voice level.
    The mod matrix is evaluated every modBlock samples on a private copy of the settings,
    so every destination is per voice (each note has its own envelopes, LFOs, velocity...). */
class SynthVoice final : public juce::SynthesiserVoice
{
public:
    static constexpr int modBlock = 32;   // modulation rate: fs / 32 (1.5 kHz at 48k)

    SynthVoice (const SynthSettings& sharedSettings, int voiceIndex);

    void prepare (double sampleRate, int maxBlockSize, const AnalogBank* bank, ModContext* context);

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<SynthSound*> (s) != nullptr; }

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheelPosition) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newValue) override;
    void controllerMoved (int, int) override {}
    void aftertouchChanged (int newValue) override { polyPressure = (float) newValue / 127.0f; }

    void renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples) override;

    /** How the next startNote() behaves (set by AptumSynth right before it starts the voice; consumed once).
        continuing: the voice is already sounding - keep oscillators / filters running instead of restarting.
        retrigger:  restart the envelopes (from their current level when continuing).
        glideFrom:  pitch (in notes) to glide from, < 0 = no glide.
        joinEnvelopesOf: legato - a fresh voice takes over this voice's envelope and LFO positions instead of restarting them. */
    void prepareNextStart (bool continuing, bool retrigger, float glideFrom, const SynthVoice* joinEnvelopesOf = nullptr) noexcept
    {
        next = { continuing, retrigger, glideFrom, joinEnvelopesOf };
    }

    /** Current (gliding) pitch in notes. */
    float getPitchNote() const noexcept { return (float) pitchNote; }

private:
    void updateEnvelopes();
    int  usedEnvMask() const noexcept;               // bit per envelope that an audible source uses
    float advanceDrift (int numSamples) noexcept;   // returns drift in semitones at drift = 1
    static float bendToNorm (int wheel) noexcept { return juce::jlimit (-1.0f, 1.0f, (float) (wheel - 8192) / 8192.0f); }
    float bendSemis() const noexcept { return bendNorm * (bendNorm >= 0.0f ? settings.block.bendUp : settings.block.bendDown); }

    /** Evaluates sources and routes for the next n samples. Returns the settings to render with
        (the shared ones when nothing is routed). envIndex: index into envBuf (-1 = envelopes at 0). */
    const SynthSettings& computeModulation (int envIndex, int blockIndex, int n) noexcept;
    float sourceValue (int source, int envIndex) const noexcept;
    void renderFilters (const SynthSettings&, float* outL, float* outR, int offset, int numSamples) noexcept;
    void publishDisplay() noexcept;

    const SynthSettings& settings;
    ModContext* ctx = nullptr;

    std::array<Osc1, numOscs> oscs;
    std::array<Envelope, numEnvs> envs;
    std::array<std::vector<float>, numEnvs> envBuf;   // per-chunk envelope values
    std::array<SubSettings, numSubs> noSubs {};       // Osc 2/3 have no subs

    // Osc 3 -> Osc 2 link: once sync / x-mod is used during a note, both render 8x oversampled
    // (exponential cross mod spreads sidebands far past Nyquist) until the next note
    // (switching back mid-note would jump by the decimator's delay). Decimated by cascaded 2x halfbands.
    static constexpr int linkDecimStages = 3;
    static constexpr int linkOversample = 1 << linkDecimStages;
    static_assert (modBlock * linkOversample <= Osc1::LinkBuffer::maxSamples, "link buffer holds one oversampled mod block");
    static bool linkUsed (const SynthSettings& s) noexcept { return s.link.sync || s.link.xmod > 0.0f; }
    void resetLink() noexcept;
    bool linkOversampled = false;
    Osc1::LinkBuffer linkBuffer;
    std::array<std::array<Halfband2x, linkDecimStages>, 4> linkDecimators;   // Osc 2 L/R, Osc 3 L/R; stage 0 = highest rate
    std::array<std::array<float, Osc1::LinkBuffer::maxSamples>, 4> linkScratch {};
    std::array<NoiseGen, numNoises> noises;
    juce::AudioBuffer<float> scratch;

    // Filters see the full voice (all oscs, subs, unison): F1 -> F2/F3 in series or parallel
    std::array<FilterSlot, numFilters> filters;
    std::array<bool, numFilters> filterWasOn {};
    juce::AudioBuffer<float> parallelScratch;
    juce::AudioBuffer<float> sourceBus;   // stereo pairs: sources routed to filter 1, 2, 3, direct

    // Modulation
    std::array<Lfo, numLfos> lfos;
    std::array<float, numLfos> lfoValue {};
    std::array<LfoSettings, numLfos> lfoParams {};   // LFO settings after the last modulation pass (one-block lag)
    bool lfoPhasePending = false;         // free-running poly LFOs lock to the global clock on first render
    SynthSettings modded;
    VoiceModExtras extras, prevExtras;
    bool firstModBlock = true;
    std::vector<float> offsets;            // per destination, normalised
    std::vector<uint8_t> touchedFlag;
    std::vector<int> touched;
    uint32_t serial = 0;

    struct NextStart { bool continuing = false, retrigger = true; float glideFrom = -1.0f; const SynthVoice* join = nullptr; };
    NextStart next;
    void advanceGlide (int numSamples) noexcept;
    double pitchNote = 60.0, glideStep = 0.0;   // sounding pitch in notes; semitones per sample towards `note`
    int    glideSamples = 0;

    int   note        = 60;
    float velocity    = 0.0f;
    float velocityGain = 1.0f;
    float bendNorm     = 0.0f;   // pitch wheel -1..1
    float polyPressure = 0.0f;
    float randomValue  = 0.0f;
    float currentGain  = 0.0f;              // velocity * modulated voice level, ramped

    // Filter tail: the amp envelopes act before the filters, so when they finish the filters can
    // still hold (ringing) energy. The voice keeps running until its output has been quiet for a
    // while, or a max tail time ends in a short fade (covers self-oscillating resonance).
    bool tailing = false;
    int  tailSamplesLeft = 0;
    int  quietSamples = 0;
    static constexpr float  tailSilence      = 1.0e-4f;   // -80 dB
    static constexpr double tailQuietSeconds = 0.02;      // longer than a period of the lowest ringing
    static constexpr double tailMaxSeconds   = 2.0;
    static constexpr double tailFadeSeconds  = 0.01;

    // Analog drift: fixed per-voice tolerance + slow random wander
    juce::Random driftRandom;
    float driftTolerance = 0.0f;   // -1..1, fixed per voice slot
    float wander = 0.0f, wanderTarget = 0.0f;
    double wanderTimer = 0.0;
    double sampleRate = 44100.0;
    int voiceIndex = 0;
};

} // namespace aptum
