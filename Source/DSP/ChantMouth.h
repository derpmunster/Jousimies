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
    vowel is the shape of the pipe. Lips, the tip and the back of the tongue come down on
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
    static constexpr int kFour = Four::kSize, kMost = 30, kNose = 18, kSways = 3;
    enum Limb { lips = 0, tip, back, numLimbs };                            // what can shut a mouth
    static constexpr float kSound = 35400.0f;                               // cm in a second, in warm damp air
    static constexpr float kFoldsGive = 0.90f, kFoldsHigh = 0.20f;          // what folds that are shut give back of a wave, and how much sooner the high of it is gone
    static constexpr float kCheeks = 0.94f;                                 // what is left of a wave that passes the soft cheeks, three pieces behind the lips
    static constexpr float kFork = 8.2f;                                    // the nose leaves so far behind the lips (cm)
    static constexpr float kNoseLong = 11.4f, kNoseKeeps = 0.85f;           // how long it is, and what is left of a wave that passes either half of it
    static constexpr float kNoseDullHz = 200.0f, kNoseLoud = 2.5f;          // all that is soft in there swallows whatever is higher
    static constexpr float kWindpipe = 14.7f, kLungsGive = 0.40f;           // from the folds to where the windpipe parts for the lungs (cm), and how much of a wave comes back from there
    static constexpr int   kBelow = 96;
    static constexpr float kOpenWide = 6.0f;                                // lips and tongue are out of the way
    static constexpr float kShut = 1.0e-3f;                                 // as narrow as anything gets (cm2: a wave turns back whole)
    static constexpr float kWallsHz = 80.0f, kWalls = 2.6f;                 // the neck and the cheeks let the lowest of a voice through
    static constexpr float kTeeth[numLimbs] = { 1.0f, 0.75f, 0.0f };        // so much of a hiss begins at the teeth, with next to no mouth in front of it

    static constexpr float kBends[numLimbs] = { 5.0f, 6.0f, 2.4f };         // how quickly there is more room beside the narrowest place (cm2 at 1 cm from it)

    /** The mouths are cut into so many pieces for a second of sound. */
    static int  stepsFor (float sampleRate) noexcept                        { return sampleRate > 120000.0f ? 4 : sampleRate > 60000.0f ? 2 : 1; }

    // ---- who they are ---------------------------------------------------------------------
    float wide[2][kMost][kFour] = {};                                       // how wide they are for either vowel (the root of the area), from the folds to the lips
    float wave[kSways][kMost][kFour] = {};                                  // a throat that is wider or narrower by one of these has one resonance higher or lower, and hardly any other
    float first[kFour] = { 1, 1, 1, 1 };                                    // 1: as long as the longest in this row, 0: one of the shorter ones
    float head[kFour] = { 1, 1, 1, 1 };                                     // how large their heads are against a man's
    float noseTurns[kNose] = {};
    int   pieces = 0, start = 0, fork = 0, nose = 0;                        // how many pieces the longest has; where the shorter ones begin; where the nose leaves; how many pieces that has
    int   steps = 1;                                                        // one step of the pipes for so many samples
    float piece = 0.7375f;                                                  // how long one is (cm)
    float wallsBy = 0.01f, noseBy = 0.1f;
    int   below = 40;                                                       // so many steps from the folds to the lungs and back

    // ---- how the mouths stand ---------------------------------------------------------------
    float turns[kMost][kFour] = {};                                         // how much turns back where a piece begins
    float toThroat[kFour] = {}, toMouth[kFour] = {}, toNose[kFour] = {};    // what the three ways of the fork get
    float lipsHigh[kFour] = {};                                             // how much sooner the high of what the open lips give back is gone
    float least[kFour] = { 1, 1, 1, 1 };                                    // the narrowest place (cm2)
    float portTurns[kFour] = {}, portKeeps[kFour] = {};                     // how much turns back behind the way to the nose, and what gets through it
    float keeps[numLimbs][kFour] = {};                                      // what is left of a wave in a narrow place
    int   at[numLimbs] = {};                                                // the piece where that is
    bool  narrow[numLimbs] = {}, nasal = false;                             // it is that narrow; there is something in the nose

    // ---- the sound in them --------------------------------------------------------------------
    float up[kMost][kFour] = {}, down[kMost][kFour] = {};                   // on its way to the lips, on its way back
    float noseUp[kNose][kFour] = {}, noseDown[kNose][kFour] = {};
    float atFolds[kFour] = {}, atLips[kFour] = {}, atNose[kFour] = {}, walls[kFour] = {}, noseLow[kFour] = {};
    float windpipe[kBelow][kFour] = {};
    int   breathAt = 0;
    float sent[kFour] = {}, blown[kFour] = {}, out[kFour] = {}, before[kFour] = {};      // (only where one step is more than one sample)
    int   turn = 0;

    /** Nothing sounds in them. */
    void silence() noexcept
    {
        std::fill (&up[0][0], &up[0][0] + kMost * kFour, 0.0f);
        std::fill (&down[0][0], &down[0][0] + kMost * kFour, 0.0f);
        quietNose();
        std::fill (&windpipe[0][0], &windpipe[0][0] + kBelow * kFour, 0.0f);
        for (auto* x : { atFolds, atLips, walls, sent, blown, out, before }) std::fill (x, x + kFour, 0.0f);
        turn = breathAt = 0;
    }
    void quietNose() noexcept
    {
        std::fill (&noseUp[0][0], &noseUp[0][0] + kNose * kFour, 0.0f);
        std::fill (&noseDown[0][0], &noseDown[0][0] + kNose * kFour, 0.0f);
        for (auto* x : { atNose, noseLow }) std::fill (x, x + kFour, 0.0f);
        nasal = false;
    }

    //==============================================================================
    /** Settles how long the throats of this row are: when a note begins, and never while it sounds. */
    void measure (float sampleRate, float longest, float shorter) noexcept
    {
        steps  = stepsFor (sampleRate);
        piece  = kSound * (float) steps / sampleRate;
        pieces = std::clamp ((int) std::lround (longest / piece), 12, kMost);
        start  = std::clamp (pieces - (int) std::lround (shorter / piece), 0, pieces / 2 - 3);
        fork   = std::clamp (pieces - (int) std::lround (kFork / piece), start + 3, pieces - 4);
        nose   = std::clamp ((int) std::lround (kNoseLong / piece), 6, kNose);
        wallsBy = 1.0f - std::exp (-kTwoPi * kWallsHz * (float) steps / sampleRate);
        noseBy  = 1.0f - std::exp (-kTwoPi * kNoseDullHz * (float) steps / sampleRate);
        below   = std::clamp ((int) std::lround (2.0f * kWindpipe / piece), 8, kBelow);
        breathAt = 0;
        for (int i = 2; i < nose; ++i)
        {
            const float a = noseArea ((float) (i - 2) / (float) (nose - 2)), b = noseArea ((float) (i - 1) / (float) (nose - 2));
            noseTurns[i] = (a - b) / (a + b);
        }
        turn = 0;
    }

    /** How long a throat of this kind is (0 a bass .. 3 a soprano, and all that lies between). */
    static float longFor (float kind) noexcept
    {
        const float x = clampf (kind, 0.0f, (float) (ChantShapes::kKinds - 1) - 0.001f);
        const int   k = (int) x;
        return ChantShapes::kLong[k] + (x - (float) k) * (ChantShapes::kLong[k + 1] - ChantShapes::kLong[k]);
    }

    /** Whose mouth it is. kind: as above. off: how far each of the first five resonances is from the rule (0.05: five in a hundred
        higher). second: one of the shorter ones of this row. opens: how far the mouth opens for a note that lies above the
        first resonance of its vowel, for either vowel: 0 .. 1 as for an A. */
    struct Person { float kind = 0.0f, size = 1.0f, off[2][5] = {}, opens[2] = { 0, 0 }; int vowel[2] = { 0, 0 }; bool second = false; };

    void shapeFor (int who, const Person& p) noexcept
    {
        const float x0 = clampf (p.kind, 0.0f, (float) (ChantShapes::kKinds - 1) - 0.001f), t = x0 - (float) (int) x0;
        const int   k = (int) x0, rate = std::abs (kSound / piece - ChantShapes::kRate[0]) <= std::abs (kSound / piece - ChantShapes::kRate[1]) ? 0 : 1;
        const int   from = p.second ? start : 0, n = pieces - from;
        first[who] = p.second ? 0.0f : 1.0f;
        head[who]  = p.size;
        const auto row = [&] (int kind, int v, float x)                     // how wide this kind of voice is there (x: 0 folds .. 1 lips)
        {
            const int   many = ChantShapes::kPipes[rate][kind];
            const float y = clampf (x * (float) many - 0.5f, 0.0f, (float) many - 1.001f);
            const float* a = ChantShapes::kArea[rate][kind][v];
            const int   j = (int) y;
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
            for (int ab = 0; ab < 2; ++ab)
            {
                const int v = p.vowel[ab];
                float area = row (k, v, x) * (1.0f - t) + row (k + 1, v, x) * t, bend = 0.0f;
                if (p.opens[ab] > 0.0f) area += (row (k, 0, x) * (1.0f - t) + row (k + 1, 0, x) * t - area) * p.opens[ab];
                for (int w = 0; w < 5; ++w) bend -= p.off[ab][w] * c[w];
                wide[ab][i][who] = std::sqrt (area) * std::max (0.4f, 1.0f + bend);
            }
        }
    }

    //==============================================================================
    /** What lips and tongue leave open: how far they are from where they touch (cm2, under nothing: pressed on), how much is left
        when they do (cm2: the groove of an S, the sides of an L), and how far behind the lips it is (cm, in a man's head). */
    struct Finger { Four room, least, where; };

    /** The mouths as they stand now. vowel: 0 the first one .. 1 the second. port: how wide the way to the nose is (cm2). wider: how much
        further open than usual the mouth is held. sway: how far their first resonances stray by themselves. */
    void stand (Four vowel, const Finger (&finger)[numLimbs], Four port, Four wider, const Four (&sway)[kSways]) noexcept
    {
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
            if (! used[l]) continue;
            room[l]  = r * (1.0f + 0.04f * greater (r, 0.0f) * greater (r, 0.0f));      // (out of the way for good, however wide a mouth is)
            where[l] = finger[l].where * size;
            const Four left = finger[l].least + greater (r, 0.0f), part = left * (1.0f / 0.06f);
            (1.0f - 0.6f / (1.0f + part * part)).to (keeps[l]);
            left.to (now);
            where[l].to (place);
            narrow[l] = *std::min_element (now, now + kFour) < 0.9f;
            at[l] = std::clamp (pieces - 1 - (int) (0.25f * (place[0] + place[1] + place[2] + place[3]) / piece), fork + 1, pieces - 1);
        }
        for (int i = 0; i < pieces; ++i)
        {
            const Four a = Four::from (wide[0][i]), b = Four::from (wide[1][i]);
            const Four d = (a + (b - a) * vowel) * (1.0f + sway[0] * Four::from (wave[0][i]) + sway[1] * Four::from (wave[1][i]) + sway[2] * Four::from (wave[2][i]));
            Four w = d * d;
            if (i >= fork)
            {
                const float behind = ((float) (pieces - 1 - i) + 0.5f) * piece, front = std::max (0.0f, 1.0f - behind * (1.0f / kFork));
                w = w * (1.0f + wider * (front * front));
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
            (i <= start ? t * lead : t).to (turns[i]);                      // (below the folds of the shorter ones there is nothing)
        }
        lipsBack (area[pieces - 1]).to (lipsHigh);

        // The way to the nose
        const Four open = greater (port, 0.0f), all = 2.0f / (area[fork - 1] + area[fork] + open);
        (area[fork - 1] * all).to (toThroat);
        (area[fork] * all).to (toMouth);
        (open * all).to (toNose);
        const Four through = open + 1.0e-4f, small = open * (1.0f / 0.06f);
        ((through - noseArea (0.0f)) / (through + noseArea (0.0f))).to (portTurns);
        (1.0f - 0.6f / (1.0f + small * small)).to (portKeeps);
    }

    /** How wide the nose is (both sides together), x: 0 right behind the way into it .. 1 the nostrils (cm2). */
    static float noseArea (float x) noexcept
    {
        constexpr float has[8] = { 1.6f, 3.4f, 4.6f, 4.2f, 3.4f, 2.6f, 1.8f, 1.2f };
        const float y = clampf (x, 0.0f, 0.9999f) * 7.0f;
        const int   j = (int) y;
        return has[j] + (y - (float) j) * (has[j + 1] - has[j]);
    }
    static Four lipsBack (Four area) noexcept                               { return 0.05f + 0.55f * area / (area + 2.0f); }

    //==============================================================================
    /** How much of a steady tone gets out of the mouths (its power, against what the folds send up) as they stand for this vowel (0 or 1)
        with nothing in the way. Worked out backwards: from one tone at the lips, piece by piece, to what the folds have to send for it. */
    Four passes (int vowel, float hz, float sampleRate) const noexcept
    {
        struct Tone { Four re, im; };
        const float turn = kTwoPi * hz * (float) steps / sampleRate, c = std::cos (turn), s = std::sin (turn);
        const auto later  = [c, s] (Tone x) { return Tone { x.re * c + x.im * s, x.im * c - x.re * s }; };           // (one step of the pipes)
        const auto sooner = [c, s] (Tone x) { return Tone { x.re * c - x.im * s, x.im * c + x.re * s }; };
        const auto dull   = [c, s] (Tone x, Four keeps)                                                              // (the high of it is gone sooner)
        {
            const Four a = 1.0f - keeps * c, b = keeps * s, all = (1.0f - keeps) / (a * a + b * b);
            return Tone { (x.re * a + x.im * b) * all, (x.im * a - x.re * b) * all };
        };
        const auto area   = [&] (int i) { const Four w = Four::from (wide[vowel][i]); return w * w; };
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
                const Tone w = dull ({ up.re + down.re, up.im + down.im }, 1.0f - wallsBy);
                sounds = { sounds.re + kWalls * w.re, sounds.im + kWalls * w.im };
            }
            if (i == start) needs = needed (up, down);                      // (here are the folds of the shorter ones)
            const Four next = area (i - 1), t = (next - now) / (next + now), less = 1.0f / (1.0f - t);
            const float soft = i == pieces - 3 ? kCheeks : 1.0f;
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
        give: what the folds give back of what comes down. hiss: what begins in front of the lips, the
        tip and the back of the tongue, wherever `hisses` says so. What leaves the mouth and the nose comes back. */
    Four step (Four voice, Four breath, Four open, Four give, const Four (&hiss)[numLimbs], const bool (&hisses)[numLimbs]) noexcept
    {
        const int  n = pieces;
        const Four lead = Four::from (first);
        // Both ends, from what is there now
        const Four high = Four::from (lipsHigh), arrives = Four::from (up[n - 1]);
        const Four gone = arrives + high * (Four::from (atLips) - arrives), returns = -0.95f * gone;
        gone.to (atLips);
        const Four falls = Four::from (down[0]) * lead + Four::from (down[start]) * (1.0f - lead);
        const Four low = falls + kFoldsHigh * (Four::from (atFolds) - falls);
        low.to (atFolds);
        const Four stream = breath - kLungsGive * Four::from (windpipe[breathAt]);
        stream.to (windpipe[breathAt]);
        if (++breathAt >= below) breathAt = 0;
        const Four rises = voice + stream * open + give * low;
        Four sounds = arrives - returns;

        // Every piece hands on what is in it, and takes back what turns where the next one begins.
        Four l = Four::from (down[n - 1]);
        const auto hand = [&] (int from, int to)
        {
            for (int i = from; i > to; --i)
            {
                const Four r = Four::from (up[i - 1]), next = Four::from (down[i - 1]), w = Four::from (turns[i]) * (r + l);
                (r - w).to (up[i]);
                (l + w).to (down[i - 1]);
                l = next;
            }
        };
        if (nasal)
        {
            hand (n - 1, fork);
            const Four r = Four::from (up[fork - 1]), next = Four::from (down[fork - 1]), side = Four::from (noseDown[0]), all = r + l + side;
            (Four::from (toMouth) * all - l).to (up[fork]);
            (Four::from (toThroat) * all - r).to (down[fork - 1]);
            const Four in = Four::from (toNose) * all - side;
            l = next;
            hand (fork - 1, 0);
            sounds = sounds + throughNose (in);
        }
        else hand (n - 1, 0);
        returns.to (down[n - 1]);
        rises.to (up[0]);
        if (start > 0) (rises + lead * (Four::from (up[start]) - rises)).to (up[start]);

        // Soft cheeks
        (Four::from (up[n - 3]) * kCheeks).to (up[n - 3]);
        (Four::from (down[n - 4]) * kCheeks).to (down[n - 4]);

        // What a narrow place swallows, and what begins right in front of it
        for (int f = 0; f < numLimbs; ++f)
        {
            if (! narrow[f]) continue;
            const int i = at[f];
            const Four stays = Four::from (keeps[f]);
            Four u = Four::from (up[i]) * stays, d = Four::from (down[i]) * stays;
            if (hisses[f])
            {
                const Four inside = hiss[f] * (1.0f - kTeeth[f]);
                if (i + 1 < n) (Four::from (up[i + 1]) + inside).to (up[i + 1]);
                sounds = sounds + hiss[f] * kTeeth[f];
                d = d - inside;
            }
            u.to (up[i]);
            d.to (down[i]);
        }

        // The neck and the cheeks
        const int in = fork - 2;
        const Four w0 = Four::from (walls), w1 = w0 + wallsBy * (Four::from (up[in]) + Four::from (down[in]) - w0);
        w1.to (walls);
        return sounds + kWalls * w1;
    }

