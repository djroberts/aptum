#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PresetManager.h"
#include "Theme.h"

namespace aptum
{

/** Header strip:  <  [ Category / Patch name  v ]  >
    Click the name for a menu of all patches by category, plus Init / Save As / Show Folder. */
class PresetBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PresetBar (PresetManager& m) : manager (m)
    {
        for (auto* b : { &prevButton, &nextButton })
        {
            addAndMakeVisible (*b);
            b->setColour (juce::TextButton::buttonColourId, theme::panel);
            b->setColour (juce::TextButton::textColourOffId, theme::text);
        }
        prevButton.setTooltip ("Previous patch");
        nextButton.setTooltip ("Next patch");
        prevButton.onClick = [this] { step (-1); };
        nextButton.onClick = [this] { step (1); };
        setTooltip ("Patches live in " + PresetManager::userPresetDirectory().getFullPathName());
    }

    void paint (juce::Graphics& g) override
    {
        auto r = nameArea.toFloat();
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (theme::panelBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

        auto text = r.reduced (10.0f, 2.0f);
        const auto entry = currentEntry();
        g.setColour (theme::textMuted);
        g.setFont (theme::font (9.5f, true).withExtraKerningFactor (0.15f));
        g.drawText (entry ? entries[(size_t) *entry].category.toUpperCase() : juce::String ("PATCH"),
                    text.removeFromTop (text.getHeight() * 0.42f), juce::Justification::bottomLeft);
        g.setColour (theme::textStrong);
        g.setFont (theme::font (13.0f, true));
        g.drawText (manager.getCurrentName(), text, juce::Justification::topLeft, true);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        prevButton.setBounds (r.removeFromLeft (22).withSizeKeepingCentre (22, 26));
        nextButton.setBounds (r.removeFromRight (22).withSizeKeepingCentre (22, 26));
        nameArea = r.reduced (4, 0);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (nameArea.contains (e.getPosition()))
            showMenu();
    }

    /** Re-reads the patch folder (after a save, or when the menu opens). */
    void refresh()
    {
        entries = PresetManager::scan();
        repaint();
    }

    /** Repaints when the patch name changed behind our back (host session recall). */
    void poll()
    {
        if (const auto n = manager.getCurrentName(); n != shownName)
        {
            shownName = n;
            repaint();
        }
    }

private:
    std::optional<int> currentEntry() const
    {
        const auto name = manager.getCurrentName();
        // Prefer the file we loaded ourselves: patch names are only unique within a category
        for (size_t i = 0; i < entries.size(); ++i)
            if (entries[i].name == name && entries[i].file == lastLoaded)
                return (int) i;
        for (size_t i = 0; i < entries.size(); ++i)
            if (entries[i].name == name)
                return (int) i;
        return std::nullopt;
    }

    void loadEntry (int index)
    {
        if (! juce::isPositiveAndBelow (index, (int) entries.size()))
            return;
        lastLoaded = entries[(size_t) index].file;
        manager.load (lastLoaded);
        repaint();
    }

    void step (int delta)
    {
        if (entries.empty())
            refresh();
        if (entries.empty())
            return;
        const int n = (int) entries.size();
        const auto cur = currentEntry();
        loadEntry (cur ? (*cur + delta + n) % n : (delta > 0 ? 0 : n - 1));
    }

    void showMenu()
    {
        refresh();
        juce::PopupMenu menu;
        menu.addItem ("Init", [this] { manager.resetToDefaults(); repaint(); });
        menu.addSeparator();

        const auto cur = currentEntry();
        juce::String category;
        juce::PopupMenu sub;
        auto flush = [&]
        {
            if (category.isNotEmpty())
                menu.addSubMenu (category, sub);
            sub = {};
        };
        for (size_t i = 0; i < entries.size(); ++i)
        {
            if (entries[i].category != category)
            {
                flush();
                category = entries[i].category;
            }
            sub.addItem (entries[i].name, true, cur && *cur == (int) i, [this, i] { loadEntry ((int) i); });
        }
        flush();

        if (entries.empty())
            menu.addItem ("(no patches found - rebuild to install them)", false, false, [] {});

        menu.addSeparator();
        menu.addItem ("Save As...", [this] { saveAs(); });
        menu.addItem ("Show Patch Folder", []
        {
            auto dir = PresetManager::userPresetDirectory();
            dir.createDirectory();
            dir.startAsProcess();
        });

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }

    void saveAs()
    {
        auto dir = PresetManager::userPresetDirectory().getChildFile ("User");
        dir.createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Save patch", dir.getChildFile (manager.getCurrentName() + PresetManager::extension),
                                                       juce::String ("*") + PresetManager::extension);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (file == juce::File())
                                      return;
                                  file = file.withFileExtension (PresetManager::extension);
                                  const auto root = PresetManager::userPresetDirectory();
                                  const auto category = file.getParentDirectory().isAChildOf (root)
                                                          ? file.getParentDirectory().getRelativePathFrom (root) : juce::String ("User");
                                  manager.save (file, file.getFileNameWithoutExtension(), category);
                                  refresh();
                              });
    }

    PresetManager& manager;
    std::vector<PresetManager::Entry> entries = PresetManager::scan();
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    juce::Rectangle<int> nameArea;
    juce::String shownName;
    juce::File lastLoaded;
    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace aptum
