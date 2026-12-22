/*
  ==============================================================================
    Jousimies - StagePlaces.h

    Somebody on a stage, as two microphones in front of it hear them: straight
    from where they are, and by way of the walls and the ceiling. The desks of the
    strings (AcousticSection.h) and the rows of the choir (VoicesChoir.h) stand on
    stages that are made of these.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include "Four.h"
#include <vector>

namespace jousimies::dsp
{

/** One place on the stage. */
class StagePlace
{
public:
    static constexpr int kPaths = 8;            // the way straight from there, and seven that the walls and the ceiling send back

    /** The hall: how far away its walls and its ceiling are (metres), and how much of the sound comes back by each path. */
    struct Hall { float left, right, back, up, keeps[kPaths]; };

    void prepare (size_t ringSize)
    {
        near.assign (ringSize, 0.0f);
        far.assign (ringSize, 0.0f);
    }

    void clear() noexcept
    {
        std::fill (near.begin(), near.end(), 0.0f);
        std::fill (far.begin(), far.end(), 0.0f);
        soft = 0.0f;
    }

    /** Two microphones stand in front (each mics metres from the middle), one looks 60 degrees to the left, one to the
        right: each hears half as much from its side as from where it looks, and nothing from behind. A sound that comes
        back from a wall comes as if from behind it: from the mirror image of the place. Every place is as loud as the
        next, and nobody has to wait for the sound to cross the hall. Adds to heard how much either side gets of it (its
        power, times share). */
    void stand (float x, float y, float mics, const Hall& hall, float sampleRate, float share, float (&heard)[2]) noexcept
    {
        constexpr float kSound = 343.0f, kLookSide = 0.8660254f, kLookAhead = 0.5f;  // m/s; where the microphones look
        struct Image { float x, y, z; };
        const Image from[kPaths] = {
            { x, y, 0.0f },
            { 2.0f * hall.left - x, y, 0.0f }, { 2.0f * hall.right - x, y, 0.0f },
            { x, 2.0f * hall.back - y, 0.0f }, { x, y, 2.0f * hall.up },
            { 2.0f * hall.left - x, 2.0f * hall.back - y, 0.0f }, { 2.0f * hall.right - x, 2.0f * hall.back - y, 0.0f },
            { x, 2.0f * hall.back - y, 2.0f * hall.up } };
        float power = 0.0f, soonest = 1.0e9f, away[2][kPaths];
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < kPaths; ++i)
            {
                const float to = side == 0 ? -1.0f : 1.0f, dx = from[i].x - to * mics;
                const float r  = std::sqrt (dx * dx + from[i].y * from[i].y + from[i].z * from[i].z);
                const float g  = hall.keeps[i] / r * (0.5f + 0.5f * (to * dx * kLookSide + from[i].y * kLookAhead) / r);
                away[side][i]  = r;
                ear[side].gain[i] = g;
                power  += 0.5f * g * g;
                soonest = std::min (soonest, r);
            }
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < kPaths; ++i)
            {
                ear[side].gain[i] *= 1.0f / std::sqrt (power);
                ear[side].delay[i] = (size_t) std::lround (sampleRate * (away[side][i] - soonest) / kSound);
                heard[side] += ear[side].gain[i] * ear[side].gain[i] * share;
            }
    }

    void louder (int side, float by) noexcept { for (auto& g : ear[side].gain) g *= by; }

    /** n samples from here: adds what left and right get of them. The walls keep some of the shine (duller, as in a one-pole
        filter). at counts the samples of the stage, mask is the size of the ring less one. */
    void process (const float* x, float duller, size_t mask, size_t at, float* outL, float* outR, int n) noexcept
    {
        float dull[kControlBlock];
        for (int j = 0; j < n; ++j) { soft += duller * (x[j] - soft); dull[j] = soft; }
        if (std::abs (soft) < 1.0e-15f) soft = 0.0f;
        intoRing (near.data(), mask, at, x, n);
        intoRing (far.data(),  mask, at, dull, n);
        hear (ear[0], mask, at, outL, n);
        hear (ear[1], mask, at, outR, n);
    }

private:
    struct Ear { size_t delay[kPaths] = {}; float gain[kPaths] = {}; };

    void hear (const Ear& e, size_t mask, size_t at, float* out, int n) const noexcept
    {
        const float* x[kPaths];
        float seam[kPaths][kControlBlock];                      // (where a line comes round in the middle of a block)
        for (int i = 0; i < kPaths; ++i)
        {
            const float* ring = i == 0 ? near.data() : far.data();
            const size_t from = (at - e.delay[i]) & mask;
            x[i] = ring + from;
            if (from + (size_t) kControlBlock <= mask + 1) continue;
            for (int j = 0; j < n; ++j) seam[i][j] = ring[(from + (size_t) j) & mask];
            x[i] = seam[i];
        }
        int j = 0;
        for (; j + Four::kSize <= n; j += Four::kSize)
        {
            Four sum = Four::from (out + j);
            for (int i = 0; i < kPaths; ++i) sum = sum + e.gain[i] * Four::from (x[i] + j);
            sum.to (out + j);
        }
        for (; j < n; ++j)
            for (int i = 0; i < kPaths; ++i) out[j] += e.gain[i] * x[i][j];
    }

    std::vector<float> near, far;
    float soft = 0.0f;
    Ear   ear[2];
};

/** How wide a stage is: 0 brings everybody to the middle, 1 leaves them where they are. What left and right have in common
    stays as it is. */
class StageWidth
{
public:
    void prepare (float sampleRate) noexcept { by = 1.0f - std::exp (-(float) kControlBlock / (0.02f * sampleRate)); }
    void reset() noexcept { now = -1.0f; }

    void add (const float* l, const float* r, float wanted, float* outL, float* outR, int n) noexcept
    {
        const float to = clampf (wanted, 0.0f, 1.0f);
        if (now < 0.0f) now = to;
        const float next = now + (to - now) * by, step = (next - now) / (float) n;
        for (int j = 0; j < n; ++j)
        {
            now += step;
            const float mid = 0.5f * (l[j] + r[j]), side = 0.5f * (l[j] - r[j]) * now;
            outL[j] += mid + side;
            outR[j] += mid - side;
        }
        now = next;
    }

private:
    float now = -1.0f, by = 1.0f;
};

} // namespace jousimies::dsp
