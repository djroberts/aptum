#include "Arpeggiator.h"
#include <algorithm>
#include <cmath>

namespace aptum
{

void Arpeggiator::prepare (double sr)
{
    sampleRate = sr;
    out.ensureSize (4096);
    reset();
}

void Arpeggiator::reset()
{
    physical.fill (false);
    numPhysical = 0;
    numKeys = 0;
    seqLength = 0;
    sequenceDirty = true;
    seqPos = current = repeatCount = chordOctave = stepIndex = 0;
    numSounding = 0;
    running = startPending = false;
    wasOn = false;
    currentNote.store (-1, std::memory_order_relaxed);
    currentStep.store (-1, std::memory_order_relaxed);
}

//==============================================================================
void Arpeggiator::addKey (int note, juce::uint8 velocity)
{
    for (int i = 0; i < numKeys; ++i)
        if (keys[(size_t) i].note == note)
        {
            keys[(size_t) i].velocity = velocity;
            return;
        }
    keys[(size_t) numKeys++] = { note, velocity };
    sequenceDirty = true;
}

void Arpeggiator::removeKey (int note)
{
    for (int i = 0; i < numKeys; ++i)
        if (keys[(size_t) i].note == note)
        {
            std::move (keys.begin() + i + 1, keys.begin() + numKeys, keys.begin() + i);
            --numKeys;
            sequenceDirty = true;
            return;
        }
}

void Arpeggiator::clearKeys()
{
    numKeys = 0;
    sequenceDirty = true;
    seqPos = current = repeatCount = chordOctave = stepIndex = 0;
}

void Arpeggiator::rebuildSequence (const ArpSettings& s)
{
    sequenceDirty = false;
    builtMode = s.mode;
    builtOctaves = s.octaves;
    seqLength = 0;

    std::array<Key, 128> base;
    std::copy (keys.begin(), keys.begin() + numKeys, base.begin());
    if (s.mode != ArpAsPlayed)
        std::sort (base.begin(), base.begin() + numKeys, [] (const Key& a, const Key& b) { return a.note < b.note; });

    if (s.mode == ArpChord)
    {
        std::copy (base.begin(), base.begin() + numKeys, sequence.begin());
        seqLength = numKeys;
        return;
    }

    // Ascending over the octaves
    std::array<Key, 128 * 4> up;
    int n = 0;
    for (int o = 0; o < s.octaves; ++o)
        for (int k = 0; k < numKeys; ++k)
            if (const int note = base[(size_t) k].note + 12 * o; note <= 127)
                up[(size_t) n++] = { note, base[(size_t) k].velocity };

    auto push = [this] (const Key& k) { sequence[(size_t) seqLength++] = k; };

    switch (s.mode)
    {
        case ArpDown:
            for (int i = n - 1; i >= 0; --i) push (up[(size_t) i]);
            break;

        case ArpUpDown:      // ends played once: 1 2 3 4 3 2
            for (int i = 0; i < n; ++i) push (up[(size_t) i]);
            for (int i = n - 2; i >= 1; --i) push (up[(size_t) i]);
            break;

        case ArpDownUp:      // 4 3 2 1 2 3
            for (int i = n - 1; i >= 0; --i) push (up[(size_t) i]);
            for (int i = 1; i <= n - 2; ++i) push (up[(size_t) i]);
            break;

        case ArpUpAndDown:   // ends repeated: 1 2 3 4 4 3 2 1
            for (int i = 0; i < n; ++i) push (up[(size_t) i]);
            for (int i = n - 1; i >= 0; --i) push (up[(size_t) i]);
            break;

        case ArpConverge:    // outside in: 1 4 2 3
        case ArpDiverge:     // inside out: 3 2 4 1
        {
            int lo = 0, hi = n - 1;
            bool fromLow = true;
            while (lo <= hi)
            {
                push (up[(size_t) (fromLow ? lo++ : hi--)]);
                fromLow = ! fromLow;
            }
            if (s.mode == ArpDiverge)
                std::reverse (sequence.begin(), sequence.begin() + seqLength);
            break;
        }

        case ArpUp:
        case ArpAsPlayed:
        case ArpRandom:
        default:
            for (int i = 0; i < n; ++i) push (up[(size_t) i]);
            break;
    }
}

//==============================================================================
void Arpeggiator::releaseSounding (int sample)
{
    for (int i = 0; i < numSounding; ++i)
        out.addEvent (juce::MidiMessage::noteOff (1, sounding[(size_t) i]), sample);
    numSounding = 0;
}

void Arpeggiator::fireStep (int sample, const ArpSettings& s)
{
    if (sequenceDirty || s.mode != builtMode || s.octaves != builtOctaves)
        rebuildSequence (s);

    releaseSounding (sample);
    if (seqLength == 0)
        return;

    // Pattern step: a rest plays nothing and keeps the note for the next step
    const int numSteps = juce::jlimit (1, arpMaxSteps, s.steps);
    const int step = stepIndex % numSteps;
    stepIndex = (step + 1) % numSteps;
    currentStep.store (step, std::memory_order_relaxed);
    if (((s.stepMask >> step) & 1u) == 0)
        return;
    const int boost = ((s.accentMask >> step) & 1u) != 0 ? arpAccentBoost : 0;

    auto velocity = [&s, boost] (juce::uint8 played)
    {
        const int base = s.velocity > 0 ? s.velocity : (int) played;
        return (juce::uint8) juce::jlimit (1, 127, base + boost);
    };
    auto play = [&] (int note, juce::uint8 vel)
    {
        if (numSounding < (int) sounding.size())
        {
            out.addEvent (juce::MidiMessage::noteOn (1, note, velocity (vel)), sample);
            sounding[(size_t) numSounding++] = note;
        }
    };

    if (s.mode == ArpChord)
    {
        const int octave = chordOctave % juce::jmax (1, s.octaves);
        for (int i = 0; i < seqLength; ++i)
            if (const int note = sequence[(size_t) i].note + 12 * octave; note <= 127)
                play (note, sequence[(size_t) i].velocity);

        if (++repeatCount >= s.repeats)
        {
            repeatCount = 0;
            chordOctave = (chordOctave + 1) % juce::jmax (1, s.octaves);
        }
        currentNote.store (sequence[0].note + 12 * octave, std::memory_order_relaxed);
        return;
    }

    if (repeatCount == 0)
    {
        if (s.mode == ArpRandom)
        {
            // Avoid playing the same note twice in a row
            const int prev = current;
            current = random.nextInt (seqLength);
            if (seqLength > 1 && current == prev)
                current = (current + 1 + random.nextInt (seqLength - 1)) % seqLength;
        }
        else
        {
            current = seqPos % seqLength;
            seqPos = (current + 1) % seqLength;
        }
    }
    current = juce::jlimit (0, seqLength - 1, current);

    const auto& k = sequence[(size_t) current];
    play (k.note, k.velocity);
    currentNote.store (k.note, std::memory_order_relaxed);

    if (++repeatCount >= s.repeats)
        repeatCount = 0;
}

void Arpeggiator::alignToGrid (double stepBeats, bool strictlyAfter)
{
    // strictlyAfter: a step was just played; skip a grid point that is (almost) now
    const double pos = beat / stepBeats;
    const double k = strictlyAfter ? std::floor (pos + 0.05) + 1.0 : std::ceil (pos - 1e-6);
    gridBeat = k * stepBeats;
    oddStep = ((long long) k & 1) != 0;
}

//==============================================================================
void Arpeggiator::process (juce::MidiBuffer& midi, int numSamples, const ArpSettings& s,
                           double bpm, bool hostPlaying, double hostPpq)
{
    if (! s.on)
    {
        if (wasOn)
        {
            out.clear();
            releaseSounding (0);
            midi.addEvents (out, 0, -1, 0);
            clearKeys();
            running = false;
            wasOn = false;
            currentNote.store (-1, std::memory_order_relaxed);
            currentStep.store (-1, std::memory_order_relaxed);
        }

        // Keep track of the keys so switching on picks up a held chord
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn())
            {
                const int n = m.getNoteNumber();
                if (! physical[(size_t) n]) { physical[(size_t) n] = true; ++numPhysical; }
                physicalVel[(size_t) n] = m.getVelocity();
            }
            else if (m.isNoteOff())
            {
                const int n = m.getNoteNumber();
                if (physical[(size_t) n]) { physical[(size_t) n] = false; --numPhysical; }
            }
            else if (m.isAllNotesOff() || m.isAllSoundOff())
            {
                physical.fill (false);
                numPhysical = 0;
            }
        }
        return;
    }

    out.clear();
    const double stepBeats = arpRates[(size_t) juce::jlimit (0, (int) arpRates.size() - 1, s.rate)].beats;
    const double beatsPerSample = juce::jmax (1.0, bpm) / 60.0 / sampleRate;
    const double swingOffset = juce::jlimit (0.0f, 1.0f, s.swing) * 0.5 * stepBeats;

    if (! wasOn)
    {
        // Held keys were sounding directly: stop them and arpeggiate them instead
        clearKeys();
        for (int n = 0; n < 128; ++n)
            if (physical[(size_t) n])
            {
                out.addEvent (juce::MidiMessage::noteOff (1, n), 0);
                addKey (n, physicalVel[(size_t) n]);
            }
        wasOn = true;
        wasLatched = s.latch;
        startPending = numKeys > 0;
        running = numKeys > 0;
    }

    if (wasLatched && ! s.latch)
    {
        // Latch released: drop the keys that are no longer held
        for (int i = numKeys - 1; i >= 0; --i)
            if (! physical[(size_t) keys[(size_t) i].note])
                removeKey (keys[(size_t) i].note);
    }
    wasLatched = s.latch;

    if (hostPlaying)
    {
        beat = hostPpq;
        const bool jumped = std::abs (beat - expectedBeat) > 1e-3;
        if (running && ! startPending && (jumped || ! juce::exactlyEqual (stepBeats, lastStepBeats)))
            alignToGrid (stepBeats, false);
    }
    lastStepBeats = stepBeats;

    auto it = midi.cbegin();
    const auto end = midi.cend();

    for (int i = 0; i < numSamples; ++i)
    {
        for (; it != end && (*it).samplePosition <= i; ++it)
        {
            const auto m = (*it).getMessage();
            if (m.isNoteOn())
            {
                const int n = m.getNoteNumber();
                if (s.latch && numPhysical == 0)
                    clearKeys();   // a fresh chord replaces the latched one
                if (! physical[(size_t) n]) { physical[(size_t) n] = true; ++numPhysical; }
                physicalVel[(size_t) n] = m.getVelocity();
                addKey (n, m.getVelocity());
                if (! running)
                {
                    running = true;
                    startPending = true;
                    seqPos = current = repeatCount = chordOctave = stepIndex = 0;
                }
            }
            else if (m.isNoteOff())
            {
                const int n = m.getNoteNumber();
                if (physical[(size_t) n]) { physical[(size_t) n] = false; --numPhysical; }
                if (! s.latch)
                    removeKey (n);
            }
            else if (m.isAllNotesOff() || m.isAllSoundOff())
            {
                physical.fill (false);
                numPhysical = 0;
                clearKeys();
                releaseSounding (i);
                out.addEvent (m, i);
            }
            else
            {
                out.addEvent (m, i);
            }
        }

        if (running && numKeys == 0)
        {
            running = startPending = false;   // the last step still finishes its gate
            currentNote.store (-1, std::memory_order_relaxed);
            currentStep.store (-1, std::memory_order_relaxed);
        }

        if (numSounding > 0 && beat >= offBeat)
            releaseSounding (i);

        const double stepAt = gridBeat + (oddStep ? swingOffset : 0.0);
        if (running && (startPending || beat >= stepAt))
        {
            const double stepStart = startPending ? beat : stepAt;
            const double stepLength = stepBeats + (oddStep ? -swingOffset : swingOffset);
            fireStep (i, s);
            offBeat = stepStart + juce::jmax (0.01, (double) s.gate * stepLength);

            if (startPending)
            {
                // First note plays at once; following steps land on the grid (host) or count from here
                if (hostPlaying)
                    alignToGrid (stepBeats, true);
                else
                {
                    gridBeat = beat + stepBeats;
                    oddStep = true;
                }
                startPending = false;
            }
            else
            {
                gridBeat += stepBeats;
                oddStep = ! oddStep;
            }
        }

        beat += beatsPerSample;
    }

    for (; it != end; ++it)   // events past the block end (misbehaving host): keep them
        if (! (*it).getMessage().isNoteOnOrOff())
            out.addEvent ((*it).getMessage(), juce::jmax (0, numSamples - 1));

    expectedBeat = beat;
    midi.swapWith (out);
}

} // namespace aptum
