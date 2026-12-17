#include "FxPanel.h"
#include "Theme.h"
#include "../Parameters.h"

namespace aptum
{

juce::Colour fxColour (int type)
{
    switch (type)
    {
        case FxReverb:  return theme::pitch;
        case FxChorus:  return theme::unison;
        case FxDelay:   return theme::pulse;
        case FxPhaser:  return theme::tri;
        case FxFlanger: return theme::sine;
        case FxRingMod: return theme::saw;
        case FxTremolo: return theme::lfo;
        case FxDisperser: return theme::drift;
        default:        return theme::noise;
    }
}

namespace
{
    juce::RangedAudioParameter& param (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    {
        auto* p = s.getParameter (id);
        jassert (p != nullptr);
        return *p;
    }

    void setNormalised (juce::RangedAudioParameter& p, float norm)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (norm);
        p.endChangeGesture();
    }
}

//==============================================================================
FxModeStrip::FxModeStrip (juce::AudioProcessorValueTreeState& s, const juce::String& paramID)
    : attachment (param (s, paramID), [this] (float v)
      {
          selected = juce::roundToInt (v);
          repaint();
      })
{
    attachment.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void FxModeStrip::setModes (const juce::StringArray& names, juce::Colour c)
{
    modes = names;
    accent = c;
    repaint();
}

juce::Rectangle<float> FxModeStrip::segment (int index) const
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    const float w = b.getWidth() / (float) juce::jmax (1, modes.size());
    return b.withX (b.getX() + w * (float) index).withWidth (w).reduced (1.5f, 0.0f);
}

void FxModeStrip::paint (juce::Graphics& g)
{
    if (modes.isEmpty())
        return;

    auto b = getLocalBounds().toFloat();
    g.setColour (theme::track);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);

    const int shown = juce::jlimit (0, modes.size() - 1, selected);
    for (int i = 0; i < modes.size(); ++i)
    {
        auto seg = segment (i);
        const bool on = i == shown;
        if (on)
        {
            juce::Path pill;
            pill.addRoundedRectangle (seg, seg.getHeight() * 0.5f);
            juce::DropShadow (accent.withAlpha (0.3f), 5, { 0, 2 }).drawForPath (g, pill);
            g.setColour (accent);
            g.fillPath (pill);
        }
        g.setColour (on ? juce::Colours::white : theme::textMuted);
        g.setFont (theme::font (11.0f, true));
        g.drawText (modes[i], seg, juce::Justification::centred);
    }
}

void FxModeStrip::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < modes.size(); ++i)
        if (segment (i).contains (e.position))
        {
            attachment.setValueAsCompleteGesture ((float) i);
            return;
        }
}

//==============================================================================
FxCard::FxCard (juce::AudioProcessorValueTreeState& s, int slotIndex)
    : state (s),
      slot (slotIndex),
      typeAttachment (param (s, ParamIDs::fxID (slotIndex, "type")), [this] (float v)
      {
          typeBox.setSelectedItemIndex (juce::roundToInt (v), juce::dontSendNotification);
          configure();
      }),
      modeStrip (s, ParamIDs::fxID (slotIndex, "mode")),
      mix (s, ParamIDs::fxID (slotIndex, "mix"), "Mix", theme::noise)
{
    typeBox.addItemList (fxTypeNames(), 1);
    typeBox.onChange = [this] { chooseType (typeBox.getSelectedItemIndex()); };

    for (int k = 0; k < numFxParams; ++k)
    {
        knobs[(size_t) k] = std::make_unique<Knob> (s, ParamIDs::fxID (slot, "p" + juce::String (k + 1)), "", theme::noise);
        addChildComponent (*knobs[(size_t) k]);
    }

    // Attach after the knobs exist: the attachment's initial update fires onStateChange -> updateLook()
    onButton.onStateChange = [this] { updateLook(); };
    onAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::fxID (slot, "on"), onButton);
    mix.slider.setTooltip ("Dry / wet. Up to 50 % the dry signal stays at full level");

    for (auto* c : std::initializer_list<juce::Component*> { &typeBox, &onButton })
        addAndMakeVisible (c);
    addChildComponent (modeStrip);
    addChildComponent (mix);

    typeAttachment.sendInitialUpdate();
    startTimerHz (15);
}

