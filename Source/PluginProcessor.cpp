#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"
#include "dsp/SynthVoice.h"
#include "dsp/AnalogBank.h"

using namespace aptum;

AptumAudioProcessor::AptumAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AptumState", createParameterLayout())
{
    apvts.state.addListener (this);
    refreshCurveCache();
    auto get = [this] (const char* id)
    {
        auto* p = apvts.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    };

    using namespace ParamIDs;
    const char* waveKeys[] = { "saw", "pulse", "sine", "tri" };   // order of aptum::Wave

    for (int o = 0; o < numOscs; ++o)
    {
        auto& r = raw.oscs[(size_t) o];
        auto osc = [&] (const juce::String& key) { return get (oscID (o, key).toRawUTF8()); };

        for (size_t w = 0; w < (size_t) NumWaves; ++w)
        {
            r.waveOn[w]    = osc (juce::String (waveKeys[w]) + "_on");
            r.waveLevel[w] = osc (juce::String (waveKeys[w]) + "_level");
            r.wavePhase[w] = osc (juce::String (waveKeys[w]) + "_phase");
        }

        r.pulseWidth = osc ("pulse_width");
        r.unison = osc ("unison");
        r.detune = osc ("detune");
        r.spread = osc ("spread");
        r.pan    = osc ("pan");
        r.octave = osc ("octave");
        r.semi   = osc ("semi");
        r.fine   = osc ("fine");
        r.level  = osc ("level");
        r.model  = osc ("model");
        r.drift  = osc ("drift");
        r.env    = osc ("env");
        r.out    = osc ("out");
    }

    raw.oscSync = get (ParamIDs::oscSync);
    raw.oscXMod = get (ParamIDs::oscXMod);

    for (size_t i = 0; i < (size_t) numSubs; ++i)
        raw.subs[i] = { get (sub[i].on), get (sub[i].wave), get (sub[i].level), get (sub[i].phase),
                        get (sub[i].width), get (sub[i].model), get (sub[i].env), get (sub[i].pan), get (sub[i].octave), get (sub[i].out) };

    for (size_t i = 0; i < (size_t) numNoises; ++i)
        raw.noises[i] = { get (noise[i].on), get (noise[i].type), get (noise[i].level),
                          get (noise[i].tone), get (noise[i].pan), get (noise[i].env), get (noise[i].key),
                          get (noise[i].rate), get (noise[i].out) };

    for (int e = 0; e < numEnvs; ++e)
    {
        auto ep = [&] (const char* key) { return get (envID (e, key).toRawUTF8()); };
        raw.envs[(size_t) e] = { ep ("attack"), ep ("decay"), ep ("sustain"), ep ("release"),
                                 ep ("attack_curve"), ep ("decay_curve"), ep ("release_curve"), ep ("volume") };
    }

    for (int f = 0; f < numFilters; ++f)
    {
        auto fp = [&] (const char* key) { return get (filterID (f, key).toRawUTF8()); };
        raw.filters[(size_t) f] = { fp ("on"), fp ("type"), fp ("cutoff"), fp ("res"), fp ("drive"),
                                    fp ("key"), fp ("volume"), fp ("pan"), fp ("poles") };
    }
    raw.filterRouting = get (ParamIDs::filterRouting);

    for (int l = 0; l < numLfos; ++l)
    {
        auto lp = [&] (const char* key) { return get (lfoID (l, key).toRawUTF8()); };
        raw.lfos[(size_t) l] = { lp ("shape"), lp ("rate"), lp ("sync"), lp ("division"), lp ("trigger"),
                                 lp ("mono"), lp ("phase"), lp ("delay"), lp ("fade"), lp ("smooth"), lp ("volume") };
    }
    for (int m = 0; m < numModSlots; ++m)
    {
        auto mp = [&] (const char* key) { return get (modID (m, key).toRawUTF8()); };
        raw.mods[(size_t) m] = { mp ("src"), mp ("dst"), mp ("amt"), mp ("bipolar"), mp ("on") };
    }

    // Destination ranges: real destinations use their knob's range, virtual ones a linear range
    const auto& dests = modDestinations();
    modContext = std::make_unique<ModContext> (dests.size());
    destParams.assign (dests.size(), nullptr);
    for (size_t d = 0; d < dests.size(); ++d)
    {
        if (dests[d].isVirtual())
        {
            modContext->ranges[d] = juce::NormalisableRange<float> (dests[d].virtualMin, dests[d].virtualMax);
        }
        else
        {
            destParams[d] = apvts.getParameter (dests[d].paramID);
            jassert (destParams[d] != nullptr);
            modContext->ranges[d] = destParams[d]->getNormalisableRange();
        }
    }
    raw.voiceMode = get (ParamIDs::voiceMode);
    raw.glideTime = get (ParamIDs::glideTime);
    raw.glideAlways = get (ParamIDs::glideAlways);
    raw.bendUp = get (ParamIDs::bendUp);
    for (int m = 0; m < numMacros; ++m)
        raw.macros[(size_t) m] = get (macroID (m).toRawUTF8());
    raw.bendDown = get (ParamIDs::bendDown);
    raw.masterGain = get (ParamIDs::masterGain);   // qualified: member `masterGain` would shadow it
    raw.arp = { get (ParamIDs::arpOn), get (ParamIDs::arpMode), get (ParamIDs::arpOctaves), get (ParamIDs::arpRate),
                get (ParamIDs::arpGate), get (ParamIDs::arpSwing), get (ParamIDs::arpRepeats), get (ParamIDs::arpLatch),
                get (ParamIDs::arpVelocity), get (ParamIDs::arpSteps) };
    for (int i = 0; i < arpMaxSteps; ++i)
    {
        raw.arp.step[(size_t) i] = get (ParamIDs::arpStepID (i).toRawUTF8());
        raw.arp.accent[(size_t) i] = get (ParamIDs::arpAccentID (i).toRawUTF8());
    }
    for (int s = 0; s < numFxSlots; ++s)
    {
        auto fp = [&] (const juce::String& key) { return get (fxID (s, key).toRawUTF8()); };
        auto& r = raw.fx[(size_t) s];
        r.type = fp ("type"); r.on = fp ("on"); r.mode = fp ("mode"); r.mix = fp ("mix");
        for (int k = 0; k < numFxParams; ++k)
            r.p[(size_t) k] = fp ("p" + juce::String (k + 1));
    }

    // Build tables up front (never on the audio thread). Rebuilt for the real rate in prepareToPlay.
    bank = AnalogBank::forSampleRate (48000.0);

    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new SynthVoice (settings, i));

    synth.addSound (new SynthSound());
    synth.setNoteStealingEnabled (true);
}

