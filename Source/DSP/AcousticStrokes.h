/*
  ==============================================================================
    Jousimies - AcousticStrokes.h

    THE SHORT STROKES of the Acoustic engine: a finger that plucks, a bow that
    bites, bounces or shakes, the wood of the bow that strikes.

    A held note is a wave that a bow keeps going, and Acoustic.h plays it as one.
    A short stroke is the other half of string playing: something is done TO a
    string, and what the ear then follows is what the string and its box make of
    it by themselves. So here every player has

      a STRING that rings by itself (StrokeString): a line one wave long for each
          of its two directions of swing. Across the top of the box the bridge
          gives way and the note is loud and soon gone; along it the bridge is
          stiff and the note is faint and lasts. Together they fall fast and then
          slowly, as every plucked note does. The overtones die the sooner the
          higher they are, and thick strings are stiff: their overtones lie a
          little sharp and arrive first, which is the twang of a low string,
      a STROKE that sets it going (ShortStroke): the flesh of a finger that
          slips off, hair that catches the string, scratches for some hundredths
          of a second and then drives it evenly, a bow that leaves the string to
          itself or lies on it until it is still, a stick that strikes it,
      and under all of them a wooden BOX that can be knocked (StrokeBodies): 48
          resonances a side for every instrument. The low ones ring for up to a
          third of a second and are the knock of a cello's front; the many high
          ones are gone in some thousandths of a second and are the wood in
          every start. The sudden end of a finger's pull and the landing of a
          bow shake the box as well as the string does.
      A STAGE of its own (StrokeStage) answers with many small reflections: a
          short sound shows the room it is played in, and four of them are heard
          one by one.

    The figures were set by measuring recordings of single notes (how fast every
    overtone falls, where the boxes ring, how a bouncing bow starts and stops).
    None of those recordings is in here: strings, boxes and rooms are all worked
    out from the numbers below, and the boxes are typical ones, not a copy of any.
  ==============================================================================
*/
#pragma once

#include "AcousticStrokeTrims.h"
#include "DspUtils.h"
#include <array>
#include <complex>
#include <vector>

namespace jousimies::dsp
{

/** One stereo bus per instrument family for one control block, for short strokes only: the pull of
    the strings on the bridge, and what else shakes it. */
struct StrokeBus
{
    static constexpr int kFamilies = 4;   // 0 basses, 1 cellos, 2 violas, 3 violins

    void begin() noexcept { for (auto& u : used) u = false; }

    /** Clears a family's bus the first time a note asks for it in a block. */
    void open (int family) noexcept
    {
        if (used[family]) return;
        std::fill (l[family], l[family] + kControlBlock, 0.0f);
        std::fill (r[family], r[family] + kControlBlock, 0.0f);
        std::fill (airL[family], airL[family] + kControlBlock, 0.0f);
        std::fill (airR[family], airR[family] + kControlBlock, 0.0f);
        used[family] = true;
    }

    float l[kFamilies][kControlBlock], r[kFamilies][kControlBlock];
    float airL[kFamilies][kControlBlock], airR[kFamilies][kControlBlock];     // skin and hair, heard past the box
    bool  used[kFamilies] = { false, false, false, false };
};

//==============================================================================
/** The boxes as a short stroke hears them: for each family a left and a right one, each a bank of 48
    resonances side by side.

    The first 24 of every instrument have their places written down: the air inside, the first
    bendings of front and back, and so on up to where the resonances stand too close to count. The
    others go on from there, a little unevenly, up to the top. What each of them gives is worked out
    (once, see book) so that all together follow the loudness that is asked for in every third of an
    octave (colour): the measured balance of plucked notes. Neighbours pull now the one way, now the
    other, so between two peaks there is sometimes a valley and sometimes a bridge, as on a real box.

    The two sides are the same instrument a few per cent smaller and larger, as in AcousticBodies. */
class StrokeBodies
{
public:
    static constexpr int kFamilies = StrokeBus::kFamilies;
    static constexpr int kByHand = 24, kModes = 48, kThirds = 25;

    /** How the boxes are set, once per control block (as AcousticBodies::Setting says it). */
    struct Setting
    {
        float size   = 0.0f;     // -1 smaller .. +1 larger instruments
        float mute   = 0.0f;     // 0..1, the mute on the bridge
        float bright = 0.0f;     // the violins: 0 the full box .. 1 the bright one
    };

    struct Mode { float hz = 100.0f, gain = 0.0f, q = 10.0f; };
    using Modes = std::array<Mode, (size_t) kModes>;

    /** The middle of a third of an octave: 0 is 35 Hz, 24 is 9 kHz. */
    static float thirdHz (int third) noexcept { return 35.076955f * std::exp2 ((float) third * (1.0f / 3.0f)); }

    /** What a box does to one frequency, as a complex gain: the wave's height and its delay (the usual size). side: 0 left, 1 right. */
    static std::complex<float> boxGain (int family, int side, float hz) noexcept
    {
        const int f = std::clamp (family, 0, kFamilies - 1);
        return response (book()[(size_t) f], f, hz, side);
    }

    /** How loud the two boxes of a family give out one frequency (their usual size). */
    static float responseDb (int family, float hz) noexcept
    {
        return 10.0f * std::log10 (std::max (1.0e-12f, power (std::clamp (family, 0, kFamilies - 1), hz)));
    }

    //==============================================================================
    /** How loud a note comes out of each box, in dB: a pluck in its first moments, a stroke of the
        bow while it lasts. A box makes some notes much louder than their neighbours; the players
        even most of that out, and so does AcousticNote. */
    struct NoteLevels
    {
        static constexpr int kLowNote = 12, kHighNote = 108, kPerSemitone = 2, kSize = (kHighNote - kLowNote) * kPerSemitone + 1;
        static constexpr int kShares = 6;
        float bowed[kFamilies][kSize], plucked[kFamilies][kSize], meanBowed[kFamilies], meanPlucked[kFamilies];
        float share[kFamilies][kHighNote - kLowNote + 1][kShares];
        /** How much of a note's loudness lies in each of its first overtones, at that pitch (together: 1). */
        const float* shares (int family, float pitch) const noexcept { return share[family][std::clamp ((int) std::lround (pitch) - kLowNote, 0, kHighNote - kLowNote)]; }

        /** The gain that brings a note to the common level: all of what the box does on average, kEvenOut of
            what it does to this note more or less than to the others, and what is then still missing
            (AcousticStrokeTrims.h). kind: 0 bowed, 1 plucked, 2 struck with the wood. */
        float gainFor (int family, float pitch, int kind) const noexcept
        {
            const auto* t    = kind > 0 ? plucked[family] : bowed[family];
            const float mean = kind > 0 ? meanPlucked[family] : meanBowed[family];
            const float note = clampf (0.5f * (pitch - StrokeTrims::kFrom[family]), 0.0f, (float) StrokeTrims::kNotes - 1.001f);
            const auto& trim = StrokeTrims::kDb[kind][family];
            const float rest = trim[(int) note] + (trim[(int) note + 1] - trim[(int) note]) * (note - std::floor (note));
            const float x = clampf ((pitch - (float) kLowNote) * (float) kPerSemitone, 0.0f, (float) (kSize - 1) - 0.001f);
            const int   i = (int) x;
            const float own = t[i] + (t[i + 1] - t[i]) * (x - (float) i) - mean;
            return dbToGain (rest - mean - kEvenOut * own);
        }
    };
    static constexpr float kEvenOut = 0.8f;

    /** Both are worked out once, the first time they are asked for (prepare asks, so never while playing). */
    static const std::array<Modes, (size_t) kFamilies>& book() noexcept { static const auto made = makeBook(); return made; }
    static const NoteLevels& noteLevels() noexcept { static const auto made = makeNoteLevels(); return made; }

    //==============================================================================
    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        lastSize = lastMute = lastBright = 1.0e9f;
        tailBlocks = (int) (1.0f * sr / (float) kControlBlock);      // (the longest resonance is 60 dB down after a third of a second)
        (void) noteLevels();
        reset();
    }

