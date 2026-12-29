/*
  ==============================================================================
    Jousimies - Hits.h

    What makes a hit of one key: a chord under it, a note that plays to its end by
    itself, and the hall that rings after it. At nothing (one note, no one shot,
    no tail) there is no trace of any of it.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace jousimies::dsp
{

/** What one key plays. New ones only at the end: songs store them by number. */
enum class HitChord { one = 0, octaves, fifth, minor, major, cluster, count };
inline constexpr const char* kHitChordNames[(int) HitChord::count] = { "One note", "Octaves", "Open fifth", "Minor", "Major", "Cluster" };

struct HitParams
{
    int   chord   = 0;            // HitChord
    bool  oneShot = false;        // the key only strikes: when the note ends is settled by Attack and Decay
    float tail    = 0.0f;         // 0..1: how long the hall rings
};

/** The notes of a chord as a score has them, each for the players who sit at that height: the root doubled below, the fifth in the
    middle, the third on top, where it is heard and does not growl. */
struct HitVoicing
{
    static constexpr int kMost = 6;
    int  many = 1, semis[kMost] = {};
    /** So loud is each of them that the whole is not far louder than one note. */
    float level() const noexcept { return many > 1 ? 1.25f / std::sqrt ((float) many) : 1.0f; }

    static HitVoicing of (int chord) noexcept
    {
        switch ((HitChord) chord)
        {
            case HitChord::octaves: return { 3, { 0, -12, 12 } };
            case HitChord::fifth:   return { 4, { 0, -12, 7, 12 } };
            case HitChord::minor:   return { 5, { 0, -12, 7, 12, 15 } };
            case HitChord::major:   return { 5, { 0, -12, 7, 12, 16 } };
            case HitChord::cluster: return { 6, { 0, -12, 1, 6, 13, 14 } };
            default:                return {};
        }
    }
};

/** The hall behind a hit: a few walls first, then eight ways round that lose their treble as they go. */
class HitHall
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < kLines; ++i) lines[(size_t) i].assign ((size_t) (kMs[i] * 0.001f * sr) + 1, 0.0f);
        for (int i = 0; i < kSpreads; ++i) for (auto& s : spreads) s[(size_t) i].assign ((size_t) (kSpreadMs[i] * 0.001f * sr) + 1, 0.0f);
        for (auto& w : walls) w.assign ((size_t) (0.12f * sr) + 1, 0.0f);
        reset();
    }

    void reset() noexcept
    {
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& side : spreads) for (auto& s : side) std::fill (s.begin(), s.end(), 0.0f);
        for (auto& w : walls) std::fill (w.begin(), w.end(), 0.0f);
        at.fill (0); spreadAt = {}; wallAt = 0;
        dull.fill (0.0f); lowCut[0] = lowCut[1] = 0.0f;
        now = 0.0f; rests = true;
    }

    bool isResting() const noexcept { return rests; }

    void process (float tail, float* left, float* right, int n) noexcept
    {
        tail = clampf (tail, 0.0f, 1.0f);
        if (rests && tail <= 0.0f) return;
        rests = false;
        const float seconds = 0.7f * std::exp2 (3.0f * std::max (tail, 0.05f)), wanted = tail <= 0.0f ? 0.0f : 0.10f + 0.34f * tail;
        const float nearer = 1.0f - std::exp (-1.0f / (0.05f * sr)), cut = 1.0f - std::exp (-kTwoPi * 110.0f / sr), treble = 1.0f - std::exp (-kTwoPi * (6200.0f - 2400.0f * tail) / sr);
        float gives[kLines];
        for (int i = 0; i < kLines; ++i) gives[i] = std::pow (0.001f, (float) lines[(size_t) i].size() / (seconds * sr));
        for (int j = 0; j < n; ++j)
        {
            now += nearer * (wanted - now);
            const float in[2] = { left[j], right[j] };
            float x[2], early[2] = {};
            for (int s = 0; s < 2; ++s)
            {
                lowCut[s] += cut * (in[s] - lowCut[s]);
                auto& w = walls[(size_t) s];
                w[(size_t) wallAt] = in[s] - lowCut[s];
                const int size = (int) w.size();
                const auto from = [&] (const std::vector<float>& v, float ms) { int k = wallAt - (int) (ms * 0.001f * sr); return v[(size_t) (k < 0 ? k + size : k)]; };
                early[s] = 0.42f * from (w, s == 0 ? 19.1f : 21.7f) + 0.33f * from (walls[(size_t) (1 - s)], s == 0 ? 31.3f : 28.9f) - 0.28f * from (w, s == 0 ? 43.7f : 47.3f) + 0.22f * from (walls[(size_t) (1 - s)], s == 0 ? 61.9f : 58.1f);
                x[s] = from (w, 26.0f);
                for (int i = 0; i < kSpreads; ++i)
                {
                    auto& d = spreads[(size_t) s][(size_t) i];
                    auto& k = spreadAt[(size_t) s][(size_t) i];
                    const float was = d[(size_t) k], y = was - 0.62f * x[s];
                    d[(size_t) k] = x[s] + 0.62f * y;
                    if (++k >= (int) d.size()) k = 0;
                    x[s] = y;
                }
            }
            if (++wallAt >= (int) walls[0].size()) wallAt = 0;
            float out[kLines], sum = 0.0f;
            for (int i = 0; i < kLines; ++i)
            {
                dull[(size_t) i] += treble * (lines[(size_t) i][(size_t) at[(size_t) i]] - dull[(size_t) i]);
                sum += out[i] = dull[(size_t) i] * gives[i];
            }
            sum *= 2.0f / (float) kLines;
            for (int i = 0; i < kLines; ++i)
            {
                auto& l = lines[(size_t) i];
                l[(size_t) at[(size_t) i]] = out[i] - sum + x[i & 1] * 0.35f + 1.0e-18f;
                if (++at[(size_t) i] >= (int) l.size()) at[(size_t) i] = 0;
            }
            left[j]  += now * (early[0] + 0.9f * (out[0] - out[2] + out[4] - out[6] + 0.4f * (out[1] - out[5])));
            right[j] += now * (early[1] + 0.9f * (out[1] - out[3] + out[5] - out[7] + 0.4f * (out[2] - out[6])));
        }
        if (tail <= 0.0f && now < 1.0e-5f) reset();
    }

private:
    static constexpr int   kLines = 8, kSpreads = 3;
    static constexpr float kMs[kLines] = { 41.3f, 47.9f, 55.1f, 61.7f, 69.1f, 77.3f, 85.9f, 94.7f }, kSpreadMs[kSpreads] = { 5.3f, 8.9f, 13.7f };
    float sr = 48000.0f, now = 0.0f, lowCut[2] = {};
    bool  rests = true;
    std::array<std::vector<float>, kLines> lines;
    std::array<int, kLines> at {};
    std::array<float, kLines> dull {};
    std::array<std::array<std::vector<float>, kSpreads>, 2> spreads;
    std::array<std::array<int, kSpreads>, 2> spreadAt {};
    std::array<std::vector<float>, 2> walls;
    int   wallAt = 0;
};

} // namespace jousimies::dsp
