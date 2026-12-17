#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/ModMatrix.h"

namespace aptum
{

/** Draws one envelope's curved ADSR shape from the current parameter values,
    plus a dot for every sounding voice at its current position on the envelope. */
class EnvelopeDisplay final : public juce::Component, private juce::Timer
{
public:
    EnvelopeDisplay (juce::AudioProcessorValueTreeState& state, const ModContext& context, int envIndex, juce::Colour accent);
    ~EnvelopeDisplay() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    struct Geo { float x0, xA, xD, xS, xR, top, bottom, k, s, ca, cd, cr; };
    Geo geometry() const;
    juce::Point<float> handlePos (int handle, const Geo&) const;   // 0 A, 1 D, 2 S, 3 R, 4-6 curve A / D / R
    int handleAt (juce::Point<float>) const;
    void setParam (const char* key, float value);
    float getParam (const char* key) const;

    juce::AudioProcessorValueTreeState& state;
    const ModContext& context;
    int envIndex;
    int dragHandle = -1, hoverHandle = -1;
    float dragK = 1.0f;
    juce::Colour accent;
    std::array<float, 7> last { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };
    std::array<float, ModContext::maxUiVoices> voicePos {};   // last few notes only (-1 = not drawn)
};

} // namespace aptum
