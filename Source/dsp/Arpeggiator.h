#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

namespace aptum
{

enum ArpMode
{
    ArpUp, ArpDown, ArpUpDown, ArpDownUp, ArpUpAndDown, ArpConverge, ArpDiverge, ArpAsPlayed, ArpRandom, ArpChord,
    NumArpModes
};

struct ArpRate { const char* name; double beats; };   // beats (quarter notes) per step

inline constexpr std::array<ArpRate, 12> arpRates {{
    { "1/1", 4.0 },   { "1/2", 2.0 },   { "1/2 T", 4.0 / 3.0 },
    { "1/4", 1.0 },   { "1/4 D", 1.5 }, { "1/4 T", 2.0 / 3.0 },
    { "1/8", 0.5 },   { "1/8 D", 0.75 },{ "1/8 T", 1.0 / 3.0 },
    { "1/16", 0.25 }, { "1/16 T", 1.0 / 6.0 }, { "1/32", 0.125 },
}};
inline constexpr int arpDefaultRate = 9;   // 1/16
inline constexpr int arpMaxSteps = 16;

struct ArpSettings
{
    bool  on       = false;
    int   mode     = ArpUp;
    int   octaves  = 1;      // 1..4
    int   rate     = arpDefaultRate;
    float gate     = 0.5f;   // fraction of a step (0.05..1)
    float swing    = 0.0f;   // 0..1: odd steps delayed by up to half a step (50 % .. 75 % swing)
    int   repeats  = 1;      // times each note is played before moving on
    bool  latch    = false;  // keep playing after the keys are released
    int   velocity = 0;      // 0 = as played, otherwise fixed MIDI velocity

    // Step pattern: cycles independently of the notes. A rest keeps the note for the next played step.
    int          steps      = arpMaxSteps;   // 1..16
    juce::uint32 stepMask   = 0xffff;        // bit i set = step i plays
    juce::uint32 accentMask = 0;             // bit i set = step i accented
};

inline constexpr int arpAccentBoost = 32;    // velocity added on accented steps

/** MIDI arpeggiator. Replaces the note on / off messages of a block with the arpeggiated pattern;
    every other message passes through. Steps follow the host beat grid while the host plays,
    otherwise a free clock (at the host / default tempo) that starts with the first key. */
class Arpeggiator
{
public:
    void prepare (double sampleRate);
    void reset();

    void process (juce::MidiBuffer& midi, int numSamples, const ArpSettings&,
                  double bpm, bool hostPlaying, double hostPpq);

    /** Last note the arp started (-1 = idle). For the UI's activity display. */
    int getCurrentNote() const noexcept { return currentNote.load (std::memory_order_relaxed); }

    /** Pattern step last played or rested (-1 = idle). */
    int getCurrentStep() const noexcept { return currentStep.load (std::memory_order_relaxed); }

private:
    struct Key { int note; juce::uint8 velocity; };

    void addKey (int note, juce::uint8 velocity);
    void removeKey (int note);
    void clearKeys();
    void rebuildSequence (const ArpSettings&);
    void fireStep (int sample, const ArpSettings&);
    void releaseSounding (int sample);
    void alignToGrid (double stepBeats, bool strictlyAfter);

    double sampleRate = 48000.0;

    // Keys
    std::array<bool, 128> physical {};           // keys physically down
    std::array<juce::uint8, 128> physicalVel {};
    int numPhysical = 0;
    std::array<Key, 128> keys {};                // pattern keys, in the order played
    int numKeys = 0;

    // Pattern (octave-expanded, in play order); chord mode holds the sorted keys
    std::array<Key, 128 * 4 * 2> sequence {};
    int seqLength = 0;
    bool sequenceDirty = true;
    int builtMode = -1, builtOctaves = -1;
    int seqPos = 0, current = 0, repeatCount = 0, chordOctave = 0, stepIndex = 0;
    juce::Random random { 0x5eed };

    // Notes currently sounding (sent by the arp)
    std::array<int, 128> sounding {};
    int numSounding = 0;
    double offBeat = 0.0;

    // Clock
    double beat = 0.0;            // current position in beats
    double gridBeat = 0.0;        // unswung position of the next step
    double expectedBeat = 0.0;    // where this block should start if the host didn't jump
    bool oddStep = false;
    bool running = false, startPending = false;
    bool wasOn = false, wasLatched = false;
    double lastStepBeats = 0.0;

    juce::MidiBuffer out;
    std::atomic<int> currentNote { -1 }, currentStep { -1 };
};

} // namespace aptum
