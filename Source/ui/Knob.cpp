#include "Knob.h"
#include "Theme.h"

namespace aptum
{

Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id,
            const juce::String& name, juce::Colour accent)
    : paramID (id)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setMouseDragSensitivity (220);
    addAndMakeVisible (slider);

    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setFont (theme::font (10.5f, true));
    label.setColour (juce::Label::textColourId, theme::textMuted);
    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramID, slider);

    if (auto* param = state.getParameter (paramID))
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void Knob::resized()
{
    auto b = getLocalBounds();
    label.setBounds (b.removeFromTop (14));
    slider.setBounds (b);
}

juce::Rectangle<float> Knob::getDialBounds() const
{
    auto layout = slider.getLookAndFeel().getSliderLayout (const_cast<juce::Slider&> (slider));
    return layout.sliderBounds.toFloat().translated ((float) slider.getX(), (float) slider.getY()).reduced (3.0f);
}

void Knob::setModulation (std::vector<ModRing> newRings, float liveOffset, bool exactRange)
{
    if (newRings == rings && juce::exactlyEqual (liveOffset, live) && exactRange == exact)
        return;
    rings = std::move (newRings);
    live = liveOffset;
    exact = exactRange;
    repaint();
}

void Knob::paintOverChildren (juce::Graphics& g)
{
    if (rings.empty())
        return;

    // Same geometry as AptumLookAndFeel::drawRotarySlider
    const auto bounds = getDialBounds();
    const auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float lineW = juce::jmax (3.0f, radius * 0.15f);
    const float arcR = radius - lineW * 0.5f;
    const auto rp = slider.getRotaryParameters();
    const float a0 = rp.startAngleRadians, a1 = rp.endAngleRadians;
    auto angleAt = [&] (float prop) { return a0 + juce::jlimit (0.0f, 1.0f, prop) * (a1 - a0); };

    if (! exact)
    {
        // Alias knob: small badge in the source colour
        auto badge = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ bounds.getRight() - 2.0f, bounds.getY() + 3.0f });
        g.setColour (rings.front().colour);
        g.fillEllipse (badge);
        return;
    }

    const float base = (float) slider.valueToProportionOfLength (slider.getValue());

    // Range rings, stacked inwards just inside the value track
    for (size_t i = 0; i < rings.size() && i < 3; ++i)
    {
        const auto& ring = rings[i];
        const float from = ring.bipolar ? base - std::abs (ring.amount) : juce::jmin (base, base + ring.amount);
        const float to   = ring.bipolar ? base + std::abs (ring.amount) : juce::jmax (base, base + ring.amount);
        const float r = arcR - lineW * 1.1f - (float) i * 3.4f;

        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, r, r, 0.0f, angleAt (from), angleAt (juce::jmax (to, from + 0.004f)), true);
        g.setColour (ring.colour.withAlpha (0.9f));
        g.strokePath (arc, { 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }

    // Live position of the newest voice
    if (std::abs (live) > 1.0e-4f)
    {
        const auto pt = centre.getPointOnCircumference (arcR, angleAt (base + live));
        auto dot = juce::Rectangle<float> (lineW * 1.5f, lineW * 1.5f).withCentre (pt);
        g.setColour (juce::Colours::white);
        g.fillEllipse (dot);
        g.setColour (rings.front().colour);
        g.drawEllipse (dot, 1.8f);
    }
}

} // namespace aptum