bool AptumAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void AptumAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    updateSettings();

    auto newBank = AnalogBank::forSampleRate (sampleRate);
    {
        const juce::SpinLock::ScopedLockType lock (bankLock);
        bank = newBank;
    }

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<SynthVoice*> (synth.getVoice (i)))
            v->prepare (sampleRate, samplesPerBlock, newBank.get(), modContext.get());

    currentSampleRate = sampleRate;
    for (size_t l = 0; l < (size_t) numLfos; ++l)
    {
        monoLfos[l].prepare (sampleRate, 0x51ed27u + (uint32_t) l * 7919u);
        monoLfoBuf[l].assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
        settings.block.monoLfo[l] = monoLfoBuf[l].data();
    }
    freeClock.fill (0.0);
    held.fill (false);
    numHeld = 0;
    noteOnSamples.reserve (256);
    noteOnFromSilence.reserve (256);

    arp.prepare (sampleRate);
    fxRack.prepare (sampleRate);
    masterGain.reset (sampleRate, 0.03);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (raw.masterGain->load()));
    keyboardState.reset();
}

void AptumAudioProcessor::updateSettings()
{
    auto envIndex = [] (const std::atomic<float>* p) { return juce::jlimit (0, numEnvs - 1, juce::roundToInt (p->load())); };
    auto outIndex = [] (const std::atomic<float>* p) { return juce::jlimit (0, (int) NumSourceOutputs - 1, juce::roundToInt (p->load())); };

    for (size_t n = 0; n < (size_t) numOscs; ++n)
    {
        const auto& r = raw.oscs[n];
        auto& o = settings.osc[n];

        for (size_t w = 0; w < (size_t) NumWaves; ++w)
        {
            o.waveOn[w]    = r.waveOn[w]->load() > 0.5f;
            o.waveLevel[w] = r.waveLevel[w]->load();
            o.wavePhase[w] = r.wavePhase[w]->load();
        }

        o.pulseWidth  = r.pulseWidth->load();
        o.unison      = juce::roundToInt (r.unison->load());
        o.detuneCents = r.detune->load();
        o.spread      = r.spread->load();
        o.pan         = r.pan->load();
        o.pitchSemis  = 12.0f * std::round (r.octave->load()) + std::round (r.semi->load()) + r.fine->load() / 100.0f;
        o.level       = r.level->load();
        o.model       = juce::jlimit (0, NumModels - 1, juce::roundToInt (r.model->load()));
        o.drift       = r.drift->load();
        o.ampEnv      = envIndex (r.env);
        o.output      = outIndex (r.out);
    }

    settings.link.sync = raw.oscSync->load() > 0.5f;
    settings.link.xmod = raw.oscXMod->load();

    for (size_t i = 0; i < (size_t) numSubs; ++i)
    {
        const auto& r = raw.subs[i];
        auto& s = settings.subs[i];
        s.on    = r.on->load() > 0.5f;
        s.wave  = juce::jlimit (0, NumSubWaves - 1, juce::roundToInt (r.wave->load()));
        s.level = r.level->load();
        s.phase = r.phase->load();
        s.width = r.width->load();
        s.model = juce::jlimit (0, NumModels - 1, juce::roundToInt (r.model->load()));
        s.ampEnv = envIndex (r.env);
        s.output = outIndex (r.out);
        s.pan    = r.pan->load();
        s.octave = juce::jlimit (-3, 3, -juce::roundToInt (r.octave->load()));
    }

    for (size_t i = 0; i < (size_t) numNoises; ++i)
    {
        const auto& r = raw.noises[i];
        auto& n = settings.noises[i];
        n.on     = r.on->load() > 0.5f;
        n.type   = juce::jlimit (0, NumNoiseTypes - 1, juce::roundToInt (r.type->load()));
        n.level  = r.level->load();
        n.tone   = r.tone->load();
        n.pan    = r.pan->load();
        n.keyTrack = r.key->load();
        n.rate     = r.rate->load();
        n.ampEnv = envIndex (r.env);
        n.output = outIndex (r.out);
    }

    settings.voicing.mode         = juce::jlimit (0, NumVoiceModes - 1, juce::roundToInt (raw.voiceMode->load()));
    settings.voicing.glideSeconds = raw.glideTime->load() * 0.001f;
    settings.voicing.glideAlways  = raw.glideAlways->load() > 0.5f;

    for (size_t i = 0; i < (size_t) numEnvs; ++i)
    {
        const auto& r = raw.envs[i];
        auto& e = settings.envs[i];
        e.attack  = r.attack->load()  * 0.001f;
        e.decay   = r.decay->load()   * 0.001f;
        e.sustain = r.sustain->load();
        e.release = r.release->load() * 0.001f;
        e.attackCurve  = r.attackCurve->load();
        e.decayCurve   = r.decayCurve->load();
        e.releaseCurve = r.releaseCurve->load();
        e.volume       = r.volume->load();
    }

    for (size_t f = 0; f < (size_t) numFilters; ++f)
    {
        const auto& r = raw.filters[f];
        auto& s = settings.filters[f];
        s.on       = r.on->load() > 0.5f;
        s.type     = juce::jlimit (0, NumFilterTypes - 1, juce::roundToInt (r.type->load()));
        s.cutoff   = r.cutoff->load();
        s.res      = r.res->load();
        s.drive    = r.drive->load();
        s.keyTrack = r.key->load();
        s.volume   = r.volume->load();
        s.pan      = r.pan->load();
        s.poles    = juce::jlimit (1, 100, juce::roundToInt (r.poles->load()));
    }
    settings.filterRouting = juce::jlimit (0, NumRoutings - 1, juce::roundToInt (raw.filterRouting->load()));

    for (size_t l = 0; l < (size_t) numLfos; ++l)
    {
        const auto& r = raw.lfos[l];
        auto& s = settings.lfos[l];
        s.shape    = juce::jlimit (0, NumLfoShapes - 1, juce::roundToInt (r.shape->load()));
        s.rateHz   = r.rate->load();
        s.sync     = r.sync->load() > 0.5f;
        s.division = juce::jlimit (0, (int) lfoDivisions.size() - 1, juce::roundToInt (r.division->load()));
        s.trigger  = juce::jlimit (0, NumLfoTriggers - 1, juce::roundToInt (r.trigger->load()));
        s.mono     = r.mono->load() > 0.5f;
        s.phase    = r.phase->load();
        s.delay    = r.delay->load() * 0.001f;
        s.fade     = r.fade->load() * 0.001f;
        s.smooth   = r.smooth->load();
        s.volume   = r.volume->load();
        settings.block.rateHz[l] = lfoRateHz (s, hostBpm);
    }

    const int numDests = (int) destParams.size();
    for (size_t m = 0; m < (size_t) numModSlots; ++m)
    {
        const auto& r = raw.mods[m];
        auto& s = settings.mods[m];
        s.source  = juce::jlimit (0, NumModSources - 1, juce::roundToInt (r.src->load()));
        s.dest    = juce::jlimit (0, numDests, juce::roundToInt (r.dst->load())) - 1;
        s.amount  = r.amt->load();
        s.bipolar = r.bipolar->load() > 0.5f;
        s.enabled = r.on->load() > 0.5f;
    }

    // Knob positions of every destination (normalised + plain) for the voices
    for (size_t d = 0; d < destParams.size(); ++d)
    {
        if (destParams[d] != nullptr)
        {
            modContext->baseNorm[d]  = destParams[d]->getValue();
            modContext->basePlain[d] = destParams[d]->convertFrom0to1 (modContext->baseNorm[d]);
        }
        else
        {
            // Virtual ranges are centred on their neutral value (pitch 0 st, voice level x1)
            modContext->baseNorm[d]  = 0.5f;
            modContext->basePlain[d] = modContext->ranges[d].convertFrom0to1 (0.5f);
        }
    }
    settings.block.bpm = hostBpm;
    settings.block.modWheel = modWheel;
    for (size_t m = 0; m < (size_t) numMacros; ++m)
        settings.block.macros[m] = raw.macros[m]->load();
    settings.block.bendUp = raw.bendUp->load();
    settings.block.bendDown = raw.bendDown->load();
    settings.block.pressure = pressure;
}

void AptumAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    // On-screen wheels -> MIDI (the synth only knows MIDI wheel messages)
    if (uiPitchDirty.exchange (false))
        midi.addEvent (juce::MidiMessage::pitchWheel (1, juce::jlimit (0, 16383, juce::roundToInt ((uiPitch.load() + 1.0f) * 8192.0f))), 0);
    if (uiModDirty.exchange (false))
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, juce::jlimit (0, 127, juce::roundToInt (uiMod.load() * 127.0f))), 0);

    // Real controller moves the on-screen wheels too
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isPitchWheel())
            uiPitch.store (juce::jlimit (-1.0f, 1.0f, (float) (m.getPitchWheelValue() - 8192) / 8192.0f));
        else if (m.isController() && m.getControllerNumber() == 1)
            uiMod.store ((float) m.getControllerValue() / 127.0f);
    }

    // Host tempo / position (LFO sync). Without a host clock LFOs free-run at 120 BPM.
    hostPlaying = false;
    if (auto* playHead = getPlayHead())
        if (auto pos = playHead->getPosition())
        {
            hostBpm = pos->getBpm().orFallback (hostBpm);
            hostPlaying = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
            hostPpq = pos->getPpqPosition().orFallback (0.0);
        }

    // Arpeggiator rewrites the notes before anything else sees them (LFO retrigger follows the arp)
    arp.process (midi, numSamples, arpSettings(), hostBpm, hostPlaying, hostPpq);

    scanMidi (midi, numSamples);
    updateSettings();
    renderMonoLfos (numSamples);
    synth.renderNextBlock (buffer, midi, 0, numSamples);

    // Nothing sounding: clear the knobs' live modulation display
    bool anyVoice = false;
    for (int i = 0; i < synth.getNumVoices(); ++i)
    {
        if (synth.getVoice (i)->isVoiceActive())
            anyVoice = true;
        else if (i < ModContext::maxUiVoices)   // voices cut without a tail never render again
        {
            for (auto& lfo : modContext->uiVoiceLfoPhase)
                lfo[(size_t) i].store (-1.0f, std::memory_order_relaxed);
            for (auto& env : modContext->uiVoiceEnvPos)
                env[(size_t) i].store (-1.0f, std::memory_order_relaxed);
        }
    }
    if (! anyVoice)
    {
        for (size_t d = 0; d < destParams.size(); ++d)
            modContext->liveOffset[d].store (0.0f, std::memory_order_relaxed);
        for (size_t l = 0; l < (size_t) numLfos; ++l)
            if (! settings.lfos[l].mono)
                modContext->uiLfoPhase[l].store (-1.0f, std::memory_order_relaxed);
    }

    fxRack.process (buffer, fxSettings(), hostBpm);

    masterGain.setTargetValue (juce::Decibels::decibelsToGain (raw.masterGain->load()));
    masterGain.applyGain (buffer, numSamples);
}

