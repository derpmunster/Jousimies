/*
  ==============================================================================
    Jousimies - Formant.h

    ENGINE C (part 2): formant choir filter.

    A bank of five resonant bandpass filters per singer section, tuned to the
    formants of ten sung vowels (A E I O U, the Finnish AE OE Y, ER and a hum,
    MM). Two sections run in parallel - tenor and alto - and are weighted
    differently on the left and right channels, so the choir has two "sections"
    across the stereo field. Under the formants sits the "body": a lowpass a
    little above the first formant, lifted by the highest note that sounds, so
    the choir keeps its level along the whole keyboard.

    The vowel is a morph between two selectable vowels (e.g. A -> O): formant
    frequencies are interpolated in log-frequency, gains in dB, bandwidths
    linearly, so the morph sweeps directly between the two shapes.

    The vowel position is driven by the Vowel Morph knob, a dedicated very slow
    sine "vowel LFO" (0.05 - 0.2 Hz), the vowel envelope (the filter, volume or
    mod envelope of the notes that sound) and the mod matrix.

    Filters are TPT state-variable bandpasses (zero-delay feedback), retuned
    every control block - smooth and stable under fast modulation.

    Formant data: classic tenor / alto tables (as published in the Csound
    manual's formant appendix) for A E I O U; the other five are approximate.
    The first formant is twice as wide as the tables say (evenness from
    note to note), the upper ones 1.5 times, and lifted by what the
    saws that feed them lose above the first formant, so the vowel is what is
    heard (0.4.1).
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include <algorithm>
#include <array>

namespace jousimies::dsp
{

// New vowels only ever go at the end: presets and automation store the index.
enum class Vowel : int { A = 0, E, I, O, U, AE, OE, Y, ER, MM, count };
inline constexpr const char* kVowelNames[] = { "A", "E", "I", "O", "U", "AE", "OE", "Y", "ER", "MM" };
constexpr int kNumVowels = (int) Vowel::count;

struct FormantSet
{
    float freq[5];
    float gainDb[5];
    float bw[5];
};

namespace FormantTables
{
    // Tenor
    inline constexpr FormantSet tenor[kNumVowels] = {
        { { 650, 1080, 2650, 2900, 3250 }, { 0,  -6,  -7,  -8, -22 }, { 80, 90, 120, 130, 140 } },   // A
        { { 400, 1700, 2600, 3200, 3580 }, { 0, -14, -12, -14, -20 }, { 70, 80, 100, 120, 120 } },   // E
        { { 290, 1870, 2800, 3250, 3540 }, { 0, -15, -18, -20, -30 }, { 40, 90, 100, 120, 120 } },   // I
        { { 400,  800, 2600, 2800, 3000 }, { 0, -10, -12, -12, -26 }, { 40, 80, 100, 120, 120 } },   // O
        { { 350,  600, 2700, 2900, 3300 }, { 0, -20, -17, -14, -26 }, { 40, 60, 100, 120, 120 } },   // U
        // Added in 0.4.0 (approximate male formants; AE / OE / Y are the Finnish a-umlaut, o-umlaut and y)
        { { 660, 1720, 2410, 3300, 3750 }, { 0,  -7, -12, -18, -26 }, { 70, 90, 110, 130, 140 } },   // AE
        { { 400, 1450, 2250, 3200, 3600 }, { 0, -12, -16, -20, -28 }, { 50, 80, 100, 120, 120 } },   // OE
        { { 280, 1650, 2100, 3100, 3500 }, { 0, -16, -18, -22, -30 }, { 40, 80, 100, 120, 120 } },   // Y
        { { 490, 1350, 1690, 3200, 3600 }, { 0,  -8, -10, -22, -28 }, { 60, 80,  90, 120, 120 } },   // ER
        { { 250, 1100, 2300, 2900, 3400 }, { 0, -22, -30, -34, -40 }, { 50, 100, 120, 130, 140 } },  // MM (hum)
    };
    // Alto
    inline constexpr FormantSet alto[kNumVowels] = {
        { { 800, 1150, 2800, 3500, 4950 }, { 0,  -4, -20, -36, -60 }, { 80, 90, 120, 130, 140 } },   // A
        { { 400, 1600, 2700, 3300, 4950 }, { 0, -24, -30, -35, -60 }, { 60, 80, 120, 150, 200 } },   // E
        { { 350, 1700, 2700, 3700, 4950 }, { 0, -20, -30, -36, -60 }, { 50, 100, 120, 150, 200 } },  // I
        { { 450,  800, 2830, 3500, 4950 }, { 0,  -9, -16, -28, -55 }, { 70, 80, 100, 130, 135 } },   // O
        { { 325,  700, 2530, 3500, 4950 }, { 0, -12, -30, -40, -64 }, { 50, 60, 170, 180, 200 } },   // U
        { { 860, 2050, 2850, 3900, 4950 }, { 0,  -8, -18, -30, -50 }, { 80, 100, 120, 150, 200 } },  // AE
        { { 450, 1650, 2600, 3600, 4950 }, { 0, -14, -22, -32, -55 }, { 60, 90, 120, 150, 200 } },   // OE
        { { 300, 1900, 2500, 3600, 4950 }, { 0, -18, -24, -34, -58 }, { 50, 90, 120, 150, 200 } },   // Y
        { { 500, 1640, 1960, 3500, 4950 }, { 0, -10, -12, -30, -55 }, { 60, 90, 100, 150, 200 } },   // ER
        { { 280, 1200, 2500, 3500, 4950 }, { 0, -24, -32, -40, -60 }, { 50, 100, 130, 150, 200 } },  // MM (hum)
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

/** TPT state-variable lowpass (12 dB / octave, no resonance): the choir's body under the formants. */
class SvfLowpass
{
public:
    void reset() noexcept { ic1 = ic2 = 0.0f; }

