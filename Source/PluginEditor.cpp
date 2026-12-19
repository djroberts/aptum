#include "PluginEditor.h"
#include "Parameters.h"
#include "ui/Theme.h"
#include "dsp/ModMatrix.h"

using namespace aptum;

namespace
{
    // Upper row (page: SYNTH = sources | osc | lfo, MOD = matrix | arp + keys, FX = rack)
    constexpr int sourcesWidth   = 292;
    constexpr int macroWidth     = 100;
    constexpr int lfoPanelWidth  = 380;
    constexpr int matrixWidth    = 760;
    // Lower row, always visible: filters | env
    constexpr int envPanelWidth  = 340;
    constexpr int lowerRowHeight = 292;
    constexpr int margin         = 18;
    constexpr int titleHeight    = 40;

    void setParam (juce::AudioProcessorValueTreeState& state, const juce::String& id, float plain)
    {
        auto* p = state.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

//==============================================================================
namespace
{
    const char* const taglines[] {
        "this synth runs on vibes and 9 volts",
        "100% oscillator, 0% regret",
        "my other synth is a toaster",
        "ask your keyboard how it's doing",
        "sounds like a dolphin wearing a hat",
        "the knobs are load-bearing",
        "the waveform is my emotional support",
        "now 40% less sad",
        "fully compatible with your cat",
        "legally a toaster in 3 states",
        "tuned by a goose",
        "i asked the sawtooth nicely",
        "the filter is a rumour",
        "zero moons, many oscillators",
        "it hums because it likes you",
        "runs on pure spite",
    };
}

//==============================================================================
AptumMainView::AptumMainView (AptumAudioProcessor& p)
    : processor (p),
      sub1Card (p.apvts, 0, theme::sub1),
      sub2Card (p.apvts, 1, theme::sub2),
      noisePanel1 (p.apvts, 0, theme::noise),
      noisePanel2 (p.apvts, 1, theme::noise),
      voicingPanel (p.apvts, theme::pitch),
      presetBar (p.presets),
      macroPanel (p.apvts, p.presets),
      oscTabs ({ "1", "2", "3" }, { theme::saw, theme::pulse, theme::tri }),
      envTabs ({ "1", "2", "3", "4" }, { theme::env }),
      lfoTabs ({ "1", "2", "3", "4" }, { theme::lfo }),
      sourceTabs ({ "SUB 1", "SUB 2", "NOISE 1", "NOISE 2" }, { theme::sub1, theme::sub2, theme::noise, theme::noise }),
      envHandle (theme::env),
      lfoHandle (theme::lfo),
      routingSelector (p.apvts, ParamIDs::filterRouting, theme::filter2, "Filter 2 / 3: series (F2 then F3) or parallel (F2 + F3)"),
      matrix (p.apvts),
      arpPanel (p.apvts, [&p] { return p.getArp().getCurrentNote(); }, [&p] { return p.getArp().getCurrentStep(); }, theme::arp),
      fxPanel (p.apvts, { [&p] (int slot) { return p.getFxReductionDb (slot); },
                          [&p] (int slot) { return p.getFxCurve (slot); },
                          [&p] (int slot, std::vector<CurvePoint> pts) { p.setFxCurve (slot, std::move (pts)); } }),
      pageTabs ({ "SYNTH", "MOD", "FX" }, { theme::saw, theme::lfo, theme::tri }),
      master  (p.apvts, ParamIDs::masterGain, "Master",  theme::master),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    tooltips.setOpaque (false);   // rounded bubble + shadow: let the view show through the corners

    tagline = taglines[juce::Random::getSystemRandom().nextInt ((int) std::size (taglines))];

    const juce::Colour oscAccents[] = { theme::saw, theme::pulse, theme::tri };
    for (int i = 0; i < numOscs; ++i)
        oscPanels[(size_t) i] = std::make_unique<OscPanel> (p.apvts, p.getModContext(), i, [&p] { return p.getBank(); }, oscAccents[i]);
    for (int i = 0; i < numEnvs; ++i)
        envPanels[(size_t) i] = std::make_unique<EnvPanel> (p.apvts, p.getModContext(), i, theme::env);
    for (int i = 0; i < numLfos; ++i)
        lfoPanels[(size_t) i] = std::make_unique<LfoPanel> (p.apvts, p.getModContext(), i, theme::lfo);

    const juce::Colour filterAccents[] = { theme::filter1, theme::filter2, theme::filter3 };
    for (int i = 0; i < numFilters; ++i)
    {
        filterCards[(size_t) i] = std::make_unique<FilterCard> (p.apvts, p.getModContext(), i, filterAccents[i]);
        addAndMakeVisible (*filterCards[(size_t) i]);
    }

    for (auto& panel : oscPanels) addChildComponent (*panel);
    for (auto& panel : envPanels) addChildComponent (*panel);
    for (auto& panel : lfoPanels) addChildComponent (*panel);

    for (auto* c : std::initializer_list<juce::Component*> { &sub1Card, &sub2Card, &voicingPanel, &presetBar, &macroPanel, &routingSelector, &master })
        addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &noisePanel1, &noisePanel2, &matrix, &arpPanel, &keyboard, &pitchWheel, &modWheel, &modHandle, &bendUpSlider, &bendDownSlider })
        addChildComponent (c);

    keysToggle.setButtonText ("Keys");
    keysToggle.setTooltip ("Show the on-screen keyboard under the panels");
    keysToggle.setColour (juce::ToggleButton::tickColourId, theme::pitch);
    keysToggle.setToggleState (p.isKeyboardShown(), juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> { &keyboard, &pitchWheel, &modWheel, &modHandle, &bendUpSlider, &bendDownSlider })
        c->setVisible (p.isKeyboardShown());
    keysToggle.onClick = [this]
    {
        const bool show = keysToggle.getToggleState();
        processor.setKeyboardShown (show);
        for (auto* c : std::initializer_list<juce::Component*> { &keyboard, &pitchWheel, &modWheel, &modHandle, &bendUpSlider, &bendDownSlider })
            c->setVisible (show);
        if (onDesignHeightChanged)
            onDesignHeightChanged();
        else
            setSize (designWidth, getDesignHeight());
    };
    addAndMakeVisible (keysToggle);

    darkToggle.setButtonText ("Dark");
    darkToggle.setTooltip ("Dark mode (remembered for all Aptum instances)");
    darkToggle.setColour (juce::ToggleButton::tickColourId, theme::tri);
    darkToggle.setToggleState (theme::isDark, juce::dontSendNotification);
    darkToggle.onClick = [this] { if (onThemeChanged) onThemeChanged (darkToggle.getToggleState()); };
    addAndMakeVisible (darkToggle);

    // Tab strips and draggable titles sit on top of the panels' title rows
    for (auto* c : std::initializer_list<juce::Component*> { &oscTabs, &envTabs, &lfoTabs, &sourceTabs, &envHandle, &lfoHandle })
        addAndMakeVisible (c);
    sourceTabs.onChange = [this] (int i) { showSources (i); };
    oscTabs.onChange = [this] (int i) { showOsc (i); repaint(); };
    envTabs.onChange = [this] (int i) { showEnv (i); };
    lfoTabs.onChange = [this] (int i) { showLfo (i); };
    showOsc (0);
    showEnv (0);
    showLfo (0);

    std::vector<aptum::ModSourceHandle*> sourceHandles { &envHandle, &lfoHandle, &modHandle };
    for (auto& h : macroPanel.handles)
        sourceHandles.push_back (h.get());
    for (auto* h : sourceHandles)
    {
        h->onDrag = [this] (int s, const juce::MouseEvent& e) { sourceDragged (s, e); };
        h->onDrop = [this] (int s, const juce::MouseEvent& e) { sourceDropped (s, e); };
    }

    addChildComponent (fxPanel);
    addAndMakeVisible (pageTabs);   // last tab bar added (tests rely on the order)
    pageTabs.onChange = [this] (int i) { showPage (i); };
    showPage (PageSynth);

    addAndMakeVisible (wires);   // last: drawn above everything, never takes clicks

    modHandle.setSource (SrcModWheel, "MOD");
    modHandle.setTooltip ("Drag onto any knob to modulate it with the mod wheel");
    pitchWheel.setTooltip ("Pitch wheel (springs back). Double-click to centre");
    modWheel.setTooltip ("Mod wheel (also follows MIDI CC1)");
    pitchWheel.onChange = [this] (float v) { processor.setUiPitchWheel (v); };
    modWheel.onChange   = [this] (float v) { processor.setUiModWheel (v); };
    for (auto* s : { &bendUpSlider, &bendDownSlider })
    {
        s->setSliderStyle (juce::Slider::LinearBar);
        s->setTextBoxIsEditable (false);
        s->setColour (juce::Slider::trackColourId, theme::pitch.withAlpha (0.35f));
        s->setColour (juce::Slider::textBoxTextColourId, theme::textStrong);
        s->setMouseDragSensitivity (120);
    }
    bendUpSlider.setTooltip ("Pitch wheel range up, in semitones (up to 3 octaves). Drag to change");
    bendDownSlider.setTooltip ("Pitch wheel range down, in semitones (up to 3 octaves). Drag to change");
    bendUpAttach   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, ParamIDs::bendUp, bendUpSlider);
    bendDownAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, ParamIDs::bendDown, bendDownSlider);

    keyboard.setAvailableRange (24, 96);
    keyboard.setLowestVisibleKey (24);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, theme::keyWhite);
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, theme::isDark ? theme::background : theme::textStrong);
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, theme::panelBorder);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::pitch.withAlpha (0.18f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::pitch.withAlpha (0.75f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, theme::panel);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, theme::textMuted);

    collectKnobs (*this);
    setSize (designWidth, getDesignHeight());
    timerCallback();
    startTimerHz (30);
}

