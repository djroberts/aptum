#include "ModUI.h"
#include "Theme.h"
#include "../Parameters.h"
#include "../dsp/ModMatrix.h"

namespace aptum
{

juce::Colour modSourceColour (int s)
{
    if (s >= SrcEnv1 && s <= SrcEnv4) return theme::env;
    if (s >= SrcLfo1 && s <= SrcLfo4) return theme::lfo;
    switch (s)
    {
        case SrcVelocity:   return theme::saw;
        case SrcNote:       return theme::pulse;
        case SrcModWheel:   return theme::sine;
        case SrcAftertouch: return theme::tri;
        case SrcPitchBend:  return theme::unison;
        case SrcRandom:     return theme::drift;
        default:            return theme::textMuted;
    }
}

//==============================================================================
ModSourceHandle::ModSourceHandle (juce::Colour c) : accent (c)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag onto any knob to modulate it");
}

void ModSourceHandle::setSource (int s, const juce::String& t)
{
    source = s;
    text = t;
    repaint();
}

void ModSourceHandle::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const bool hot = isMouseOver() || dragging;

    if (hot)
    {
        g.setColour (accent.withAlpha (0.10f));
        g.fillRoundedRectangle (b.reduced (0.0f, 6.0f), 8.0f);
    }

    auto row = b.reduced (6.0f, 0.0f);
    auto dot = row.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 10.0f);
    g.setColour (accent);
    g.fillEllipse (dot);
    // Ring around the dot hints "this is a socket you can pull a cable from"
    g.setColour (accent.withAlpha (hot ? 0.5f : 0.25f));
    g.drawEllipse (dot.expanded (3.0f), 1.4f);

    row.removeFromLeft (10.0f);
    g.setColour (theme::textStrong);
    g.setFont (theme::font (15.0f, true));
    g.drawText (text, row, juce::Justification::centredLeft);

    // Grip dots on the right
    auto grip = row.removeFromRight (10.0f).withSizeKeepingCentre (8.0f, 12.0f);
    g.setColour (hot ? accent : theme::textMuted.withAlpha (0.7f));
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 2; ++x)
            g.fillEllipse (grip.getX() + (float) x * 5.0f, grip.getY() + (float) y * 5.0f, 2.4f, 2.4f);
}

void ModSourceHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging && e.getDistanceFromDragStart() < 4)
        return;
    dragging = true;
    if (onDrag) onDrag (source, e);
}

void ModSourceHandle::mouseUp (const juce::MouseEvent& e)
{
    if (dragging && onDrop)
        onDrop (source, e);
    dragging = false;
    repaint();
}

//==============================================================================
void WireOverlay::show (juce::Point<float> from, juce::Point<float> to, juce::Colour c,
                        juce::Rectangle<float> t, const juce::String& name)
{
    active = true;
    start = from; end = to; colour = c; target = t; targetName = name;
    repaint();
}

void WireOverlay::hide()
{
    active = false;
    repaint();
}

void WireOverlay::paint (juce::Graphics& g)
{
    if (! active)
        return;

    if (! target.isEmpty())
    {
        g.setColour (colour.withAlpha (0.12f));
        g.fillEllipse (target.expanded (6.0f));
        g.setColour (colour);
        g.drawEllipse (target.expanded (6.0f), 2.0f);
    }

    // Cable with a little gravity sag
    const float sag = juce::jmin (70.0f, 20.0f + 0.1f * start.getDistanceFrom (end));
    juce::Path cable;
    cable.startNewSubPath (start);
    cable.cubicTo (start.translated (0.0f, sag), end.translated (0.0f, sag), end);

    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.strokePath (cable, { 6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    g.setColour (colour);
    g.strokePath (cable, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });

    for (auto p : { start, end })
    {
        auto plug = juce::Rectangle<float> (11.0f, 11.0f).withCentre (p);
        g.setColour (juce::Colours::white);
        g.fillEllipse (plug);
        g.setColour (colour);
        g.drawEllipse (plug, 2.4f);
    }

    if (targetName.isNotEmpty())
    {
        const auto font = theme::font (11.5f, true);
        const float w = juce::GlyphArrangement::getStringWidth (font, targetName) + 18.0f;
        auto tag = juce::Rectangle<float> (w, 22.0f).withCentre (end.translated (0.0f, -24.0f));
        g.setColour (colour);
        g.fillRoundedRectangle (tag, 11.0f);
        g.setColour (juce::Colours::white);
        g.setFont (font);
        g.drawText (targetName, tag, juce::Justification::centred);
    }
}

//==============================================================================
PillToggle::PillToggle (const juce::String& text, juce::Colour c)
    : juce::Button (text), accent (c)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PillToggle::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    g.setColour (on ? accent : (highlighted ? theme::panelBorder : theme::track));
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (on ? juce::Colours::white : theme::textMuted);
    g.setFont (theme::font (12.0f, true));
    g.drawText (getButtonText(), b, juce::Justification::centred);
}

