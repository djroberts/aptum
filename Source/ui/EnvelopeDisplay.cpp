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
    setInterceptsMouseClicks (false, false);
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

void EnvelopeDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    g.setColour (theme::grid.withAlpha (0.55f));
    g.fillRoundedRectangle (area, 12.0f);

    auto plot = area.reduced (14.0f, 18.0f);

    g.setColour (theme::panelBorder);
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine ((int) (plot.getY() + plot.getHeight() * (float) i / 4.0f), plot.getX(), plot.getRight());

    auto param = [this] (const char* key) { return state.getRawParameterValue (ParamIDs::envID (envIndex, key))->load(); };
    const float a = param ("attack"), d = param ("decay"), s = param ("sustain"), r = param ("release");
    const float ca = param ("attack_curve"), cd = param ("decay_curve"), cr = param ("release_curve");

    // Square-root time compression keeps short and long times readable
    const float wa = std::sqrt (a), wd = std::sqrt (d), wr = std::sqrt (r);
    const float hold = std::sqrt (10000.0f) * 0.35f;
    const float total = juce::jmax (wa + wd + hold + wr, std::sqrt (10000.0f) * 1.2f);
    const float k = plot.getWidth() / total;

    const float x0 = plot.getX();
    const float xA = x0 + wa * k;
    const float xD = xA + wd * k;
    const float xS = xD + hold * k;
    const float xR = xS + wr * k;
    const float top = plot.getY(), bottom = plot.getBottom();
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

    // Nodes
    for (auto pt : { juce::Point<float> (xA, top), { xD, yS }, { xS, yS }, { xR, bottom } })
    {
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (pt));
        g.setColour (accent);
        g.drawEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (pt), 2.2f);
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