    void reset() noexcept
    {
        for (auto& family : bank) for (auto& side : family) side.clear();
        for (auto& t : tail) t = 0;
    }

    /** Puts every family's bus through its two boxes and adds the result into outL / outR. */
    void process (const StrokeBus& bus, const Setting& set, float* outL, float* outR, int n) noexcept
    {
        if (std::abs (set.size - lastSize) > 1.0e-4f || std::abs (set.mute - lastMute) > 1.0e-4f || std::abs (set.bright - lastBright) > 1.0e-4f)
        {
            lastSize = set.size; lastMute = set.mute; lastBright = set.bright;
            for (auto& d : dirty) d = true;
        }
        static constexpr float silence[kControlBlock] = {};
        for (int f = 0; f < kFamilies; ++f)
        {
            if (bus.used[f]) tail[f] = tailBlocks;
            else if (tail[f] == 0) continue;
            else if (--tail[f] == 0) { for (auto& side : bank[f]) side.clear(); continue; }
            if (dirty[f]) { tune (f); dirty[f] = false; }
            for (int side = 0; side < 2; ++side)
            {
                float* out = side == 0 ? outL : outR;
                bank[f][side].process (bus.used[f] ? (side == 0 ? bus.l[f] : bus.r[f]) : silence, out, n);
                if (bus.used[f])
                {
                    const float* air = side == 0 ? bus.airL[f] : bus.airR[f];
                    for (int j = 0; j < n; ++j) out[j] += kAir[f] * airGain * air[j];
                }
            }
        }
    }

private:
    /** An instrument's box. hz: the resonances whose places are known; topHz: where the rest of them end.
        qLow and qHigh: how long the lowest and the highest ring (60 dB down after 2.2 q / hz seconds).
        lowCutHz: a box gives out little under its air resonance. direct, directFrom and directTo: what the
        bridge gives out by itself between those two frequencies, before any resonance has got going: the
        first thousandths of a second of every stroke. colour: how loud the resonances are in every third of
        an octave from 35 Hz on, in dB. */
    struct Shape { float hz[kByHand]; float topHz, qLow, qHigh, lowCutHz, direct, directFrom, directTo; float colour[kThirds]; };

    static constexpr Shape kShapes[kFamilies] = {
        // basses: the air near 62 Hz, the front near 103 Hz
        { { 62.0f, 84.0f, 103.0f, 129.0f, 160.0f, 192.0f, 234.0f, 276.0f, 318.0f, 363.0f, 411.0f, 462.0f,
            517.0f, 577.0f, 643.0f, 716.0f, 797.0f, 887.0f, 987.0f, 1098.0f, 1221.0f, 1358.0f, 1511.0f, 1681.0f }, 5200.0f, 7.0f, 20.0f, 36.0f, 0.8f, 80.0f, 700.0f,
          { -10.0f, -2.0f, 9.0f, 15.0f, 19.1f, 20.1f, 16.2f, 15.3f, 11.4f, 5.6f, 5.9f, 6.4f, 2.1f, 0.9f, 0.9f, 0.2f, -0.5f, 0.9f, -0.7f, -0.4f, -0.2f, -0.2f, -2.4f, -5.9f, -11.4f } },
        // cellos: the air near 95 Hz, front and back near 183 Hz
        { { 95.0f, 131.0f, 183.0f, 206.0f, 236.0f, 292.0f, 344.0f, 385.0f, 421.0f, 470.0f, 505.0f, 545.0f,
            610.0f, 688.0f, 770.0f, 862.0f, 960.0f, 1066.0f, 1182.0f, 1310.0f, 1450.0f, 1605.0f, 1775.0f, 1965.0f }, 6500.0f, 13.0f, 24.0f, 62.0f, 1.0f, 200.0f, 1100.0f,
          { -40.0f, -34.0f, -28.0f, -16.0f, -5.0f, -2.0f, -1.0f, 4.0f, 2.1f, -0.9f, 2.2f, 4.3f, -0.5f, 0.7f, 3.0f, 0.5f, 1.1f, 2.8f, 0.7f, -3.4f, -7.4f, -10.5f, -12.6f, -15.9f, -21.3f } },
        // violas: the air near 224 Hz, front and back near 350 and 450 Hz
        { { 224.0f, 262.0f, 350.0f, 396.0f, 450.0f, 519.0f, 600.0f, 651.0f, 690.0f, 760.0f, 860.0f, 960.0f,
            1040.0f, 1100.0f, 1190.0f, 1300.0f, 1424.0f, 1556.0f, 1700.0f, 1860.0f, 2034.0f, 2224.0f, 2432.0f, 2660.0f }, 8000.0f, 10.0f, 20.0f, 150.0f, 1.2f, 400.0f, 1500.0f,
          { -60.0f, -60.0f, -60.0f, -50.0f, -44.0f, -40.0f, -32.0f, -17.0f, -2.9f, -0.9f, 4.1f, 3.2f, -0.7f, 3.5f, 3.8f, -0.9f, 0.6f, 0.3f, -3.9f, -8.0f, -11.1f, -14.1f, -17.1f, -20.3f, -25.5f } },
        // violins: the air near 278 Hz, front and back near 458 and 560 Hz
        { { 278.0f, 405.0f, 458.0f, 560.0f, 640.0f, 705.0f, 790.0f, 870.0f, 950.0f, 1050.0f, 1130.0f, 1225.0f,
            1320.0f, 1425.0f, 1530.0f, 1660.0f, 1794.0f, 1940.0f, 2098.0f, 2270.0f, 2455.0f, 2655.0f, 2870.0f, 3100.0f }, 9500.0f, 11.0f, 20.0f, 190.0f, 1.3f, 450.0f, 2500.0f,
          { -60.0f, -60.0f, -60.0f, -60.0f, -60.0f, -50.0f, -40.0f, -28.0f, -13.0f, 0.0f, 4.0f, 7.0f, 5.0f, -1.0f, 1.1f, -0.9f, 0.2f, -1.8f, -2.6f, -3.5f, -6.2f, -8.9f, -12.6f, -17.2f, -22.7f } },
    };
    // The mute sits on the bridge: from here up it takes the most. And how much of skin and hair is heard past the box.
    static constexpr float kMuteHz[kFamilies] = { 700.0f, 1000.0f, 1500.0f, 2000.0f };
    static constexpr float kAir[kFamilies]    = { 0.008f, 0.02f, 0.02f, 0.1f };

    /** No two resonances are placed as a rule would have it. */
    static float own (int i) noexcept
    {
        constexpr float v[16] = { 0.31f, -0.72f, 0.94f, -0.18f, -0.55f, 0.66f, 0.07f, -0.91f, 0.48f, -0.33f, 0.83f, -0.62f, 0.15f, 0.72f, -0.86f, -0.05f };
        return v[(size_t) i & 15];
    }

    static float colourDb (const Shape& s, float hz) noexcept
    {
        const float x = clampf (std::log2 (hz / thirdHz (0)) * 3.0f, 0.0f, (float) kThirds - 1.001f);
        const int   i = (int) x;
        return s.colour[i] + (s.colour[i + 1] - s.colour[i]) * (x - (float) i);
    }

    /** Where a side has a resonance, against the book: one box a little smaller, one a little larger, and no two quite alike. */
    static float moved (int family, int side, int mode) noexcept { return (side == 0 ? 0.985f : 1.017f) * (1.0f + 0.008f * own (mode * 3 + side * 5 + family)); }

