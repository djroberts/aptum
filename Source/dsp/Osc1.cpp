#include "Osc1.h"
#include "WavetableBank.h"

namespace aptum
{

namespace
{
    const std::array<SubSettings, numSubs> noSubs {};   // all off (linked oscs have no subs)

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

    /** Hard sync landing on a stepped table (saw / pulse-saw: own discontinuity at table phase 0).

        A band-limited table smears its discontinuity over a few samples. If a reset lands inside
        that transition, playing on from there leaves half a transition, which is not band-limited
        (the minBLEP alone only reaches ~-53 dB there). So inside the transition zone the table is
        replaced by its naive ramps (linear extrapolations from just outside the zone), and if the
        slave crosses the discontinuity right after the reset, that naive jump gets its own minBLEP.

        Adds amp x corrections to `ring` (slot ringPos + 1 + j = j-th sample after the reset, which
        lies x0 + j samples after it) and returns amp x (naive - table) at the landing point, to be
        included in the reset step height. */
    float syncSteppedLanding (const AnalogBank::Pair& table, double q0, double inc, double x0, float amp,
                              const MinBlep& blep, float* ring, int ringSize, int ringPos) noexcept
    {
        constexpr double zoneSamples = 8.0;   // transition half width, render samples (~4 at the base rate)
        const double e = juce::jmin (0.25, zoneSamples * inc);
        if (amp == 0.0f || inc <= 0.0 || (q0 >= e && q0 <= 1.0 - e))
            return 0.0f;

        auto T = [&] (double q) { return (double) table.read (wrap (q)); };
        constexpr double d = 1.0 / AnalogBank::size;
        const double slopeAfter  = (T (e + d) - T (e - d)) / (2.0 * d);
        const double slopeBefore = (T (1.0 - e + d) - T (1.0 - e - d)) / (2.0 * d);
        const double tAfter = T (e), tBefore = T (1.0 - e);
        auto naiveAfter  = [&] (double q) { return tAfter + (q - e) * slopeAfter; };            // q in [0, e)
        auto naiveBefore = [&] (double q) { return tBefore + (q - (1.0 - e)) * slopeBefore; };  // q in (1 - e, 1]

        const bool before = q0 > 1.0 - e;   // landed just before the discontinuity: it is crossed after the reset
        const double landing  = before ? naiveBefore (q0) - T (q0) : naiveAfter (q0) - T (q0);
        const double crossing = before ? (1.0 - q0) / inc : -1.0;   // samples after the reset
        const double jump     = naiveAfter (0.0) - naiveBefore (1.0);

        for (int j = 0; j < ringSize - 1; ++j)
        {
            const double x = x0 + j;
            const double q = q0 + x * inc;
            double c = 0.0;

            if (! before)
            {
                if (q >= e)
                    break;
                c = naiveAfter (q) - T (q);
            }
            else
            {
                if (q < 1.0)
                    c = naiveBefore (q) - T (q);
                else if (q - 1.0 < e)
                    c = naiveAfter (q - 1.0) - T (q - 1.0);
                else if (x - crossing >= MinBlep::length)
                    break;

                if (x > crossing)
                    c += jump * blep.residual (x - crossing);
            }

            ring[(ringPos + 1 + j) % ringSize] += amp * (float) c;
        }

        return amp * (float) landing;
    }

    /** Frequency ratio of a sub relative to the base: octaves below (+) / above (-). */
    double subRatio (int octaves) noexcept
    {
        octaves = juce::jlimit (-3, 3, octaves);
        return octaves >= 0 ? 1.0 / (double) (1 << octaves) : (double) (1 << -octaves);
    }

