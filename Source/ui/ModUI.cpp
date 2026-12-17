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
    if (s >= SrcMacro1 && s <= SrcMacro4) return theme::macro;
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
    g.setFont (theme::font (fontHeight, true));
    g.drawFittedText (text, row.toNearestInt().withTrimmedRight (12), juce::Justification::centredLeft, 1, 0.8f);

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
        // Light the control up: a soft, feathered glow with a gentle tint (no hard outline)
        const float corner = 8.0f;
        for (int i = 6; i >= 1; --i)
        {
            g.setColour (colour.withAlpha (0.035f));
            g.fillRoundedRectangle (target.expanded ((float) i * 2.0f), corner + (float) i * 2.0f);
        }
        g.setColour (colour.withAlpha (0.22f));
        g.fillRoundedRectangle (target.expanded (2.0f), corner);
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
PolarityToggle::PolarityToggle() : juce::Button ("bipolar"), accent (theme::textMuted)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PolarityToggle::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
    const bool on = getToggleState();

    if (on)
    {
        g.setColour (accent.withAlpha (down ? 0.24f : highlighted ? 0.18f : 0.12f));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (accent.withAlpha (0.35f));
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
    }
    else if (highlighted || down)
    {
        g.setColour (theme::track);
        g.fillRoundedRectangle (b, 6.0f);
    }

    // Icon: a short axis with a tick at the knob position and arrows in the swing direction(s).
    //   unipolar  |-->      bipolar  <--|-->
    const auto icon = b.withSizeKeepingCentre (16.0f, 8.0f);
    const float y = icon.getCentreY(), l = icon.getX(), r = icon.getRight();
    const float zero = on ? icon.getCentreX() : l;
    const float head = 3.0f;

    juce::Path p;
    p.startNewSubPath (on ? l : zero, y);
    p.lineTo (r, y);
    p.startNewSubPath (r - head, y - head);  p.lineTo (r, y);  p.lineTo (r - head, y + head);
    if (on)
    {
        p.startNewSubPath (l + head, y - head);  p.lineTo (l, y);  p.lineTo (l + head, y + head);
    }
    p.startNewSubPath (zero, icon.getY());
    p.lineTo (zero, icon.getBottom());

    g.setColour (on ? accent : (highlighted ? theme::textStrong.withAlpha (0.7f) : theme::textMuted));
    g.strokePath (p, { 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
}

//==============================================================================
SlotCheckBox::SlotCheckBox() : juce::Button ("on"), accent (theme::textMuted)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SlotCheckBox::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto box = getLocalBounds().toFloat().withSizeKeepingCentre (15.0f, 15.0f);
    if (down)
        box = box.reduced (0.5f);
    const bool on = getToggleState();
    const float radius = 4.0f;

    if (on)
    {
        g.setColour (highlighted ? accent.brighter (0.1f) : accent);
        g.fillRoundedRectangle (box, radius);

        const auto c = box.reduced (3.5f, 4.0f);
        juce::Path tick;
        tick.startNewSubPath (c.getX(), c.getCentreY() + 0.5f);
        tick.lineTo (c.getX() + c.getWidth() * 0.38f, c.getBottom());
        tick.lineTo (c.getRight(), c.getY());
        g.setColour (juce::Colours::white);
        g.strokePath (tick, { 1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    else
    {
        g.setColour (juce::Colours::white);
        g.fillRoundedRectangle (box, radius);
        g.setColour (highlighted ? accent : theme::panelBorder.darker (0.15f));
        g.drawRoundedRectangle (box.reduced (0.7f), radius, 1.4f);
    }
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
    const float radius = 6.0f;
    const bool hot = isMouseOver() || isMouseButtonDown();

    juce::Path trackShape;
    trackShape.addRoundedRectangle (b, radius);
    g.setColour (hot ? theme::track.darker (0.04f) : theme::track);
    g.fillPath (trackShape);

    // Fill grows out of the centre: square edge at zero, rounded edge at the tip.
    const float mid = b.getCentreX();
    const float x = mid + value * b.getWidth() * 0.5f;
    const auto fill = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (mid, x), b.getY(), juce::jmax (mid, x), b.getBottom());
    const bool positive = x >= mid;

    // Bipolar: the source also swings the other way - show that half as a ghost
    if (mirrored && fill.getWidth() > 0.0f)
    {
        const auto ghost = fill.withX (2.0f * mid - fill.getRight());
        const float r = juce::jmin (radius, ghost.getWidth());
        juce::Path ghostShape;
        ghostShape.addRoundedRectangle (ghost.getX(), ghost.getY(), ghost.getWidth(), ghost.getHeight(), r, r,
                                        positive, ! positive, positive, ! positive);
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (trackShape);
        g.setColour (accent.withAlpha (0.28f));
        g.fillPath (ghostShape);
    }

    if (fill.getWidth() > 0.0f)
    {
        const float r = juce::jmin (radius, fill.getWidth());
        juce::Path fillShape;
        fillShape.addRoundedRectangle (fill.getX(), fill.getY(), fill.getWidth(), fill.getHeight(), r, r,
                                       ! positive, positive, ! positive, positive);
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (trackShape);
        g.setColour (accent);
        g.fillPath (fillShape);
    }

    // Zero marker
    g.setColour (theme::textStrong.withAlpha (0.22f));
    g.fillRect (juce::Rectangle<float> (1.5f, b.getHeight() - 6.0f).withCentre ({ mid, b.getCentreY() }));

    // Value: dark on the track, white where it sits on the fill
    const int pct = juce::roundToInt (value * 100.0f);
    const auto label = (pct > 0 ? "+" : pct < 0 ? juce::String::fromUTF8 ("\xe2\x88\x92") : juce::String())
                       + juce::String (std::abs (pct)) + "%";
    g.setFont (theme::font (11.5f, true));

    {
        juce::Graphics::ScopedSaveState s (g);
        g.excludeClipRegion (fill.toNearestInt());
        g.setColour (pct == 0 ? theme::textMuted : theme::textStrong);
        g.drawText (label, b, juce::Justification::centred);
    }
    if (fill.getWidth() > 0.0f)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (fill.toNearestInt());
        g.setColour (juce::Colours::white);
        g.drawText (label, b, juce::Justification::centred);
    }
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
void CrossButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto b = getLocalBounds().toFloat();
    if (highlighted || down)
    {
        g.setColour (theme::saw.withAlpha (down ? 0.18f : 0.10f));
        g.fillRoundedRectangle (b, 5.0f);
    }

    auto x = b.withSizeKeepingCentre (7.0f, 7.0f);
    juce::Path cross;
    cross.startNewSubPath (x.getTopLeft());     cross.lineTo (x.getBottomRight());
    cross.startNewSubPath (x.getTopRight());    cross.lineTo (x.getBottomLeft());
    g.setColour (highlighted || down ? theme::saw : theme::textMuted);
    g.strokePath (cross, { 1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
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
      bipolar()
{
    // Sources
    const auto sources = modSourceNames();
    for (int i = 0; i < sources.size(); ++i)
        sourceBox.addItem (i == 0 ? juce::String::fromUTF8 ("\xe2\x80\x94") : sources[i], i + 1);
    sourceBox.onChange = [this] { sourceAttachment.setValueAsCompleteGesture ((float) (sourceBox.getSelectedId() - 1)); };

    // Destinations, grouped into sub-menus per section (in order of first appearance: the list is
    // append-only, so later additions to a section still land in that section's menu)
    auto* root = destBox.getRootMenu();
    root->addItem (1, juce::String::fromUTF8 ("\xe2\x80\x94"));
    const auto& dests = modDestinations();
    juce::StringArray groups;
    std::vector<juce::PopupMenu> subs;
    for (size_t d = 0; d < dests.size(); ++d)
    {
        int g = groups.indexOf (dests[d].group);
        if (g < 0)
        {
            g = groups.size();
            groups.add (dests[d].group);
            subs.emplace_back();
        }
        subs[(size_t) g].addItem ((int) d + 2, dests[d].fullName());
    }
    for (int g = 0; g < groups.size(); ++g)
        root->addSubMenu (groups[g], subs[(size_t) g]);
    destBox.onChange = [this] { destAttachment.setValueAsCompleteGesture ((float) (destBox.getSelectedId() - 1)); };

    sourceBox.setTooltip ("Modulation source");
    destBox.setTooltip ("Destination (or drag a source title onto a knob)");
    enabled.setTooltip ("Slot " + juce::String (index + 1) + ": switch this route on or off");
    enabled.onStateChange = [this] { if (enabled.getToggleState() != isOn) updateLook(); };
    bipolar.onStateChange = [this] { if (bipolar.getToggleState() != isBipolar) updateLook(); };
    clear.setTooltip ("Clear this slot");
    clear.onClick = [this]
    {
        for (const char* key : { "src", "dst", "amt", "bipolar", "on" })
        {
            auto* p = state.getParameter (ParamIDs::modID (slot, key));
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
    };

    for (auto* c : std::initializer_list<juce::Component*> { &enabled, &sourceBox, &destBox, &amount, &bipolar, &clear })
        addAndMakeVisible (c);

    enabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::modID (index, "on"), enabled);
    bipolarAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::modID (index, "bipolar"), bipolar);
    sourceAttachment.sendInitialUpdate();
    destAttachment.sendInitialUpdate();
    updateLook();
}

void ModRow::updateLook()
{
    isOn = enabled.getToggleState();
    isBipolar = bipolar.getToggleState();

    const auto c = modSourceColour (source);
    enabled.setAccent (source != SrcNone ? c : theme::textMuted);
    amount.setAccent (c);
    amount.setMirrored (isBipolar);
    bipolar.setAccent (c);
    bipolar.setTooltip (isBipolar ? "Bipolar: the source swings both ways around the knob position (click for one way)"
                                  : "Unipolar: the source swings one way from the knob position (click for both ways)");
    sourceBox.setColour (juce::ComboBox::focusedOutlineColourId, c);
    destBox.setColour (juce::ComboBox::focusedOutlineColourId, c);

    // Placeholder ("—") reads as empty, real choices read as content
    sourceBox.setColour (juce::ComboBox::textColourId, source != SrcNone ? theme::textStrong : theme::textMuted);
    destBox.setColour (juce::ComboBox::textColourId, dest > 0 ? theme::textStrong : theme::textMuted);

    // Unused slots and switched-off routes fade back
    const float alpha = ! isUsed() ? 0.45f : (isOn ? 1.0f : 0.5f);
    amount.setAlpha (alpha);
    bipolar.setAlpha (alpha);
    enabled.setAlpha (isUsed() ? 1.0f : 0.45f);
    for (auto* box : { &sourceBox, &destBox })
        box->setAlpha (isUsed() && ! isOn ? 0.6f : 1.0f);
    clear.setVisible (isUsed());
    repaint();
}

void ModRow::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const auto c = modSourceColour (source);
    const bool used = isUsed();

    if (used && isOn)
    {
        g.setColour (c.withAlpha (0.07f));
        g.fillRoundedRectangle (b.reduced (0.0f, 1.0f), 8.0f);
    }

    // Arrow between source and destination: a thin chevron, tinted when the slot is routed
    auto a = arrowArea.toFloat().withSizeKeepingCentre (6.0f, 10.0f);
    juce::Path arrow;
    arrow.startNewSubPath (a.getX(), a.getY());
    arrow.lineTo (a.getRight(), a.getCentreY());
    arrow.lineTo (a.getX(), a.getBottom());
    g.setColour (source != SrcNone && dest > 0 && isOn ? c : theme::textMuted.withAlpha (0.6f));
    g.strokePath (arrow, { 1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
}

void ModRow::resized()
{
    auto b = getLocalBounds().reduced (0, 2);
    enabled.setBounds (b.removeFromLeft (24));
    clear.setBounds (b.removeFromRight (24).withSizeKeepingCentre (20, 20));
    b.removeFromRight (4);
    bipolar.setBounds (b.removeFromRight (34));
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
    if (rows.empty())
        return;

    // Labels sit exactly over the row columns (text inset matches the combo label inset)
    const auto cols = rows.front()->getColumns();
    const auto dx = viewport.getX();
    auto col = [&] (juce::Rectangle<int> r) { return header.withX (r.getX() + dx).withWidth (r.getWidth()); };

    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.0f, true).withExtraKerningFactor (0.08f));
    g.drawText ("SOURCE",      col (cols.source).withTrimmedLeft (8), juce::Justification::centredLeft);
    g.drawText ("DESTINATION", col (cols.dest).withTrimmedLeft (8),   juce::Justification::centredLeft);
    g.drawText ("AMOUNT",      col (cols.amount),                     juce::Justification::centred);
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