//==============================================================================
BipolarBar::BipolarBar (juce::RangedAudioParameter& p, juce::Colour c)
    : accent (c),
      attachment (p, [this] (float v) { value = v; repaint(); })
{
    attachment.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void BipolarBar::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f, 3.0f);
    g.setColour (theme::track);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);

    const float mid = b.getCentreX();
    const float x = mid + value * b.getWidth() * 0.5f;
    auto fill = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (mid, x), b.getY(), juce::jmax (mid, x), b.getBottom());
    g.setColour (accent.withAlpha (0.85f));
    g.fillRoundedRectangle (fill, juce::jmin (b.getHeight() * 0.5f, fill.getWidth() * 0.5f));

    g.setColour (theme::textMuted.withAlpha (0.6f));
    g.fillRect (mid - 0.5f, b.getY() - 2.0f, 1.0f, b.getHeight() + 4.0f);

    const int pct = juce::roundToInt (value * 100.0f);
    g.setColour (theme::textStrong);
    g.setFont (theme::font (11.0f, true));
    g.drawText ((pct > 0 ? "+" : "") + juce::String (pct) + " %", b, juce::Justification::centred);
}

void BipolarBar::mouseDown (const juce::MouseEvent&)
{
    dragStart = value;
    attachment.beginGesture();
}

void BipolarBar::mouseDrag (const juce::MouseEvent& e)
{
    const float sensitivity = e.mods.isShiftDown() ? 0.2f : 1.0f;
    const float v = juce::jlimit (-1.0f, 1.0f, dragStart + 2.0f * sensitivity * (float) e.getDistanceFromDragStartX() / (float) juce::jmax (1, getWidth()));
    attachment.setValueAsPartOfGesture (v);
}

void BipolarBar::mouseUp (const juce::MouseEvent&)
{
    attachment.endGesture();
}

void BipolarBar::mouseDoubleClick (const juce::MouseEvent&)
{
    attachment.setValueAsCompleteGesture (0.0f);
}

void BipolarBar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    attachment.setValueAsCompleteGesture (juce::jlimit (-1.0f, 1.0f, value + (w.deltaY > 0 ? 0.01f : -0.01f)));
}

//==============================================================================
ModRow::ModRow (juce::AudioProcessorValueTreeState& s, int index)
    : state (s), slot (index),
      sourceAttachment (*s.getParameter (ParamIDs::modID (index, "src")), [this] (float v)
      {
          source = juce::roundToInt (v);
          sourceBox.setSelectedId (source + 1, juce::dontSendNotification);
          updateLook();
      }),
      destAttachment (*s.getParameter (ParamIDs::modID (index, "dst")), [this] (float v)
      {
          dest = juce::roundToInt (v);
          destBox.setSelectedId (dest + 1, juce::dontSendNotification);
          updateLook();
      }),
      amount (*s.getParameter (ParamIDs::modID (index, "amt")), theme::textMuted),
      bipolar (juce::String::fromUTF8 ("\xc2\xb1"), theme::textMuted)
{
    // Sources
    const auto sources = modSourceNames();
    for (int i = 0; i < sources.size(); ++i)
        sourceBox.addItem (i == 0 ? juce::String::fromUTF8 ("\xe2\x80\x94") : sources[i], i + 1);
    sourceBox.onChange = [this] { sourceAttachment.setValueAsCompleteGesture ((float) (sourceBox.getSelectedId() - 1)); };

    // Destinations, grouped into sub-menus per section
    auto* root = destBox.getRootMenu();
    root->addItem (1, juce::String::fromUTF8 ("\xe2\x80\x94"));
    const auto& dests = modDestinations();
    juce::String group;
    juce::PopupMenu sub;
    for (size_t d = 0; d <= dests.size(); ++d)
    {
        if (d == dests.size() || dests[d].group != group)
        {
            if (group.isNotEmpty())
                root->addSubMenu (group, sub);
            if (d == dests.size())
                break;
            group = dests[d].group;
            sub = {};
        }
        sub.addItem ((int) d + 2, dests[d].fullName());
    }
    destBox.onChange = [this] { destAttachment.setValueAsCompleteGesture ((float) (destBox.getSelectedId() - 1)); };

    sourceBox.setTooltip ("Modulation source");
    destBox.setTooltip ("Destination (or drag a source title onto a knob)");
    bipolar.setTooltip ("Bipolar: the source swings both ways around the knob position");
    clear.setButtonText (juce::String::fromUTF8 ("\xc3\x97"));
    clear.setTooltip ("Clear this slot");
    clear.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    clear.setColour (juce::TextButton::textColourOffId, theme::textMuted);
    clear.setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    clear.onClick = [this]
    {
        for (const char* key : { "src", "dst", "amt", "bipolar" })
        {
            auto* p = state.getParameter (ParamIDs::modID (slot, key));
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
    };

    for (auto* c : std::initializer_list<juce::Component*> { &sourceBox, &destBox, &amount, &bipolar, &clear })
        addAndMakeVisible (c);

    bipolarAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::modID (index, "bipolar"), bipolar);
    sourceAttachment.sendInitialUpdate();
    destAttachment.sendInitialUpdate();
}