    /** Sub phase derived from the base clock: `octaves` down (1..3), or up when negative (-3..-1). */
    double subPhase (double base, int cycle, int octaves) noexcept
    {
        if (octaves < 0)
            return wrap (base * (double) (1 << -octaves));   // integer cycles drop out of the fraction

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
    MinBlep::instance();   // build the sync table here, not on the audio thread

    smootherRate = 0.0;
    setSmootherRate (sampleRate);
}

void Osc1::setSmootherRate (double rate) noexcept
{
    if (juce::exactlyEqual (rate, smootherRate))
        return;
    smootherRate = rate;

    // Smoothers advance once per rendered sample: re-time them for this rate (keeping value and target),
    // so ramps take paramSmoothingSeconds whether rendering at the base or the oversampled rate
    auto retime = [rate] (juce::SmoothedValue<float>& v)
    {
        const float cur = v.getCurrentValue(), tgt = v.getTargetValue();
        v.reset (rate, paramSmoothingSeconds);
        v.setCurrentAndTargetValue (cur);
        v.setTargetValue (tgt);
    };

    for (auto* group : { &levels, &phaseOffsets })
        for (auto& v : *group)
            retime (v);

    for (auto* group : { &subLevels, &subPhases, &subWidths, &subPans })
        for (auto& v : *group)
            retime (v);

    for (auto* v : { &pulseWidth, &pan, &spread, &xmodDepth })
        retime (*v);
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
    for (auto& r : blepRing)
        r.fill (0.0f);
    blepPos = 0;
    xmodDepth.setCurrentAndTargetValue (-1.0f);   // < 0: snap to the first linked render's depth

    for (auto& p : phases)
        p = (double) random.nextFloat();
}

void Osc1::render (const Osc1Settings& s, const std::array<SubSettings, numSubs>& subs,
                   double noteHz, float* left, float* right, int numSamples,
                   const float* oscEnv, std::array<const float*, numSubs> subEnv,
                   std::array<float*, numSubs> subLeft, std::array<float*, numSubs> subRight) noexcept
{
    renderImpl (s, subs, noteHz, 1, left, right, numSamples, oscEnv, subEnv, subLeft, subRight, nullptr, nullptr, false, 0.0f);
}

void Osc1::renderLinked (const Osc1Settings& s, double noteHz, int oversample, float* left, float* right, int numSamples,
                         LinkBuffer* linkOut, const LinkBuffer* linkIn, bool sync, float xmod) noexcept
{
    jassert (numSamples <= LinkBuffer::maxSamples);
    renderImpl (s, noSubs, noteHz, juce::jmax (1, oversample), left, right, juce::jmin (numSamples, LinkBuffer::maxSamples),
                nullptr, {}, {}, {}, linkOut, linkIn, sync, xmod);
}

void Osc1::renderImpl (const Osc1Settings& s, const std::array<SubSettings, numSubs>& subs,
                       double noteHz, int oversample, float* left, float* right, int numSamples,
                       const float* oscEnv, std::array<const float*, numSubs> subEnv,
                       std::array<float*, numSubs> subLeft, std::array<float*, numSubs> subRight,
                       LinkBuffer* linkOut, const LinkBuffer* linkIn, bool sync, float xmod) noexcept
{
    using Shape = AnalogBank::Shape;
    using Pair  = AnalogBank::Pair;

    if (bank == nullptr)
        return;

    const double rate = sampleRate * oversample;   // the rate this call renders at
    setSmootherRate (rate);

    if (linkIn != nullptr)
    {
        if (xmodDepth.getCurrentValue() < 0.0f)
            xmodDepth.setCurrentAndTargetValue (xmod);
        else
            xmodDepth.setTargetValue (xmod);
    }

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
    // A link master keeps its base clock (and modulator) running: sync / x-mod with Osc 3 muted is the classic patch.
    if (! anyActive && linkOut == nullptr)
        return;

    const int numVoices = juce::jlimit (1, maxUnison, s.unison);
    const int centre    = (numVoices % 2 == 1) ? numVoices / 2 : -1;   // voice that reads the base clock
    const float norm    = 1.0f / std::sqrt ((float) numVoices);

    const double baseInc = juce::jlimit (0.0, 0.49, noteHz / rate);

    // Cross mod active this call: the slave's tables then follow its instantaneous pitch per sample
    const bool xmodActive = linkIn != nullptr && (xmodDepth.getCurrentValue() > 0.0f || xmodDepth.getTargetValue() > 0.0f);
    constexpr double maxInc = 0.45;   // pitch ceiling under cross mod (cycles per rendered sample)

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
        inc[(size_t) v]   = v == centre ? baseInc : juce::jlimit (0.0, 0.49, hz / rate);

        // Tables for this voice's own frequency (shape is frequency dependent per model)
        const auto band = AnalogBank::bandFor (inc[(size_t) v] * rate);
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

        const auto band = AnalogBank::bandFor (baseInc * rate * subRatio (subs[i].octave));
        const Shape shape = subs[i].wave == SubSine ? Shape::Sine
                          : subs[i].wave == SubTri  ? Shape::Tri
                                                    : Shape::Saw;
        subT[i]      = bank->pair (subs[i].model, shape, band);
        subPulseT[i] = bank->pair (subs[i].model, Shape::PulseSaw, band);
    }

