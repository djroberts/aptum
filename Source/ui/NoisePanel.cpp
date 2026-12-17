#include "NoisePanel.h"
#include "Theme.h"
#include "../Parameters.h"

namespace aptum
{

namespace
{
    constexpr int titleHeight = 40;
}

NoisePanel::NoisePanel (juce::AudioProcessorValueTreeState& s, int noiseIndex, juce::Colour accent)
    : type        (s, ParamIDs::noise[noiseIndex].type, accent, "Noise colour: white, pink or arcade (C64 SID LFSR)"),
      envSelector (s, ParamIDs::noise[noiseIndex].env, accent, "Amp envelope"),
      outSelector (s, ParamIDs::noise[noiseIndex].out, accent, "Output: filter 1 / 2 / 3 or direct out"),
      tone  (s, ParamIDs::noise[noiseIndex].tone,  "Tone",  accent),
      key   (s, ParamIDs::noise[noiseIndex].key,   "Key",   accent),
      rate  (s, ParamIDs::noise[noiseIndex].rate,  "Rate",  accent),
      level (s, ParamIDs::noise[noiseIndex].level, "Level", accent),
      pan   (s, ParamIDs::noise[noiseIndex].pan,   "Pan",   accent)
{
    toggle.setColour (juce::ToggleButton::tickColourId, accent);
    toggle.setTooltip ("Noise on / off");
    toggle.onStateChange = [this] { updateLook(); };

    for (auto* c : std::initializer_list<juce::Component*> { &toggle, &type, &envSelector, &outSelector, &tone, &key, &rate, &level, &pan })
        addAndMakeVisible (c);

    toggleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::noise[noiseIndex].on, toggle);
    updateLook();
}

void NoisePanel::updateLook()
{
    const float alpha = toggle.getToggleState() ? 1.0f : theme::disabledAlpha;
    for (auto* c : std::initializer_list<juce::Component*> { &type, &envSelector, &outSelector, &tone, &key, &rate, &level, &pan })
        c->setAlpha (alpha);
}

void NoisePanel::paint (juce::Graphics& g)
{
    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    g.drawText ("TYPE", typeLabel, juce::Justification::centredLeft);
    g.drawText ("AMP ENV", envLabel, juce::Justification::centredLeft);
    g.drawText ("OUT", outLabel, juce::Justification::centredLeft);
}

void NoisePanel::resized()
{
    auto b = getLocalBounds().reduced (18, 0);
    auto titleRow = b.removeFromTop (titleHeight);
    toggle.setBounds (titleRow.removeFromRight (40).withSizeKeepingCentre (40, 20).translated (0, 2));
    b.removeFromBottom (14);

    auto row = [&b] (juce::Rectangle<int>& label, ModelSelector& sel)
    {
        auto r = b.removeFromTop (24);
        label = r.removeFromLeft (64);
        sel.setBounds (r);
        b.removeFromTop (10);
    };
    b.removeFromTop (6);
    row (typeLabel, type);
    row (envLabel, envSelector);
    row (outLabel, outSelector);
    b.removeFromTop (8);

    const int knobH = juce::jmin (110, (b.getHeight() - 8) / 2);
    auto knobRow = [&b, knobH] (std::initializer_list<Knob*> knobs, int columns)
    {
        auto r = b.removeFromTop (knobH);
        const int w = r.getWidth() / columns;
        r = r.withSizeKeepingCentre (w * (int) knobs.size(), knobH);   // fewer knobs than columns: centred
        for (auto* k : knobs)
            k->setBounds (r.removeFromLeft (w).reduced (2, 0));
        b.removeFromTop (8);
    };
    knobRow ({ &tone, &key, &rate }, 3);
    knobRow ({ &level, &pan }, 3);
}

} // namespace aptum
