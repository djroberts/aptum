#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace aptum
{

/** Rotary knob with a name above and the value below, bound to an APVTS parameter.
    Also a modulation target: shows one ring per mod route (its range, in the source's colour)
    and a live dot where the most recently played voice currently has it. */
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
          const juce::String& name, juce::Colour accent);

    void resized() override;
    void paintOverChildren (juce::Graphics&) override;

    struct ModRing
    {
        juce::Colour colour;
        float amount = 0.0f;   // normalised, -1..1
        bool bipolar = false;
        bool operator== (const ModRing& o) const { return colour == o.colour && juce::exactlyEqual (amount, o.amount) && bipolar == o.bipolar; }
    };

    /** exactRange = false: the knob is an alias of a wider destination (e.g. Semi -> Pitch),
        so only a badge is drawn, not ranges. */
    void setModulation (std::vector<ModRing> rings, float liveOffset, bool exactRange);

    /** Rotary area in this component's coordinates (for drop highlighting). */
    juce::Rectangle<float> getDialBounds() const;

    const juce::String paramID;
    juce::Slider slider;
    juce::Label  label;

private:
    std::vector<ModRing> rings;
    float live = 0.0f;
    bool exact = true;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace aptum