private:
    /** The nose. in: what goes into it. */
    Four throughNose (Four in) noexcept
    {
        const int  n = nose, half = n / 2;
        const Four arrives = Four::from (noseUp[n - 1]), gone = arrives + 0.3f * (Four::from (atNose) - arrives), returns = -0.95f * gone;
        gone.to (atNose);
        Four l = Four::from (noseDown[n - 1]);
        for (int i = n - 1; i > 1; --i)
        {
            const Four r = Four::from (noseUp[i - 1]), next = Four::from (noseDown[i - 1]), w = noseTurns[i] * (r + l);
            (r - w).to (noseUp[i]);
            (l + w).to (noseDown[i - 1]);
            l = next;
        }
        const Four r = Four::from (noseUp[0]), w = Four::from (portTurns) * (r + l), stays = Four::from (portKeeps);
        (r - w).to (noseUp[1]);
        ((l + w) * stays).to (noseDown[0]);
        (in * stays).to (noseUp[0]);
        returns.to (noseDown[n - 1]);
        for (int i : { half, n - 2 })
        {
            (Four::from (noseUp[i]) * kNoseKeeps).to (noseUp[i]);
            (Four::from (noseDown[i]) * kNoseKeeps).to (noseDown[i]);
        }
        const Four soft = Four::from (noseLow), now = soft + noseBy * ((arrives - returns) * kNoseLoud - soft);
        now.to (noseLow);
        return now;
    }
};

} // namespace jousimies::dsp
