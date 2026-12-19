#include "WaveDisplay.h"
#include "Theme.h"
#include "../Parameters.h"
#include "../dsp/AnalogBank.h"

namespace aptum
{

namespace
{
    // Osc 1 is previewed at this pitch (subs at 1/2 and 1/4 of it), so frequency-dependent
    // analog character (droop, curvature) is shown as it sounds around A2.
    constexpr double displayHz = 110.0;
}

WaveDisplay::WaveDisplay (juce::AudioProcessorValueTreeState& s, ModContext& mc, int index, BankGetter getter)
    : state (s), modContext (mc), oscIndex (index), getBank (std::move (getter))
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

float WaveDisplay::valueOf (const juce::String& id) const
{
    const float plain = state.getRawParameterValue (id)->load();

    // Newest voice's live modulation (same mapping as the voices: normalised knob + offset)
    auto it = destCache.find (id);
    if (it == destCache.end())
        it = destCache.emplace (id, findModDest (id)).first;
    const int d = it->second;
    if (d < 0 || (size_t) d >= modContext.ranges.size())
        return plain;
    const float offset = modContext.liveOffset[(size_t) d].load (std::memory_order_relaxed);
    if (std::abs (offset) < 1.0e-4f)
        return plain;
    const auto& range = modContext.ranges[(size_t) d];
    return range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, range.convertTo0to1 (plain) + offset));
}

void WaveDisplay::timerCallback()
{
    using namespace ParamIDs;
    std::vector<float> snap;
    for (auto* key : { "saw_on", "saw_level", "saw_phase", "pulse_on", "pulse_level", "pulse_phase", "pulse_width",
                       "sine_on", "sine_level", "sine_phase", "tri_on", "tri_level", "tri_phase",
                       "unison", "detune", "level", "model" })
        snap.push_back (osc (key));
    if (oscIndex == 0)
      for (const auto& ids : sub)
        for (auto* id : { ids.on, ids.wave, ids.level, ids.phase, ids.width, ids.model })
            snap.push_back (valueOf (id));
    if (snap != lastSnapshot)
    {
        lastSnapshot = std::move (snap);
        repaint();
    }
}

