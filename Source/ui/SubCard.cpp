#include "SubCard.h"
#include "Theme.h"
#include "../Parameters.h"

namespace aptum
{

namespace
{
    void drawSubIcon (juce::Graphics& g, int wave, juce::Rectangle<float> r, float thickness)
    {
        juce::Path p;
        const float l = r.getX(), t = r.getY(), w = r.getWidth(), b = r.getBottom(), mid = r.getCentreY();

        switch (wave)
        {
            case SubSine:
                for (int i = 0; i <= 24; ++i)
                {
                    const float x = l + w * (float) i / 24.0f;
                    const float y = mid - std::sin (juce::MathConstants<float>::twoPi * (float) i / 24.0f) * r.getHeight() * 0.5f;
                    i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
                }
                break;
            case SubTri:
                p.startNewSubPath (l, mid);
                p.lineTo (l + w * 0.25f, t);
                p.lineTo (l + w * 0.75f, b);
                p.lineTo (r.getRight(), mid);
                break;
            case SubSaw:
                p.startNewSubPath (l, b);
                p.lineTo (l + w * 0.5f, t);
                p.lineTo (l + w * 0.5f, b);
                p.lineTo (r.getRight(), t);
                break;
            case SubPulse:
            default:
                p.startNewSubPath (l, b);
                p.lineTo (l, t);
                p.lineTo (l + w * 0.5f, t);
                p.lineTo (l + w * 0.5f, b);
                p.lineTo (r.getRight(), b);
                p.lineTo (r.getRight(), t);
                break;
        }

        g.strokePath (p, { thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
}

//==============================================================================
SubWaveSelector::SubWaveSelector (juce::RangedAudioParameter& param, juce::Colour c)
    : accent (c),
      attachment (param, [this] (float v)
      {
          selected = juce::jlimit (0, NumSubWaves - 1, juce::roundToInt (v));
          repaint();
          if (onChange) onChange();
      })
{
    attachment.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<float> SubWaveSelector::segment (int index) const
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    const float w = b.getWidth() / (float) NumSubWaves;
    return b.withX (b.getX() + w * (float) index).withWidth (w).reduced (2.0f);
}

void SubWaveSelector::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (theme::track);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);

    for (int i = 0; i < NumSubWaves; ++i)
    {
        auto seg = segment (i);
        const bool on = i == selected;

        if (on)
        {
            juce::Path pill;
            pill.addRoundedRectangle (seg, seg.getHeight() * 0.5f);
            juce::DropShadow (accent.withAlpha (0.35f), 6, { 0, 2 }).drawForPath (g, pill);
            g.setColour (accent);
            g.fillPath (pill);
        }

        g.setColour (on ? juce::Colours::white : theme::textMuted);
        drawSubIcon (g, i, seg.withSizeKeepingCentre (juce::jmin (22.0f, seg.getWidth() * 0.5f), seg.getHeight() * 0.4f), 1.8f);
    }
}

void SubWaveSelector::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < NumSubWaves; ++i)
        if (segment (i).contains (e.position))
        {
            attachment.setValueAsCompleteGesture ((float) i);
            return;
        }
}

//==============================================================================
SubCard::SubCard (juce::AudioProcessorValueTreeState& state, int subIndex, juce::Colour c)
    : title ("SUB " + juce::String (subIndex + 1)),
      accent (c),
      selector (*state.getParameter (ParamIDs::sub[subIndex].wave), c),
      model (state, ParamIDs::sub[subIndex].model, c),
      envSelector (state, ParamIDs::sub[subIndex].env, c, "Amp envelope"),
      outSelector (state, ParamIDs::sub[subIndex].out, c, "Output: filter 1 / 2 / 3 or direct out"),
      octave (state, ParamIDs::sub[subIndex].octave, "Octave", c),
      level (state, ParamIDs::sub[subIndex].level, "Level", c),
      width (state, ParamIDs::sub[subIndex].width, "Width", c),
      phase (state, ParamIDs::sub[subIndex].phase, "Phase", c),
      pan   (state, ParamIDs::sub[subIndex].pan,   "Pan",   c)
{
    toggle.setColour (juce::ToggleButton::tickColourId, accent);
    toggle.onStateChange = [this] { updateLook(); };
    selector.onChange = [this] { updateLook(); };

    for (auto* comp : std::initializer_list<juce::Component*> { &toggle, &model, &envSelector, &outSelector, &selector, &octave, &level, &width, &phase, &pan })
        addAndMakeVisible (comp);

    toggleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ParamIDs::sub[subIndex].on, toggle);
    updateLook();
}

void SubCard::updateLook()
{
    const bool on = toggle.getToggleState();
    const float alpha = on ? 1.0f : 0.45f;

    selector.setAlpha (alpha);
    model.setAlpha (alpha);
    envSelector.setAlpha (alpha);
    outSelector.setAlpha (alpha);
    octave.setAlpha (alpha);
    level.setAlpha (alpha);
    phase.setAlpha (alpha);
    pan.setAlpha (alpha);
    // Width only matters for the pulse wave
    width.setAlpha (selector.getSelected() == SubPulse ? alpha : alpha * 0.4f);
    repaint();
}

void SubCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = toggle.getToggleState();

    g.setColour (on ? accent.withAlpha (0.06f) : theme::grid.withAlpha (0.5f));
    g.fillRoundedRectangle (b, 12.0f);
    g.setColour (on ? accent.withAlpha (0.35f) : theme::panelBorder);
    g.drawRoundedRectangle (b, 12.0f, 1.2f);

    auto header = b.reduced (12.0f, 0.0f).removeFromTop (34.0f);
    g.setColour (on ? theme::textStrong : theme::textMuted);
    g.setFont (theme::font (13.0f, true));
    g.drawText (title, header, juce::Justification::centredLeft);

    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    g.drawText ("ENV", envLabelBounds, juce::Justification::centredLeft);
    g.drawText ("OUT", outLabelBounds, juce::Justification::centredLeft);
}

void SubCard::resized()
{
    auto b = getLocalBounds().reduced (10, 0);
    auto header = b.removeFromTop (34);
    toggle.setBounds (header.removeFromRight (40).withSizeKeepingCentre (40, 20));
    header.removeFromRight (6);
    header.removeFromLeft (52);   // title
    model.setBounds (header.withSizeKeepingCentre (header.getWidth(), 22));

    selector.setBounds (b.removeFromTop (28).reduced (2, 0));
    b.removeFromTop (6);

    auto envRow = b.removeFromTop (22).reduced (2, 0);
    const int half = envRow.getWidth() / 2;
    auto envHalf = envRow.removeFromLeft (half);
    envRow.removeFromLeft (8);
    envLabelBounds = envHalf.removeFromLeft (30);
    envSelector.setBounds (envHalf);
    outLabelBounds = envRow.removeFromLeft (30);
    outSelector.setBounds (envRow);
    b.removeFromTop (4);
    b.removeFromBottom (6);

    const int w = b.getWidth() / 5;
    octave.setBounds (b.removeFromLeft (w));
    level.setBounds (b.removeFromLeft (w));
    width.setBounds (b.removeFromLeft (w));
    phase.setBounds (b.removeFromLeft (w));
    pan.setBounds (b);
}

} // namespace aptum
