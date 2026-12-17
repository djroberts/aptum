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
    noise.prepare (sampleRate, 0x2545f491u * (uint32_t) (voiceIndex + 1));
    for (auto& b : envBuf)
        b.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    scratch.setSize (2, juce::jmax (1, maxBlockSize));
    for (auto& f : filters)
        f.prepare (sampleRate);
    parallelScratch.setSize (2, juce::jmax (1, maxBlockSize));
    sourceBus.setSize (2 * (numFilters + 1), juce::jmax (1, maxBlockSize));

    for (size_t l = 0; l < (size_t) numLfos; ++l)
        lfos[l].prepare (sampleRate, 0x9e3779b9u * (uint32_t) (voiceIndex * numLfos + (int) l + 1));

    const auto numDests = modDestinations().size();
    offsets.assign (numDests, 0.0f);
    touchedFlag.assign (numDests, 0);
    touched.clear();
    touched.reserve (numDests);
    updateEnvelopes();
}

void SynthVoice::resetLink() noexcept
{
    for (auto& chain : linkDecimators)
        for (auto& d : chain)
            d.reset();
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
        envs[i].setParameters (settings.envs[i]);

    lfoParams = settings.lfos;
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

    if (settings.noise.on && settings.noise.level > 0.0f)
        mask |= 1 << juce::jlimit (0, numEnvs - 1, settings.noise.ampEnv);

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
    // LFOs always run so their phase stays continuous whether or not they are routed.
    // They use the settings of the previous pass, so an LFO can modulate another without a loop.
    for (size_t l = 0; l < (size_t) numLfos; ++l)
    {
        const auto& ls = lfoParams[l];
        if (ls.mono)
        {
            // Mono LFOs run in the processor (shared by all voices, volume included there)
            const float* mono = settings.block.monoLfo[l];
            lfoValue[l] = mono != nullptr ? mono[juce::jmax (0, blockIndex)] : 0.0f;
        }
        else
        {
            lfoValue[l] = lfos[l].process (ls, lfoRateHz (ls, settings.block.bpm), n) * ls.volume;
        }
    }

    for (int d : touched)
    {
        offsets[(size_t) d] = 0.0f;
        touchedFlag[(size_t) d] = 0;
    }
    touched.clear();
    extras = {};

    const SynthSettings* out = &settings;
    const auto& dests = modDestinations();

    for (const auto& r : settings.mods)
    {
        if (ctx == nullptr)
            break;
        if (! r.enabled || r.source == SrcNone || r.dest < 0 || r.dest >= (int) offsets.size() || r.amount == 0.0f)
            continue;
        if (isSelfModulation (r.source, dests[(size_t) r.dest]))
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

    if (! touched.empty())
    {
        modded = settings;
        for (int d : touched)
        {
            const auto i = (size_t) d;
            const auto& dest = dests[i];
            if (dest.overshoot)
            {
                // Linear past the range ends (NormalisableRange would clamp)
                const float norm = juce::jlimit (-0.5f, 1.5f, ctx->baseNorm[i] + offsets[i]);
                applyModDest (dest, dest.virtualMin + norm * (dest.virtualMax - dest.virtualMin), ctx->basePlain[i], modded, extras);
                continue;
            }
            const float norm = juce::jlimit (0.0f, 1.0f, ctx->baseNorm[i] + offsets[i]);
            applyModDest (dest, ctx->ranges[i].convertFrom0to1 (norm), ctx->basePlain[i], modded, extras);
        }
        out = &modded;
    }

    lfoParams = out->lfos;   // next pass's LFO settings (modulated ones included)
    return *out;
}

//==============================================================================
void SynthVoice::advanceGlide (int numSamples) noexcept
{
    if (glideSamples <= 0)
        return;

    const int n = juce::jmin (numSamples, glideSamples);
    pitchNote += glideStep * n;
    glideSamples -= n;
    if (glideSamples <= 0)
        pitchNote = note;
}

void SynthVoice::startNote (int midiNote, float vel, juce::SynthesiserSound*, int pitchWheelPosition)
{
    const auto req = next;
    next = {};

    note = midiNote;
    const float glideSeconds = settings.voicing.glideSeconds;
    pitchNote = (double) midiNote;
    glideSamples = 0;
    if (req.glideFrom >= 0.0f && glideSeconds > 0.0f && std::abs (req.glideFrom - (float) midiNote) > 1.0e-3f)
    {
        pitchNote    = req.glideFrom;
        glideSamples = juce::jmax (1, (int) (glideSeconds * sampleRate));
        glideStep    = ((double) midiNote - pitchNote) / glideSamples;
    }

    bendSemis = bendToSemis (pitchWheelPosition);
    serial    = ctx != nullptr ? ++ctx->noteSerial : 0;
    tailing = false;
    quietSamples = 0;

    if (req.continuing)
    {
        // Mono / legato: the voice keeps sounding, only pitch (and optionally the envelopes) change
        if (req.retrigger)
        {
            velocity     = vel;
            velocityGain = 0.25f + 0.75f * vel;
            randomValue  = driftRandom.nextFloat() * 2.0f - 1.0f;
            for (auto& l : lfos)
                l.trigger (0.0);
            lfoPhasePending = true;
            updateEnvelopes();
            for (auto& e : envs)
                e.noteOn();   // attacks from the current level: no click
        }
        return;
    }

    velocity     = vel;
    velocityGain = 0.25f + 0.75f * vel;   // gentle velocity curve
    polyPressure = 0.0f;
    randomValue  = driftRandom.nextFloat() * 2.0f - 1.0f;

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
    linkOversampled = linkUsed (start);
    resetLink();
    noise.reset();

    // Fresh voice: filters start empty and jump straight to the current knob values
    for (auto& f : filters)
        f.reset();
    filterWasOn.fill (false);
    firstModBlock = true;

    if (req.join != nullptr && req.join != this)
    {
        // Legato: same envelope / LFO position as the voice that is already held
        envs = req.join->envs;
        lfos = req.join->lfos;
        lfoPhasePending = false;
    }
}

void SynthVoice::stopNote (float, bool allowTailOff)
{
    if (! allowTailOff && next.continuing)
        return;   // the synth is re-using this voice for the next note (mono / legato)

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
void SynthVoice::renderFilters (const SynthSettings& cur, float* outL, float* outR, int off, int n) noexcept
{
    // Source buses: 0..2 feed filters 1..3, 3 goes straight to the output
    auto bus = [&] (int k, int ch) { return sourceBus.getWritePointer (2 * k + ch) + off; };
    auto add = [n] (float* dst, const float* src) { juce::FloatVectorOperations::add (dst, src, n); };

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
        filters[fi].process (p, left, right, n, prevExtras.cutoffOct[fi], extras.cutoffOct[fi], (float) pitchNote);
        return true;
    };

    float* l = bus (0, 0);
    float* r = bus (0, 1);
    run (0, l, r);

    if (cur.filterRouting == RoutingSerial)
    {
        add (l, bus (1, 0)); add (r, bus (1, 1));
        run (1, l, r);
        add (l, bus (2, 0)); add (r, bus (2, 1));
        run (2, l, r);
        std::copy (l, l + n, outL);
        std::copy (r, r + n, outR);
    }
    else
    {
        // Parallel: F2 and F3 both get F1's output (plus whatever is routed to them) and are summed.
        // A filter that is off passes its own routed sources through; with both off F1 passes straight through.
        auto* pl = parallelScratch.getWritePointer (0);
        auto* pr = parallelScratch.getWritePointer (1);
        std::copy (l, l + n, pl);
        std::copy (r, r + n, pr);
        add (l, bus (1, 0)); add (r, bus (1, 1));
        add (pl, bus (2, 0)); add (pr, bus (2, 1));

        const bool on2 = run (1, l, r);
        const bool on3 = run (2, pl, pr);

        if (on2 && on3)
        {
            std::copy (l, l + n, outL);  std::copy (r, r + n, outR);
            add (outL, pl); add (outR, pr);
        }
        else if (on2)
        {
            std::copy (l, l + n, outL);  std::copy (r, r + n, outR);
            add (outL, bus (2, 0)); add (outR, bus (2, 1));
        }
        else if (on3)
        {
            std::copy (pl, pl + n, outL);  std::copy (pr, pr + n, outR);
            add (outL, bus (1, 0)); add (outR, bus (1, 1));
        }
        else
        {
            std::copy (l, l + n, outL);  std::copy (r, r + n, outR);   // F1 out + F2 sources
            add (outL, bus (2, 0)); add (outR, bus (2, 1));
        }
    }

    add (outL, bus (3, 0));
    add (outR, bus (3, 1));
}

void SynthVoice::publishDisplay() noexcept
{
    if (ctx == nullptr)
        return;

    // Every voice: its own poly LFO phases (one dot per voice in the LFO display)
    if (voiceIndex < ModContext::maxUiVoices)
    {
        const bool active = isVoiceActive();
        ctx->uiVoiceSerial[(size_t) voiceIndex].store (serial, std::memory_order_relaxed);
        for (size_t l = 0; l < (size_t) numLfos; ++l)
        {
            float p = -1.0f;
            if (active && ! settings.lfos[l].mono)
            {
                const double ph = lfos[l].getPhase() + settings.lfos[l].phase;
                p = (float) (ph - std::floor (ph));
            }
            ctx->uiVoiceLfoPhase[l][(size_t) voiceIndex].store (p, std::memory_order_relaxed);
        }

        // ... and its envelope positions (one dot per voice in the envelope display)
        for (size_t e = 0; e < (size_t) numEnvs; ++e)
        {
            const auto& env = envs[e];
            float pos = -1.0f;
            if (active && ! tailing && env.isActive())
            {
                switch (env.getStage())
                {
                    case Envelope::Attack:  pos = env.getStageProgress(); break;
                    case Envelope::Decay:   pos = 1.0f + env.getStageProgress(); break;
                    case Envelope::Sustain: pos = 2.0f; break;
                    case Envelope::Release: pos = 3.0f + env.getStageProgress(); break;
                    case Envelope::Idle:
                    default: break;
                }
            }
            ctx->uiVoiceEnvPos[e][(size_t) voiceIndex].store (pos, std::memory_order_relaxed);
        }
    }

    if (serial != ctx->noteSerial)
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
        sourceBus.clear (0, chunk);

        auto* l = scratch.getWritePointer (0);
        auto* r = scratch.getWritePointer (1);

        for (int off = 0; off < chunk; off += modBlock)
        {
            const int n = juce::jmin (modBlock, chunk - off);

            // All four envelopes advance together, with the timing the last sub-block modulated to
            for (size_t e = 0; e < (size_t) numEnvs; ++e)
                for (int i = off; i < off + n; ++i)
                    envBuf[e][(size_t) i] = envs[e].getNextSample();

            // Envelope sources use the value at the end of the sub-block; the filter
            // interpolates its cutoff from the previous sub-block's value, so it lags 32 samples, smoothly
            const auto& cur = computeModulation (off + n - 1, startSample + off, n);

            // Envelope volume scales what the envelope drives (sources above read the bare shape)
            for (size_t e = 0; e < (size_t) numEnvs; ++e)
            {
                juce::FloatVectorOperations::multiply (envBuf[e].data() + off, cur.envs[e].volume, n);
                envs[e].setParameters (cur.envs[e]);
            }

            if (firstModBlock)
            {
                prevExtras = extras;
                currentGain = velocityGain * extras.voiceLevel;
                firstModBlock = false;
            }

            auto envFor = [&] (int index) -> const float* { return envBuf[(size_t) juce::jlimit (0, numEnvs - 1, index)].data() + off; };

            auto busL = [&] (int out) { return sourceBus.getWritePointer (2 * juce::jlimit (0, (int) NumSourceOutputs - 1, out)) + off; };
            auto busR = [&] (int out) { return sourceBus.getWritePointer (2 * juce::jlimit (0, (int) NumSourceOutputs - 1, out) + 1) + off; };

            advanceGlide (n);

            if (! linkOversampled && linkUsed (cur))
            {
                linkOversampled = true;
                resetLink();
            }

            std::array<double, numOscs> oscHz {};
            for (size_t i = 0; i < (size_t) numOscs; ++i)
            {
                const auto& o = cur.osc[i];
                const double semis = pitchNote - 69.0 + o.pitchSemis + extras.pitchSemis[i] + extras.globalPitch
                                   + bendSemis + o.drift * driftUnit;
                const double hz = 440.0 * std::pow (2.0, semis / 12.0);
                oscHz[i] = hz;

                if (i == 0)
                    oscs[0].render (o, cur.subs, hz, busL (o.output), busR (o.output), n, envFor (o.ampEnv),
                                    { envFor (cur.subs[0].ampEnv), envFor (cur.subs[1].ampEnv) },
                                    { busL (cur.subs[0].output), busL (cur.subs[1].output) },
                                    { busR (cur.subs[0].output), busR (cur.subs[1].output) });
                else if (! linkOversampled)
                    oscs[i].render (o, noSubs, hz, busL (o.output), busR (o.output), n, envFor (o.ampEnv));
            }

            if (linkOversampled)
            {
                // Osc 3 (master) then Osc 2 (slave) at linkOversample x, decimated, then their amp envelopes
                const int n2 = n * linkOversample;
                for (auto& ch : linkScratch)
                    std::fill_n (ch.data(), n2, 0.0f);

                oscs[2].renderLinked (cur.osc[2], oscHz[2], linkOversample, linkScratch[2].data(), linkScratch[3].data(), n2,
                                      &linkBuffer, nullptr, false, 0.0f);
                oscs[1].renderLinked (cur.osc[1], oscHz[1], linkOversample, linkScratch[0].data(), linkScratch[1].data(), n2,
                                      nullptr, &linkBuffer, cur.link.sync, cur.link.xmod);

                for (size_t k = 0; k < 2; ++k)
                {
                    const auto& o = cur.osc[1 + k];
                    const float* env = envFor (o.ampEnv);
                    float* dl = busL (o.output);
                    float* dr = busR (o.output);
                    // Decimate in place, one octave per stage (8x -> 4x -> 2x -> 1x)
                    for (size_t c = 0; c < 2; ++c)
                    {
                        auto& chain = linkDecimators[2 * k + c];
                        float* buf = linkScratch[2 * k + c].data();
                        int len = n2;
                        for (auto& stage : chain)
                        {
                            len /= 2;
                            for (int j = 0; j < len; ++j)
                                buf[j] = (float) stage.down (buf[2 * j], buf[2 * j + 1]);
                        }
                    }

                    const float* sl = linkScratch[2 * k].data();
                    const float* sr = linkScratch[2 * k + 1].data();
                    for (int j = 0; j < n; ++j)
                    {
                        dl[j] += env[j] * sl[j];
                        dr[j] += env[j] * sr[j];
                    }
                }
            }

            if (cur.noise.on)
            {
                // Noise rate follows the played note (bend + voice pitch), scaled by its key track amount
                const double semis = pitchNote - NoiseGen::refNote + extras.globalPitch + bendSemis;
                noise.render (cur.noise, semis, busL (cur.noise.output), busR (cur.noise.output), n, envFor (cur.noise.ampEnv));
            }

            // Filters on the routed sources (stereo: unison spread / pans are already applied)
            renderFilters (cur, l + off, r + off, off, n);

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
