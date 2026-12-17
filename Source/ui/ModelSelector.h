#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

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
            {
            choiceNames = choice->choices;
            addItemList (choice->choices, 1);
        }

        setColour (juce::ComboBox::focusedOutlineColourId, accent);
        setTooltip (tooltip);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramID, *this);
    }

    /** Replace the flat list with a two-level menu: each group is a sub-menu of item indices (0-based choice indices). */
    void setGroups (const std::vector<std::pair<juce::String, std::vector<int>>>& groups)
    {
        auto* root = getRootMenu();
        root->clear();
        for (const auto& g : groups)
        {
            juce::PopupMenu sub;
            for (int idx : g.second)
                sub.addItem (idx + 1, choiceNames[idx]);
            root->addSubMenu (g.first, sub);
        }
    }

private:
    juce::StringArray choiceNames;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

} // namespace aptum
