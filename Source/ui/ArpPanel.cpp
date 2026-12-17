#include "ArpPanel.h"
#include "Theme.h"
#include "../Parameters.h"

namespace aptum
{

namespace
{
    constexpr int lowNote = 24, highNote = 96;   // matches the on-screen keyboard
    bool isBlack (int note) { const int pc = note % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
}

//==============================================================================
ArpNoteStrip::ArpNoteStrip (std::function<int()> currentNote, std::function<bool()> isOn, juce::Colour a)
    : getNote (std::move (currentNote)), getOn (std::move (isOn)), accent (a)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void ArpNoteStrip::timerCallback()
{
    if (! isShowing())
        return;
    const bool nowOn = getOn();
    const int n = nowOn ? getNote() : -1;
    if (n != note || nowOn != on)
    {
        note = n;
        on = nowOn;
        repaint();
    }
}

void ArpNoteStrip::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (theme::grid.withAlpha (0.55f));
    g.fillRoundedRectangle (area, 10.0f);

    auto keysArea = area.reduced (10.0f, 8.0f);
    auto nameArea = keysArea.removeFromRight (56.0f);
    keysArea.removeFromRight (8.0f);

    // One cell per semitone; black keys drawn shorter and darker
    const int numNotes = highNote - lowNote + 1;
    const float w = keysArea.getWidth() / (float) numNotes;
    for (int i = 0; i < numNotes; ++i)
    {
        const int n = lowNote + i;
        auto cell = juce::Rectangle<float> (keysArea.getX() + w * (float) i, keysArea.getY(), w, keysArea.getHeight()).reduced (0.6f, 0.0f);
        if (isBlack (n))
            cell = cell.withTrimmedBottom (cell.getHeight() * 0.4f);

        if (n == note)
        {
            g.setColour (accent);
            g.fillRoundedRectangle (cell.expanded (0.6f, 0.0f), 2.0f);
        }
        else
        {
            g.setColour (isBlack (n) ? theme::textMuted.withAlpha (on ? 0.55f : 0.3f) : juce::Colours::white);
            g.fillRoundedRectangle (cell, 1.5f);
        }
        if (n % 12 == 0)
        {
            g.setColour (theme::panelBorder.darker (0.1f));
            g.drawVerticalLine ((int) cell.getX(), keysArea.getY(), keysArea.getBottom());
        }
    }