    // Link master: the waveform mix at the base clock (wave on / level, not osc level or envelope),
    // in JP-8 "10 V" units: saw / pulse 0..1 (unipolar), sine / tri -0.5..0.5; weights normalised
    // so a single full-level wave has that full swing
    Pair modSawT {}, modPulseT {}, modSineT {}, modTriT {};
    std::array<float, NumWaves> modWeight {};
    if (linkOut != nullptr)
    {
        const auto band = AnalogBank::bandFor (baseInc * rate);
        modSawT   = bank->pair (s.model, Shape::Saw, band);
        modPulseT = bank->pair (s.model, Shape::PulseSaw, band);
        modSineT  = bank->pair (s.model, Shape::Sine, band);
        modTriT   = bank->pair (s.model, Shape::Tri, band);

        float sum = 0.0f;
        for (size_t w = 0; w < (size_t) NumWaves; ++w)
        {
            modWeight[w] = s.waveOn[w] ? juce::jmax (0.0f, s.waveLevel[w]) : 0.0f;
            sum += modWeight[w];
        }
        // Wave levels only set the mix: the JP-8's selected waveform always has its full swing
        if (sum > 0.0f)
            for (auto& w : modWeight)
                w /= sum;
    }

    const auto& blep = MinBlep::instance();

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

        // Unison voice waveform at phase p (any non-negative value)
        auto voiceSample = [&] (size_t vi, double p) noexcept
        {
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
            return sample;
        };

        // --- Link slave: master wrap in [i, i+1) at fraction t, and frequency modulation ---
        const float syncT = (linkIn != nullptr && sync) ? linkIn->wrapAt[(size_t) i] : -1.0f;
        // Exponential cross mod: every voice's frequency x 2^(depth * octaves * m), detune ratios kept
        const double fmOct = xmodActive ? (double) xmodDepth.getNextValue() * xmodOctaves * (double) linkIn->mod[(size_t) i] : 0.0;
        const double fmRatio = fmOct != 0.0 ? std::exp2 (fmOct) : 1.0;
        const double baseIncNow = fmOct != 0.0 ? juce::jmin (maxInc, baseInc * fmRatio) : baseInc;

