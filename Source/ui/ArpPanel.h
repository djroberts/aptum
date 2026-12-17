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

/** Arpeggiator controls. Shares the mod matrix card; the editor draws the card and title row. */
class ArpPanel final : public juce::Component
{
public:
    ArpPanel (juce::AudioProcessorValueTreeState&, std::function<int()> currentNote, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::ToggleButton enabled, latch;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enabledAttachment, latchAttachment;
    ModelSelector mode;
    ArpNoteStrip strip;
    Knob octaves, rate, gate, swing, repeats, velocity;
    juce::Rectangle<int> modeLabel;
};

} // namespace aptum
