#pragma once

#include "Knob.h"
#include "ModUI.h"
#include "Theme.h"
#include "../Parameters.h"
#include "../PresetManager.h"

namespace aptum
{

/** Column of macro knobs. Each has a draggable source handle showing the macro's name: drag it
    onto any knob to route the macro there, double-click it to rename (stored with the patch). */
class MacroPanel final : public juce::Component
{
public:
    MacroPanel (juce::AudioProcessorValueTreeState& state, PresetManager& presetManager) : presets (presetManager)
    {
        for (int m = 0; m < numMacros; ++m)
        {
            auto& h = handles[(size_t) m];
            h = std::make_unique<ModSourceHandle> (theme::macro);
            h->setFontHeight (10.5f);
            h->setTooltip ("Drag onto any knob to modulate it with this macro. Double-click to rename");
            h->onDoubleClick = [this, m] { startRename (m); };
            addAndMakeVisible (*h);

            auto& k = knobs[(size_t) m];
            k = std::make_unique<Knob> (state, ParamIDs::macroID (m), juce::String(), theme::macro);
            k->label.setVisible (false);   // the handle above shows the name
            addAndMakeVisible (*k);
        }

        editor.setFont (theme::font (11.0f, true));
        editor.setJustification (juce::Justification::centredLeft);
        editor.onReturnKey = [this] { commitRename(); };
        editor.onFocusLost = [this] { commitRename(); };
        editor.onEscapeKey = [this] { editor.setVisible (false); editing = -1; };
        addChildComponent (editor);

        refresh();
    }

    std::array<std::unique_ptr<ModSourceHandle>, numMacros> handles;

    /** Re-reads the names (after a patch load). Cheap; call from a timer. */
    void refresh()
    {
        for (int m = 0; m < numMacros; ++m)
        {
            const auto n = presets.getMacroName (m).toUpperCase();
            if (n != shown[(size_t) m])
            {
                shown[(size_t) m] = n;
                handles[(size_t) m]->setSource (SrcMacro1 + m, n);
            }
        }
    }

    void resized() override
    {
        auto b = getLocalBounds();
        const int cellH = b.getHeight() / numMacros;
        for (int m = 0; m < numMacros; ++m)
        {
            auto cell = b.removeFromTop (cellH).reduced (0, 2);
            handles[(size_t) m]->setBounds (cell.removeFromTop (24));
            knobs[(size_t) m]->setBounds (cell.withTrimmedTop (-12));   // the knob's (hidden) label row sits under the handle
        }
    }

private:
    void startRename (int m)
    {
        editing = m;
        editor.setBounds (handles[(size_t) m]->getBounds().reduced (0, 2));
        editor.setText (presets.getMacroName (m), false);
        editor.setVisible (true);
        editor.toFront (true);
        editor.grabKeyboardFocus();
        editor.selectAll();
    }

    void commitRename()
    {
        if (editing < 0)
            return;
        presets.setMacroName (editing, editor.getText());
        editing = -1;
        editor.setVisible (false);
        refresh();
    }

    PresetManager& presets;
    std::array<std::unique_ptr<Knob>, numMacros> knobs;
    std::array<juce::String, numMacros> shown;
    juce::TextEditor editor;
    int editing = -1;
};

} // namespace aptum
