// Offline sanity checks: wavetable shape/scale, aliasing guard, render output, editor snapshot.
// Build with -DAPTUM_BUILD_TESTS=ON, run: build/AptumTests_artefacts/Release/AptumTests [snapshot.png]

#include "dsp/Envelope.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "Parameters.h"
#include "dsp/WavetableBank.h"
#include "dsp/Osc1.h"
#include "dsp/AnalogBank.h"
#include "dsp/Filter.h"
#include "dsp/Lfo.h"
#include "dsp/Noise.h"
#include "dsp/ModMatrix.h"
#include "PluginEditor.h"

using namespace aptum;

static int failures = 0;

static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok   " : "  FAIL ") << what << std::endl;
    if (! ok) ++failures;
}

static void setParam (AptumAudioProcessor& p, const char* id, float plainValue)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
}

static float renderPeak (AptumAudioProcessor& p, int note, int blocks, bool& finite)
{
    juce::AudioBuffer<float> buffer (2, 512);
    float peak = 0.0f;
    finite = true;

    // Let any previous release tail finish
    for (int b = 0; b < 200; ++b)
    {
        juce::MidiBuffer none;
        p.processBlock (buffer, none);
    }

    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
        if (b == blocks - 20) midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
        p.processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const float v = buffer.getSample (ch, i);
                finite = finite && std::isfinite (v);
                peak = juce::jmax (peak, std::abs (v));
            }
    }
    return peak;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto& bank = WavetableBank::instance();
    using Shape = WavetableBank::Shape;

    std::cout << "Envelope curves" << std::endl;
    {
        // 100 ms attack / decay / release at 1 kHz = 100 samples per stage
        auto run = [] (float curve, int attackSamples)
        {
            Envelope env;
            env.setSampleRate (1000.0);
            EnvSettings s;
            s.attack = s.decay = s.release = 0.1f;
            s.sustain = 0.5f;
            s.attackCurve = s.decayCurve = s.releaseCurve = curve;
            env.setParameters (s);
            env.noteOn();
            float v = 0.0f;
            for (int i = 0; i < attackSamples; ++i) v = env.getNextSample();
            return v;
        };
        check (std::abs (run (0.0f, 50) - 0.5f) < 0.02f, "straight attack is linear (half way = 0.5)");
        check (run (0.6f, 50) > 0.7f && run (-0.6f, 50) < 0.3f, "positive curve rises fast, negative slow");
        check (std::abs (run (1.0f, 100) - 1.0f) < 1e-3f && std::abs (run (-1.0f, 100) - 1.0f) < 1e-3f, "curved attacks still reach 1");

        Envelope env;
        env.setSampleRate (1000.0);
        EnvSettings s;
        s.attack = s.decay = s.release = 0.1f;
        s.sustain = 0.5f;
        s.releaseCurve = 0.8f;
        env.setParameters (s);
        env.noteOn();
        for (int i = 0; i < 30; ++i) env.getNextSample();
        const float atRelease = env.getLevel();
        env.noteOff();
        float first = env.getNextSample();
        int n = 1;
        while (env.isActive() && n < 1000) { env.getNextSample(); ++n; }
        check (first <= atRelease && first > atRelease * 0.8f && ! env.isActive() && n <= 101,
               "release starts from the current level and ends on time (" + juce::String (n) + " samples)");
    }

    std::cout << "Wavetables" << std::endl;
    {
        const float* sine = bank.get (Shape::Sine, 0);
        check (std::abs (sine[WavetableBank::size / 4] - 1.0f) < 1e-4f, "sine is +1 at quarter cycle");

        const float* tri = bank.get (Shape::Tri, 0);
        check (std::abs (tri[WavetableBank::size / 4] - 1.0f) < 0.01f, "tri peaks at +1");

        const float* saw = bank.get (Shape::Saw, 0);
        const float mid = saw[WavetableBank::size / 2];
        const float q   = saw[WavetableBank::size / 4];
        check (std::abs (mid) < 0.01f && std::abs (q + 0.5f) < 0.01f, "saw is a rising ramp (-0.5 at 1/4, 0 at 1/2)");

        float peak = 0.0f;
        for (int i = 0; i < WavetableBank::size; ++i) peak = juce::jmax (peak, std::abs (saw[i]));
        check (peak < 1.2f, "saw Gibbs overshoot bounded (" + juce::String (peak, 3) + ")");

        // Highest harmonic of the selected table must stay below Nyquist
        bool aliasFree = true;
        for (double hz : { 20.0, 110.0, 440.0, 1000.0, 3520.0, 8000.0, 15000.0 })
            for (double sr : { 44100.0, 48000.0, 96000.0 })
            {
                const double inc = hz / sr;
                const int level = WavetableBank::levelFor (inc);
                const double topHz = (double) (WavetableBank::maxHarmonics >> level) * hz;
                if (topHz > sr * 0.5 && level < WavetableBank::numLevels - 1)
                    aliasFree = false;
            }
        check (aliasFree, "mip level selection keeps harmonics below Nyquist");
    }

    std::cout << "Phase offset" << std::endl;
    {
        Osc1Settings s;
        s.waveOn = { false, false, true, false };   // sine only
        s.waveLevel = { 1.0f, 1.0f, 1.0f, 1.0f };
        s.level = 1.0f;
        s.unison = 1;
        s.spread = 0.0f;

        auto firstSample = [&] (float offset)
        {
            s.wavePhase[WaveSine] = offset;
            Osc1 osc;
            osc.prepare (48000.0, AnalogBank::forSampleRate (48000.0).get());
            std::array<SubSettings, numSubs> noSubs {};
            osc.noteOn (s, noSubs);
            float l[4] = {}, r[4] = {};
            osc.render (s, noSubs, 100.0, l, r, 4);
            return l[0] / std::cos (juce::MathConstants<float>::pi * 0.25f);   // undo centre pan gain
        };

        check (std::abs (firstSample (0.0f)) < 1e-3f,          "sine offset 0 starts at 0");
        check (std::abs (firstSample (0.25f) - 1.0f) < 1e-3f,  "sine offset 0.25 starts at +1");
        check (std::abs (firstSample (0.75f) + 1.0f) < 1e-3f,  "sine offset 0.75 starts at -1");
        check (std::abs (firstSample (1.0f)) < 1e-3f,          "sine offset 1 wraps to 0");
    }

    std::cout << "Pan" << std::endl;
    {
        Osc1Settings s;
        s.waveOn = { false, false, true, false };
        s.waveLevel = { 1.0f, 1.0f, 1.0f, 1.0f };
        s.level = 1.0f;
        s.wavePhase[WaveSine] = 0.25f;   // starts at +1

        auto firstLR = [&] (const Osc1Settings& o, const std::array<SubSettings, numSubs>& subs)
        {
            Osc1 osc;
            osc.prepare (48000.0, AnalogBank::forSampleRate (48000.0).get());
            osc.noteOn (o, subs);
            float l[4] = {}, r[4] = {};
            osc.render (o, subs, 100.0, l, r, 4);
            return std::pair<float, float> { l[0], r[0] };
        };

        std::array<SubSettings, numSubs> noSubs {};
        s.unison = 1;
        s.pan = -1.0f;
        auto hardL = firstLR (s, noSubs);
        check (hardL.first > 0.9f && std::abs (hardL.second) < 1e-3f, "osc pan -1 is hard left");
        s.pan = 1.0f;
        auto hardR = firstLR (s, noSubs);
        check (hardR.second > 0.9f && std::abs (hardR.first) < 1e-3f, "osc pan +1 is hard right");

        // Unison stack shifts as a whole: spread 0 -> every voice at the pan position
        s.unison = 5;
        s.spread = 0.0f;
        s.detuneCents = 0.0f;
        s.pan = -1.0f;
        auto stack = firstLR (s, noSubs);
        check (std::abs (stack.second) < 1e-3f, "unison stack follows osc pan");

        std::array<SubSettings, numSubs> subs {};
        subs[0] = { true, SubSine, 1.0f, 0.25f, 0.5f, 0, 0, 1.0f, 1 };
        Osc1Settings off = s;
        off.waveOn = { false, false, false, false };
        auto sub = firstLR (off, subs);
        check (sub.second > 0.9f && std::abs (sub.first) < 1e-3f, "sub pan +1 is hard right");
    }

    std::cout << "Sub sync" << std::endl;
    {
        // inc = 1/64 exactly, so the analytic phase is exact: osc phase = n/64
        constexpr double sr = 48000.0, hz = sr / 64.0;
        constexpr double twoPi = juce::MathConstants<double>::twoPi;
        constexpr float centre = 0.70710678f;

        // Renders `total` samples in odd-sized chunks (exercises state across blocks)
        auto renderChunked = [] (Osc1& osc, const Osc1Settings& o, const std::array<SubSettings, numSubs>& subs, int total)
        {
            std::vector<float> l ((size_t) total, 0.0f), r ((size_t) total, 0.0f);
            for (int pos = 0; pos < total; pos += 37)
            {
                const int n = juce::jmin (37, total - pos);
                osc.render (o, subs, hz, l.data() + pos, r.data() + pos, n);
            }
            return l;
        };

        for (int unisonCount : { 1, 3 })
        {
            Osc1Settings o;
            o.waveOn = { false, false, false, false };
            o.unison = unisonCount;

            for (int k = 0; k < numSubs; ++k)
            {
                std::array<SubSettings, numSubs> subs {};
                subs[(size_t) k] = { true, SubSine, 1.0f, 0.25f, 0.5f, 0, 0, 0.0f, k + 1 };

                Osc1 osc;
                osc.prepare (sr, AnalogBank::forSampleRate (sr).get());
                osc.noteOn (o, subs);
                auto out = renderChunked (osc, o, subs, 64 * 9);   // 9 osc cycles = >2 sub -2 cycles

                const double div = (double) (2 << k);
                float maxErr = 0.0f;
                for (size_t n = 0; n < out.size(); ++n)
                {
                    const double expected = std::sin (twoPi * ((double) n / 64.0 / div + 0.25));
                    maxErr = juce::jmax (maxErr, std::abs (out[n] / centre - (float) expected));
                }
                check (maxErr < 2e-3f, "sub " + juce::String (-(k + 1)) + " oct sine (offset 0.25 of sub cycle) is exact, unison "
                                       + juce::String (unisonCount) + " (err " + juce::String (maxErr, 5) + ")");
            }
        }

        // Every selectable sub octave (0..-3) stays locked to the base clock
        {
            Osc1Settings o;
            o.waveOn = { false, false, false, false };
            for (int oct = 0; oct <= 3; ++oct)
            {
                std::array<SubSettings, numSubs> subs {};
                subs[0] = { true, SubSine, 1.0f, 0.25f, 0.5f, 0, 0, 0.0f, oct };

                Osc1 osc;
                osc.prepare (sr, AnalogBank::forSampleRate (sr).get());
                osc.noteOn (o, subs);
                auto out = renderChunked (osc, o, subs, 64 * 17);

                float maxErr = 0.0f;
                for (size_t n = 0; n < out.size(); ++n)
                {
                    const double expected = std::sin (twoPi * ((double) n / 64.0 / (double) (1 << oct) + 0.25));
                    maxErr = juce::jmax (maxErr, std::abs (out[n] / centre - (float) expected));
                }
                check (maxErr < 2e-3f, "sub octave -" + juce::String (oct) + " is locked to the base clock (err " + juce::String (maxErr, 5) + ")");
            }
        }

        // Sub -1 saw matches the band-limited saw table at the derived sub phase
        {
            Osc1Settings o;
            o.waveOn = { false, false, false, false };
            std::array<SubSettings, numSubs> subs {};
            subs[0] = { true, SubSaw, 1.0f, 0.1f, 0.5f };

            Osc1 osc;
            osc.prepare (sr, AnalogBank::forSampleRate (sr).get());
            osc.noteOn (o, subs);
            auto out = renderChunked (osc, o, subs, 64 * 5);

            const auto idealBank = AnalogBank::forSampleRate (sr);
            float maxErr = 0.0f;
            for (size_t n = 0; n < out.size(); ++n)
            {
                const double p = std::fmod ((double) n / 128.0 + 0.1, 1.0);
                maxErr = juce::jmax (maxErr, std::abs (out[n] / centre - idealBank->read (ModelIdeal, AnalogBank::Shape::Saw, hz / 2.0, p)));
            }
            check (maxErr < 2e-3f, "sub -1 oct saw follows the derived sub phase (err " + juce::String (maxErr, 5) + ")");
        }

        // Osc 1 sine and sub -1 sine with phase 0: after a long note, sub = sin(osc phase/2 + cycle parity)
        {
            Osc1Settings o;
            o.waveOn = { false, false, true, false };
            o.waveLevel = { 0, 0, 1.0f, 0 };
            o.level = 1.0f;
            std::array<SubSettings, numSubs> subs {};

            Osc1 osc;
            osc.prepare (sr, AnalogBank::forSampleRate (sr).get());
            osc.noteOn (o, subs);
            renderChunked (osc, o, subs, 64 * 1001 + 17);   // odd number of cycles + a bit
            check (osc.getBaseCycle() == 1001 % 8 && std::abs (osc.getBasePhase() - 17.0 / 64.0) < 1e-9,
                   "base clock counts osc 1 cycles exactly after a long note");
        }
    }

    std::cout << "Analog models" << std::endl;
    {
        using Shape = AnalogBank::Shape;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        const auto bank = AnalogBank::forSampleRate (44100.0);
        std::cout << "  (bank build " << juce::String (juce::Time::getMillisecondCounterHiRes() - t0, 0) << " ms)" << std::endl;

        // Ideal model keeps the textbook shapes and phase convention
        check (std::abs (bank->read (ModelIdeal, Shape::Saw, 110.0, 0.25) + 0.5f) < 0.01f
               && std::abs (bank->read (ModelIdeal, Shape::Saw, 110.0, 0.5)) < 0.01f, "ideal saw: rising ramp, same phase as before");
        check (std::abs (bank->read (ModelIdeal, Shape::Tri, 110.0, 0.25) - 1.0f) < 0.01f, "ideal tri peaks at +1 at 0.25");
        check (std::abs (bank->read (ModelIdeal, Shape::Sine, 3000.0, 0.25) - 1.0f) < 1e-3f, "ideal sine is pure");

        // All tables finite and bounded
        bool sane = true;
        float worst = 0.0f;
        for (int m = 0; m < NumModels; ++m)
            for (int s = 0; s < (int) Shape::Count; ++s)
                for (int b = 0; b < AnalogBank::numBands; ++b)
                {
                    const float* t = bank->get (m, (Shape) s, b);
                    for (int i = 0; i <= AnalogBank::size; ++i)
                    {
                        sane = sane && std::isfinite (t[i]);
                        worst = juce::jmax (worst, std::abs (t[i]));
                    }
                }
        check (sane && worst < 3.0f, "all model tables finite and bounded (peak " + juce::String (worst, 2) + ")");

        // Band-limiting: no energy above the band's harmonic limit (Nyquist at the band's upper edge)
        {
            juce::dsp::FFT fft (WavetableBank::order);
            std::vector<float> buf ((size_t) AnalogBank::size * 2);
            double worstLeak = 0.0;
            for (int b : { 6, 12, 16, 20 })
            {
                const double topHz = AnalogBank::baseHz * std::pow (2.0, (b + 1) * 0.5);
                const int limit = juce::jmax (1, (int) (0.5 * 44100.0 / topHz));
                const float* t = bank->get (ModelMiniD, Shape::Saw, b);
                std::copy (t, t + AnalogBank::size, buf.begin());
                std::fill (buf.begin() + AnalogBank::size, buf.end(), 0.0f);
                fft.performFrequencyOnlyForwardTransform (buf.data(), true);
                double total = 0.0, above = 0.0;
                for (int n = 1; n < AnalogBank::size / 2; ++n)
                {
                    total += buf[(size_t) n] * buf[(size_t) n];
                    if (n > limit) above += buf[(size_t) n] * buf[(size_t) n];
                }
                worstLeak = juce::jmax (worstLeak, above / juce::jmax (total, 1e-12));
            }
            check (worstLeak < 1e-8, "model tables band-limited below Nyquist (leak " + juce::String (worstLeak, 12) + ")");
        }

        // Frequency-dependent shape: Mini D ramp is more curved (higher mid-cycle) on low notes
        const float lowMid  = bank->read (ModelMiniD, Shape::Saw, 27.5, 0.5);
        const float highMid = bank->read (ModelMiniD, Shape::Saw, 880.0, 0.5);
        check (lowMid > highMid + 0.1f, "Mini D saw curvature depends on pitch (mid " + juce::String (lowMid, 3)
                                        + " @27.5 Hz vs " + juce::String (highMid, 3) + " @880 Hz)");

        // AC coupling droop: Juno pulse plateau sags towards 0 on a low note (and not on Ideal)
        auto pulse = [&] (int model, double hz, double p)
        {
            return bank->read (model, Shape::PulseSaw, hz, p) - bank->read (model, Shape::PulseSaw, hz, std::fmod (p + 0.5, 1.0));
        };
        const float early = pulse (ModelJuno, 32.0, 0.6), late = pulse (ModelJuno, 32.0, 0.95);
        const float idealEarly = pulse (ModelIdeal, 32.0, 0.6), idealLate = pulse (ModelIdeal, 32.0, 0.95);
        check (early > late + 0.05f && std::abs (idealEarly - idealLate) < 0.02f,
               "Juno pulse droops on low notes (" + juce::String (early, 3) + " -> " + juce::String (late, 3) + "), Ideal flat");

        // Frequency-dependent triangle: slew + reset notch soften the upper harmonics more on
        // high notes. Divide out the (already pitch-dependent) buffer/coupling filters so only
        // the drawn shape is measured.
        {
            juce::dsp::FFT fft (WavetableBank::order);
            std::vector<float> buf ((size_t) AnalogBank::size * 2);
            auto harmonic = [&] (int model, int band, int n)
            {
                const float* t = bank->get (model, Shape::Tri, band);
                std::copy (t, t + AnalogBank::size, buf.begin());
                std::fill (buf.begin() + AnalogBank::size, buf.end(), 0.0f);
                fft.performFrequencyOnlyForwardTransform (buf.data(), true);
                return (double) buf[(size_t) n];
            };
            auto filterGain = [] (const ShapeModel& m, double f)
            {
                const std::complex<double> hp = m.couplingHz > 0 ? std::complex<double> (0, f / m.couplingHz) / (1.0 + std::complex<double> (0, f / m.couplingHz)) : 1.0;
                const std::complex<double> lp = m.bufferLpHz > 0 ? 1.0 / (1.0 + std::complex<double> (0, f / m.bufferLpHz)) : 1.0;
                return std::abs (hp * lp);
            };
            auto shapeFactor = [&] (int model, int band, int n)   // model/ideal n-th harmonic ratio, filters removed
            {
                const double hz = AnalogBank::baseHz * std::pow (2.0, band * 0.5);
                const auto& m = shapeModels[(size_t) model];
                const double rel = (harmonic (model, band, n) / harmonic (model, band, 1))
                                 / (harmonic (ModelIdeal, band, n) / harmonic (ModelIdeal, band, 1));
                return rel / (filterGain (m, n * hz) / filterGain (m, hz));
            };
            const int lowBand = AnalogBank::bandFor (110.0).index, highBand = AnalogBank::bandFor (4000.0).index;
            const double low = shapeFactor (ModelMiniD, lowBand, 5), high = shapeFactor (ModelMiniD, highBand, 5);
            check (high < low - 0.03, "Mini D tri rounds more on high notes (5th harmonic x" + juce::String (low, 3)
                                       + " @110 Hz vs x" + juce::String (high, 3) + " @4 kHz)");

            // Curtis: reset notch only bites at the top (peak value drops vs a low note)
            const float peakLow  = bank->read (ModelCurtis, Shape::Tri, 110.0, 0.25)  / bank->read (ModelIdeal, Shape::Tri, 110.0, 0.25);
            const float peakHigh = bank->read (ModelCurtis, Shape::Tri, 5000.0, 0.25) / bank->read (ModelIdeal, Shape::Tri, 5000.0, 0.25);
            check (peakHigh < peakLow - 0.02f, "Curtis tri peak dips on high notes (" + juce::String (peakLow, 3)
                                               + " @110 Hz vs " + juce::String (peakHigh, 3) + " @5 kHz)");
        }

        // Loudness matched to Ideal at the reference pitch
        auto rmsAt = [&] (int model, Shape s)
        {
            double sum = 0.0;
            for (int i = 0; i < 1024; ++i) { const float v = bank->read (model, s, modelRefHz, i / 1024.0); sum += v * v; }
            return std::sqrt (sum / 1024.0);
        };
        bool matched = true;
        for (int m = 1; m < NumModels; ++m)
            matched = matched && std::abs (rmsAt (m, Shape::Saw) / rmsAt (ModelIdeal, Shape::Saw) - 1.0) < 0.05;
        check (matched, "model saws loudness-matched to Ideal at " + juce::String (modelRefHz, 0) + " Hz");
    }

    std::cout << "Render" << std::endl;
    AptumAudioProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    bool finite = false;
    float peak = renderPeak (proc, 60, 200, finite);
    check (finite && peak > 0.05f && peak < 2.0f, "default saw note renders (peak " + juce::String (peak, 3) + ")");

    for (auto id : { ParamIDs::pulseOn, ParamIDs::sineOn, ParamIDs::triOn })
        setParam (proc, id, 1.0f);
    setParam (proc, ParamIDs::unison, 7.0f);
    setParam (proc, ParamIDs::pulseWidth, 0.1f);
    peak = renderPeak (proc, 96, 200, finite);
    check (finite && peak > 0.05f && peak < 4.0f, "all waves + 7 unison, high note (peak " + juce::String (peak, 3) + ")");

    for (auto id : { ParamIDs::sawOn, ParamIDs::pulseOn, ParamIDs::sineOn, ParamIDs::triOn })
        setParam (proc, id, 0.0f);
    peak = renderPeak (proc, 60, 50, finite);
    check (finite && peak < 1e-6f, "all waves off is silent");

    std::cout << "Osc 2/3 + envelopes" << std::endl;
    {
        // Osc 2 alone, amp env = Env 3 (short release). Env 1 gets a 10 s release: if the voice
        // wrongly followed Env 1 the tail would still be audible long after note-off.
        setParam (proc, ParamIDs::envID (0, "release").toRawUTF8(), 10000.0f);
        setParam (proc, ParamIDs::envID (2, "release").toRawUTF8(), 5.0f);
        setParam (proc, ParamIDs::oscID (1, "saw_on").toRawUTF8(), 1.0f);
        setParam (proc, ParamIDs::oscID (1, "env").toRawUTF8(), 2.0f);

        juce::AudioBuffer<float> buffer (2, 512);
        float onPeak = 0.0f, tailPeak = 0.0f;
        for (int b = 0; b < 120; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)  midi.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0);
            if (b == 40) midi.addEvent (juce::MidiMessage::noteOff (1, 57), 0);
            proc.processBlock (buffer, midi);
            const float m = buffer.getMagnitude (0, 512);
            if (b < 40) onPeak = juce::jmax (onPeak, m);
            if (b >= 100) tailPeak = juce::jmax (tailPeak, m);
        }
        check (onPeak > 0.05f, "osc 2 sounds (peak " + juce::String (onPeak, 3) + ")");
        check (tailPeak < 1e-5f, "osc 2 follows its own amp env (tail " + juce::String (tailPeak, 6) + ")");

        // Osc 3 default env is Env 1 and silent by default
        auto* env = proc.apvts.getParameter (ParamIDs::oscID (2, "env"));
        check (juce::roundToInt (env->convertFrom0to1 (env->getValue())) == 0, "default amp env is Env 1");
        check (juce::roundToInt (proc.apvts.getRawParameterValue (ParamIDs::sub[1].env)->load()) == 0, "sub default amp env is Env 1");

        // restore
        setParam (proc, ParamIDs::envID (0, "release").toRawUTF8(), 280.0f);
        setParam (proc, ParamIDs::oscID (1, "saw_on").toRawUTF8(), 0.0f);
        setParam (proc, ParamIDs::oscID (1, "env").toRawUTF8(), 0.0f);
    }

    std::cout << "Filter release tail" << std::endl;
    {
        // Amp env is pre-filter: a low resonant LP still holds energy when the env ends. The voice
        // must let it ring out instead of cutting it (= click on release).
        AptumAudioProcessor p;
        p.prepareToPlay (48000.0, 512);
        setParam (p, ParamIDs::sawOn, 1.0f);
        setParam (p, ParamIDs::filterID (0, "on").toRawUTF8(), 1.0f);
        setParam (p, ParamIDs::filterID (0, "type").toRawUTF8(), (float) FilterLp12);
        setParam (p, ParamIDs::filterID (0, "cutoff").toRawUTF8(), 92.0f);
        setParam (p, ParamIDs::filterID (0, "res").toRawUTF8(), 0.62f);
        setParam (p, ParamIDs::envID (0, "release").toRawUTF8(), 7.0f);

        float worstEnd = 0.0f;
        for (int note = 24; note <= 60; note += 1)
        {
            juce::AudioBuffer<float> buffer (2, 64);
            float last = 0.0f;
            for (int b = 0; b < 2000; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)   midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
                if (b == 300) midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
                p.processBlock (buffer, midi);
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                {
                    const float v = buffer.getSample (0, i);
                    if (v != 0.0f) last = v;   // last sample before the voice stopped
                }
            }
            worstEnd = juce::jmax (worstEnd, std::abs (last));
        }
        check (worstEnd < 1e-3f, "voice ends quietly after a resonant low LP (last sample " + juce::String (worstEnd, 6) + ")");
    }

    std::cout << "Filters" << std::endl;
    {
        constexpr double fs = 48000.0;
        constexpr int irLen = 16384;
        auto gainDb = [&] (const FilterSettings& p, double hz)
        {
            std::vector<float> ir ((size_t) irLen);
            FilterSlot::impulseResponse (p, fs, ir.data(), irLen);
            std::complex<double> acc;
            for (int i = 0; i < irLen; ++i)
                acc += (double) ir[(size_t) i] * std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * hz * i / fs);
            return 20.0 * std::log10 (std::abs (acc) + 1e-12);
        };
        auto make = [] (int type, float cutoff, float res = 0.0f)
        {
            FilterSettings p;
            p.on = true; p.type = type; p.cutoff = cutoff; p.res = res;
            return p;
        };
        const auto names = filterTypeNames();

        // Slopes three octaves away from a 1 kHz cutoff (minus a little for the knee)
        struct Slope { int type; double passHz, stopHz, minAtten; };
        const Slope slopes[] {
            { FilterJunoLp, 100.0, 8000.0, 60.0 }, { FilterJunoHp, 10000.0, 125.0, 15.0 },
            { FilterLp12, 100.0, 8000.0, 32.0 }, { FilterLp18, 100.0, 8000.0, 48.0 }, { FilterLp24, 100.0, 8000.0, 64.0 },
            { FilterHp12, 10000.0, 125.0, 32.0 }, { FilterHp18, 10000.0, 125.0, 48.0 }, { FilterHp24, 10000.0, 125.0, 64.0 },
        };
        for (const auto& sl : slopes)
        {
            const auto p = make (sl.type, 1000.0f);
            const double pass = gainDb (p, sl.passHz), stop = gainDb (p, sl.stopHz);
            check (std::abs (pass) < 1.0 && pass - stop > sl.minAtten,
                   names[sl.type] + ": passband " + juce::String (pass, 2) + " dB, 3 oct into stopband -" + juce::String (pass - stop, 1) + " dB");
        }

        // Band-passes: unity-ish at the centre, both skirts down; steeper orders cut more
        double lastSkirt = 0.0;
        for (int type : { FilterBp12, FilterBp18, FilterBp24 })
        {
            const auto p = make (type, 1000.0f);
            const double centre = gainDb (p, 1000.0);
            const double skirt = juce::jmax (gainDb (p, 125.0), gainDb (p, 8000.0));
            check (centre > -4.0 && centre < 0.5 && skirt < centre - 15.0 && skirt < lastSkirt,
                   names[type] + ": centre " + juce::String (centre, 2) + " dB, skirts " + juce::String (skirt, 1) + " dB");
            lastSkirt = skirt;
        }

        // Resonance raises a peak at the cutoff relative to the passband
        for (int type : { FilterJunoLp, FilterJunoHp, FilterLp12, FilterLp24, FilterHp24 })
        {
            const bool isHp = type == FilterJunoHp || type == FilterHp24;
            const auto p = make (type, 1000.0f, 0.85f);
            const double peak = juce::jmax (gainDb (p, 900.0), gainDb (p, 1000.0), gainDb (p, 1100.0));
            const double pass = gainDb (p, isHp ? 12000.0 : 80.0);
            check (peak - pass > 5.0, names[type] + ": resonance peak +" + juce::String (peak - pass, 1) + " dB over passband");
        }

        // Juno LP self-oscillates from silence at full resonance, and stays bounded
        {
            FilterSlot f;
            f.prepare (fs);
            auto p = make (FilterJunoLp, 800.0f, 1.0f);
            std::vector<float> l (48000, 0.0f), r (48000, 0.0f);
            f.process (p, l.data(), r.data(), 48000, 0.0f, 0.0f, 60);
            float peak = 0.0f;
            for (int i = 24000; i < 48000; ++i) peak = juce::jmax (peak, std::abs (l[(size_t) i]));
            check (std::isfinite (peak) && peak > 0.05f && peak < 2.0f, "Juno LP self-oscillates at full resonance (peak " + juce::String (peak, 3) + ")");
        }

        // Every type survives full resonance + drive + a hard modulation sweep on loud noise
        {
            bool ok = true;
            juce::Random rng (7);
            for (int type = 0; type < NumFilterTypes; ++type)
            {
                FilterSlot f;
                f.prepare (fs);
                auto p = make (type, 200.0f, 1.0f);
                p.drive = 1.0f; p.keyTrack = 1.0f;
                std::vector<float> l (512), r (512);
                for (int block = 0; block < 200 && ok; ++block)
                {
                    for (int i = 0; i < 512; ++i)
                    {
                        l[(size_t) i] = rng.nextFloat() * 4.0f - 2.0f;
                        r[(size_t) i] = rng.nextFloat() * 4.0f - 2.0f;
                    }
                    // +-6 octave sweep, jumping between blocks
                    const float a = 6.0f * std::sin ((float) block * 0.3f), b = 6.0f * std::sin ((float) (block + 1) * 0.3f);
                    f.process (p, l.data(), r.data(), 512, a, b, 96);
                    for (int i = 0; i < 512; ++i)
                        ok = ok && std::isfinite (l[(size_t) i]) && std::abs (l[(size_t) i]) < 100.0f;
                }
            }
            check (ok, "all types stable at full resonance, drive and modulation sweep");
        }

        // Cutoff knob moves glide (no jump in coefficients -> no click on a steady sine)
        {
            FilterSlot f;
            f.prepare (fs);
            auto p = make (FilterLp24, 5000.0f, 0.5f);
            float prev = 0.0f, maxStep = 0.0f;
            std::vector<float> buf (480);
            for (int block = 0; block < 100; ++block)
            {
                if (block == 50) p.cutoff = 150.0f;
                for (int i = 0; i < 480; ++i)
                    buf[(size_t) i] = (float) std::sin (2.0 * juce::MathConstants<double>::pi * 100.0 * (block * 480 + i) / fs);
                f.process (p, buf.data(), nullptr, 480, 0.0f, 0.0f, 60);
                for (int i = 0; i < 480; ++i)
                {
                    if (block > 10) maxStep = juce::jmax (maxStep, std::abs (buf[(size_t) i] - prev));
                    prev = buf[(size_t) i];
                }
            }
            check (maxStep < 0.03f, "cutoff jump 5 kHz -> 150 Hz is smoothed (max step " + juce::String (maxStep, 4) + ")");
        }
    }

    std::cout << "LFOs" << std::endl;
    {
        LfoSettings s;
        s.sync = true;
        auto divisionIndex = [] (const char* name)
        {
            for (size_t i = 0; i < lfoDivisions.size(); ++i)
                if (juce::String (lfoDivisions[i].name) == name) return (int) i;
            return -1;
        };
        s.division = divisionIndex ("1/4");   const double quarter = lfoRateHz (s, 120.0);
        s.division = divisionIndex ("1/4 D"); const double dotted = lfoRateHz (s, 120.0);
        s.division = divisionIndex ("1/4 T"); const double triplet = lfoRateHz (s, 120.0);
        s.division = divisionIndex ("1/1");   const double bar = lfoRateHz (s, 120.0);
        check (std::abs (quarter - 2.0) < 1e-9 && std::abs (dotted - 2.0 / 1.5) < 1e-9 && std::abs (triplet - 3.0) < 1e-9 && std::abs (bar - 0.5) < 1e-9,
               "sync @120 BPM: 1/4 = 2 Hz, 1/4 D = 1.33 Hz, 1/4 T = 3 Hz, 1/1 = 0.5 Hz");
        check (juce::String (lfoDivisions[(size_t) lfoDefaultDivision].name) == "1/4", "default division is 1/4");

        check (std::abs (lfoShapeValue (LfoSine, 0.25, 0, 0) - 1.0f) < 1e-6f && std::abs (lfoShapeValue (LfoTriangle, 0.75, 0, 0) + 1.0f) < 1e-6f
               && lfoShapeValue (LfoSawUp, 0.0, 0, 0) < -0.99f && lfoShapeValue (LfoSawDown, 0.0, 0, 0) > 0.99f
               && lfoShapeValue (LfoSquare, 0.25, 0, 0) > 0.99f && lfoShapeValue (LfoSquare, 0.75, 0, 0) < -0.99f,
               "shapes hit their peaks where expected");

        // Delay + fade: silent during the delay, ramps in, then full
        {
            Lfo lfo;
            lfo.prepare (1000.0, 3);
            LfoSettings d;
            d.shape = LfoSquare; d.delay = 0.1f; d.fade = 0.1f;
            lfo.trigger (0.0);
            float during = 0.0f, mid = 0.0f, after = 0.0f;
            for (int i = 0; i < 400; ++i)
            {
                const float v = std::abs (lfo.process (d, 1.0, 1));
                if (i < 95) during = juce::jmax (during, v);
                if (i == 150) mid = v;
                if (i == 350) after = v;
            }
            check (during == 0.0f && mid > 0.3f && mid < 0.7f && after > 0.99f,
                   "delay then fade-in (mid-fade " + juce::String (mid, 2) + ")");
        }

        // One shot: runs a single cycle, then holds its end value
        {
            Lfo lfo;
            lfo.prepare (1000.0, 3);
            LfoSettings d;
            d.shape = LfoSawUp; d.trigger = LfoOneShot;
            lfo.trigger (0.0);
            float last = 0.0f, maxV = -2.0f;
            for (int i = 0; i < 3000; ++i) { last = lfo.process (d, 1.0, 1); maxV = juce::jmax (maxV, last); }
            check (last > 0.99f && std::abs (last - maxV) < 1e-3f, "one shot holds the end of its cycle (" + juce::String (last, 3) + ")");
        }

        // Sample & hold: a new value every cycle, constant within it
        {
            Lfo lfo;
            lfo.prepare (1000.0, 11);
            LfoSettings d;
            d.shape = LfoSampleHold;
            lfo.trigger (0.0);
            std::vector<float> perCycle;
            bool flat = true;
            for (int c = 0; c < 6; ++c)
            {
                const float first = lfo.process (d, 10.0, 1);
                for (int i = 1; i < 100; ++i)
                    flat = flat && std::abs (lfo.process (d, 10.0, 1) - first) < 1e-6f;
                perCycle.push_back (first);
            }
            bool changes = true;
            for (size_t i = 1; i < perCycle.size(); ++i) changes = changes && std::abs (perCycle[i] - perCycle[i - 1]) > 1e-4f;
            check (flat && changes, "sample & hold steps once per cycle");
        }
    }

    std::cout << "Mod matrix" << std::endl;
    {
        const auto& dests = modDestinations();
        bool allExist = true;
        for (const auto& d : dests)
            if (! d.isVirtual())
                allExist = allExist && proc.apvts.getParameter (d.paramID) != nullptr;
        check (allExist, juce::String ((int) dests.size()) + " destinations, every real one backed by a parameter");
        check (findModDest ("osc1_semi") == findModDest ("osc1_octave") && dests[(size_t) findModDest ("osc1_semi")].field == DestField::OscPitch,
               "octave / semi knobs drop onto Osc Pitch");
        check (findModDest (ParamIDs::masterGain) < 0, "master gain is not a per-voice destination");

        auto mset = [&proc] (int m, const char* key, float v) { setParam (proc, ParamIDs::modID (m, key).toRawUTF8(), v); };
        setParam (proc, ParamIDs::sawOn, 1.0f);
        setParam (proc, ParamIDs::unison, 1.0f);

        // Amplitude per 5 ms window while a note is held: (min, max) over the sustain
        auto windowRange = [&proc] (int note, float velocity)
        {
            juce::AudioBuffer<float> buffer (2, 240);
            juce::MidiBuffer none;
            for (int b = 0; b < 400; ++b) proc.processBlock (buffer, none);   // let tails die
            float lo = 1e9f, hi = 0.0f;
            for (int b = 0; b < 400; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)   midi.addEvent (juce::MidiMessage::noteOn (1, note, velocity), 0);
                if (b == 399) midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
                proc.processBlock (buffer, midi);
                if (b < 40) continue;
                const float rms = buffer.getRMSLevel (0, 0, 240);
                lo = juce::jmin (lo, rms);
                hi = juce::jmax (hi, rms);
            }
            return std::pair<float, float> (lo, hi);
        };

        int voiceLevel = -1;
        for (size_t d = 0; d < dests.size(); ++d)
            if (dests[d].field == DestField::VoiceLevel) voiceLevel = (int) d;

        // LFO 1 (square, 4 Hz) -> Voice Level, bipolar -100 %: chops the note on and off
        setParam (proc, ParamIDs::lfoID (0, "shape").toRawUTF8(), (float) LfoSquare);
        setParam (proc, ParamIDs::lfoID (0, "rate").toRawUTF8(), 4.0f);
        mset (0, "src", (float) SrcLfo1); mset (0, "dst", (float) (voiceLevel + 1)); mset (0, "amt", 0.5f); mset (0, "bipolar", 1.0f);
        const auto chopped = windowRange (57, 1.0f);
        check (chopped.first < chopped.second * 0.05f, "poly LFO -> voice level (bipolar) gates the note (min " + juce::String (chopped.first, 4)
               + ", max " + juce::String (chopped.second, 3) + ")");

        // Same as a mono LFO (computed once in the processor)
        setParam (proc, ParamIDs::lfoID (0, "mono").toRawUTF8(), 1.0f);
        const auto monoChopped = windowRange (57, 1.0f);
        check (monoChopped.first < monoChopped.second * 0.05f, "mono LFO drives the voices too");
        setParam (proc, ParamIDs::lfoID (0, "mono").toRawUTF8(), 0.0f);

        // Unipolar: the square only ever adds level, so the note never drops out
        mset (0, "bipolar", 0.0f);
        const auto unipolar = windowRange (57, 1.0f);
        check (unipolar.first > unipolar.second * 0.3f, "unipolar route only pushes one way (min " + juce::String (unipolar.first, 4)
               + ", max " + juce::String (unipolar.second, 3) + ")");

        // Velocity -> Voice Level -50 % (unipolar): full velocity pulls the level to 0, soft notes keep sounding
        mset (0, "src", (float) SrcVelocity); mset (0, "amt", -0.5f);
        const auto soft = windowRange (57, 0.2f).second, hard = windowRange (57, 1.0f).second;
        mset (0, "src", 0.0f); mset (0, "dst", 0.0f); mset (0, "amt", 0.0f);
        check (hard < 1e-4f && soft > 0.01f, "velocity routes per voice (hard " + juce::String (hard, 5) + ", soft " + juce::String (soft, 4) + ")");

        setParam (proc, ParamIDs::lfoID (0, "shape").toRawUTF8(), (float) LfoSine);
        setParam (proc, ParamIDs::lfoID (0, "rate").toRawUTF8(), 2.0f);
        setParam (proc, ParamIDs::sawOn, 0.0f);
        setParam (proc, ParamIDs::unison, 7.0f);
    }

    std::cout << "Voicing" << std::endl;
    {
        AptumAudioProcessor vp;
        vp.prepareToPlay (48000.0, 512);
        setParam (vp, ParamIDs::sawOn, 0.0f);
        setParam (vp, ParamIDs::sineOn, 1.0f);
        setParam (vp, ParamIDs::unison, 1.0f);

        juce::AudioBuffer<float> buffer (2, 512);
        // Plays events (block -> message) for `blocks` blocks; returns zero-crossing frequency (Hz) and peak of the last 8 blocks
        auto run = [&] (std::vector<std::pair<int, juce::MidiMessage>> events, int blocks)
        {
            int crossings = 0, count = 0;
            float prev = 0.0f, peak = 0.0f;
            for (int b = 0; b < blocks; ++b)
            {
                juce::MidiBuffer midi;
                for (auto& e : events)
                    if (e.first == b) midi.addEvent (e.second, 0);
                vp.processBlock (buffer, midi);
                if (b >= blocks - 8)
                    for (int i = 0; i < 512; ++i)
                    {
                        const float v = buffer.getSample (0, i);
                        if (prev <= 0.0f && v > 0.0f) ++crossings;
                        prev = v;
                        peak = juce::jmax (peak, std::abs (v));
                        ++count;
                    }
            }
            return std::pair<double, float> (crossings * 48000.0 / count, peak);
        };
        auto on  = [] (int n) { return juce::MidiMessage::noteOn (1, n, (juce::uint8) 100); };
        auto off = [] (int n) { return juce::MidiMessage::noteOff (1, n); };
        auto silence = [&]
        {
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            for (int b = 0; b < 400; ++b) { vp.processBlock (buffer, m); m.clear(); }
        };

        setParam (vp, ParamIDs::voiceMode, (float) VoicePoly);
        auto poly = run ({ { 0, on (57) }, { 1, on (69) } }, 40);
        silence();

        setParam (vp, ParamIDs::voiceMode, (float) VoiceMono);
        setParam (vp, ParamIDs::glideTime, 0.0f);
        auto mono = run ({ { 0, on (57) }, { 1, on (69) } }, 40);
        check (std::abs (mono.first - 440.0) < 15.0, "mono: overlapping note takes over the single voice (" + juce::String (mono.first, 1) + " Hz)");
        check (mono.second < poly.second * 0.85f, "mono is one voice, poly sums two (peak " + juce::String (mono.second, 2) + " vs " + juce::String (poly.second, 2) + ")");
        silence();

        auto back = run ({ { 0, on (57) }, { 1, on (69) }, { 2, off (69) } }, 40);
        check (std::abs (back.first - 220.0) < 20.0, "mono: releasing the newest note returns to the held one (" + juce::String (back.first, 1) + " Hz)");
        silence();

        setParam (vp, ParamIDs::glideTime, 1000.0f);
        auto gliding = run ({ { 0, on (57) }, { 1, on (69) } }, 20);
        check (gliding.first > 225.0 && gliding.first < 420.0, "mono glide is still on its way after ~0.2 s (" + juce::String (gliding.first, 1) + " Hz)");
        silence();

        setParam (vp, ParamIDs::glideTime, 1000.0f);
        auto lone = run ({ { 0, on (69) } }, 20);
        check (std::abs (lone.first - 440.0) < 15.0, "no glide on a lone note without 'always'");
        silence();

        setParam (vp, ParamIDs::glideAlways, 1.0f);
        run ({ { 0, on (57) }, { 1, off (57) } }, 4);
        silence();
        auto always = run ({ { 0, on (69) } }, 20);
        check (always.first > 225.0 && always.first < 420.0, "'always' glides from the previous note even without overlap (" + juce::String (always.first, 1) + " Hz)");
        setParam (vp, ParamIDs::glideAlways, 0.0f);
        silence();

        // Legato: overlap must not retrigger the envelope (sustain 0, short decay: the first note has died away)
        setParam (vp, ParamIDs::glideTime, 0.0f);
        setParam (vp, ParamIDs::ampSustain, 0.0f);
        setParam (vp, ParamIDs::ampDecay, 50.0f);
        setParam (vp, ParamIDs::voiceMode, (float) VoiceMono);
        auto retrig = run ({ { 0, on (57) }, { 30, on (69) } }, 34);
        silence();
        setParam (vp, ParamIDs::voiceMode, (float) VoiceLegato);
        auto legato = run ({ { 0, on (57) }, { 30, on (69) } }, 34);
        check (retrig.second > 0.05f && legato.second < 0.01f,
               "legato overlap joins the held note's envelope position, mono retriggers (peak " + juce::String (legato.second, 3) + " vs " + juce::String (retrig.second, 3) + ")");
        silence();
        auto fresh = run ({ { 0, on (57) }, { 30, off (57) }, { 31, on (69) } }, 34);
        check (fresh.second > 0.05f, "legato: a note after all keys were released starts normally (peak " + juce::String (fresh.second, 3) + ")");
        silence();
        setParam (vp, ParamIDs::ampSustain, 1.0f);
        auto poly2 = run ({ { 0, on (57) }, { 10, on (69) } }, 30);
        check (poly2.second > 0.2f, "legato is polyphonic: both held notes sound (peak " + juce::String (poly2.second, 3) + ")");
    }

    std::cout << "Smoothing (" << juce::String (paramSmoothingSeconds * 1000.0, 1) << " ms)" << std::endl;
    {
        // A pure sine (unison off) so any click shows up as a sample-to-sample jump
        setParam (proc, ParamIDs::sineOn, 1.0f);
        setParam (proc, ParamIDs::unison, 1.0f);

        // Holds a note, applies `change` at block 60, returns (max step before, max step after the change)
        auto stepAround = [&proc] (std::function<void()> change)
        {
            juce::AudioBuffer<float> buffer (2, 256);
            juce::MidiBuffer none;
            for (int b = 0; b < 400; ++b) proc.processBlock (buffer, none);
            float before = 0.0f, after = 0.0f, prevL = 0.0f, prevR = 0.0f;
            for (int b = 0; b < 100; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0);
                if (b == 60) change();
                proc.processBlock (buffer, midi);
                for (int i = 0; i < 256; ++i)
                {
                    const float l = buffer.getSample (0, i), r = buffer.getSample (1, i);
                    const float step = juce::jmax (std::abs (l - prevL), std::abs (r - prevR));
                    if (b >= 30 && b < 60) before = juce::jmax (before, step);
                    if (b >= 60) after = juce::jmax (after, step);
                    prevL = l; prevR = r;
                }
            }
            juce::MidiBuffer off;
            off.addEvent (juce::MidiMessage::noteOff (1, 57), 0);
            proc.processBlock (buffer, off);
            return std::pair<float, float> (before, after);
        };

        auto levelJump = stepAround ([&proc] { setParam (proc, ParamIDs::oscLevel, 0.0f); });
        setParam (proc, ParamIDs::oscLevel, 0.8f);
        check (levelJump.second < levelJump.first * 1.5f, "osc level 80 % -> 0 jump is click-free (max step " + juce::String (levelJump.second, 4)
               + " vs signal " + juce::String (levelJump.first, 4) + ")");

        auto panJump = stepAround ([&proc] { setParam (proc, ParamIDs::oscID (0, "pan").toRawUTF8(), -1.0f); });
        setParam (proc, ParamIDs::oscID (0, "pan").toRawUTF8(), 0.0f);
        check (panJump.second < panJump.first * 1.5f, "osc pan C -> L jump is click-free (max step " + juce::String (panJump.second, 4) + ")");

        auto driveJump = stepAround ([&proc] { setParam (proc, ParamIDs::filterID (0, "drive").toRawUTF8(), 1.0f); });
        setParam (proc, ParamIDs::filterID (0, "drive").toRawUTF8(), 0.0f);
        check (driveJump.second < driveJump.first * 3.5f, "filter drive 0 -> 100 % jump is click-free (max step " + juce::String (driveJump.second, 4)
               + ", drive adds up to +10 dB)");

        // Fast modulation still gets through: 25 Hz square LFO -> Osc 1 Level gates the note fully
        // (each half cycle is 20 ms; the old 20 ms smoothing never got there)
        setParam (proc, ParamIDs::oscLevel, 0.5f);
        setParam (proc, ParamIDs::lfoID (0, "shape").toRawUTF8(), (float) LfoSquare);
        setParam (proc, ParamIDs::lfoID (0, "rate").toRawUTF8(), 25.0f);
        auto mset = [&proc] (int m, const char* key, float v) { setParam (proc, ParamIDs::modID (m, key).toRawUTF8(), v); };
        mset (0, "src", (float) SrcLfo1); mset (0, "dst", (float) (findModDest (ParamIDs::oscLevel) + 1));
        mset (0, "amt", 0.5f); mset (0, "bipolar", 1.0f);

        juce::AudioBuffer<float> buffer (2, 96);   // 2 ms windows
        juce::MidiBuffer none;
        for (int b = 0; b < 1000; ++b) proc.processBlock (buffer, none);
        float lo = 1e9f, hi = 0.0f;
        for (int b = 0; b < 600; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0);
            if (b == 599) midi.addEvent (juce::MidiMessage::noteOff (1, 57), 0);
            proc.processBlock (buffer, midi);
            if (b < 100) continue;
            const float rms = buffer.getRMSLevel (0, 0, 96);
            lo = juce::jmin (lo, rms);
            hi = juce::jmax (hi, rms);
        }
        check (lo < hi * 0.01f, "25 Hz square LFO -> osc level still gates fully (min " + juce::String (lo, 5) + ", max " + juce::String (hi, 4) + ")");

        mset (0, "src", 0.0f); mset (0, "dst", 0.0f); mset (0, "amt", 0.0f); mset (0, "bipolar", 0.0f);
        setParam (proc, ParamIDs::lfoID (0, "shape").toRawUTF8(), (float) LfoSine);
        setParam (proc, ParamIDs::lfoID (0, "rate").toRawUTF8(), 2.0f);
        setParam (proc, ParamIDs::oscLevel, 0.8f);
        setParam (proc, ParamIDs::sineOn, 0.0f);
        setParam (proc, ParamIDs::unison, 7.0f);
    }

    std::cout << "Noise" << std::endl;
    {
        constexpr int n = 4800;
        std::vector<float> env ((size_t) n, 1.0f), l ((size_t) n), r ((size_t) n);

        // Returns rms and "high-frequency" rms (first difference) of the left channel
        auto run = [&] (int type, float tone, float pan, double semis = 36.0, float keyTrack = 1.0f)
        {
            NoiseGen g;
            g.prepare (48000.0, 1234u);
            NoiseSettings s;
            s.on = true; s.type = type; s.level = 1.0f; s.tone = tone; s.pan = pan; s.keyTrack = keyTrack;
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            for (int off = 0; off < n; off += 32)
                g.render (s, semis, l.data() + off, r.data() + off, 32, env.data() + off);
            double sum = 0.0, diff = 0.0;
            for (int i = 1; i < n; ++i) { sum += (double) l[(size_t) i] * l[(size_t) i]; const double d = l[(size_t) i] - l[(size_t) i - 1]; diff += d * d; }
            return std::pair<float, float> { (float) std::sqrt (sum / n), (float) std::sqrt (diff / n) };
        };

        bool finite = true;
        for (int t = 0; t < NumNoiseTypes; ++t)
        {
            const auto [rms, hf] = run (t, 0.0f, 0.0f);
            finite = finite && std::isfinite (rms) && rms > 0.1f && rms < 0.8f;
        }
        check (finite, "white / pink / arcade all produce sane levels");

        const auto flat = run (NoiseWhite, 0.0f, 0.0f), dark = run (NoiseWhite, -0.8f, 0.0f), bright = run (NoiseWhite, 0.8f, 0.0f);
        const float ratioFlat = flat.second / flat.first, ratioDark = dark.second / dark.first, ratioBright = bright.second / bright.first;
        check (ratioDark < ratioFlat * 0.5f && ratioBright > ratioFlat, "tone: dark loses highs, bright gains them ("
               + juce::String (ratioDark, 2) + " / " + juce::String (ratioFlat, 2) + " / " + juce::String (ratioBright, 2) + ")");

        run (NoiseWhite, 0.0f, -1.0f);
        float rightPeak = 0.0f;
        for (auto v : r) rightPeak = juce::jmax (rightPeak, std::abs (v));
        check (rightPeak < 1e-4f, "noise pan -1 is hard left");

        // Key tracking: a higher note runs the noise faster -> brighter, for every type; at 0 % the note doesn't matter
        auto brightness = [] (std::pair<float, float> p) { return p.second / p.first; };
        for (int t = 0; t < NumNoiseTypes; ++t)
        {
            const char* names[] = { "white", "pink", "arcade" };
            const float lo = brightness (run (t, 0.0f, 0.0f, -24.0)), hi = brightness (run (t, 0.0f, 0.0f, 12.0));
            const float lo0 = brightness (run (t, 0.0f, 0.0f, -24.0, 0.0f)), hi0 = brightness (run (t, 0.0f, 0.0f, 12.0, 0.0f));
            check (hi > 1.5f * lo && std::abs (hi0 - lo0) < 0.1f * hi0,
                   juce::String (names[t]) + " noise rate tracks the note, key 0 % ignores it (C2 " + juce::String (lo, 2)
                   + " / C5 " + juce::String (hi, 2) + ", at 0 %: " + juce::String (lo0, 2) + " / " + juce::String (hi0, 2) + ")");
        }
        // Rate shifts the rate on top of key tracking: +24 st on a C2 matches a C4 with rate 0 (arcade, key 100 %)
        {
            NoiseGen g; NoiseSettings s; s.type = NoiseArcade; s.level = 1.0f; s.rate = 24.0f;
            g.prepare (48000.0, 1234u);
            std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f);
            for (int off = 0; off < n; off += 32) g.render (s, -24.0, l.data() + off, r.data() + off, 32, env.data() + off);
            std::vector<float> shifted = l;
            run (NoiseArcade, 0.0f, 0.0f, 0.0);
            float maxDiff = 0.0f;
            for (size_t i = 0; i < shifted.size(); ++i) maxDiff = juce::jmax (maxDiff, std::abs (shifted[i] - l[i]));
            check (maxDiff < 1e-4f, "noise rate +24 st on C2 = C4 at rate 0 (arcade)");

            // White on C2: raising the rate brings back the highs
            s.type = NoiseWhite; s.rate = 0.0f; g.prepare (48000.0, 1234u);
            std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f);
            const float base = brightness (run (NoiseWhite, 0.0f, 0.0f, -24.0));
            s.rate = 36.0f;
            std::fill (l.begin(), l.end(), 0.0f);
            for (int off = 0; off < n; off += 32) g.render (s, -24.0, l.data() + off, r.data() + off, 32, env.data() + off);
            double sum = 0.0, diff = 0.0;
            for (int i = 1; i < n; ++i) { sum += (double) l[(size_t) i] * l[(size_t) i]; const double d = l[(size_t) i] - l[(size_t) i - 1]; diff += d * d; }
            const float raised = (float) std::sqrt (diff / sum);
            check (raised > 3.0f * base, "noise rate +36 st brightens low white noise (" + juce::String (base, 2) + " -> " + juce::String (raised, 2) + ")");
        }
        check (std::abs (brightness (run (NoiseWhite, 0.0f, 0.0f, 48.0)) - ratioFlat) < 0.1f * ratioFlat
               && std::abs (brightness (run (NoiseWhite, 0.0f, 0.0f, -24.0, 0.0f)) - ratioFlat) < 0.1f * ratioFlat,
               "white noise is full band from C7 up, and on every note at key 0 %");
    }

    std::cout << "Filters in the voice" << std::endl;
    {
        setParam (proc, ParamIDs::sawOn, 1.0f);   // earlier tests switched every osc 1 wave off
        setParam (proc, ParamIDs::unison, 1.0f);  // ...and left 7 detuned voices on, whose beating skews RMS
        auto fset = [&proc] (int f, const char* key, float v) { setParam (proc, ParamIDs::filterID (f, key).toRawUTF8(), v); };

        auto renderRms = [&proc] (bool& finite)
        {
            juce::AudioBuffer<float> buffer (2, 512);
            juce::MidiBuffer none;
            for (int b = 0; b < 200; ++b) proc.processBlock (buffer, none);   // let tails die

            double sum = 0.0; long count = 0;
            for (int b = 0; b < 60; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)  midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
                if (b == 59) midi.addEvent (juce::MidiMessage::noteOff (1, 48), 0);
                proc.processBlock (buffer, midi);
                if (b < 10) continue;   // skip attack
                for (int i = 0; i < 512; ++i)
                {
                    const float v = buffer.getSample (0, i);
                    finite = finite && std::isfinite (v);
                    sum += (double) v * v; ++count;
                }
            }
            return (float) std::sqrt (sum / (double) count);
        };

        bool finite = true;
        const float open = renderRms (finite);
        fset (0, "cutoff", 150.0f);
        const float closed = renderRms (finite);
        // Env 2 -> F1 cutoff through the matrix opens it back up
        auto mset = [&proc] (int m, const char* key, float v) { setParam (proc, ParamIDs::modID (m, key).toRawUTF8(), v); };
        const int cutoffDest = findModDest (ParamIDs::filterID (0, "cutoff"));
        mset (0, "src", (float) SrcEnv2); mset (0, "dst", (float) (cutoffDest + 1)); mset (0, "amt", 0.6f);
        const float swept = renderRms (finite);
        const float liveCutoff = proc.getModContext().liveOffset[(size_t) cutoffDest].load();
        mset (0, "src", 0.0f); mset (0, "dst", 0.0f); mset (0, "amt", 0.0f);
        fset (0, "cutoff", 20000.0f);
        check (finite && closed < open * 0.5f && swept > closed * 1.5f,
               "F1 cutoff + matrix Env 2 sweep act on the voice (rms open " + juce::String (open, 3) + ", closed " + juce::String (closed, 3)
               + ", env-swept " + juce::String (swept, 3) + ")");
        check (liveCutoff > 0.05f, "newest voice publishes its live modulation (" + juce::String (liveCutoff, 3) + ")");

        // F2 = LP 24 @ 300 Hz, F3 = HP 24 @ 4 kHz: in series they cancel each other, in parallel they add
        fset (1, "on", 1.0f); fset (1, "type", (float) FilterLp24); fset (1, "cutoff", 300.0f);
        fset (2, "on", 1.0f); fset (2, "type", (float) FilterHp24); fset (2, "cutoff", 4000.0f);
        setParam (proc, ParamIDs::filterRouting, (float) RoutingSerial);
        const float serial = renderRms (finite);
        setParam (proc, ParamIDs::filterRouting, (float) RoutingParallel);
        const float parallel = renderRms (finite);
        fset (2, "volume", 0.0f);
        const float f3Muted = renderRms (finite);
        check (finite && serial < parallel * 0.2f && f3Muted < parallel && f3Muted > serial,
               "F2/F3 routing + volume (rms series " + juce::String (serial, 4) + ", parallel " + juce::String (parallel, 3)
               + ", F3 muted " + juce::String (f3Muted, 3) + ")");

        // restore
        fset (2, "volume", 1.0f);
        fset (1, "on", 0.0f); fset (1, "type", (float) FilterLp24); fset (1, "cutoff", 20000.0f);
        fset (2, "on", 0.0f); fset (2, "type", (float) FilterHp12); fset (2, "cutoff", 20.0f);
        setParam (proc, ParamIDs::filterRouting, (float) RoutingSerial);
        setParam (proc, ParamIDs::sawOn, 0.0f);
        setParam (proc, ParamIDs::unison, 7.0f);
    }

    if (argc > 1)
    {
        for (auto id : { ParamIDs::sawOn, ParamIDs::pulseOn }) setParam (proc, id, 1.0f);
        setParam (proc, ParamIDs::pulseWidth, 0.3f);
        setParam (proc, ParamIDs::pulsePhase, 0.25f);
        setParam (proc, ParamIDs::sub[0].on, 1.0f);
        setParam (proc, ParamIDs::sub[0].wave, (float) SubSaw);
        setParam (proc, ParamIDs::sub[1].on, 1.0f);
        setParam (proc, ParamIDs::sub[1].wave, (float) SubSine);
        setParam (proc, ParamIDs::sub[0].level, 0.5f);
        setParam (proc, ParamIDs::oscModel, (float) ModelMiniD);
        setParam (proc, ParamIDs::sub[0].model, (float) ModelJuno);
        setParam (proc, ParamIDs::sub[1].model, (float) ModelSEM);
        setParam (proc, ParamIDs::oscDrift, 0.3f);
        setParam (proc, ParamIDs::sub[1].level, 0.6f);

        bool subFinite = false;
        const float subPeak = renderPeak (proc, 36, 200, subFinite);
        check (subFinite && subPeak > 0.05f && subPeak < 4.0f, "osc 1 + both subs render (peak " + juce::String (subPeak, 3) + ")");
        setParam (proc, ParamIDs::unison, 5.0f);

        // Filters with visible curves
        auto fset = [&proc] (int f, const char* key, float v) { setParam (proc, ParamIDs::filterID (f, key).toRawUTF8(), v); };
        fset (0, "cutoff", 1200.0f); fset (0, "res", 0.7f);
        auto mset = [&proc] (int m, const char* key, float v) { setParam (proc, ParamIDs::modID (m, key).toRawUTF8(), v); };
        mset (0, "src", (float) SrcEnv2); mset (0, "dst", (float) (findModDest (ParamIDs::filterID (0, "cutoff")) + 1)); mset (0, "amt", 0.4f);
        mset (1, "src", (float) SrcLfo1); mset (1, "dst", (float) (findModDest (ParamIDs::filterID (1, "cutoff")) + 1)); mset (1, "amt", -0.25f); mset (1, "bipolar", 1.0f);
        mset (2, "src", (float) SrcVelocity); mset (2, "dst", (float) (findModDest (ParamIDs::filterID (0, "res")) + 1)); mset (2, "amt", 0.3f);
        mset (3, "src", (float) SrcLfo2); mset (3, "dst", (float) (findModDest (ParamIDs::oscID (0, "semi")) + 1)); mset (3, "amt", 0.05f); mset (3, "bipolar", 1.0f);
        setParam (proc, ParamIDs::lfoID (0, "sync").toRawUTF8(), 1.0f);
        setParam (proc, ParamIDs::lfoID (0, "shape").toRawUTF8(), (float) LfoTriangle);
        fset (1, "on", 1.0f); fset (1, "type", (float) FilterBp24); fset (1, "cutoff", 600.0f); fset (1, "res", 0.5f);
        fset (2, "on", 1.0f); fset (2, "type", (float) FilterJunoHp); fset (2, "cutoff", 300.0f); fset (2, "res", 0.6f); fset (2, "volume", 0.6f);
        setParam (proc, ParamIDs::filterRouting, (float) RoutingParallel);

        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        // Slider value boxes must be created by the Aptum look-and-feel (dark text on white)
        int whiteLabels = 0;
        std::function<void (juce::Component&)> scan = [&] (juce::Component& c)
        {
            if (auto* l = dynamic_cast<juce::Label*> (&c); l != nullptr && dynamic_cast<juce::Slider*> (c.getParentComponent()))
                if (l->findColour (juce::Label::textColourId) == juce::Colours::white)
                    ++whiteLabels;
            for (auto* ch : c.getChildren()) scan (*ch);
        };
        scan (*editor);
        check (whiteLabels == 0, "knob value text uses the light theme");

        editor->setSize (AptumMainView::designWidth, AptumMainView::designHeight);

        // Drag-and-drop: pull the ENV title onto Filter 3's cutoff knob
        {
            ModSourceHandle* envHandle = nullptr;
            Knob* target = nullptr;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c)
            {
                if (auto* h = dynamic_cast<ModSourceHandle*> (&c); h != nullptr && h->getSource() == SrcEnv1) envHandle = h;
                if (auto* k = dynamic_cast<Knob*> (&c); k != nullptr && k->paramID == ParamIDs::filterID (2, "cutoff")) target = k;
                for (auto* ch : c.getChildren()) find (*ch);
            };
            find (*editor);
            check (envHandle != nullptr && target != nullptr, "found the ENV drag handle and the Filter 3 cutoff knob");

            if (envHandle != nullptr && target != nullptr)
            {
                const auto pos = envHandle->getLocalPoint (target, target->getDialBounds().getCentre());
                const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), pos, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          envHandle, envHandle, juce::Time::getCurrentTime(), { 20.0f, 20.0f },
                                          juce::Time::getCurrentTime(), 1, true);
                envHandle->onDrag (SrcEnv1, e);

                // Mid-drag snapshot (shows the cable) next to the main one
                auto dragImage = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
                juce::File dragOut (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getSiblingFile ("aptum_drag.png"));
                dragOut.deleteFile();
                juce::FileOutputStream dragStream (dragOut);
                juce::PNGImageFormat().writeImageToStream (dragImage, dragStream);

                envHandle->onDrop (SrcEnv1, e);
                auto v = [&proc] (int m, const char* key) { return proc.apvts.getRawParameterValue (ParamIDs::modID (m, key))->load(); };
                const int expectedDst = findModDest (ParamIDs::filterID (2, "cutoff")) + 1;
                check (juce::roundToInt (v (4, "src")) == SrcEnv1 && juce::roundToInt (v (4, "dst")) == expectedDst
                       && std::abs (v (4, "amt") - 0.5f) < 1e-4f && v (4, "bipolar") < 0.5f,
                       "dropping ENV 1 on a knob fills the first free matrix slot (+50 %, unipolar)");

                envHandle->onDrop (SrcEnv1, e);   // same route again: no duplicate
                check (juce::roundToInt (v (5, "src")) == SrcNone, "dropping the same route twice does not duplicate it");
            }
        }

        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (image, stream);
        std::cout << "Snapshot written to " << out.getFullPathName() << std::endl;
        editor.reset();
    }

    std::cout << (failures == 0 ? "ALL PASSED" : juce::String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
