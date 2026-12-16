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

/** One LFO cycle (with phase offset and smoothing). Random shapes have no fixed cycle: while
    playing they trace the real LFO output over 4 cycles (sweeping like a scope), otherwise
    a representative pattern
    plus a dot that follows the live LFO (the mono LFO, or the newest voice's). Poly LFOs on
    fixed shapes also show a smaller dot for every other sounding voice (overlapping dots are
    drawn once). Nothing live is shown while the LFO isn't routed in the mod matrix. */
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
    bool wired = false;                     // routed in the mod matrix; unwired LFOs show no live dots
    std::array<float, 16> voicePhases {};   // per voice (-1 = idle); size = ModContext::maxUiVoices
    double sweep = 0.0;             // random shapes: cycles since the trace started (window = 4 cycles)
    bool fastLfo = false;           // too fast to trace at the UI rate: draw the representative pattern
    struct TracePoint { double pos; float value; };
    std::vector<TracePoint> trace;  // real LFO output over the last 4 cycles (random shapes)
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
    Knob rate, division, phase, delay, fade, smooth, volume;
    juce::Rectangle<int> triggerLabel;
};

} // namespace aptum
