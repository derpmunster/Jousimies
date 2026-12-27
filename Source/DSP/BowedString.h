/*
  ==============================================================================
    Jousimies - BowedString.h

    Four strings under four bows, worked out at once (Alive in the Acoustic
    engine). Of each: a wave that runs to
    the bridge and back, a wave that runs to the finger and back, and the hair
    between them, which holds the string or lets it slip. Nothing about the
    sawtooth of a bowed string is written down here: it comes out of those
    three, and with it what a drawn wave can't have. The string goes on
    swinging while the bow turns, a new stroke has to catch it, and from one
    note to the next it is the same string.

    The string also rolls under the hair (kRoll, kRollKept). That is what makes
    a stroke settle: without it the corners that the hair throws back at every
    turn keep running for 150 ms and more, and the turn scratches; with it the
    string swings evenly after 40 ms. The figures were found by a search for
    the string that settles soonest, over three octaves, two places of the bow
    and bows half and twice as heavy, and then set by note joins of recorded
    players (docs/V10_STRING_NOTES.md).

    A bow has to be heavy enough, or the string slips twice in a swing, and
    must not be too heavy, or it sticks. The span between is wide in the middle
    of the string and narrow at the bridge, so the weight follows the bow's
    place. Render test 35 tries every key, place and rate.
  ==============================================================================
*/
#pragma once

