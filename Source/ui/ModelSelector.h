#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace aptum
{

/** Compact pill combo box bound to a choice parameter (analog model per oscillator, amp envelope choice). */
class ModelSelector final : public juce::ComboBox, private juce::ComboBox::Listener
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
        param = state.getParameter (paramID);
    }

    ~ModelSelector() override { removeListener (this); idAttachment.reset(); }

    /** Replace the flat list with a two-level menu: each group is a sub-menu of item indices (0-based choice indices). */
    void setGroups (const std::vector<std::pair<juce::String, std::vector<int>>>& groups)
    {
        // The stock ComboBoxAttachment maps by flattened item position, which no longer equals the choice
        // index once items are regrouped. Bind by item id (= choice index + 1) instead.
        attachment.reset();
        if (param != nullptr)
        {
            idAttachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
            {
                setSelectedId (juce::roundToInt (v) + 1, juce::dontSendNotification);
            });
            addListener (this);   // pushes the chosen id to the parameter; onChange stays free for callers
            idAttachment->sendInitialUpdate();
        }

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
    void comboBoxChanged (juce::ComboBox*) override
    {
        if (idAttachment != nullptr && getSelectedId() > 0)
            idAttachment->setValueAsCompleteGesture ((float) (getSelectedId() - 1));
    }

    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> idAttachment;
    juce::StringArray choiceNames;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

} // namespace aptum
