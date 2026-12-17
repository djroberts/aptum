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
ArpPanel::ArpPanel (juce::AudioProcessorValueTreeState& s, std::function<int()> currentNote, juce::Colour accent)
    : mode (s, ParamIDs::arpMode, accent,
            "Up / Down: ends played once. Up & Down: ends repeated. Converge: outside in. Diverge: inside out. "
            "Chord: all held notes each step, climbing the octaves"),
      strip (std::move (currentNote),
             [p = s.getRawParameterValue (ParamIDs::arpOn)] { return p->load() > 0.5f; }, accent),
      octaves  (s, ParamIDs::arpOctaves,  "Octaves",  accent),
      rate     (s, ParamIDs::arpRate,     "Rate",     accent),
      gate     (s, ParamIDs::arpGate,     "Gate",     accent),
      swing    (s, ParamIDs::arpSwing,    "Swing",    accent),
      repeats  (s, ParamIDs::arpRepeats,  "Repeats",  accent),
      velocity (s, ParamIDs::arpVelocity, "Velocity", accent)
{
    enabled.setButtonText ("ARP");
    latch.setButtonText ("LATCH");
    enabled.setTooltip ("Arpeggiator on / off. Steps lock to the host beat while it plays, otherwise run from the first key");
    latch.setTooltip ("Keep playing after the keys are released; the next chord replaces the latched one");
    rate.slider.setTooltip ("Step length (D = dotted, T = triplet)");
    for (auto* t : { &enabled, &latch })
        t->setColour (juce::ToggleButton::tickColourId, accent);

    for (auto* c : std::initializer_list<juce::Component*> { &enabled, &latch, &mode, &strip,
                                                             &octaves, &rate, &gate, &swing, &repeats, &velocity })
        addAndMakeVisible (c);

    enabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::arpOn, enabled);
    latchAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::arpLatch, latch);
}

void ArpPanel::paint (juce::Graphics& g)
{
    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    g.drawText ("MODE", modeLabel, juce::Justification::centredRight);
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

    strip.setBounds (b.removeFromTop (44));
    b.removeFromTop (10);

    auto knobs = b.withSizeKeepingCentre (b.getWidth(), juce::jmin (b.getHeight(), 104));
    const int w = knobs.getWidth() / 6;
    for (auto* k : { &octaves, &rate, &gate, &swing, &repeats, &velocity })
        k->setBounds (knobs.removeFromLeft (w));
}

} // namespace aptum
