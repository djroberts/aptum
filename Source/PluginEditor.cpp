#include "PluginEditor.h"
#include "Parameters.h"
#include "ui/Theme.h"
#include "dsp/ModMatrix.h"

using namespace aptum;

namespace
{
    constexpr int subPanelWidth  = 250;
    constexpr int noisePanelWidth = 230;
    constexpr int oscPanelWidth  = 758;
    constexpr int envPanelWidth  = 318;
    constexpr int matrixWidth    = 560;
    constexpr int voicingWidth   = 230;
    constexpr int filterPanelHeight = 286;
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
AptumMainView::AptumMainView (AptumAudioProcessor& p)
    : processor (p),
      sub1Card (p.apvts, 0, theme::sub1),
      sub2Card (p.apvts, 1, theme::sub2),
      noisePanel (p.apvts, theme::noise),
      voicingPanel (p.apvts, theme::pitch),
      oscTabs ({ "1", "2", "3" }, { theme::saw, theme::pulse, theme::tri }),
      envTabs ({ "1", "2", "3", "4" }, { theme::env }),
      lfoTabs ({ "1", "2", "3", "4" }, { theme::lfo }),
      envHandle (theme::env),
      lfoHandle (theme::lfo),
      routingSelector (p.apvts, ParamIDs::filterRouting, theme::filter2, "Filter 2 / 3: series (F2 then F3) or parallel (F2 + F3)"),
      matrix (p.apvts),
      arpPanel (p.apvts, [&p] { return p.getArp().getCurrentNote(); }, theme::arp),
      matrixTabs ({ "MATRIX", "ARP" }, { theme::lfo, theme::arp }),
      fxPanel (p.apvts),
      master  (p.apvts, ParamIDs::masterGain, "Master",  theme::master),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    tooltips.setOpaque (false);   // rounded bubble + shadow: let the view show through the corners

    const juce::Colour oscAccents[] = { theme::saw, theme::pulse, theme::tri };
    for (int i = 0; i < numOscs; ++i)
        oscPanels[(size_t) i] = std::make_unique<OscPanel> (p.apvts, i, [&p] { return p.getBank(); }, oscAccents[i]);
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

    for (auto* c : std::initializer_list<juce::Component*> { &sub1Card, &sub2Card, &noisePanel, &voicingPanel, &routingSelector, &matrix, &master, &keyboard })
        addAndMakeVisible (c);

    // Tab strips and draggable titles sit on top of the panels' title rows
    addChildComponent (arpPanel);
    for (auto* c : std::initializer_list<juce::Component*> { &oscTabs, &envTabs, &lfoTabs, &matrixTabs, &envHandle, &lfoHandle })
        addAndMakeVisible (c);
    matrixTabs.onChange = [this] (int i) { showMatrixOrArp (i); };
    oscTabs.onChange = [this] (int i) { showOsc (i); repaint(); };
    envTabs.onChange = [this] (int i) { showEnv (i); };
    lfoTabs.onChange = [this] (int i) { showLfo (i); };
    showOsc (0);
    showEnv (0);
    showLfo (0);

    for (auto* h : { &envHandle, &lfoHandle })
    {
        h->onDrag = [this] (int s, const juce::MouseEvent& e) { sourceDragged (s, e); };
        h->onDrop = [this] (int s, const juce::MouseEvent& e) { sourceDropped (s, e); };
    }

    addChildComponent (fxPanel);
    addAndMakeVisible (fxToggle);
    fxToggle.onClick = [this] { showFx (fxToggle.getToggleState()); };

    addAndMakeVisible (wires);   // last: drawn above everything, never takes clicks

    keyboard.setAvailableRange (24, 96);
    keyboard.setLowestVisibleKey (24);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colours::white);
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, theme::textStrong);
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, theme::panelBorder);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::pitch.withAlpha (0.18f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::pitch.withAlpha (0.75f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, theme::panel);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, theme::textMuted);

    collectKnobs (*this);
    setSize (designWidth, designHeight);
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

