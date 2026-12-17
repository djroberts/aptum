#pragma once

#include "PluginProcessor.h"
#include "ui/AptumLookAndFeel.h"
#include "ui/ArpPanel.h"
#include "ui/EnvPanel.h"
#include "ui/FilterCard.h"
#include "ui/FxPanel.h"
#include "ui/Knob.h"
#include "ui/LfoPanel.h"
#include "ui/MacroPanel.h"
#include "ui/ModelSelector.h"
#include "ui/ModUI.h"
#include "ui/Wheel.h"
#include "ui/NoisePanel.h"
#include "ui/OscPanel.h"
#include "ui/PresetBar.h"
#include "ui/SubCard.h"
#include "ui/TabBar.h"
#include "ui/VoicingPanel.h"

/** The whole UI at its design size. The editor scales it to the window. */
class AptumMainView final : public juce::Component, private juce::Timer
{
public:
    // Sized so a 14" laptop shows it at ~0.95 scale (was 2028 x 972 -> ~0.70)
    static constexpr int designWidth  = 1500;
    static constexpr int designHeight = 840;           // without the keyboard
    static constexpr int keyboardHeight = 110 + 18;   // optional keyboard row (+ gap)

    /** Current design height: grows when the keyboard is shown. */
    int getDesignHeight() const noexcept { return designHeight + (keysToggle.getToggleState() ? keyboardHeight : 0); }
    std::function<void()> onDesignHeightChanged;
    std::function<void (bool dark)> onThemeChanged;

    int getPage() const { return pageTabs.getSelected(); }
    void setPage (int page) { pageTabs.setSelected (page); showPage (page); }   // dark-mode toggle clicked

    enum Page { PageSynth, PageMod, PageFx };

    explicit AptumMainView (AptumAudioProcessor&);
    ~AptumMainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;   // refreshes knob modulation rings

    void showOsc (int index);
    void showEnv (int index);
    void showLfo (int index);
    void showSources (int index);       // 0 = subs, 1 = noise
    void showPage (int page);           // what fills the upper row; filters + env always stay
    void drawSectionTitle (juce::Graphics&, juce::Rectangle<int> panel, const juce::String& title,
                           const juce::String& subtitle, juce::Colour accent) const;

    // Drag a source title onto a knob
    void sourceDragged (int source, const juce::MouseEvent&);
    void sourceDropped (int source, const juce::MouseEvent&);
    aptum::Knob* knobAt (juce::Point<float> posInView);
    void assignRoute (int source, int dest);
    void collectKnobs (juce::Component&);

    AptumAudioProcessor& processor;

    aptum::SubCard sub1Card, sub2Card;
    aptum::NoisePanel noisePanel1, noisePanel2;
    aptum::VoicingPanel voicingPanel;
    aptum::PresetBar presetBar;
    aptum::MacroPanel macroPanel;

    aptum::TabBar oscTabs, envTabs, lfoTabs, sourceTabs;
    std::array<std::unique_ptr<aptum::OscPanel>, aptum::numOscs> oscPanels;
    std::array<std::unique_ptr<aptum::EnvPanel>, aptum::numEnvs> envPanels;
    std::array<std::unique_ptr<aptum::LfoPanel>, aptum::numLfos> lfoPanels;
    aptum::ModSourceHandle envHandle, lfoHandle;

    std::array<std::unique_ptr<aptum::FilterCard>, aptum::numFilters> filterCards;
    aptum::ModelSelector routingSelector;
    juce::Rectangle<int> routingLabelArea;

    aptum::ModMatrixPanel matrix;
    aptum::ArpPanel arpPanel;

    aptum::FxPanel fxPanel;
    aptum::TabBar pageTabs;   // SYNTH / MOD / FX
    juce::ToggleButton keysToggle, darkToggle;

    aptum::Knob master;
    juce::MidiKeyboardComponent keyboard;
    aptum::Wheel pitchWheel { true, aptum::theme::pitch }, modWheel { false, aptum::theme::sine };
    aptum::ModSourceHandle modHandle { aptum::theme::sine };
    juce::Slider bendUpSlider, bendDownSlider;   // pitch wheel range in semitones (0..36)
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bendUpAttach, bendDownAttach;
    aptum::WireOverlay wires;
    juce::TooltipWindow tooltips { this, 700 };

    std::vector<std::pair<aptum::Knob*, int>> knobDests;   // every modulatable knob and its destination

    juce::String tagline;   // picked once per editor, shown under "GARGOYLE" in the header

    juce::Rectangle<int> headerArea, macroArea, sourcesArea, oscArea, envArea, lfoArea, filterPanel, matrixArea, arpArea, fxArea, keyboardPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AptumMainView)
};

class AptumAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit AptumAudioProcessorEditor (AptumAudioProcessor&);
    ~AptumAudioProcessorEditor() override;

    void resized() override;

    /** Tests turn this off so the saved user preference doesn't change the snapshot. */
    static inline bool followSavedTheme = true;

    static bool loadDarkPreference();
    static void saveDarkPreference (bool dark);

private:
    void updateConstraints();
    void buildView();
    void applyTheme (bool dark);   // limits + aspect ratio for the current design height

    AptumAudioProcessor& processorRef;
    bool restoringSize = true;   // ignore resizes from construction until the saved size is applied
    aptum::AptumLookAndFeel lookAndFeel;
    std::unique_ptr<AptumMainView> view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AptumAudioProcessorEditor)
};
