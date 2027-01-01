/*
  ==============================================================================
    Jousimies - ChantMouth.h

    THE MOUTHS of the chants.

    A held vowel can be sung through five resonators: nothing in a mouth moves then.
    A word cannot. Resonators that slide from the numbers of one sound to those of the
    next one sound like what they are, a filter that is being turned. What tells one
    syllable from the next is that a mouth shuts and opens: lips meet, a tongue hits the
    roof of the mouth, and everything there is to hear changes within a few thousandths
    of a second, all of it together.

    So a chant is sung through a throat: a pipe from the folds to the lips, in pieces as
    long as sound travels in one sample, wide here and narrow there (ChantShapes.h). Sound
    runs up and down in it, and wherever the width changes a part of it turns back. The
    vowel is the shape of the pipe. Such a pipe is a chessboard: what stands on its white
    fields never meets what stands on the black ones. So only one colour is worked out, the
    even joints first and then the odd ones, in one step for two samples. Nothing is lost
    but what lies above a quarter of the sample rate, and that was only a mirror of the
    rest. Lips, the tip and the back of the tongue come down on
    it like fingers, and whatever that does to a voice happens by itself:

      - The nearer they come, the lower the first resonance falls, ever faster. When they
        touch, nothing gets out. When they let go it is all there again at once, and the
        tongue has moved on to the next vowel behind the shut lips, where nobody heard it.
      - The nose is a second pipe that leaves the first one at its fork. When it opens and
        the mouth is shut, the voice goes through it, and the shut mouth is a dead end that
        takes its gap out of the voice, for an M, an N or an Ng each in its own place.
      - The hiss of an S begins where the tongue leaves next to no room, and only the teeth
        and the lips in front of that give it its colour. The puff of a K has the whole
        mouth in front of it, so it already says which vowel comes.
      - Breath comes up from the lungs all the time they press, through the windpipe, which has a
        tone of its own. The folds let as much of it through as they are open: a puff in every
        cycle of a voice, a stream when they stand apart. Then it goes through the same mouth.
      - Folds that are open let a part of the sound go down into the lungs: the resonances
        ring while they are shut and are damped while they are open, in every cycle anew.

    Four singers sing in one go. Two lengths of throat fit into one row (men and women):
    everybody's lips are at the same end, and the folds of the shorter ones sit further up.
  ==============================================================================
*/
#pragma once

#include "ChantShapes.h"
#include "DspUtils.h"
#include "Four.h"
#include <algorithm>
#include <cmath>

namespace jousimies::dsp
{

/** Four throats with a mouth and a nose each. */
struct ChantMouth
{
    static constexpr int kFour = Four::kSize, kMost = 30, kNose = 18, kSways = 2;
    enum Limb { lips = 0, tip, back, numLimbs };                            // what can shut a mouth
    static constexpr float kSound = 35400.0f;                               // cm in a second, in warm damp air
    static constexpr float kFoldsGive = 0.90f, kFoldsHigh = 0.42f;          // what folds that are shut give back of a wave, and how much sooner the high of it is gone
    static constexpr float kCheeks = 0.955f;                                // what is left of a wave that passes the soft cheeks, three pieces behind the lips (see softAt)
    static constexpr float kFork = 8.2f;                                    // the nose leaves so far behind the lips (cm)
    static constexpr float kNoseLong = 11.4f, kNoseKeeps = 0.85f;           // how long it is, and what is left of a wave that passes either half of it
    static constexpr float kNoseDullHz = 300.0f, kNoseTop = 0.15f, kNoseHigh = 0.13f, kNoseLoud = 6.3f;          // all that is soft in there swallows whatever is higher, twice over: that tells an M from the vowels beside it
    static constexpr float kWindpipe = 14.7f, kLungsGive = 0.40f;           // from the folds to where the windpipe parts for the lungs (cm), and how much of a wave comes back from there
    static constexpr int   kBelow = 48;
    static constexpr int   kEvery = 8;                                      // no step is for more samples than that
    static constexpr int   kGlides = 8;                                     // a mouth that moves gets from one place to the next in so many steps
    static constexpr float kOpenWide = 6.0f;                                // lips and tongue are out of the way
    static constexpr float kShut = 1.0e-3f;                                 // as narrow as anything gets (cm2: a wave turns back whole)
    static constexpr float kJawLeaves = 0.15f;                              // a jaw that is up for a consonant never leaves less than that of a vowel's way out, or as much as the vowel has (cm2)
    static constexpr float kWallsHz = 80.0f, kWalls = 2.6f;                 // the neck and the cheeks let the lowest of a voice through
    static constexpr float kWallsFromHz = 60.0f, kWallsAtRestHz = 8.0f;     // but they sound only as they move. Air that stands behind a shut mouth or a tongue that taps presses them outward, and walls that are pressed are tense: whatever is slower than that stays inside, twice over (or every K at the end of a word and every tap of a long R would thump as it lets go). Under a vowel they are at rest and keep only what is slower than this: a held note has all of its ground tone
    static constexpr float kWallsTenseAt = 0.5f, kWallsLoudHz = 3.0f;       // they are half as tense as they get when what stands is that much of what has moved of late (and so slowly that is forgotten)
    static constexpr int   kWallsEvery = 4;                                 // how tense they are is settled once in so many steps (a power of two)
    static constexpr float kTeeth[numLimbs] = { 1.0f, 0.75f, 0.0f };        // so much of a hiss begins at the teeth, with next to no mouth in front of it

