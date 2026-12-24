/*
  ==============================================================================
    Jousimies - Envelope.h

    Analog-style ADSR with a bend for every segment. Segments are exponential,
    like an RC circuit charging and discharging, which is what gives strings
    their natural swell and tail:
      - Attack charges towards a point above 1.0 and stops at 1.0 (the classic
        overshoot trick that makes the attack slightly convex).
      - Decay and release fall exponentially and arrive exactly on time.
    Each segment has a curve from -1 to +1. 0 is the analog shape above. Towards
    +1 the segment moves early (a snappy attack, a plucked decay); towards -1 it
    waits and then moves late (a swell, a level that holds and then drops).
    Retriggering starts from the current level, so legato playing never clicks.

    The same formulas are public as attackShape() / fallShape(), so the window
    can draw exactly what the engine plays.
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

    // How sharp a segment is: its curve e^(-s x) runs from x = 0 to 1. s > 0 moves early,
    // s < 0 moves late, and near 0 it is a straight line.
    static constexpr float kAttackSharpness  = 1.4663f;   // charges towards 1.3, as analog ADSRs do
    static constexpr float kStraightAttack   = -kAttackSharpness / (kAttackSharpness + 4.5f);   // the curve at which an attack is a straight line (see sharpness)
    static constexpr float kDecaySharpness   = 4.6f;      // 1 % of the way left at the end
    static constexpr float kReleaseSharpness = 6.9f;      // -60 dB at the end

    static float sharpness (float base, float curve) noexcept
    {
        const float c = clampf (curve, -1.0f, 1.0f);
        const float s = c >= 0.0f ? base + c * 7.0f : base + c * (base + 4.5f);
        return std::abs (s) < 0.05f ? 0.05f : s;   // a straight line, without dividing by zero
    }

    /** Level of an attack from 0 at x = 0 to 1 at x = 1. */
    static float attackShape (float x, float curve) noexcept
    {
        const float s = sharpness (kAttackSharpness, curve);
        return (1.0f - std::exp (-s * clampf (x, 0.0f, 1.0f))) / (1.0f - std::exp (-s));
    }

    /** Level of a decay or release from 1 at x = 0 to 0 at x = 1 (base: kDecaySharpness or kReleaseSharpness). */
    static float fallShape (float x, float base, float curve) noexcept
    {
        const float s = sharpness (base, curve), e = std::exp (-s);
        return (std::exp (-s * clampf (x, 0.0f, 1.0f)) - e) / (1.0f - e);
    }

    /** Where in its segment (0..1) a fall of this shape has the given level (1 at the start, 0 at the end). */
    static float fallPosition (float level, float base, float curve) noexcept
    {
        const float s = sharpness (base, curve), e = std::exp (-s);
        return clampf (-std::log (std::max (1.0e-9f, clampf (level, 0.0f, 1.0f) * (1.0f - e) + e)) / s, 0.0f, 1.0f);
    }

    /** Where in the attack (0..1) the given level lies. */
    static float attackPosition (float level, float curve) noexcept
    {
        const float s = sharpness (kAttackSharpness, curve);
        return clampf (-std::log (std::max (1.0e-9f, 1.0f - clampf (level, 0.0f, 1.0f) * (1.0f - std::exp (-s)))) / s, 0.0f, 1.0f);
    }

    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        // ~3 ms fade used when a voice is stolen.
        killCoef = std::exp (-1.0f / (0.0007f * sr));
        sustainSlew = 1.0f - std::exp (-1.0f / (0.004f * sr));
        lastA = lastD = lastR = -1.0f;
        lastCurveA = lastCurveD = lastCurveR = -9.0f;
    }

    /** Times in seconds, sustain 0..1, curves -1..1. Coefficients are only recomputed when a
        value actually changes, so calling this every control block is cheap. A time or a bend
        that changes while its segment plays carries on from the level it has reached. */
    void setParameters (float attackS, float decayS, float sustainLevel, float releaseS,
                        float curveA = 0.0f, float curveD = 0.0f, float curveR = 0.0f) noexcept
    {
        sustain = clampf (sustainLevel, 0.0f, 1.0f);

        if (changed (attackS, lastA) || changed (curveA, lastCurveA))
        {
            const bool bent = changed (curveA, lastCurveA);
            lastA = attackS;
            lastCurveA = curveA;
            attack.set (sharpness (kAttackSharpness, curveA), std::max (0.0005f, attackS), sr);
            if (bent && stage == Stage::attack) u = 1.0 - (double) level * (1.0 - attack.end);
        }
        if (changed (decayS, lastD) || changed (curveD, lastCurveD))
        {
            const bool bent = changed (curveD, lastCurveD);
            lastD = decayS;
            lastCurveD = curveD;
            decay.set (sharpness (kDecaySharpness, curveD), std::max (0.001f, decayS), sr);
            if (bent && stage == Stage::decay)
                u = decay.positionOf (sustainNow < 0.9999f ? (level - sustainNow) / (1.0f - sustainNow) : 0.0f);
        }
        if (changed (releaseS, lastR) || changed (curveR, lastCurveR))
        {
            const bool bent = changed (curveR, lastCurveR);
            lastR = releaseS;
            lastCurveR = curveR;
            const float scale = releaseScaleNow;
            release.set (sharpness (kReleaseSharpness, curveR), std::max (0.001f, releaseS * (stage == Stage::release ? scale : 1.0f)), sr);
            if (bent && stage == Stage::release)
                u = release.positionOf (releaseStart > 1.0e-9f ? level / releaseStart : 0.0f);
        }
    }

    void noteOn() noexcept
    {
        // Starts from the level the envelope has now, so playing legato never clicks.
        u = 1.0 - (double) clampf (level, 0.0f, 1.0f) * (1.0 - attack.end);
        sustainNow = sustain;
        stage = Stage::attack;
    }

    /** A note that goes on from another one starts at the level that one has (call it before noteOn). */
    void startFrom (float levelNow) noexcept { level = clampf (levelNow, 0.0f, 1.0f); }

    /** releaseScale > 1 lengthens this note's release (per-note release from FL
        Studio or MIDI note-off velocity). */
    void noteOff (float releaseScale = 1.0f) noexcept
    {
        if (stage == Stage::idle || stage == Stage::fastKill)
            return;

        releaseScaleNow = std::abs (releaseScale - 1.0f) < 1.0e-4f ? 1.0f : std::max (0.01f, releaseScale);
        release.set (release.sharp, std::max (0.001f, lastR * releaseScaleNow), sr);
        releaseStart = level;
        u = 1.0;
        stage = Stage::release;
    }

    /** Starts at the top, as if the attack were already over (a note that brings a start of its own). */
    void startAtPeak() noexcept
    {
        level = 1.0f;
        u = 1.0;
        sustainNow = sustain;
        stage = Stage::decay;
    }

    /** Lets the level fall to nothing within this time, whatever Release says. */
    void stopWithin (float seconds) noexcept
    {
        if (stage == Stage::idle || stage == Stage::fastKill) return;
        release.set (release.sharp, std::max (0.001f, seconds), sr);
        releaseStart = level;
        u = 1.0;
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
                u *= attack.coef;
                if (attack.done (u)) { level = 1.0f; u = 1.0; stage = Stage::decay; }
                else                 level = (float) ((1.0 - u) * attack.norm);
                break;
            case Stage::decay:
                sustainNow += (sustain - sustainNow) * sustainSlew;   // follows sustain-knob automation without a step
                u *= decay.coef;
                if (decay.done (u)) { level = sustainNow; stage = Stage::sustain; }
                else                level = sustainNow + (1.0f - sustainNow) * decay.levelAt (u);
                break;
            case Stage::sustain:
                sustainNow += (sustain - sustainNow) * sustainSlew;
                level = sustainNow;
                break;
            case Stage::release:
                u *= release.coef;
                level = release.done (u) ? 0.0f : releaseStart * release.levelAt (u);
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
    float getReleaseStart() const noexcept { return releaseStart; }

private:
    static bool changed (float a, float b) noexcept { return std::abs (a - b) > 1.0e-7f; }

    /** One segment: its curve is e^(-s x) for x from 0 to 1. The envelope does not step the
        level itself (over a long, gently bent segment a step is smaller than a float can
        hold, and the level would stand still for good). It steps u = e^(-s x), which is one
        multiplication a sample, kept in double precision, and reads the level off u. So every
        segment ends exactly on time, at any length, bend and sample rate. */
    struct Segment
    {
        float  sharp = 1.0f;
        double coef = 0.0;      // u is multiplied by this every sample
        double end = 0.0;       // u at the end of the segment: e^(-s)
        double norm = 1.0;      // 1 / (1 - end)
        bool   rising = false;  // s < 0: u grows towards its end

        void set (float s, float seconds, float sampleRate) noexcept
        {
            sharp  = s;
            end    = std::exp (-(double) s);
            norm   = 1.0 / (1.0 - end);
            coef   = std::exp (-(double) s / ((double) seconds * (double) sampleRate));
            rising = s < 0.0f;
        }
        bool   done (double uNow) const noexcept          { return rising ? uNow >= end : uNow <= end; }
        float  levelAt (double uNow) const noexcept       { return (float) ((uNow - end) * norm); }       // a fall: 1 at the start, 0 at the end
        double positionOf (float fallLevel) const noexcept { return (double) clampf (fallLevel, 0.0f, 1.0f) * (1.0 - end) + end; }
    };

    float sr = 48000.0f;
    float level = 0.0f, sustain = 0.8f, sustainNow = 0.8f;
    double u = 1.0;
    Segment attack, decay, release;
    float releaseStart = 0.0f, releaseScaleNow = 1.0f, killCoef = 0.0f, sustainSlew = 1.0f;
    float lastA = -1.0f, lastD = -1.0f, lastR = -1.0f, lastCurveA = -9.0f, lastCurveD = -9.0f, lastCurveR = -9.0f;
    Stage stage = Stage::idle;
};

} // namespace jousimies::dsp