    void set (float sampleRate, float hz) noexcept
    {
        g = std::tan (kPi * std::min (hz, sampleRate * 0.45f) / sampleRate);
        a1 = 1.0f / (1.0f + g * (g + kDamp));
        a2 = g * a1;
        a3 = g * a2;
    }

    float process (float x) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v2;
    }

private:
    static constexpr float kDamp = 1.4142135f;
    float g = 0.1f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, ic1 = 0.0f, ic2 = 0.0f;
};

struct FormantParams
{
    Vowel vowelA    = Vowel::A;
    Vowel vowelB    = Vowel::O;
    float morph     = 0.5f;    // 0 = vowel A, 1 = vowel B (already includes LFO / mod)
    float topNoteHz = 0.0f;    // the highest note that sounds now (0 = none)
    float seconds   = 0.0f;    // time since the last call (0 = jump to the new values)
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
        for (auto& f : body) f.reset();
        topPrimed = false;
    }

    /** Retunes the filter bank. Call once per control block. */
    void setParameters (const FormantParams& p) noexcept
    {
        const float t = clampf (p.morph, 0.0f, 1.0f);
        const int a = std::clamp ((int) p.vowelA, 0, kNumVowels - 1), b = std::clamp ((int) p.vowelB, 0, kNumVowels - 1);
        tune (FormantTables::tenor[a], FormantTables::tenor[b], t, tenorBank, tenorGain);
        tune (FormantTables::alto [a], FormantTables::alto [b], t, altoBank,  altoGain);

        // The body follows the first formant, so what lies under it always comes through. A note
        // above the first formant lifts it, the way a singer opens a vowel on a high note; without
        // that the closed vowels (I, U, Y, MM) faded away over the top two octaves.
        const float f1Tenor = std::exp2 (std::log2 (FormantTables::tenor[a].freq[0]) * (1.0f - t) + std::log2 (FormantTables::tenor[b].freq[0]) * t);
        const float f1Alto  = std::exp2 (std::log2 (FormantTables::alto [a].freq[0]) * (1.0f - t) + std::log2 (FormantTables::alto [b].freq[0]) * t);
        const float lift    = std::log2 (std::max (1.0f, std::min (kTopLimitHz, kTopReach * p.topNoteHz)));
        if (p.seconds <= 0.0f || ! topPrimed) topLog = lift;
        else topLog += (lift - topLog) * (1.0f - std::exp (-p.seconds / kTopSeconds));
        topPrimed = true;
        const float top = std::exp2 (topLog);
        body[0].set (sr, std::max (top, kBodyReach * (0.65f * f1Tenor + 0.35f * f1Alto)));
        body[1].set (sr, std::max (top, kBodyReach * (0.35f * f1Tenor + 0.65f * f1Alto)));
        trim = kOutputGain * dbToGain (kVowelTrimDb[a] * (1.0f - t) + kVowelTrimDb[b] * t);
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
            left[i]  = (0.65f * tl + 0.35f * al + kBodyLevel * body[0].process (xl)) * trim;
            right[i] = (0.35f * tr + 0.65f * ar + kBodyLevel * body[1].process (xr)) * trim;
        }
    }

    // A bank of bandpasses alone lets a note through only where one of its harmonics meets a
    // formant: in 0.3.1 single notes differed by up to 20 dB along the keyboard, and anything
    // above the first formant all but vanished ("choirs are much quieter than other sounds").
    // A real voice passes everything under its first formant, so the same goes here: a lowpass
    // "body" a little above the first formant sits under the formant peaks.
    // 0.4.1: the body was so strong (0.6, reaching to twice the first formant) that it filled the
    // gap between the first and second formant, and the upper formants sat 25 dB and more under
    // it: a choir preset sounded like a dark string pad. The body now stops just above the first
    // formant and the upper formants are lifted and wider, so the vowel is what is heard.
    static constexpr float kBodyLevel  = 0.2f;
    static constexpr float kBodyReach  = 1.0f;
    static constexpr float kTopReach   = 1.4f;
    static constexpr float kTopLimitHz = 2500.0f;
    static constexpr float kTopSeconds = 0.05f;
    // The first formant is wider than the tables say (evenness from note to note); the upper
    // ones carry the vowel's character.
    static constexpr float kFirstWidth = 2.0f;
    static constexpr float kBandwidth  = 1.5f;
    static constexpr float kUpperLiftMaxDb = 12.0f;    // on the second formant and up
    static constexpr float kThirdLiftMaxDb = 6.0f;    // on the third and up (they sit close together and add up)
    static constexpr float kUpperLiftSlope = 0.8f;    // half of what the saws lose
    static constexpr float kOutputGain = 1.15f;
    // The choir's level against the strings, and each vowel's own trim: measured with chords in
    // three registers so that every vowel sits about 1.5 dB above the strings (RenderTests 9b).
    static constexpr float kVowelTrimDb[kNumVowels] = { 8.6f, 2.7f, 4.2f, 3.9f, 4.5f, 10.7f, 3.7f, 3.5f, 3.7f, 3.2f };