    static constexpr float kBends[numLimbs] = { 5.0f, 6.0f, 2.4f };         // how quickly there is more room beside the narrowest place (cm2 at 1 cm from it)

    /** One step of sound in the mouths for so many samples. It is as long as sound needs through two pieces. */
    static int  everyFor (float sampleRate) noexcept                        { return sampleRate > 120000.0f ? 8 : sampleRate > 60000.0f ? 4 : 2; }
    /** The joint in front of the cheeks. (Whatever swallows sound sits at an odd joint: what passes those is at hand between two steps.) */
    static int  softAt (int pieces) noexcept                                { return (pieces - 4) | 1; }

    // ---- who they are ---------------------------------------------------------------------
    float wide[3][kMost][kFour] = {};                                       // how wide they are for either vowel (the root of the area), from the folds to the lips; and for what the first one begins as
    bool  halves = false;                                                   // ... if it begins as another one
    float was[kMost][kFour] = {};                                           // ... and how wide they were for what they said before (see remember)
    float wave[kSways][kMost][kFour] = {};                                  // a throat that is wider or narrower by one of these has one resonance higher or lower, and hardly any other
    float first[kFour] = { 1, 1, 1, 1 };                                    // 1: as long as the longest in this row, 0: one of the shorter ones
    float head[kFour] = { 1, 1, 1, 1 };                                     // how large their heads are against a man's
    float noseTurns[kNose][kFour] = {};
    int   pieces = 0, start = 0, fork = 0, nose = 0;                        // how many pieces the longest has; where the shorter ones begin; where the nose leaves; how many pieces that has
    int   every = 2;                                                        // one step for so many samples
    float piece = 0.7375f;                                                  // how long one is (cm)
    float wallsBy = 0.01f, wallsFrom = 0.01f, wallsAtRest = 0.001f, wallsLoudBy = 0.001f, noseBy = 0.1f;
    int   wallsTurn = 0;
    int   below = 20;                                                       // so many steps from the folds to the lungs and back

    // ---- how the mouths stand ---------------------------------------------------------------
    struct Stand
    {
        float toThroat[kFour] = {}, toMouth[kFour] = {}, toNose[kFour] = {};      // what the three ways of the fork get
        float lipsHigh[kFour] = {};                                         // how much sooner the high of what the open lips give back is gone
        float portTurns[kFour] = {}, portKeeps[kFour] = {};                 // how much turns back behind the way to the nose, and what gets through it
        float keeps[numLimbs][kFour] = { { 1, 1, 1, 1 }, { 1, 1, 1, 1 }, { 1, 1, 1, 1 } };      // what is left of a wave in a narrow place
        float turns[kMost][kFour] = {};                                     // how much turns back where a piece begins
    };
    Stand stands, goal;                                                     // nothing in a mouth moves by leaps: it gets there in kGlides steps
    int   glides = 0;                                                       // so many of them are left
    float least[kFour] = { 1, 1, 1, 1 };                                    // the narrowest place (cm2)
    int   at[numLimbs] = {};                                                // the piece where that is
    bool  narrow[numLimbs] = {}, nasal = false;                             // it is that narrow; there is something in the nose

    // ---- the sound in them --------------------------------------------------------------------
    float up[kMost][kFour] = {}, down[kMost][kFour] = {};                   // on its way to the lips (between two steps: in the odd pieces), on its way back (in the even ones)
    float noseUp[kNose][kFour] = {}, noseDown[kNose][kFour] = {};
    float atFolds[kFour] = {}, atLips[kFour] = {}, atNose[kFour] = {}, walls[kFour] = {}, wallsStill[2][kFour] = {}, wallsLoud[kFour] = {}, wallsRate[kFour] = {}, noseLow[kFour] = {}, noseLower[kFour] = {};
    float windpipe[kBelow][kFour] = {};
    int   breathAt = 0;
    float last[kFour] = {}, one[2][2][kFour] = {}, whole[kFour] = {};       // see spread
    float teeth[kEvery][kFour] = {};                                        // what began at the teeth in the last step

