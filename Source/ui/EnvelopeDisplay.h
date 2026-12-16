#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace aptum
{

/** Draws one envelope's ADSR shape from the current parameter values. */
class EnvelopeDisplay final : public juce::Component, private juce::Timer
{
public:
    EnvelopeDisplay (juce::AudioProcessorValueTreeState& state, int envIndex, juce::Colour accent);
    ~EnvelopeDisplay() override { stopTimer(); }

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& state;
    int envIndex;
    juce::Colour accent;
    std::array<float, 4> last { -1.0f, -1.0f, -1.0f, -1.0f };
};

} // namespace aptum