void AptumMainView::showMatrixOrArp (int index)
{
    matrix.setVisible (index == 0);
    arpPanel.setVisible (index == 1);
    repaint (matrixArea);
}

void AptumMainView::showFx (bool show)
{
    fxToggle.setToggleState (show, juce::dontSendNotification);
    fxPanel.setVisible (show);
    for (auto& card : filterCards)
        card->setVisible (! show);
    for (auto* c : std::initializer_list<juce::Component*> { &routingSelector, &voicingPanel, &matrixTabs })
        c->setVisible (! show);
    if (show)
    {
        matrix.setVisible (false);
        arpPanel.setVisible (false);
    }
    else
    {
        showMatrixOrArp (matrixTabs.getSelected());
    }
    repaint();
}

//==============================================================================
void AptumMainView::timerCallback()
{
    // Arp running while the matrix is shown: dot on the ARP tab
    matrixTabs.setBadge (1, processor.apvts.getRawParameterValue (ParamIDs::arpOn)->load() > 0.5f, theme::arp);
    fxToggle.setActiveDot (fxPanel.anyActive());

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
            matrixTabs.setSelected (0);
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
            matrixTabs.setSelected (0);
            matrix.showSlot (m);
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
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0.0f, 0.0f,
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
    g.drawText ("bread & butter poly synth", brand, juce::Justification::topLeft);

    // Panels
    const bool fx = fxPanel.isVisible();
    for (auto r : { subPanel, noiseArea, oscArea, envArea, lfoArea, keyboardPanel })
        AptumLookAndFeel::drawCard (g, r.toFloat());
    if (fx)
    {
        AptumLookAndFeel::drawCard (g, fxArea.toFloat());
        drawSectionTitle (g, fxArea, "EFFECTS", "in series, left to right  -  drag a card by its header to swap", theme::tri);
    }
    else
    {
        for (auto r : { filterPanel, voicingArea, matrixArea })
            AptumLookAndFeel::drawCard (g, r.toFloat());
    }

    drawSectionTitle (g, subPanel, "SUB", "locked to osc 1", theme::sub1);
    drawSectionTitle (g, noiseArea, "NOISE", "per voice", theme::noise);
    const juce::Colour oscAccents[] = { theme::saw, theme::pulse, theme::tri };
    drawSectionTitle (g, oscArea, "OSC " + juce::String (oscTabs.getSelected() + 1), {}, oscAccents[oscTabs.getSelected()]);
    if (fx)
        return;

    drawSectionTitle (g, filterPanel, "FILTERS", "per voice:  all oscillators  >  F1  >  F2 / F3", theme::filter1);
    drawSectionTitle (g, voicingArea, "VOICING", {}, theme::pitch);
    if (matrixTabs.getSelected() == 0)
        drawSectionTitle (g, matrixArea, "MOD MATRIX", "drag an ENV / LFO title onto any knob", theme::lfo);
    else
        drawSectionTitle (g, matrixArea, "ARPEGGIATOR", {}, theme::arp);

    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    g.drawText ("F2 / F3", routingLabelArea, juce::Justification::centredRight);
}