    /** Nothing sounds in them. */
    void silence() noexcept
    {
        std::fill (&up[0][0], &up[0][0] + kMost * kFour, 0.0f);
        std::fill (&down[0][0], &down[0][0] + kMost * kFour, 0.0f);
        quietNose();
        std::fill (&windpipe[0][0], &windpipe[0][0] + kBelow * kFour, 0.0f);
        for (auto* x : { atFolds, atLips, walls, wallsStill[0], wallsStill[1], wallsLoud, wallsRate, last, one[0][0], one[0][1], one[1][0], one[1][1], whole }) std::fill (x, x + kFour, 0.0f);
        std::fill (&teeth[0][0], &teeth[0][0] + kEvery * kFour, 0.0f);
        breathAt = 0;
        wallsTurn = 0;
    }
    void quietNose() noexcept
    {
        std::fill (&noseUp[0][0], &noseUp[0][0] + kNose * kFour, 0.0f);
        std::fill (&noseDown[0][0], &noseDown[0][0] + kNose * kFour, 0.0f);
        for (auto* x : { atNose, noseLow, noseLower }) std::fill (x, x + kFour, 0.0f);
        nasal = false;
    }

    //==============================================================================
    /** Settles how long the throats of this row are: when a note begins, and never while it sounds. */
    void measure (float sampleRate, float longest, float shorter) noexcept
    {
        every  = everyFor (sampleRate);
        piece  = kSound * 0.5f * (float) every / sampleRate;
        pieces = std::clamp ((int) std::lround (longest / piece), 12, kMost);
        start  = std::clamp (pieces - (int) std::lround (shorter / piece), 0, pieces / 2 - 3);
        fork   = std::clamp (pieces - (int) std::lround (kFork / piece), start + 3, pieces - 4);
        nose   = std::clamp ((int) std::lround (kNoseLong / piece), 6, kNose);
        wallsBy = 1.0f - std::exp (-kTwoPi * kWallsHz * (float) every / sampleRate);
        wallsFrom = 1.0f - std::exp (-kTwoPi * kWallsFromHz * (float) every / sampleRate);
        wallsAtRest = 1.0f - std::exp (-kTwoPi * kWallsAtRestHz * (float) every / sampleRate);
        wallsLoudBy = 1.0f - std::exp (-kTwoPi * kWallsLoudHz * (float) (kWallsEvery * every) / sampleRate);
        noseBy  = 1.0f - std::exp (-kTwoPi * kNoseDullHz * (float) every / sampleRate);
        below   = std::clamp ((int) std::lround (kWindpipe / piece), 4, kBelow);
        breathAt = 0;
        for (int i = 2; i < nose; ++i)
        {
            const float a = noseArea ((float) (i - 2) / (float) (nose - 2)), b = noseArea ((float) (i - 1) / (float) (nose - 2));
            Four ((a - b) / (a + b)).to (noseTurns[i]);
        }
    }

    /** How long a throat of this kind is (0 a bass .. 6 a soprano, and all that lies between). */
    static float longFor (float kind) noexcept
    {
        using namespace ChantShapes;
        const float x = clampf (kind, 0.0f, (float) (kKinds - 1) - 0.001f);
        const int   k = (int) x;
        return kLong[k * kSteps] + (x - (float) k) * (kLong[(k + 1) * kSteps] - kLong[k * kSteps]);
    }

    /** Which of the throats of ChantShapes.h it has: the nearest one. There are three between each kind of voice and the next, or a line that goes from
        one to the other would change its singer from one key to the next. (The mean of two shapes would be a third one that says something else: two
        tongues that arch in different places leave no arch at all between them.) */
    static int   nearestTo (float kind) noexcept { return std::clamp ((int) std::lround (kind * (float) ChantShapes::kSteps), 0, ChantShapes::kThroats - 1); }
    /** Where one of its resonances lies (Hz). */
    static float hzFor (float kind, int vowel, int resonance) noexcept
    {
        const float x = clampf (kind * (float) ChantShapes::kSteps, 0.0f, (float) (ChantShapes::kThroats - 1) - 0.001f);
        const int   k = (int) x;
        return ChantShapes::kHz[k][vowel][resonance] + (x - (float) k) * (ChantShapes::kHz[k + 1][vowel][resonance] - ChantShapes::kHz[k][vowel][resonance]);
    }
    /** How far the nearest throat has to be bent for that: this much, for one of its resonances. */
    static float bendsBy (float kind, int vowel, int resonance) noexcept
    {
        const int own = nearestTo (kind);
        return hzFor (kind, vowel, resonance) * longFor (kind) / (ChantShapes::kHz[own][vowel][resonance] * ChantShapes::kLong[own]) - 1.0f;
    }

