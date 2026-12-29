/*
  ==============================================================================
    Jousimies - Cries.h

    Voices at full force that are played like an instrument: a belt, a scream, a
    growl, a shriek. The key is the note. Whoever it is lands on it within a tenth
    of a second and stays there as long as the key is down; a scoop into the note
    and a fall behind it are extras.

    The throats are those of the chants (ChantMouth.h). What makes force is here:

      - The folds snap shut harder and stay shut longer, the jaw drops, and the
        first resonance climbs towards the second overtone of the note.
      - Dirt is locked to the note. The false folds above the real ones swing once
        for every two, three or four swings of the voice and press on it each time.
        That is a tone an octave or more under the note and all its overtones, not
        a noise beside it. How firmly they press differs a little from time to time.
      - Air rushes where a throat is that narrow, in time with the same swing.

    What the figures are: the middle of many people at once, and how far they are
    apart is how far one note is from the next (docs/V15_CRIES_NOTES.md).
  ==============================================================================
*/
#pragma once

#include "ChantMouth.h"
#include "DspUtils.h"
#include "Four.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace jousimies::dsp
{

/** What they do. New ones only at the end: songs store them by number. */
enum class CryKind { none = 0, belt, scream, growl, shriek, gasp, count };
/** What they say: with an H or straight out, the vowel, and where that goes. New ones only at the end. */
enum class CrySays { ah = 0, eh, oh, ay, oo, hah, heh, hoh, hey, yah, count };
inline constexpr const char* kCryKindNames[(int) CryKind::count] = { "Off", "Belt", "Scream", "Growl", "Shriek", "Gasp" };
inline constexpr const char* kCrySaysNames[(int) CrySays::count] = { "Ah", "Eh", "Oh", "Ay", "Oo", "Hah", "Heh", "Hoh", "Hey", "Yah" };

struct CryParams
{
    int   kind = 0, says = 0, people = 1;
    float force = 0.8f;            // how hard they do it
    float grit = 0.0f;             // how firmly the false folds press
    float woman = 0.0f;            // 0 men, 1 women, between them some of each
    float scoop = 0.15f;           // from how far under the note they come (1: five semitones)
    float fall = 0.15f;            // how far the note falls when it ends (1: an octave)
    float air = 0.2f;
    float size = 0.0f;             // -1 a smaller head .. 1 a larger one
    float width = 0.6f;            // how far apart they stand
    float vibrato = 0.0f, vibratoHz = 5.5f, vibratoAfter = 0.4f;     // cents to either side, how fast, and after how long
    int   singer = 0;              // who it is: the same one sounds alike from note to note
};

class CryNote
{
public:
    static constexpr int kFour = Four::kSize, kRows = 6, kMost = kRows * kFour, kBlock = 2 * kControlBlock, kSlots = 4;

    void prepare (float sampleRate, int index) noexcept
    {
        sr = sampleRate;
        dice.setSeed (0x3C6EF372u ^ (0x9E3779B9u * (uint32_t) (index + 1)));
        (void) noise();
        dt = (float) kBlock / sr;
        for (auto& m : mouths) m.silence();
        done = true;
    }

    bool  finished() const noexcept     { return done && waiting <= 0; }
    /** How long it is until they are as loud as they get (seconds). */
    float peaksAfter() const noexcept   { return people.empty() ? 0.0f : people[0].breath0 + people[0].rises; }

    void start (const CryParams& params, float key, float velocity) noexcept
    {
        p = params;
        p.people = std::clamp (p.people, 1, kMost); p.kind = std::clamp (p.kind, 1, (int) CryKind::count - 1);
        seconds = 0.0f; upAt = -1.0f; done = false; waiting = 0; gainFresh = true;
        const float hard = clampf (p.force * (0.4f + 0.6f * velocity), 0.0f, 1.0f);
        live = (p.people + kFour - 1) / kFour;
        norm = std::pow ((float) p.people, -0.42f);
        for (int r = 0; r < live; ++r) seat (r, key, hard);
    }

    /** The key goes up. */
    void letGo() noexcept               { if (upAt < 0.0f) upAt = seconds; }

    /** It is silent at once. */
    void stop() noexcept                { done = true; waiting = 0; }

    /** Adds any number of samples. bend: semitones, of this note only. */
    void render (float bend, float gainL, float gainR, float* left, float* right, int n) noexcept
    {
        const float gl = kLevel * gainL, gr = kLevel * gainR;
        if (gainFresh) { wasL = gl; wasR = gr; gainFresh = false; }
        const float stepL = (gl - wasL) / (float) n, stepR = (gr - wasR) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            if (waiting <= 0)
            {
                if (done) break;
                std::fill (ahead[0], ahead[0] + kBlock, 0.0f);
                std::fill (ahead[1], ahead[1] + kBlock, 0.0f);
                render (bend, ahead[0], ahead[1]);
                waiting = kBlock;
            }
            left[i]  += ahead[0][kBlock - waiting] * (wasL += stepL);
            right[i] += ahead[1][kBlock - waiting] * (wasR += stepR);
            --waiting;
        }
        wasL = gl; wasR = gr;
    }

    /** Adds one block (kBlock samples), as loud as it comes. */
    void render (float bend, float* left, float* right) noexcept
    {
        if (done) return;
        done = true;
        for (int r = 0; r < live; ++r) if (! people[(size_t) (r * kFour)].out || ! people[(size_t) (r * kFour + 1)].out || ! people[(size_t) (r * kFour + 2)].out || ! people[(size_t) (r * kFour + 3)].out)
        {
            done = false;
            row (r, bend, left, right);
        }
        seconds += dt;
    }

private:
    /** One of them, this time. */
    struct Person
    {
        bool  out = true, sings = false;
        float late = 0, breath0 = 0, rises = 0.05f, opens = 0.08f, falls = 0.1f, lands = 0.06f;       // when they come in, how long breath goes before the voice, how long it takes to be loud, the jaw to drop, the end, and the pitch to be there
        float key = 60, from = 1, down = 2, tune = 0;                               // semitones
        float hard = 0.7f, grit = 0, air = 0.2f, kind = 2, loud = 1, pan = 0, high = 0;
        float shakes = 0, shakeHz = 5.5f, shakeAt = 0, shakeAfter = 0.4f, shakeWide = 1;
        float slowTo = 0, slow1 = 0, slow2 = 0, quick = 0, flutter = 0, rough1 = 0, rough2 = 0, rough3 = 0, loudTo = 0, loud1 = 0, gritTo = 0, grit1 = 0, colourTo = 0, colour1 = 0;
        int   slowLeft = 0, gritLeft = 0, many = 2;
        float even = 1, bright = 1, rasp = 0, flutters = 0, ringHz = 1; float shape1 = 0, shape2 = 0;             // this note: brighter or duller than the last one, and how uneven the folds are
    };
    struct Row
    {
        float phase[kFour] = {}, lp1[kFour] = {}, lp2[kFour] = {}, low[kFour] = {}, air1[kFour] = {}, air2[kFour] = {}, dull[kFour] = {}, hiss1[kFour] = {}, dull2[kFour] = {}, drew[kFour] = {}, ring1[kFour] = {}, ring2[kFour] = {}, jit[kFour] = {}, amp[kFour] = {}, air[kFour] = {}, inc[kFour] = {};
        float beat[kFour] = {}, beats[kFour] = { 3, 3, 3, 3 }, press[kFour] = {}, grip[kFour] = {}, soft[kFour] = {}, throatN[kFour] = {}, ins[kFour] = {};
    };

    float some (float a, float b) noexcept { return a + (b - a) * dice.nextUnipolar(); }
    float about (float x, float by) noexcept { return x * std::exp2 (by * (dice.nextBipolar() + dice.nextBipolar()) * 0.5f); }

    static const std::vector<float>& noise() noexcept
    {
        static const std::vector<float> n = []
        {
            Random r (0x6A09E667u);
            std::vector<float> x ((size_t) (1 << 16) + 4096);
            for (auto& v : x) v = (r.nextBipolar() + r.nextBipolar()) * 0.866f;
            return x;
        }();
        return n;
    }

    struct Word { bool h; int a, b; float moves; int starts; };          // vowels of ChantShapes.h: A E I O U AE OE Y OO; what the mouth begins as (-1: as the first)
    static Word wordOf (int says) noexcept
    {
        switch ((CrySays) says)
        {
            case CrySays::eh:  return { false, 1, 5, 0.15f, -1 };
            case CrySays::oh:  return { false, 3, 8, 0.15f, -1 };
            case CrySays::ay:  return { false, 5, 1, 0.8f, -1 };
            case CrySays::oo:  return { false, 4, 8, 0.2f, -1 };
            case CrySays::hah: return { true, 0, 5, 0.15f, 6 };
            case CrySays::heh: return { true, 1, 5, 0.15f, 1 };
            case CrySays::hoh: return { true, 3, 8, 0.2f, 3 };
            case CrySays::hey: return { true, 1, 2, 0.6f, 1 };
            case CrySays::yah: return { false, 0, 5, 0.2f, 2 };
            default:           return { false, 0, 5, 0.12f, -1 };
        }
    }

    /** Which kind of voice sings there at full force: 0 a bass .. 6 a soprano. */
    static float kindFor (float key, float woman) noexcept
    {
        const float man = clampf ((key - 38.0f) / 9.0f, 0.4f, 2.6f), her = clampf (4.0f + (key - 57.0f) / 9.0f, 4.0f, 6.0f);
        return woman < 0.5f ? man : her;
    }

    float trait() noexcept { return 0.8f * (who.nextBipolar() + who.nextBipolar()) + 0.6f * (dice.nextBipolar() + dice.nextBipolar()); }

    bool breathes() const noexcept { return p.kind == (int) CryKind::gasp; }

    void seat (int r, float key, float hard) noexcept
    {
        rows[(size_t) r] = Row();
        auto& mouth = mouths[(size_t) r];
        float cm[kFour];
        const auto kind = (CryKind) p.kind;
        const Word word = wordOf (p.says);
        const bool many = p.people > 1;
        for (int i = 0; i < kFour; ++i)
        {
            const int n = r * kFour + i;
            auto& q = people[(size_t) n];
            q = Person();
            who.setSeed (0x9E3779B9u ^ (0x85EBCA6Bu * (uint32_t) (p.singer * 64 + n + 1))); (void) who.nextU32();
            q.sings = n < p.people; q.out = ! q.sings;
            q.hard = clampf (hard * some (0.94f, 1.04f), 0.0f, 1.0f);
            q.tune = (many ? kApart : 0.05f) * (dice.nextBipolar() + dice.nextBipolar()) * 0.5f;
            q.key  = key + q.tune;
            q.high = ((float) n + 0.5f) / (float) p.people < p.woman ? 1.0f : 0.0f;
            q.kind = clampf (kindFor (q.key, q.high) + (many ? 0.8f : 0.0f) * dice.nextBipolar() - 0.8f * p.size, 0.0f, 6.0f);
            // A growl is lower than the folds that make it: they swing an octave (or two) over a low key, and the false folds, once for so many swings, are the note.
            int under = 1; if (kind == CryKind::growl) while (q.key < 49.0f && under < 4) { q.key += 12.0f; under *= 2; }
            q.late = many && n > 0 ? 0.045f * dice.nextUnipolar() : 0.0f;
            q.pan  = many ? p.width * (2.0f * ((float) ((n * 7) % p.people) + 0.5f) / (float) p.people - 1.0f) : 0.0f;
            q.loud = many ? about (1.0f, 0.5f) : 1.0f;
            q.air  = p.air;
            q.breath0 = word.h || breathes() ? about (0.055f, 0.4f) : 0.004f;
            q.rises = about (breathes() ? 0.14f - 0.05f * q.hard : 0.075f - 0.04f * q.hard, 0.5f); q.opens = about (0.09f, 0.4f); q.lands = about (0.07f, 0.4f); q.falls = about (kind == CryKind::growl ? 0.11f : 0.09f, 0.6f);
            q.from = 5.0f * p.scoop * about (1.0f, 0.5f) + 0.25f * dice.nextUnipolar(); q.down = 12.0f * p.fall * about (1.0f, 0.5f) + 0.6f;
            // (what is theirs from note to note, and what is this note's: of all the differences between recorded takes some two thirds are between people)
            const float varies = now (kVaries);
            q.bright = std::exp2 (clampf (varies * at (kNotes, kHerNotes, q.high) * trait(), -3.0f, 3.0f));
            { const float u = dice.nextUnipolar(); q.rasp = at (kRasp, kHerRasp, q.high) * u * u; }
            q.ringHz = std::exp2 (0.13f * who.nextBipolar()) * (q.high > 0.5f ? 1.12f : 1.0f);
            q.shape1 = clampf (kShapes * varies * trait(), -0.3f, 0.3f); q.shape2 = clampf (kShapes * varies * trait(), -0.3f, 0.3f);
            q.flutters = at (kFlutter, kHerFlutter, q.high) * std::exp2 (1.2f * trait());
            q.grit = p.grit; q.shakes = p.vibrato * about (1.0f, 0.4f); q.shakeHz = about (p.vibratoHz, 0.15f); q.shakeAfter = about (p.vibratoAfter, 0.5f); q.shakeAt = dice.nextUnipolar();
            // (the false folds are heavy: some 70 to 130 times a second. Once for so many swings of the voice)
            q.many = std::clamp ((int) std::lround (midiNoteToHz (q.key) / (kFalseHz * (1.0f + 0.7f * q.high))), 2, 6);
            if (under > 1) q.many = under;
            cm[i] = ChantMouth::longFor (q.kind) * (1.0f + 0.08f * p.size);
        }
        float low = *std::min_element (cm, cm + kFour), high = *std::max_element (cm, cm + kFour);
        const bool  two = high - low > 1.3f;
        const float middle = 0.5f * (low + high);
        float group[2] = {}, count[2] = {};
        for (float c : cm) { const int g = two && c < middle ? 1 : 0; group[g] += c; count[g] += 1.0f; }
        for (int g = 0; g < 2; ++g) group[g] = count[g] > 0.0f ? group[g] / count[g] : group[0];
        mouth.measure (sr, group[0], group[1]);
        mouth.silence();
        mouth.halves = true;
        for (int i = 0; i < kFour; ++i)
        {
            const auto& q = people[(size_t) (r * kFour + i)];
            who.setSeed (0x9E3779B9u ^ (0xC2B2AE35u * (uint32_t) (p.singer * 64 + r * kFour + i + 1))); (void) who.nextU32();
            ChantMouth::Person w;
            w.kind = q.kind; w.second = two && cm[i] < middle; w.size = clampf (cm[i] / 18.0f, 0.6f, 1.2f);
            const int v[3] = { word.a, word.b, word.starts < 0 ? word.a : word.starts };
            const float has = (float) (w.second ? mouth.pieces - mouth.start : mouth.pieces) * mouth.piece, larger = has / cm[i] - 1.0f, f0 = midiNoteToHz (q.key);
            for (int k = 0; k < 3; ++k)
            {
                w.vowel[k] = v[k];
                for (int f = 0; f < 5; ++f) w.off[k][f] = larger - now (kLonger) * p.grit + ChantMouth::bendsBy (q.kind, v[k], f) + at (kPeople, kHerPeople, q.high) * now (kVaries) * (0.8f * who.nextBipolar() + 0.6f * dice.nextBipolar());
                if (k == 2 || breathes()) continue;
                // The jaw drops: whoever sings at full force has the first resonance far higher than in speech, and near the second overtone where that can be
                const float hz = ChantMouth::hzFor (q.kind, v[k], 0), a = ChantMouth::hzFor (q.kind, 0, 0), force = q.hard;
                w.opens[k] = clampf ((v[k] == 0 ? 0.0f : kJaw) * force, 0.0f, 1.0f);
                const float now = hz + (a - hz) * w.opens[k];
                float aim = now * (1.0f + at (kFirstUp, kHerFirstUp, q.high) * force);
                for (int h = 1; h <= 3; ++h) { const float at = 1.03f * f0 * (float) h; if (at > 0.8f * aim && at < 1.3f * aim) { aim += kFollows * (at - aim); break; } }
                if (1.02f * f0 > aim) aim = std::min (1.02f * f0, 1.5f * a);
                w.off[k][0] += clampf (aim / now - 1.0f, -0.2f, 0.6f);
                w.off[k][1] += at (kSecondUp, kHerSecondUp, q.high) * force;
                if (kind == CryKind::growl) { w.off[k][0] -= 0.10f * p.grit; w.off[k][1] -= 0.12f * p.grit; }
                if (kind == CryKind::shriek) { w.off[k][0] -= kLower * p.grit; w.off[k][1] += 0.10f * p.grit; }
            }
            mouth.shapeFor (i, w);
        }
        // As loud as any other note, whoever sings it: what gets out of these mouths of the overtones of this note
        {
            float one[kFour], two_[kFour], fold[kFour], shelf[kFour], ring[kFour], at0[kFour];
            for (int i = 0; i < kFour; ++i)
            {
                const auto& q = people[(size_t) (r * kFour + i)];
                one[i] = q.shape1; two_[i] = q.shape2;
                fold[i] = 900.0f + at (kCut, kHerCut, q.high) * q.hard * q.hard * q.bright;
                shelf[i] = 0.25f + at (1.0f, now (kHerShelves), q.high) * at (kShelf, kHerShelf, q.high) * q.hard * q.bright * now (kShelves);
                ring[i] = at (kRing, kHerRing, q.high) * q.hard * q.bright * now (kRings);
                at0[i] = at (kRingAt, kHerRingAt, q.high) * now (kRingTo) * q.ringHz;
            }
            const Four sways[ChantMouth::kSways] = { Four::from (one), Four::from (two_) };
            float e[kFour] = {};
            for (float f = 90.0f; f < 7000.0f; f *= 1.122f)                    // (sixths of an octave: a growl has something everywhere)
            {
                float got[kFour];
                mouth.passes (0, f, sr, sways).to (got);
                for (int i = 0; i < kFour; ++i)
                {
                    const float f0 = midiNoteToHz (people[(size_t) (r * kFour + i)].key);
                    if (f < 0.94f * f0) continue;
                    const float a = f / fold[i], b = 0.5f * a, hp = f / std::sqrt (f * f + 1.0e6f), x = f / at0[i], bp = x / std::sqrt ((1.0f - x * x) * (1.0f - x * x) + 0.0256f * x * x);
                    const float tone = (f0 / f) * (1.0f + shelf[i] * hp) * (1.0f + ring[i] * bp), s = tone * tone / ((1.0f + a * a) * (1.0f + b * b));
                    e[i] += got[i] * s * std::min (1.0f, 0.115f * f / f0) * (f > 1500.0f ? 2.5f : 1.0f);
                }
            }
            for (int i = 0; i < kFour; ++i) { auto& q = people[(size_t) (r * kFour + i)]; q.even = at (now (kEvens), now (kHerEvens), q.high) / std::sqrt (std::max (1.0e-5f, e[i])); }
        }
    }

    /** A man's figure or a woman's. */
    static float at (float his, float hers, float high) noexcept { return his + (hers - his) * high; }

    static float ease (float x) noexcept { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }

    void row (int r, float bend, float* left, float* right) noexcept
    {
        auto& q = rows[(size_t) r];
        auto& mouth = mouths[(size_t) r];
        const auto kind = (CryKind) p.kind;
        const Word word = wordOf (p.says);
        Turn m;
        float vowel[kFour], wider[kFour], sway1[kFour], sway2[kFour], gl[kFour], gr[kFour];
        const float to = (float) mouth.every / sr;
        for (int i = 0; i < kFour; ++i)
        {
            auto& w = people[(size_t) (r * kFour + i)];
            const float t = seconds - w.late, asked = upAt >= 0.0f ? std::max (w.breath0 + w.rises + 0.03f, upAt - w.late) : 1.0e9f;
            const float gone = clampf ((t - asked) / w.falls, 0.0f, 1.0f);
            if (gone >= 1.0f || ! w.sings) w.out = w.out || t > asked + w.falls + 0.2f || ! w.sings;

            // ---- what never holds still -----
            const auto nears = [this] (float seconds_) { return 1.0f - std::exp (-dt / seconds_); };
            if (--w.slowLeft <= 0) { w.slowTo = dice.nextBipolar(); w.loudTo = dice.nextBipolar(); w.colourTo = dice.nextBipolar(); w.slowLeft = (int) (some (0.06f, 0.22f) / dt); }
            w.slow1 += (w.slowTo - w.slow1) * nears (0.045f); w.slow2 += (w.slow1 - w.slow2) * nears (0.045f);
            w.loud1 += (w.loudTo - w.loud1) * nears (0.05f); w.colour1 += (w.colourTo - w.colour1) * nears (0.06f);
            w.flutter += (dice.nextBipolar() - w.flutter) * nears (0.003f);           // the upper overtones of a loud throat are never still
            if (isTorn())                                             // a throat that is torn shakes at every speed at once, never at one
            {
                w.rough1 += (dice.nextBipolar() - w.rough1) * nears (0.012f); w.rough2 += (dice.nextBipolar() - w.rough2) * nears (0.004f); w.rough3 = dice.nextBipolar();
            }
            w.quick += (dice.nextBipolar() - w.quick) * nears (0.008f);
            if (--w.gritLeft <= 0) { w.gritTo = dice.nextBipolar(); w.gritLeft = (int) (some (0.05f, 0.25f) / dt); }
            w.grit1 += (w.gritTo - w.grit1) * nears (0.03f);

            // ---- how high: on the note, soon -----
            const float v0 = 0.7f * w.breath0, there = ease ((t - v0) / w.lands);
            w.shakeAt += w.shakeHz * dt * (1.0f + 0.12f * w.slow1); w.shakeAt -= std::floor (w.shakeAt);
            const float shaken = std::sin (kTwoPi * w.shakeAt) * ease ((t - w.shakeAfter) / 0.45f) * (1.0f - gone) * (1.0f + 0.25f * w.loud1);
            const float st = w.key + bend - w.from * (1.0f - there) - w.down * gone * std::sqrt (gone) + kWanders * w.slow2 + kQuivers * (1.0f + (kHer - 1.0f) * w.high) * w.quick + 0.01f * w.shakes * shaken;
            m.inc[i] = std::min (0.45f, midiNoteToHz (st) * to);

            // ---- how hard, how loud -----
            const float arc = ease ((t - v0) / w.rises), hard = w.hard * (0.55f + 0.45f * arc) * (1.0f - 0.5f * gone) * (1.0f + 0.10f * w.colour1);
            float level = arc * (1.0f - gone) * (1.0f - 0.35f * gone);
            const float gasped = breathes() ? std::exp2 (-std::max (0.0f, t - w.breath0 - w.rises) / kGaspLasts) : 1.0f;             // (a gasp is over by itself)
            level *= gasped; if (breathes() && gasped < 1.0e-3f) w.out = true;
            level *= std::exp2 (at (kUneven, kHerUneven, w.high) * w.loud1 + 0.4f * at (kUneven, kHerUneven, w.high) * w.quick + 0.0025f * w.shakes * shaken) * std::exp2 (1.6f * (w.hard - 1.0f)) * (1.0f + 0.18f * std::exp (-std::max (0.0f, t - v0 - w.rises) / 0.12f));
            const float before = clampf (t / 0.02f, 0.0f, 1.0f) * (1.0f - clampf ((t - w.breath0) / 0.05f, 0.0f, 1.0f)) * (word.h || breathes() ? 1.0f : 0.08f);
            const float after  = asked < 1.0e8f ? ease ((t - asked - 0.3f * w.falls) / (0.6f * w.falls)) * (1.0f - clampf ((t - asked - 0.7f * w.falls) / 0.14f, 0.0f, 1.0f)) : 0.0f;
            const float on = w.sings ? w.loud * w.even : 0.0f;
            const float g = clampf (w.grit * (1.0f + kGritMoves * w.grit1) * (0.35f + 0.65f * w.hard) * (0.3f + 0.7f * arc) + 0.15f * w.grit * gone, 0.0f, 1.0f);
            const float torn = ! isTorn() ? 1.0f : std::exp2 (clampf (now (kRoughs) * at (1.0f, now (kHerRoughs), w.high) * g * (3.2f * w.rough1 + 1.8f * w.rough2 + 0.5f * w.rough3), -4.0f, 1.6f));
            m.amp[i]   = level * (breathes() ? kGaspVoice : 1.0f) * on * kVoice * torn;
            m.air[i]   = on * kBreath * (kLipsOff * (0.6f + 0.9f * w.air) * before + 0.35f * w.air * after + level * (breathes() ? kGaspAir * (0.4f + 3.0f * w.air) : (0.35f + 1.6f * w.air) * at (kBreathy, kHerBreathy, w.high)));
            m.apart[i] = std::max (std::max (before, 0.8f * after), breathes() ? 0.6f : 0.0f);

            // ---- the folds -----
            m.open[i]  = clampf (0.74f - at (kFold, kHerFold, w.high) * now (kFolds) * hard, 0.36f, 0.95f);
            const float shaky = w.bright * std::exp2 (clampf (w.flutters * w.flutter * 10.0f + kHerTrembles * w.high * (w.flutters / at (kFlutter, kHerFlutter, w.high)) * w.quick, -2.0f, 1.5f));
            m.tilt[i]  = 1.0f - std::exp (-kTwoPi * (900.0f + at (kCut, kHerCut, w.high) * hard * hard * w.bright) * to);
            m.ringAt[i] = std::tan (kPi * std::min (0.4f, at (kRingAt, kHerRingAt, w.high) * now (kRingTo) * w.ringHz * to));
            m.ring[i] = at (kRing, kHerRing, w.high) * hard * shaky * now (kRings);
            m.shelf[i] = 0.25f + at (1.0f, now (kHerShelves), w.high) * at (kShelf, kHerShelf, w.high) * hard * shaky * now (kShelves);
            m.grit[i]  = g;
            m.many[i]  = (float) w.many;
            m.press[i] = now (kPresses) * at (1.0f, now (kHerPresses), w.high) * g;                                // how much of the voice they take away when they are shut
            m.pull[i]  = now (kPulls) * g;                                  // how much longer a swing is under them
            m.loose[i] = now (kLoose) * g;                                  // how much one time differs from the next
            m.rush[i]  = now (kRushes) * g;
            m.jitter[i] = kJitter * (1.0f + (kHer - 1.0f) * w.high) * (1.0f + 6.0f * w.rasp) + now (kJitters) * at (1.0f, now (kHerJitters), w.high) * g;
            m.high[i] = w.high; m.hissAt[i] = 1.0f - std::exp (-kTwoPi * at (kHissAt * now (kHissFrom), kHerHissAt * now (kHissFrom), w.high) * to);
            m.hiss[i] = 1.0f + (kHerHiss - 1.0f) * w.high;
            m.shimmer[i] = at (kShimmer, kHerShimmer, w.high) + w.rasp + 0.35f * m.loose[i];

            const float opens = ease (t / w.opens);
            vowel[i] = word.starts >= 0 && opens < 1.0f ? opens - 1.0f : ease ((t - w.breath0 - 0.08f) / 0.35f) * word.moves;
            wider[i] = -0.25f + 0.25f * opens + at (kWiden, kHerWiden, w.high) * hard * opens - 0.35f * gone;
            sway1[i] = -0.06f * (1.0f - opens) - 0.06f * gone + kSways1 * w.slow2 + w.shape1;
            sway2[i] = kSways1 * w.colour1 + w.shape2;
            const float angle = (0.5f + 0.5f * w.pan) * kPi * 0.5f;
            gl[i] = std::cos (angle) * 1.41421f * norm;
            gr[i] = std::sin (angle) * 1.41421f * norm;
        }

        ChantMouth::Finger none[ChantMouth::numLimbs];
        for (auto& f : none) f = { Four (ChantMouth::kOpenWide), Four (1.0f), Four (2.0f) };
        const Four sways[ChantMouth::kSways] = { Four::from (sway1), Four::from (sway2) };
        mouth.stand (Four::from (vowel), 0.0f, none, 0.0f, Four::from (wider), sways, seconds <= 0.0f);
        Four y[kBlock];
        if      (mouth.every == 2) voice<2> (q, mouth, m, y);
        else if (mouth.every == 4) voice<4> (q, mouth, m, y);
        else                       voice<8> (q, mouth, m, y);
        const Four l = Four::from (gl), rr = Four::from (gr);
        for (int j = 0; j < kBlock; ++j) { left[j] += (y[j] * l).sum(); right[j] += (y[j] * rr).sum(); }
    }

    /** What the folds and the lungs are to do in one block. */
    struct Turn { float ringAt[kFour], ring[kFour], inc[kFour], amp[kFour], air[kFour], apart[kFour], open[kFour], tilt[kFour], shelf[kFour], grit[kFour], many[kFour], press[kFour], pull[kFour], loose[kFour], rush[kFour], jitter[kFour], shimmer[kFour], hiss[kFour], hissAt[kFour], high[kFour]; };
    /** The figure of this kind of voice. A belt with dirt on it (an edge) lies between a belt and a scream: nobody has been recorded with just that. */
    float now (const float (&row)[4]) const noexcept
    {
        if (breathes()) return row[0];
        if (p.kind == (int) CryKind::belt) return row[0] + (row[1] - row[0]) * std::min (1.0f, p.grit * 1.25f);
        return row[(size_t) std::clamp (p.kind - 1, 0, 3)];
    }
    bool isTorn() const noexcept { return ! breathes() && (p.kind != (int) CryKind::belt || p.grit > 0.0f); }

    template <int every>
    void voice (Row& q, ChantMouth& mouth, const Turn& m, Four* out) noexcept
    {
        constexpr int steps = kBlock / every;
        const auto of = [] (const float* x) { return Four::from (x); };
        const float* white0 = noise().data() + (dice.nextU32() >> 16);
        const Four part = 1.0f / (float) steps;
        Four phase = of (q.phase), lp1 = of (q.lp1), lp2 = of (q.lp2), low = of (q.low), air1 = of (q.air1), air2 = of (q.air2), dull = of (q.dull), hiss1 = of (q.hiss1), dull2 = of (q.dull2), drew = of (q.drew), ring1 = of (q.ring1), ring2 = of (q.ring2), jit = of (q.jit), beat = of (q.beat), beats = of (q.beats), grip = of (q.grip), press = of (q.press), soft = of (q.soft), ins = of (q.ins), shim = of (q.throatN);
        Four amp = of (q.amp), air = of (q.air), inc = seconds <= 0.0f ? of (m.inc) : of (q.inc);
        const Four ampStep = (of (m.amp) - amp) * part, airStep = (of (m.air) - air) * part, incStep = (of (m.inc) - inc) * part;
        const Four op = of (m.open), over = 1.0f / op, tilt = of (m.tilt), round = 1.0f - (1.0f - tilt) * (1.0f - tilt), shelf = of (m.shelf), apart = of (m.apart);
        const Four takes = of (m.press), pulling = of (m.pull), loose = of (m.loose), rushes = of (m.rush), jitters = of (m.jitter), shimmers = of (m.shimmer), hisses = of (m.hiss), hissBy = of (m.hissAt), steep = of (m.high), many = of (m.many), ringAt = of (m.ringAt), ring = of (m.ring), ringStay = 1.0f / (1.0f + ringAt * (ringAt + 0.16f));
        const float rate = sr / (float) every;
        const auto by = [rate] (float hz) { return 1.0f - std::exp (-kTwoPi * hz / rate); };
        const float shelfBy = by (1000.0f), softly = by (kAirTop), topBy = by (kTop), from1 = by (350.0f), loudBy = std::sqrt (rate / 24000.0f), pressBy = by (900.0f), owes = isTorn() ? 1.0f : 0.0f, hissTop = by (kHissTop * now (kHissFrom)), whites = now (kWhites);
        const Four none[ChantMouth::numLimbs] = { 0.0f, 0.0f, 0.0f };
        constexpr int glides = std::max (1, steps / ChantMouth::kGlides), atOnce = std::max (1, ChantMouth::kGlides / steps);
        const float bias = p.kind == (int) CryKind::belt ? 0.0035f * std::min (1.0f, 0.6f * p.grit) : 0.0035f;
        const Four straight = 1.0f + jitters * jitters * (owes * 0.667f) + owes * 0.0035f;                 // (uneven swings are longer on average than even ones)
        for (int j = 0; j < steps; ++j, out += every)
        {
            if (j % glides == 0) for (int i = 0; i < atOnce; ++i) mouth.goOn();
            const Four white = of (white0 + j * kFour), white2 = of (white0 + 1024 + j * kFour), white3 = of (white0 + 2048 + j * kFour);
            inc = inc + incStep; amp = amp + ampStep; air = air + airStep;
            // How far the false folds have closed: slowly shut, and quickly out of the way, once for so many swings of the voice
            const Four along = lesser (1.0f, (beat + phase) / beats), shut = along * along * (3.0f - 2.0f * along);
            press = press + pressBy * (grip * shut - press);
            const Four holds = greater (0.05f, 1.0f - takes * press);
            const Four at = phase * over;
            const Four flow = whereUnder (at, 1.0f, 6.75f * at * at * (1.0f - at));
            Four y = whereUnder (at, 1.0f, at * (2.0f - 3.0f * at)), after = phase - op;
            after = after + whereUnder (after, 0.0f, 1.0f);
            // (a swing under them takes longer, the ones without them make up for it: the note stays where it is)
            const Four go = inc * (1.0f - pulling * (press - 0.42f)) * (1.0f + jit) * straight, inv = 1.0f / greater (go, 1.0e-4f);
            const auto snap = [] (Four x) { const Four a = greater (0.0f, 2.0f - x), b = greater (0.0f, 1.0f - x), a2 = a * a, b2 = b * b; return a2 * a2 - 4.0f * b2 * b2; };
            y = y + (snap ((1.0f - after) * inv) - snap (after * inv)) * (1.0f / 24.0f);
            const Four next = phase + go, wraps = whole (next);
            phase = next - wraps;
            beat = beat + wraps;
            const Four goesOn = whereUnder (beat, beats - 0.01f, 1.0f), anew = 1.0f - goesOn;
            beats = beats + anew * (greater (1.0f, many + whole (1.0f + 0.55f * loose * white + 0.5f) - 1.0f) - beats);      // (now and then one swing more or less)
            grip  = grip + anew * (greater (0.1f, 1.0f + 0.5f * loose * white2) - grip);
            beat  = beat * goesOn;
            jit  = jit + wraps * (jitters * white - owes * drew - jit);          // (what a torn swing is too long the next one is too short: rough, and still on its key)
            drew = drew + wraps * (jitters * white - drew);
            shim = shim + wraps * (shimmers * white3 - shim);

            lp1 = lp1 + tilt * (y * (1.0f + shim) - lp1);
            lp2 = lp2 + round * (lp1 - lp2);
            soft = soft + topBy * (lp2 - soft);
            low = low + shelfBy * (soft - low);
            const Four tone = soft + shelf * (soft - low);
            // (the narrow place over the folds of a loud singer rings between 2 and 3.5 kHz)
            const Four in = tone - ring2, r1 = ringStay * (ring1 + ringAt * in), r2 = ring2 + ringAt * r1;
            ring1 = 2.0f * r1 - ring1; ring2 = 2.0f * r2 - ring2;
            const Four sings = (tone + ring * r1) * amp * holds;
            air1 = air1 + softly * (white - air1);
            ins = ins + softly * (air1 - ins);
            air2 = air2 + from1 * (ins - air2);
            // (air goes by where the folds are open: in puffs under a voice, in one stream when they stand apart)
            const Four stream = (ins - air2) * air * loudBy, gust = apart + (1.0f - apart) * (0.25f + 1.2f * flow) * (0.5f + holds * 0.5f);
            // (a throat that presses rushes where the false folds nearly touch)
            const Four rush = (white2 * whites + ins - air2) * amp * rushes * (0.25f + press) * (0.3f + flow) * loudBy;
            // (and a voice in full force hisses above its overtones)
            dull = dull + hissBy * (white2 - dull);
            dull2 = dull2 + hissBy * (white2 - dull - dull2);                     // (a woman's keeps clear of her lower overtones)
            hiss1 = hiss1 + hissTop * (white2 - dull - steep * dull2 - hiss1);
            const Four hiss = hiss1 * hisses * amp * (0.15f + flow) * (kHiss * now (kHisses) * loudBy);
            mouth.spread<every> (mouth.step (sings + rush + hiss + stream * gust * 0.5f, stream, 0.25f + 0.75f * apart, kGives - kShut * flow - 0.25f * apart, none, nullptr), out);
        }
        phase.to (q.phase); lp1.to (q.lp1); lp2.to (q.lp2); low.to (q.low); air1.to (q.air1); air2.to (q.air2); dull.to (q.dull); hiss1.to (q.hiss1); dull2.to (q.dull2); drew.to (q.drew); ring1.to (q.ring1); ring2.to (q.ring2); jit.to (q.jit); beat.to (q.beat); beats.to (q.beats); grip.to (q.grip); press.to (q.press); soft.to (q.soft); ins.to (q.ins); shim.to (q.throatN);
        amp.to (q.amp); air.to (q.air); inc.to (q.inc);
    }

    static constexpr float kVoice = 0.42f, kBreath = 0.9f, kLevel = 0.7f;
    // Settled against recorded people (tools/bench/cries)
   #ifndef JOUSIMIES_SETTLING_CRIES
    static constexpr
   #else
    public: static inline
   #endif
    float kGaspVoice = 0.4f, kGaspAir = 0.5f, kGaspLasts = 0.11f, kBreathy = 0.01819f, kLipsOff = 0.6f, kFirstUp = 0.11448f, kFollows = 0.3f, kJaw = 0.0f, kSecondUp = 0.01641f, kCut = 1118.0f, kShelf = 3.6373f, kFalseHz = 95.0f,
          kJitter = 0.006f, kShimmer = 0.00043f, kWanders = 0.04632f, kQuivers = 0.05748f, kGives = 0.20365f, kShut = 0.17237f, kUneven = 0.03518f, kWiden = 0.70277f, kFold = 0.13722f, kAirTop = 3433.0f, kTop = 16000.0f,
          kSways1 = 0.02457f, kPeople = 0.0338f, kApart = 0.22f, kNotes = 1.2908f, kRasp = 0.04703f, kFlutter = 0.015f, kHiss = 0.5f, kHissAt = 3977.0f, kHissTop = 5176.0f, kShapes = 0.05f, kRing = 0.81681f, kRingAt = 3137.0f, kGritMoves = 0.4f, kHer = 0.22177f, kHerHiss = 1.0104f, kLower = 0.2295f,
          // the same of a woman
          kHerRasp = 0.01242f, kHerBreathy = 0.00744f, kHerNotes = 0.66114f, kHerFlutter = 0.00554f, kHerPeople = 0.01689f, kHerFirstUp = 0.15462f, kHerSecondUp = 0.00266f, kHerCut = 1247.8f, kHerShelf = 14.678f, kHerRing = 0.95974f, kHerRingAt = 3261.5f, kHerFold = 0.08021f, kHerWiden = 1.0941f, kHerUneven = 0.02588f, kHerShimmer = 0.0f, kHerTrembles = 0.22082f, kHerHissAt = 1678.4f,
          // for a belt, a scream, a growl and a shriek
          kHerJitters[4] = { 1.3293f, 1.3293f, 0.78f, 1.0f }, kHerPresses[4] = { 2.5308f, 2.5308f, 1.1896f, 1.0f }, kHerRoughs[4] = { 0.47837f, 0.47837f, 0.62619f, 1.0f }, kHerShelves[4] = { 1.0f, 0.91762f, 1.7206f, 1.0f },
          kEvens[4] = { 5.8f, 5.75f, 4.65f, 3.63f }, kHerEvens[4] = { 6.67f, 7.96f, 6.24f, 3.5f },
          kVaries[4] = { 1.0f, 1.0f, 5.542f, 3.9601f }, kFolds[4] = { 1.0f, 1.0f, 0.79467f, 0.39621f }, kRingTo[4] = { 1.0f, 1.0f, 1.6064f, 1.0307f }, kHissFrom[4] = { 1.0f, 1.0f, 1.5491f, 1.573f }, kWhites[4] = { 0.5f, 0.5f, 0.06304f, 0.06062f }, kRoughs[4] = { 0.4927f, 0.4927f, 0.86594f, 0.37697f }, kRings[4] = { 1.0f, 0.2963f, 0.37861f, 0.18789f }, kShelves[4] = { 1.0f, 1.4318f, 0.37457f, 0.52082f }, kLonger[4] = { 0.0f, 0.0f, 0.10097f, 0.0f }, kHisses[4] = { 1.0f, 1.8072f, 4.3848f, 0.05984f }, kPresses[4] = { 0.4682f, 0.4682f, 0.22951f, 0.1167f }, kPulls[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, kLoose[4] = { 1.399f, 1.399f, 1.7342f, 2.154f }, kRushes[4] = { 0.1392f, 0.1392f, 0.0712f, 1.2753f }, kJitters[4] = { 0.0984f, 0.0984f, 0.13f, 0.13f };
   #ifdef JOUSIMIES_SETTLING_CRIES
    private:
   #endif

    CryParams p;
    float sr = 48000.0f, dt = 0.001f, seconds = 0.0f, upAt = -1.0f, norm = 1.0f;
    float ahead[2][kBlock] = {}, wasL = 0.0f, wasR = 0.0f;
    int   live = 0, waiting = 0;
    bool  gainFresh = true;
    bool  done = true;
    std::array<Person, kMost> people;
    std::array<Row, kRows> rows;
    std::array<ChantMouth, kRows> mouths;
    Random dice, who;
};

} // namespace jousimies::dsp