AptumMainView::~AptumMainView()
{
    stopTimer();
}

void AptumMainView::collectKnobs (juce::Component& c)
{
    if (auto* k = dynamic_cast<Knob*> (&c))
    {
        const int d = findModDest (k->paramID);
        if (d >= 0)
            knobDests.emplace_back (k, d);
        return;
    }
    for (auto* child : c.getChildren())
        collectKnobs (*child);
}

void AptumMainView::showOsc (int index)
{
    for (int i = 0; i < numOscs; ++i)
        oscPanels[(size_t) i]->setVisible (i == index);
}

void AptumMainView::showEnv (int index)
{
    for (int i = 0; i < numEnvs; ++i)
        envPanels[(size_t) i]->setVisible (i == index);
    envHandle.setSource (SrcEnv1 + index, "ENV " + juce::String (index + 1));
}

void AptumMainView::showLfo (int index)
{
    for (int i = 0; i < numLfos; ++i)
        lfoPanels[(size_t) i]->setVisible (i == index);
    lfoHandle.setSource (SrcLfo1 + index, "LFO " + juce::String (index + 1));
}

void AptumMainView::showSources (int index)
{
    const bool synth = pageTabs.getSelected() == PageSynth;
    sub1Card.setVisible (index == 0 && synth);
    sub2Card.setVisible (index == 1 && synth);
    noisePanel1.setVisible (index == 2 && synth);
    noisePanel2.setVisible (index == 3 && synth);
}

