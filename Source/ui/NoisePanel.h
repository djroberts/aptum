#pragma once

#include "Knob.h"
#include "ModelSelector.h"

namespace aptum
{

/** Noise section: on/off, type (White / Pink / Arcade), amp env choice, tone (dark .. bright),
    key track (noise rate follows the note), rate offset, level and pan. Fills the whole NOISE card;
    the editor paints the card and its title. */
class NoisePanel final : public juce::Component
{
public:
    NoisePanel (juce::AudioProcessorValueTreeState& state, int noiseIndex, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateLook();

    juce::ToggleButton toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAttachment;
    ModelSelector type, envSelector, outSelector;
    Knob tone, key, rate, level, pan;

    juce::Rectangle<int> typeLabel, envLabel, outLabel;
};

} // namespace aptum