std::vector<CurvePoint> AptumAudioProcessor::getFxCurve (int slot) const
{
    const auto text = apvts.state.getProperty (ParamIDs::fxCurveProp (slot)).toString();
    return text.isEmpty() ? defaultCurve() : curveFromString (text);
}

void AptumAudioProcessor::setFxCurve (int slot, std::vector<CurvePoint> pts)
{
    pts = sanitiseCurve (std::move (pts));
    if (pts.size() == 2 && pts[0].y == 0.0f && pts[1].y == 1.0f)
        apvts.state.removeProperty (ParamIDs::fxCurveProp (slot), nullptr);
    else
        apvts.state.setProperty (ParamIDs::fxCurveProp (slot), curveToString (pts), nullptr);
}

void AptumAudioProcessor::refreshCurveCache()
{
    std::array<CurveCache, numFxSlots> fresh;
    for (int s = 0; s < numFxSlots; ++s)
    {
        const auto pts = getFxCurve (s);
        fresh[(size_t) s].count = (int) pts.size();
        std::copy (pts.begin(), pts.end(), fresh[(size_t) s].pts.begin());
    }
    const juce::SpinLock::ScopedLockType lock (curveLock);
    curveCache = fresh;
}

std::array<FxSlotSettings, numFxSlots> AptumAudioProcessor::fxSettings() const
{
    std::array<FxSlotSettings, numFxSlots> out;
    {
        const juce::SpinLock::ScopedTryLockType tryLock (curveLock);
        if (tryLock.isLocked())
            lastCurves = curveCache;
    }
    for (size_t s = 0; s < (size_t) numFxSlots; ++s)
    {
        out[s].curve = lastCurves[s].pts;
        out[s].curvePoints = lastCurves[s].count;
    }
    for (size_t s = 0; s < (size_t) numFxSlots; ++s)
    {
        const auto& r = raw.fx[s];
        auto& f = out[s];
        f.type = juce::jlimit (0, NumFxTypes - 1, juce::roundToInt (r.type->load()));
        f.on   = r.on->load() > 0.5f;
        f.mode = juce::jlimit (0, juce::jmax (0, fxInfo (f.type).modes.size() - 1), juce::roundToInt (r.mode->load()));
        f.mix  = r.mix->load();
        for (size_t k = 0; k < (size_t) numFxParams; ++k)
            f.p[k] = r.p[k]->load();
    }
    return out;
}

