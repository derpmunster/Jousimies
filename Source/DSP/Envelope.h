/*
  ==============================================================================
    Jousimies - Envelope.h

    Analog-style ADSR. Segments are exponential, like an RC circuit charging and
    discharging, which is what gives strings their natural swell and tail:
      - Attack charges towards 1.3 and stops at 1.0 (the classic overshoot trick
        that makes the attack slightly convex, like a real analog ADSR).
      - Decay and release fall exponentially towards their targets.
    Retriggering starts from the current level, so legato playing never clicks.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"

namespace jousimies::dsp
{

class AdsrEnvelope
{
public:
    enum class Stage { idle, attack, decay, sustain, release, fastKill };

    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        // ~3 ms fade used when a voice is stolen.
        killCoef = std::exp (-1.0f / (0.0007f * sr));
        lastA = lastD = lastR = -1.0f;
    }

    /** Times in seconds, sustain 0..1. Coefficients are only recomputed when a
        value actually changes, so calling this every control block is cheap. */
    void setParameters (float attackS, float decayS, float sustainLevel, float releaseS) noexcept
    {
        sustain = clampf (sustainLevel, 0.0f, 1.0f);

        if (changed (attackS, lastA))
        {
            lastA = attackS;
            // x(t) = 1.3 (1 - e^(-t/tau)) reaches 1.0 at t = attack -> tau = attack / ln(4.333)
            attackCoef = coefFor (std::max (0.0005f, attackS) / 1.4663f);
        }
        if (changed (decayS, lastD))
        {
            lastD = decayS;
            decayCoef = coefFor (std::max (0.001f, decayS) / 4.6f);   // ~1% of distance left after "decay"
        }
        if (changed (releaseS, lastR))
        {
            lastR = releaseS;
            baseReleaseCoef = coefFor (std::max (0.001f, releaseS) / 6.9f); // ~-60 dB after "release"
            releaseCoef = baseReleaseCoef;
        }
    }

    /** releaseScale > 1 lengthens this note's release (per-note release from FL
        Studio or MIDI note-off velocity). */
    void noteOn() noexcept                         { stage = Stage::attack; }
    void noteOff (float releaseScale = 1.0f) noexcept
    {
        if (stage == Stage::idle || stage == Stage::fastKill)
            return;

        releaseCoef = std::abs (releaseScale - 1.0f) < 1.0e-4f ? baseReleaseCoef
                                           : coefFor (std::max (0.001f, lastR * releaseScale) / 6.9f);
        stage = Stage::release;
    }
    void kill() noexcept                           { if (stage != Stage::idle) stage = Stage::fastKill; }
    void reset() noexcept                          { stage = Stage::idle; level = 0.0f; }

    float process() noexcept
    {
        switch (stage)
        {
            case Stage::idle:     break;
            case Stage::attack:
                level = 1.3f + attackCoef * (level - 1.3f);
                if (level >= 1.0f) { level = 1.0f; stage = Stage::decay; }
                break;
            case Stage::decay:
                level = sustain + decayCoef * (level - sustain);
                if (std::abs (level - sustain) < 1.0e-4f) { level = sustain; stage = Stage::sustain; }
                break;
            case Stage::sustain:
                level = sustain;   // follows sustain-knob automation directly
                break;
            case Stage::release:
                level *= releaseCoef;
                if (level < 1.0e-5f) reset();
                break;
            case Stage::fastKill:
                level *= killCoef;
                if (level < 1.0e-4f) reset();
                break;
        }
        return level;
    }

    bool  isActive() const noexcept   { return stage != Stage::idle; }
    bool  isReleasing() const noexcept { return stage == Stage::release || stage == Stage::fastKill; }
    float getLevel() const noexcept   { return level; }
    Stage getStage() const noexcept   { return stage; }

private:
    static bool changed (float a, float b) noexcept { return std::abs (a - b) > 1.0e-7f; }
    float coefFor (float tauSeconds) const noexcept { return std::exp (-1.0f / (tauSeconds * sr)); }

    float sr = 48000.0f;
    float level = 0.0f, sustain = 0.8f;
    float attackCoef = 0.0f, decayCoef = 0.0f, releaseCoef = 0.0f, baseReleaseCoef = 0.0f, killCoef = 0.0f;
    float lastA = -1.0f, lastD = -1.0f, lastR = -1.0f;
    Stage stage = Stage::idle;
};

} // namespace jousimies::dsp