void FxCard::chooseType (int newType)
{
    newType = juce::jlimit (0, NumFxTypes - 1, newType);
    if (newType == type)
        return;

    // A new effect starts from its own defaults, switched on
    typeAttachment.setValueAsCompleteGesture ((float) newType);
    const auto& info = fxInfo (newType);
    auto& modeParam = param (state, ParamIDs::fxID (slot, "mode"));
    setNormalised (modeParam, modeParam.convertTo0to1 ((float) info.defaultMode));
    setNormalised (param (state, ParamIDs::fxID (slot, "mix")), info.defaultMix);
    for (int k = 0; k < numFxParams; ++k)
        setNormalised (param (state, ParamIDs::fxID (slot, "p" + juce::String (k + 1))), info.defaults[(size_t) k]);
    setNormalised (param (state, ParamIDs::fxID (slot, "on")), newType != FxNone ? 1.0f : 0.0f);
    configure();
}

void FxCard::configure()
{
    const int newType = juce::jlimit (0, NumFxTypes - 1, typeBox.getSelectedItemIndex());
    if (newType == type)
        return;
    type = newType;

    const auto& info = fxInfo (type);
    const auto accent = fxColour (type);

    typeBox.setColour (juce::ComboBox::focusedOutlineColourId, accent);
    typeBox.setTooltip (info.tooltip);
    onButton.setColour (juce::ToggleButton::tickColourId, accent);
    modeStrip.setModes (info.modes, accent);
    modeStrip.setVisible (! info.modes.isEmpty());

    for (int k = 0; k < numFxParams; ++k)
    {
        auto& knob = *knobs[(size_t) k];
        const auto& name = info.params[(size_t) k];
        knob.setVisible (type != FxNone && name.isNotEmpty());
        knob.label.setText (name.toUpperCase(), juce::dontSendNotification);
        knob.slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        knob.slider.textFromValueFunction = [t = type, k] (double v) { return fxParamText (t, k, (float) v); };
        knob.slider.setDoubleClickReturnValue (true, info.defaults[(size_t) k]);
        knob.slider.setTooltip (k == fxSyncParam (type) ? "Tempo division (Off = use the free " + info.params[0] + " knob)" : juce::String());
        knob.slider.updateText();
        knob.repaint();
    }
    mix.setVisible (type != FxNone);
    mix.slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    mix.slider.setDoubleClickReturnValue (true, info.defaultMix);
    mix.repaint();

    resized();
    updateLook();
}

void FxCard::updateLook()
{
    const float alpha = onButton.getToggleState() ? 1.0f : theme::disabledAlpha;
    for (auto& k : knobs)
        k->setAlpha (alpha);
    mix.setAlpha (alpha);
    modeStrip.setAlpha (alpha);

    // A tempo division overrides the free rate / time knob
    const int sync = fxSyncParam (type);
    if (sync >= 0 && fxmap::divisionIndex ((float) knobs[(size_t) sync]->slider.getValue()) > 0)
        knobs[0]->setAlpha (alpha * 0.4f);
    repaint();
}

void FxCard::timerCallback()
{
    const int sync = fxSyncParam (type);
    const bool synced = sync >= 0 && fxmap::divisionIndex ((float) knobs[(size_t) sync]->slider.getValue()) > 0;
    const float expected = (onButton.getToggleState() ? 1.0f : theme::disabledAlpha) * (synced ? 0.4f : 1.0f);
    if (sync >= 0 && std::abs (knobs[0]->getAlpha() - expected) > 0.01f)
        updateLook();
}

void FxCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = onButton.getToggleState() && type != FxNone;
    const auto accent = fxColour (type);

    if (dragging)
    {
        juce::Path p;
        p.addRoundedRectangle (b, 12.0f);
        juce::DropShadow (juce::Colour (0xff3a4270).withAlpha (0.25f), 18, { 0, 6 }).drawForPath (g, p);
        g.setColour (theme::panel);
        g.fillPath (p);
    }

    g.setColour (on ? accent.withAlpha (0.06f) : theme::grid.withAlpha (dragging ? 1.0f : 0.5f));
    g.fillRoundedRectangle (b, 12.0f);
    g.setColour (on ? accent.withAlpha (0.35f) : theme::panelBorder);
    g.drawRoundedRectangle (b, 12.0f, 1.2f);

    // Grip + slot number
    auto header = headerArea().toFloat().reduced (12.0f, 0.0f);
    auto grip = header.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 14.0f);
    g.setColour (theme::textMuted.withAlpha (0.7f));
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 2; ++c)
            g.fillEllipse (grip.getX() + (float) c * 6.0f, grip.getY() + (float) r * 5.5f, 3.0f, 3.0f);

    header.removeFromLeft (6.0f);
    g.setColour (on ? accent : theme::textMuted);
    g.setFont (theme::font (13.0f, true));
    g.drawText (juce::String (slot + 1), header.removeFromLeft (14.0f), juce::Justification::centredLeft);

    if (type == FxNone)
    {
        auto body = getLocalBounds().withTrimmedTop (headerHeight).toFloat();
        g.setColour (theme::textMuted);
        g.setFont (theme::font (12.0f));
        g.drawFittedText ("Empty slot\npick an effect above", body.toNearestInt(), juce::Justification::centred, 2);
    }
}

void FxCard::resized()
{
    auto b = getLocalBounds().reduced (10, 0);
    auto header = b.removeFromTop (headerHeight);
    onButton.setBounds (header.removeFromRight (40).withSizeKeepingCentre (40, 20));
    header.removeFromRight (8);
    header.removeFromLeft (34);   // grip + number
    typeBox.setBounds (header.withSizeKeepingCentre (header.getWidth(), 22));

    if (modeStrip.isVisible())
        modeStrip.setBounds (b.removeFromTop (22).reduced (2, 0));
    b.removeFromTop (6);
    b.removeFromBottom (8);

    std::vector<Knob*> shown;
    for (auto& k : knobs)
        if (k->isVisible())
            shown.push_back (k.get());
    if (mix.isVisible())
        shown.push_back (&mix);
    if (shown.empty())
        return;

    // Up to three per row
    const int perRow = 3;
    const int rows = ((int) shown.size() + perRow - 1) / perRow;
    const int rowH = juce::jmin (100, b.getHeight() / rows);
    auto area = b.withSizeKeepingCentre (b.getWidth(), rowH * rows);
    const int w = b.getWidth() / perRow;
    for (int r = 0; r < rows; ++r)
    {
        auto row = area.removeFromTop (rowH);
        const int count = juce::jmin (perRow, (int) shown.size() - r * perRow);
        row = row.withSizeKeepingCentre (w * count, rowH);
        for (int i = 0; i < count; ++i)
            shown[(size_t) (r * perRow + i)]->setBounds (row.removeFromLeft (w));
    }
}

void FxCard::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (headerArea().contains (e.getPosition()) ? juce::MouseCursor::DraggingHandCursor
                                                            : juce::MouseCursor::NormalCursor);
}

void FxCard::mouseDown (const juce::MouseEvent& e)
{
    draggingHeader = headerArea().contains (e.getPosition());
}

void FxCard::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingHeader && onDragMove)
        onDragMove (slot, e);
}

void FxCard::mouseUp (const juce::MouseEvent& e)
{
    if (draggingHeader && onDragEnd)
        onDragEnd (slot, e);
    draggingHeader = false;
}

//==============================================================================
FxPanel::FxPanel (juce::AudioProcessorValueTreeState& s)
    : state (s)
{
    for (int i = 0; i < numFxSlots; ++i)
    {
        auto& card = cards[(size_t) i];
        card = std::make_unique<FxCard> (s, i);
        card->onDragMove = [this] (int slot, const juce::MouseEvent& e) { dragMove (slot, e); };
        card->onDragEnd  = [this] (int slot, const juce::MouseEvent& e) { dragEnd (slot, e); };
        addAndMakeVisible (*card);
    }
}

bool FxPanel::anyActive() const
{
    for (const auto& c : cards)
        if (c->isOn() && c->getType() != FxNone)
            return true;
    return false;
}