    /** Whose mouth it is. kind: as above. off: how far each of the first five resonances is from the rule (0.05: five in a hundred
        higher). second: one of the shorter ones of this row. opens: how far the mouth opens for a note that lies above the
        first resonance of its vowel, for either vowel: 0 .. 1 as for an A. */
    struct Person { float kind = 0.0f, size = 1.0f, off[3][5] = {}, opens[3] = { 0, 0, 0 }, fronts[3] = { 0, 0, 0 }; int vowel[3] = { 0, 0, 0 }; bool second = false; };

    void shapeFor (int who, const Person& p) noexcept
    {
        const int   throat = nearestTo (p.kind), rate = std::abs (kSound / piece - ChantShapes::kRate[0]) <= std::abs (kSound / piece - ChantShapes::kRate[1]) ? 0 : 1;
        const int   from = p.second ? start : 0, n = pieces - from;
        first[who] = p.second ? 0.0f : 1.0f;
        head[who]  = p.size;
        const auto row = [&] (int v, float x)                                           // how wide this kind of voice is there (x: 0 folds .. 1 lips)
        {
            const int    many = ChantShapes::kPipes[rate][throat];
            const float  y = clampf (x * (float) many - 0.5f, 0.0f, (float) many - 1.001f);
            const float* a = ChantShapes::kArea[rate][throat][v];
            const int    j = (int) y;
            return a[j] + (y - (float) j) * (a[j + 1] - a[j]);
        };
        for (int i = 0; i < pieces; ++i)
        {
            const float x = ((float) std::max (0, i - from) + 0.5f) / (float) n;
            // (cosines of one, three, five .. times the same angle, each from the two before it)
            float c[5];
            c[0] = std::cos (kPi * x);
            const float twice = 4.0f * c[0] * c[0] - 2.0f;
            c[1] = (twice - 1.0f) * c[0];
            for (int w = 2; w < 5; ++w) c[w] = twice * c[w - 1] - c[w - 2];
            for (int w = 0; w < kSways; ++w) wave[w][i][who] = -c[w];         // (of the root of the area: half of what the area itself has to change by)
            for (int ab = 0; ab < (halves ? 3 : 2); ++ab)
            {
                const int v = p.vowel[ab];
                float area = row (v, x), bend = 0.0f;
                if (p.opens[ab] > 0.0f) area += (row (0, x) - area) * p.opens[ab];
                if (p.fronts[ab] > 0.0f) area += (row (5, x) - area) * p.fronts[ab];
                for (int w = 0; w < 5; ++w) bend -= p.off[ab][w] * c[w];
                wide[ab][i][who] = std::sqrt (area) * std::max (0.4f, 1.0f + bend);
            }
        }
    }

    //==============================================================================
    /** What lips and tongue leave open: how far they are from where they touch (cm2, under nothing: pressed on), how much is left
        when they do (cm2: the groove of an S, the sides of an L), and how far behind the lips it is (cm, in a man's head). */
    struct Finger { Four room, least, where; };

    /** Two other vowels are about to be put into these mouths (shapeFor), and nothing in a mouth moves by leaps: what it says now is
        where it comes from. (vowel, comes: as in the last call of stand) */
    void remember (Four vowel, Four comes) noexcept
    {
        for (int i = 0; i < pieces; ++i)
        {
            const Four now = says (i, vowel);
            (now + (Four::from (was[i]) - now) * comes).to (was[i]);
        }
    }

    /** How wide this piece is for what they say. vowel: 0 the first one .. 1 the second, and -1 what the first one begins as. */
    Four says (int i, Four vowel) const noexcept
    {
        const Four a = Four::from (wide[0][i]), b = Four::from (wide[1][i]);
        if (! halves) return a + (b - a) * vowel;
        return a + (b - a) * greater (0.0f, vowel) + (Four::from (wide[2][i]) - a) * greater (0.0f, 0.0f - vowel);
    }

