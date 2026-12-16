#pragma once

#include "Knob.h"
#include "ModelSelector.h"
#include "../dsp/SynthSettings.h"

namespace aptum
{

struct ModContext;

/** Seven-way shape picker drawn as icons, bound to the LFO shape parameter. */
class LfoShapeSelector final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LfoShapeSelector (juce::RangedAudioParameter& param, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> segment (int index) const;

    juce::Colour accent;
    int selected = LfoSine;
    juce::ParameterAttachment attachment;
};

/** One LFO cycle (with phase offset and smoothing; random shapes show 4 cycles of a representative pattern)
    plus a dot that follows the live LFO (the mono LFO, or the newest voice's). */
class LfoDisplay final : public juce::Component, private juce::Timer
{
public:
    LfoDisplay (juce::AudioProcessorValueTreeState&, const ModContext&, int lfoIndex, juce::Colour accent);
    ~LfoDisplay() override { stopTimer(); }

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& state;
    const ModContext& context;
    int index;
    juce::Colour accent;
    float livePhase = -1.0f;
    int liveCycle = 0;              // random shapes draw 4 cycles; which one the dot is in
    std::array<float, 6> last {};
};

/** Everything inside one LFO tab. Fills the LFO panel (the editor draws the title row). */
class LfoPanel final : public juce::Component
{
public:
    LfoPanel (juce::AudioProcessorValueTreeState&, const ModContext&, int lfoIndex, juce::Colour accent);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void updateLook();

    LfoShapeSelector shape;
    LfoDisplay display;
    juce::ToggleButton sync, mono;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttachment, monoAttachment;
    ModelSelector trigger;
    Knob rate, division, phase, delay, fade, smooth;
    juce::Rectangle<int> triggerLabel;
};

} // namespace aptum
