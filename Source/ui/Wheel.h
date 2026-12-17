#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

namespace aptum
{

/** Vertical keyboard wheel. Pitch wheels span -1..1 and spring back to the centre on release;
    mod wheels span 0..1 and stay where they are put. Dragging with the mouse moves them. */
class Wheel final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Wheel (bool isPitch, juce::Colour c) : pitch (isPitch), accent (c) {}

    std::function<void (float)> onChange;   // user moved the wheel

    /** Follow an external value (real controller). Ignored while the mouse holds the wheel. */
    void setDisplayValue (float v)
    {
        if (dragging) return;
        setValueInternal (v);
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (theme::panelBorder);
        g.fillRoundedRectangle (b, 6.0f);

        auto inner = b.reduced (1.5f);
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (inner, 5.0f);
        g.reduceClipRegion (clip);

        // Cylinder shading
        juce::ColourGradient grad (juce::Colour (0xff15171c), inner.getX(), 0.0f, juce::Colour (0xff121419), inner.getRight(), 0.0f, false);
        grad.addColour (0.35, juce::Colour (0xff4a505c));
        grad.addColour (0.65, juce::Colour (0xff2c3038));
        g.setGradientFill (grad);
        g.fillRect (inner);

        // Ridges scroll with the value so the wheel looks like it turns
        const float spacing = 7.0f;
        const float travel = inner.getHeight() - 8.0f;
        const float pos = normalised();   // 0 bottom .. 1 top
        const float shift = pos * travel * 1.6f;
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        for (float y = std::fmod (shift, spacing) + inner.getY() - spacing; y < inner.getBottom(); y += spacing)
            g.drawHorizontalLine ((int) (inner.getBottom() - (y - inner.getY())), inner.getX(), inner.getRight());

        // Position marker
        const float my = inner.getBottom() - 4.0f - pos * travel;
        g.setColour (accent.withAlpha (dragging ? 1.0f : 0.85f));
        g.fillRoundedRectangle (inner.getX() + 2.0f, my - 2.0f, inner.getWidth() - 4.0f, 4.0f, 2.0f);

        if (pitch)   // centre notch
        {
            g.setColour (theme::textMuted.withAlpha (0.8f));
            const float cy = inner.getCentreY();
            g.fillRect (inner.getX(), cy - 0.5f, 4.0f, 1.0f);
            g.fillRect (inner.getRight() - 4.0f, cy - 0.5f, 4.0f, 1.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { dragging = true; moveTo (e); }
    void mouseDrag (const juce::MouseEvent& e) override { moveTo (e); }

    void mouseUp (const juce::MouseEvent&) override
    {
        dragging = false;
        if (pitch)
            set (0.0f);   // spring back
    }

    void mouseDoubleClick (const juce::MouseEvent&) override { set (0.0f); }

private:
    float normalised() const noexcept { return pitch ? (value + 1.0f) * 0.5f : value; }

    void moveTo (const juce::MouseEvent& e)
    {
        const float h = (float) getHeight() - 12.0f;
        const float n = juce::jlimit (0.0f, 1.0f, 1.0f - (e.position.y - 6.0f) / h);
        float v = pitch ? n * 2.0f - 1.0f : n;
        if (pitch && std::abs (v) < 0.03f) v = 0.0f;   // easy to land on the centre
        set (v);
    }

    void set (float v)
    {
        if (juce::exactlyEqual (v, value)) return;
        setValueInternal (v);
        if (onChange) onChange (v);
    }

    void setValueInternal (float v)
    {
        if (juce::exactlyEqual (v, value)) return;
        value = v;
        repaint();
    }

    bool pitch, dragging = false;
    juce::Colour accent;
    float value = 0.0f;
};

}
