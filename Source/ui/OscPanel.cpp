#include "OscPanel.h"
#include "Theme.h"
#include "../Parameters.h"

namespace aptum
{

namespace
{
    constexpr int titleHeight = 40;
}

OscPanel::OscPanel (juce::AudioProcessorValueTreeState& s, int o, WaveDisplay::BankGetter getBank, juce::Colour accent)
    : waveDisplay (s, o, std::move (getBank)),
      sawCard   (s, WaveSaw,   "Saw",   ParamIDs::oscID (o, "saw_on"),   ParamIDs::oscID (o, "saw_level"),   ParamIDs::oscID (o, "saw_phase"),   {}, {}, theme::saw),
      pulseCard (s, WavePulse, "Pulse", ParamIDs::oscID (o, "pulse_on"), ParamIDs::oscID (o, "pulse_level"), ParamIDs::oscID (o, "pulse_phase"), ParamIDs::oscID (o, "pulse_width"), "Width", theme::pulse),
      sineCard  (s, WaveSine,  "Sine",  ParamIDs::oscID (o, "sine_on"),  ParamIDs::oscID (o, "sine_level"),  ParamIDs::oscID (o, "sine_phase"),  {}, {}, theme::sine),
      triCard   (s, WaveTri,   "Tri",   ParamIDs::oscID (o, "tri_on"),   ParamIDs::oscID (o, "tri_level"),   ParamIDs::oscID (o, "tri_phase"),   {}, {}, theme::tri),
      model       (s, ParamIDs::oscID (o, "model"), accent),
      envSelector (s, ParamIDs::oscID (o, "env"), accent, "Amp envelope"),
      outSelector (s, ParamIDs::oscID (o, "out"), accent, "Output: filter 1 / 2 / 3 or direct out"),
      unison (s, ParamIDs::oscID (o, "unison"), "Unison", theme::unison),
      detune (s, ParamIDs::oscID (o, "detune"), "Detune", theme::unison),
      spread (s, ParamIDs::oscID (o, "spread"), "Spread", theme::unison),
      pan    (s, ParamIDs::oscID (o, "pan"),    "Pan",    theme::unison),
      octave (s, ParamIDs::oscID (o, "octave"), "Octave", theme::pitch),
      semi   (s, ParamIDs::oscID (o, "semi"),   "Semi",   theme::pitch),
      fine   (s, ParamIDs::oscID (o, "fine"),   "Fine",   theme::pitch),
      drift  (s, ParamIDs::oscID (o, "drift"),  "Drift",  theme::drift),
      level  (s, ParamIDs::oscID (o, "level"),  "Level",  theme::master)
{
    for (auto* c : std::initializer_list<juce::Component*> {
             &waveDisplay, &sawCard, &pulseCard, &sineCard, &triCard, &model, &envSelector, &outSelector,
             &unison, &detune, &spread, &pan, &octave, &semi, &fine, &drift, &level })
        addAndMakeVisible (c);
}

void OscPanel::paint (juce::Graphics& g)
{
    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    g.drawText ("MODEL", modelLabel, juce::Justification::centredRight);
    g.drawText ("AMP ENV", envLabel, juce::Justification::centredRight);
    g.drawText ("OUT", outLabel, juce::Justification::centredRight);

    // Divider above the global row
    g.setColour (theme::panelBorder);
    g.drawHorizontalLine (getDividerY(), 18.0f, (float) getWidth() - 18.0f);
}

void OscPanel::resized()
{
    auto b = getLocalBounds().reduced (18, 0);
    auto titleRow = b.removeFromTop (titleHeight);
    model.setBounds (titleRow.removeFromRight (130).withSizeKeepingCentre (130, 24).translated (0, 2));
    titleRow.removeFromRight (8);
    modelLabel = titleRow.removeFromRight (50).withSizeKeepingCentre (46, 24).translated (0, 2);
    titleRow.removeFromRight (8);
    outSelector.setBounds (titleRow.removeFromRight (86).withSizeKeepingCentre (86, 24).translated (0, 2));
    titleRow.removeFromRight (8);
    outLabel = titleRow.removeFromRight (30).withSizeKeepingCentre (28, 24).translated (0, 2);
    titleRow.removeFromRight (8);
    envSelector.setBounds (titleRow.removeFromRight (74).withSizeKeepingCentre (74, 24).translated (0, 2));
    titleRow.removeFromRight (8);
    envLabel = titleRow.removeFromRight (56).withSizeKeepingCentre (54, 24).translated (0, 2);
    b.removeFromBottom (14);

    waveDisplay.setBounds (b.removeFromTop (120));
    b.removeFromTop (14);

    auto cards = b.removeFromTop (138);
    const int gap = 10;
    const int cardW = (cards.getWidth() - gap * 3) / 4;
    for (auto* card : { &sawCard, &pulseCard, &sineCard, &triCard })
    {
        card->setBounds (cards.removeFromLeft (cardW));
        cards.removeFromLeft (gap);
    }

    b.removeFromTop (18);
    auto row = b;
    const int knobW = row.getWidth() / 9;
    for (auto* k : { &unison, &detune, &spread, &pan, &octave, &semi, &fine, &drift, &level })
        k->setBounds (row.removeFromLeft (knobW).reduced (4, 0));
}

} // namespace aptum