#include "Four.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace jousimies::dsp
{

class BowedStrings
{
public:
    static constexpr int   kStrings = Four::kSize;
    static constexpr float kWeight = 0.48f, kLeastWeight = 0.36f, kMostWeight = 0.6f;      // of the bow: see step
    /** The lightest bow that keeps the string in one slip a swing: nearer the bridge it has to be heavier (a lighter one
        lets a low string slip twice, 6 dB softer and thin). Measured on every third key from 36 to 96. */
    static float lightest (float place) noexcept { return std::clamp (0.36f + 3.6f * (0.115f - place), 0.36f, 0.56f); }
    /** Farther from the bridge than this a string of the middle keys may fall into another swing, 5 dB louder. */
    static constexpr float kFarthest = 0.128f;

    /** How often a second step is called: the same for all four. */
    void setRate (float rate) noexcept
    {
        // (what is lost in a filter is meant for 96 kHz: at another rate its step is another one)
        const float by = 96000.0f / rate;
        auto stepOf = [by] (float cut) { return std::clamp (1.0f - std::pow (1.0f - cut, by), 0.05f, 0.95f); };
        cutBridge = stepOf (kCutBridge); cutFinger = stepOf (kCutFinger); cutHair = stepOf (kCutHair);
        lateBridge = 2.0f * (1.0f - cutBridge) / cutBridge + 1.0f; lateFinger = (1.0f - cutFinger) / cutFinger + 1.0f;
    }

    /** Forgets the string that was here: it hangs still. period: of the note, in steps. */
    void start (int i, float period) noexcept
    {
        auto& a = lines[(size_t) i];
        a.fit (2.0f * period);
        a.at = 0;
        a.toFinger.clear(); a.toBridge.clear(); a.rollFinger.clear(); a.rollBridge.clear();
        bridge1[i] = bridge2[i] = finger1[i] = hair[i] = holds[i] = 0.0f;
    }

    /** The string goes on as another one that is swinging. */
    void goOnFrom (int i, const BowedStrings& other, int j) noexcept
    {
        auto&       a = lines[(size_t) i];
        const auto& b = other.lines[(size_t) j];
        a.at = b.at; a.longest = b.longest;
        a.toFinger.goOnFrom (b.toFinger); a.toBridge.goOnFrom (b.toBridge); a.rollFinger.goOnFrom (b.rollFinger); a.rollBridge.goOnFrom (b.rollBridge);
        bridge1[i] = other.bridge1[j]; bridge2[i] = other.bridge2[j]; finger1[i] = other.finger1[j]; hair[i] = other.hair[j]; holds[i] = other.holds[j];
    }

    /** Where the finger and the bow are. period: of the note, in steps. place: of the bow, as a share of the string from
        the bridge. Both move slowly: every few steps is often enough. */
    void aim (int i, float period, float place) noexcept
    {
        period = std::clamp (period, 8.0f, (float) (kFinger - 8));
        place  = std::clamp (place, 0.02f, kFarthest);
        auto& a = lines[(size_t) i];
        if (period > a.longest) a.lengthen (2.0f * period);
        a.bridge.aim (std::max (2.0f, place * period - lateBridge));
        a.finger.aim (std::max (2.0f, period - place * period - lateFinger));
        a.rollB = std::max (0.0f, place * period / kRollFaster - 1.0f);
        a.rollF = std::max (0.0f, (1.0f - place) * period / kRollFaster - 1.0f);
        grip[i] = (1.0f + kRoll) / ((0.5f * place + 0.06f) * (kSticks - kSlips));
    }

    /** One step of the first `count` strings. speed: of the bow, 1 at its fullest, below nothing the other way. weight: of the
        bow (kWeight). Returns the waves that arrive at the bridge: about 1 / (2 x place) from top to bottom. */
    Four step (int count, Four speed, Four weight) noexcept
    {
        Four  fromBridge[kStrings] { 0.0f, 0.0f, 0.0f, 0.0f }, fromFinger[kStrings] { 0.0f, 0.0f, 0.0f, 0.0f };
        float rolledB[kStrings] = {}, rolledF[kStrings] = {};
        for (int i = 0; i < count; ++i)
        {
            const auto& a = lines[(size_t) i];
            fromBridge[i] = a.bridge.read (a.toBridge, a.at);
            fromFinger[i] = a.finger.read (a.toFinger, a.at);
            rolledB[i] = a.rollBridge.between (a.at, a.rollB);
            rolledF[i] = a.rollFinger.between (a.at, a.rollF);
        }
        const Four one1 = Four::from (bridge1), one2 = Four::from (bridge2), one3 = Four::from (finger1), one4 = Four::from (hair);
        const Four b1 = one1 + cutBridge * (Four::sums (fromBridge[0], fromBridge[1], fromBridge[2], fromBridge[3]) - one1), b2 = one2 + cutBridge * (b1 - one2);
        const Four f1 = one3 + cutFinger * (Four::sums (fromFinger[0], fromFinger[1], fromFinger[2], fromFinger[3]) - one3);
        const Four h1 = one4 + cutHair * (grain.nextBipolar() - one4);
        b1.to (bridge1); b2.to (bridge2); f1.to (finger1); h1.to (hair);

        const Four back = Four (-kKeptBridge) * b2, down = Four (-kKeptFinger) * f1;
        const Four rollB = Four (-kRollKept) * Four::of (rolledB[0], rolledB[1], rolledB[2], rolledB[3]), rollF = Four (-kRollKept) * Four::of (rolledF[0], rolledF[1], rolledF[2], rolledF[3]);
        const Four comes = back + down + rollB + rollF;          // how fast the string would run by itself

        const Four force = weight * (Four (1.0f) + kGrain * h1) * Four::from (grip);
        const Four slips = force * kSlips, sticks = force * kSticks;

        // The hair holds the string up to `sticks`. Beyond it lets go: friction falls as the string runs away under it (x: how
        // fast), by a curve that meets the string's own line at the root of a quadratic. No root: the hair catches it.
        const Four apart = speed - comes, far = abs (apart), way = Four (1.0f) - whereUnder (apart, 0.0f, 2.0f);
        const Four p = Four (kFalls) + slips - far, under = p * p - Four (4.0f * kFalls) * (sticks - far);
        const Four x = whereUnder (0.0f, under, Four (0.5f) * (root (greater (under, 0.0f)) - p));
        const Four runs = whereUnder (Four::from (holds) * sticks, far, greater (x, 0.0f));
        (Four (1.0f) - whereUnder (0.0f, runs, 1.0f)).to (holds);
        const Four push = (apart - way * runs) * (1.0f / (1.0f + kRoll));

        const Four out = down + push, rolls = Four (kRoll) * push;
        float bridge[kStrings], finger[kStrings], rollsB[kStrings], rollsF[kStrings];
        out.to (bridge); (back + push).to (finger); (rollF + rolls).to (rollsB); (rollB + rolls).to (rollsF);
        for (int i = 0; i < count; ++i)
        {
            auto& a = lines[(size_t) i];
            ++a.at;
            a.toBridge.put (a.at, bridge[i]);
            a.toFinger.put (a.at, finger[i]);
            a.rollBridge.put (a.at, rollsB[i]);
            a.rollFinger.put (a.at, rollsF[i]);
        }
        return out;
    }

    /** No two strings may have the same grain in the hair. */
    void setSeed (int i, unsigned s) noexcept { grain.setSeed (i, s); }

private:
    static constexpr int   kFinger = 8192, kBridge = 2048, kRollF = 2048, kRollB = 512;        // (powers of two; 23 Hz at 192 kHz)
    static constexpr float kSticks = 0.8f, kSlips = 0.105f, kFalls = 0.5f;                     // friction: at rest, at full slip, and at what speed it has come half way
    static constexpr float kKeptBridge = 0.995f, kKeptFinger = 0.995f, kCutBridge = 0.92f, kCutFinger = 0.88f;
    static constexpr float kRoll = 0.35f, kRollKept = 0.5f, kRollFaster = 5.2f;                // how easily it rolls, what comes back of a roll, and how much faster that runs
    static constexpr float kGrain = 0.06f, kCutHair = 0.35f;

    /** A wave on its way. It takes no more memory than the note needs (`size`, a power of two): forty strings that each run
        through all of theirs would keep the processor waiting. */
    template <int kMost> struct Line
    {
        static constexpr int kOver = 3;             // the first of it once more behind the last, so that four can be read in one go
        int   size = kMost;
        float v[kMost + kOver] = {};

        void fit (int needs) noexcept { size = 16; while (size < needs && size < kMost) size *= 2; }
        void clear() noexcept { std::memset (v, 0, sizeof (float) * (size_t) (size + kOver)); }
        void goOnFrom (const Line& o) noexcept { size = o.size; std::memcpy (v, o.v, sizeof (float) * (size_t) (size + kOver)); }
        void put (unsigned at, float x) noexcept
        {
            const int k = (int) (at & (unsigned) (size - 1));
            v[k] = x;
            if (k < kOver) v[size + k] = x;
        }
        /** Four of them that lie side by side, the first `back` steps ago. */
        Four four (unsigned at, int back) const noexcept { return Four::from (v + ((at - (unsigned) back) & (unsigned) (size - 1))); }
        float between (unsigned at, float back) const noexcept
        {
            const int i = (int) back; const float f = back - (float) i, *x = v + ((at - (unsigned) i - 1u) & (unsigned) (size - 1));
            return x[1] * (1.0f - f) + x[0] * f;
        }
        /** More room for a longer note: what was there stays as long ago as it was. */
        void lengthen (unsigned at, int needs) noexcept
        {
            const int was = size;
            fit (needs);
            if (size <= was) { size = was; return; }
            float old[kMost];
            std::memcpy (old, v, sizeof (float) * (size_t) was);
            clear();
            for (int i = 0; i < was; ++i) put (at - (unsigned) i, old[(at - (unsigned) i) & (unsigned) (was - 1)]);
        }
    };

    /** A place in a line between its steps, of four points: with two, the treble would come and go with the pitch. */
    struct Place
    {
        int   whole = 2;
        float by[4] = { 0.0f, 0.0f, 1.0f, 0.0f };

        void aim (float back) noexcept
        {
            whole = (int) back;
            const float f = back - (float) whole, f0 = f + 1.0f, f1 = f - 1.0f, f2 = f - 2.0f;
            by[0] = f0 * f * f1 * (1.0f / 6.0f); by[1] = -0.5f * f0 * f * f2; by[2] = 0.5f * f0 * f1 * f2; by[3] = -f * f1 * f2 * (1.0f / 6.0f);
        }
        template <int kMost> Four read (const Line<kMost>& line, unsigned at) const noexcept { return line.four (at, whole + 2) * Four::from (by); }
    };

    struct Lines
    {
        Line<kFinger> toFinger;
        Line<kBridge> toBridge;
        Line<kRollF>  rollFinger;
        Line<kRollB>  rollBridge;
        Place    bridge, finger;
        float    rollB = 0.0f, rollF = 0.0f, longest = 0.0f;
        unsigned at = 0;

        static int needs (float period, float share) noexcept { return (int) (period * share) + 8; }
        void fit (float period) noexcept
        {
            longest = std::min (period, (float) (kFinger - 8));
            toFinger.fit (needs (longest, 1.0f)); toBridge.fit (needs (longest, kFarthest));
            rollFinger.fit (needs (longest, 1.0f / kRollFaster)); rollBridge.fit (needs (longest, kFarthest / kRollFaster));
        }
        void lengthen (float period) noexcept
        {
            longest = std::min (period, (float) (kFinger - 8));
            toFinger.lengthen (at, needs (longest, 1.0f)); toBridge.lengthen (at, needs (longest, kFarthest));
            rollFinger.lengthen (at, needs (longest, 1.0f / kRollFaster)); rollBridge.lengthen (at, needs (longest, kFarthest / kRollFaster));
        }
    };

    std::array<Lines, kStrings> lines;
    float bridge1[kStrings] = {}, bridge2[kStrings] = {}, finger1[kStrings] = {}, hair[kStrings] = {}, holds[kStrings] = {}, grip[kStrings] = {};
    float cutBridge = kCutBridge, cutFinger = kCutFinger, cutHair = kCutHair, lateBridge = 1.2f, lateFinger = 1.1f;
    FourRandom grain;
};

} // namespace jousimies::dsp
