#include "EnvelopeDisplay.h"
#include "Theme.h"
#include "../Parameters.h"

namespace aptum
{

EnvelopeDisplay::EnvelopeDisplay (juce::AudioProcessorValueTreeState& s, int index, juce::Colour c)
    : state (s), envIndex (index), accent (c)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void EnvelopeDisplay::timerCallback()
{
    using namespace ParamIDs;
    std::array<float, 4> now { state.getRawParameterValue (envID (envIndex, "attack"))->load(),
                               state.getRawParameterValue (envID (envIndex, "decay"))->load(),
                               state.getRawParameterValue (envID (envIndex, "sustain"))->load(),
                               state.getRawParameterValue (envID (envIndex, "release"))->load() };
    if (now != last)
    {
        last = now;
        repaint();
    }
}

void EnvelopeDisplay::paint (juce::Graphics& g)
{
    using namespace ParamIDs;
    auto area = getLocalBounds().toFloat();

    g.setColour (theme::grid.withAlpha (0.55f));
    g.fillRoundedRectangle (area, 12.0f);

    auto plot = area.reduced (14.0f, 18.0f);

    g.setColour (theme::panelBorder);
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine ((int) (plot.getY() + plot.getHeight() * (float) i / 4.0f), plot.getX(), plot.getRight());

    const float a = state.getRawParameterValue (envID (envIndex, "attack"))->load();
    const float d = state.getRawParameterValue (envID (envIndex, "decay"))->load();
    const float s = state.getRawParameterValue (envID (envIndex, "sustain"))->load();
    const float r = state.getRawParameterValue (envID (envIndex, "release"))->load();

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
    const float yS = bottom - s * plot.getHeight();

    juce::Path line;
    line.startNewSubPath (x0, bottom);
    line.lineTo (xA, top);
    line.lineTo (xD, yS);
    line.lineTo (xS, yS);
    line.lineTo (xR, bottom);

    juce::Path fill (line);
    fill.closeSubPath();

    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.28f), 0.0f, top,
                                             accent.withAlpha (0.02f), 0.0f, bottom, false));
    g.fillPath (fill);

    g.setColour (accent);
    g.strokePath (line, { 2.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded });

    // Nodes
    for (auto pt : { juce::Point<float> (xA, top), { xD, yS }, { xS, yS }, { xR, bottom } })
    {
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (pt));
        g.setColour (accent);
        g.drawEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (pt), 2.2f);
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