void AptumMainView::resized()
{
    auto bounds = getLocalBounds().reduced (margin);
    bounds.removeFromTop (4);

    headerArea = bounds.removeFromTop (52);
    master.setBounds (headerArea.removeFromRight (70).withTrimmedTop (-8).withTrimmedBottom (-4));
    headerArea.removeFromRight (14);
    fxToggle.setBounds (headerArea.removeFromRight (64).withSizeKeepingCentre (64, 30));
    headerArea = headerArea.withTrimmedLeft (4);
    bounds.removeFromTop (8);

    keyboardPanel = bounds.removeFromBottom (110);
    bounds.removeFromBottom (margin);
    auto row2 = bounds.removeFromBottom (filterPanelHeight);
    bounds.removeFromBottom (margin);
    fxArea = row2;
    {
        auto b = fxArea.reduced (14, 0);
        b.removeFromTop (titleHeight);
        b.removeFromBottom (14);
        fxPanel.setBounds (b);
    }

    noiseArea = bounds.removeFromLeft (noisePanelWidth);
    bounds.removeFromLeft (margin);
    noisePanel.setBounds (noiseArea);
    subPanel = bounds.removeFromLeft (subPanelWidth);
    bounds.removeFromLeft (margin);
    oscArea = bounds.removeFromLeft (oscPanelWidth);
    bounds.removeFromLeft (margin);
    envArea = bounds.removeFromLeft (envPanelWidth);
    bounds.removeFromLeft (margin);
    lfoArea = bounds;

    matrixArea = row2.removeFromRight (matrixWidth);
    row2.removeFromRight (margin);
    voicingArea = row2.removeFromRight (voicingWidth);
    row2.removeFromRight (margin);
    voicingPanel.setBounds (voicingArea);
    filterPanel = row2;

    // --- Subs (two rows) ---
    {
        auto b = subPanel.reduced (14, 0);
        b.removeFromTop (titleHeight);
        b.removeFromBottom (14);

        const int gap = 12;
        const int cardH = (b.getHeight() - gap) / 2;
        sub1Card.setBounds (b.removeFromTop (cardH));
        b.removeFromTop (gap);
        sub2Card.setBounds (b);
    }

    // --- Tabbed panels fill their card; tab strips + draggable titles overlay the title row ---
    for (auto& panel : oscPanels) panel->setBounds (oscArea);
    for (auto& panel : envPanels) panel->setBounds (envArea);
    for (auto& panel : lfoPanels) panel->setBounds (lfoArea);

    auto tabsFor = [] (juce::Rectangle<int> area, int width)
    {
        return juce::Rectangle<int> (area.getX() + 18 + 100, area.getY() + (titleHeight - 24) / 2 + 2, width, 24);
    };
    oscTabs.setBounds (tabsFor (oscArea, 3 * 44));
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

    // --- Mod matrix ---
    {
        auto b = matrixArea.reduced (14, 0);
        b.removeFromTop (titleHeight);
        b.removeFromBottom (12);
        matrix.setBounds (b);
        arpPanel.setBounds (b);

        auto title = matrixArea.withHeight (titleHeight).reduced (18, 0);
        matrixTabs.setBounds (title.removeFromRight (150).withSizeKeepingCentre (150, 24).translated (0, 2));
    }

    // --- Keyboard ---
    {
        auto kb = keyboardPanel.reduced (12);
        keyboard.setBounds (kb);
        constexpr int numWhiteKeys = 43;   // C1..C7
        keyboard.setKeyWidth ((float) kb.getWidth() / (float) numWhiteKeys);
        keyboard.setScrollButtonsVisible (false);
    }

    wires.setBounds (getLocalBounds());
}

//==============================================================================
AptumAudioProcessorEditor::AptumAudioProcessorEditor (AptumAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), view (p)
{
    addAndMakeVisible (view);

    // After adding children: sliders rebuild their text boxes on look-and-feel change
    setLookAndFeel (&lookAndFeel);

    constexpr int w = AptumMainView::designWidth, h = AptumMainView::designHeight;
    setResizable (true, true);
    setResizeLimits (w / 2, h / 2, w * 3 / 2, h * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) w / (double) h);

    // Reopen at the size the user last chose; otherwise at a size that fits the screen
    double scale = 1.0;
    if (const int savedWidth = processorRef.getEditorWidth(); savedWidth > 0)
        scale = juce::jlimit (0.5, 1.5, (double) savedWidth / w);
    else if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        scale = juce::jlimit (0.5, 1.0, juce::jmin (0.94 * display->userArea.getWidth() / w, 0.9 * display->userArea.getHeight() / h));

    restoringSize = false;
    setSize (juce::roundToInt (w * scale), juce::roundToInt (h * scale));
}

AptumAudioProcessorEditor::~AptumAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void AptumAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) AptumMainView::designWidth;
    view.setBounds (0, 0, AptumMainView::designWidth, AptumMainView::designHeight);
    view.setTransform (juce::AffineTransform::scale (scale));

    if (! restoringSize)
        processorRef.setEditorWidth (getWidth());
}
