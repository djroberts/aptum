#include "EnvelopeDisplay.h"
#include "Theme.h"
#include "../Parameters.h"
#include "../dsp/Envelope.h"

namespace aptum
{

namespace
{
    const char* const envKeys[] = { "attack", "decay", "sustain", "release", "attack_curve", "decay_curve", "release_curve" };
}

EnvelopeDisplay::EnvelopeDisplay (juce::AudioProcessorValueTreeState& s, const ModContext& c, int index, juce::Colour a)
    : state (s), context (c), envIndex (index), accent (a)
{
    voicePos.fill (-1.0f);
    startTimerHz (30);
}

void EnvelopeDisplay::timerCallback()
{
    if (! isShowing())
        return;

    std::array<float, 7> now {};
    for (size_t i = 0; i < now.size(); ++i)
        now[i] = state.getRawParameterValue (ParamIDs::envID (envIndex, envKeys[i]))->load();

    std::array<float, ModContext::maxUiVoices> pos {};
    for (size_t v = 0; v < pos.size(); ++v)
        pos[v] = context.uiVoiceEnvPos[(size_t) envIndex][v].load (std::memory_order_relaxed);

    // Only the last few notes played; more dots just becomes a mess
    const auto keep = context.newestVoices (pos, ModContext::maxDrawnVoices);
    bool voicesChanged = false;
    for (size_t v = 0; v < pos.size(); ++v)
    {
        const float p = keep[v] ? pos[v] : -1.0f;
        voicesChanged = voicesChanged || ! juce::exactlyEqual (p, voicePos[v]);
        voicePos[v] = p;
    }

    if (now != last || voicesChanged)
    {
        last = now;
        repaint();
    }
}

EnvelopeDisplay::Geo EnvelopeDisplay::geometry() const
{
    auto plot = getLocalBounds().toFloat().reduced (14.0f, 18.0f);
    Geo g {};
    const float a = getParam ("attack"), d = getParam ("decay"), r = getParam ("release");
    g.s = getParam ("sustain");
    g.ca = getParam ("attack_curve");
    g.cd = getParam ("decay_curve");
    g.cr = getParam ("release_curve");

    // Square-root time compression keeps short and long times readable
    const float wa = std::sqrt (a), wd = std::sqrt (d), wr = std::sqrt (r);
    const float hold = std::sqrt (10000.0f) * 0.35f;
    const float total = juce::jmax (wa + wd + hold + wr, std::sqrt (10000.0f) * 1.2f);
    g.k = plot.getWidth() / total;
    g.x0 = plot.getX();
    g.xA = g.x0 + wa * g.k;
    g.xD = g.xA + wd * g.k;
    g.xS = g.xD + hold * g.k;
    g.xR = g.xS + wr * g.k;
    g.top = plot.getY();
    g.bottom = plot.getBottom();
    return g;
}

float EnvelopeDisplay::getParam (const char* key) const
{
    return state.getRawParameterValue (ParamIDs::envID (envIndex, key))->load();
}

void EnvelopeDisplay::setParam (const char* key, float value)
{
    if (auto* p = state.getParameter (ParamIDs::envID (envIndex, key)))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

juce::Point<float> EnvelopeDisplay::handlePos (int handle, const Geo& g) const
{
    const float h = g.bottom - g.top;
    auto yFor = [&] (float level) { return g.bottom - level * h; };
    auto mid = [&] (float from, float to, float curve) { return from + (to - from) * envCurve (0.5f, curve); };
    switch (handle)
    {
        case 0: return { g.xA, g.top };
        case 1: return { g.xD, yFor (g.s) };
        case 2: return { g.xS, yFor (g.s) };
        case 3: return { g.xR, g.bottom };
        case 4: return { (g.x0 + g.xA) * 0.5f, yFor (mid (0.0f, 1.0f, g.ca)) };
        case 5: return { (g.xA + g.xD) * 0.5f, yFor (mid (1.0f, g.s, g.cd)) };
        default: return { (g.xS + g.xR) * 0.5f, yFor (mid (g.s, 0.0f, g.cr)) };
    }
}

int EnvelopeDisplay::handleAt (juce::Point<float> p) const
{
    const auto geo = geometry();
    int best = -1;
    float bestDist = 11.0f;
    for (int i : { 0, 1, 2, 3, 4, 5, 6 })
    {
        const float dist = handlePos (i, geo).getDistanceFrom (p);
        if (dist < bestDist) { bestDist = dist; best = i; }
    }
    return best;
}

void EnvelopeDisplay::mouseMove (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    if (h != hoverHandle)
    {
        hoverHandle = h;
        setMouseCursor (h < 0 ? juce::MouseCursor::NormalCursor
                              : (h >= 4 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor));
        repaint();
    }
}

void EnvelopeDisplay::mouseDown (const juce::MouseEvent& e)
{
    dragHandle = handleAt (e.position);
    if (dragHandle < 0)
        return;

    dragK = geometry().k;
    static const char* const keysFor[7][2] = { { "attack", nullptr }, { "decay", "sustain" }, { "sustain", nullptr }, { "release", nullptr },
                                               { "attack_curve", nullptr }, { "decay_curve", nullptr }, { "release_curve", nullptr } };
    for (auto* key : keysFor[dragHandle])
        if (key != nullptr)
            if (auto* p = state.getParameter (ParamIDs::envID (envIndex, key)))
                p->beginChangeGesture();
}

void EnvelopeDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragHandle < 0)
        return;

