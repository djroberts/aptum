#include "WaveCard.h"
#include "Theme.h"

namespace aptum
{

WaveCard::WaveCard (juce::AudioProcessorValueTreeState& state, Wave w, const juce::String& n,
                    const juce::String& onID, const juce::String& levelID, const juce::String& phaseID,
                    const juce::String& extraID, const juce::String& extraName, juce::Colour c)
    : wave (w), name (n), accent (c), level (state, levelID, "Level", c), phase (state, phaseID, "Phase", c)
{
    addAndMakeVisible (phase);

    toggle.setColour (juce::ToggleButton::tickColourId, accent);
    toggle.onStateChange = [this] { updateEnabledLook(); };
    addAndMakeVisible (toggle);
    toggleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, onID, toggle);

    addAndMakeVisible (level);

    if (extraID.isNotEmpty())
    {
        extra = std::make_unique<Knob> (state, extraID, extraName, accent);
        addAndMakeVisible (*extra);
    }

    updateEnabledLook();
}

void WaveCard::updateEnabledLook()
{
    const float alpha = toggle.getToggleState() ? 1.0f : theme::disabledAlpha;
    level.setAlpha (alpha);
    phase.setAlpha (alpha);
    if (extra != nullptr)
        extra->setAlpha (alpha);
    repaint();
}

void WaveCard::drawIcon (juce::Graphics& g, juce::Rectangle<float> r) const
{
    juce::Path p;
    const float l = r.getX(), t = r.getY(), w = r.getWidth(), h = r.getHeight();
    const float mid = r.getCentreY();

    switch (wave)
    {
        case WaveSaw:
            p.startNewSubPath (l, r.getBottom());
            p.lineTo (l + w * 0.5f, t);
            p.lineTo (l + w * 0.5f, r.getBottom());
            p.lineTo (r.getRight(), t);
            break;
        case WavePulse:
            p.startNewSubPath (l, r.getBottom());
            p.lineTo (l, t);
            p.lineTo (l + w * 0.35f, t);
            p.lineTo (l + w * 0.35f, r.getBottom());
            p.lineTo (l + w * 0.7f, r.getBottom());
            p.lineTo (l + w * 0.7f, t);
            p.lineTo (r.getRight(), t);
            break;
        case WaveSine:
            for (int i = 0; i <= 32; ++i)
            {
                const float x = l + w * (float) i / 32.0f;
                const float y = mid - std::sin (juce::MathConstants<float>::twoPi * (float) i / 32.0f) * h * 0.5f;
                i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
            }
            break;
        case WaveTri:
            p.startNewSubPath (l, mid);
            p.lineTo (l + w * 0.25f, t);
            p.lineTo (l + w * 0.75f, r.getBottom());
            p.lineTo (r.getRight(), mid);
            break;
        case NumWaves:
        default: break;
    }

    g.strokePath (p, { 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
}

void WaveCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = toggle.getToggleState();

    // Card body, tinted when active
    g.setColour (on ? accent.withAlpha (0.06f) : theme::grid.withAlpha (0.5f));
    g.fillRoundedRectangle (b, 12.0f);
    g.setColour (on ? accent.withAlpha (0.35f) : theme::panelBorder);
    g.drawRoundedRectangle (b, 12.0f, 1.2f);

    // Header: icon + name
    auto header = b.reduced (12.0f, 0.0f).removeFromTop (34.0f);
    auto icon = header.removeFromLeft (22.0f).withSizeKeepingCentre (22.0f, 12.0f);
    g.setColour (on ? accent : theme::textMuted);
    drawIcon (g, icon);

    header.removeFromLeft (8.0f);
    g.setColour (on ? theme::textStrong : theme::textMuted);
    g.setFont (theme::font (13.0f, true));
    g.drawText (name.toUpperCase(), header, juce::Justification::centredLeft);
}

void WaveCard::resized()
{
    auto b = getLocalBounds().reduced (10, 0);
    auto header = b.removeFromTop (34);
    toggle.setBounds (header.removeFromRight (40).withSizeKeepingCentre (40, 20));

    b.removeFromBottom (8);

    std::vector<Knob*> knobs { &level };
    if (extra != nullptr)
        knobs.push_back (extra.get());
    knobs.push_back (&phase);

    const int w = b.getWidth() / (int) knobs.size();
    for (auto* k : knobs)
        k->setBounds (b.removeFromLeft (w));
}

} // namespace aptum
