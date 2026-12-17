#include "LfoPanel.h"
#include "Theme.h"
#include "../Parameters.h"
#include "../dsp/Lfo.h"
#include "../dsp/ModMatrix.h"

namespace aptum
{

namespace
{
    // Fixed pseudo-random steps so the random shapes have something representative to draw
    constexpr float drawRandoms[] = { 0.55f, -0.35f, 0.85f, -0.75f, 0.15f, -0.2f, 0.7f, -0.55f, 0.3f };

    /** Shape value for drawing: random shapes use 4 steps per drawn cycle. */
    float drawValue (int shape, double p)
    {
        if (shape == LfoSampleHold || shape == LfoSmoothRandom)
        {
            const double steps = p * 4.0;
            const int k = juce::jlimit (0, 3, (int) steps);
            return lfoShapeValue (shape, steps - k, drawRandoms[k], drawRandoms[k + 1]);
        }
        return lfoShapeValue (shape, p, 0.0f, 0.0f);
    }

    void drawShapeIcon (juce::Graphics& g, int shape, juce::Rectangle<float> r, float thickness)
    {
        juce::Path p;
        constexpr int n = 40;
        for (int i = 0; i <= n; ++i)
        {
            const double ph = (double) i / n * 0.9999;
            const float x = r.getX() + r.getWidth() * (float) i / (float) n;
            const float y = r.getCentreY() - drawValue (shape, ph) * r.getHeight() * 0.5f;
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        g.strokePath (p, { thickness, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded });
    }
}

//==============================================================================
LfoShapeSelector::LfoShapeSelector (juce::RangedAudioParameter& param, juce::Colour c)
    : accent (c),
      attachment (param, [this] (float v) { selected = juce::jlimit (0, NumLfoShapes - 1, juce::roundToInt (v)); repaint(); })
{
    attachment.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("LFO shape: sine, triangle, saw up, saw down, square, sample & hold, smooth random");
}

juce::Rectangle<float> LfoShapeSelector::segment (int index) const
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    const float w = b.getWidth() / (float) NumLfoShapes;
    return b.withX (b.getX() + w * (float) index).withWidth (w).reduced (1.5f);
}

void LfoShapeSelector::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (theme::track);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);

    for (int i = 0; i < NumLfoShapes; ++i)
    {
        auto seg = segment (i);
        const bool on = i == selected;
        if (on)
        {
            g.setColour (accent);
            g.fillRoundedRectangle (seg, seg.getHeight() * 0.5f);
        }
        g.setColour (on ? juce::Colours::white : theme::textMuted);
        drawShapeIcon (g, i, seg.withSizeKeepingCentre (juce::jmin (22.0f, seg.getWidth() - 10.0f), seg.getHeight() * 0.42f), 1.8f);
    }
}

void LfoShapeSelector::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < NumLfoShapes; ++i)
        if (segment (i).contains (e.position))
            attachment.setValueAsCompleteGesture ((float) i);
}

//==============================================================================
LfoDisplay::LfoDisplay (juce::AudioProcessorValueTreeState& s, const ModContext& c, int i, juce::Colour a)
    : state (s), context (c), index (i), accent (a)
{
    setInterceptsMouseClicks (false, false);
    voicePhases.fill (-1.0f);
    startTimerHz (30);
}

