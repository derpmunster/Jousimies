/*
  ==============================================================================
    Jousimies - Granular.h

    ENGINE C (part 1): granular layer.

    Continuously records its input into a 4-second circular buffer and plays
    overlapping Hann-windowed grains read from slightly in the past, at a
    transposed speed. Used twice:

      Granular pad send  : -12 st, 200-500 ms grains, high overlap, position
                           drifting very slowly (random walk), 100% wet, then
                           lowpassed at 4 kHz.
      Choir "air" grains : 0 st (+/- a few cents of scatter per grain),
                           100-250 ms grains, short look-back - turns one
                           formant voice into a breathy section.

    Grains read a mono sum of the input and are each placed at a random
    position in the stereo field, which makes the layer very wide.
  ==============================================================================
*/
#pragma once

#include "AnalogDrift.h"
#include <array>
#include <vector>

namespace jousimies::dsp
{

struct GranularParams
{
    float grainSeconds    = 0.35f;  // grain length
    float pitchSemis      = -12.0f; // transposition of every grain
    float overlap         = 6.0f;   // average number of grains sounding at once
    float positionSeconds = 0.6f;   // how far back (max) grains start reading
    float positionMod     = 0.0f;   // -1..1 extra position offset (mod matrix)
    float scatterCents    = 6.0f;   // random detune per grain
    float stereoWidth     = 0.8f;   // 0..1 random pan per grain
    float lowpassHz       = 4000.0f;
    float sizeJitter      = 0.2f;   // +/- fraction of grain length
};

class GranularLayer
{
public:
    static constexpr int kMaxGrains = 24;

    void prepare (float sampleRate, uint32_t seed)
    {
        sr = sampleRate;
        int size = 1;
        while (size < (int) (sr * 4.0f)) size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;

        rng.setSeed (seed);
        positionWalk.prepare (sr / (float) kControlBlock, seed ^ 0x77u, 8.0f);   // very slow drift

        // Hann window table, with two more points behind its end. The interpolation reads the place a grain
        // is at and the one after it; and at its last sample a grain can come out at the very end of the
        // table through rounding (age times step is then exactly kWindowSize), where the one after it is
        // the second of the two. That one counts for nothing there, but it has to be a place of the table.
        for (int i = 0; i < kTablePlaces; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) kWindowSize);

        lastLowpassHz = -1.0f;
        reset();
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        for (auto& g : grains) g.active = false;
        inUse = 0;
        writePos = 0;
        samplesToNextGrain = 0.0f;
        for (auto& f : lp) f.reset();
    }

    void setParameters (const GranularParams& p) noexcept
    {
        params = p;
        if (std::abs (p.lowpassHz - lastLowpassHz) > 1.0f)
        {
            lastLowpassHz = p.lowpassHz;
            for (auto& f : lp) f.setCutoff (sr, p.lowpassHz, 0.707f);
        }
    }

