#pragma once

#include "Knob.h"
#include "ModelSelector.h"
#include <functional>

namespace aptum
{

/** Note strip (C1..C7) that lights the note the arpeggiator is playing. */
class ArpNoteStrip final : public juce::Component, private juce::Timer
{
public:
    ArpNoteStrip (std::function<int()> currentNote, std::function<bool()> isOn, juce::Colour accent);
    ~ArpNoteStrip() override { stopTimer(); }

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    std::function<int()> getNote;
    std::function<bool()> getOn;
    juce::Colour accent;
    int note = -1;
    bool on = false;
};

/** 16-step pattern: click a step to play / rest it, shift- or right-click to accent it.
    Steps past the pattern length are dimmed; the step being played is outlined. */
class ArpStepGrid final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    ArpStepGrid (juce::AudioProcessorValueTreeState&, std::function<int()> currentStep, juce::Colour accent);
    ~ArpStepGrid() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    int stepAt (juce::Point<float>) const;
    juce::Rectangle<float> cell (int step) const;
    void setStep (int step, bool accentLane, bool value);

    std::array<juce::RangedAudioParameter*, 16> stepParams {}, accentParams {};
    juce::RangedAudioParameter* lengthParam = nullptr;
    std::function<int()> getStep;
    juce::Colour accent;
    juce::uint64 shown = ~0ull;            // last painted state
    int dragLane = -1; bool dragValue = false;   // painting several steps in one drag
};

/** Arpeggiator controls. Shares the mod matrix card; the editor draws the card and title row. */
class ArpPanel final : public juce::Component
{
public:
    ArpPanel (juce::AudioProcessorValueTreeState&, std::function<int()> currentNote,
              std::function<int()> currentStep, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::ToggleButton enabled, latch;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enabledAttachment, latchAttachment;
    ModelSelector mode;
    ArpNoteStrip strip;
    ArpStepGrid steps;
    Knob octaves, rate, gate, swing, repeats, velocity, length;
    juce::Rectangle<int> modeLabel, patternLabel;
};

} // namespace aptum
