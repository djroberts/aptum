#pragma once

#include "Knob.h"
#include "ModelSelector.h"
#include "WaveCard.h"
#include "WaveDisplay.h"

namespace aptum
{

/** Everything inside one oscillator tab: wave preview, four wave cards, analog model + amp env
    choice, and the global knobs. Fills the whole OSC panel (including the title row, whose
    left side the editor paints and overlays with the tab strip). */
class OscPanel final : public juce::Component
{
public:
    OscPanel (juce::AudioProcessorValueTreeState& state, ModContext& modContext, int oscIndex, WaveDisplay::BankGetter getBank, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

    int getDividerY() const noexcept { return unison.getY() - 8; }

private:
    WaveDisplay waveDisplay;
    WaveCard sawCard, pulseCard, sineCard, triCard;
    ModelSelector model, envSelector, outSelector;
    Knob unison, detune, spread, pan, octave, semi, fine, drift, level;

    // Osc 2 only: link from Osc 3 (hard sync + cross mod), a card beside the wave display
    struct LinkCard final : public juce::Component
    {
        LinkCard (juce::AudioProcessorValueTreeState&);
        void paint (juce::Graphics&) override;
        void resized() override;

        juce::ToggleButton sync;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttachment;
        Knob xmod;
    };
    std::unique_ptr<LinkCard> link;

    juce::Rectangle<int> modelLabel, envLabel, outLabel;
};

} // namespace aptum
