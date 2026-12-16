#include "ModMatrix.h"
#include <cmath>

namespace aptum
{

namespace
{
    std::vector<ModDest> build()
    {
        std::vector<ModDest> d;
        auto add = [&d] (juce::String id, juce::String group, juce::String name, DestField f, int index, int wave = 0)
        {
            ModDest m;
            m.paramID = std::move (id); m.group = std::move (group); m.name = std::move (name);
            m.field = f; m.index = index; m.wave = wave;
            d.push_back (m);
            return &d.back();
        };

        const char* waveKeys[]  = { "saw", "pulse", "sine", "tri" };
        const char* waveNames[] = { "Saw", "Pulse", "Sine", "Tri" };

        // NOTE: append only - destination indices are stored in saved patches
        for (int o = 0; o < numOscs; ++o)
        {
            const juce::String g = "Osc " + juce::String (o + 1);
            const juce::String pre = "osc" + juce::String (o + 1) + "_";

            auto* pitch = add ({}, g, "Pitch", DestField::OscPitch, o);
            pitch->virtualMin = -24.0f; pitch->virtualMax = 24.0f;
            pitch->aliases = { pre + "octave", pre + "semi" };

            add (pre + "fine", g, "Fine", DestField::OscFine, o);
            add (pre + "level", g, "Level", DestField::OscLevel, o);
            for (int w = 0; w < NumWaves; ++w)
                add (pre + waveKeys[w] + "_level", g, juce::String (waveNames[w]) + " Level", DestField::OscWaveLevel, o, w);
            add (pre + "pulse_width", g, "Pulse Width", DestField::OscPulseWidth, o);
            for (int w = 0; w < NumWaves; ++w)
                add (pre + waveKeys[w] + "_phase", g, juce::String (waveNames[w]) + " Phase", DestField::OscWavePhase, o, w);
            add (pre + "detune", g, "Detune", DestField::OscDetune, o);
            add (pre + "spread", g, "Spread", DestField::OscSpread, o);
            add (pre + "pan", g, "Pan", DestField::OscPan, o);
            add (pre + "drift", g, "Drift", DestField::OscDrift, o);
        }

        for (int i = 0; i < numSubs; ++i)
        {
            const juce::String g = "Sub " + juce::String (i + 1);
            const juce::String pre = "sub" + juce::String (i + 1) + "_";
            add (pre + "level", g, "Level", DestField::SubLevel, i);
            add (pre + "width", g, "Pulse Width", DestField::SubWidth, i);
            add (pre + "phase", g, "Phase", DestField::SubPhase, i);
            add (pre + "pan", g, "Pan", DestField::SubPan, i);
        }

        for (int f = 0; f < numFilters; ++f)
        {
            const juce::String g = "Filter " + juce::String (f + 1);
            const juce::String pre = "filter" + juce::String (f + 1) + "_";
            add (pre + "cutoff", g, "Cutoff", DestField::FilterCutoff, f);
            add (pre + "res", g, "Resonance", DestField::FilterRes, f);
            add (pre + "drive", g, "Drive", DestField::FilterDrive, f);
            add (pre + "key", g, "Key Track", DestField::FilterKey, f);
            add (pre + "volume", g, "Volume", DestField::FilterVolume, f);
        }

        auto* gp = add ({}, "Voice", "Pitch", DestField::GlobalPitch, 0);
        gp->virtualMin = -24.0f; gp->virtualMax = 24.0f;
        auto* vl = add ({}, "Voice", "Level", DestField::VoiceLevel, 0);
        vl->virtualMin = 0.0f; vl->virtualMax = 2.0f;

        return d;
    }
}

const std::vector<ModDest>& modDestinations()
{
    static const std::vector<ModDest> dests = build();
    return dests;
}

int findModDest (const juce::String& paramID)
{
    const auto& d = modDestinations();
    for (size_t i = 0; i < d.size(); ++i)
        if ((! d[i].isVirtual() && d[i].paramID == paramID) || d[i].aliases.contains (paramID))
            return (int) i;
    return -1;
}

juce::StringArray modSourceNames()
{
    return { "None", "Env 1", "Env 2", "Env 3", "Env 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4",
             "Velocity", "Note", "Mod Wheel", "Aftertouch", "Pitch Bend", "Random" };
}

bool modSourceIsBipolar (int s) noexcept
{
    return (s >= SrcLfo1 && s <= SrcLfo4) || s == SrcPitchBend || s == SrcRandom;
}

void applyModDest (const ModDest& d, float v, float base, SynthSettings& s, VoiceModExtras& x) noexcept
{
    const auto i = (size_t) d.index;
    switch (d.field)
    {
        case DestField::OscPitch:      x.pitchSemis[i] = v; break;
        case DestField::OscFine:       s.osc[i].pitchSemis += (v - base) / 100.0f; break;   // fine is folded into pitchSemis
        case DestField::OscLevel:      s.osc[i].level = v; break;
        case DestField::OscWaveLevel:  s.osc[i].waveLevel[(size_t) d.wave] = v; break;
        case DestField::OscWavePhase:  s.osc[i].wavePhase[(size_t) d.wave] = v - std::floor (v); break;
        case DestField::OscPulseWidth: s.osc[i].pulseWidth = v; break;
        case DestField::OscDetune:     s.osc[i].detuneCents = v; break;
        case DestField::OscSpread:     s.osc[i].spread = v; break;
        case DestField::OscPan:        s.osc[i].pan = v; break;
        case DestField::OscDrift:      s.osc[i].drift = v; break;
        case DestField::SubLevel:      s.subs[i].level = v; break;
        case DestField::SubWidth:      s.subs[i].width = v; break;
        case DestField::SubPhase:      s.subs[i].phase = v - std::floor (v); break;
        case DestField::SubPan:        s.subs[i].pan = v; break;
        case DestField::FilterCutoff:  x.cutoffOct[i] = std::log2 (std::max (1.0f, v) / std::max (1.0f, base)); break;
        case DestField::FilterRes:     s.filters[i].res = v; break;
        case DestField::FilterDrive:   s.filters[i].drive = v; break;
        case DestField::FilterKey:     s.filters[i].keyTrack = v; break;
        case DestField::FilterVolume:  s.filters[i].volume = v; break;
        case DestField::GlobalPitch:   x.globalPitch = v; break;
        case DestField::VoiceLevel:    x.voiceLevel = v; break;
    }
}

} // namespace aptum