void LfoDisplay::timerCallback()
{
    if (! isShowing())
        return;

    auto v = [this] (const char* key) { return state.getRawParameterValue (ParamIDs::lfoID (index, key))->load(); };
    const std::array<float, 6> now { v ("shape"), v ("phase"), v ("smooth"), v ("delay"), v ("fade"), v ("trigger") };
    const float p = context.uiLfoPhase[(size_t) index].load (std::memory_order_relaxed);

    static_assert (std::tuple_size_v<decltype (voicePhases)> == ModContext::maxUiVoices);
    std::array<float, ModContext::maxUiVoices> phases {};
    for (size_t k = 0; k < phases.size(); ++k)
        phases[k] = context.uiVoiceLfoPhase[(size_t) index][k].load (std::memory_order_relaxed);

    // Only the last few notes played; more dots just becomes a mess
    const auto keep = context.newestVoices (phases, ModContext::maxDrawnVoices);
    bool voicesChanged = false;
    for (size_t k = 0; k < voicePhases.size(); ++k)
    {
        const float vp = keep[k] ? phases[k] : -1.0f;
        voicesChanged = voicesChanged || ! juce::exactlyEqual (vp, voicePhases[k]);
        voicePhases[k] = vp;
    }

    // Wired = some matrix slot routes this LFO to a destination
    bool isWired = false;
    for (int m = 0; m < numModSlots && ! isWired; ++m)
        isWired = juce::roundToInt (state.getRawParameterValue (ParamIDs::modID (m, "src"))->load()) == SrcLfo1 + index
               && juce::roundToInt (state.getRawParameterValue (ParamIDs::modID (m, "dst"))->load()) > 0
               && state.getRawParameterValue (ParamIDs::modID (m, "on"))->load() > 0.5f;

    if (now != last || ! juce::exactlyEqual (p, livePhase) || voicesChanged || isWired != wired)
    {
        wired = isWired;
        // Random shapes: follow the phase across 4 cycles and record the real output
        auto rel = [] (float ph, float off) { const double r = (double) ph - off; return r - std::floor (r); };
        if (p < 0.0f)
        {
            trace.clear();
            fastLfo = false;
        }
        else if (livePhase < 0.0f || ! juce::exactlyEqual (now[0], last[0]))
        {
            trace.clear();
            sweep = rel (p, now[1]);
        }
        else
        {
            double delta = rel (p, now[1]) - rel (livePhase, last[1]);
            if (delta < 0.0) delta += 1.0;   // wrapped into the next cycle
            fastLfo = delta > 0.25;          // >~7 Hz at 30 fps: a trace would alias
            sweep += delta;
        }

        if (p >= 0.0f)
        {
            trace.push_back ({ sweep, context.uiLfoValue[(size_t) index].load (std::memory_order_relaxed) });
            const auto oldest = std::find_if (trace.begin(), trace.end(), [this] (const TracePoint& t) { return t.pos > sweep - 3.9; });
            trace.erase (trace.begin(), oldest);
        }
        last = now;
        livePhase = p;
        repaint();
    }
}

void LfoDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (theme::grid.withAlpha (0.55f));
    g.fillRoundedRectangle (area, 12.0f);

    auto plot = area.reduced (14.0f, 16.0f);
    g.setColour (theme::panelBorder);
    g.drawHorizontalLine ((int) plot.getCentreY(), plot.getX(), plot.getRight());
    for (int i = 1; i < 4; ++i)
        g.drawVerticalLine ((int) (plot.getX() + plot.getWidth() * (float) i / 4.0f), plot.getY(), plot.getBottom());

    const int shape = juce::roundToInt (last[0]);
    const float smooth = last[2];
    const bool oneShot = juce::roundToInt (last[5]) == LfoOneShot;

    // One cycle as it is evaluated (the phase knob shifts the start point), smoothed like the engine.
    // Random shapes draw 4 cycles (one random step each), so the width spans 4 LFO periods.
    const bool randomShape = shape == LfoSampleHold || shape == LfoSmoothRandom;
    const float cyclesDrawn = randomShape ? 4.0f : 1.0f;
    constexpr int n = 240;
    std::array<float, n + 1> ys {};
    const double drawOffset = (double) last[1] / cyclesDrawn;   // phase knob shifts within one cycle
    float y = drawValue (shape, std::fmod (drawOffset, 1.0));
    const float alpha = smooth > 0.0f ? 1.0f - std::exp (-1.0f / (smooth * 0.25f * (float) n / cyclesDrawn)) : 1.0f;
    for (int pass = 0; pass < 2; ++pass)   // second pass: settled (periodic) smoothing
        for (int i = 0; i <= n; ++i)
        {
            double ph = (double) i / n * 0.99999 + drawOffset;
            ph -= std::floor (ph);
            y += (drawValue (shape, ph) - y) * alpha;
            ys[(size_t) i] = y;
        }

    auto toY = [&plot] (float v) { return plot.getCentreY() - v * plot.getHeight() * 0.5f; };
    auto sweepX = [&plot] (double pos) { return plot.getX() + plot.getWidth() * (float) (std::fmod (pos, 4.0) / 4.0); };
    const bool live = wired && livePhase >= 0.0f;   // unwired: just the shape, no live dots
    const bool tracing = randomShape && live && ! fastLfo && ! trace.empty();

    if (tracing)
    {
        // Real output, sweeping left to right; the gap ahead of the dot is where the old sweep is erased
        juce::Path line;
        float prevX = 0.0f;
        for (size_t k = 0; k < trace.size(); ++k)
        {
            const float x = sweepX (trace[k].pos), py = toY (trace[k].value);
            (k == 0 || x < prevX) ? line.startNewSubPath (x, py) : line.lineTo (x, py);
            prevX = x;
        }
        g.setColour (accent);
        g.strokePath (line, { 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    else
    {
        juce::Path line;
        for (int i = 0; i <= n; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) n;
            i == 0 ? line.startNewSubPath (x, toY (ys[(size_t) i])) : line.lineTo (x, toY (ys[(size_t) i]));
        }

        juce::Path fill (line);
        fill.lineTo (plot.getRight(), plot.getCentreY());
        fill.lineTo (plot.getX(), plot.getCentreY());
        fill.closeSubPath();
        g.setColour (accent.withAlpha (0.14f));
        g.fillPath (fill);
        g.setColour (accent);
        g.strokePath (line, { 2.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded });
    }

    auto curvePoint = [&] (float phase)
    {
        double rel = phase - last[1];
        rel -= std::floor (rel);
        const int i = juce::jlimit (0, n, juce::roundToInt (rel * n));
        return juce::Point<float> (plot.getX() + plot.getWidth() * (float) i / (float) n, toY (ys[(size_t) i]));
    };

    // Poly: the other sounding voices, smaller and behind the newest voice's dot. Random shapes
    // are skipped: every voice has its own random steps, so they don't sit on the drawn curve.
    // Voices on (nearly) the same spot as an already drawn dot are drawn once.
    if (live && ! randomShape)
    {
        std::array<juce::Point<float>, std::tuple_size_v<decltype (voicePhases)> + 1> drawn;
        size_t numDrawn = 0;
        drawn[numDrawn++] = curvePoint (livePhase);
        for (float vp : voicePhases)
        {
            if (vp < 0.0f)
                continue;
            const auto pt = curvePoint (vp);
            if (std::any_of (drawn.begin(), drawn.begin() + (std::ptrdiff_t) numDrawn,
                             [pt] (juce::Point<float> d) { return d.getDistanceFrom (pt) < 4.0f; }))
                continue;
            drawn[numDrawn++] = pt;
            auto dot = juce::Rectangle<float> (8.0f, 8.0f).withCentre (pt);
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillEllipse (dot);
            g.setColour (accent.withAlpha (0.7f));
            g.drawEllipse (dot, 1.8f);
        }
    }

    // Live position
    if (live)
    {
        juce::Point<float> pt;
        if (tracing)
        {
            pt = { sweepX (trace.back().pos), toY (trace.back().value) };
        }
        else if (randomShape)
        {
            const int i = juce::jlimit (0, n, juce::roundToInt (std::fmod (sweep, 4.0) / 4.0 * n));
            pt = { plot.getX() + plot.getWidth() * (float) i / (float) n, toY (ys[(size_t) i]) };
        }
        else
        {
            pt = curvePoint (livePhase);
        }
        g.setColour (accent.withAlpha (0.25f));
        g.drawVerticalLine ((int) pt.x, plot.getY(), plot.getBottom());
        auto dot = juce::Rectangle<float> (12.0f, 12.0f).withCentre (pt);
        g.setColour (juce::Colours::white);
        g.fillEllipse (dot);
        g.setColour (accent);
        g.drawEllipse (dot, 2.4f);
    }

    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.0f, true));
    if (oneShot)
        g.drawText ("ONE SHOT", area.reduced (10.0f, 6.0f), juce::Justification::topRight);
}