void ModRow::updateLook()
{
    const auto c = modSourceColour (source);
    amount.setAccent (c);
    bipolar.setAccent (c);
    sourceBox.setColour (juce::ComboBox::focusedOutlineColourId, c);
    destBox.setColour (juce::ComboBox::focusedOutlineColourId, c);

    const float alpha = isUsed() ? 1.0f : 0.5f;
    for (auto* comp : std::initializer_list<juce::Component*> { &amount, &bipolar, &clear })
        comp->setAlpha (alpha);
    repaint();
}

void ModRow::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    if (isUsed())
    {
        g.setColour (modSourceColour (source).withAlpha (0.06f));
        g.fillRoundedRectangle (b.reduced (0.0f, 1.0f), 8.0f);
    }

    g.setColour (isUsed() ? modSourceColour (source) : theme::textMuted.withAlpha (0.6f));
    g.setFont (theme::font (11.0f, true));
    g.drawText (juce::String (slot + 1), b.removeFromLeft (24.0f), juce::Justification::centred);

    // Arrow between source and destination
    auto a = arrowArea.toFloat().withSizeKeepingCentre (10.0f, 8.0f);
    juce::Path arrow;
    arrow.addTriangle (a.getX(), a.getY(), a.getX(), a.getBottom(), a.getRight(), a.getCentreY());
    g.setColour (theme::textMuted);
    g.fillPath (arrow);
}

void ModRow::resized()
{
    auto b = getLocalBounds().reduced (0, 2);
    b.removeFromLeft (24);   // slot number
    clear.setBounds (b.removeFromRight (24));
    b.removeFromRight (4);
    bipolar.setBounds (b.removeFromRight (32).reduced (0, 1));
    b.removeFromRight (6);
    amount.setBounds (b.removeFromRight (juce::jmin (130, b.getWidth() / 3)));
    b.removeFromRight (8);

    const int srcW = (b.getWidth() - 18) * 2 / 5;
    sourceBox.setBounds (b.removeFromLeft (srcW));
    arrowArea = b.removeFromLeft (18);
    destBox.setBounds (b);
}

//==============================================================================
ModMatrixPanel::ModMatrixPanel (juce::AudioProcessorValueTreeState& s)
{
    for (int m = 0; m < numModSlots; ++m)
    {
        rows.push_back (std::make_unique<ModRow> (s, m));
        list.addAndMakeVisible (*rows.back());
    }
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);
}

void ModMatrixPanel::paint (juce::Graphics& g)
{
    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    auto h = header.toFloat();
    h.removeFromLeft (24.0f);
    const float w = h.getWidth();
    g.drawText ("SOURCE", h.withWidth (w * 0.3f), juce::Justification::centredLeft);
    g.drawText ("DESTINATION", h.withTrimmedLeft (w * 0.27f).withWidth (w * 0.4f), juce::Justification::centredLeft);
    g.drawText ("AMOUNT", h.withTrimmedRight (60.0f).removeFromRight (juce::jmin (130.0f, w / 3.0f)), juce::Justification::centred);
}

void ModMatrixPanel::resized()
{
    auto b = getLocalBounds();
    header = b.removeFromTop (18).withTrimmedRight (10);
    viewport.setBounds (b);

    constexpr int rowH = 30;
    list.setSize (b.getWidth() - 10, rowH * (int) rows.size());
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, (int) i * rowH, list.getWidth(), rowH);
}

void ModMatrixPanel::showSlot (int slot)
{
    if (slot < 0 || slot >= (int) rows.size())
        return;
    const auto r = rows[(size_t) slot]->getBounds();
    const int y = viewport.getViewPositionY();
    if (r.getY() < y)
        viewport.setViewPosition (0, r.getY());
    else if (r.getBottom() > y + viewport.getViewHeight())
        viewport.setViewPosition (0, r.getBottom() - viewport.getViewHeight());
}

} // namespace aptum
