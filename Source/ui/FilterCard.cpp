#include "FilterCard.h"
#include "Theme.h"
#include "../Parameters.h"
#include "../dsp/Filter.h"
#include <juce_dsp/juce_dsp.h>

namespace aptum
{

namespace
{
    constexpr double displayRate = 48000.0;
    constexpr int fftOrder = 13;   // 8192-point impulse: ~6 Hz bins, enough for the 20 Hz end
    constexpr int fftSize = 1 << fftOrder;
    constexpr int numPoints = 240;
    constexpr float minHz = 20.0f, maxHz = 20000.0f;
    constexpr float topDb = 24.0f, bottomDb = -48.0f;

    float freqAt (int i) { return minHz * std::pow (maxHz / minHz, (float) i / (float) (numPoints - 1)); }
}

//==============================================================================
FilterDisplay::FilterDisplay (juce::AudioProcessorValueTreeState& s, ModContext& mc, int filterIndex, juce::Colour c)
    : state (s), modContext (mc), index (filterIndex), accent (c)
{
    setInterceptsMouseClicks (false, false);
    const char* keys[] = { "cutoff", "res", "drive", "volume" };
    for (size_t k = 0; k < dests.size(); ++k)
        dests[k] = findModDest (ParamIDs::filterID (index, keys[k]));
    last.fill (-12345.0f);
    timerCallback();
    startTimerHz (30);
}

FilterSettings FilterDisplay::readSettings() const
{
    auto v = [this] (const char* key) { return state.getRawParameterValue (ParamIDs::filterID (index, key))->load(); };
    FilterSettings p;
    p.on     = v ("on") > 0.5f;
    p.type   = juce::jlimit (0, NumFilterTypes - 1, juce::roundToInt (v ("type")));
    p.cutoff = v ("cutoff");
    p.res    = v ("res");
    p.drive  = v ("drive");
    p.volume = v ("volume");
    p.poles  = juce::roundToInt (v ("poles"));
    p.keyTrack = 0.0f;
    return p;
}

FilterSettings FilterDisplay::applyLiveModulation (const FilterSettings& base) const
{
    // Same mapping as the voices: knob position (normalised) + offset, clamped, back to plain
    auto mod = [this] (int d, float plain)
    {
        if (d < 0 || (size_t) d >= modContext.ranges.size())
            return plain;
        const float offset = modContext.liveOffset[(size_t) d].load (std::memory_order_relaxed);
        if (std::abs (offset) < 1.0e-4f)
            return plain;
        const auto& range = modContext.ranges[(size_t) d];
        return range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, range.convertTo0to1 (plain) + offset));
    };

    auto p = base;
    p.cutoff = mod (dests[0], base.cutoff);
    p.res    = mod (dests[1], base.res);
    p.drive  = mod (dests[2], base.drive);
    p.volume = mod (dests[3], base.volume);
    return p;
}

void FilterDisplay::timerCallback()
{
    const auto p = readSettings();
    const auto m = applyLiveModulation (p);
    const std::array<float, 11> now { p.on ? 1.0f : 0.0f, (float) p.type, p.cutoff, p.res, p.drive, p.volume,
                                      m.cutoff, m.res, m.drive, m.volume, (float) p.poles };
    if (now == last)
        return;

    const bool baseChanged = ! std::equal (now.begin(), now.begin() + 6, last.begin()) || ! juce::exactlyEqual (now[10], last[10]);
    last = now;
    on = p.on;

    if (baseChanged || curveDb.empty())
        computeCurve (p, curveDb);

    const bool modulated = ! (juce::exactlyEqual (m.cutoff, p.cutoff) && juce::exactlyEqual (m.res, p.res)
                              && juce::exactlyEqual (m.drive, p.drive) && juce::exactlyEqual (m.volume, p.volume));
    if (modulated)
        computeCurve (m, modCurveDb);
    else
        modCurveDb.clear();

    repaint();
}