    /** How the mouths are to stand from now on. vowel: as above. comes: 1 it still says what it said before .. 0 it is one of these two. port: how wide the way to the nose is (cm2). wider: how much
        further open than usual the mouth is held. sway: how far their first resonances stray by themselves. atOnce: they have been there all the time. */
    void stand (Four vowel, Four comes, const Finger (&finger)[numLimbs], Four port, Four wider, const Four (&sway)[kSways], bool atOnce) noexcept
    {
        const bool onItsWay = comes.sum() > 1.0e-3f;
        Four area[kMost], narrowest = kOpenWide, room[numLimbs], where[numLimbs];
        const Four size = Four::from (head);
        bool used[numLimbs];
        for (int l = 0; l < numLimbs; ++l)
        {
            const Four r = finger[l].room;
            float now[kFour], place[kFour];
            r.to (now);
            used[l] = *std::min_element (now, now + kFour) < 0.95f * kOpenWide;
            narrow[l] = false;
            Four (1.0f).to (goal.keeps[l]);
            if (! used[l]) continue;
            room[l]  = r * (1.0f + 0.04f * greater (r, 0.0f) * greater (r, 0.0f));      // (out of the way for good, however wide a mouth is)
            where[l] = finger[l].where * size;
            const Four left = finger[l].least + greater (r, 0.0f), part = left * (1.0f / 0.06f);
            (1.0f - 0.6f / (1.0f + part * part)).to (goal.keeps[l]);
            left.to (now);
            where[l].to (place);
            narrow[l] = *std::min_element (now, now + kFour) < 0.9f;
            at[l] = std::clamp (pieces - 1 - (int) (0.25f * (place[0] + place[1] + place[2] + place[3]) / piece), fork + 1, pieces - 1);
        }
        for (int i = 0; i < pieces; ++i)
        {
            Four now = says (i, vowel);
            if (onItsWay) now = now + (Four::from (was[i]) - now) * comes;
            const Four d = now * (1.0f + sway[0] * Four::from (wave[0][i]) + sway[1] * Four::from (wave[1][i]));
            Four w = d * d;
            if (i >= fork)
            {
                const float behind = ((float) (pieces - 1 - i) + 0.5f) * piece, front = std::max (0.0f, 1.0f - behind * (1.0f / kFork));
                w = greater (w * (1.0f + wider * (front * front)), lesser (w, kJawLeaves));
                for (int l = 0; l < numLimbs; ++l)
                {
                    if (! used[l]) continue;
                    const Four beside = greater (0.0f, abs (behind - where[l]) - 0.5f * piece);
                    w = lesser (w, finger[l].least + greater (0.0f, room[l] + kBends[l] * beside * beside));
                }
                w = greater (w, kShut);
                narrowest = lesser (narrowest, w);
            }
            area[i] = w;
        }
        narrowest.to (least);
        const Four lead = Four::from (first);
        for (int i = 1; i < pieces; ++i)
        {
            const Four t = (area[i - 1] - area[i]) / (area[i - 1] + area[i]);
            (i <= start ? t * lead : t).to (goal.turns[i]);                      // (below the folds of the shorter ones there is nothing)
        }
        lipsBack (area[pieces - 1]).to (goal.lipsHigh);

        // The way to the nose
        const Four open = greater (port, 0.0f), all = 2.0f / (area[fork - 1] + area[fork] + open);
        (area[fork - 1] * all).to (goal.toThroat);
        (area[fork] * all).to (goal.toMouth);
        (open * all).to (goal.toNose);
        const Four through = open + 1.0e-4f, small = open * (1.0f / 0.06f);
        ((through - noseArea (0.0f)) / (through + noseArea (0.0f))).to (goal.portTurns);
        (1.0f - 0.6f / (1.0f + small * small)).to (goal.portKeeps);
        glides = atOnce ? 1 : kGlides;
        if (atOnce) goOn();
    }

    /** One step further to where they have to stand. */
    void goOn() noexcept
    {
        if (glides <= 0) return;
        const float part = 1.0f / (float) glides--;
        const auto  go = [part] (float* x, const float* there) { const Four a = Four::from (x); (a + (Four::from (there) - a) * part).to (x); };
        go (stands.toThroat, goal.toThroat);    go (stands.toMouth, goal.toMouth);      go (stands.toNose, goal.toNose);       go (stands.lipsHigh, goal.lipsHigh);
        go (stands.portTurns, goal.portTurns);  go (stands.portKeeps, goal.portKeeps);
        for (int l = 0; l < numLimbs; ++l) go (stands.keeps[l], goal.keeps[l]);
        for (int i = 1; i < pieces; ++i) go (stands.turns[i], goal.turns[i]);
    }

    /** How wide the nose is (both sides together), x: 0 right behind the way into it .. 1 the nostrils (cm2). */
    static float noseArea (float x) noexcept
    {
        constexpr float has[8] = { 1.6f, 3.4f, 4.6f, 4.2f, 3.4f, 2.6f, 1.8f, 1.2f };
        const float y = clampf (x, 0.0f, 0.9999f) * 7.0f;
        const int   j = (int) y;
        return has[j] + (y - (float) j) * (has[j + 1] - has[j]);
    }
    /** How much sooner the high of what lips as open as that give back is gone. */
    static Four lipsBack (Four area) noexcept                               { const Four x = area / (area + 2.0f); return 0.016f + x * (0.15f + 0.21f * x); }

