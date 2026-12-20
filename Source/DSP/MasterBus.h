/*
  ==============================================================================
    Jousimies - MasterBus.h

    Master bus: gentle tape saturation -> soft limiter (-0.1 dBFS ceiling).

    Tape saturation
      Asymmetric tanh soft-clip (slight bias adds the even harmonics tape is
      known for), DC blocker, and a high-frequency softening that deepens with
      drive. Default drive is ~2.5 dB: warmth, not distortion.

    Soft limiter
      Stereo-linked, 1.5 ms look-ahead peak limiter with smooth attack and a
      150 ms release, followed by a hard safety clamp at the ceiling. The look-
      ahead adds latency, which the plugin reports to the host.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include <vector>

namespace jousimies::dsp
{

struct MasterParams
{
    float driveDb      = 2.5f;    // 0 .. 12
    float outputGainDb = 0.0f;    // -24 .. +6
    float ceilingDb    = -0.1f;
};

class TapeSaturation
{
public:
    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        for (auto& d : dc) d.prepare (sr);
        const float controlRate = sr / (float) kControlBlock;
        driveSmoother.prepare (controlRate, 0.05f);
        driveSmoother.reset (2.5f);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : dc) d.reset();
        lpL = lpR = 0.0f;
    }

    void setDrive (float db, bool snap = false) noexcept
    {
        db = clampf (db, 0.0f, 18.0f);
        if (snap) driveSmoother.reset (db); else driveSmoother.setTarget (db);
    }

    void process (float* left, float* right, int n) noexcept
    {
        const float driveDb = driveSmoother.next();
        const float g       = dbToGain (driveDb);
        const float makeup  = 1.0f / std::sqrt (g);       // keeps loudness roughly level
        const float biasOut = fastTanh (kBias);

        // Tape HF loss: ~18 kHz at 0 dB drive down to ~11 kHz at 12 dB.
        const float hfHz = 18000.0f - 580.0f * driveDb;
        const float a = 1.0f - std::exp (-kTwoPi * std::min (hfHz, sr * 0.45f) / sr);

        for (int i = 0; i < n; ++i)
        {
            float l = (fastTanh (left[i]  * g + kBias) - biasOut) * makeup;
            float r = (fastTanh (right[i] * g + kBias) - biasOut) * makeup;
            l = dc[0].process (l);
            r = dc[1].process (r);
            lpL += a * (l - lpL);
            lpR += a * (r - lpR);
            left[i]  = lpL;
            right[i] = lpR;
        }
    }

private:
    static constexpr float kBias = 0.08f;
    float sr = 48000.0f;
    DcBlocker dc[2];
    float lpL = 0.0f, lpR = 0.0f;
    LinearSmoother driveSmoother;
};

//==============================================================================
class SoftLimiter
{
public:
    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        lookahead = std::max (1, (int) std::lround (0.0015f * sr));
        delayL.assign ((size_t) lookahead + 1, 0.0f);
        delayR.assign ((size_t) lookahead + 1, 0.0f);
        gainHistory.assign ((size_t) lookahead + 1, 1.0f);
        attackCoef  = std::exp (-4.6f / (float) lookahead);   // ~99% of the way within the look-ahead
        releaseCoef = std::exp (-1.0f / (0.150f * sr));
        reset();
    }

    void reset() noexcept
    {
        std::fill (delayL.begin(), delayL.end(), 0.0f);
        std::fill (delayR.begin(), delayR.end(), 0.0f);
        std::fill (gainHistory.begin(), gainHistory.end(), 1.0f);
        pos = 0;
        gain = 1.0f;
    }

    int getLatencySamples() const noexcept { return lookahead; }

    void process (float* left, float* right, int n, float ceilingDb) noexcept
    {
        const float ceiling = dbToGain (ceilingDb);
        const size_t len = delayL.size();

        for (int i = 0; i < n; ++i)
        {
            const float peak = std::max (std::abs (left[i]), std::abs (right[i]));
            const float required = peak > ceiling ? ceiling / peak : 1.0f;

            gainHistory[pos] = required;
            delayL[pos] = left[i];
            delayR[pos] = right[i];

            // Minimum gain needed anywhere in the look-ahead window.
            float target = 1.0f;
            for (float gh : gainHistory)
                target = std::min (target, gh);

            const float coef = target < gain ? attackCoef : releaseCoef;
            gain = target + coef * (gain - target);

            const size_t readPos = (pos + 1) % len;   // oldest sample = lookahead samples ago
            left[i]  = clampf (delayL[readPos] * gain, -ceiling, ceiling);
            right[i] = clampf (delayR[readPos] * gain, -ceiling, ceiling);

            pos = readPos;
        }
    }

private:
    float sr = 48000.0f;
    int lookahead = 72;
    std::vector<float> delayL, delayR, gainHistory;
    size_t pos = 0;
    float gain = 1.0f, attackCoef = 0.9f, releaseCoef = 0.9999f;
};

} // namespace jousimies::dsp