void FxPanel::resized()
{
    auto b = getLocalBounds();
    constexpr int gap = 14;
    const int w = (b.getWidth() - gap * (numFxSlots - 1)) / numFxSlots;
    for (int i = 0; i < numFxSlots; ++i)
    {
        slotBounds[(size_t) i] = b.removeFromLeft (w);
        b.removeFromLeft (gap);
        if (i != dragSlot)
            cards[(size_t) i]->setBounds (slotBounds[(size_t) i]);
    }
}

int FxPanel::slotAt (float x) const
{
    for (int i = 0; i < numFxSlots; ++i)
    {
        const auto& r = slotBounds[(size_t) i];
        if (x < (float) r.getRight() + 7.0f)
            return i;
    }
    return numFxSlots - 1;
}

void FxPanel::dragMove (int slot, const juce::MouseEvent& e)
{
    if (dragSlot != slot)
    {
        dragSlot = slot;
        cards[(size_t) slot]->toFront (false);
        cards[(size_t) slot]->setDragging (true);
    }

    const auto offset = e.getOffsetFromDragStart();
    cards[(size_t) slot]->setBounds (slotBounds[(size_t) slot].translated (offset.x, juce::jlimit (-20, 20, offset.y)));

    const int target = slotAt (e.getEventRelativeTo (this).position.x);
    if (target != dropSlot)
    {
        dropSlot = target;
        repaint();
    }
}

void FxPanel::dragEnd (int slot, const juce::MouseEvent&)
{
    if (dragSlot != slot)
        return;

    const int target = dropSlot;
    cards[(size_t) slot]->setDragging (false);
    dragSlot = dropSlot = -1;
    if (target >= 0 && target != slot)
        swapSlots (slot, target);
    resized();
    repaint();
}

void FxPanel::swapSlots (int a, int b)
{
    if (a == b)
        return;
    for (const auto& key : ParamIDs::fxKeys)
    {
        auto& pa = param (state, ParamIDs::fxID (a, key));
        auto& pb = param (state, ParamIDs::fxID (b, key));
        const float va = pa.getValue(), vb = pb.getValue();
        setNormalised (pa, vb);
        setNormalised (pb, va);
    }
}

void FxPanel::paintOverChildren (juce::Graphics& g)
{
    if (dragSlot < 0 || dropSlot < 0 || dropSlot == dragSlot)
        return;

    const auto accent = fxColour (cards[(size_t) dragSlot]->getType());
    auto r = slotBounds[(size_t) dropSlot].toFloat().reduced (1.0f);
    g.setColour (accent.withAlpha (0.08f));
    g.fillRoundedRectangle (r, 12.0f);

    juce::Path outline, dashed;
    outline.addRoundedRectangle (r, 12.0f);
    const float dashes[] { 6.0f, 4.0f };
    juce::PathStrokeType (2.0f).createDashedStroke (dashed, outline, dashes, 2);
    g.setColour (accent);
    g.fillPath (dashed);

    g.setFont (theme::font (12.0f, true));
    g.drawText ("SWAP", r.removeFromBottom (24.0f), juce::Justification::centred);
}

//==============================================================================
FxToggle::FxToggle() : juce::Button ("FX")
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("Show the FX rack in place of the filters, voicing and mod matrix");
}

void FxToggle::setActiveDot (bool show)
{
    if (show != dot)
    {
        dot = show;
        repaint();
    }
}

void FxToggle::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    const float radius = b.getHeight() * 0.5f;

    juce::Path pill;
    pill.addRoundedRectangle (b, radius);
    if (on)
    {
        juce::ColourGradient grad (theme::tri, b.getX(), 0.0f, theme::pitch, b.getRight(), 0.0f, false);
        juce::DropShadow (theme::tri.withAlpha (0.35f), 8, { 0, 2 }).drawForPath (g, pill);
        g.setGradientFill (grad);
        g.fillPath (pill);
    }
    else
    {
        g.setColour (highlighted ? theme::track.darker (0.05f) : theme::track);
        g.fillPath (pill);
    }

    g.setColour (on ? juce::Colours::white : theme::text);
    g.setFont (theme::font (13.0f, true).withExtraKerningFactor (0.1f));
    g.drawText ("FX", b, juce::Justification::centred);

    if (dot && ! on)
    {
        g.setColour (theme::tri);
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ b.getRight() - 10.0f, b.getCentreY() }));
    }
}

} // namespace aptum
