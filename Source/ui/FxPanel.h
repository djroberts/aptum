#pragma once

#include "Knob.h"
#include "../dsp/FxTypes.h"
#include <functional>

namespace aptum
{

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

/** One FX slot: type, on / off, mode, four type-specific knobs and mix.
    The header row is the drag handle for reordering. */
class FxCard final : public juce::Component, private juce::Timer
{
public:
    FxCard (juce::AudioProcessorValueTreeState&, int slot);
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

    static constexpr int headerHeight = 36;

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
    explicit FxPanel (juce::AudioProcessorValueTreeState&);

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
