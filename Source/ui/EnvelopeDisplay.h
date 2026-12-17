#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/ModMatrix.h"

namespace aptum
{

/** Draws one envelope's curved ADSR shape from the current parameter values,
    plus a dot for every sounding voice at its current position on the envelope. */
class EnvelopeDisplay final : public juce::Component, private juce::Timer
{
public:
    EnvelopeDisplay (juce::AudioProcessorValueTreeState& state, const ModContext& context, int envIndex, juce::Colour accent);
    ~EnvelopeDisplay() override { stopTimer(); }

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& state;
    const ModContext& context;
    int envIndex;
    juce::Colour accent;
    std::array<float, 7> last { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };
    std::array<float, ModContext::maxUiVoices> voicePos {};   // last few notes only (-1 = not drawn)
};

} // namespace aptum