void WaveDisplay::paint (juce::Graphics& g)
{
    using namespace ParamIDs;
    using Shape = AnalogBank::Shape;
    const auto bank = getBank();
    if (bank == nullptr)
        return;

    auto area = getLocalBounds().toFloat();

    // Background
    g.setColour (theme::grid.withAlpha (0.55f));
    g.fillRoundedRectangle (area, 12.0f);

    auto plot = area.reduced (14.0f, 16.0f);
    const float midY = plot.getCentreY();
    const float halfH = plot.getHeight() * 0.5f;

    // Grid
    g.setColour (theme::panelBorder);
    for (int i = 1; i < 8; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / 8.0f;
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
    }
    g.setColour (theme::textMuted.withAlpha (0.35f));
    g.drawHorizontalLine ((int) midY, plot.getX(), plot.getRight());

    // Sources 0..3 = Osc 1 waveforms, 4..5 = subs (-1, -2 oct)
    constexpr int numSources = NumWaves + numSubs;
    const bool hasSubs = oscIndex == 0;   // subs are locked to osc 1
    const bool on[numSources] = { osc ("saw_on") > 0.5f, osc ("pulse_on") > 0.5f, osc ("sine_on") > 0.5f, osc ("tri_on") > 0.5f,
                                  hasSubs && valueOf (sub[0].on) > 0.5f, hasSubs && valueOf (sub[1].on) > 0.5f };
    const float oscLvl = osc ("level");
    const float lvl[numSources] = { osc ("saw_level") * oscLvl, osc ("pulse_level") * oscLvl,
                                    osc ("sine_level") * oscLvl, osc ("tri_level") * oscLvl,
                                    valueOf (sub[0].level), valueOf (sub[1].level) };
    const juce::Colour colours[numSources] = { theme::saw, theme::pulse, theme::sine, theme::tri, theme::sub1, theme::sub2 };
    const double offset[numSources] = { osc ("saw_phase"), osc ("pulse_phase"), osc ("sine_phase"), osc ("tri_phase"),
                                        valueOf (sub[0].phase), valueOf (sub[1].phase) };
    const int subWave[numSubs] = { juce::roundToInt (valueOf (sub[0].wave)), juce::roundToInt (valueOf (sub[1].wave)) };
    const double subWidth[numSubs] = { valueOf (sub[0].width), valueOf (sub[1].width) };
    const double width = osc ("pulse_width");
    const int voices = juce::roundToInt (osc ("unison"));

    // Show a whole sub cycle: 4 Osc 1 cycles when sub -2 is on
    const double cycles = on[NumWaves + 1] ? 4.0 : 2.0;

    const int oscModelIdx = juce::roundToInt (osc ("model"));
    const int subModel[numSubs] = { juce::roundToInt (valueOf (sub[0].model)), juce::roundToInt (valueOf (sub[1].model)) };

    auto at = [&] (int model, Shape shape, double hz, double p)
    {
        return bank->read (model, shape, hz, p);
    };

    auto pulseAt = [&] (int model, double hz, double p, double w)
    {
        return at (model, Shape::PulseSaw, hz, p) - at (model, Shape::PulseSaw, hz, std::fmod (p + w, 1.0));
    };

    // t = position in Osc 1 cycles (0..cycles); subs divide it down, exactly like the DSP
    auto sourceAt = [&] (int src, double t) -> float
    {
        if (src >= NumWaves)
        {
            const int k = src - NumWaves;
            const double div = (double) (2 << k);
            const double hz = displayHz / div;
            const double p = std::fmod (t / div + offset[src], 1.0);
            switch (subWave[k])
            {
                case SubSine: return at (subModel[k], Shape::Sine, hz, p);
                case SubTri:  return at (subModel[k], Shape::Tri, hz, p);
                case SubSaw:  return at (subModel[k], Shape::Saw, hz, p);
                default:      return pulseAt (subModel[k], hz, p, subWidth[k]);
            }
        }

        const double p = std::fmod (t + offset[src], 1.0);
        switch (src)
        {
            case WaveSaw:   return at (oscModelIdx, Shape::Saw, displayHz, p);
            case WavePulse: return pulseAt (oscModelIdx, displayHz, p, width);
            case WaveSine:  return at (oscModelIdx, Shape::Sine, displayHz, p);
            case WaveTri:   return at (oscModelIdx, Shape::Tri, displayHz, p);
            default:        return 0.0f;
        }
    };

    const int numPoints = juce::jmax (64, (int) plot.getWidth());
    std::vector<float> mix ((size_t) numPoints + 1, 0.0f);
    float peak = 0.0f;
    bool any = false;

    // Individual sources (faint)
    for (int w = 0; w < numSources; ++w)
    {
        if (! on[w] || lvl[w] <= 0.0f)
            continue;

        any = true;
        juce::Path p;
        for (int i = 0; i <= numPoints; ++i)
        {
            const float v = sourceAt (w, cycles * (double) i / (double) numPoints);
            mix[(size_t) i] += v * lvl[w];
            const float y = midY - juce::jlimit (-1.2f, 1.2f, v) * halfH * 0.8f;
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) numPoints;
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        g.setColour (colours[w].withAlpha (0.35f));
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }

    if (! any)
    {
        g.setColour (theme::textMuted);
        g.setFont (theme::font (13.0f, true));
        g.drawText ("ALL WAVEFORMS OFF", area, juce::Justification::centred);
        return;
    }

    for (auto v : mix)
        peak = juce::jmax (peak, std::abs (v));

    const float scale = peak > 0.0f ? 0.9f / peak : 1.0f;

    // Mix: filled area + gradient stroke
    juce::Path line, fill;
    for (int i = 0; i <= numPoints; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) numPoints;
        const float y = midY - mix[(size_t) i] * scale * halfH;
        if (i == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, midY); }
        line.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (plot.getRight(), midY);
    fill.closeSubPath();

    juce::ColourGradient grad (theme::saw, plot.getX(), 0.0f, theme::tri, plot.getRight(), 0.0f, false);
    grad.addColour (0.35, theme::pulse);
    grad.addColour (0.65, theme::sine);

    auto fillGrad = grad;
    fillGrad.multiplyOpacity (0.12f);
    g.setGradientFill (fillGrad);
    g.fillPath (fill);

    // Unison ghosts
    if (voices > 1)
    {
        const float spacing = plot.getWidth() / ((float) cycles * 40.0f);
        for (int v = 1; v < voices; ++v)
        {
            const float shift = (float) ((v + 1) / 2) * spacing * (v % 2 == 0 ? -1.0f : 1.0f);
            auto ghost = line;
            ghost.applyTransform (juce::AffineTransform::translation (shift, 0.0f));
            g.setColour (theme::unison.withAlpha (0.18f));
            g.strokePath (ghost, juce::PathStrokeType (1.2f));
        }
    }

    g.setGradientFill (grad);
    g.strokePath (line, { 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });

    // Unison badge
    if (voices > 1)
    {
        auto badge = area.reduced (10.0f).removeFromTop (20.0f).removeFromRight (86.0f);
        g.setColour (theme::unison.withAlpha (0.12f));
        g.fillRoundedRectangle (badge, 10.0f);
        g.setColour (theme::unison);
        g.setFont (theme::font (11.0f, true));
        g.drawText ("UNISON x" + juce::String (voices), badge, juce::Justification::centred);
    }
}

} // namespace aptum