    /** What a box does to one frequency. side: 0 left, 1 right, -1 the box as the book has it, resonances alone. */
    static std::complex<float> response (const Modes& modes, int family, float hz, int side) noexcept
    {
        const auto& shape = kShapes[(size_t) family];
        std::complex<float> h (0.0f, 0.0f);
        for (int i = 0; i < kModes; ++i)
        {
            const auto& m = modes[(size_t) i];
            const float at = side < 0 ? m.hz : m.hz * moved (family, side, i);
            h += m.gain / std::complex<float> (1.0f, m.q * (hz / at - at / hz));
        }
        const std::complex<float> s (0.0f, hz / shape.lowCutHz);
        if (side >= 0)
        {
            const std::complex<float> under = 1.0f / std::complex<float> (1.0f, hz / shape.directTo);
            h += shape.direct * under * (1.0f - 1.0f / std::complex<float> (1.0f, hz / shape.directFrom));
        }
        return h * (s * s / (s * s + kSqrt2 * s + 1.0f));
    }
    static float power (int family, float hz) noexcept
    {
        return 0.5f * (std::norm (response (book()[(size_t) family], family, hz, 0)) + std::norm (response (book()[(size_t) family], family, hz, 1)));
    }

    static std::array<Modes, (size_t) kFamilies> makeBook() noexcept
    {
        std::array<Modes, (size_t) kFamilies> all;
        for (int f = 0; f < kFamilies; ++f)
        {
            const auto& s = kShapes[f];
            auto& modes = all[(size_t) f];
            const float last  = s.hz[kByHand - 1], ratio = std::pow (s.topHz / last, 1.0f / (float) (kModes - kByHand));
            const float slope = std::log (s.qHigh / s.qLow) / std::log (s.topHz / s.hz[0]);
            for (int i = 0; i < kModes; ++i)
            {
                auto& m = modes[(size_t) i];
                m.hz = i < kByHand ? s.hz[i] : last * std::pow (ratio, (float) (i - kByHand + 1) + 0.35f * own (i * 5 + f * 3));
                m.q  = s.qLow * std::pow (m.hz / s.hz[0], slope);
                const bool pulls = ((0xB4D2695Au >> ((i + f * 7) % 31)) & 1u) != 0;
                m.gain = (pulls ? 1.0f : -1.0f) * dbToGain (colourDb (s, m.hz));
            }
            // (each resonance is made louder or softer until the third of an octave around it is as loud as asked)
            for (int round = 0; round < 6; ++round)
                for (auto& m : modes)
                {
                    float is = 0.0f, wanted = 0.0f;
                    for (int j = -6; j <= 6; ++j)
                    {
                        const float hz = m.hz * std::exp2 ((float) j * (1.0f / 36.0f));
                        is     += std::norm (response (modes, f, hz, -1));
                        wanted += dbToGain (2.0f * colourDb (s, hz));
                    }
                    m.gain *= clampf (std::pow (wanted / std::max (1.0e-12f, is), 0.35f), 0.4f, 2.5f);
                }
        }
        return all;
    }

    static NoteLevels makeNoteLevels() noexcept
    {
        // (the power a box lets through, along a fine scale of frequencies: a note then only has to look up its overtones)
        constexpr int kSteps = 48, kOctaves = 10;
        NoteLevels t {};
        std::vector<float> lets ((size_t) (kSteps * kOctaves) + 2);
        constexpr float kLowHz = 14.0f, kLowest[kFamilies] = { 28.0f, 36.0f, 48.0f, 55.0f }, kHighest[kFamilies] = { 60.0f, 76.0f, 88.0f, 100.0f };
        constexpr float kFinger[kFamilies] = { 700.0f, 1500.0f, 1800.0f, 5000.0f };
        for (int f = 0; f < kFamilies; ++f)
        {
            for (size_t i = 0; i < lets.size(); ++i) lets[i] = power (f, kLowHz * std::exp2 ((float) i / (float) kSteps));
            float sums[2] = { 0.0f, 0.0f };
            int   count = 0;
            for (int i = 0; i < NoteLevels::kSize; ++i)
            {
                const float pitch = (float) NoteLevels::kLowNote + (float) i / (float) NoteLevels::kPerSemitone, f0 = midiNoteToHz (pitch);
                float bowed = 0.0f, plucked = 0.0f, first[NoteLevels::kShares] = {}, all = 1.0e-12f;
                for (int k = 1; k <= 60 && (float) k * f0 < 9000.0f; ++k)
                {
                    const float hz = (float) k * f0, x = std::log2 (hz / kLowHz) * (float) kSteps;
                    const auto  at = (size_t) std::max (0.0f, x);
                    const float through = lets[at] + (lets[at + 1] - lets[at]) * clampf (x - (float) at, 0.0f, 1.0f), one = 1.0f / (float) (k * k);
                    const float finger = hz / kFinger[f], sine = std::sin (kPi * 0.27f * (float) k);
                    if (k <= NoteLevels::kShares) all += first[k - 1] = through * one;
                    bowed   += through * one / (1.0f + hz * hz * (1.0f / 3.6e7f));
                    plucked += through * one * sine * sine * 1.6f / ((1.0f + finger * finger) * (1.0f + 0.0006f * hz));      // (what is high is soon gone)
                }
                if (i % NoteLevels::kPerSemitone == 0) for (int k = 0; k < NoteLevels::kShares; ++k) t.share[f][i / NoteLevels::kPerSemitone][k] = first[k] / all;
                t.bowed[f][i]   = 10.0f * std::log10 (bowed + 1.0e-9f);
                t.plucked[f][i] = 10.0f * std::log10 (plucked + 1.0e-9f);
                if (pitch >= kLowest[f] && pitch <= kHighest[f]) { sums[0] += t.bowed[f][i]; sums[1] += t.plucked[f][i]; ++count; }
            }
            t.meanBowed[f]   = sums[0] / (float) count;
            t.meanPlucked[f] = sums[1] / (float) count;
        }
        return t;
    }

    /** One box: its resonances, each a point that turns and falls in. (They stand in rows of eight, so
        that a processor can move several at once.) */
    struct Bank
    {
        static constexpr int kRow = 8;
        float turnC[kModes] = {}, turnS[kModes] = {}, gain[kModes] = {}, x[kModes] = {}, y[kModes] = {};
        float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, z1 = 0.0f, z2 = 0.0f, near[2] = { 0.0f, 0.0f }, nearA = 1.0f, nearB = 0.0f, direct = 0.0f;

        void clear() noexcept
        {
            std::fill (x, x + kModes, 0.0f);
            std::fill (y, y + kModes, 0.0f);
            z1 = z2 = near[0] = near[1] = 0.0f;
        }

        void process (const float* in, float* out, int n) noexcept
        {
            for (int j = 0; j < n; ++j)
            {
                const float v3 = in[j] - z2, v1 = a1 * z1 + a2 * v3, v2 = z2 + a2 * z1 + a3 * v3;
                z1 = 2.0f * v1 - z1;
                z2 = 2.0f * v2 - z2;
                const float pull = in[j] - kSqrt2 * v1 - v2;             // (nothing under the air resonance)
                near[0] += nearA * (pull - near[0]);
                near[1] += nearB * (near[0] - near[1]);
                float sum[kRow] = {};
                for (int row = 0; row < kModes; row += kRow)
                    for (int k = 0; k < kRow; ++k)
                    {
                        const int i = row + k;
                        const float to = turnC[i] * x[i] - turnS[i] * y[i] + gain[i] * pull;
                        y[i] = turnS[i] * x[i] + turnC[i] * y[i];
                        x[i] = to;
                        sum[k] += to;
                    }
                out[j] += (sum[0] + sum[1] + sum[2] + sum[3]) + (sum[4] + sum[5] + sum[6] + sum[7]) + direct * (near[0] - near[1]);
            }
            // (a box that rings out must end at nothing: numbers too small to hear cost a lot to add up)
            for (int i = 0; i < kModes; ++i)
            {
                if (std::abs (x[i]) < 1.0e-15f) x[i] = 0.0f;
                if (std::abs (y[i]) < 1.0e-15f) y[i] = 0.0f;
            }
            if (std::abs (z1) < 1.0e-15f) z1 = 0.0f;
            if (std::abs (z2) < 1.0e-15f) z2 = 0.0f;
        }
    };

