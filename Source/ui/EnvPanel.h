#pragma once

#include "EnvelopeDisplay.h"
#include "Knob.h"
#include "../Parameters.h"

namespace aptum
{

/** One envelope tab: ADSR display + four knobs. Fills the whole ENV panel (title row included). */
class EnvPanel final : public juce::Component
{
public:
    EnvPanel (juce::AudioProcessorValueTreeState& s, int env, juce::Colour accent)
        : display (s, env, accent),
          attack  (s, ParamIDs::envID (env, "attack"),  "Attack",  accent),
          decay   (s, ParamIDs::envID (env, "decay"),   "Decay",   accent),
          sustain (s, ParamIDs::envID (env, "sustain"), "Sustain", accent),
          release (s, ParamIDs::envID (env, "release"), "Release", accent)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &display, &attack, &decay, &sustain, &release })
            addAndMakeVisible (c);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (18, 0);
        b.removeFromTop (40);   // title row
        b.removeFromBottom (14);

        auto knobs = b.removeFromBottom (96);
        b.removeFromBottom (14);
        display.setBounds (b);

        const int knobW = knobs.getWidth() / 4;
        for (auto* k : { &attack, &decay, &sustain, &release })
            k->setBounds (knobs.removeFromLeft (knobW).reduced (2, 0));
    }

private:
    EnvelopeDisplay display;
    Knob attack, decay, sustain, release;
};

} // namespace aptum