    //==============================================================================
    /** How much of a steady tone gets out of the mouths (its power, against what the folds send up) as they stand for this vowel (0 or 1)
        with nothing in the way. Worked out backwards: from one tone at the lips, piece by piece, to what the folds have to send for it. */
    Four passes (int vowel, float hz, float sampleRate, const Four* sway = nullptr) const noexcept
    {
        struct Tone { Four re, im; };
        const float turn = kPi * hz * (float) every / sampleRate, c = std::cos (turn), s = std::sin (turn), c2 = c * c - s * s, s2 = 2.0f * c * s;
        const auto later  = [c, s] (Tone x) { return Tone { x.re * c + x.im * s, x.im * c - x.re * s }; };           // (through one piece)
        const auto sooner = [c, s] (Tone x) { return Tone { x.re * c - x.im * s, x.im * c + x.re * s }; };
        const auto dull   = [c2, s2] (Tone x, Four keeps)                                                            // (the high of it is gone sooner)
        {
            const Four a = 1.0f - keeps * c2, b = keeps * s2, all = (1.0f - keeps) / (a * a + b * b);
            return Tone { (x.re * a + x.im * b) * all, (x.im * a - x.re * b) * all };
        };
        const auto area   = [&] (int i) { Four w = Four::from (wide[vowel][i]); if (sway != nullptr) w = greater (0.05f, w * (1.0f + sway[0] * Four::from (wave[0][i]) + sway[1] * Four::from (wave[1][i]))); return w * w; };
        const auto needed = [&] (Tone up, Tone down)
        {
            const Tone sent = sooner (up), back = dull (down, kFoldsHigh);
            const Four re = sent.re - kFoldsGive * back.re, im = sent.im - kFoldsGive * back.im;
            return re * re + im * im;
        };

        Four now = area (pieces - 1), needs = 1.0f;
        Tone up { 1.0f, 0.0f }, gone = dull (up, lipsBack (now)), sounds { 1.0f + 0.95f * gone.re, 0.95f * gone.im }, down = later ({ -0.95f * gone.re, -0.95f * gone.im });
        for (int i = pieces - 1; i > 0; --i)
        {
            if (i == fork - 2)
            {
                const auto moves = [&] (Tone x) { const Tone still = dull (x, 1.0f - wallsAtRest); return Tone { x.re - still.re, x.im - still.im }; };
                const Tone w = moves (moves (dull ({ up.re + down.re, up.im + down.im }, 1.0f - wallsBy)));
                sounds = { sounds.re + kWalls * w.re, sounds.im + kWalls * w.im };
            }
            if (i == start) needs = needed (up, down);                      // (here are the folds of the shorter ones)
            const Four next = area (i - 1), t = (next - now) / (next + now), less = 1.0f / (1.0f - t);
            const float soft = i == softAt (pieces) ? kCheeks : 1.0f;
            const Tone was = sooner (up);
            up   = { (was.re * (1.0f / soft) + t * down.re) * less, (was.im * (1.0f / soft) + t * down.im) * less };
            down = later ({ soft * ((1.0f + t) * down.re + t * up.re), soft * ((1.0f + t) * down.im + t * up.im) });
            now  = next;
        }
        const Four lead = Four::from (first);
        needs = needs + lead * (needed (up, down) - needs);
        return (sounds.re * sounds.re + sounds.im * sounds.im) / needs;
    }

