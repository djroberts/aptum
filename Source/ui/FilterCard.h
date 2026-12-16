#pragma once

#include "Knob.h"
#include "ModelSelector.h"
#include "../dsp/SynthSettings.h"

namespace aptum
{

/** Magnitude response of one filter slot, computed from the real DSP (impulse -> FFT)
    whenever its parameters change, drawn on a log-frequency / dB grid. */
class FilterDisplay final : public juce::Component, private juce::Timer
{
public:
    FilterDisplay (juce::AudioProcessorValueTreeState& state, int filterIndex, juce::Colour accent);
    ~FilterDisplay() override { stopTimer(); }

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    FilterSettings readSettings() const;
    void recompute (const FilterSettings&);

    juce::AudioProcessorValueTreeState& state;
    int index;
    juce::Colour accent;
    std::array<float, 8> last {};
    bool on = true;
    std::vector<float> curveDb;   // one value per plotted frequency point
};

/** One filter: on/off, type, response display and five knobs (modulate them via the matrix / drag-and-drop). */
class FilterCard final : public juce::Component
{
public:
    FilterCard (juce::AudioProcessorValueTreeState& state, int filterIndex, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateLook();

    juce::String title;
    juce::Colour accent;

    juce::ToggleButton toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAttachment;
    ModelSelector type;
    FilterDisplay display;
    Knob cutoff, res, drive, key, volume;
};

} // namespace aptum