void AptumMainView::showPage (int page)
{
    const bool synth = page == PageSynth;
    for (auto* c : std::initializer_list<juce::Component*> { &oscTabs, &lfoTabs, &lfoHandle, &sourceTabs })
        c->setVisible (synth);
    if (synth)
    {
        showOsc (oscTabs.getSelected());
        showLfo (lfoTabs.getSelected());
    }
    else
    {
        for (auto& panel : oscPanels) panel->setVisible (false);
        for (auto& panel : lfoPanels) panel->setVisible (false);
    }
    showSources (sourceTabs.getSelected());

    for (auto* c : std::initializer_list<juce::Component*> { &matrix, &arpPanel })
        c->setVisible (page == PageMod);
    fxPanel.setVisible (page == PageFx);
    repaint();
}

//==============================================================================
void AptumMainView::timerCallback()
{
    pitchWheel.setDisplayValue (processor.getPitchWheelDisplay());
    modWheel.setDisplayValue (processor.getModWheelDisplay());
    presetBar.poll();
    macroPanel.refresh();   // the host may restore a session with another patch name

    // Dots on tabs whose content is active but hidden
    auto& raw = processor.apvts;
    auto isOn = [&raw] (const juce::String& id) { return raw.getRawParameterValue (id)->load() > 0.5f; };
    pageTabs.setBadge (PageMod, isOn (ParamIDs::arpOn), theme::arp);
    pageTabs.setBadge (PageFx, fxPanel.anyActive(), theme::tri);
    sourceTabs.setBadge (0, isOn (ParamIDs::sub[0].on), theme::sub1);
    sourceTabs.setBadge (1, isOn (ParamIDs::sub[1].on), theme::sub2);
    sourceTabs.setBadge (2, isOn (ParamIDs::noise[0].on), theme::noise);
    sourceTabs.setBadge (3, isOn (ParamIDs::noise[1].on), theme::noise);

    // Rings per destination from the matrix, live offsets from the newest voice
    const auto& dests = modDestinations();
    std::vector<std::vector<Knob::ModRing>> rings (dests.size());

    auto& apvts = processor.apvts;
    for (int m = 0; m < numModSlots; ++m)
    {
        const int src = juce::roundToInt (apvts.getRawParameterValue (ParamIDs::modID (m, "src"))->load());
        const int dst = juce::roundToInt (apvts.getRawParameterValue (ParamIDs::modID (m, "dst"))->load()) - 1;
        const float amt = apvts.getRawParameterValue (ParamIDs::modID (m, "amt"))->load();
        const bool bip = apvts.getRawParameterValue (ParamIDs::modID (m, "bipolar"))->load() > 0.5f;
        const bool on = apvts.getRawParameterValue (ParamIDs::modID (m, "on"))->load() > 0.5f;
        if (on && src != SrcNone && dst >= 0 && dst < (int) dests.size())
            rings[(size_t) dst].push_back ({ modSourceColour (src), amt, bip });
    }

    const auto& ctx = processor.getModContext();
    for (auto& [knob, d] : knobDests)
    {
        const bool exact = dests[(size_t) d].paramID == knob->paramID;
        knob->setModulation (rings[(size_t) d], ctx.liveOffset[(size_t) d].load (std::memory_order_relaxed), exact);
    }
}

