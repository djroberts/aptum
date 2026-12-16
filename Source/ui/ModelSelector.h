#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace aptum
{

/** Compact pill combo box bound to a choice parameter (analog model per oscillator, amp envelope choice). */
class ModelSelector final : public juce::ComboBox
{
public:
    ModelSelector (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, juce::Colour accent,
                   const juce::String& tooltip = "Analog model")
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
            addItemList (choice->choices, 1);

        setColour (juce::ComboBox::focusedOutlineColourId, accent);
        setTooltip (tooltip);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramID, *this);
    }

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

} // namespace aptum