    //==============================================================================
    /** One step of sound. voice: what the folds send up. breath: what the lungs send up below them, and open: how much of that gets by.
        give: what the folds give back of what comes down. inside: the part of a hiss that begins within the mouth, right in front of the
        lips, the tip and the back of the tongue, wherever `hisses` says so (nullptr: nowhere). What leaves the mouth and the nose comes back. */
    Four step (Four voice, Four breath, Four open, Four give, const Four (&inside)[numLimbs], const bool* hisses) noexcept
    {
        const int n = pieces;

        // The folds. (Those of the shorter throats sit further up: at the odd piece and the even one that lie next to them)
        const Four lead = Four::from (first);
        const int  shortUp = (start - 1) | 1, shortDown = start & ~1;
        const Four falls = start > 0 ? Four::from (down[0]) * lead + Four::from (down[shortDown]) * (1.0f - lead) : Four::from (down[0]);
        const Four low = falls + kFoldsHigh * (Four::from (atFolds) - falls);
        low.to (atFolds);
        const Four stream = breath - kLungsGive * Four::from (windpipe[breathAt]);
        stream.to (windpipe[breathAt]);
        if (++breathAt >= below) breathAt = 0;
        const Four rises = voice + stream * open + give * low;
        if (start > 0) (rises + lead * (Four::from (up[shortUp]) - rises)).to (up[shortUp]);

        // A hiss begins at the joint in front of the narrow place, up and down from there
        const auto begins = [&] (bool odd)
        {
            for (int f = 0; f < numLimbs; ++f)
            {
                const int j = at[f] + 1;
                if (! narrow[f] || ! hisses[f] || ((j & 1) != 0) != odd || j >= n) continue;
                float* above = odd ? up[j] : up[j - 1], * under = odd ? down[j - 1] : down[j];
                (Four::from (above) + inside[f]).to (above);
                (Four::from (under) - inside[f]).to (under);
            }
        };
        if (hisses != nullptr) begins (false);

        // The lips, and then every joint on the way down: an even one, and the odd one above it. Each hands on what comes from either
        // side, and takes back what turns there.
        const auto even = [this] (int i, Four& fromBelow, Four& fromAbove)            // (what it sends up and down comes back in the two)
        {
            const Four r = Four::from (up[i - 1]), l = Four::from (down[i]), w = Four::from (stands.turns[i]) * (r + l);
            fromBelow = r - w;
            fromAbove = l + w;
        };
        const auto odd = [this] (int i, Four r, Four l)
        {
            const Four w = Four::from (stands.turns[i]) * (r + l);
            (r - w).to (up[i]);
            (l + w).to (down[i - 1]);
        };
        Four arrives, l;
        int  i = (n - 1) | 1;
        if (i == n) { even (n - 1, arrives, l); i = n - 2; }
        else arrives = Four::from (up[n - 1]);
        const bool barely = narrow[lips] && at[lips] == n - 1 && (n & 1) != 0;        // (the last piece itself is the narrow place, and what is in it is not at hand later on)
        if (barely) arrives = arrives * Four::from (stands.keeps[lips]);
        const Four gone = arrives + Four::from (stands.lipsHigh) * (Four::from (atLips) - arrives), returns = -0.95f * gone;
        gone.to (atLips);
        if (i == n - 2) (barely ? returns * Four::from (stands.keeps[lips]) : returns).to (down[n - 1]);
        else l = returns;
        Four sounds = arrives - returns;
        const auto hand = [&] (int to)
        {
            for (; i > to; i -= 2)
            {
                Four r, next;
                even (i - 1, r, next);
                odd (i, r, l);
                l = next;
            }
        };
        if (nasal)
        {
            // (at the fork there are three ways)
            const Four side = Four::from (noseDown[0]);
            Four in;
            if ((fork & 1) != 0)
            {
                hand (fork);
                Four r, next;
                even (fork - 1, r, next);
                const Four all = r + l + side;
                (Four::from (stands.toMouth) * all - l).to (up[fork]);
                (Four::from (stands.toThroat) * all - r).to (down[fork - 1]);
                in = Four::from (stands.toNose) * all - side;
                l = next;
            }
            else
            {
                hand (fork + 1);
                const Four r = Four::from (up[fork - 1]), above = Four::from (down[fork]), all = r + above + side;
                odd (fork + 1, Four::from (stands.toMouth) * all - above, l);
                in = Four::from (stands.toNose) * all - side;
                l = Four::from (stands.toThroat) * all - r;
            }
            i -= 2;
            sounds = sounds + throughNose (in);
        }
        hand (1);
        odd (1, rises, l);

        // Soft cheeks
        const int soft = softAt (n);
        (Four::from (up[soft]) * kCheeks).to (up[soft]);
        (Four::from (down[soft - 1]) * kCheeks).to (down[soft - 1]);

        // What a narrow place swallows: only of what goes through it. So at the odd joint at its one end or the other the two
        // that came are found again from the two that left (their sum is the same), and part once more.
        for (int f = 0; f < numLimbs; ++f)
        {
            const int j = at[f] | 1;
            if (! narrow[f] || j >= n) continue;
            const Four stays = Four::from (stands.keeps[f]), below = j == at[f] ? Four (1.0f) : stays, above = j == at[f] ? stays : Four (1.0f);
            const Four t = Four::from (stands.turns[j]), u = Four::from (up[j]), d = Four::from (down[j - 1]), w = t * (u + d);
            const Four r = (u + w) * below, back = (d - w) * above, again = t * (r + back);
            ((r - again) * above).to (up[j]);
            ((back + again) * below).to (down[j - 1]);
        }
        if (hisses != nullptr) begins (true);

        // The neck and the cheeks (what presses on them two pieces below the fork: at the odd end of that piece)
        const int  in = (fork - 2) | 1;
        const Four t = Four::from (stands.turns[in]), w0 = Four::from (walls);
        const Four w1 = w0 + wallsBy * ((in == fork - 2 ? 1.0f - t : 1.0f + t) * (Four::from (up[in]) + Four::from (down[in - 1])) - w0);
        w1.to (walls);
        // (what stands still in there is not heard, and it makes them tense: by how much of it there is beside what has moved of late.
        //  That is looked at every fourth step, for it changes slowly. Something is added to both before they are squared: next to
        //  nothing times itself is a number that a processor is slow with.)
        const Four s0 = Four::from (wallsStill[0]);
        if ((wallsTurn++ & (kWallsEvery - 1)) == 0)
        {
            const Four loud = Four::from (wallsLoud) + wallsLoudBy * (abs (w1 - s0) + 1.0e-15f - Four::from (wallsLoud));
            const Four stands = abs (s0) + 1.0e-12f, heard = kWallsTenseAt * loud + 1.0e-9f;
            (wallsAtRest + (wallsFrom - wallsAtRest) * (stands * stands / (stands * stands + heard * heard))).to (wallsRate);
            loud.to (wallsLoud);
        }
        const Four by = Four::from (wallsRate), still = s0 + by * (w1 - s0), moves = w1 - still;
        const Four stillToo = Four::from (wallsStill[1]) + by * (moves - Four::from (wallsStill[1]));
        still.to (wallsStill[0]);
        stillToo.to (wallsStill[1]);
        return sounds + kWalls * (moves - stillToo);
    }