Knob* AptumMainView::knobAt (juce::Point<float> pos)
{
    for (auto* c = getComponentAt (pos.toInt()); c != nullptr && c != this; c = c->getParentComponent())
        if (auto* k = dynamic_cast<Knob*> (c))
            return findModDest (k->paramID) >= 0 ? k : nullptr;
    return nullptr;
}

void AptumMainView::sourceDragged (int source, const juce::MouseEvent& e)
{
    auto* handle = e.eventComponent;
    const auto start = getLocalPoint (handle, juce::Point<float> (11.0f, (float) handle->getHeight() * 0.5f));
    const auto end = e.getEventRelativeTo (this).position;

    juce::Rectangle<float> target;
    juce::String name;
    if (auto* k = knobAt (end))
    {
        target = getLocalArea (k, k->getDialBounds());
        name = modDestinations()[(size_t) findModDest (k->paramID)].fullName();
    }
    wires.show (start, end, modSourceColour (source), target, name);
}

void AptumMainView::sourceDropped (int source, const juce::MouseEvent& e)
{
    wires.hide();
    if (auto* k = knobAt (e.getEventRelativeTo (this).position))
        assignRoute (source, findModDest (k->paramID));
}

void AptumMainView::assignRoute (int source, int dest)
{
    auto& apvts = processor.apvts;
    auto value = [&apvts] (int m, const char* key) { return juce::roundToInt (apvts.getRawParameterValue (ParamIDs::modID (m, key))->load()); };

    // Already routed: just show it
    for (int m = 0; m < numModSlots; ++m)
        if (value (m, "src") == source && value (m, "dst") == dest + 1)
        {
            matrix.showSlot (m);
            return;
        }

    for (int m = 0; m < numModSlots; ++m)
        if (value (m, "src") == SrcNone && value (m, "dst") == 0)
        {
            setParam (apvts, ParamIDs::modID (m, "src"), (float) source);
            setParam (apvts, ParamIDs::modID (m, "dst"), (float) (dest + 1));
            setParam (apvts, ParamIDs::modID (m, "amt"), 0.5f);
            setParam (apvts, ParamIDs::modID (m, "bipolar"), modSourceIsBipolar (source) ? 1.0f : 0.0f);
            setParam (apvts, ParamIDs::modID (m, "on"), 1.0f);
            matrix.showSlot (m);   // knob ring shows the route; the matrix page isn't forced open
            timerCallback();
            return;
        }
}

