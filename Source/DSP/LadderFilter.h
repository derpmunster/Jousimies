/*
  ==============================================================================
    Jousimies - LadderFilter.h

    24 dB/oct (4-pole) zero-delay-feedback ladder lowpass, after Zavalishin,
    "The Art of VA Filter Design", ch. 5.

    Why not juce::dsp::LadderFilter? JUCE's ladder smooths its cutoff over a
    fixed 50 ms ramp, which smears fast filter envelopes and per-note
    aftertouch. This version takes a new cutoff every control block and
    interpolates the coefficient per sample, so the filter envelope, per-note
    pressure and timbre all track exactly. The DSP folder also stays free of
    JUCE so the native FL Studio wrapper can reuse it.

    A gentle tanh on the feedback junction gives the warm, slightly compressed
    character of an analog ladder. Resonance is intentionally kept low by the
    caller (0 - 0.2 of self-oscillation) for string sounds.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"

namespace jousimies::dsp
{

class LadderFilter
{
public:
    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        reset();
    }

    void reset() noexcept
    {
        s1 = s2 = s3 = s4 = 0.0f;
        currentG = targetG = 0.0f;
        primed = false;
    }

    /** Called once per control block. resonance01: 0 = none, 1 = self-oscillation. */
    void setBlockTarget (float cutoffHz, float resonance01, int numSamples) noexcept
    {
        cutoffHz = clampf (cutoffHz, 20.0f, sr * 0.45f);
        const float g = std::tan (kPi * cutoffHz / sr);
        targetG = g / (1.0f + g);

        if (! primed)
        {
            currentG = targetG;
            primed   = true;
        }

        gIncrement = (targetG - currentG) / (float) std::max (1, numSamples);
        k = 4.0f * clampf (resonance01, 0.0f, 0.98f);
        // Ladder resonance thins the passband; partially compensate.
        inputGain = 1.0f + 0.5f * k;
    }

    float process (float x) noexcept
    {
        currentG += gIncrement;
        const float G = currentG;
        const float b = 1.0f - G;   // = 1 / (1 + g)

        // Zero-delay feedback solve: y4 = G^4 u + S
        const float G2 = G * G;
        const float S  = G2 * G * b * s1 + G2 * b * s2 + G * b * s3 + b * s4;
        const float G4 = G2 * G2;
        float u = (x * inputGain - k * S) / (1.0f + k * G4);
        u = fastTanh (u);   // soft saturation at the feedback junction

        // Four TPT one-pole lowpass stages.
        float v  = (u - s1) * G;  const float y1 = v + s1;  s1 = y1 + v;
        v        = (y1 - s2) * G; const float y2 = v + s2;  s2 = y2 + v;
        v        = (y2 - s3) * G; const float y3 = v + s3;  s3 = y3 + v;
        v        = (y3 - s4) * G; const float y4 = v + s4;  s4 = y4 + v;
        return y4;
    }

private:
    float sr = 48000.0f;
    float s1 = 0, s2 = 0, s3 = 0, s4 = 0;
    float currentG = 0, targetG = 0, gIncrement = 0, k = 0, inputGain = 1;
    bool primed = false;
};

} // namespace jousimies::dsp
