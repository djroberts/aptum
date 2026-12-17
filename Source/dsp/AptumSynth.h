#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "SynthSettings.h"
#include "SynthVoice.h"

namespace aptum
{

/** Synthesiser with poly / mono / legato voice allocation and portamento.

    Poly:   normal allocation. With "glide always", every new voice glides from the previous note.
    Mono:   a single voice; a note pressed while another is held glides to the new pitch without retriggering (legato).
            Releasing the newest note returns to the previous held one (last-note priority).
    Legato: polyphonic, but a note pressed while others are held doesn't retrigger: the new voice starts
            with the envelope and LFO positions of the held voice (and glides from the previous note). */
class AptumSynth final : public juce::Synthesiser
{
public:
    explicit AptumSynth (const SynthSettings& s) : settings (s) {}

    void noteOn (int channel, int note, float velocity) override
    {
        if (settings.voicing.mode != VoiceMono)
        {
            stackSize = 0;
            monoVoice = nullptr;

            // Legato: join the most recently started voice whose key is still down
            const SynthVoice* held = nullptr;
            if (settings.voicing.mode == VoiceLegato)
                for (auto* v : voices)
                    if (auto* sv = dynamic_cast<SynthVoice*> (v))
                        if (sv->isVoiceActive() && sv->isKeyDown() && (held == nullptr || held->wasStartedBefore (*sv)))
                            held = sv;

            const float from = (settings.voicing.glideAlways || held != nullptr) ? lastNote : -1.0f;
            for (auto* v : voices)
                if (auto* sv = dynamic_cast<SynthVoice*> (v))
                    sv->prepareNextStart (false, true, from, held);
            Synthesiser::noteOn (channel, note, velocity);
            for (auto* v : voices)
                if (auto* sv = dynamic_cast<SynthVoice*> (v))
                    sv->prepareNextStart (false, true, -1.0f, nullptr);
            lastNote = (float) note;
            return;
        }

        if (sounds.isEmpty())
            return;

        const bool overlap = stackSize > 0;
        pushNote (note, velocity);

        SynthVoice* voice = monoVoice != nullptr && monoVoice->isVoiceActive() ? monoVoice : nullptr;
        const bool always = settings.voicing.glideAlways;

        if (voice != nullptr)
        {
            // Sounding voice: glide on overlap (or always). Overlapping (legato-played) notes only change
            // pitch; a new note after the previous was released restarts the envelopes from zero.
            const float from = (overlap || always) ? voice->getPitchNote() : -1.0f;
            voice->prepareNextStart (true, ! overlap, from);
        }
        else
        {
            voice = dynamic_cast<SynthVoice*> (findFreeVoice (sounds.getFirst().get(), channel, note, true));
            if (voice != nullptr)
                voice->prepareNextStart (false, true, always ? lastNote : -1.0f);
        }

        monoVoice = voice;
        lastNote = (float) note;
        startVoice (voice, sounds.getFirst().get(), channel, note, velocity);
    }

    void noteOff (int channel, int note, float velocity, bool allowTailOff) override
    {
        if (settings.voicing.mode == VoicePoly || monoVoice == nullptr)
        {
            Synthesiser::noteOff (channel, note, velocity, allowTailOff);
            return;
        }

        const int sizeBefore = stackSize;
        const bool wasTop = stackSize > 0 && stack[(size_t) stackSize - 1].note == note;
        removeNote (note);
        if (stackSize == sizeBefore)
            return;   // not a note this mono voice is holding

        if (stackSize == 0)
        {
            if (monoVoice->isVoiceActive())
                monoVoice->stopNote (velocity, allowTailOff);
        }
        else if (wasTop)
        {
            // Back to the previously held note, gliding to it
            const auto back = stack[(size_t) stackSize - 1];
            monoVoice->prepareNextStart (true, false, monoVoice->getPitchNote());
            lastNote = (float) back.note;
            startVoice (monoVoice, sounds.getFirst().get(), channel, back.note, back.velocity);
        }
    }

    void allNotesOff (int channel, bool allowTailOff) override
    {
        stackSize = 0;
        Synthesiser::allNotesOff (channel, allowTailOff);
    }

private:
    struct Held { int note; float velocity; };

    void removeNote (int note) noexcept
    {
        int out = 0;
        for (int i = 0; i < stackSize; ++i)
            if (stack[(size_t) i].note != note)
                stack[(size_t) out++] = stack[(size_t) i];
        stackSize = out;
    }

    void pushNote (int note, float velocity) noexcept
    {
        removeNote (note);
        stack[(size_t) stackSize++] = { note, velocity };
    }

    const SynthSettings& settings;
    std::array<Held, 128> stack {};
    int stackSize = 0;
    SynthVoice* monoVoice = nullptr;
    float lastNote = -1.0f;   // previous note, glide source
};

} // namespace aptum