//==============================================================================
LfoPanel::LfoPanel (juce::AudioProcessorValueTreeState& s, const ModContext& ctx, int i, juce::Colour accent)
    : shape (*s.getParameter (ParamIDs::lfoID (i, "shape")), accent),
      display (s, ctx, i, accent),
      trigger (s, ParamIDs::lfoID (i, "trigger"), accent,
               "Free: runs continuously (locks to the host beat when synced)\nRetrigger: restarts on every note\nOne Shot: one cycle per note, then holds"),
      rate     (s, ParamIDs::lfoID (i, "rate"),     "Rate",   accent),
      division (s, ParamIDs::lfoID (i, "division"), "Rate",   accent),
      phase    (s, ParamIDs::lfoID (i, "phase"),    "Phase",  accent),
      delay    (s, ParamIDs::lfoID (i, "delay"),    "Delay",  accent),
      fade     (s, ParamIDs::lfoID (i, "fade"),     "Fade",   accent),
      smooth   (s, ParamIDs::lfoID (i, "smooth"),   "Smooth", accent),
      volume   (s, ParamIDs::lfoID (i, "volume"),   "Volume", accent)
{
    sync.setButtonText ("SYNC");
    mono.setButtonText ("MONO");
    sync.setTooltip ("Lock the rate to the host tempo (straight, dotted, triplet)");
    mono.setTooltip ("Mono: one LFO shared by all voices. Off: every voice has its own LFO");
    for (auto* t : { &sync, &mono })
    {
        t->setColour (juce::ToggleButton::tickColourId, accent);
        t->onStateChange = [this] { updateLook(); };
    }

    for (auto* c : std::initializer_list<juce::Component*> { &shape, &display, &sync, &mono, &trigger,
                                                             &rate, &division, &phase, &delay, &fade, &smooth, &volume })
        addAndMakeVisible (c);

    syncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::lfoID (i, "sync"), sync);
    monoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::lfoID (i, "mono"), mono);
    updateLook();
}

void LfoPanel::updateLook()
{
    const bool synced = sync.getToggleState();
    rate.setVisible (! synced);
    division.setVisible (synced);
}

void LfoPanel::paint (juce::Graphics& g)
{
    g.setColour (theme::textMuted);
    g.setFont (theme::font (10.5f, true));
    g.drawText ("TRIGGER", triggerLabel, juce::Justification::centredRight);
}

void LfoPanel::resized()
{
    auto b = getLocalBounds().reduced (18, 0);
    b.removeFromTop (40);   // title row (editor)
    b.removeFromBottom (14);

    shape.setBounds (b.removeFromTop (30));
    b.removeFromTop (10);

    auto knobs = b.removeFromBottom (90);
    b.removeFromBottom (8);
    auto toggles = b.removeFromBottom (26);
    b.removeFromBottom (10);
    display.setBounds (b);

    sync.setBounds (toggles.removeFromLeft (76));
    toggles.removeFromLeft (6);
    mono.setBounds (toggles.removeFromLeft (80));
    trigger.setBounds (toggles.removeFromRight (104).withSizeKeepingCentre (104, 24));
    toggles.removeFromRight (6);
    triggerLabel = toggles;

    const int w = knobs.getWidth() / 6;
    auto first = knobs.removeFromLeft (w);
    rate.setBounds (first);
    division.setBounds (first);
    for (auto* k : { &phase, &delay, &fade, &smooth, &volume })
        k->setBounds (knobs.removeFromLeft (w));
}

} // namespace aptum
