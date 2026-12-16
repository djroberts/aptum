#pragma once

#include "Knob.h"
#include "../dsp/SynthSettings.h"

namespace aptum
{

/** A card for one Osc 1 waveform: on/off switch, level, (pulse only) width, and phase offset knobs. */
class WaveCard final : public juce::Component
{
public:
    WaveCard (juce::AudioProcessorValueTreeState& state, Wave wave, const juce::String& name,
              const juce::String& onID, const juce::String& levelID, const juce::String& phaseID,
              const juce::String& extraID, const juce::String& extraName, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateEnabledLook();
    void drawIcon (juce::Graphics&, juce::Rectangle<float> area) const;

    Wave wave;
    juce::String name;
    juce::Colour accent;

    juce::ToggleButton toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAttachment;
    Knob level;
    std::unique_ptr<Knob> extra;
    Knob phase;
};

} // namespace aptum