        // --- Osc 1 unison stack ---
        for (int v = 0; v < numVoices; ++v)
        {
            const size_t vi = (size_t) v;
            const double p  = v == centre ? basePhase : phases[vi];
            const double vInc = v == centre ? baseIncNow
                              : fmOct != 0.0 ? juce::jmin (maxInc, inc[vi] * fmRatio)
                                             : inc[vi];

            if (xmodActive)
            {
                // Tables for the instantaneous pitch (neighbouring bands crossfade, so this is continuous)
                const auto band = AnalogBank::bandFor (vInc * rate);
                sawT[vi]   = bank->pair (s.model, Shape::Saw, band);
                pulseT[vi] = bank->pair (s.model, Shape::PulseSaw, band);
                sineT[vi]  = bank->pair (s.model, Shape::Sine, band);
                triT[vi]   = bank->pair (s.model, Shape::Tri, band);
            }

            auto& ring = blepRing[vi];
            float sample = voiceSample (vi, p) + ring[(size_t) blepPos];
            ring[(size_t) blepPos] = 0.0f;

            if (syncT >= 0.0f)
            {
                // Hard sync at i + t: the slave jumps from its waveform at p + t * inc to phase 0.
                // minBLEP of the measured step on the following samples (causal: this one is untouched).
                const double x0 = 1.0 - (double) syncT;
                float landingFix = 0.0f;
                if (saw != 0.0f)
                    landingFix += syncSteppedLanding (sawT[vi], wrap (offSaw), vInc, x0, saw, blep, ring.data(), blepRingSize, blepPos);
                if (pulse != 0.0f)
                {
                    landingFix += syncSteppedLanding (pulseT[vi], wrap (offPulse), vInc, x0, pulse, blep, ring.data(), blepRingSize, blepPos);
                    landingFix += syncSteppedLanding (pulseT[vi], wrap (offPulse + width), vInc, x0, -pulse, blep, ring.data(), blepRingSize, blepPos);
                }

                const float h = voiceSample (vi, 0.0) + landingFix - voiceSample (vi, p + syncT * vInc);
                if (h != 0.0f)
                    for (int j = 0; j < MinBlep::length; ++j)
                        ring[(size_t) ((blepPos + 1 + j) % blepRingSize)] += h * blep.residual (x0 + j);
            }

            outL += sample * gainL[vi];
            outR += sample * gainR[vi];
            gainL[vi] += stepL[vi];
            gainR[vi] += stepR[vi];

            if (v != centre)
            {
                double next = syncT >= 0.0f ? (1.0 - syncT) * vInc : p + vInc;
                if (next >= 1.0) next -= 1.0;
                phases[vi] = next;
            }
        }
        blepPos = (blepPos + 1) % blepRingSize;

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

            const double sp = wrap (subPhase (basePhase, baseCycle, juce::jlimit (-3, 3, subs[k].octave)) + off);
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

        // --- Link master: modulator and the exact time of the next base clock wrap ---
        if (linkOut != nullptr)
        {
            const double bp = basePhase;
            float m = 0.0f;
            // Saw -1..1 -> 0..1. Pulse (difference of saws) swings -2w..2(1-w) -> 0..1. Sine / tri -> +-0.5.
            // Unipolar ones are clamped at 0: the band-limited tables ring slightly below their floor.
            if (modWeight[WaveSaw] > 0.0f)
                m += modWeight[WaveSaw] * juce::jmax (0.0f, 0.5f * (modSawT.read (wrap (bp + offSaw)) + 1.0f));
            if (modWeight[WavePulse] > 0.0f)
                m += modWeight[WavePulse] * juce::jmax (0.0f, 0.5f * (modPulseT.read (wrap (bp + offPulse))
                                                                      - modPulseT.read (wrap (bp + offPulse + width))) + (float) width);
            if (modWeight[WaveSine] > 0.0f) m += modWeight[WaveSine] * 0.5f * modSineT.read (wrap (bp + offSine));
            if (modWeight[WaveTri] > 0.0f)  m += modWeight[WaveTri]  * 0.5f * modTriT.read (wrap (bp + offTri));

            linkOut->mod[(size_t) i]    = m;
            linkOut->wrapAt[(size_t) i] = (baseIncNow > 0.0 && bp + baseIncNow >= 1.0) ? (float) ((1.0 - bp) / baseIncNow) : -1.0f;
        }

        // --- Advance the base clock (a synced slave restarts it at the master's wrap) ---
        if (syncT >= 0.0f)
        {
            basePhase = (1.0 - syncT) * baseIncNow;
            baseCycle = 0;
        }
        else
        {
            basePhase += baseIncNow;
            if (basePhase >= 1.0)
            {
                basePhase -= 1.0;
                baseCycle = (baseCycle + 1) & 7;
            }
        }
    }
}

} // namespace aptum
