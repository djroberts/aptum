#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace aptum::theme
{
    // Surfaces - bright, white-based
    inline const juce::Colour background   { 0xfff4f6fb };
    inline const juce::Colour panel        { 0xffffffff };
    inline const juce::Colour panelBorder  { 0xffe6e9f2 };
    inline const juce::Colour track        { 0xffe8ebf3 };
    inline const juce::Colour grid         { 0xffeef1f7 };

    // Text
    inline const juce::Colour textStrong   { 0xff23263a };
    inline const juce::Colour text         { 0xff3d4259 };
    inline const juce::Colour textMuted    { 0xff585e78 };   // ~6.4:1 on white: still readable when the UI is scaled down

    // Switched-off sections: faded, but labels must stay readable
    inline constexpr float disabledAlpha = 0.6f;

    // Accents - one per waveform / section
    inline const juce::Colour saw          { 0xffff4f6d };   // coral red
    inline const juce::Colour pulse        { 0xffffa41b };   // amber
    inline const juce::Colour sine         { 0xff00c2a8 };   // teal
    inline const juce::Colour tri          { 0xff7b5cff };   // violet
    inline const juce::Colour sub1         { 0xff22c55e };   // green
    inline const juce::Colour sub2         { 0xff0fae8f };   // deep green-teal
    inline const juce::Colour unison      { 0xffff5cc8 };   // pink
    inline const juce::Colour drift        { 0xffff7a2f };   // warm orange
    inline const juce::Colour pitch        { 0xff2f9bff };   // sky blue
    inline const juce::Colour env          { 0xff2f9bff };
    inline const juce::Colour master       { 0xff23263a };
    inline const juce::Colour filter1      { 0xff7b5cff };   // violet
    inline const juce::Colour filter2      { 0xffff5cc8 };   // pink
    inline const juce::Colour filter3      { 0xff00c2a8 };   // teal
    inline const juce::Colour lfo          { 0xff65a30d };   // lime
    inline const juce::Colour noise        { 0xff64748b };   // slate
    inline const juce::Colour arp          { 0xfff97316 };   // orange
    inline const juce::Colour macro        { 0xffe11d74 };   // magenta

    inline juce::Font font (float height, bool bold = false)
    {
        auto opts = juce::FontOptions (juce::jmax (11.0f, height));   // floor: smaller is unreadable on laptops
        return juce::Font (bold ? opts.withStyle ("Bold") : opts);
    }
}
