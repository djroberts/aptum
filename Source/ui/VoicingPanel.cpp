#include "VoicingPanel.h"
#include "Theme.h"
#include "../Parameters.h"

namespace aptum
{

namespace
{
    constexpr int titleHeight = 40;
}

VoicingPanel::VoicingPanel (juce::AudioProcessorValueTreeState& s, juce::Colour accent)
    : mode  (s, ParamIDs::voiceMode, accent, "Poly: chords. Mono: one voice, overlapping notes glide and retrigger. "
                                             "Legato: polyphonic, but a note played while another is held doesn't retrigger envelopes / LFOs"),
      glide (s, ParamIDs::glideTime, "Glide", accent)
{
    always.setButtonText ("Always");
    always.setColour (juce::ToggleButton::tickColourId, accent);
    always.setTooltip ("Glide on every note, not only when notes overlap");

    for (auto* c : std::initializer_list<juce::Component*> { &mode, &glide, &always })
        addAndMakeVisible (c);

    alwaysAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::glideAlways, always);
}

void VoicingPanel::paint (juce::Graphics& g)
{
    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    g.drawText ("MODE", modeLabel, juce::Justification::centredLeft);
}

void VoicingPanel::resized()
{
    auto b = getLocalBounds().reduced (18, 0);
    b.removeFromTop (titleHeight + 6);
    b.removeFromBottom (14);

    auto row = b.removeFromTop (24);
    modeLabel = row.removeFromLeft (50);
    mode.setBounds (row);
    b.removeFromTop (10);

    auto bottom = b.removeFromBottom (24);
    always.setBounds (bottom);
    b.removeFromBottom (6);

    glide.setBounds (b.withSizeKeepingCentre (juce::jmin (b.getWidth(), 120), juce::jmin (b.getHeight(), 110)));
}

} // namespace aptum
