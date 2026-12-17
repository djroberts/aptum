#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/SynthSettings.h"

namespace aptum
{

/** Colour of a modulation source (rings, wires, matrix rows). */
juce::Colour modSourceColour (int source);

//==============================================================================
/** A section title ("ENV 1", "LFO 2") that can be dragged onto any knob to modulate it.
    The owner draws the wire and resolves the drop. */
class ModSourceHandle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ModSourceHandle (juce::Colour accent);

    void setSource (int source, const juce::String& text);
    int getSource() const noexcept { return source; }

    std::function<void (int source, const juce::MouseEvent&)> onDrag, onDrop;
    std::function<void()> onDoubleClick;
    void setFontHeight (float h) { fontHeight = h; repaint(); }

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }

private:
    juce::Colour accent;
    int source = SrcNone;
    juce::String text;
    bool dragging = false;
    float fontHeight = 15.0f;
};

//==============================================================================
/** Draws the patch cable while a source is being dragged, and highlights the target knob. */
class WireOverlay final : public juce::Component
{
public:
    WireOverlay() { setInterceptsMouseClicks (false, false); }

    void show (juce::Point<float> from, juce::Point<float> to, juce::Colour colour,
               juce::Rectangle<float> target, const juce::String& targetName);
    void hide();

    void paint (juce::Graphics&) override;

private:
    bool active = false;
    juce::Point<float> start, end;
    juce::Colour colour;
    juce::Rectangle<float> target;
    juce::String targetName;
};

//==============================================================================
/** Polarity switch for a matrix slot: a small icon showing a one-way (unipolar)
    or both-ways (bipolar) swing around the knob position. */
class PolarityToggle final : public juce::Button
{
public:
    PolarityToggle();
    void setAccent (juce::Colour c) { accent = c; repaint(); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::Colour accent;
};

//==============================================================================
/** Checkbox that switches a matrix slot on or off. */
class SlotCheckBox final : public juce::Button
{
public:
    SlotCheckBox();
    void setAccent (juce::Colour c) { accent = c; repaint(); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::Colour accent;
};

//==============================================================================
/** Horizontal bipolar amount bar (-100 % .. +100 %): drag to set, double-click resets. */
class BipolarBar final : public juce::Component
{
public:
    BipolarBar (juce::RangedAudioParameter& param, juce::Colour accent);

    void setAccent (juce::Colour c) { accent = c; repaint(); }
    /** Bipolar slots: also show the mirrored (negative) half of the swing. */
    void setMirrored (bool m) { if (m != mirrored) { mirrored = m; repaint(); } }

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    juce::Colour accent;
    float value = 0.0f, dragStart = 0.0f;
    bool mirrored = false;
    juce::ParameterAttachment attachment;
};

//==============================================================================
/** Small painted "x" icon button (matrix clear). */
class CrossButton final : public juce::Button
{
public:
    CrossButton() : juce::Button ("clear") { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

//==============================================================================
/** One matrix slot: on/off, source -> destination, amount, bipolar, clear. */
class ModRow final : public juce::Component
{
public:
    ModRow (juce::AudioProcessorValueTreeState&, int slot);

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isUsed() const noexcept { return source != SrcNone || dest > 0; }

    /** Column positions (row-local), so the panel header can line up with them. */
    struct Columns { juce::Rectangle<int> source, dest, amount; };
    Columns getColumns() const { return { sourceBox.getBounds(), destBox.getBounds(), amount.getBounds() }; }

private:
    void updateLook();

    juce::AudioProcessorValueTreeState& state;
    int slot;
    int source = SrcNone, dest = 0;
    bool isOn = true, isBipolar = false;

    SlotCheckBox enabled;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enabledAttachment;
    juce::ComboBox sourceBox, destBox;
    juce::ParameterAttachment sourceAttachment, destAttachment;
    BipolarBar amount;
    PolarityToggle bipolar;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bipolarAttachment;
    CrossButton clear;
    juce::Rectangle<int> arrowArea;
};

/** The whole matrix: column header + scrollable list of all slots. */
class ModMatrixPanel final : public juce::Component
{
public:
    explicit ModMatrixPanel (juce::AudioProcessorValueTreeState&);

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Scrolls a slot into view (after drag-and-drop creates it). */
    void showSlot (int slot);

private:
    juce::Viewport viewport;
    juce::Component list;
    std::vector<std::unique_ptr<ModRow>> rows;
    juce::Rectangle<int> header;
};

} // namespace aptum
