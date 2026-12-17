#pragma once

#include "Knob.h"
#include "../dsp/FxTypes.h"
#include <functional>

namespace aptum
{

/** Hooks the FX UI needs from the processor. */
struct FxHost
{
    std::function<float (int)> reductionDb;                              // slot -> gain reduction (compressor LEDs)
    std::function<std::vector<CurvePoint> (int)> getCurve;               // slot -> waveshaper curve
    std::function<void (int, std::vector<CurvePoint>)> setCurve;
};

/** Accent colour of an effect type. */
juce::Colour fxColour (int type);

/** Segmented pill selector bound to an FX slot's mode parameter; labels follow the slot's type. */
class FxModeStrip final : public juce::Component
{
public:
    FxModeStrip (juce::AudioProcessorValueTreeState&, const juce::String& paramID);

    void setModes (const juce::StringArray& names, juce::Colour accent);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> segment (int index) const;

    juce::ParameterAttachment attachment;
    juce::StringArray modes;
    juce::Colour accent;
    int selected = 0;
};

/** Waveshaper transfer curve: input level (x) against output level (y), in dB from floor to 0.
    Drag points; click empty space to add one; double-click or right-click a point to remove it.
    The end points move vertically only. */
class CurveEditor final : public juce::Component
{
public:
    std::function<std::vector<CurvePoint>()> getPoints;
    std::function<void (std::vector<CurvePoint>)> setPoints;
    std::function<float()> getFloorDb, getSmooth;
    juce::Colour colour { 0xff7b5cff };

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plot() const;
    juce::Point<float> toScreen (CurvePoint) const;
    CurvePoint fromScreen (juce::Point<float>) const;
    int hit (juce::Point<float>, const std::vector<CurvePoint>&) const;
    void removePoint (int index);
    int dragging = -1;
};

/** One FX slot: type, on / off, mode, four type-specific knobs and mix.
    The header row is the drag handle for reordering. */
class FxCard final : public juce::Component, private juce::Timer
{
public:
    FxCard (juce::AudioProcessorValueTreeState&, int slot, FxHost host);
    ~FxCard() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    std::function<void (int slot, const juce::MouseEvent&)> onDragMove, onDragEnd;

    int getType() const noexcept { return type; }
    bool isOn() const noexcept { return onButton.getToggleState(); }
    void setDragging (bool d) { dragging = d; repaint(); }

private:
    void timerCallback() override;
    void configure();
    void updateLook();
    void chooseType (int newType);
    juce::Rectangle<int> headerArea() const { return getLocalBounds().removeFromTop (headerHeight); }

    static constexpr int headerHeight = 36, ledHeight = 30;
    static constexpr int numLeds = 10;
    bool hasMeter() const noexcept { return type == FxCompressor; }
    juce::Rectangle<int> ledArea() const { return getLocalBounds().reduced (14, 0).removeFromBottom (ledHeight + 10).removeFromTop (ledHeight); }
    FxHost host;
    CurveEditor curve;
    bool hasCurve() const noexcept { return type == FxWaveshaper; }
    float shownReduction = 0.0f;

    juce::AudioProcessorValueTreeState& state;
    const int slot;
    int type = -1;
    bool dragging = false, draggingHeader = false;

    juce::ComboBox typeBox;
    juce::ParameterAttachment typeAttachment;
    juce::ToggleButton onButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAttachment;
    FxModeStrip modeStrip;
    std::array<std::unique_ptr<Knob>, numFxParams> knobs;
    Knob mix;
};

/** Six FX cards side by side (signal flows left to right). Drag a card's header onto another to swap them. */
class FxPanel final : public juce::Component
{
public:
    FxPanel (juce::AudioProcessorValueTreeState&, FxHost host);

    void resized() override;
    void paintOverChildren (juce::Graphics&) override;

    /** True if any slot is on with an effect loaded. */
    bool anyActive() const;

    /** Swaps every parameter of two slots (one undoable host gesture each). */
    void swapSlots (int a, int b);

private:
    void dragMove (int slot, const juce::MouseEvent&);
    void dragEnd (int slot, const juce::MouseEvent&);
    int slotAt (float x) const;

    juce::AudioProcessorValueTreeState& state;
    FxHost host;
    std::array<std::unique_ptr<FxCard>, numFxSlots> cards;
    std::array<juce::Rectangle<int>, numFxSlots> slotBounds;
    int dragSlot = -1, dropSlot = -1;
};

/** "FX" pill in the header: shows / hides the FX rack. A dot marks active effects while the rack is hidden. */
class FxToggle final : public juce::Button
{
public:
    FxToggle();
    void setActiveDot (bool show);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    bool dot = false;
};

} // namespace aptum
