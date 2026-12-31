/*
  ==============================================================================
    Jousimies - Ensemble.h

    ENGINE B: triple BBD string ensemble, in the spirit of the Solina / Elka
    Synthex / ARP ensemble circuits. This is not a generic chorus:

      - Three modulated delay lines ("BBD chips") per channel.
      - Each line has its own LFO; the three LFOs are 120 degrees apart, so at
        any moment one line is rising, one falling and one turning around. Summed,
        the pitch wobble cancels out while the comb-filter pattern swirls - the
        famous "liquid" string sound.
      - Each LFO is the sum of a slow sweep (0.3 - 1.2 Hz, 1 - 4 ms deep) and a
        small fast "shimmer" component (~6 Hz), as in the original circuits.
      - BBD colour: 2-pole anti-alias filter before the delay, reconstruction
        filter after it, and a touch of soft saturation in the wet path.
      - Stereo: the right channel's three lines use LFO phases offset by 60
        degrees from the left (0/120/240 vs 60/180/300), which spreads the
        ensemble widely while staying mono compatible. Each channel delays its own
        input, so per-note panning survives the ensemble.

    Delay times are computed at control rate and interpolated per sample; reads
    use 4-point Hermite interpolation for clean, artefact-free modulation.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include <array>
#include <vector>

namespace jousimies::dsp
{

struct EnsembleParams
{
    float mix     = 0.5f;   // 0..1
    float rateHz  = 0.6f;   // 0.05 .. 1.2 (the shimmer LFO slows down with it)
    float depthMs = 2.5f;   // 1 .. 4 (peak-to-peak sweep of the slow LFO)
};

class Ensemble
{
public:
    static constexpr int kLinesPerChannel = 3;

    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;

        // Longest possible delay: base + slow depth + fast depth, plus margin.
        const float maxMs = kBaseDelayMs + 4.0f + kFastDepthMs + 2.0f;
        const int needed  = (int) std::ceil (maxMs * 0.001f * sr) + 8;
        int size = 1;
        while (size < needed) size <<= 1;
        bufferSize = size;
        mask = size - 1;

        for (auto& ch : buffers)
            ch.assign ((size_t) size, 0.0f);

        for (auto& f : preFilter)  { f.setCutoff (sr, 9000.0f); }
        for (auto& f : postFilter) { f.setCutoff (sr, 8500.0f); }

        const float controlRate = sr / (float) kControlBlock;
        mixSmoother.prepare (controlRate, 0.05f);
        rateSmoother.prepare (controlRate, 0.10f);
        depthSmoother.prepare (controlRate, 0.10f);
        mixSmoother.reset (0.5f);
        rateSmoother.reset (0.6f);
        depthSmoother.reset (2.5f);

        reset();
    }

    void reset() noexcept
    {
        for (auto& ch : buffers)
            std::fill (ch.begin(), ch.end(), 0.0f);
        for (auto& f : preFilter)  f.reset();
        for (auto& f : postFilter) f.reset();
        writePos = 0;
        slowPhase = fastPhase = 0.0f;
        primed = false;
    }

    void setParameters (const EnsembleParams& p, bool snap = false) noexcept
    {
        const float mix = clampf (p.mix, 0.0f, 1.0f);
        const float rate = clampf (p.rateHz, 0.05f, 5.0f);
        const float depth = clampf (p.depthMs, 0.0f, 4.0f);
        if (snap) { mixSmoother.reset (mix); rateSmoother.reset (rate); depthSmoother.reset (depth); }
        else      { mixSmoother.setTarget (mix); rateSmoother.setTarget (rate); depthSmoother.setTarget (depth); }
    }

    /** Processes n (<= kControlBlock) samples in place. */
    void process (float* left, float* right, int n) noexcept
    {
        const float mix   = mixSmoother.next();
        const float rate  = rateSmoother.next();
        const float depth = depthSmoother.next();

        // ---- Advance LFOs (control rate) ------------------------------------------
        const float blockSeconds = (float) n / sr;
        slowPhase += rate * blockSeconds;
        fastPhase += kFastRateHz * std::sqrt (std::min (1.0f, rate / 0.6f)) * blockSeconds;   // a slow ensemble is slow all through
        slowPhase -= std::floor (slowPhase);
        fastPhase -= std::floor (fastPhase);

        // ---- Target delay (in samples) for each of the 6 lines --------------------
        std::array<float, 2 * kLinesPerChannel> target {};
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int line = 0; line < kLinesPerChannel; ++line)
            {
                // L: 0, 120, 240 deg  |  R: 60, 180, 300 deg
                const float offset = (float) line / 3.0f + (ch == 1 ? 1.0f / 6.0f : 0.0f);
                const float slow = 0.5f * (1.0f + std::sin (kTwoPi * (slowPhase + offset)));
                const float fast = 0.5f * (1.0f + std::sin (kTwoPi * (fastPhase + offset)));
                const float ms = kBaseDelayMs + depth * slow + kFastDepthMs * fast;
                target[(size_t) (ch * kLinesPerChannel + line)] = ms * 0.001f * sr;
            }
        }

        if (! primed)
        {
            current = target;
            primed  = true;
        }

        std::array<float, 2 * kLinesPerChannel> step {};
        for (size_t i = 0; i < target.size(); ++i)
            step[i] = (target[i] - current[i]) / (float) n;

        const float dryGain = 1.0f - mix;
        const float wetGain = mix * kWetMakeup;

        // ---- Audio rate -----------------------------------------------------------
        for (int i = 0; i < n; ++i)
        {
            float* io[2] = { left + i, right + i };

            for (int ch = 0; ch < 2; ++ch)
            {
                const float dry = *io[ch];
                auto& buf = buffers[(size_t) ch];
                buf[(size_t) writePos] = preFilter[(size_t) ch].process (dry);

                float wet = 0.0f;
                for (int line = 0; line < kLinesPerChannel; ++line)
                {
                    const size_t idx = (size_t) (ch * kLinesPerChannel + line);
                    current[idx] += step[idx];
                    wet += readHermite (buf, current[idx]);
                }

                wet = postFilter[(size_t) ch].process (wet * (1.0f / kLinesPerChannel));
                wet = fastTanh (wet * kWetHeadroom) * (1.0f / kWetHeadroom);   // BBD headroom: clean at playing level, soft on extreme peaks

                *io[ch] = dry * dryGain + wet * wetGain;
            }

            writePos = (writePos + 1) & mask;
        }
    }

