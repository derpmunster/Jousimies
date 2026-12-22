/*
  ==============================================================================
    Jousimies - AnalogDrift.h

    Per-voice analog pitch drift as a bounded random walk (an Ornstein-Uhlenbeck
    process), NOT an LFO. Every voice owns its own generators with unique seeds,
    so voices wander independently, like the slightly unstable oscillators of a
    real 1970s polysynth.

    The walk is advanced at control rate and then lowpassed, which makes the
    movement slow and organic (wander times of a few seconds).
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"

namespace jousimies::dsp
{

class AnalogDrift
{
public:
    /** controlRateHz = sampleRate / kControlBlock.
        wanderSeconds sets how quickly the walk is pulled back towards centre. */
    void prepare (float controlRateHz, uint32_t seed, float wanderSeconds = 2.5f) noexcept
    {
        rng.setSeed (seed);
        dt    = 1.0f / controlRateHz;
        theta = 1.0f / wanderSeconds;
        // Stationary std-dev of an OU process is sigma / sqrt(2 * theta).
        // We aim for ~0.45 so the walk lives mostly inside [-1, 1].
        sigma = 0.45f * std::sqrt (2.0f * theta);
        sqrtDt = std::sqrt (dt);
        smoother.prepare (controlRateHz, 250.0f);
        randomiseStart();
    }

    /** Start each note at a different random point of the walk, so a chord never
        begins perfectly in tune (and so retriggers do not sound identical). */
    void randomiseStart() noexcept
    {
        value = rng.nextBipolar() * 0.6f;
        smoother.reset (value);
    }

    /** Advance one control tick. Returns a value in [-1, 1]. */
    float next() noexcept
    {
        // Uniform noise scaled to unit variance (1 / sqrt(1/3)).
        const float noise = rng.nextBipolar() * 1.7320508f;
        value += -theta * value * dt + sigma * sqrtDt * noise;
        value  = clampf (value, -1.0f, 1.0f);
        return smoother.process (value);
    }

    /** Goes on from where another walk stands (each keeps its own chance). */
    void goOnFrom (const AnalogDrift& other) noexcept { value = other.value; smoother.reset (other.smoother.get()); }

    /** Where the walk stands now. */
    float current() const noexcept { return value; }

private:
    Random rng;
    OnePoleSmoother smoother;
    float value = 0.0f, dt = 0.001f, sqrtDt = 0.03f, theta = 0.4f, sigma = 0.3f;
};

} // namespace jousimies::dsp