    void tune (int f) noexcept
    {
        const auto& modes = book()[(size_t) f];
        const float mute = clampf (lastMute, 0.0f, 1.0f), bright = f == kFamilies - 1 ? clampf (lastBright, 0.0f, 1.0f) : 0.0f;
        airGain = dbToGain (-9.0f * mute);
        for (int side = 0; side < 2; ++side)
        {
            auto& b = bank[f][side];
            const float size = std::exp2 (-clampf (lastSize, -1.0f, 1.0f) * 0.263f), scale = size * (side == 0 ? 0.985f : 1.017f);
            for (int i = 0; i < kModes; ++i)
            {
                const auto& m = modes[(size_t) i];
                const float w = kTwoPi * std::min (m.hz * size * moved (f, side, i), 0.45f * sr) / sr;
                const float r  = std::exp (-0.5f * w / m.q);
                // (muted: up to 14 dB less at the top, 2 dB less at the bottom. The bright violin: 3 dB less around 1 kHz and up to 4 dB more from 2.5 kHz on)
                const float over = clampf (std::log2 (m.hz / kMuteHz[f]) + 0.5f, 0.0f, 1.0f), middle = std::log2 (m.hz * 0.001f) * 1.6f, high = clampf (std::log2 (m.hz * (1.0f / 1800.0f)) * 2.0f, 0.0f, 1.0f);
                const float db   = -(2.0f + 12.0f * over) * mute + bright * (4.0f * high - 3.0f * std::exp (-middle * middle));
                b.turnC[i] = r * std::cos (w);
                b.turnS[i] = r * std::sin (w);
                b.gain[i]  = 2.0f * (1.0f - r) * m.gain * (db != 0.0f ? dbToGain (db) : 1.0f);
            }
            const float g = std::tan (kPi * kShapes[f].lowCutHz * scale / sr);
            b.a1 = 1.0f / (1.0f + g * (g + kSqrt2));
            b.a2 = g * b.a1;
            b.a3 = g * b.a2;
            b.direct = kShapes[f].direct * (mute > 0.0f ? dbToGain (-5.0f * mute) : 1.0f);
            b.nearA  = 1.0f - std::exp (-kTwoPi * kShapes[f].directTo * scale / sr);
            b.nearB  = 1.0f - std::exp (-kTwoPi * kShapes[f].directFrom * scale / sr);
        }
    }

    static constexpr float kSqrt2 = 1.41421356f;

    Bank  bank[kFamilies][2];
    int   tail[kFamilies] = { 0, 0, 0, 0 }, tailBlocks = 3000;
    bool  dirty[kFamilies] = { true, true, true, true };
    float sr = 48000.0f, lastSize = 1.0e9f, lastMute = 1.0e9f, lastBright = 1.0e9f, airGain = 1.0f;
};

//==============================================================================
/** The stage around a short stroke: twelve reflections a side in the first 70 ms, close together and
    uneven, half of them from the other side, the later the softer and the duller. Too early and too
    many to be heard one by one: they are the difference between a string and a string in a room.
    One for all notes. */
class StrokeStage
{
public:
    static constexpr int kTaps = 12;

    void prepare (float sampleRate)
    {
        size_t size = 1;
        while ((float) size < sampleRate * 0.08f) size <<= 1;
        for (auto& b : buffer) b.assign (size, 0.0f);
        for (auto& b : dull)   b.assign (size, 0.0f);
        mask   = size - 1;
        duller = 1.0f - std::exp (-kTwoPi * 3200.0f / sampleRate);
        lowCut = 1.0f - std::exp (-kTwoPi * 22.0f / sampleRate);
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < kTaps; ++i) tap[side][i] = (size_t) (sampleRate * 0.001f * kMs[side][i]);
        reset();
    }

    void reset() noexcept
    {
        for (auto& b : buffer) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : dull)   std::fill (b.begin(), b.end(), 0.0f);
        for (auto& v : soft) v = 0.0f;
        for (auto& v : low)  v = 0.0f;
        at = 0;
    }

    void process (float* l, float* r, int n) noexcept
    {
        float* io[2] = { l, r };
        for (int j = 0; j < n; ++j)
        {
            for (int c = 0; c < 2; ++c)
            {
                low[c] += lowCut * (io[c][j] - low[c]);
                io[c][j] -= low[c];
                buffer[c][at] = io[c][j];
                soft[c] += duller * (io[c][j] - soft[c]);
                dull[c][at] = soft[c];
            }
            for (int c = 0; c < 2; ++c)
            {
                float sum = 0.0f;
                // (the first four as clear as they came, the rest without their top; every second one from across)
                for (int i = 0; i < 4; ++i)     sum += kGain[i] * buffer[(i & 1) ^ c][(at - tap[c][i]) & mask];
                for (int i = 4; i < kTaps; ++i) sum += kGain[i] * dull[(i & 1) ^ c][(at - tap[c][i]) & mask];
                io[c][j] += sum;
            }
            at = (at + 1) & mask;
        }
        for (auto& v : low)  if (std::abs (v) < 1.0e-15f) v = 0.0f;
        for (auto& v : soft) if (std::abs (v) < 1.0e-15f) v = 0.0f;
    }

private:
    static constexpr float kMs[2][kTaps] = {
        { 7.3f, 11.9f, 14.2f, 18.7f, 22.1f, 27.6f, 31.3f, 36.9f, 43.4f, 49.8f, 58.1f, 67.7f },
        { 8.1f, 10.7f, 15.5f, 17.4f, 23.8f, 26.2f, 33.1f, 38.6f, 41.9f, 52.3f, 56.0f, 65.2f } };
    static constexpr float kGain[kTaps] = { 0.17f, -0.14f, 0.15f, 0.12f, -0.15f, 0.13f, 0.12f, -0.11f, 0.1f, 0.085f, -0.07f, 0.055f };

    std::vector<float> buffer[2], dull[2];
    size_t mask = 0, at = 0, tap[2][kTaps] = {};
    float  duller = 1.0f, lowCut = 0.0f, soft[2] = { 0.0f, 0.0f }, low[2] = { 0.0f, 0.0f };
};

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

/** One string that rings by itself, in its two directions of swing (see the top of the file). Each is a
    line as long as one wave: what is on it goes round, loses a little on every pass and more of its
    top, and is a little late or early by how stiff the string is.

    The losses are given as a quality, as for any resonance: an overtone of f Hz is 60 dB down after
    2.2 q / f seconds. Plucked strings have about the same quality all the way up (measured: 70 to 140
    across the top of the box, 180 to 290 along it), so the overtones die in the order of their pitch.

    The memory belongs to the note (see AcousticNote::prepare). */
class StrokeString
{
public:
    static constexpr int kWays = 2;

    /** How a string rings in one direction: q at its own pitch hz, and qTop at topHz. stiff: how far its
        overtones are stretched (B in f_k = k f sqrt (1 + B k^2)). damped: what a finger or a bow
        that lies on it takes on every pass, in dB. */
    struct Ring { float hz, q, qTop, topHz, stiff, damped; };

    void attach (float* memory, size_t sizePerWay) noexcept        // (sizePerWay: a power of two)
    {
        full = sizePerWay;
        for (int w = 0; w < kWays; ++w) way[w].line = memory + sizePerWay * (size_t) w;
        mask = full - 1;
        clear();
    }

    void clear() noexcept
    {
        for (auto& w : way)
        {
            if (w.line != nullptr) std::fill (w.line, w.line + mask + 1, 0.0f);
            w.low = w.held[0] = w.held[1] = 0.0f;
        }
        at = 0;
    }

    /** What is on the string becomes that much louder or softer. */
    void scale (float by) noexcept
    {
        for (auto& w : way)
        {
            for (size_t i = 0; i <= mask; ++i) w.line[i] *= by;
            w.low *= by; w.held[0] *= by; w.held[1] *= by;
        }
    }

    /** Makes room for a wave of `samples` (and for a slide of two octaves down), in no more memory than
        that takes. Returns true if the string had to be stilled for it. */
    bool makeRoom (float samples) noexcept
    {
        size_t size = 64;
        while (size < full && (float) size < 4.0f * samples + 8.0f) size <<= 1;
        if (size - 1 == mask) return false;
        mask = size - 1;
        clear();
        return true;
    }

