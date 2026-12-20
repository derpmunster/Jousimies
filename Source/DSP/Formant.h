/*
  ==============================================================================
    Jousimies - Formant.h

    ENGINE C (part 2): formant choir filter.

    A bank of five resonant bandpass filters per singer section, tuned to the
    formants of sung vowels A-E-I-O-U. Two sections run in parallel - tenor and
    alto - and are weighted differently on the left and right channels, so the
    choir has two "sections" across the stereo field.

    The vowel is a morph between two selectable vowels (e.g. A -> O): formant
    frequencies are interpolated in log-frequency, gains in dB, bandwidths
    linearly, so the morph sweeps directly between the two shapes.

    The vowel position is driven by the Vowel Morph knob, a dedicated very slow
    sine "vowel LFO" (0.05 - 0.2 Hz) and the mod matrix.

    Filters are TPT state-variable bandpasses (zero-delay feedback), retuned
    every control block - smooth and stable under fast modulation.

    Formant data: classic tenor / alto tables (as published in the Csound
    manual's formant appendix), bandwidths widened x1.4 for a softer pad sound.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include <array>

namespace jousimies::dsp
{

enum class Vowel : int { A = 0, E, I, O, U, count };

struct FormantSet
{
    float freq[5];
    float gainDb[5];
    float bw[5];
};

namespace FormantTables
{
    // Tenor
    inline constexpr FormantSet tenor[5] = {
        { { 650, 1080, 2650, 2900, 3250 }, { 0,  -6,  -7,  -8, -22 }, { 80, 90, 120, 130, 140 } },   // A
        { { 400, 1700, 2600, 3200, 3580 }, { 0, -14, -12, -14, -20 }, { 70, 80, 100, 120, 120 } },   // E
        { { 290, 1870, 2800, 3250, 3540 }, { 0, -15, -18, -20, -30 }, { 40, 90, 100, 120, 120 } },   // I
        { { 400,  800, 2600, 2800, 3000 }, { 0, -10, -12, -12, -26 }, { 40, 80, 100, 120, 120 } },   // O
        { { 350,  600, 2700, 2900, 3300 }, { 0, -20, -17, -14, -26 }, { 40, 60, 100, 120, 120 } },   // U
    };
    // Alto
    inline constexpr FormantSet alto[5] = {
        { { 800, 1150, 2800, 3500, 4950 }, { 0,  -4, -20, -36, -60 }, { 80, 90, 120, 130, 140 } },   // A
        { { 400, 1600, 2700, 3300, 4950 }, { 0, -24, -30, -35, -60 }, { 60, 80, 120, 150, 200 } },   // E
        { { 350, 1700, 2700, 3700, 4950 }, { 0, -20, -30, -36, -60 }, { 50, 100, 120, 150, 200 } },  // I
        { { 450,  800, 2830, 3500, 4950 }, { 0,  -9, -16, -28, -55 }, { 70, 80, 100, 130, 135 } },   // O
        { { 325,  700, 2530, 3500, 4950 }, { 0, -12, -30, -40, -64 }, { 50, 60, 170, 180, 200 } },   // U
    };
}

/** TPT state-variable bandpass, normalised to unity gain at the centre frequency. */
class SvfBandpass
{
public:
    void reset() noexcept { ic1 = ic2 = 0.0f; }

    void set (float sampleRate, float hz, float q) noexcept
    {
        g = std::tan (kPi * std::min (hz, sampleRate * 0.45f) / sampleRate);
        k = 1.0f / std::max (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
    }

    float process (float x) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + g * v1;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v1 * k;   // bandpass, unity peak gain
    }

private:
    float g = 0.1f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, ic1 = 0.0f, ic2 = 0.0f;
};

struct FormantParams
{
    Vowel vowelA    = Vowel::A;
    Vowel vowelB    = Vowel::O;
    float morph     = 0.5f;    // 0 = vowel A, 1 = vowel B (already includes LFO / mod)
};

class FormantFilter
{
public:
    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        reset();
    }

    void reset() noexcept
    {
        for (auto& ch : tenorBank) for (auto& f : ch) f.reset();
        for (auto& ch : altoBank)  for (auto& f : ch) f.reset();
    }

    /** Retunes the filter bank. Call once per control block. */
    void setParameters (const FormantParams& p) noexcept
    {
        const float t = clampf (p.morph, 0.0f, 1.0f);
        tune (FormantTables::tenor[(int) p.vowelA], FormantTables::tenor[(int) p.vowelB], t, tenorBank, tenorGain);
        tune (FormantTables::alto [(int) p.vowelA], FormantTables::alto [(int) p.vowelB], t, altoBank,  altoGain);
    }

    /** In-place stereo processing. Left leans tenor, right leans alto. */
    void process (float* left, float* right, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float xl = left[i], xr = right[i];
            float tl = 0, tr = 0, al = 0, ar = 0;
            for (int f = 0; f < 5; ++f)
            {
                tl += tenorBank[0][(size_t) f].process (xl) * tenorGain[(size_t) f];
                tr += tenorBank[1][(size_t) f].process (xr) * tenorGain[(size_t) f];
                al += altoBank [0][(size_t) f].process (xl) * altoGain [(size_t) f];
                ar += altoBank [1][(size_t) f].process (xr) * altoGain [(size_t) f];
            }
            left[i]  = (0.65f * tl + 0.35f * al) * kOutputGain;
            right[i] = (0.35f * tr + 0.65f * ar) * kOutputGain;
        }
    }

private:
    using Bank = std::array<std::array<SvfBandpass, 5>, 2>;

    void tune (const FormantSet& a, const FormantSet& b, float t, Bank& bank, std::array<float, 5>& gains) noexcept
    {
        for (int f = 0; f < 5; ++f)
        {
            const float hz = std::exp2 (std::log2 (a.freq[f]) * (1.0f - t) + std::log2 (b.freq[f]) * t);
            const float db = a.gainDb[f] * (1.0f - t) + b.gainDb[f] * t;
            const float bw = (a.bw[f] * (1.0f - t) + b.bw[f] * t) * 1.4f;
            for (auto& ch : bank)
                ch[(size_t) f].set (sr, hz, hz / bw);
            gains[(size_t) f] = dbToGain (db);
        }
    }

    // Narrow bandpasses pass little energy from a saw; bring the choir up to the strings' level.
    static constexpr float kOutputGain = 3.2f;

    float sr = 48000.0f;
    Bank tenorBank, altoBank;
    std::array<float, 5> tenorGain {}, altoGain {};
};

} // namespace jousimies::dsp