//==============================================================================
void AptumMainView::drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> panel, const juce::String& title,
                                      const juce::String& subtitle, juce::Colour accent) const
{
    auto row = panel.reduced (18, 0).removeFromTop (titleHeight).toFloat();
    auto dot = row.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 10.0f);
    g.setColour (accent);
    g.fillEllipse (dot);

    row.removeFromLeft (10.0f);
    g.setColour (theme::textStrong);
    g.setFont (theme::font (15.0f, true));
    const float titleW = juce::GlyphArrangement::getStringWidth (theme::font (15.0f, true), title) + 12.0f;
    g.drawText (title, row.removeFromLeft (titleW), juce::Justification::centredLeft);

    g.setColour (theme::textMuted);
    g.setFont (theme::font (11.5f));
    g.drawText (subtitle, row, juce::Justification::centredLeft);
}

void AptumMainView::paint (juce::Graphics& g)
{
    // Background: soft white gradient
    g.setGradientFill (juce::ColourGradient (theme::backgroundTop, 0.0f, 0.0f,
                                             theme::background, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // Rainbow accent stripe
    juce::ColourGradient stripe (theme::saw, 0.0f, 0.0f, theme::tri, (float) getWidth(), 0.0f, false);
    stripe.addColour (0.33, theme::pulse);
    stripe.addColour (0.66, theme::sine);
    g.setGradientFill (stripe);
    g.fillRect (0, 0, getWidth(), 4);

    // Header
    auto header = headerArea.toFloat();
    g.setColour (theme::textStrong);
    g.setFont (theme::font (30.0f, true).withExtraKerningFactor (0.12f));
    g.drawText ("APTUM", header.removeFromLeft (150.0f), juce::Justification::centredLeft);

    auto brand = header.removeFromLeft (260.0f);
    g.setColour (theme::textMuted);
    g.setFont (theme::font (11.0f, true).withExtraKerningFactor (0.25f));
    g.drawText ("GARGOYLE", brand.removeFromTop (brand.getHeight() * 0.5f), juce::Justification::bottomLeft);
    g.setFont (theme::font (11.0f));
    g.drawText (tagline, brand, juce::Justification::topLeft);

    // Upper row: depends on the page
    switch (pageTabs.getSelected())
    {
        case PageSynth:
        {
            for (auto r : { sourcesArea, oscArea, lfoArea })
                AptumLookAndFeel::drawCard (g, r.toFloat());
            const juce::Colour oscAccents[] = { theme::saw, theme::pulse, theme::tri };
            drawSectionTitle (g, oscArea, "OSC " + juce::String (oscTabs.getSelected() + 1), {}, oscAccents[oscTabs.getSelected()]);
            break;
        }
        case PageMod:
            for (auto r : { matrixArea, arpArea })
                AptumLookAndFeel::drawCard (g, r.toFloat());
            drawSectionTitle (g, matrixArea, "MOD MATRIX", "drag an ENV / LFO title onto any knob", theme::lfo);
            drawSectionTitle (g, arpArea, "ARPEGGIATOR", {}, theme::arp);
            break;
        default:
            AptumLookAndFeel::drawCard (g, fxArea.toFloat());
            drawSectionTitle (g, fxArea, "EFFECTS", "in series, left to right  -  drag a card by its header to swap", theme::tri);
            break;
    }

    AptumLookAndFeel::drawCard (g, macroArea.toFloat());
    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true).withExtraKerningFactor (0.15f));
    g.drawText ("MACROS", macroArea.withHeight (titleHeight).translated (0, 2), juce::Justification::centred);

    // Lower row: always visible
    for (auto r : { filterPanel, envArea })
        AptumLookAndFeel::drawCard (g, r.toFloat());
    if (keyboard.isVisible())
        AptumLookAndFeel::drawCard (g, keyboardPanel.toFloat());
    drawSectionTitle (g, filterPanel, "FILTERS", "per voice:  all oscillators  >  F1  >  F2 / F3", theme::filter1);

    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    g.drawText ("F2 / F3", routingLabelArea, juce::Justification::centredRight);
}

