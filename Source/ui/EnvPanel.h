#pragma once

#include "EnvelopeDisplay.h"
#include "Knob.h"
#include "../Parameters.h"

namespace aptum
{

/** One envelope tab: ADSR display + four knobs (A / D / R also set their stage's curve). Fills the whole ENV panel (title row included). */
class EnvPanel final : public juce::Component
{
public:
    EnvPanel (juce::AudioProcessorValueTreeState& s, const ModContext& context, int env, juce::Colour accent)
        : display (s, context, env, accent),
          attack  (s, ParamIDs::envID (env, "attack"),  "Attack",  accent),
          decay   (s, ParamIDs::envID (env, "decay"),   "Decay",   accent),
          sustain (s, ParamIDs::envID (env, "sustain"), "Sustain", accent),
          release (s, ParamIDs::envID (env, "release"), "Release", accent),
          volume  (s, ParamIDs::envID (env, "volume"),  "Volume",  accent)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &display, &attack, &decay, &sustain, &release, &volume })
            addAndMakeVisible (c);

        // Right-drag on A / D / R bends that stage
        attack.setCurveParameter  (s, ParamIDs::envID (env, "attack_curve"));
        decay.setCurveParameter   (s, ParamIDs::envID (env, "decay_curve"));
        release.setCurveParameter (s, ParamIDs::envID (env, "release_curve"));
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (18, 0);
        b.removeFromTop (40);   // title row
        b.removeFromBottom (14);

        auto knobs = b.removeFromBottom (96);
        b.removeFromBottom (14);
        display.setBounds (b);

        const int knobW = knobs.getWidth() / 5;
        for (auto* k : { &attack, &decay, &sustain, &release, &volume })
            k->setBounds (knobs.removeFromLeft (knobW).reduced (2, 0));
    }

private:
    EnvelopeDisplay display;
    Knob attack, decay, sustain, release, volume;
};

} // namespace aptum
