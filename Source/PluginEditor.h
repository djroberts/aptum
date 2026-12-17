#pragma once

#include "PluginProcessor.h"
#include "ui/AptumLookAndFeel.h"
#include "ui/ArpPanel.h"
#include "ui/EnvPanel.h"
#include "ui/FilterCard.h"
#include "ui/FxPanel.h"
#include "ui/Knob.h"
#include "ui/LfoPanel.h"
#include "ui/ModelSelector.h"
#include "ui/ModUI.h"
#include "ui/NoisePanel.h"
#include "ui/OscPanel.h"
#include "ui/SubCard.h"
#include "ui/TabBar.h"
#include "ui/VoicingPanel.h"

/** The whole UI at its design size. The editor scales it to the window. */
class AptumMainView final : public juce::Component, private juce::Timer
{
public:
    static constexpr int designWidth  = 2028;
    static constexpr int designHeight = 972;

    explicit AptumMainView (AptumAudioProcessor&);
    ~AptumMainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;   // refreshes knob modulation rings

    void showOsc (int index);
    void showEnv (int index);
    void showLfo (int index);
    void showMatrixOrArp (int index);   // 0 = mod matrix, 1 = arpeggiator
    void showFx (bool show);            // FX rack in place of the second row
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
    aptum::NoisePanel noisePanel;
    aptum::VoicingPanel voicingPanel;

    aptum::TabBar oscTabs, envTabs, lfoTabs;
    std::array<std::unique_ptr<aptum::OscPanel>, aptum::numOscs> oscPanels;
    std::array<std::unique_ptr<aptum::EnvPanel>, aptum::numEnvs> envPanels;
    std::array<std::unique_ptr<aptum::LfoPanel>, aptum::numLfos> lfoPanels;
    aptum::ModSourceHandle envHandle, lfoHandle;

    std::array<std::unique_ptr<aptum::FilterCard>, aptum::numFilters> filterCards;
    aptum::ModelSelector routingSelector;
    juce::Rectangle<int> routingLabelArea;

    aptum::ModMatrixPanel matrix;
    aptum::ArpPanel arpPanel;
    aptum::TabBar matrixTabs;

    aptum::FxPanel fxPanel;
    aptum::FxToggle fxToggle;

    aptum::Knob master;
    juce::MidiKeyboardComponent keyboard;
    aptum::WireOverlay wires;
    juce::TooltipWindow tooltips { this, 700 };

    std::vector<std::pair<aptum::Knob*, int>> knobDests;   // every modulatable knob and its destination

    juce::Rectangle<int> headerArea, subPanel, noiseArea, oscArea, envArea, lfoArea, filterPanel, voicingArea, matrixArea, fxArea, keyboardPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AptumMainView)
};

class AptumAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit AptumAudioProcessorEditor (AptumAudioProcessor&);
    ~AptumAudioProcessorEditor() override;

    void resized() override;

private:
    AptumAudioProcessor& processorRef;
    bool restoringSize = true;   // ignore resizes from construction until the saved size is applied
    aptum::AptumLookAndFeel lookAndFeel;
    AptumMainView view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AptumAudioProcessorEditor)
};
