#include "SynthVoice.h"

namespace aptum
{

SynthVoice::SynthVoice (const SynthSettings& sharedSettings, int index)
    : settings (sharedSettings),
      driftRandom (0x6a7267 + index * 7919),   // deterministic per voice slot: a "component tolerance"
      voiceIndex (index)
{
    driftTolerance = driftRandom.nextFloat() * 2.0f - 1.0f;
}

void SynthVoice::prepare (double newSampleRate, int maxBlockSize, const AnalogBank* bank, ModContext* context)
{
    sampleRate = newSampleRate;
    ctx = context;
    setCurrentPlaybackSampleRate (sampleRate);
    for (auto& o : oscs)
        o.prepare (sampleRate, bank);
    for (auto& e : envs)
        e.setSampleRate (sampleRate);
    for (auto& b : envBuf)
        b.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    scratch.setSize (2, juce::jmax (1, maxBlockSize));
    for (auto& f : filters)
        f.prepare (sampleRate);
    parallelScratch.setSize (2, juce::jmax (1, maxBlockSize));

    for (size_t l = 0; l < (size_t) numLfos; ++l)
        lfos[l].prepare (sampleRate, 0x9e3779b9u * (uint32_t) (voiceIndex * numLfos + (int) l + 1));

    const auto numDests = modDestinations().size();
    offsets.assign (numDests, 0.0f);
    touchedFlag.assign (numDests, 0);
    touched.clear();
    touched.reserve (numDests);
    updateEnvelopes();
}

float SynthVoice::advanceDrift (int numSamples) noexcept
{
    const double dt = numSamples / sampleRate;

    // Slow wander: new random target every 0.3-1 s, approached with a 0.4 s lag
    wanderTimer -= dt;
    if (wanderTimer <= 0.0)
    {
        wanderTarget = driftRandom.nextFloat() * 2.0f - 1.0f;
        wanderTimer  = 0.3 + 0.7 * driftRandom.nextDouble();
    }
    wander += (wanderTarget - wander) * (float) (1.0 - std::exp (-dt / 0.4));

    // Up to +-6 cents tolerance and +-4 cents wander at full drift
    return driftTolerance * 0.06f + wander * 0.04f;
}

void SynthVoice::updateEnvelopes()
{
    for (size_t i = 0; i < (size_t) numEnvs; ++i)
    {
        const auto& e = settings.envs[i];
        envs[i].setParameters ({ e.attack, e.decay, e.sustain, e.release });
    }
}

int SynthVoice::usedEnvMask() const noexcept
{
    int mask = 0;

    for (const auto& o : settings.osc)
        for (size_t w = 0; w < (size_t) NumWaves; ++w)
            if (o.waveOn[w] && o.waveLevel[w] * o.level > 0.0f)
                mask |= 1 << juce::jlimit (0, numEnvs - 1, o.ampEnv);

    for (const auto& s : settings.subs)
        if (s.on && s.level > 0.0f)
            mask |= 1 << juce::jlimit (0, numEnvs - 1, s.ampEnv);

    return mask != 0 ? mask : 1;   // nothing audible: env 1 decides when the voice ends
}

//==============================================================================
float SynthVoice::sourceValue (int source, int envIndex) const noexcept
{
    switch (source)
    {
        case SrcEnv1: case SrcEnv2: case SrcEnv3: case SrcEnv4:
            return envIndex >= 0 ? envBuf[(size_t) (source - SrcEnv1)][(size_t) envIndex] : 0.0f;
        case SrcLfo1: case SrcLfo2: case SrcLfo3: case SrcLfo4:
            return lfoValue[(size_t) (source - SrcLfo1)];
        case SrcVelocity:   return velocity;
        case SrcNote:       return (float) note / 127.0f;
        case SrcModWheel:   return settings.block.modWheel;
        case SrcAftertouch: return juce::jmax (settings.block.pressure, polyPressure);
        case SrcPitchBend:  return bendSemis / 2.0f;
        case SrcRandom:     return randomValue;
        default:            return 0.0f;
    }
}

const SynthSettings& SynthVoice::computeModulation (int envIndex, int blockIndex, int n) noexcept
{
    // LFOs always run so their phase stays continuous whether or not they are routed
    for (size_t l = 0; l < (size_t) numLfos; ++l)
    {
        const auto& ls = settings.lfos[l];
        if (ls.mono)
        {
            const float* mono = settings.block.monoLfo[l];
            lfoValue[l] = mono != nullptr ? mono[juce::jmax (0, blockIndex)] : 0.0f;
        }
        else
        {
            lfoValue[l] = lfos[l].process (ls, settings.block.rateHz[l], n);
        }
    }

    for (int d : touched)
    {
        offsets[(size_t) d] = 0.0f;
        touchedFlag[(size_t) d] = 0;
    }
    touched.clear();
    extras = {};

    if (ctx == nullptr)
        return settings;

    for (const auto& r : settings.mods)
    {
        if (r.source == SrcNone || r.dest < 0 || r.dest >= (int) offsets.size() || r.amount == 0.0f)
            continue;

        const float v = sourceValue (r.source, envIndex);
        const float uni = modSourceIsBipolar (r.source) ? (v + 1.0f) * 0.5f : v;
        const float shaped = r.bipolar ? uni * 2.0f - 1.0f : uni;

        if (touchedFlag[(size_t) r.dest] == 0)
        {
            touchedFlag[(size_t) r.dest] = 1;
            touched.push_back (r.dest);
        }
        offsets[(size_t) r.dest] += r.amount * shaped;
    }

    if (touched.empty())
        return settings;

    modded = settings;
    const auto& dests = modDestinations();
    for (int d : touched)
    {
        const auto i = (size_t) d;
        const float norm = juce::jlimit (0.0f, 1.0f, ctx->baseNorm[i] + offsets[i]);
        applyModDest (dests[i], ctx->ranges[i].convertFrom0to1 (norm), ctx->basePlain[i], modded, extras);
    }
    return modded;
}

//==============================================================================
void SynthVoice::startNote (int midiNote, float vel, juce::SynthesiserSound*, int pitchWheelPosition)
{
    note         = midiNote;
    velocity     = vel;
    velocityGain = 0.25f + 0.75f * vel;   // gentle velocity curve
    bendSemis    = bendToSemis (pitchWheelPosition);
    polyPressure = 0.0f;
    randomValue  = driftRandom.nextFloat() * 2.0f - 1.0f;
    serial       = ctx != nullptr ? ++ctx->noteSerial : 0;

    // LFOs restart; free-running ones are moved onto the global clock on the first render
    for (auto& l : lfos)
        l.trigger (0.0);
    lfoPhasePending = true;

    updateEnvelopes();
    for (auto& e : envs)
    {
        e.reset();
        e.noteOn();
    }

    // Snap the oscillators to the modulated values at note start (envelopes still at 0)
    const auto& start = computeModulation (-1, 0, 0);
    oscs[0].noteOn (start.osc[0], start.subs);
    for (size_t i = 1; i < (size_t) numOscs; ++i)
        oscs[i].noteOn (start.osc[i], noSubs);

    // Fresh voice: filters start empty and jump straight to the current knob values
    for (auto& f : filters)
        f.reset();
    filterWasOn.fill (false);
    firstModBlock = true;
    tailing = false;
    quietSamples = 0;
}

void SynthVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        for (auto& e : envs)
            e.noteOff();
    }
    else
    {
        for (auto& e : envs)
            e.reset();
        tailing = false;
        clearCurrentNote();
    }
}

