/*
  ==============================================================================
    Jousimies - Freeware analog string / pad / choir synthesizer
    DspUtils.h - Small, dependency-free DSP helpers shared by all engines.

    Everything under Source/DSP is plain C++17/20 with no JUCE dependency, so
    the same engine can be wrapped by JUCE (VST3 / AU / Standalone) and by the
    native FL Studio SDK wrapper without changes.
  ==============================================================================
*/
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace jousimies::dsp
{

constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

/** Number of samples per control-rate tick. Pitch, filter coefficients and
    modulation are recomputed this often and interpolated in between. */
constexpr int kControlBlock = 16;

inline float clampf (float x, float lo, float hi) noexcept   { return std::min (hi, std::max (lo, x)); }
inline float dbToGain (float db) noexcept                    { return std::pow (10.0f, db * 0.05f); }
inline float semitonesToRatio (float st) noexcept            { return std::exp2 (st * (1.0f / 12.0f)); }
inline float midiNoteToHz (float note) noexcept              { return 440.0f * std::exp2 ((note - 69.0f) * (1.0f / 12.0f)); }

/** Padé approximation of tanh. Accurate to ~0.1% for |x| < 1 and exactly
    saturates to +/-1 at |x| >= 3. Cheap enough for per-sample use in every voice. */
inline float fastTanh (float x) noexcept
{
    x = clampf (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/** PolyBLEP residual for band-limiting discontinuities in naive waveforms.
    t = phase in [0,1), dt = phase increment per sample. */
inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt)
    {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

/** Equal-power pan. pan in [-1, 1]. Unity gain on both sides at centre. */
inline void equalPowerPan (float pan, float& gainL, float& gainR) noexcept
{
    const float angle = (clampf (pan, -1.0f, 1.0f) + 1.0f) * (kPi * 0.25f);
    gainL = std::cos (angle) * 1.41421356f;
    gainR = std::sin (angle) * 1.41421356f;
}

//==============================================================================
/** n samples into a line that goes round (its size a power of two, mask one less), and out of it (n is at most
    a control block and kMore; x has room for that many, and may get more of them than n). */
inline constexpr int kMore = 4;
inline void intoRing (float* ring, size_t mask, size_t at, const float* x, int n) noexcept
{
    at &= mask;
    if (n == kControlBlock && at + (size_t) n <= mask + 1) { std::copy (x, x + kControlBlock, ring + at); return; }      // (nearly always)
    const int first = std::min (n, (int) (mask + 1 - at));
    std::copy (x, x + first, ring + at);
    std::copy (x + first, x + n, ring);
}
inline void outOfRing (const float* ring, size_t mask, size_t at, float* x, int n) noexcept
{
    at &= mask;
    if (at + (size_t) (kControlBlock + kMore) <= mask + 1) { std::copy (ring + at, ring + at + kControlBlock + kMore, x); return; }
    const int first = std::min (n, (int) (mask + 1 - at));
    std::copy (ring + at, ring + at + first, x);
    std::copy (ring, ring + (n - first), x + first);
}

//==============================================================================
/** Tiny, fast, deterministic PRNG (xorshift32). Each voice owns one with a
    unique seed, which is what makes analog drift differ between voices. */
class Random
{
public:
    explicit Random (uint32_t seed = 0x9E3779B9u) noexcept { setSeed (seed); }

    void setSeed (uint32_t seed) noexcept { state = seed != 0 ? seed : 0x9E3779B9u; }

    uint32_t nextU32() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    /** Uniform in [0, 1). */
    float nextUnipolar() noexcept { return (float) (nextU32() >> 8) * (1.0f / 16777216.0f); }

    /** Uniform in [-1, 1). */
    float nextBipolar() noexcept { return nextUnipolar() * 2.0f - 1.0f; }

private:
    uint32_t state;
};

//==============================================================================
/** Linear ramp smoother used for every user parameter (click-free automation).
    Advanced once per control block; the ramp length is set in seconds. */
class LinearSmoother
{
public:
    void prepare (float controlRateHz, float rampSeconds) noexcept
    {
        stepsPerRamp = std::max (1, (int) std::lround (controlRateHz * rampSeconds));
    }

    void reset (float value) noexcept
    {
        current = target = value;
        stepsLeft = 0;
    }

    void setTarget (float newTarget) noexcept
    {
        if (std::abs (newTarget - target) < 1.0e-9f)
            return;

        target    = newTarget;
        stepsLeft = stepsPerRamp;
        increment = (target - current) / (float) stepsLeft;
    }

    float next() noexcept
    {
        if (stepsLeft > 0)
        {
            current += increment;
            if (--stepsLeft == 0)
                current = target;
        }
        return current;
    }

    float get() const noexcept { return current; }

private:
    float current = 0.0f, target = 0.0f, increment = 0.0f;
    int stepsLeft = 0, stepsPerRamp = 1;
};

//==============================================================================
/** One-pole lowpass smoother ("RC" smoothing). Used for per-note expression
    data (pitch bend, pressure, timbre) which arrives in discrete steps. */
class OnePoleSmoother
{
public:
    void prepare (float updateRateHz, float timeConstantMs) noexcept
    {
        const float samples = std::max (1.0e-3f, timeConstantMs * 0.001f * updateRateHz);
        coef = std::exp (-1.0f / samples);
    }

    void reset (float v) noexcept { state = v; }

    float process (float target) noexcept
    {
        state = target + coef * (state - target);
        return state;
    }

    float get() const noexcept { return state; }

private:
    float coef = 0.0f, state = 0.0f;
};

//==============================================================================
/** RBJ biquad lowpass (transposed direct form II). Used for the BBD
    anti-alias / reconstruction filters. */
class BiquadLowpass
{
public:
    void setCutoff (float sampleRate, float hz, float q = 0.7071f) noexcept
    {
        hz = std::min (hz, sampleRate * 0.45f);
        const float w0 = kTwoPi * hz / sampleRate;
        const float cw = std::cos (w0), sw = std::sin (w0);
        const float alpha = sw / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0 = ((1.0f - cw) * 0.5f) / a0;
        b1 = (1.0f - cw) / a0;
        b2 = b0;
        a1 = (-2.0f * cw) / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void reset() noexcept { z1 = z2 = 0.0f; }

    float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

/** First-order DC blocker (~10 Hz). */
class DcBlocker
{
public:
    void prepare (float sampleRate) noexcept { r = 1.0f - (kTwoPi * 10.0f / sampleRate); }
    void reset() noexcept { x1 = y1 = 0.0f; }

    float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }

private:
    float r = 0.999f, x1 = 0.0f, y1 = 0.0f;
};

} // namespace jousimies::dsp
