#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/SynthSettings.h"
#include "../Parameters.h"
#include <functional>
#include <memory>

namespace aptum
{

class AnalogBank;

/** Shows one oscillator's mix (Osc 1 includes the subs) (plus each active source faintly), rendered from
    the analog wavetable bank so the selected models' character is visible. */
class WaveDisplay final : public juce::Component, private juce::Timer
{
public:
    using BankGetter = std::function<std::shared_ptr<const AnalogBank>()>;

    WaveDisplay (juce::AudioProcessorValueTreeState& state, int oscIndex, BankGetter getBank);
    ~WaveDisplay() override { stopTimer(); }

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    float valueOf (const juce::String& id) const;
    float osc (const char* key) const { return valueOf (ParamIDs::oscID (oscIndex, key)); }

    juce::AudioProcessorValueTreeState& state;
    int oscIndex;
    BankGetter getBank;
    std::vector<float> lastSnapshot;
};

} // namespace aptum
