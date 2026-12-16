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

    /** Adds a secondary -1..1 "curve" parameter: right-drag (or ctrl-drag) on the dial changes it,
        right double-click resets it, and an inner ring shows it relative to the knob's value. */
    void setCurveParameter (juce::AudioProcessorValueTreeState& state, const juce::String& curveParamID);

    /** Slider that hands right-button gestures to the knob when it has a curve parameter. */
    struct DialSlider final : public juce::Slider
    {
        std::function<bool (const juce::MouseEvent&)> onCurveDown;   // returns true if it took the gesture
        std::function<void (const juce::MouseEvent&)> onCurveDrag, onCurveUp;

        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        bool curveGesture = false;
    };

    const juce::String paramID;
    DialSlider  slider;
    juce::Label label;

private:
    std::vector<ModRing> rings;
    float live = 0.0f;
    bool exact = true;

    juce::RangedAudioParameter* curveParam = nullptr;
    std::unique_ptr<juce::ParameterAttachment> curveAttachment;
    float curve = 0.0f, curveAtDragStart = 0.0f;
    bool draggingCurve = false;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace aptum