private:
    using Bank = std::array<std::array<SvfBandpass, 5>, 2>;

    void tune (const FormantSet& a, const FormantSet& b, float t, Bank& bank, std::array<float, 5>& gains) noexcept
    {
        float firstHz = 500.0f;
        for (int f = 0; f < 5; ++f)
        {
            const float hz = std::exp2 (std::log2 (a.freq[f]) * (1.0f - t) + std::log2 (b.freq[f]) * t);
            const float db = a.gainDb[f] * (1.0f - t) + b.gainDb[f] * t;
            const float bw = (a.bw[f] * (1.0f - t) + b.bw[f] * t) * (f == 0 ? kFirstWidth : kBandwidth);
            for (auto& ch : bank)
                ch[(size_t) f].set (sr, hz, hz / bw);
            // The tables give each formant's level in the voice itself. The saws that feed the bank
            // already fall by 6 dB per octave, so without this the upper formants came out that
            // much too quiet, twice over; each one gets back what the source lost above the first.
            if (f == 0) firstHz = hz;
            const float lift = f == 0 ? 0.0f : std::min (f == 1 ? kUpperLiftMaxDb : kThirdLiftMaxDb, kUpperLiftSlope * 20.0f * std::log10 (hz / firstHz));
            gains[(size_t) f] = dbToGain (db + lift);
        }
    }

    float sr = 48000.0f, trim = 1.0f, topLog = 0.0f;
    bool  topPrimed = false;
    Bank tenorBank, altoBank;
    std::array<SvfLowpass, 2> body;
    std::array<float, 5> tenorGain {}, altoGain {};
};

} // namespace jousimies::dsp
