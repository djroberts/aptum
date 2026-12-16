#include "Osc1.h"
#include "WavetableBank.h"

namespace aptum
{

namespace
{
    float targetLevel (const Osc1Settings& s, int wave) noexcept
    {
        return s.waveOn[(size_t) wave] ? s.waveLevel[(size_t) wave] * s.level : 0.0f;
    }

    float targetSubLevel (const SubSettings& s) noexcept
    {
        return s.on ? s.level : 0.0f;
    }

    /** Unison voice position in [-1, 1]; voices are spread evenly. */
    float unisonPosition (int index, int count) noexcept
    {
        return count <= 1 ? 0.0f : -1.0f + 2.0f * (float) index / (float) (count - 1);
    }

    /** Wraps a non-negative phase into [0, 1). */
    double wrap (double p) noexcept
    {
        return p - (double) (int) p;
    }

    /** Sub phase derived from the base clock: `octaves` down (0..3). */
    double subPhase (double base, int cycle, int octaves) noexcept
    {
        const int period = 1 << octaves;   // 1, 2, 4 or 8 base cycles per sub cycle
        return ((double) (cycle & (period - 1)) + base) / (double) period;
    }
}

Osc1::Osc1()
{
    for (auto& t : unisonTolerance)
        t = random.nextFloat() * 2.0f - 1.0f;
}

void Osc1::prepare (double newSampleRate, const AnalogBank* newBank)
{
    sampleRate = newSampleRate;
    bank = newBank;

    for (auto* group : { &levels, &phaseOffsets })
        for (auto& v : *group)
            v.reset (sampleRate, paramSmoothingSeconds);

    for (auto* group : { &subLevels, &subPhases, &subWidths, &subPans })
        for (auto& v : *group)
            v.reset (sampleRate, paramSmoothingSeconds);

    for (auto* v : { &pulseWidth, &pan, &spread })
        v->reset (sampleRate, paramSmoothingSeconds);
}

void Osc1::noteOn (const Osc1Settings& s, const std::array<SubSettings, numSubs>& subs)
{
    for (size_t w = 0; w < (size_t) NumWaves; ++w)
    {
        levels[w].setCurrentAndTargetValue (targetLevel (s, (int) w));
        phaseOffsets[w].setCurrentAndTargetValue (s.wavePhase[w]);
    }

    pulseWidth.setCurrentAndTargetValue (s.pulseWidth);
    pan.setCurrentAndTargetValue (s.pan);
    spread.setCurrentAndTargetValue (s.spread);

    for (size_t i = 0; i < (size_t) numSubs; ++i)
    {
        subLevels[i].setCurrentAndTargetValue (targetSubLevel (subs[i]));
        subPhases[i].setCurrentAndTargetValue (subs[i].phase);
        subWidths[i].setCurrentAndTargetValue (subs[i].width);
        subPans[i].setCurrentAndTargetValue (subs[i].pan);
    }

    // Base clock always starts at 0 so Osc 1 (centre) and the subs have a consistent attack.
    // Detuned unison voices get random phases so the stack doesn't phase-flam.
    basePhase = 0.0;
    baseCycle = 0;

    for (auto& p : phases)
        p = (double) random.nextFloat();
}

void Osc1::render (const Osc1Settings& s, const std::array<SubSettings, numSubs>& subs,
                   double noteHz, float* left, float* right, int numSamples,
                   const float* oscEnv, std::array<const float*, numSubs> subEnv,
                   std::array<float*, numSubs> subLeft, std::array<float*, numSubs> subRight) noexcept
{
    using Shape = AnalogBank::Shape;
    using Pair  = AnalogBank::Pair;

    if (bank == nullptr)
        return;

    for (size_t w = 0; w < (size_t) NumWaves; ++w)
    {
        levels[w].setTargetValue (targetLevel (s, (int) w));
        phaseOffsets[w].setTargetValue (s.wavePhase[w]);
    }

    pulseWidth.setTargetValue (s.pulseWidth);
    pan.setTargetValue (s.pan);
    spread.setTargetValue (s.spread);

    for (size_t i = 0; i < (size_t) numSubs; ++i)
    {
        subLevels[i].setTargetValue (targetSubLevel (subs[i]));
        subPhases[i].setTargetValue (subs[i].phase);
        subWidths[i].setTargetValue (subs[i].width);
        subPans[i].setTargetValue (subs[i].pan);
    }

    // Pan / spread: smoothed values at the start and end of this call; the equal-power gains
    // are computed at both ends and interpolated per sample (no cos/sin per sample)
    const float panStart = pan.getCurrentValue(), spreadStart = spread.getCurrentValue();
    pan.skip (numSamples);
    spread.skip (numSamples);
    const float panEnd = pan.getCurrentValue(), spreadEnd = spread.getCurrentValue();

    std::array<float, numSubs> subPanStart {}, subPanEnd {};
    for (size_t i = 0; i < (size_t) numSubs; ++i)
    {
        subPanStart[i] = subPans[i].getCurrentValue();
        subPans[i].skip (numSamples);
        subPanEnd[i] = subPans[i].getCurrentValue();
    }
    const float invN = 1.0f / (float) juce::jmax (1, numSamples);

    auto active = [] (const juce::SmoothedValue<float>& l) { return l.isSmoothing() || l.getTargetValue() > 0.0f; };
    const bool anyActive = std::any_of (levels.begin(), levels.end(), active)
                        || std::any_of (subLevels.begin(), subLevels.end(), active);

    // Silent: every accumulator freezes together, so relative phase is preserved.
    if (! anyActive)
        return;

    const int numVoices = juce::jlimit (1, maxUnison, s.unison);
    const int centre    = (numVoices % 2 == 1) ? numVoices / 2 : -1;   // voice that reads the base clock
    const float norm    = 1.0f / std::sqrt ((float) numVoices);

    const double baseInc = juce::jlimit (0.0, 0.49, noteHz / sampleRate);

    std::array<double, maxUnison> inc {};
    std::array<Pair, maxUnison> sawT {}, pulseT {}, triT {}, sineT {};
    std::array<float, maxUnison> gainL {}, gainR {}, stepL {}, stepR {};
    auto equalPower = [] (float p, float& l, float& r)
    {
        const float angle = (juce::jlimit (-1.0f, 1.0f, p) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        l = std::cos (angle);
        r = std::sin (angle);
    };

    for (int v = 0; v < numVoices; ++v)
    {
        const float pos   = unisonPosition (v, numVoices);
        const float tolCents = v == centre ? 0.0f : unisonTolerance[(size_t) v] * s.drift * 3.0f;
        const double hz   = v == centre ? noteHz
                                        : noteHz * std::pow (2.0, (double) (pos * s.detuneCents + tolCents) / 1200.0);
        inc[(size_t) v]   = v == centre ? baseInc : juce::jlimit (0.0, 0.49, hz / sampleRate);

        // Tables for this voice's own frequency (shape is frequency dependent per model)
        const auto band = AnalogBank::bandFor (inc[(size_t) v] * sampleRate);
        sawT[(size_t) v]   = bank->pair (s.model, Shape::Saw, band);
        pulseT[(size_t) v] = bank->pair (s.model, Shape::PulseSaw, band);
        triT[(size_t) v]   = bank->pair (s.model, Shape::Tri, band);
        sineT[(size_t) v]  = bank->pair (s.model, Shape::Sine, band);

        // Equal-power pan: osc pan shifts the whole stack, spread fans the voices around it
        float l0, r0, l1, r1;
        equalPower (panStart + pos * spreadStart, l0, r0);
        equalPower (panEnd + pos * spreadEnd, l1, r1);
        gainL[(size_t) v] = l0 * norm;
        gainR[(size_t) v] = r0 * norm;
        stepL[(size_t) v] = (l1 - l0) * norm * invN;
        stepR[(size_t) v] = (r1 - r0) * norm * invN;
    }

    // Subs: own model, tables for their own (lower) pitch, own equal-power pan
    std::array<Pair, numSubs> subT {}, subPulseT {};
    std::array<float, numSubs> subGainL {}, subGainR {}, subStepL {}, subStepR {};
    for (size_t i = 0; i < (size_t) numSubs; ++i)
    {
        float l1, r1;
        equalPower (subPanStart[i], subGainL[i], subGainR[i]);
        equalPower (subPanEnd[i], l1, r1);
        subStepL[i] = (l1 - subGainL[i]) * invN;
        subStepR[i] = (r1 - subGainR[i]) * invN;

        const auto band = AnalogBank::bandFor (baseInc * sampleRate / (double) (1 << juce::jlimit (0, 3, subs[i].octave)));
        const Shape shape = subs[i].wave == SubSine ? Shape::Sine
                          : subs[i].wave == SubTri  ? Shape::Tri
                                                    : Shape::Saw;
        subT[i]      = bank->pair (subs[i].model, shape, band);
        subPulseT[i] = bank->pair (subs[i].model, Shape::PulseSaw, band);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        const float saw   = levels[WaveSaw].getNextValue();
        const float pulse = levels[WavePulse].getNextValue();
        const float sine  = levels[WaveSine].getNextValue();
        const float tri   = levels[WaveTri].getNextValue();
        const double width = pulseWidth.getNextValue();

        // Per-waveform phase offsets relative to the shared accumulator
        const double offSaw   = phaseOffsets[WaveSaw].getNextValue();
        const double offPulse = phaseOffsets[WavePulse].getNextValue();
        const double offSine  = phaseOffsets[WaveSine].getNextValue();
        const double offTri   = phaseOffsets[WaveTri].getNextValue();

        float outL = 0.0f, outR = 0.0f;

        // --- Osc 1 unison stack ---
        for (int v = 0; v < numVoices; ++v)
        {
            const double p = v == centre ? basePhase : phases[(size_t) v];
            const size_t vi = (size_t) v;
            float sample = 0.0f;

            if (saw != 0.0f)
                sample += saw * sawT[vi].read (wrap (p + offSaw));

            if (pulse != 0.0f)
            {
                // Pulse = difference of two phase-shifted (filtered linear) saws: duty = width, DC-free
                const double pp = p + offPulse;
                sample += pulse * (pulseT[vi].read (wrap (pp)) - pulseT[vi].read (wrap (pp + width)));
            }

            if (sine != 0.0f) sample += sine * sineT[vi].read (wrap (p + offSine));
            if (tri  != 0.0f) sample += tri  * triT[vi].read (wrap (p + offTri));

            outL += sample * gainL[(size_t) v];
            outR += sample * gainR[(size_t) v];
            gainL[(size_t) v] += stepL[(size_t) v];
            gainR[(size_t) v] += stepR[(size_t) v];

            if (v != centre)
            {
                double next = p + inc[(size_t) v];
                if (next >= 1.0) next -= 1.0;
                phases[(size_t) v] = next;
            }
        }

        // --- Subs (centred, locked to the base clock) ---

        for (size_t k = 0; k < (size_t) numSubs; ++k)
        {
            const float lvl    = subLevels[k].getNextValue();
            const double off   = subPhases[k].getNextValue();
            const double sWidth = subWidths[k].getNextValue();

            const float gl = subGainL[k], gr = subGainR[k];
            subGainL[k] += subStepL[k];
            subGainR[k] += subStepR[k];

            if (lvl == 0.0f)
                continue;

            const double sp = wrap (subPhase (basePhase, baseCycle, juce::jlimit (0, 3, subs[k].octave)) + off);
            float v = 0.0f;

            if (subs[k].wave == SubPulse)
                v = subPulseT[k].read (sp) - subPulseT[k].read (wrap (sp + sWidth));
            else
                v = subT[k].read (sp);

            const float sv = lvl * v * (subEnv[k] != nullptr ? subEnv[k][i] : 1.0f);
            (subLeft[k] != nullptr ? subLeft[k] : left)[i]   += sv * gl;
            (subRight[k] != nullptr ? subRight[k] : right)[i] += sv * gr;
        }

        const float oscGain = oscEnv != nullptr ? oscEnv[i] : 1.0f;
        left[i]  += outL * oscGain;
        right[i] += outR * oscGain;

        // --- Advance the base clock ---
        basePhase += baseInc;
        if (basePhase >= 1.0)
        {
            basePhase -= 1.0;
            baseCycle = (baseCycle + 1) & 7;
        }
    }
}

} // namespace aptum