double AptumAudioProcessor::getTailLengthSeconds() const
{
    return FxRack::anyActive (fxSettings()) ? 12.0 : 0.0;
}

ArpSettings AptumAudioProcessor::arpSettings() const
{
    const auto& r = raw.arp;
    ArpSettings s;
    s.on       = r.on->load() > 0.5f;
    s.mode     = juce::jlimit (0, NumArpModes - 1, juce::roundToInt (r.mode->load()));
    s.octaves  = juce::jlimit (1, 4, juce::roundToInt (r.octaves->load()));
    s.rate     = juce::jlimit (0, (int) arpRates.size() - 1, juce::roundToInt (r.rate->load()));
    s.gate     = r.gate->load();
    s.swing    = r.swing->load();
    s.repeats  = juce::jlimit (1, 4, juce::roundToInt (r.repeats->load()));
    s.latch    = r.latch->load() > 0.5f;
    s.velocity = juce::jlimit (0, 127, juce::roundToInt (r.velocity->load()));
    s.steps    = juce::jlimit (1, arpMaxSteps, juce::roundToInt (r.steps->load()));
    s.stepMask = s.accentMask = 0;
    for (int i = 0; i < arpMaxSteps; ++i)
    {
        if (r.step[(size_t) i]->load() > 0.5f)   s.stepMask   |= 1u << i;
        if (r.accent[(size_t) i]->load() > 0.5f) s.accentMask |= 1u << i;
    }
    return s;
}