    /** Records inL/inR and ADDS the grain output (unscaled, 100% wet) to outL/outR.
        If spawnGrains is false the layer only keeps recording (cheap), so its
        history is ready the moment it is turned up. n <= kControlBlock. */
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, bool spawnGrains) noexcept
    {
        // Slow random walk of the read position (0..1), advanced at control rate.
        const float walk01 = 0.5f + 0.5f * positionWalk.next();
        const float pos01  = clampf (walk01 + params.positionMod, 0.0f, 1.0f);

        const float ratio  = semitonesToRatio (params.pitchSemis);
        const float norm   = 1.6f / std::sqrt (std::max (1.0f, params.overlap));

        float tmpL[kControlBlock] = {}, tmpR[kControlBlock] = {};

        for (int i = 0; i < n; ++i)
        {
            buffer[(size_t) writePos] = 0.5f * (inL[i] + inR[i]);

            if (spawnGrains)
            {
                samplesToNextGrain -= 1.0f;
                if (samplesToNextGrain <= 0.0f)
                    spawn (ratio, pos01);
            }

            float l = 0.0f, r = 0.0f;
            for (int k = 0; k < inUse; ++k)            // (no grain is under way beyond that place)
            {
                auto& g = grains[(size_t) k];
                if (! g.active) continue;

                const float wPos = g.age * g.windowInc;
                const int   wi   = (int) wPos;
                const float wf   = wPos - (float) wi;
                const float w    = window[(size_t) wi] + wf * (window[(size_t) wi + 1] - window[(size_t) wi]);

                const float s = readHermite (g.readPos) * w;
                l += s * g.gainL;
                r += s * g.gainR;

                g.readPos += g.rate;
                g.age     += 1.0f;
                if (g.age >= g.length) g.active = false;
            }
            while (inUse > 0 && ! grains[(size_t) inUse - 1].active) --inUse;

            tmpL[i] = l * norm;
            tmpR[i] = r * norm;
            writePos = (writePos + 1) & mask;
        }

        for (int i = 0; i < n; ++i)
        {
            outL[i] += lp[0].process (tmpL[i]);
            outR[i] += lp[1].process (tmpR[i]);
        }
    }

    /** True as long as no grain is under way beyond the place the loop above reads to (for the tests). */
    bool readsEveryGrain() const noexcept
    {
        for (int k = inUse; k < kMaxGrains; ++k) if (grains[(size_t) k].active) return false;
        return true;
    }
    /** How many grains are under way (for the tests). */
    int grainsUnderWay() const noexcept { int count = 0; for (const auto& g : grains) count += g.active ? 1 : 0; return count; }

    static constexpr int kWindowSize  = 2048;
    static constexpr int kTablePlaces = kWindowSize + 2;
    /** The furthest place of the fade table that a grain of this length reads, with the arithmetic of
        process(): its last sample has the largest whole age below its length (for the tests). */
    static int lastTablePlace (float lenSamples) noexcept
    {
        const float lastAge = std::ceil (lenSamples) - 1.0f, windowInc = (float) kWindowSize / lenSamples;
        return (int) (lastAge * windowInc) + 1;
    }

private:
    struct Grain
    {
        bool  active = false;
        float readPos = 0.0f, rate = 1.0f, age = 0.0f, length = 1.0f, windowInc = 0.0f;
        float gainL = 1.0f, gainR = 1.0f;
    };

    void spawn (float ratio, float pos01) noexcept
    {
        const float lenSamples = std::max (64.0f, params.grainSeconds * sr * (1.0f + params.sizeJitter * rng.nextBipolar()));
        samplesToNextGrain = (lenSamples / std::max (1.0f, params.overlap)) * (0.7f + 0.6f * rng.nextUnipolar());

        Grain* g = nullptr;
        int place = 0;
        for (auto& c : grains)
        {
            if (! c.active) { g = &c; break; }
            ++place;
        }
        if (g == nullptr)
            return;   // pool full: skip this grain rather than cut one off
        inUse = std::max (inUse, place + 1);

        const float rate = ratio * semitonesToRatio (params.scatterCents * 0.01f * rng.nextBipolar());

        // Start far enough back that a faster-than-realtime grain never overtakes
        // the write head, plus the drifting position and a little per-grain spread.
        const float minBack = lenSamples * std::max (0.0f, rate - 1.0f) + 64.0f;
        const float back = minBack + (pos01 * 0.85f + 0.15f * rng.nextUnipolar()) * params.positionSeconds * sr;

        g->active    = true;
        g->readPos   = (float) writePos - std::min (back, (float) (mask - 4) - lenSamples * rate);
        g->rate      = rate;
        g->age       = 0.0f;
        g->length    = lenSamples;
        g->windowInc = (float) kWindowSize / lenSamples;
        equalPowerPan (rng.nextBipolar() * params.stereoWidth, g->gainL, g->gainR);
    }

    float readHermite (float pos) const noexcept
    {
        const float fl = std::floor (pos);
        const float t  = pos - fl;
        const int   i1 = (int) fl;
        const float xm1 = buffer[(size_t) ((i1 - 1) & mask)];
        const float x0  = buffer[(size_t) ( i1      & mask)];
        const float x1  = buffer[(size_t) ((i1 + 1) & mask)];
        const float x2  = buffer[(size_t) ((i1 + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    float sr = 48000.0f;
    std::vector<float> buffer;
    int mask = 0, writePos = 0;
    std::array<float, kTablePlaces> window {};
    std::array<Grain, kMaxGrains> grains {};
    int inUse = 0;                       // one more than the place of the last grain that is under way
    float samplesToNextGrain = 0.0f;
    GranularParams params;
    float lastLowpassHz = -1.0f;
    BiquadLowpass lp[2];
    Random rng;
    AnalogDrift positionWalk;
};

} // namespace jousimies::dsp