private:
    float readHermite (const std::vector<float>& buf, float delaySamples) const noexcept
    {
        const float readPos = (float) writePos - delaySamples;
        const float fl = std::floor (readPos);
        const float t  = readPos - fl;
        const int   i1 = (int) fl;

        const float xm1 = buf[(size_t) ((i1 - 1) & mask)];
        const float x0  = buf[(size_t) ( i1      & mask)];
        const float x1  = buf[(size_t) ((i1 + 1) & mask)];
        const float x2  = buf[(size_t) ((i1 + 2) & mask)];

        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    static constexpr float kBaseDelayMs = 1.5f;   // minimum BBD delay
    static constexpr float kFastRateHz  = 6.1f;   // shimmer LFO
    static constexpr float kFastDepthMs = 0.18f;
    // The wet path carries every note at once, so a saturation here mixes the notes
    // (intermodulation: a rough growl on chords, worst with the filter low). 0.3 keeps
    // it under -45 dB at playing level; 1.25 in 0.3.1 gave about -30 dB.
    static constexpr float kWetHeadroom = 0.3f;
    static constexpr float kWetMakeup   = 1.15f;  // the 3-line sum loses a little energy

    float sr = 48000.0f;
    std::array<std::vector<float>, 2> buffers;
    int bufferSize = 0, mask = 0, writePos = 0;

    std::array<BiquadLowpass, 2> preFilter, postFilter;
    std::array<float, 2 * kLinesPerChannel> current {};
    float slowPhase = 0.0f, fastPhase = 0.0f;
    bool primed = false;

    LinearSmoother mixSmoother, rateSmoother, depthSmoother;
};

} // namespace jousimies::dsp