void AptumMainView::resized()
{
    auto bounds = getLocalBounds().reduced (margin);
    bounds.removeFromTop (4);

    // Header: logo | voicing strip ... page tabs | master
    headerArea = bounds.removeFromTop (52);
    master.setBounds (headerArea.removeFromRight (70).withTrimmedTop (-8).withTrimmedBottom (-4));
    headerArea.removeFromRight (18);
    pageTabs.setBounds (headerArea.removeFromRight (240).withSizeKeepingCentre (240, 30));
    headerArea.removeFromRight (14);
    {
        // Keys over Dark: one narrow column keeps the preset bar its width
        auto col = headerArea.removeFromRight (76).withSizeKeepingCentre (76, 48);
        keysToggle.setBounds (col.removeFromTop (24));
        darkToggle.setBounds (col);
    }
    headerArea = headerArea.withTrimmedLeft (4);
    voicingPanel.setBounds (headerArea.withTrimmedLeft (430).withWidth (VoicingPanel::compactWidth).withSizeKeepingCentre (VoicingPanel::compactWidth, 40));
    {
        auto presetArea = headerArea.withLeft (voicingPanel.getRight() + 12);
        presetBar.setBounds (presetArea.withSizeKeepingCentre (juce::jmin (presetArea.getWidth(), 240), 38));
    }
    bounds.removeFromTop (8);

    // Optional keyboard along the bottom
    if (keyboard.isVisible())
    {
        keyboardPanel = bounds.removeFromBottom (keyboardHeight - margin);
        bounds.removeFromBottom (margin);
    }

    // Lower row (always): filters | env
    auto lower = bounds.removeFromBottom (lowerRowHeight);
    bounds.removeFromBottom (margin);
    envArea = lower.removeFromRight (envPanelWidth);
    lower.removeFromRight (margin);
    filterPanel = lower;

    // Upper row: macros (every page) | page content
    auto upper = bounds;
    macroArea = upper.removeFromLeft (macroWidth);
    upper.removeFromLeft (margin);
    macroPanel.setBounds (macroArea.withTrimmedTop (titleHeight - 6).reduced (3, 0).withTrimmedBottom (10));

    // SYNTH page: sources | osc | lfo
    {
        auto b = upper;
        sourcesArea = b.removeFromLeft (sourcesWidth);
        b.removeFromLeft (margin);
        lfoArea = b.removeFromRight (lfoPanelWidth);
        b.removeFromRight (margin);
        oscArea = b;
    }
    for (auto* c : std::initializer_list<juce::Component*> { &sub1Card, &sub2Card, &noisePanel1, &noisePanel2 })
        c->setBounds (sourcesArea);

    // MOD page: matrix | arp, full height
    {
        auto b = upper;
        matrixArea = b.removeFromLeft (matrixWidth);
        b.removeFromLeft (margin);
        arpArea = b;
    }

    // FX page: the rack fills the upper row
    fxArea = upper;
    {
        auto b = fxArea.reduced (14, 0);
        b.removeFromTop (titleHeight);
        b.removeFromBottom (14);
        fxPanel.setBounds (b);
    }

    // --- Tabbed panels fill their card; tab strips + draggable titles overlay the title row ---
    for (auto& panel : oscPanels) panel->setBounds (oscArea);
    for (auto& panel : envPanels) panel->setBounds (envArea);
    for (auto& panel : lfoPanels) panel->setBounds (lfoArea);

    sourceTabs.setBounds (sourcesArea.getX() + 18, sourcesArea.getY() + (titleHeight - 24) / 2 + 2, 4 * 53, 24);

    auto tabsFor = [] (juce::Rectangle<int> area, int width)
    {
        return juce::Rectangle<int> (area.getX() + 18 + 100, area.getY() + (titleHeight - 24) / 2 + 2, width, 24);
    };
    oscTabs.setBounds (tabsFor (oscArea, 3 * 32).translated (-35, 0));   // leave a gap before the AMP ENV label
    envTabs.setBounds (tabsFor (envArea, 4 * 34));
    lfoTabs.setBounds (tabsFor (lfoArea, 4 * 34));

    auto handleFor = [] (juce::Rectangle<int> area) { return juce::Rectangle<int> (area.getX() + 12, area.getY() + 2, 102, titleHeight - 2); };
    envHandle.setBounds (handleFor (envArea));
    lfoHandle.setBounds (handleFor (lfoArea));

    // --- Filters: three cards side by side, routing selector in the title row ---
    {
        auto title = filterPanel.withHeight (titleHeight).reduced (18, 0);
        routingSelector.setBounds (title.removeFromRight (110).withSizeKeepingCentre (110, 24));
        title.removeFromRight (8);
        routingLabelArea = title.removeFromRight (64);

        auto b = filterPanel.reduced (14, 0);
        b.removeFromTop (titleHeight);
        b.removeFromBottom (14);
        const int gap = 14;
        const int cardW = (b.getWidth() - 2 * gap) / numFilters;
        for (int i = 0; i < numFilters; ++i)
        {
            filterCards[(size_t) i]->setBounds (b.removeFromLeft (cardW));
            b.removeFromLeft (gap);
        }
    }

    // --- Mod matrix + arp ---
    for (auto [area, comp] : { std::pair { matrixArea, (juce::Component*) &matrix }, std::pair { arpArea, (juce::Component*) &arpPanel } })
    {
        auto b = area.reduced (14, 0);
        b.removeFromTop (titleHeight);
        b.removeFromBottom (12);
        comp->setBounds (b);
    }

    // --- Keyboard ---
    {
        auto kb = keyboardPanel.reduced (12);
        auto strip = kb.removeFromLeft (236);
        kb.removeFromLeft (10);
        pitchWheel.setBounds (strip.removeFromLeft (34));
        strip.removeFromLeft (4);
        auto range = strip.removeFromLeft (52);
        bendUpSlider.setBounds (range.removeFromTop (range.getHeight() / 2 - 2));
        range.removeFromTop (4);
        bendDownSlider.setBounds (range);
        strip.removeFromLeft (8);
        modWheel.setBounds (strip.removeFromLeft (34));
        modHandle.setBounds (strip.withSizeKeepingCentre (strip.getWidth(), 36));
        keyboard.setBounds (kb);
        constexpr int numWhiteKeys = 43;   // C1..C7
        keyboard.setKeyWidth ((float) kb.getWidth() / (float) numWhiteKeys);
        keyboard.setScrollButtonsVisible (false);
    }

    wires.setBounds (getLocalBounds());
}