    /** From steps to samples: so many of them for each step (`every`). Two chains of delays let every tone through as loud as it is, the one for the
        even samples and the other for the odd ones; together they keep what lies below a quarter of 48 kHz (or 44.1) and hold back its
        mirror, by 46 dB. Above 60 kHz straight lines lie between those samples. About two samples pass on the way. */
    template <int many>
    void spread (Four x, Four* y) noexcept
    {
        constexpr float by[2][2] = { { 0.04158f, 0.55651f }, { 0.24116f, 0.85364f } };
        constexpr int   times = many / 2;
        const Four before = Four::from (last);
        Four now = Four::from (whole);
        for (int k = 0; k < 2; ++k)
        {
            const Four was1 = Four::from (one[k][0]), was2 = Four::from (one[k][1]), y1 = by[k][0] * (x - was1) + before, y2 = by[k][1] * (y1 - was2) + was1;
            y1.to (one[k][0]);
            y2.to (one[k][1]);
            const Four rises = (y2 - now) * (1.0f / (float) times);
            for (int t = 0; t < times - 1; ++t) { now = now + rises; *y++ = now; }
            *y++ = now = y2;
        }
        x.to (last);
        now.to (whole);
    }

private:
    /** The nose. in: what goes into it. (Seen from the fork its first joint is an odd one: here the odd ones come first.) */
    Four throughNose (Four in) noexcept
    {
        const int  n = nose;
        const Four stays = Four::from (stands.portKeeps);
        const auto odd = [this] (int i, Four r, Four& up1, Four& down1)
        {
            const Four l = Four::from (noseDown[i]), w = Four::from (noseTurns[i]) * (r + l);
            up1   = r - w;
            down1 = l + w;
        };
        Four arrives, l;
        int  i = (n - 1) & ~1;
        if (i == n - 2) odd (n - 1, Four::from (noseUp[n - 2]), arrives, l);
        else arrives = Four::from (noseUp[n - 1]);
        const Four gone = arrives + kNoseHigh * (Four::from (atNose) - arrives), returns = -0.95f * gone;
        gone.to (atNose);
        if (i == n - 2) returns.to (noseDown[n - 1]);
        else l = returns;
        for (; i > 0; i -= 2)
        {
            Four r, next;
            if (i > 2) odd (i - 1, Four::from (noseUp[i - 2]), r, next);
            else
            {
                const Four from = in * stays, back = Four::from (noseDown[1]), w = Four::from (stands.portTurns) * (from + back);
                r = from - w;
                next = (back + w) * stays;
            }
            const Four w = Four::from (noseTurns[i]) * (r + l);
            (r - w).to (noseUp[i]);
            (l + w).to (noseDown[i - 1]);
            l = next;
        }
        l.to (noseDown[0]);
        for (int j : { (n / 2) & ~1, (n - 2) & ~1 })
        {
            (Four::from (noseUp[j]) * kNoseKeeps).to (noseUp[j]);
            (Four::from (noseDown[j - 1]) * kNoseKeeps).to (noseDown[j - 1]);
        }
        const Four out = (arrives - returns) * kNoseLoud, soft = Four::from (noseLow), now = soft + noseBy * (out - soft);
        const Four softer = Four::from (noseLower), then = softer + noseBy * (now - softer);
        now.to (noseLow);
        then.to (noseLower);
        return then + kNoseTop * (out - now);
    }
};

} // namespace jousimies::dsp