    void setRing (int which, const Ring& r, float sr) noexcept
    {
        auto& w = way[which];
        // what a pass takes off the fundamental and off an overtone further up, in dB; between them a one-pole
        const float hz   = std::min (r.hz, 0.4f * sr), up = clampf (r.topHz / hz, 2.5f, 24.0f);
        const float one  = 27.2875f / r.q, all = std::max (1.02f * one, 27.2875f * up / r.qTop);
        const float more = std::min (0.7f * up * up, std::pow (10.0f, 0.1f * (all - one)));
        const float corner = std::min (0.45f * sr, hz * std::sqrt ((up * up - more) / std::max (1.0e-6f, more - 1.0f)));
        const float g = std::tan (kPi * corner / sr), omega = kTwoPi * hz / sr, t = std::tan (0.5f * omega) / g;
        w.damp = g / (1.0f + g);
        w.keep = std::min (0.99999f, dbToGain (-one - r.damped) * std::sqrt (1.0f + t * t));
        // the stiffness: two all-passes that hold the low overtones back a little longer than the high ones
        const float longer = sr / hz * std::cbrt (0.076f * r.stiff);
        const float a = longer > 1.05f ? (1.0f - longer) / (1.0f + longer) : 0.0f;
        w.bend = a;
        // (how late all of that makes the fundamental, in samples: the line is so much shorter)
        w.late = (std::atan (t) + 2.0f * (std::atan2 (std::sin (omega), a + std::cos (omega)) + std::atan2 (-a * std::sin (omega), 1.0f + a * std::cos (omega)))) / omega;
    }

    /** The length of one wave in samples: reached n samples from now (n = 0: at once). apart: how much
        longer the wave is in the second direction (no bridge gives way alike in both). */
    void setPeriod (float samples, float apart, int n) noexcept
    {
        for (int i = 0; i < kWays; ++i)
        {
            auto& w = way[i];
            const float to = clampf (samples * (i == 0 ? 1.0f : 1.0f + apart) - w.late, 2.0f, (float) (mask - 4));
            if (n <= 0) { w.delay = to; w.step = 0.0f; }
            else        w.step = (to - w.delay) / (float) n;
        }
    }

    /** How many samples can be read before any have to be written (at most n): less than one time round the
        string, and less than half a sample of a slide. */
    int stretch (int n) const noexcept
    {
        for (const auto& w : way)
        {
            const float slides = std::abs (w.step);
            n = std::min (n, std::max (1, (int) (w.delay + std::min (0.0f, w.step) * (float) n) - 1));
            if (slides * (float) n > 0.5f) n = std::max (1, (int) (0.5f / slides));
        }
        return n;
    }

    /** What comes back to the bridge in the next n samples (stretch says how many can be had at once), once
        round the string, in both directions of swing. */
    void back (float* across, float* along, int n) noexcept
    {
        read (way[0], across, n);
        read (way[1], along, n);
        // what the pass costs, and the stiffness (both directions in one loop: neither has to wait for the other)
        auto& a = way[0];
        auto& b = way[1];
        const float in0 = a.keep * a.damp, in1 = b.keep * b.damp, left0 = 1.0f - a.damp, left1 = 1.0f - b.damp, stay0 = 1.0f - 2.0f * a.damp, stay1 = 1.0f - 2.0f * b.damp;
        const float bend0 = a.bend, bend1 = b.bend;
        float low0 = a.low, low1 = b.low, first0 = a.held[0], first1 = b.held[0], second0 = a.held[1], second1 = b.held[1];
        for (int j = 0; j < n; ++j)
        {
            const float x0 = across[j] * in0,               x1 = along[j] * in1;
            const float y0 = x0 + left0 * low0,             y1 = x1 + left1 * low1;
            low0 = 2.0f * x0 + stay0 * low0;                low1 = 2.0f * x1 + stay1 * low1;
            const float p0 = y0 - bend0 * first0,           p1 = y1 - bend1 * first1;
            const float q0 = bend0 * p0 + first0,           q1 = bend1 * p1 + first1;
            first0 = p0;                                    first1 = p1;
            const float r0 = q0 - bend0 * second0,          r1 = q1 - bend1 * second1;
            across[j] = bend0 * r0 + second0;               along[j] = bend1 * r1 + second1;
            second0 = r0;                                   second1 = r1;
        }
        a.low = low0; a.held[0] = first0; a.held[1] = second0;
        b.low = low1; b.held[0] = first1; b.held[1] = second1;
    }

    /** What sets out from the bridge in those n samples, in both directions of swing. */
    void put (const float* across, const float* along, int n) noexcept
    {
        intoRing (way[0].line, mask, at, across, n);
        intoRing (way[1].line, mask, at, along, n);
        at = (at + (size_t) n) & mask;
    }

    /** Numbers too small to hear cost a lot to add up. */
    void settle() noexcept
    {
        for (auto& w : way)
        {
            if (std::abs (w.low) < 1.0e-15f) w.low = 0.0f;
            for (auto& held : w.held) if (std::abs (held) < 1.0e-15f) held = 0.0f;
        }
    }

private:
    /** The weights of a third-order read f samples past the second of four. */
    static void weigh (float f, float* w) noexcept
    {
        const float up = f + 1.0f, down = f - 1.0f, down2 = f - 2.0f;
        w[0] = -f * down * down2 * (1.0f / 6.0f);
        w[1] = up * down * down2 * 0.5f;
        w[2] = -up * f * down2 * 0.5f;
        w[3] = up * f * down * (1.0f / 6.0f);
    }

    struct Way
    {
        float* line = nullptr;
        float  delay = 100.0f, step = 0.0f, late = 0.0f, keep = 0.99f, damp = 1.0f, low = 0.0f, bend = 0.0f, held[2] = { 0.0f, 0.0f };
    };

    /** The line, read between two samples, third order: the four weights go in a line from the first sample to
        the last. */
    void read (Way& w, float* y, int n) const noexcept
    {
        float weight[4], x[kControlBlock + kMore];
        const float from = w.delay + w.step;
        const int   whole = (int) from;
        weigh (from - (float) whole, weight);
        outOfRing (w.line, mask, at - (size_t) whole - 2, x, n + 3);
        w.delay += w.step * (float) n;
        if (w.step == 0.0f || n == 1)
        {
            for (int j = 0; j < n; ++j) y[j] = weight[0] * x[j + 3] + weight[1] * x[j + 2] + weight[2] * x[j + 1] + weight[3] * x[j];
            return;
        }
        float to[4];
        weigh (w.delay - (float) whole, to);
        const float over = 1.0f / (float) (n - 1);
        for (int k = 0; k < 4; ++k) to[k] = (to[k] - weight[k]) * over;
        for (int j = 0; j < n; ++j)
        {
            const float t = (float) j;
            y[j] = (weight[0] + t * to[0]) * x[j + 3] + (weight[1] + t * to[1]) * x[j + 2] + (weight[2] + t * to[2]) * x[j + 1] + (weight[3] + t * to[3]) * x[j];
        }
    }

    Way    way[kWays];
    size_t full = 0, mask = 0, at = 0;
};