//==============================================================================
namespace
{
    juce::PropertiesFile::Options prefsOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName     = "Aptum";
        o.folderName          = "Gargoyle";
        o.filenameSuffix      = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }
}

bool AptumAudioProcessorEditor::loadDarkPreference()
{
    juce::PropertiesFile prefs (prefsOptions());
    return prefs.getBoolValue ("darkMode", false);
}

void AptumAudioProcessorEditor::saveDarkPreference (bool dark)
{
    juce::PropertiesFile prefs (prefsOptions());
    prefs.setValue ("darkMode", dark);
    prefs.saveIfNeeded();
}

AptumAudioProcessorEditor::AptumAudioProcessorEditor (AptumAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    if (followSavedTheme)
        theme::setDark (loadDarkPreference());
    lookAndFeel.refreshColours();
    buildView();

    setResizable (true, true);
    updateConstraints();

    // Reopen at the size the user last chose; otherwise at a size that fits the screen
    constexpr int w = AptumMainView::designWidth;
    const int h = view->getDesignHeight();
    double scale = 1.0;
    if (const int savedWidth = processorRef.getEditorWidth(); savedWidth > 0)
        scale = juce::jlimit (0.5, 1.5, (double) savedWidth / w);
    else if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        scale = juce::jlimit (0.5, 1.0, juce::jmin (0.94 * display->userArea.getWidth() / w, 0.9 * display->userArea.getHeight() / h));

    restoringSize = false;
    setSize (juce::roundToInt (w * scale), juce::roundToInt (h * scale));
}