    const auto geo = geometry();
    const float h = geo.bottom - geo.top;
    const float level = juce::jlimit (0.0f, 1.0f, (geo.bottom - e.position.y) / h);
    auto timeFrom = [&] (float xStart, float xNow)
    {
        const float w = juce::jmax (0.0f, (xNow - xStart) / dragK);
        return w * w;
    };

    switch (dragHandle)
    {
        case 0: setParam ("attack", timeFrom (geo.x0, e.position.x)); break;
        case 1: setParam ("decay", timeFrom (geo.xA, e.position.x)); setParam ("sustain", level); break;
        case 2: setParam ("sustain", level); break;
        case 3: setParam ("release", timeFrom (geo.xS, e.position.x)); break;
        default:
        {
            // Midpoint of a stage sits at f = 1 / (1 + exp (-k / 2)); invert for the dragged height
            float from = 0.0f, to = 1.0f;
            const char* key = "attack_curve";
            if (dragHandle == 5) { from = 1.0f; to = geo.s; key = "decay_curve"; }
            if (dragHandle == 6) { from = geo.s; to = 0.0f; key = "release_curve"; }
            if (std::abs (to - from) < 0.02f)
                break;
            const float f = juce::jlimit (0.02f, 0.98f, (level - from) / (to - from));
            setParam (key, juce::jlimit (-1.0f, 1.0f, 2.0f * std::log (f / (1.0f - f)) / 7.0f));
            break;
        }
    }
    repaint();
}

void EnvelopeDisplay::mouseUp (const juce::MouseEvent&)
{
    if (dragHandle >= 0)
    {
        static const char* const keysFor[7][2] = { { "attack", nullptr }, { "decay", "sustain" }, { "sustain", nullptr }, { "release", nullptr },
                                                   { "attack_curve", nullptr }, { "decay_curve", nullptr }, { "release_curve", nullptr } };
        for (auto* key : keysFor[dragHandle])
            if (key != nullptr)
                if (auto* p = state.getParameter (ParamIDs::envID (envIndex, key)))
                    p->endChangeGesture();
    }
    dragHandle = -1;
}

void EnvelopeDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    g.setColour (theme::grid.withAlpha (0.55f));
    g.fillRoundedRectangle (area, 12.0f);

    auto plot = area.reduced (14.0f, 18.0f);

    g.setColour (theme::panelBorder);
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine ((int) (plot.getY() + plot.getHeight() * (float) i / 4.0f), plot.getX(), plot.getRight());

    const auto geo = geometry();
    const float x0 = geo.x0, xA = geo.xA, xD = geo.xD, xS = geo.xS, xR = geo.xR;
    const float top = geo.top, bottom = geo.bottom;
    const float s = geo.s, ca = geo.ca, cd = geo.cd, cr = geo.cr;
    auto yFor = [&] (float level) { return bottom - level * plot.getHeight(); };
    const float yS = yFor (s);

    // Level at a curved stage: from -> to over x0..x1
    auto stageLevel = [] (float from, float to, float curve, float t) { return from + (to - from) * envCurve (t, curve); };

    juce::Path line;
    line.startNewSubPath (x0, bottom);
    auto addStage = [&] (float xStart, float xEnd, float from, float to, float curve)
    {
        const int steps = juce::jlimit (1, 64, (int) ((xEnd - xStart) / 2.0f));
        for (int i = 1; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            line.lineTo (xStart + (xEnd - xStart) * t, yFor (stageLevel (from, to, curve, t)));
        }
    };
    addStage (x0, xA, 0.0f, 1.0f, ca);
    addStage (xA, xD, 1.0f, s, cd);
    line.lineTo (xS, yS);
    addStage (xS, xR, s, 0.0f, cr);

    juce::Path fill (line);
    fill.lineTo (xR, bottom);
    fill.closeSubPath();

    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.28f), 0.0f, top,
                                             accent.withAlpha (0.02f), 0.0f, bottom, false));
    g.fillPath (fill);

    g.setColour (accent);
    g.strokePath (line, { 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });

    // Nodes (drag) and curve handles (drag up / down)
    for (int i = 0; i < 7; ++i)
    {
        const auto pt = handlePos (i, geo);
        const bool active = (i == dragHandle || i == hoverHandle);
        const float size = (i < 4 ? 10.0f : 8.0f) + (active ? 3.0f : 0.0f);
        auto r = juce::Rectangle<float> (size, size).withCentre (pt);
        g.setColour (i < 4 ? juce::Colours::white : juce::Colour (0xff4cd964));
        g.fillEllipse (r);
        g.setColour (i < 4 ? accent : juce::Colours::white);
        g.drawEllipse (r, i < 4 ? 2.2f : 1.4f);
    }

    // Voices: one dot per recent note at its stage position, always on the drawn line
    // (a note released before reaching sustain is shown on the drawn release curve)
    auto lineLevel = [&] (float p)
    {
        if (p < 1.0f) return stageLevel (0.0f, 1.0f, ca, p);
        if (p < 2.0f) return stageLevel (1.0f, s, cd, p - 1.0f);
        if (p < 3.0f) return s;
        return stageLevel (s, 0.0f, cr, juce::jmin (1.0f, p - 3.0f));
    };

    std::array<juce::Point<float>, ModContext::maxUiVoices> drawn;
    size_t numDrawn = 0;
    for (size_t v = 0; v < voicePos.size(); ++v)
    {
        const float p = voicePos[v];
        if (p < 0.0f)
            continue;

        float x;
        if      (p < 1.0f) x = x0 + (xA - x0) * p;
        else if (p < 2.0f) x = xA + (xD - xA) * (p - 1.0f);
        else if (p < 3.0f) x = xD + (xS - xD) * 0.5f;
        else               x = xS + (xR - xS) * juce::jmin (1.0f, p - 3.0f);

        const juce::Point<float> pt (x, yFor (juce::jlimit (0.0f, 1.0f, lineLevel (p))));
        if (std::any_of (drawn.begin(), drawn.begin() + (std::ptrdiff_t) numDrawn,
                         [pt] (juce::Point<float> o) { return o.getDistanceFrom (pt) < 3.0f; }))
            continue;
        drawn[numDrawn++] = pt;

        auto dot = juce::Rectangle<float> (8.0f, 8.0f).withCentre (pt);
        g.setColour (accent);
        g.fillEllipse (dot);
        g.setColour (juce::Colours::white);
        g.drawEllipse (dot, 1.6f);
    }

    // Segment labels
    g.setFont (theme::font (10.5f, true));
    g.setColour (theme::textMuted);
    auto labelRow = area.removeFromBottom (16.0f);
    auto put = [&] (const char* txt, float from, float to)
    {
        if (to - from > 10.0f)
            g.drawText (txt, juce::Rectangle<float> (from, labelRow.getY(), to - from, labelRow.getHeight()),
                        juce::Justification::centred);
    };
    put ("A", x0, xA);
    put ("D", xA, xD);
    put ("S", xD, xS);
    put ("R", xS, xR);
}

} // namespace aptum
