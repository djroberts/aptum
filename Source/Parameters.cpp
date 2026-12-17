#include "Parameters.h"
#include "dsp/AnalogModels.h"
#include "dsp/Arpeggiator.h"
#include "dsp/FxTypes.h"
#include "dsp/Lfo.h"
#include "dsp/ModMatrix.h"

namespace aptum
{

namespace
{
    juce::StringArray modelNames()
    {
        juce::StringArray names;
        for (const auto& m : shapeModels)
            names.add (m.name);
        return names;
    }

    using Attr  = juce::AudioParameterFloatAttributes;
    using Range = juce::NormalisableRange<float>;

    juce::ParameterID pid (const juce::String& id) { return { id, 1 }; }

    Attr percentAttr()
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; })
                     .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue() / 100.0f; });
    }

    Attr timeAttr()
    {
        return Attr().withStringFromValueFunction ([] (float ms, int)
                     {
                         if (ms < 10.0f)    return juce::String (ms, 1) + " ms";
                         if (ms < 1000.0f)  return juce::String (juce::roundToInt (ms)) + " ms";
                         return juce::String (ms / 1000.0f, 2) + " s";
                     })
                     .withValueFromStringFunction ([] (const juce::String& s)
                     {
                         auto v = s.getFloatValue();
                         return s.trim().endsWithIgnoreCase ("s") && ! s.trim().endsWithIgnoreCase ("ms") ? v * 1000.0f : v;
                     });
    }

    Range timeRange (float minMs = 0.5f)
    {
        Range r (minMs, 10000.0f);
        r.setSkewForCentre (400.0f);
        return r;
    }

    juce::String signedInt (int v) { return (v > 0 ? "+" : "") + juce::String (v); }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace ParamIDs;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const juce::StringArray envNames { "Env 1", "Env 2", "Env 3", "Env 4" };
    const juce::StringArray outNames { "Filter 1", "Filter 2", "Filter 3", "Direct Out" };
    auto phaseAttr = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); });

    auto panAttr = Attr().withStringFromValueFunction ([] (float v, int)
                     {
                         const int p = juce::roundToInt (v * 100.0f);
                         return p == 0 ? juce::String ("C") : juce::String (std::abs (p)) + (p < 0 ? " L" : " R");
                     })
                     .withValueFromStringFunction ([] (const juce::String& s)
                     {
                         const auto t = s.trim();
                         const float v = t.getFloatValue() / 100.0f;
                         return t.endsWithIgnoreCase ("l") ? -std::abs (v) : v;
                     });

    for (int o = 0; o < numOscs; ++o)
    {
        const juce::String name = "Osc" + juce::String (o + 1) + " ";
        auto id = [o] (const juce::String& key) { return pid (oscID (o, key)); };

        auto addWave = [&] (const juce::String& key, const juce::String& waveName, bool on)
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (id (key + "_on"), name + waveName + " On", on));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id (key + "_level"), name + waveName + " Level",
                                                                     Range (0.0f, 1.0f), 0.8f, percentAttr()));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id (key + "_phase"), name + waveName + " Phase",
                                                                     Range (0.0f, 1.0f), 0.0f, phaseAttr));
        };

        addWave ("saw",   "Saw",   o == 0);   // only osc 1 sounds by default
        addWave ("pulse", "Pulse", false);
        layout.add (std::make_unique<juce::AudioParameterFloat> (id ("pulse_width"), name + "Pulse Width",
                                                                 Range (0.05f, 0.95f), 0.5f, percentAttr()));
        addWave ("sine",  "Sine",  false);
        addWave ("tri",   "Tri",   false);

        layout.add (std::make_unique<juce::AudioParameterChoice> (id ("model"), name + "Model", modelNames(), 0));
        layout.add (std::make_unique<juce::AudioParameterFloat> (id ("drift"), name + "Drift",
                                                                 Range (0.0f, 1.0f), 0.0f, percentAttr()));

        layout.add (std::make_unique<juce::AudioParameterInt> (id ("unison"), name + "Unison", 1, 7, 1,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 1 ? juce::String ("Off") : juce::String (v) + " v"; })));

        layout.add (std::make_unique<juce::AudioParameterFloat> (id ("detune"), name + "Detune",
            Range (0.0f, 100.0f, 0.0f, 0.6f), 18.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " ct"; })));

        layout.add (std::make_unique<juce::AudioParameterFloat> (id ("spread"), name + "Stereo Spread",
                                                                 Range (0.0f, 1.0f), 0.6f, percentAttr()));

        layout.add (std::make_unique<juce::AudioParameterFloat> (id ("pan"), name + "Pan",
                                                                 Range (-1.0f, 1.0f), 0.0f, panAttr));

        layout.add (std::make_unique<juce::AudioParameterInt> (id ("octave"), name + "Octave", -3, 3, 0,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return signedInt (v) + " oct"; })));
        layout.add (std::make_unique<juce::AudioParameterInt> (id ("semi"), name + "Semi", -12, 12, 0,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return signedInt (v) + " st"; })));
        layout.add (std::make_unique<juce::AudioParameterFloat> (id ("fine"), name + "Fine",
            Range (-100.0f, 100.0f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return signedInt (juce::roundToInt (v)) + " ct"; })));

        layout.add (std::make_unique<juce::AudioParameterFloat> (id ("level"), name + "Level",
                                                                 Range (0.0f, 1.0f), 0.8f, percentAttr()));
        layout.add (std::make_unique<juce::AudioParameterChoice> (id ("env"), name + "Amp Env", envNames, 0));
        layout.add (std::make_unique<juce::AudioParameterChoice> (id ("out"), name + "Output", outNames, 0));
    }

    layout.add (std::make_unique<juce::AudioParameterBool> (pid (oscSync), "Osc2 Sync to Osc3", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (pid (oscXMod), "Osc2 X-Mod from Osc3",
                                                             Range (0.0f, 1.0f), 0.0f, percentAttr()));

    // Subs are locked to osc 1 but each picks its own amp envelope
    for (int i = 0; i < numSubs; ++i)
    {
        const auto& ids = sub[i];
        const juce::String name = "Sub " + juce::String (i + 1) + " ";

        layout.add (std::make_unique<juce::AudioParameterBool> (pid (ids.on), name + "On", false));
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (ids.wave), name + "Wave",
                                                                  juce::StringArray { "Sine", "Tri", "Pulse", "Saw" }, 2));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (ids.level), name + "Level",
                                                                 Range (0.0f, 1.0f), 0.8f, percentAttr()));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (ids.phase), name + "Phase",
                                                                 Range (0.0f, 1.0f), 0.0f, phaseAttr));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (ids.width), name + "Pulse Width",
                                                                 Range (0.05f, 0.95f), 0.5f, percentAttr()));
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (ids.model), name + "Model", modelNames(), 0));
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (ids.env), name + "Amp Env", envNames, 0));
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (ids.out), name + "Output", outNames, 0));
        layout.add (std::make_unique<juce::AudioParameterInt> (pid (ids.octave), name + "Octave", -3, 3, -(i + 1),
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return signedInt (v) + " oct"; })));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (ids.pan), name + "Pan",
                                                                 Range (-1.0f, 1.0f), 0.0f, panAttr));
    }

    // Noise (two independent generators)
    for (int n = 0; n < numNoises; ++n)
    {
        const auto& ids = noise[n];
        const juce::String name = "Noise" + (n == 0 ? juce::String() : juce::String (n + 1)) + " ";
        auto toneAttr = Attr().withStringFromValueFunction ([] (float v, int)
                          {
                              const int p = juce::roundToInt (v * 100.0f);
                              return p == 0 ? juce::String ("Flat") : (p > 0 ? "Bright " : "Dark ") + juce::String (std::abs (p));
                          })
                          .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue() / 100.0f; });

        layout.add (std::make_unique<juce::AudioParameterBool> (pid (ids.on), name + "On", false));
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (ids.type), name + "Type",
                                                                  juce::StringArray { "White", "Pink", "Arcade" }, NoiseWhite));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (ids.level), name + "Level",
                                                                 Range (0.0f, 1.0f), 0.5f, percentAttr()));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (ids.tone), name + "Tone",
                                                                 Range (-1.0f, 1.0f), 0.0f, toneAttr));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (ids.pan), name + "Pan",
                                                                 Range (-1.0f, 1.0f), 0.0f, panAttr));
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (ids.env), name + "Amp Env", envNames, 0));
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (ids.out), name + "Output", outNames, 0));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (ids.key), name + "Key Track",
                                                                 Range (0.0f, 1.0f), 0.0f, percentAttr()));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (ids.rate), name + "Rate",
            Range (-48.0f, 48.0f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return signedInt (juce::roundToInt (v)) + " st"; })));
    }

    // Four ADSR envelopes (env 1 = original amp env IDs)
    for (int e = 0; e < numEnvs; ++e)
    {
        const juce::String name = "Env " + juce::String (e + 1) + " ";
        // Env 1 starts flat: instant attack / decay / release, full sustain (its stages may be 0 ms)
        const bool env1 = (e == 0);
        const float envMin = env1 ? 0.0f : 0.5f;
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (envID (e, "attack")),  name + "Attack",  timeRange (envMin), env1 ? 0.0f : 4.0f,   timeAttr()));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (envID (e, "decay")),   name + "Decay",   timeRange (envMin), env1 ? 0.0f : 350.0f, timeAttr()));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (envID (e, "sustain")), name + "Sustain", Range (0.0f, 1.0f), env1 ? 1.0f : 0.75f, percentAttr()));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (envID (e, "release")), name + "Release", timeRange (envMin), env1 ? 0.0f : 280.0f, timeAttr()));

        // Curves (right-drag on the A / D / R knobs): 0 = straight
        auto curveAttr = Attr().withStringFromValueFunction ([] (float v, int)
                         {
                             const int p = juce::roundToInt (v * 100.0f);
                             return p == 0 ? juce::String ("Linear") : (p > 0 ? "+" : "") + juce::String (p) + " %";
                         })
                         .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue() / 100.0f; });
        for (auto stage : { "attack", "decay", "release" })
        {
            const juce::String key = juce::String (stage) + "_curve";
            const juce::String label = juce::String (stage).substring (0, 1).toUpperCase() + juce::String (stage).substring (1) + " Curve";
            layout.add (std::make_unique<juce::AudioParameterFloat> (pid (envID (e, key)), name + label,
                                                                     Range (-1.0f, 1.0f), 0.0f, curveAttr));
        }

        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (envID (e, "volume")), name + "Volume", Range (0.0f, 1.0f), 1.0f, percentAttr()));
    }

    // Filters: per voice, after all oscillators / subs / unison are summed
    {
        auto hzAttr = Attr().withStringFromValueFunction ([] (float v, int)
                         {
                             return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz"
                                                 : juce::String (juce::roundToInt (v)) + " Hz";
                         })
                         .withValueFromStringFunction ([] (const juce::String& s)
                         {
                             const float v = s.getFloatValue();
                             return s.containsIgnoreCase ("k") ? v * 1000.0f : v;
                         });
        Range cutoffRange (20.0f, 20000.0f,
                           [] (float s, float e, float t) { return s * std::pow (e / s, t); },
                           [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); });
        auto signedPercent = Attr().withStringFromValueFunction ([] (float v, int) { return signedInt (juce::roundToInt (v * 100.0f)) + " %"; })
                                   .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue() / 100.0f; });

        struct Defaults { bool on; int type; float cutoff; };
        const Defaults defaults[numFilters] { { true, FilterJunoLp, 20000.0f }, { false, FilterLp24, 20000.0f }, { false, FilterHp12, 20.0f } };

        for (int f = 0; f < numFilters; ++f)
        {
            const juce::String name = "Filter" + juce::String (f + 1) + " ";
            auto id = [f] (const juce::String& key) { return pid (filterID (f, key)); };
            const auto& d = defaults[f];

            layout.add (std::make_unique<juce::AudioParameterBool> (id ("on"), name + "On", d.on));
            layout.add (std::make_unique<juce::AudioParameterChoice> (id ("type"), name + "Type", filterTypeNames(), d.type));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("cutoff"), name + "Cutoff", cutoffRange, d.cutoff, hzAttr));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("res"), name + "Resonance", Range (0.0f, 1.0f), 0.0f, percentAttr()));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("drive"), name + "Drive", Range (0.0f, 1.0f), 0.0f, percentAttr()));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("key"), name + "Key Track", Range (0.0f, 1.0f), 0.0f, percentAttr()));
            Range volRange (0.0f, 2.0f);
            volRange.setSkewForCentre (1.0f);
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("volume"), name + "Volume", volRange, 1.0f, percentAttr()));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("pan"), name + "Pan", Range (-1.0f, 1.0f), 0.0f, signedPercent));
            layout.add (std::make_unique<juce::AudioParameterInt> (id ("poles"), name + "Poles", 1, 100, 48));
        }

        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (filterRouting), "Filter 2/3 Routing",
                                                                  juce::StringArray { "Series", "Parallel" }, RoutingSerial));

        // Modulation matrix: 16 slots of source -> destination, amount +-100 %, bipolar switch, on/off
        juce::StringArray destNames { "None" };
        for (const auto& d : modDestinations())
            destNames.add (d.fullName());

        for (int m = 0; m < numModSlots; ++m)
        {
            const juce::String name = "Mod " + juce::String (m + 1) + " ";
            auto id = [m] (const juce::String& key) { return pid (modID (m, key)); };
            layout.add (std::make_unique<juce::AudioParameterChoice> (id ("src"), name + "Source", modSourceNames(), SrcNone));
            layout.add (std::make_unique<juce::AudioParameterChoice> (id ("dst"), name + "Destination", destNames, 0));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("amt"), name + "Amount", Range (-1.0f, 1.0f), 0.0f, signedPercent));
            layout.add (std::make_unique<juce::AudioParameterBool> (id ("bipolar"), name + "Bipolar", false));
            layout.add (std::make_unique<juce::AudioParameterBool> (id ("on"), name + "On", true));
        }
    }

    // LFOs
    {
        juce::StringArray divisions;
        for (const auto& d : lfoDivisions)
            divisions.add (d.name);

        Range rateRange (0.01f, 50.0f,
                         [] (float s, float e, float t) { return s * std::pow (e / s, t); },
                         [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); });
        auto rateAttr = Attr().withStringFromValueFunction ([] (float v, int)
                         { return v < 1.0f ? juce::String (v, 2) + " Hz" : juce::String (v, v < 10.0f ? 2 : 1) + " Hz"; });
        auto degAttr = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 360.0f)) + juce::String::fromUTF8 ("\xc2\xb0"); })
                             .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue() / 360.0f; });
        Range lfoTime (0.0f, 10000.0f);
        lfoTime.setSkewForCentre (800.0f);

        for (int l = 0; l < numLfos; ++l)
        {
            const juce::String name = "LFO " + juce::String (l + 1) + " ";
            auto id = [l] (const juce::String& key) { return pid (lfoID (l, key)); };
            layout.add (std::make_unique<juce::AudioParameterChoice> (id ("shape"), name + "Shape",
                juce::StringArray { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Random" }, LfoSine));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("rate"), name + "Rate", rateRange, 2.0f, rateAttr));
            layout.add (std::make_unique<juce::AudioParameterBool> (id ("sync"), name + "Sync", false));
            layout.add (std::make_unique<juce::AudioParameterChoice> (id ("division"), name + "Division", divisions, lfoDefaultDivision));
            layout.add (std::make_unique<juce::AudioParameterChoice> (id ("trigger"), name + "Trigger",
                juce::StringArray { "Free", "Retrigger", "One Shot" }, LfoRetrigger));
            layout.add (std::make_unique<juce::AudioParameterBool> (id ("mono"), name + "Mono", false));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("phase"), name + "Phase", Range (0.0f, 1.0f), 0.0f, degAttr));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("delay"), name + "Delay", lfoTime, 0.0f, timeAttr()));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("fade"), name + "Fade In", lfoTime, 0.0f, timeAttr()));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("smooth"), name + "Smooth", Range (0.0f, 1.0f), 0.0f, percentAttr()));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("volume"), name + "Volume", Range (0.0f, 1.0f), 1.0f, percentAttr()));
        }
    }

    // Voicing
    {
        Range glideRange (0.0f, 2000.0f);
        glideRange.setSkewForCentre (200.0f);
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (voiceMode), "Voice Mode",
                                                                  juce::StringArray { "Poly", "Mono", "Legato" }, VoicePoly));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (glideTime), "Glide", glideRange, 80.0f,
            Attr().withStringFromValueFunction ([] (float ms, int) { return ms < 1.0f ? juce::String ("Off") : (ms < 1000.0f ? juce::String (juce::roundToInt (ms)) + " ms" : juce::String (ms / 1000.0f, 2) + " s"); })));
        layout.add (std::make_unique<juce::AudioParameterBool> (pid (glideAlways), "Glide Always", false));
        auto semisAttr = juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " st"; });
        layout.add (std::make_unique<juce::AudioParameterInt> (pid (bendUp), "Bend Up", 0, 36, 2, semisAttr));
        layout.add (std::make_unique<juce::AudioParameterInt> (pid (bendDown), "Bend Down", 0, 36, 2, semisAttr));
    }

    // Arpeggiator
    {
        juce::StringArray rates;
        for (const auto& r : arpRates)
            rates.add (r.name);

        layout.add (std::make_unique<juce::AudioParameterBool> (pid (arpOn), "Arp On", false));
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (arpMode), "Arp Mode",
            juce::StringArray { "Up", "Down", "Up / Down", "Down / Up", "Up & Down", "Converge", "Diverge", "As Played", "Random", "Chord" }, ArpUp));
        layout.add (std::make_unique<juce::AudioParameterInt> (pid (arpOctaves), "Arp Octaves", 1, 4, 1,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + " oct"; })));
        layout.add (std::make_unique<juce::AudioParameterChoice> (pid (arpRate), "Arp Rate", rates, arpDefaultRate));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (arpGate), "Arp Gate", Range (0.05f, 1.0f), 0.5f, percentAttr()));
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (arpSwing), "Arp Swing", Range (0.0f, 1.0f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v < 0.005f ? juce::String ("Off") : juce::String (juce::roundToInt (50.0f + v * 25.0f)) + " %"; })));
        layout.add (std::make_unique<juce::AudioParameterInt> (pid (arpRepeats), "Arp Repeats", 1, 4, 1,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + "x"; })));
        layout.add (std::make_unique<juce::AudioParameterBool> (pid (arpLatch), "Arp Latch", false));
        layout.add (std::make_unique<juce::AudioParameterInt> (pid (arpVelocity), "Arp Velocity", 0, 127, 0,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 0 ? juce::String ("Played") : juce::String (v); })));
        layout.add (std::make_unique<juce::AudioParameterInt> (pid (arpSteps), "Arp Steps", 1, arpMaxSteps, arpMaxSteps));
        for (int i = 0; i < arpMaxSteps; ++i)
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (pid (arpStepID (i)), "Arp Step " + juce::String (i + 1), true));
            layout.add (std::make_unique<juce::AudioParameterBool> (pid (arpAccentID (i)), "Arp Accent " + juce::String (i + 1), false));
        }
    }

    // FX: six serial slots, all off by default
    {
        const int defaultTypes[numFxSlots] { FxChorus, FxPhaser, FxFlanger, FxTremolo, FxDelay, FxReverb };
        for (int s = 0; s < numFxSlots; ++s)
        {
            const juce::String name = "FX" + juce::String (s + 1) + " ";
            auto id = [s] (const juce::String& key) { return pid (fxID (s, key)); };
            const auto& info = fxInfo (defaultTypes[s]);

            auto typeParam = std::make_unique<juce::AudioParameterChoice> (id ("type"), name + "Type", fxTypeNames(), defaultTypes[s]);
            const juce::AudioParameterChoice* typeRaw = typeParam.get();   // heap object, stays valid inside the APVTS
            layout.add (std::move (typeParam));
            layout.add (std::make_unique<juce::AudioParameterBool> (id ("on"), name + "On", false));
            layout.add (std::make_unique<juce::AudioParameterInt> (id ("mode"), name + "Mode", 0, 4, info.defaultMode,
                juce::AudioParameterIntAttributes().withStringFromValueFunction ([typeRaw] (int v, int)
                {
                    const auto& modes = fxInfo (typeRaw->getIndex()).modes;
                    return juce::isPositiveAndBelow (v, modes.size()) ? modes[v] : juce::String (v);
                })));
            layout.add (std::make_unique<juce::AudioParameterFloat> (id ("mix"), name + "Mix", Range (0.0f, 1.0f), info.defaultMix, percentAttr()));
            for (int k = 0; k < numFxParams; ++k)
                layout.add (std::make_unique<juce::AudioParameterFloat> (id ("p" + juce::String (k + 1)), name + "Param " + juce::String (k + 1),
                    Range (0.0f, 1.0f), info.defaults[(size_t) k],
                    Attr().withStringFromValueFunction ([typeRaw, k] (float v, int)
                          {
                              const int t = typeRaw->getIndex();
                              return fxInfo (t).params[(size_t) k].isEmpty() ? juce::String() : fxParamText (t, k, v);
                          })
                          .withValueFromStringFunction ([] (const juce::String& txt) { return txt.getFloatValue() / 100.0f; })));
        }
    }

    for (int m = 0; m < numMacros; ++m)
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid (macroID (m)), "Macro " + juce::String (m + 1),
                                                                 Range (0.0f, 1.0f), 0.0f, percentAttr()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (pid (masterGain), "Master Gain",
        Range (-48.0f, 6.0f, 0.0f, 2.0f), -6.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));

    return layout;
}

} // namespace aptum