void SynthVoice::pitchWheelMoved (int newValue)
{
    bendSemis = bendToSemis (newValue);
}

//==============================================================================
void SynthVoice::renderFilters (const SynthSettings& cur, float* l, float* r, int n) noexcept
{
    auto run = [&] (int i, float* left, float* right)
    {
        const auto fi = (size_t) i;
        const auto& p = cur.filters[fi];
        if (! p.on)
        {
            filterWasOn[fi] = false;
            return false;
        }
        if (! filterWasOn[fi])
        {
            filters[fi].reset();   // switched on mid-note: start clean
            filterWasOn[fi] = true;
        }
        filters[fi].process (p, left, right, n, prevExtras.cutoffOct[fi], extras.cutoffOct[fi], note);
        return true;
    };

    run (0, l, r);

    if (cur.filterRouting == RoutingSerial)
    {
        run (1, l, r);
        run (2, l, r);
        return;
    }

    // Parallel: F2 and F3 both get F1's output and are summed. A filter that is off adds
    // nothing; with both off the signal passes straight through.
    auto* pl = parallelScratch.getWritePointer (0);
    auto* pr = parallelScratch.getWritePointer (1);
    std::copy (l, l + n, pl);
    std::copy (r, r + n, pr);

    const bool on2 = run (1, l, r);
    const bool on3 = run (2, pl, pr);

    if (on2 && on3)
    {
        juce::FloatVectorOperations::add (l, pl, n);
        juce::FloatVectorOperations::add (r, pr, n);
    }
    else if (on3)
    {
        std::copy (pl, pl + n, l);
        std::copy (pr, pr + n, r);
    }
}

