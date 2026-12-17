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
    if (isCompact())
    {
        // Soft pill holding the strip, thin dividers between the groups
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (theme::panelBorder);
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
        for (auto x : dividers)
            g.drawVerticalLine (x, r.getY() + 9.0f, r.getBottom() - 9.0f);
    }

    g.setColour (theme::textMuted);
    g.setFont (theme::font (11.5f, true));
    g.drawText ("MODE", modeLabel, juce::Justification::centredLeft);
    if (isCompact())
        g.drawText ("GLIDE", glideLabel, juce::Justification::centredLeft);
}

void VoicingPanel::resized()
{
    const bool compact = isCompact();
    glide.label.setVisible (! compact);
    glide.slider.setTextBoxStyle (compact ? juce::Slider::TextBoxRight : juce::Slider::TextBoxBelow, false, compact ? 54 : 72, 16);
    glideLabel = {};
    dividers.clear();

    if (compact)
    {
        // Strip (header):  MODE [Poly v]  |  GLIDE (o) 80 ms  |  Always [ ]
        auto b = getLocalBounds().reduced (16, 0);
        modeLabel = b.removeFromLeft (44);
        mode.setBounds (b.removeFromLeft (96).withSizeKeepingCentre (96, 24));
        b.removeFromLeft (14);
        dividers.push_back (b.getX());
        b.removeFromLeft (14);

        glideLabel = b.removeFromLeft (46);
        auto knob = b.removeFromLeft (34 + 54);
        glide.setBounds (knob.withTrimmedTop (-14).reduced (0, 2));   // label row (hidden) sits above the strip
        b.removeFromLeft (10);
        dividers.push_back (b.getX());
        b.removeFromLeft (14);

        always.setBounds (b.removeFromLeft (84).withSizeKeepingCentre (84, 24));
        return;
    }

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
