#pragma once

#include "Knob.h"
#include "ModelSelector.h"
#include "../dsp/SynthSettings.h"
#include "../dsp/ModMatrix.h"

namespace aptum
{

/** Magnitude response of one filter slot, computed from the real DSP (impulse -> FFT)
    whenever its parameters change, drawn on a log-frequency / dB grid.
    When the newest voice modulates the filter, a lighter ghost curve shows the modulated response
    behind the curve of the knob settings. */
class FilterDisplay final : public juce::Component, private juce::Timer
{
public:
    FilterDisplay (juce::AudioProcessorValueTreeState& state, ModContext& modContext, int filterIndex, juce::Colour accent);
    ~FilterDisplay() override { stopTimer(); }

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    FilterSettings readSettings() const;
    FilterSettings applyLiveModulation (const FilterSettings& base) const;
    static void computeCurve (const FilterSettings&, std::vector<float>& curveDb);

    juce::AudioProcessorValueTreeState& state;
    ModContext& modContext;
    int index;
    juce::Colour accent;
    std::array<int, 4> dests {};   // mod destinations for cutoff, res, drive, volume (-1 = none)
    std::array<float, 11> last {};
    bool on = true;
    std::vector<float> curveDb;      // one value per plotted frequency point
    std::vector<float> modCurveDb;   // modulated response; empty when not modulated
};

/** One filter: on/off, type, response display and five knobs (modulate them via the matrix / drag-and-drop). */
class FilterCard final : public juce::Component
{
public:
    FilterCard (juce::AudioProcessorValueTreeState& state, ModContext& modContext, int filterIndex, juce::Colour accent);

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
    Knob cutoff, res, drive, key, volume, pan;
    juce::Slider poles;   // Disperser only: stage count 1..100, top right of the display (not modulatable)
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> polesAttachment;
};

} // namespace aptum