void SynthVoice::publishDisplay() noexcept
{
    if (ctx == nullptr || serial != ctx->noteSerial)
        return;   // only the most recently started voice drives the display

    for (size_t d = 0; d < offsets.size(); ++d)
        ctx->liveOffset[d].store (offsets[d], std::memory_order_relaxed);

    for (size_t l = 0; l < (size_t) numLfos; ++l)
    {
        if (settings.lfos[l].mono)
            continue;   // the processor publishes mono LFOs
        double p = lfos[l].getPhase() + settings.lfos[l].phase;
        p -= std::floor (p);
        ctx->uiLfoPhase[l].store ((float) p, std::memory_order_relaxed);
        ctx->uiLfoValue[l].store (lfoValue[l], std::memory_order_relaxed);
    }
}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
{
    if (! isVoiceActive())
        return;

    updateEnvelopes();

    // Free-running poly LFOs: take the global clock's phase at this note's first sample
    if (lfoPhasePending)
    {
        for (size_t l = 0; l < (size_t) numLfos; ++l)
            if (settings.lfos[l].trigger == LfoFree)
                lfos[l].setPhase (settings.block.freePhase[l] + settings.block.rateHz[l] * startSample / sampleRate);
        lfoPhasePending = false;
    }

    const float driftUnit = advanceDrift (numSamples);
    const int envMask = usedEnvMask();
    const int numOutChannels = output.getNumChannels();

    while (numSamples > 0)
    {
        const int chunk = juce::jmin (numSamples, scratch.getNumSamples());
        scratch.clear (0, chunk);

        auto* l = scratch.getWritePointer (0);
        auto* r = scratch.getWritePointer (1);

        // All four envelopes advance together; sources pick the one they are assigned to
        for (size_t e = 0; e < (size_t) numEnvs; ++e)
            for (int i = 0; i < chunk; ++i)
                envBuf[e][(size_t) i] = envs[e].getNextSample();

        for (int off = 0; off < chunk; off += modBlock)
        {
            const int n = juce::jmin (modBlock, chunk - off);

            // Envelope sources use the value at the end of the sub-block; the filter
            // interpolates its cutoff from the previous sub-block's value, so it lags 32 samples, smoothly
            const auto& cur = computeModulation (off + n - 1, startSample + off, n);
            if (firstModBlock)
            {
                prevExtras = extras;
                currentGain = velocityGain * extras.voiceLevel;
                firstModBlock = false;
            }

            auto envFor = [&] (int index) -> const float* { return envBuf[(size_t) juce::jlimit (0, numEnvs - 1, index)].data() + off; };

            for (size_t i = 0; i < (size_t) numOscs; ++i)
            {
                const auto& o = cur.osc[i];
                const double semis = (double) note - 69.0 + o.pitchSemis + extras.pitchSemis[i] + extras.globalPitch
                                   + bendSemis + o.drift * driftUnit;
                const double hz = 440.0 * std::pow (2.0, semis / 12.0);

                if (i == 0)
                    oscs[0].render (o, cur.subs, hz, l + off, r + off, n, envFor (o.ampEnv),
                                    { envFor (cur.subs[0].ampEnv), envFor (cur.subs[1].ampEnv) });
                else
                    oscs[i].render (o, noSubs, hz, l + off, r + off, n, envFor (o.ampEnv));
            }

            // Filters on the summed voice (stereo: unison spread / pans are already applied)
            renderFilters (cur, l + off, r + off, n);

            // Velocity x modulated voice level, ramped across the sub-block
            const float targetGain = velocityGain * extras.voiceLevel;
            const float step = (targetGain - currentGain) / (float) n;
            for (int i = off; i < off + n; ++i)
            {
                currentGain += step;
                l[i] *= currentGain;
                r[i] *= currentGain;
            }
            currentGain = targetGain;
            prevExtras = extras;
        }

        bool finished = false;
        if (tailing)
        {
            // Fade over the last tailFade samples of the max tail, then track how long it has been quiet
            const int tailFade = juce::jmax (1, (int) (sampleRate * tailFadeSeconds));
            float peak = 0.0f;
            for (int i = 0; i < chunk; ++i)
            {
                const int left = tailSamplesLeft - i;
                if (left < tailFade)
                {
                    const float g = juce::jmax (0.0f, (float) left / (float) tailFade);
                    l[i] *= g;
                    r[i] *= g;
                }
                peak = juce::jmax (peak, std::abs (l[i]), std::abs (r[i]));
            }
            tailSamplesLeft -= chunk;
            quietSamples = peak < tailSilence ? quietSamples + chunk : 0;
            finished = tailSamplesLeft <= 0 || quietSamples >= (int) (sampleRate * tailQuietSeconds);
        }

        if (numOutChannels >= 2)
        {
            output.addFrom (0, startSample, scratch, 0, 0, chunk);
            output.addFrom (1, startSample, scratch, 1, 0, chunk);
        }
        else if (numOutChannels == 1)
        {
            output.addFrom (0, startSample, scratch, 0, 0, chunk, 0.5f);
            output.addFrom (0, startSample, scratch, 1, 0, chunk, 0.5f);
        }

        startSample += chunk;
        numSamples  -= chunk;

        if (finished)
        {
            tailing = false;
            clearCurrentNote();
            break;
        }

        if (! tailing)
        {
            bool anyActive = false;
            for (int e = 0; e < numEnvs; ++e)
                anyActive = anyActive || (((envMask >> e) & 1) != 0 && envs[(size_t) e].isActive());

            if (! anyActive)
            {
                // Envelopes done: oscillators are silent now, let the filters ring out
                tailing = true;
                tailSamplesLeft = (int) (sampleRate * tailMaxSeconds);
                quietSamples = 0;
            }
        }
    }

    publishDisplay();
}

} // namespace aptum