    g.setFont (theme::font (12.0f, true));
    g.setColour (note >= 0 ? accent : theme::textMuted);
    g.drawText (! on ? juce::String ("OFF") : note >= 0 ? juce::MidiMessage::getMidiNoteName (note, true, true, 3) : juce::String ("--"),
                nameArea, juce::Justification::centred);
}

//==============================================================================
ArpStepGrid::ArpStepGrid (juce::AudioProcessorValueTreeState& s, std::function<int()> currentStep, juce::Colour a)
    : getStep (std::move (currentStep)), accent (a)
{
    for (int i = 0; i < 16; ++i)
    {
        stepParams[(size_t) i] = s.getParameter (ParamIDs::arpStepID (i));
        accentParams[(size_t) i] = s.getParameter (ParamIDs::arpAccentID (i));
    }
    lengthParam = s.getParameter (ParamIDs::arpSteps);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("Click: play / rest.  Shift- or right-click: accent (louder).  Drag to paint several steps");
    startTimerHz (30);
}

void ArpStepGrid::timerCallback()
{
    if (! isShowing())
        return;
    juce::uint64 state = 0;
    for (int i = 0; i < 16; ++i)
    {
        if (stepParams[(size_t) i]->getValue() > 0.5f)   state |= 1ull << i;
        if (accentParams[(size_t) i]->getValue() > 0.5f) state |= 1ull << (16 + i);
    }
    state |= (juce::uint64) juce::roundToInt (lengthParam->convertFrom0to1 (lengthParam->getValue())) << 32;
    state |= (juce::uint64) (getStep() + 1) << 40;
    if (state != shown)
    {
        shown = state;
        repaint();
    }
}

juce::Rectangle<float> ArpStepGrid::cell (int step) const
{
    auto b = getLocalBounds().toFloat();
    const float groupGap = 6.0f, gap = 3.0f;
    const float w = (b.getWidth() - 3 * groupGap - 15 * gap) / 16.0f;
    const float x = b.getX() + (float) step * (w + gap) + (float) (step / 4) * (groupGap - gap);
    return { x, b.getY(), w, b.getHeight() };
}

int ArpStepGrid::stepAt (juce::Point<float> p) const
{
    for (int i = 0; i < 16; ++i)
        if (cell (i).expanded (2.0f, 0.0f).contains (p))
            return i;
    return -1;
}

void ArpStepGrid::paint (juce::Graphics& g)
{
    const int length = juce::roundToInt (lengthParam->convertFrom0to1 (lengthParam->getValue()));
    const int playing = getStep();

    for (int i = 0; i < 16; ++i)
    {
        auto c = cell (i);
        const bool active = i < length;
        const bool on = stepParams[(size_t) i]->getValue() > 0.5f;
        const bool acc = accentParams[(size_t) i]->getValue() > 0.5f;
        const float alpha = active ? 1.0f : 0.3f;

        // Accent lane (top strip) + step pad
        auto accLane = c.removeFromTop (c.getHeight() * 0.28f);
        c.removeFromTop (3.0f);

        g.setColour ((acc ? accent.darker (0.3f) : theme::track).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (accLane, 3.0f);

        g.setColour ((on ? accent : theme::track).withMultipliedAlpha (on ? alpha * (acc ? 1.0f : 0.75f) : alpha));
        g.fillRoundedRectangle (c, 4.0f);

        if (i == playing && active)
        {
            g.setColour (theme::textStrong);
            g.drawRoundedRectangle (c.reduced (0.5f), 4.0f, 2.0f);
        }

        g.setColour (on ? juce::Colours::white.withAlpha (alpha) : theme::textMuted.withMultipliedAlpha (alpha));
        g.setFont (theme::font (11.0f, true));
        g.drawText (juce::String (i + 1), c, juce::Justification::centred);
    }
}

void ArpStepGrid::setStep (int step, bool accentLane, bool value)
{
    auto* p = (accentLane ? accentParams : stepParams)[(size_t) step];
    if ((p->getValue() > 0.5f) == value)
        return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (value ? 1.0f : 0.0f);
    p->endChangeGesture();
    timerCallback();
}

void ArpStepGrid::mouseDown (const juce::MouseEvent& e)
{
    const int step = stepAt (e.position);
    if (step < 0)
        return;
    const bool accentLane = e.mods.isShiftDown() || e.mods.isPopupMenu()
                            || e.position.y < cell (step).getY() + cell (step).getHeight() * 0.28f;
    dragLane = accentLane ? 1 : 0;
    dragValue = ! ((accentLane ? accentParams : stepParams)[(size_t) step]->getValue() > 0.5f);
    setStep (step, accentLane, dragValue);
}

void ArpStepGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (const int step = stepAt (e.position); step >= 0 && dragLane >= 0)
        setStep (step, dragLane == 1, dragValue);
}

//==============================================================================
ArpPanel::ArpPanel (juce::AudioProcessorValueTreeState& s, std::function<int()> currentNote,
                    std::function<int()> currentStep, juce::Colour accent)
    : mode (s, ParamIDs::arpMode, accent,
            "Up / Down: ends played once. Up & Down: ends repeated. Converge: outside in. Diverge: inside out. "
            "Chord: all held notes each step, climbing the octaves"),
      strip (std::move (currentNote),
             [p = s.getRawParameterValue (ParamIDs::arpOn)] { return p->load() > 0.5f; }, accent),
      steps (s, std::move (currentStep), accent),
      octaves  (s, ParamIDs::arpOctaves,  "Octaves",  accent),
      rate     (s, ParamIDs::arpRate,     "Rate",     accent),
      gate     (s, ParamIDs::arpGate,     "Gate",     accent),
      swing    (s, ParamIDs::arpSwing,    "Swing",    accent),
      repeats  (s, ParamIDs::arpRepeats,  "Repeats",  accent),
      velocity (s, ParamIDs::arpVelocity, "Velocity", accent),
      length   (s, ParamIDs::arpSteps,    "Steps",    accent)
{
    enabled.setButtonText ("ARP");
    latch.setButtonText ("LATCH");
    enabled.setTooltip ("Arpeggiator on / off. Steps lock to the host beat while it plays, otherwise run from the first key");
    latch.setTooltip ("Keep playing after the keys are released; the next chord replaces the latched one");
    rate.slider.setTooltip ("Step length (D = dotted, T = triplet)");
    length.slider.setTooltip ("Pattern length in steps; the pattern loops independently of the notes");
    for (auto* t : { &enabled, &latch })
        t->setColour (juce::ToggleButton::tickColourId, accent);

    for (auto* c : std::initializer_list<juce::Component*> { &enabled, &latch, &mode, &strip, &steps,
                                                             &octaves, &rate, &gate, &swing, &repeats, &velocity, &length })
        addAndMakeVisible (c);

    enabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::arpOn, enabled);
    latchAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::arpLatch, latch);
}

void ArpPanel::paint (juce::Graphics& g)
{
    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    g.drawText ("MODE", modeLabel, juce::Justification::centredRight);
    g.drawText ("PATTERN", patternLabel, juce::Justification::centredLeft);
    g.setFont (theme::font (11.0f));
    g.drawText ("click: play / rest   -   top strip or shift-click: accent", patternLabel, juce::Justification::centredRight);
}

void ArpPanel::resized()
{
    auto b = getLocalBounds().reduced (4, 0);
    b.removeFromTop (4);

    auto row = b.removeFromTop (26);
    enabled.setBounds (row.removeFromLeft (76));
    row.removeFromLeft (14);
    latch.setBounds (row.removeFromLeft (86));
    mode.setBounds (row.removeFromRight (150).withSizeKeepingCentre (150, 24));
    row.removeFromRight (8);
    modeLabel = row;
    b.removeFromTop (12);

    strip.setBounds (b.removeFromTop (40));
    b.removeFromTop (12);

    patternLabel = b.removeFromTop (18);
    b.removeFromTop (4);
    steps.setBounds (b.removeFromTop (58));
    b.removeFromTop (14);

    auto knobs = b.withSizeKeepingCentre (b.getWidth(), juce::jmin (b.getHeight(), 104));
    const int w = knobs.getWidth() / 7;
    for (auto* k : { &length, &octaves, &rate, &gate, &swing, &repeats, &velocity })
        k->setBounds (knobs.removeFromLeft (w));
}

} // namespace aptum
