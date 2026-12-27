/*
  ==============================================================================
    Jousimies - BowedString.h

    One string under a bow (Alive in the Acoustic engine): a wave that runs to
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
    place (kWeightPlace). kLeastWeight and kMostWeight were tried on every
    fourth key from 36 to 100, with the bow from 6 to 16 % of the string.
  ==============================================================================
*/
#pragma once

#include <algorithm>
#include <iterator>
#include <cmath>

namespace jousimies::dsp
{

class BowedString
{
public:
    static constexpr float kWeight = 0.48f, kLeastWeight = 0.36f, kMostWeight = 0.6f;      // of the bow: see step
    /** The lightest bow that keeps the string in one slip a swing: nearer the bridge it has to be heavier (a lighter one
        lets a low string slip twice, 6 dB softer and thin). Measured on every third key from 36 to 96. */
    static float lightest (float place) noexcept { return std::clamp (0.36f + 3.6f * (0.115f - place), 0.36f, 0.56f); }
    /** Farther from the bridge than this a string of the middle keys may fall into another swing, 5 dB louder. */
    static constexpr float kFarthest = 0.128f;

    /** Forgets the string that was here: it hangs still. rate: how often a second step is called. */
    void start (float rate) noexcept
    {
        // (what is lost in a filter is meant for 96 kHz: at another rate its step is another one)
        const float by = 96000.0f / rate;
        auto stepOf = [by] (float cut) { return std::clamp (1.0f - std::pow (1.0f - cut, by), 0.05f, 0.95f); };
        cutBridge = stepOf (kCutBridge); cutFinger = stepOf (kCutFinger); cutHair = stepOf (kCutHair);
        lateBridge = 2.0f * (1.0f - cutBridge) / cutBridge + 1.0f; lateFinger = (1.0f - cutFinger) / cutFinger + 1.0f;
        std::fill (std::begin (toFinger), std::end (toFinger), 0.0f);
        std::fill (std::begin (toBridge), std::end (toBridge), 0.0f);
        std::fill (std::begin (rollFinger), std::end (rollFinger), 0.0f);
        std::fill (std::begin (rollBridge), std::end (rollBridge), 0.0f);
        bridge1 = bridge2 = finger1 = hair = 0.0f;
        holds = false;
    }

    /** One step. period: of the note, in steps. place: of the bow, as a share of the string from the bridge.
        speed: of the bow, 1 at its fullest, below nothing the other way. weight: of the bow (kWeight).
        Returns the wave that arrives at the bridge: about 1 / (2 x place) from top to bottom. */
    float step (float period, float place, float speed, float weight) noexcept
    {
        period = std::clamp (period, 8.0f, (float) (kFinger - 8));
        const float back   = -kKeptBridge * low (bridge1, bridge2, read (toBridge, kBridge - 1, std::clamp (place * period - lateBridge, 2.0f, (float) (kBridge - 4))));
        const float down   = -kKeptFinger * low (finger1, read (toFinger, kFinger - 1, std::max (2.0f, period - place * period - lateFinger)));
        const float rollB  = -kRollKept * between (rollBridge, kRollB - 1, std::min ((float) (kRollB - 3), std::max (0.0f, place * period / kRollFaster - 1.0f)));
        const float rollF  = -kRollKept * between (rollFinger, kRollF - 1, std::max (0.0f, (1.0f - place) * period / kRollFaster - 1.0f));
        const float comes  = back + down + rollB + rollF;        // how fast the string would run by itself

        seed = seed * 1664525u + 1013904223u;
        hair += cutHair * ((float) (int) seed * 4.6566e-10f - hair);
        const float force = weight * (1.0f + kGrain * hair) * (1.0f + kRoll) / ((0.5f * place + 0.06f) * (kSticks - kSlips));
        const float slips = force * kSlips, more = force * (kSticks - kSlips);

        const float apart = speed - comes, way = apart < 0.0f ? -1.0f : 1.0f, far = std::abs (apart);
        float runs = speed;
        if (! holds || far > slips + more)
        {
            // The hair lets go: friction falls as the string runs away under it (x: how fast), by a curve that
            // meets the string's own line at the root of a quadratic. No root: the hair catches it.
            const float p = kFalls + slips - far, root = p * p - 4.0f * kFalls * (slips + more - far);
            const float x = root >= 0.0f ? 0.5f * (std::sqrt (root) - p) : -1.0f;
            holds = ! (x > 0.0f);
            if (! holds) runs = speed - way * x;
        }
        const float push = (runs - comes) * (1.0f / (1.0f + kRoll));

        at = (at + 1) & (kFinger - 1);
        const float out = down + push;
        toBridge[at & (kBridge - 1)] = out;
        toFinger[at] = back + push;
        rollBridge[at & (kRollB - 1)] = rollF + kRoll * push;
        rollFinger[at & (kRollF - 1)] = rollB + kRoll * push;
        return out;
    }

    /** No two strings may have the same grain in the hair. */
    void setSeed (unsigned s) noexcept { seed = s; }

private:
    static constexpr int   kFinger = 8192, kBridge = 4096, kRollF = 2048, kRollB = 1024;       // (powers of two; 23 Hz at 192 kHz)
    static constexpr float kSticks = 0.8f, kSlips = 0.105f, kFalls = 0.5f;                     // friction: at rest, at full slip, and at what speed it has come half way
    static constexpr float kKeptBridge = 0.995f, kKeptFinger = 0.995f, kCutBridge = 0.92f, kCutFinger = 0.88f;
    static constexpr float kRoll = 0.35f, kRollKept = 0.5f, kRollFaster = 5.2f;                // how easily it rolls, what comes back of a roll, and how much faster that runs
    static constexpr float kGrain = 0.06f, kCutHair = 0.35f;

    float low (float& a, float in) const noexcept { return a += cutFinger * (in - a); }
    float low (float& a, float& b, float in) const noexcept { a += cutBridge * (in - a); return b += cutBridge * (a - b); }

    float between (const float* line, int mask, float back) const noexcept
    {
        const int i = (int) back; const float f = back - (float) i;
        return line[(at - i) & mask] * (1.0f - f) + line[(at - i - 1) & mask] * f;
    }
    /** Four points: with two, the treble would come and go with the pitch. */
    float read (const float* line, int mask, float back) const noexcept
    {
        const int   i = (int) back;
        const float f = back - (float) i, f0 = f + 1.0f, f1 = f - 1.0f, f2 = f - 2.0f;
        return -f * f1 * f2 * (1.0f / 6.0f) * line[(at - i + 1) & mask] + f0 * f1 * f2 * 0.5f * line[(at - i) & mask]
             - f0 * f * f2 * 0.5f * line[(at - i - 1) & mask] + f0 * f * f1 * (1.0f / 6.0f) * line[(at - i - 2) & mask];
    }

    float toFinger[kFinger] = {}, toBridge[kBridge] = {}, rollFinger[kRollF] = {}, rollBridge[kRollB] = {};
    float bridge1 = 0.0f, bridge2 = 0.0f, finger1 = 0.0f, hair = 0.0f;
    float cutBridge = kCutBridge, cutFinger = kCutFinger, cutHair = kCutHair, lateBridge = 1.2f, lateFinger = 1.1f;
    int   at = 0;
    bool  holds = false;
    unsigned seed = 12345u;
};

} // namespace jousimies::dsp