void AptumAudioProcessorEditor::buildView()
{
    view = std::make_unique<AptumMainView> (processorRef);
    addAndMakeVisible (*view);

    // After adding children: sliders rebuild their text boxes on look-and-feel change
    setLookAndFeel (nullptr);
    setLookAndFeel (&lookAndFeel);

    // Keyboard shown / hidden: same scale, taller or shorter window
    view->onDesignHeightChanged = [this]
    {
        const double currentScale = (double) getWidth() / AptumMainView::designWidth;
        updateConstraints();
        setSize (getWidth(), juce::roundToInt (view->getDesignHeight() * currentScale));
        resized();   // the size may not change when the host refuses; still relayout the view
    };

    // Rebuild asynchronously: the click comes from a button inside the view we're about to delete
    view->onThemeChanged = [this] (bool dark)
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<AptumAudioProcessorEditor> (this), dark]
        {
            if (safe != nullptr)
                safe->applyTheme (dark);
        });
    };
}

void AptumAudioProcessorEditor::applyTheme (bool dark)
{
    theme::setDark (dark);
    saveDarkPreference (dark);

    // Colours are cached all over (setColour, constructor accents): rebuild the view from scratch.
    // All state lives in the processor / APVTS, so nothing is lost.
    const int page = view->getPage();
    setLookAndFeel (nullptr);
    view.reset();
    lookAndFeel.refreshColours();
    buildView();
    view->setPage (page);
    resized();
}

void AptumAudioProcessorEditor::updateConstraints()
{
    constexpr int w = AptumMainView::designWidth;
    const int h = view->getDesignHeight();
    setResizeLimits (w / 2, h / 2, w * 3 / 2, h * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) w / (double) h);
}

AptumAudioProcessorEditor::~AptumAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void AptumAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) AptumMainView::designWidth;
    view->setBounds (0, 0, AptumMainView::designWidth, view->getDesignHeight());
    view->setTransform (juce::AffineTransform::scale (scale));

    if (! restoringSize)
        processorRef.setEditorWidth (getWidth());
}
