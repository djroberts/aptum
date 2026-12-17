#include "ModMatrix.h"
#include "../Parameters.h"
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

        add ("noise_level", "Noise", "Level", DestField::NoiseLevel, 0);
        add ("noise_tone",  "Noise", "Tone",  DestField::NoiseTone, 0);
        add ("noise_pan",   "Noise", "Pan",   DestField::NoisePan, 0);
        add ("noise_key",   "Noise", "Key Track", DestField::NoiseKey, 0);
        add ("noise_rate",  "Noise", "Rate",  DestField::NoiseRate, 0);

        // Envelope and LFO knobs (appended last). An envelope / LFO can't modulate its own knobs.
        for (int e = 0; e < numEnvs; ++e)
        {
            const juce::String g = "Env " + juce::String (e + 1);
            auto envKnob = [&] (const char* key, const char* name, DestField f)
            {
                add (ParamIDs::envID (e, key), g, name, f, e)->env = e;
            };
            envKnob ("attack",        "Attack",        DestField::EnvAttack);
            envKnob ("decay",         "Decay",         DestField::EnvDecay);
            envKnob ("sustain",       "Sustain",       DestField::EnvSustain);
            envKnob ("release",       "Release",       DestField::EnvRelease);
            envKnob ("attack_curve",  "Attack Curve",  DestField::EnvAttackCurve);
            envKnob ("decay_curve",   "Decay Curve",   DestField::EnvDecayCurve);
            envKnob ("release_curve", "Release Curve", DestField::EnvReleaseCurve);
            envKnob ("volume",        "Volume",        DestField::EnvVolume);
        }

        for (int l = 0; l < numLfos; ++l)
        {
            const juce::String g = "LFO " + juce::String (l + 1);
            auto lfoKnob = [&] (const char* key, const char* name, DestField f)
            {
                add (ParamIDs::lfoID (l, key), g, name, f, l)->lfo = l;
            };
            lfoKnob ("rate",   "Rate",   DestField::LfoRate);
            lfoKnob ("phase",  "Phase",  DestField::LfoPhase);
            lfoKnob ("delay",  "Delay",  DestField::LfoDelay);
            lfoKnob ("fade",   "Fade In", DestField::LfoFade);
            lfoKnob ("smooth", "Smooth", DestField::LfoSmooth);
            lfoKnob ("volume", "Volume", DestField::LfoVolume);
        }

        add (ParamIDs::oscXMod, "Osc 2", "X-Mod", DestField::OscXMod, 1);

        // Continuous (unstepped) pitch sweep with no knob, e.g. for sweeping a hard-synced slave:
        // 100 % amount = 4 octaves (span 48 semis, overshoot allows the full +-48 from the centre)
        for (int o = 0; o < numOscs; ++o)
        {
            auto* sweep = add ({}, "Osc " + juce::String (o + 1), "Pitch Sweep", DestField::OscSweep, o);
            sweep->virtualMin = -24.0f; sweep->virtualMax = 24.0f;
            sweep->overshoot = true;
        }

        // Appended after the sweeps so saved destination indices stay valid
        for (int f = 0; f < numFilters; ++f)
            add ("filter" + juce::String (f + 1) + "_pan", "Filter " + juce::String (f + 1), "Pan", DestField::FilterPan, f);

        // Noise 2 comes last for the same reason
        add ("noise2_level", "Noise 2", "Level", DestField::NoiseLevel, 1);
        add ("noise2_tone",  "Noise 2", "Tone",  DestField::NoiseTone, 1);
        add ("noise2_pan",   "Noise 2", "Pan",   DestField::NoisePan, 1);
        add ("noise2_key",   "Noise 2", "Key Track", DestField::NoiseKey, 1);
        add ("noise2_rate",  "Noise 2", "Rate",  DestField::NoiseRate, 1);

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
             "Velocity", "Note", "Mod Wheel", "Aftertouch", "Pitch Bend", "Random",
             "Macro 1", "Macro 2", "Macro 3", "Macro 4" };
}

bool modSourceIsBipolar (int s) noexcept
{
    return (s >= SrcLfo1 && s <= SrcLfo4) || s == SrcPitchBend || s == SrcRandom;
}

bool isSelfModulation (int source, const ModDest& d) noexcept
{
    if (source >= SrcEnv1 && source <= SrcEnv4)
        return d.env == source - SrcEnv1;
    if (source >= SrcLfo1 && source <= SrcLfo4)
        return d.lfo == source - SrcLfo1;
    return false;
}

void applyModDest (const ModDest& d, float v, float base, SynthSettings& s, VoiceModExtras& x) noexcept
{
    const auto i = (size_t) d.index;
    switch (d.field)
    {
        case DestField::OscPitch:      x.pitchSemis[i] += v; break;
        case DestField::OscSweep:      x.pitchSemis[i] += v; break;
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
        case DestField::FilterPan:     s.filters[i].pan = v; break;
        case DestField::GlobalPitch:   x.globalPitch = v; break;
        case DestField::VoiceLevel:    x.voiceLevel = v; break;
        case DestField::NoiseLevel:    s.noises[i].level = v; break;
        case DestField::NoiseTone:     s.noises[i].tone = v; break;
        case DestField::NoisePan:      s.noises[i].pan = v; break;
        case DestField::NoiseKey:      s.noises[i].keyTrack = v; break;
        case DestField::NoiseRate:     s.noises[i].rate = v; break;

        // Envelope times are plain ms here, stored in seconds
        case DestField::EnvAttack:       s.envs[i].attack = v * 0.001f; break;
        case DestField::EnvDecay:        s.envs[i].decay = v * 0.001f; break;
        case DestField::EnvSustain:      s.envs[i].sustain = v; break;
        case DestField::EnvRelease:      s.envs[i].release = v * 0.001f; break;
        case DestField::EnvAttackCurve:  s.envs[i].attackCurve = v; break;
        case DestField::EnvDecayCurve:   s.envs[i].decayCurve = v; break;
        case DestField::EnvReleaseCurve: s.envs[i].releaseCurve = v; break;
        case DestField::EnvVolume:       s.envs[i].volume = v; break;

        case DestField::LfoRate:   s.lfos[i].rateHz = v; break;
        case DestField::LfoPhase:  s.lfos[i].phase = v; break;
        case DestField::LfoDelay:  s.lfos[i].delay = v * 0.001f; break;
        case DestField::LfoFade:   s.lfos[i].fade = v * 0.001f; break;
        case DestField::LfoSmooth: s.lfos[i].smooth = v; break;
        case DestField::LfoVolume: s.lfos[i].volume = v; break;

        case DestField::OscXMod:   s.link.xmod = v; break;
    }
}

} // namespace aptum