void AptumAudioProcessor::scanMidi (const juce::MidiBuffer& midi, int)
{
    noteOnSamples.clear();
    noteOnFromSilence.clear();

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            if (noteOnSamples.size() < noteOnSamples.capacity())
            {
                noteOnSamples.push_back (meta.samplePosition);
                noteOnFromSilence.push_back (numHeld == 0);
            }
            if (! held[(size_t) m.getNoteNumber()]) { held[(size_t) m.getNoteNumber()] = true; ++numHeld; }
        }
        else if (m.isNoteOff())
        {
            if (held[(size_t) m.getNoteNumber()]) { held[(size_t) m.getNoteNumber()] = false; --numHeld; }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            held.fill (false);
            numHeld = 0;
        }
        else if (m.isController() && m.getControllerNumber() == 1)
        {
            modWheel = (float) m.getControllerValue() / 127.0f;
        }
        else if (m.isChannelPressure())
        {
            pressure = (float) m.getChannelPressureValue() / 127.0f;
        }
    }
}

void AptumAudioProcessor::renderMonoLfos (int numSamples)
{
    const double beatsPerSample = hostBpm / 60.0 / currentSampleRate;

    for (size_t l = 0; l < (size_t) numLfos; ++l)
    {
        const auto& s = settings.lfos[l];
        const double rate = settings.block.rateHz[l];
        const double beats = lfoBeatsPerCycle (s.division);
        const bool hostLocked = s.sync && s.trigger == LfoFree && hostPlaying;

        // Global free-running clock: poly voices in Free mode pick their phase up from it
        if (hostLocked)
            freeClock[l] = hostPpq / beats - std::floor (hostPpq / beats);
        settings.block.freePhase[l] = freeClock[l];
        freeClock[l] += rate * numSamples / currentSampleRate;
        freeClock[l] -= std::floor (freeClock[l]);

        if (! s.mono)
            continue;

        auto& buf = monoLfoBuf[l];
        if ((int) buf.size() < numSamples)   // host exceeded the announced block size
        {
            buf.resize ((size_t) numSamples);
            settings.block.monoLfo[l] = buf.data();
        }

        auto& lfo = monoLfos[l];
        size_t nextEvent = 0;
        for (int i = 0; i < numSamples; ++i)
        {
            while (nextEvent < noteOnSamples.size() && noteOnSamples[nextEvent] <= i)
            {
                if (s.trigger == LfoFree)
                {
                    if (noteOnFromSilence[nextEvent])
                        lfo.restartDelay();
                }
                else
                {
                    lfo.trigger (0.0);
                }
                ++nextEvent;
            }

            if (hostLocked)
            {
                const double ppq = (hostPpq + i * beatsPerSample) / beats;
                lfo.setPhase (ppq - std::floor (ppq));
            }
            buf[(size_t) i] = lfo.process (s, rate, 1) * s.volume;
        }

        double p = lfo.getPhase() + s.phase;
        p -= std::floor (p);
        modContext->uiLfoPhase[l].store ((float) p, std::memory_order_relaxed);
        modContext->uiLfoValue[l].store (lfo.getLastValue() * s.volume, std::memory_order_relaxed);
    }
}

juce::AudioProcessorEditor* AptumAudioProcessor::createEditor()
{
    return new AptumAudioProcessorEditor (*this);
}

void AptumAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
    {
        if (const int w = getEditorWidth(); w > 0)
            xml->setAttribute ("editorWidth", w);
        xml->setAttribute ("showKeyboard", isKeyboardShown());
        copyXmlToBinary (*xml, destData);
    }
}

void AptumAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            if (const int w = xml->getIntAttribute ("editorWidth", 0); w > 0)
                setEditorWidth (w);
            setKeyboardShown (xml->getBoolAttribute ("showKeyboard", false));
            xml->removeAttribute ("editorWidth");
            xml->removeAttribute ("showKeyboard");
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AptumAudioProcessor();
}