//==============================================================================
/** What one player does to the string in a short stroke: a finger, a bow or the wood of a bow. It writes
    into the player's StrokeString and hands on what the box gets of it: the pull of the string on the
    bridge, and the knocks beside it.

    A FINGER lands on the string (what still rang there is gone), holds it aside and lets it go. The
    bridge then feels a square wave, high for as long as the finger's place is far from the bridge: that
    is where a pluck has its overtones from, and why the ones with a still point under the finger are
    missing. The flesh rounds its corners (soft fingers more than hard ones), the skin rubs along the
    winding as it slips off. The box had been holding the pull of the finger and is rid of it all at once:
    that is the knock in a pluck. A string that is pulled too far comes back and slaps the fingerboard,
    half a wave later.

    A BOW lands, and its hair has to find its hold. For the first waves the string slips when it likes,
    now early, now late, now twice in a wave, and there is as much scratch in it as note; how long that
    takes is a matter of the string (some 25 ms on a violin's low strings, longer on basses, hardly any
    on the highest notes) and of the hand (a hard stroke scratches more). Then the hair has it and the string
    follows the bow, a sawtooth thinned by the place it is bowed at. What was on the string before is not
    gone at once: with every wave the bow has a part of it more. When it leaves, the string is its own again.
    (This is the wave a bow makes, written into the string. A string that finds its own way between
    sticking and slipping was built as well, and measured against the same recordings: nearer in the
    scratch of the lowest notes, but in a stroke of a tenth of a second it found its even wave late,
    and on most notes not surely.)

    THE WOOD of the bow strikes the string and is gone. Two dents run from where it hit, one to the bridge and
    one round by the other end; the stick is thin, but not hard, so their corners are round. The box gets a knock
    with it, a little of the wood's own tick is heard, and sometimes the stick jumps and lands once more. */
class ShortStroke
{
public:
    enum class By { finger, bow, wood };

    /** How the stroke goes: settled when it starts. Times are in seconds, levels against a string that
        swings by 1. */
    struct Plan
    {
        By    by      = By::finger;
        float wait    = 0.0f;       // until it begins
        float place   = 0.27f;      // where it takes the string, from the bridge (0.5: the middle)
        float softHz  = 3000.0f;    // where the flesh of the finger (or the width of the wood) rounds it off
        float rubs    = 0.5f;       // the noise of the skin, of the wood as it ticks, or of the hair as it lands
        float rubTime = 0.002f;     // how long the skin rubs before it lets go; how fast the tick or the scratch of the hair fades
        float hair    = 0.0f;       // the noise of the hair while it drives the string
        float hairHz  = 1000.0f;    // from where up skin and hair are heard
        float knock   = 1.0f;       // how hard the box is shaken
        float slap    = 0.0f;       // how hard the string hits the fingerboard
        // the bow
        float contact = 0.07f;      // how long it stays on the string
        float grip    = 0.006f;     // how fast the hair gets hold of what is on the string
        float rise    = 0.004f;     // how fast the bow is at its speed
        float accent  = 1.0f, accentTime = 0.01f;    // how much faster than that it is at first, and for how long
        float fade    = 0.3f, fadeFrom = 0.5f;       // how much of its speed it loses, and from which part of the stroke on
        float scratch = 0.7f, settle = 0.025f;       // how unevenly the string slips at first, and how long until it settles
        float edge    = 0.0f;       // how much of the bow's wave goes straight into the box: the growl of a bass, which its big resonances would bury
        bool  up      = false;                       // an up-bow pulls the other way
        bool  stays   = false;                       // the bow stays on the string when the stroke is over (a held note goes on from there)
    };

    /** What of the bow may change while it plays, once per control block. */
    struct Bowed
    {
        float corner = 1.0f;                 // the corner of the wave: the coefficient of two low-passes
        float beta = 0.09f, comb = 0.4f;     // the place of the bow, and how much of that is heard
    };

    void prepare (float sampleRate) noexcept
    {
        sr   = sampleRate;
        trim = std::sqrt (sr * (1.0f / 48000.0f));       // (white noise is spread over everything up to half the sample rate)
        top  = 1.0f - std::exp (-kTwoPi * 6500.0f / sr);
        edgeFrom = 1.0f - std::exp (-kTwoPi * 800.0f / sr);
        edgeTo   = 1.0f - std::exp (-kTwoPi * 1500.0f / sr);
        reset();
    }

    void reset() noexcept
    {
        busy = bowing = starts = false;
        soft[0] = soft[1] = push[0] = push[1] = rub[0] = rub[1] = lp[0] = lp[1] = 0.0f;
        held = slap = speed = 0.0f;
        slapIn = againIn = -1;
    }

    /** A stroke begins, on a string that may still ring. hz: its pitch. atPhase: where the bow's wave is. */
    void begin (const Plan& p, float hz, float atPhase) noexcept
    {
        plan   = p;
        busy   = starts = true;
        bowing = false;
        period = sr / hz;
        age    = -(int) std::lround (p.wait * sr);
        phase  = atPhase;
        hits   = 1.0f;
        slapIn = againIn = -1;
        rubA   = 1.0f - std::exp (-kTwoPi * p.hairHz / sr);
        if (p.by == By::bow)
        {
            offNow = offNext = twice = 0.0f;
            edge[0] = edge[1] = edge[2] = 0.0f;
            uneven  = 1.0f;
            contact = std::max (kControlBlock, (int) (p.contact * sr));
            knockA  = 1.0f - std::exp (-1.0f / (0.0012f * sr));
            grips   = 1.0f - std::exp (-1.0f / (hz * p.grip));
            const float times[kFades] = { p.rise, p.accentTime, p.settle, p.rubTime };
            for (int i = 0; i < kFades; ++i)
            {
                fades[i]  = 1.0f;
                fadeBy[i] = std::exp (-(float) kControlBlock / (times[i] * sr));
            }
            return;
        }
        const float hzSoft = std::min (p.softHz, 0.42f * sr);
        softA[0] = 1.0f - std::exp (-kTwoPi * hzSoft / sr);
        softA[1] = 1.0f - std::exp (-kTwoPi * std::min (2.5f * hzSoft, 0.45f * sr) / sr);
        rubbing  = std::max (1.0f, p.rubTime * sr);
        letGo    = std::max (1.0f, 3.0f * sr / (kTwoPi * hzSoft));
        width    = std::max (2.0f, 0.5f * sr / hzSoft);
        away     = std::exp (-1.0f / (kAway * sr));
        held     = 0.0f;
        if (p.slap > 0.0f) slapIn = (int) std::min (0.5f * period, 0.009f * sr);
    }

    /** The wood jumps and lands again: seconds from its first landing, and how hard against that. */
    void again (float seconds, float strength) noexcept { againIn = (int) (seconds * sr) - std::min (0, age); againLevel = strength; }

    /** The bow is on the string and moves. */
    bool isBowing() const noexcept { return bowing; }
    /** The bow leaves the string now. */
    void lift() noexcept { contact = std::min (contact, std::max (0, age)); }
    /** It is on the string or about to land there. */
    bool wantsBow() const noexcept { return busy && plan.by == By::bow && age < contact; }
    /** The bow has left the string (or lies still on it). */
    bool hasLeft() const noexcept { return plan.by == By::bow && busy && age >= contact; }
    /** The stroke has begun to sound. */
    bool hasBegun() const noexcept { return busy && age > 0; }
    /** Seconds since then (or, under nothing, until then). */
    float seconds() const noexcept { return (float) age / sr; }

    /** n samples (a control block at most) of the string's pull on the bridge with the knocks beside it (out), and
        of what is heard of skin and hair past the box (air). inc: the pitch of the bow's wave, in waves per
        sample. Returns false when there is nothing in air. */
    bool render (StrokeString& string, const Bowed& b, float inc, Random& rng, float* out, float* air, int n) noexcept
    {
        const bool byBow = plan.by == By::bow;
        const bool rings = ! busy || (byBow ? age >= contact && (plan.stays || held < 1.0e-4f) : age > over());       // (the string rings by itself)
        if (rings)      bowing = false;
        else if (byBow) moveBow (inc, n);
        loudest = 0.0f;
        for (int done = 0; done < n;)
        {
            const int count = string.stretch (n - done);
            float across[kControlBlock], along[kControlBlock], *o = out + done;
            string.back (across, along, count);
            if (rings)      { for (int j = 0; j < count; ++j) o[j] = across[j] + along[j]; age += count; }
            else if (byBow) bow (across, along, b, rng, o, air + done, count);
            else            strike (across, along, rng, o, air + done, count);
            string.put (across, along, count);
            for (int j = 0; j < count; j += 4) loudest = std::max (loudest, std::abs (across[j] + along[j]));
            done += count;
        }
        string.settle();
        for (auto* v : { &soft[0], &soft[1], &push[0], &push[1], &rub[0], &rub[1], &lp[0], &lp[1], &held }) if (std::abs (*v) < 1.0e-15f) *v = 0.0f;
        return ! rings;
    }

