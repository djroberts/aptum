#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/SynthSettings.h"
#include "dsp/AnalogBank.h"
#include "dsp/Lfo.h"
#include "dsp/ModMatrix.h"
#include "dsp/AptumSynth.h"

class AptumAudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int numVoices = 16;

    AptumAudioProcessor();
    ~AptumAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    /** Modulation state shared with the editor (live offsets, LFO phases). */
    aptum::ModContext& getModContext() noexcept { return *modContext; }

    /** Current analog wavetable bank (message thread: UI display). */
    std::shared_ptr<const aptum::AnalogBank> getBank() const
    {
        const juce::SpinLock::ScopedLockType lock (bankLock);
        return bank;
    }

private:
    void updateSettings();
    void scanMidi (const juce::MidiBuffer&, int numSamples);
    void renderMonoLfos (int numSamples);

    struct RawParams
    {
        struct Osc
        {
            std::array<std::atomic<float>*, aptum::NumWaves> waveOn {}, waveLevel {}, wavePhase {};
            std::atomic<float>* pulseWidth = nullptr;
            std::atomic<float>* unison = nullptr;
            std::atomic<float>* detune = nullptr;
            std::atomic<float>* spread = nullptr;
            std::atomic<float>* pan = nullptr;
            std::atomic<float>* octave = nullptr;
            std::atomic<float>* semi = nullptr;
            std::atomic<float>* fine = nullptr;
            std::atomic<float>* level = nullptr;
            std::atomic<float>* model = nullptr;
            std::atomic<float>* drift = nullptr;
            std::atomic<float>* env = nullptr;
            std::atomic<float>* out = nullptr;
        };
        struct Sub { std::atomic<float>* on {}; std::atomic<float>* wave {}; std::atomic<float>* level {};
                     std::atomic<float>* phase {}; std::atomic<float>* width {}; std::atomic<float>* model {};
                     std::atomic<float>* env {}; std::atomic<float>* pan {}; std::atomic<float>* octave {}; std::atomic<float>* out {}; };
        struct Env { std::atomic<float>* attack {}; std::atomic<float>* decay {}; std::atomic<float>* sustain {}; std::atomic<float>* release {};
                     std::atomic<float>* attackCurve {}; std::atomic<float>* decayCurve {}; std::atomic<float>* releaseCurve {};
                     std::atomic<float>* volume {}; };

        std::array<Osc, aptum::numOscs> oscs {};
        std::array<Sub, aptum::numSubs> subs {};
        std::array<Env, aptum::numEnvs> envs {};
        struct Noise { std::atomic<float>* on {}; std::atomic<float>* type {}; std::atomic<float>* level {};
                       std::atomic<float>* tone {}; std::atomic<float>* pan {}; std::atomic<float>* env {};
                       std::atomic<float>* key {}; std::atomic<float>* rate {}; std::atomic<float>* out {}; } noise;
        struct Filter { std::atomic<float>* on {}; std::atomic<float>* type {}; std::atomic<float>* cutoff {}; std::atomic<float>* res {};
                        std::atomic<float>* drive {}; std::atomic<float>* key {}; std::atomic<float>* volume {}; };
        struct Lfo { std::atomic<float>* shape {}; std::atomic<float>* rate {}; std::atomic<float>* sync {}; std::atomic<float>* division {};
                     std::atomic<float>* trigger {}; std::atomic<float>* mono {}; std::atomic<float>* phase {}; std::atomic<float>* delay {};
                     std::atomic<float>* fade {}; std::atomic<float>* smooth {}; std::atomic<float>* volume {}; };
        struct Mod { std::atomic<float>* src {}; std::atomic<float>* dst {}; std::atomic<float>* amt {}; std::atomic<float>* bipolar {}; };
        std::array<Lfo, aptum::numLfos> lfos {};
        std::array<Mod, aptum::numModSlots> mods {};
        std::array<Filter, aptum::numFilters> filters {};
        std::atomic<float>* filterRouting = nullptr;
        std::atomic<float>* voiceMode = nullptr;
        std::atomic<float>* glideTime = nullptr;
        std::atomic<float>* glideAlways = nullptr;
        std::atomic<float>* masterGain = nullptr;
    } raw;

    aptum::SynthSettings settings;
    std::shared_ptr<const aptum::AnalogBank> bank;
    juce::SpinLock bankLock;
    aptum::AptumSynth synth { settings };
    juce::SmoothedValue<float> masterGain;

    // Modulation
    std::unique_ptr<aptum::ModContext> modContext;
    std::vector<juce::RangedAudioParameter*> destParams;   // per destination (nullptr = virtual)
    std::array<aptum::Lfo, aptum::numLfos> monoLfos;
    std::array<std::vector<float>, aptum::numLfos> monoLfoBuf;
    std::array<double, aptum::numLfos> freeClock {};        // free-running LFO phase
    std::array<bool, 128> held {};
    int numHeld = 0;
    std::vector<int> noteOnSamples;                        // this block, for mono LFO retrigger
    std::vector<bool> noteOnFromSilence;
    double currentSampleRate = 48000.0;
    double hostBpm = 120.0, hostPpq = 0.0;
    bool hostPlaying = false;
    float modWheel = 0.0f, pressure = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AptumAudioProcessor)
};
