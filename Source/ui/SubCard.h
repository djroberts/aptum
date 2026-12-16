#pragma once

#include "Knob.h"
#include "ModelSelector.h"
#include "../dsp/SynthSettings.h"

namespace aptum
{

/** Segmented Sine / Tri / Pulse selector bound to a choice parameter. */
class SubWaveSelector final : public juce::Component
{
public:
    SubWaveSelector (juce::RangedAudioParameter& param, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    int getSelected() const noexcept { return selected; }
    std::function<void()> onChange;

private:
    juce::Rectangle<float> segment (int index) const;

    juce::Colour accent;
    int selected = SubPulse;
    juce::ParameterAttachment attachment;
};

/** One sub oscillator: on/off, waveform choice, level, pulse width and phase offset. */
class SubCard final : public juce::Component
{
public:
    SubCard (juce::AudioProcessorValueTreeState& state, int subIndex, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateLook();

    juce::String title;
    juce::Rectangle<int> envLabelBounds, outLabelBounds;
    juce::Colour accent;

    juce::ToggleButton toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAttachment;
    SubWaveSelector selector;
    ModelSelector model;
    ModelSelector envSelector, outSelector;
    Knob octave, level, width, phase, pan;
};

} // namespace aptum