    /** The loudest moment of the string in the last block. */
    float loudness() const noexcept { return loudest; }

    /** How much of a stroke goes along the top of the box, where the string is faint and lasts. */
    static constexpr float kAlong = 0.25f;

private:
    /** What the bow does during the next n samples. */
    void moveBow (float inc, int n) noexcept
    {
        hold = hiss = uneasy = driveStep = 0.0f;
        weight = 1.0f;
        wave   = std::min (0.45f, inc / std::max (0.4f, 1.0f + offNext - offNow));
        bowing = age + n > 0 && age < contact;
        if (! bowing) return;
        // how far the bow is in its stroke, and what has faded since it began (seen from the middle of the block)
        const float u = clampf ((float) age / (float) contact, 0.0f, 1.0f), x = clampf ((u - plan.fadeFrom) / (1.0f - plan.fadeFrom), 0.0f, 1.0f);
        const float left = 1.0f - plan.fade * x * x * (3.0f - 2.0f * x), since = std::max (0.0f, (float) age + 0.5f * (float) n);
        const bool  first = starts;
        for (int i = 0; i < kFades; ++i) fades[i] = first || n != kControlBlock ? std::pow (fadeBy[i], since * (1.0f / (float) kControlBlock)) : fades[i] * fadeBy[i];
        if (plan.stays) weight = left;
        float drive = (1.0f - fades[0]) * (1.0f + plan.accent * fades[1]) * left;
        hold   = grips;
        uneasy = plan.scratch * fades[2];
        hiss   = trim * weight * (plan.hair + plan.rubs * fades[3]) * (0.5f + 0.5f * std::min (1.5f, drive));
        if (plan.up) drive = -drive;
        if (first) { speed = 0.0f; starts = false; }
        driveStep = (drive - speed) / (float) n;
    }

    void bow (float* across, float* along, const Bowed& b, Random& rng, float* out, float* air, int n) noexcept
    {
        const int   from = std::clamp (-age, 0, n), to = std::clamp (contact - age, from, n);      // (the bow is on the string from .. to)
        const float d = wave;
        auto saw = [d] (float at) noexcept { return 2.0f * at - 1.0f - polyBlep (at, d); };
        float direct[kControlBlock] = {};
        const float growl = plan.edge * (1.0f - 0.7f * fades[2]);
        for (int j = 0; j < n; ++j) air[j] = 0.0f;
        for (int j = from; j < to; ++j)
        {
            // the wave the bow wants: its saw, less the same one shifted by the bow's place
            float shifted = phase + b.beta;
            if (shifted >= 1.0f) shifted -= 1.0f;
            float y = saw (phase) - b.comb * saw (shifted);
            if (twice > 1.0e-3f)
            {
                float second = phase + where;                      // (the string slips twice in this wave)
                if (second >= 1.0f) second -= 1.0f;
                y += twice * (saw (second) - y);
            }
            phase += d;
            if (phase >= 1.0f)
            {
                phase -= 1.0f;
                // the next wave: early or late, strong or weak, whole or broken
                const float late = rng.nextBipolar(), strong = rng.nextBipolar(), broken = rng.nextUnipolar(), place = rng.nextUnipolar();
                offNow  = offNext;
                offNext = 0.22f * uneasy * late;
                uneven  = 1.0f + 0.6f * uneasy * strong;
                twice   = std::min (0.9f, uneasy * (0.35f + 0.9f * broken));
                where   = 0.15f + 0.7f * place;
            }
            lp[0] += b.corner * (y * uneven - lp[0]);
            lp[1] += b.corner * (lp[0] - lp[1]);
            rub[0] += top * (rng.nextBipolar() - rub[0]);
            rub[1] += rubA * (rub[0] - rub[1]);
            air[j]  = hiss * (rub[0] - rub[1]);
            speed  += driveStep;
            const float pull = speed * lp[1];
            across[j] += hold * (pull - across[j]) + 0.5f * air[j];
            along[j]  += hold * (kAlong * pull - along[j]);
            if (plan.edge > 0.0f)                                  // (the more of it the calmer the string: broken waves would only rattle)
            {
                edge[0] += edgeFrom * (pull - edge[0]);
                edge[1] += edgeTo * (pull - edge[0] - edge[1]);
                edge[2] += edgeTo * (edge[1] - edge[2]);
                direct[j] = growl * edge[2];
            }
        }
        for (int j = 0; j < n; ++j)
        {
            // the bow's weight on the box: there as it lands, gone as it leaves
            held    += knockA * ((j >= from && j < to ? weight : 0.0f) - held);
            push[0] += knockA * (held - push[0]);
            out[j] = across[j] + along[j] + plan.knock * push[0] + air[j] + direct[j];
        }
        age += n;
    }

    void strike (float* across, float* along, Random& rng, float* out, float* air, int n) noexcept
    {
        // (long after a pluck only the box is still on its way back)
        const bool finger = plan.by == By::finger;
        if (finger && slap <= 0.0f && slapIn < 0 && (float) age > rubbing + std::max (period, 4.0f * letGo))
        {
            for (int j = 0; j < n; ++j)
            {
                held    *= away;
                push[0] += softA[0] * (held - push[0]);
                push[1] += softA[1] * (push[0] - push[1]);
                soft[0] -= softA[0] * soft[0];
                soft[1] += softA[1] * (soft[0] - soft[1]);
                across[j] += soft[1];
                along[j]  += kAlong * soft[1];
                out[j] = across[j] + along[j] + plan.knock * push[1];
                air[j] = 0.0f;
            }
            age += n;
            return;
        }
        for (int j = 0; j < n; ++j, ++age)
        {
            const float t = (float) age;
            float pull = 0.0f, noise = 0.0f;
            if (finger)
            {
                const float since = t - rubbing;              // (samples since the finger has let go)
                if (age >= 0 && since < period * 0.9f)
                {
                    // (the finger has stopped the string: what was on it before does not come back)
                    const float left = std::max (0.0f, 1.0f - t / rubbing);
                    across[j] *= left;
                    along[j]  *= left;
                }
                // the first wave: low until the corner that ran away from the bridge is back, then high
                if (since >= 0.0f)
                {
                    if (since < period) pull = since < (1.0f - plan.place) * period ? -plan.place : 1.0f - plan.place;
                    held = held < 0.0f ? held * away : -(1.0f - plan.place);
                }
                if (age >= 0 && since < letGo)
                {
                    const float x = since < 0.0f ? t / rubbing : 1.0f - since / letGo;
                    noise = trim * plan.rubs * x * x;
                }
            }
            else if (age >= 0)
            {
                // two dents run from where the wood hit: one to the bridge, one round by the other end
                const float first = t - 0.5f * plan.place * period, second = t - (1.0f - 0.5f * plan.place) * period;
                if (first  >= 0.0f && first  < width) pull += std::sin (kPi * first / width);
                if (second >= 0.0f && second < width) pull -= std::sin (kPi * second / width);
                pull *= hits;
                held  = t < width ? hits * std::sin (kPi * t / width) : 0.0f;
                noise = t < 12.0f * rubbing ? trim * plan.rubs * hits * std::exp (-t / rubbing) : 0.0f;
            }
            soft[0] += softA[0] * (pull - soft[0]);     soft[1] += softA[1] * (soft[0] - soft[1]);
            push[0] += softA[0] * (held - push[0]);     push[1] += softA[1] * (push[0] - push[1]);
            pull = soft[1];
            rub[0] += top * (noise * rng.nextBipolar() - rub[0]);
            rub[1] += rubA * (rub[0] - rub[1]);
            noise = rub[0] - rub[1];
            if (slapIn >= 0 && t >= rubbing && --slapIn < 0) slap = plan.slap;
            if (slap > 0.0f)
            {
                // the string on the fingerboard: a crack
                const float crack = slap * (0.6f + 0.8f * rng.nextBipolar());
                noise += crack;
                pull  += 0.3f * crack;
                slap  *= slapFall();
                if (slap < 1.0e-3f) slap = 0.0f;
            }
            if (againIn >= 0 && --againIn < 0) { age = -1; hits *= againLevel; }
            across[j] += pull + 0.5f * noise;
            along[j]  += kAlong * pull;
            out[j] = across[j] + along[j] + plan.knock * push[1] + noise;
            air[j] = noise;
        }
    }

