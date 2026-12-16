#pragma once

#include "Knob.h"
#include "ModelSelector.h"

namespace aptum
{

/** Voicing: Poly / Mono / Legato dropdown, glide (portamento) time and an "always" switch that
    glides even when notes don't overlap. Fills the whole VOICING card; the editor paints the card and title. */
class VoicingPanel final : public juce::Component
{
public:
    VoicingPanel (juce::AudioProcessorValueTreeState& state, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ModelSelector mode;
    Knob glide;
    juce::ToggleButton always;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> alwaysAttachment;

    juce::Rectangle<int> modeLabel;
};

} // namespace aptum