void FilterDisplay::computeCurve (const FilterSettings& p, std::vector<float>& out)
{
    std::vector<float> buf ((size_t) fftSize * 2, 0.0f);
    FilterSlot::impulseResponse (p, displayRate, buf.data(), fftSize);

    juce::dsp::FFT fft (fftOrder);
    fft.performFrequencyOnlyForwardTransform (buf.data(), true);

    out.resize ((size_t) numPoints);
    for (int i = 0; i < numPoints; ++i)
    {
        // Linear interpolation between bins
        const float bin = freqAt (i) / (float) displayRate * (float) fftSize;
        const int b0 = juce::jlimit (0, fftSize / 2 - 1, (int) bin);
        const float t = bin - (float) b0;
        const float mag = buf[(size_t) b0] * (1.0f - t) + buf[(size_t) b0 + 1] * t;
        out[(size_t) i] = juce::jlimit (bottomDb - 6.0f, topDb + 6.0f, juce::Decibels::gainToDecibels (mag, -120.0f));
    }
}

void FilterDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (theme::grid.withAlpha (0.55f));
    g.fillRoundedRectangle (area, 10.0f);

    auto plot = area.reduced (8.0f, 8.0f);
    auto xFor = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / minHz) / std::log (maxHz / minHz); };
    auto yFor = [&] (float db) { return juce::jmap (db, topDb, bottomDb, plot.getY(), plot.getBottom()); };

    // Grid: decades + 0 dB
    g.setFont (theme::font (9.5f, true));
    for (float hz : { 100.0f, 1000.0f, 10000.0f })
    {
        const float x = xFor (hz);
        g.setColour (theme::panelBorder);
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (theme::textMuted.withAlpha (0.8f));
        g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz),
                    juce::Rectangle<float> (x + 3.0f, plot.getBottom() - 12.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
    }
    g.setColour (theme::panelBorder.darker (0.08f));
    g.drawHorizontalLine ((int) yFor (0.0f), plot.getX(), plot.getRight());

    if (curveDb.empty())
        return;

    auto makeLine = [&] (const std::vector<float>& db)
    {
        juce::Path line;
        for (int i = 0; i < numPoints; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (numPoints - 1);
            const float y = juce::jlimit (plot.getY(), plot.getBottom(), yFor (db[(size_t) i]));
            i == 0 ? line.startNewSubPath (x, y) : line.lineTo (x, y);
        }
        return line;
    };
    auto makeFill = [&] (const juce::Path& line)
    {
        juce::Path fill (line);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();
        return fill;
    };

    const auto c = on ? accent : theme::textMuted;

    // Modulated response (newest voice): lighter ghost behind the knob-setting curve
    if (on && modCurveDb.size() == (size_t) numPoints)
    {
        const auto ghost = accent.brighter (0.6f);
        const auto modLine = makeLine (modCurveDb);
        g.setGradientFill (juce::ColourGradient (ghost.withAlpha (0.14f), 0.0f, plot.getY(),
                                                 ghost.withAlpha (0.0f), 0.0f, plot.getBottom(), false));
        g.fillPath (makeFill (modLine));
        g.setColour (ghost.withAlpha (0.55f));
        g.strokePath (modLine, { 1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }

    const auto line = makeLine (curveDb);
    const auto fill = makeFill (line);

    g.setGradientFill (juce::ColourGradient (c.withAlpha (on ? 0.30f : 0.12f), 0.0f, plot.getY(),
                                             c.withAlpha (0.02f), 0.0f, plot.getBottom(), false));
    g.fillPath (fill);
    g.setColour (c.withAlpha (on ? 1.0f : 0.5f));
    g.strokePath (line, { 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
}

//==============================================================================
FilterCard::FilterCard (juce::AudioProcessorValueTreeState& s, ModContext& mc, int i, juce::Colour c)
    : title ("FILTER " + juce::String (i + 1)),
      accent (c),
      type (s, ParamIDs::filterID (i, "type"), c, "Filter type"),
      display (s, mc, i, c),
      cutoff (s, ParamIDs::filterID (i, "cutoff"),  "Cutoff", c),
      res    (s, ParamIDs::filterID (i, "res"),     "Res",    c),
      drive  (s, ParamIDs::filterID (i, "drive"),   "Drive",  c),
      key    (s, ParamIDs::filterID (i, "key"),     "Key",    c),
      volume (s, ParamIDs::filterID (i, "volume"),  "Volume", c),
      pan    (s, ParamIDs::filterID (i, "pan"),     "Pan",    c)
{
    {
        // Two categories, each a sub-menu: plain LP/BP/HP slopes (12/18/24 dB) and the analog-modelled filters
        std::vector<int> standard, vintage, misc;
        for (int t = 0; t < NumFilterTypes; ++t)
            (t >= FilterDisperser ? misc : t >= FilterLp12 && t <= FilterHp24 ? standard : vintage).push_back (t);
        type.setGroups ({ { "Standard", standard }, { "Vintage", vintage }, { "Misc", misc } });
    }
    poles.setSliderStyle (juce::Slider::LinearBar);
    poles.setTextValueSuffix (" poles");
    poles.setColour (juce::Slider::trackColourId, accent.withAlpha (0.25f));
    poles.setColour (juce::Slider::textBoxTextColourId, theme::textStrong);
    poles.setTooltip ("All-pass stages (1 - 100). Not modulatable");
    polesAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, ParamIDs::filterID (i, "poles"), poles);
    type.onChange = [this] { poles.setVisible (type.getSelectedId() - 1 == FilterDisperser); };
    toggle.setColour (juce::ToggleButton::tickColourId, accent);
    toggle.onStateChange = [this] { updateLook(); };

    for (auto* comp : std::initializer_list<juce::Component*> { &toggle, &type, &display,
                                                                 &cutoff, &res, &drive, &key, &volume, &pan, &poles })
        addAndMakeVisible (comp);
    type.onChange();

    toggleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, ParamIDs::filterID (i, "on"), toggle);
    updateLook();
}

void FilterCard::updateLook()
{
    const float alpha = toggle.getToggleState() ? 1.0f : theme::disabledAlpha;
    for (auto* comp : std::initializer_list<juce::Component*> { &type, &cutoff, &res, &drive, &key })
        comp->setAlpha (alpha);   // volume and pan stay active when the filter is off
    repaint();
}

void FilterCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = toggle.getToggleState();

    g.setColour (on ? accent.withAlpha (0.06f) : theme::grid.withAlpha (0.5f));
    g.fillRoundedRectangle (b, 12.0f);
    g.setColour (on ? accent.withAlpha (0.35f) : theme::panelBorder);
    g.drawRoundedRectangle (b, 12.0f, 1.2f);

    auto header = b.reduced (12.0f, 0.0f).removeFromTop (46.0f);
    g.setColour (on ? theme::textStrong : theme::textMuted);
    g.setFont (theme::font (13.0f, true));
    g.drawText (title, header, juce::Justification::centredLeft);
}

void FilterCard::resized()
{
    auto b = getLocalBounds().reduced (10, 0);
    auto header = b.removeFromTop (46);
    toggle.setBounds (header.removeFromRight (40).withSizeKeepingCentre (40, 20));
    header.removeFromRight (8);
    pan.setBounds (header.removeFromRight (54).withTrimmedTop (2));
    header.removeFromRight (6);
    header.removeFromLeft (78);   // title
    type.setBounds (header.withSizeKeepingCentre (header.getWidth(), 22));

    b.removeFromBottom (8);
    auto knobs = b.removeFromBottom (84);
    b.removeFromBottom (4);
    display.setBounds (b.reduced (2, 0));
    poles.setBounds (display.getBounds().removeFromTop (30).removeFromRight (96).withSizeKeepingCentre (90, 18).translated (-6, 0));

    const int w = knobs.getWidth() / 5;
    for (auto* k : { &cutoff, &res, &drive, &key, &volume })
        k->setBounds (knobs.removeFromLeft (w));
}

} // namespace aptum