    float slapFall() const noexcept { return 1.0f - 1.0f / (0.0007f * sr); }

    /** Samples until a finger or the wood has nothing more to do with the string. */
    int over() const noexcept
    {
        if (againIn >= 0) return 1 << 30;
        return (int) (plan.by == By::finger ? period + rubbing + kAway * 9.0f * sr : period + width + 14.0f * rubbing + 0.002f * sr);
    }
    // How fast the box finds back to where it stood before the finger pulled it aside (seconds).
    static constexpr float kAway = 0.03f;

    Plan  plan;
    int   age = 0, contact = 0, slapIn = -1, againIn = -1;
    bool  busy = false, bowing = false, starts = false;
    float sr = 48000.0f, trim = 1.0f, period = 100.0f, phase = 0.0f, loudest = 0.0f;
    float softA[2] = { 1.0f, 1.0f }, soft[2] = { 0.0f, 0.0f }, push[2] = { 0.0f, 0.0f }, rub[2] = { 0.0f, 0.0f }, lp[2] = { 0.0f, 0.0f };
    float top = 1.0f, rubA = 1.0f, knockA = 1.0f, away = 1.0f, rubbing = 1.0f, letGo = 1.0f, width = 10.0f;
    float held = 0.0f, slap = 0.0f, speed = 0.0f, againLevel = 0.0f, hits = 1.0f;
    float edge[3] = { 0.0f, 0.0f, 0.0f }, edgeFrom = 0.1f, edgeTo = 0.2f;
    float offNow = 0.0f, offNext = 0.0f, uneven = 1.0f, twice = 0.0f, where = 0.5f;
    static constexpr int kFades = 4;
    float fades[kFades] = {}, fadeBy[kFades] = {}, grips = 0.1f;        // (what fades from the start of a stroke on: its rise, its accent, its scratch, its noise)
    float hold = 0.0f, hiss = 0.0f, uneasy = 0.0f, driveStep = 0.0f, weight = 1.0f, wave = 0.01f;      // (this block's: see moveBow)
};

//==============================================================================
/** The figures of the four instruments in a short stroke, and what they make of one note: how its string
    rings and how the stroke goes. (Where one instrument hands over to the next the figures go from
    the one to the other.) */
struct StrokeBook
{
    enum Figure
    {
        lowestNote,                                   // the lowest note of the instrument
        qLow, qLowFrom, qLowSpan, qLowMore,           // across the box: the quality at the note's own pitch, and how much more it is from qLowFrom Hz on, over qLowSpan
        qTop, topHz,                                  // and at topHz
        qLast, qLastFrom, qLastSpan, qLastMore, qLastTop,      // along the box, the same
        stiffness,                                    // of the open string, in 1e-4 (it doubles every six semitones up the string)
        fingerHz, skin, fingerKnock,                  // the finger: where its flesh rounds the pluck off at a medium force; the noise of its skin; the knock
        fingerRings, fingerLeast,                     // how many times as long as a recorded string its string rings; how long it does so (in seconds) however short the key
        snapRings, snapLeast,                         // the same for a string that snaps back
        lands, settles, hairFromHz,                   // the bow: low (1) or high (0) in how long and heavy its strokes are; seconds until the string has settled; from where up the hair is heard
        stickHz, stickKnock,                          // the wood of the bow
        stickRings, stickStills, stickLeast,          // and its string: how many times as long it rings; how soon what lies on it has it 60 dB down, and how long it rings at least (in seconds)
        kFigures
    };
    using Row = std::array<float, (size_t) kFigures>;

    static constexpr Row kRows[StrokeBus::kFamilies] = {
        // lowest    q across: at pitch, more     top           q along: at pitch, more        top     stiff   finger                                  snap             bow                       stick
        { 28.0f,  50.0f,  90.0f,  80.0f, 45.0f, 118.0f,  700.0f,  95.0f,  70.0f,  80.0f, 125.0f, 215.0f, 4.5f, 700.0f, 0.25f, 1.6f, 1.0f,  0.1f,    1.0f, 0.1f,      1.0f,   0.045f,  700.0f, 400.0f, 0.45f, 1.0f, 1.0f,  0.2f  },     // basses
        { 36.0f,  92.0f, 100.0f, 100.0f,  0.0f, 135.0f, 1500.0f, 170.0f, 100.0f, 100.0f,  90.0f, 290.0f, 1.2f, 1500.0f, 0.5f, 1.9f, 1.1f,  0.15f,   1.1f, 0.175f,    0.667f, 0.034f,  700.0f,  550.0f, 0.48f, 1.1f, 1.15f, 0.24f },     // cellos
        { 48.0f,  72.0f, 100.0f, 100.0f,  0.0f, 130.0f, 2000.0f, 185.0f, 100.0f, 100.0f,   0.0f, 185.0f, 2.5f, 1800.0f, 0.6f, 1.2f, 1.15f, 0.18f,   1.4f, 0.25f,     0.333f, 0.026f, 1200.0f,  800.0f, 0.39f, 2.0f, 1.5f,  0.28f },     // violas
        { 55.0f,  74.0f, 100.0f, 100.0f,  0.0f, 138.0f, 2500.0f, 200.0f, 100.0f, 100.0f,   0.0f, 200.0f, 3.0f, 5000.0f, 1.4f, 1.0f, 1.2f,  0.2f,    1.7f, 0.325f,    0.0f,   0.024f, 1500.0f, 1200.0f, 0.36f, 2.8f, 1.8f,  0.32f },     // violins
    };

    /** The figures for a place among the instruments: 0 basses .. 3 violins. */
    static Row at (float place) noexcept
    {
        const int   f = std::clamp ((int) place, 0, StrokeBus::kFamilies - 2);
        const float t = clampf (place - (float) f, 0.0f, 1.0f);
        Row row;
        for (size_t i = 0; i < row.size(); ++i) row[i] = kRows[f][i] + (kRows[f + 1][i] - kRows[f][i]) * t;
        return row;
    }

    /** How far up the instrument a note is: 0 its lowest note .. 1 three octaves over that. */
    static float height (const Row& f, float pitch) noexcept { return clampf ((pitch - f[lowestNote]) * (1.0f / 36.0f), 0.0f, 1.0f); }

    /** How a string rings: hz its pitch, up how many semitones up the string it is stopped (0: the open
        string, which rings on for longer), longer: how many times as long as usual. */
    static void ring (StrokeString& string, const Row& f, float hz, float up, float longer, float stiffer, float damped, float sr) noexcept
    {
        const float finger = up < 0.5f ? 1.35f : std::exp2 (-0.065f * std::max (0.0f, up - 2.0f));
        const float low = longer * finger, high = longer * std::pow (finger, 0.4f), stiff = stiffer * 1.0e-4f * f[stiffness] * std::exp2 (up * (1.0f / 6.0f));
        auto more = [hz] (float from, float span, float by) noexcept { return by * clampf ((hz - from) / span, 0.0f, 1.0f); };
        string.setRing (0, { hz, low * (f[qLow]  + more (f[qLowFrom],  f[qLowSpan],  f[qLowMore])),  high * f[qTop],     f[topHz], stiff, damped }, sr);
        string.setRing (1, { hz, low * (f[qLast] + more (f[qLastFrom], f[qLastSpan], f[qLastMore])), high * f[qLastTop], f[topHz], stiff, damped }, sr);
    }
};

} // namespace jousimies::dsp
