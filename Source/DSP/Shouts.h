/*
  ==============================================================================
    Jousimies - Shouts.h

    People who shout, bellow, cry and gasp. Their throats are those of the chants
    (ChantMouth.h); what the folds, the lungs and the jaw do is another matter
    than in singing, and is all in here:

      - The pitch travels. It leaps up to a peak, and the key says how high that is;
        then it sags and falls off. Nobody who shouts holds a note.
      - A throat under strain is rough. The false folds above the real ones begin to
        swing too, once for so many swings of the voice, and every time they close
        they press on it. How many swings that is changes from one time to the next.
      - A voice breaks: for a moment it leaps into another register and back.
      - Force changes everything at once: the folds snap shut harder, the jaw drops,
        the peak lies higher, the throat gets rougher.
      - Breath is an event of its own, out or in.

    No two times are the same, and no two people.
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
enum class ShoutKind { none = 0, shout, bellow, cry, wail, gasp, knocked, shudder, lastBreath, count };
/** What they say. (H, or straight out; the vowel; and where that goes.) New ones only at the end. */
enum class ShoutSays { hey = 0, ha, hoh, hah, ah, oh, uh, eh, ay, ow, count };
inline constexpr const char* kShoutKindNames[(int) ShoutKind::count] = { "Off", "Shout", "Bellow", "Cry", "Wail", "Gasp", "Knocked out", "Shudder", "Last breath" };
inline constexpr const char* kShoutSaysNames[(int) ShoutSays::count] = { "Hey", "Ha", "Hoh", "Hah", "Ah", "Oh", "Uh", "Eh", "Ay", "Ow" };

struct ShoutParams
{
    int   kind = 0, says = 0, people = 1;
    float force = 0.7f;            // how hard they do it
    float rough = 0.5f;            // how rough a throat gets under that strain
    float breaks = 0.2f;           // how often the voice gives way
    float travel = 0.5f;           // how far the pitch goes (the middle: as recorded people do it)
    float length = 0.5f;           // how long what has an end of its own takes (the middle: as they do)
    float air = 0.3f;
    float size = 0.0f;             // -1 a smaller head .. 1 a larger one
    float width = 0.6f;            // how far apart they stand
    bool  oneShot = true;          // it ends by itself; else the key says when
};

class ShoutNote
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
    float peaksAfter() const noexcept   { return people.empty() ? 0.0f : people[0].tops; }

    void start (const ShoutParams& params, float key, float velocity) noexcept
    {
        p = params;
        p.people = std::clamp (p.people, 1, kMost);
        seconds = 0.0f; upAt = -1.0f; done = false; waiting = 0; gainFresh = true;
        const float hard = clampf (p.force * (0.35f + 0.65f * velocity) + 0.18f * velocity - 0.05f, 0.0f, 1.0f);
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
    struct Leap { float at = 9.0e9f, lasts = 0.0f, by = 0.0f; };

    /** One of them, this time. */
    struct Person
    {
        bool  out = true, sings = false;
        float late = 0, tops = 0.1f, breath0 = 0, opens = 0, ends = 0, falls = 0.1f;       // when: they come in, are loudest, how long breath goes before the voice, the jaw takes to drop, the end begins, how long that takes
        float key = 60, from = 4, sag = 1, down = 5, tune = 0;                              // semitones: the peak, how far under it they begin, sag on the way, fall at the end
        float hard = 0.7f, rough = 0, air = 0.2f, kind = 2, loud = 1, pan = 0;
        float shakes = 0, shakeHz = 5.5f, vowelBy = 0.3f;                                  // a cry trembles
        float roughTo = 0.5f, roughNow = 0.5f, slowTo = 0, slow1 = 0, slow2 = 0, quick = 0, loudTo = 0, loud1 = 0;
        int   slowLeft = 0, roughLeft = 0;
        float dies = 1.6f, shakeAt = 0, swell = 0, even = 1;
        std::array<Leap, 3> leaps;
    };
    struct Row
    {
        float phase[kFour] = {}, lp1[kFour] = {}, lp2[kFour] = {}, low[kFour] = {}, air1[kFour] = {}, air2[kFour] = {}, jit[kFour] = {}, amp[kFour] = {}, air[kFour] = {}, inc[kFour] = {};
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

    struct Word { bool h; int a, b; float moves; };          // vowels of ChantShapes.h: A E I O U AE OE Y OO
    static Word wordOf (int says) noexcept
    {
        switch ((ShoutSays) says)
        {
            case ShoutSays::hey: return { true, 1, 2, 0.75f };
            case ShoutSays::ha:  return { true, 0, 5, 0.35f };
            case ShoutSays::hoh: return { true, 3, 4, 0.55f };
            case ShoutSays::hah: return { true, 5, 0, 0.8f };
            case ShoutSays::oh:  return { false, 3, 4, 0.5f };
            case ShoutSays::uh:  return { false, 6, 0, 0.3f };
            case ShoutSays::eh:  return { false, 1, 5, 0.5f };
            case ShoutSays::ay:  return { false, 5, 2, 0.7f };
            case ShoutSays::ow:  return { false, 0, 4, 0.75f };
            default:             return { false, 0, 5, 0.5f };
        }
    }

    /** Which kind of voice has its loudest cries up there: 0 a bass .. 6 a soprano. */
    static float kindFor (float key) noexcept
    {
        constexpr float at[] = { 40, 57, 64, 69, 73, 78, 84 };
        if (key <= at[0]) return 0.0f;
        for (int i = 1; i < 7; ++i) if (key < at[i]) return (float) (i - 1) + (key - at[i - 1]) / (at[i] - at[i - 1]);
        return 6.0f;
    }

    bool breathes() const noexcept { return p.kind >= (int) ShoutKind::gasp; }

    void seat (int r, float key, float hard) noexcept
    {
        rows[(size_t) r] = Row();
        auto& mouth = mouths[(size_t) r];
        float cm[kFour];
        const auto kind = (ShoutKind) p.kind;
        const Word word = wordOf (p.says);
        const float longer = std::exp2 ((p.length - 0.5f) * 2.0f), travels = p.travel * 3.2f;
        const bool crowd = p.people > 4;
        for (int i = 0; i < kFour; ++i)
        {
            const int n = r * kFour + i;
            auto& q = people[(size_t) n];
            q = Person();
            q.sings = n < p.people; q.out = ! q.sings;
            q.hard = clampf (hard * some (0.92f, 1.08f), 0.0f, 1.0f);
            const float many = p.people > 1 ? 1.0f : 0.0f;
            // (no two of them have the same peak: a crowd is a cloud of pitches around the key, one alone is on it)
            q.tune = crowd ? 2.6f * (dice.nextBipolar() + dice.nextBipolar()) * 0.5f + (n % 3 == 1 ? -12.0f * (float) (key > 64) : 0.0f) : 0.7f * many * dice.nextBipolar() + 0.12f * dice.nextBipolar();
            q.key  = key + q.tune;
            q.kind = clampf (kindFor (q.key) + (crowd ? 1.2f : 0.5f * many) * dice.nextBipolar() - 0.6f * p.size, 0.0f, 6.0f);
            q.late = many * (crowd ? 0.10f : 0.028f) * dice.nextUnipolar() * (n == 0 ? 0.0f : 1.0f);
            q.pan  = p.people > 1 ? p.width * (2.0f * ((float) ((n * 7) % p.people) + 0.5f) / (float) p.people - 1.0f) : 0.0f;
            q.loud = crowd ? about (1.0f, 0.6f) : 1.0f;
            q.air  = p.air;
            q.shakeAt = dice.nextUnipolar();
            q.dies = breathes() ? 1.6f : some (0.5f, 1.7f);
            const float hs = q.hard;
            switch (kind)
            {
                case ShoutKind::bellow:
                    q.breath0 = word.h ? 0.05f : 0.015f; q.opens = about (0.16f, 0.3f); q.tops = about (0.24f, 0.4f); q.ends = about (0.95f, 0.3f) * longer; q.falls = about (0.27f, 0.3f);
                    q.from = about (4.5f, 0.6f) * travels; q.sag = about (1.8f, 0.7f) * travels; q.down = about (7.0f, 0.5f) * travels; q.rough = p.rough * (0.55f + 0.75f * hs); q.vowelBy = 0.7f;
                    break;
                case ShoutKind::cry:
                    q.breath0 = word.h ? 0.05f : 0.01f; q.opens = about (0.10f, 0.3f); q.tops = about (0.15f, 0.5f); q.ends = about (0.60f, 0.4f) * longer; q.falls = about (0.17f, 0.4f);
                    q.from = about (4.0f, 0.8f) * travels; q.sag = about (1.0f, 0.8f) * travels; q.down = about (5.5f, 0.6f) * travels; q.rough = p.rough * (0.2f + 0.7f * hs); q.shakes = 0.25f; q.shakeHz = about (6.5f, 0.3f); q.vowelBy = 0.6f;
                    break;
                case ShoutKind::wail:
                    q.breath0 = 0.03f; q.opens = about (0.2f, 0.3f); q.tops = about (0.38f, 0.4f); q.ends = about (1.3f, 0.3f) * longer; q.falls = about (0.6f, 0.3f);
                    q.from = about (7.0f, 0.5f) * travels; q.sag = about (3.0f, 0.5f) * travels; q.down = about (8.0f, 0.4f) * travels; q.rough = p.rough * (0.15f + 0.5f * hs); q.shakes = 0.55f; q.shakeHz = about (5.6f, 0.3f); q.vowelBy = 0.8f;
                    break;
                case ShoutKind::gasp:
                    q.tops = about (0.075f, 0.5f) * longer; q.ends = about (0.15f, 0.4f) * longer; q.falls = about (0.30f, 0.4f) * longer; q.opens = 0.05f; q.from = about (6.0f, 0.5f) * travels; q.sag = about (0.8f, 0.8f); q.down = about (9.0f, 0.4f) * travels; q.rough = p.rough * 0.8f; q.vowelBy = 1.0f; break;
                case ShoutKind::knocked:
                    q.tops = about (0.03f, 0.3f); q.ends = about (0.07f, 0.4f) * longer; q.falls = about (0.26f, 0.4f) * longer; q.opens = 0.02f; q.from = 0.0f; q.sag = 2.0f; q.down = about (9.0f, 0.4f); q.rough = p.rough; q.vowelBy = 0.5f; break;
                case ShoutKind::shudder:
                    q.tops = about (0.35f, 0.3f) * longer; q.ends = about (0.75f, 0.3f) * longer; q.falls = about (0.12f, 0.3f); q.opens = 0.12f; q.shakeHz = about (7.5f, 0.3f); q.vowelBy = 1.0f; break;
                case ShoutKind::lastBreath:
                    q.tops = about (0.14f, 0.3f); q.ends = about (0.35f, 0.3f) * longer; q.falls = about (1.3f, 0.3f) * longer; q.opens = 0.1f; q.sag = 2.0f; q.down = 6.0f; q.rough = p.rough; q.vowelBy = 1.0f; break;
                default:
                    q.breath0 = word.h ? 0.055f : 0.01f; q.opens = about (0.07f, 0.3f); q.tops = about (0.15f, 0.6f); q.ends = q.tops + about (0.22f, 1.0f) * longer; q.falls = about (0.11f, 0.7f);
                    q.from = about (4.0f, 0.7f) * travels; q.sag = about (0.8f, 0.7f) * travels; q.down = about (5.5f, 0.6f) * travels; q.rough = p.rough * (0.3f + 0.8f * hs); q.vowelBy = 0.8f;
                    break;
            }
            q.falls *= std::exp2 (kEndings * dice.nextBipolar());
            if (! breathes()) q.ends = q.tops + (q.ends - q.tops) * std::exp2 (kEndings * 0.6f * dice.nextBipolar());
            // Where the voice gives way
            if (! breathes() && p.breaks > 0.0f)
            {
                const float whole = q.ends + q.falls;
                int next = 0;
                if (dice.nextUnipolar() < 1.3f * p.breaks) q.leaps[(size_t) next++] = { some (0.35f, 0.7f) * whole, some (0.05f, 0.16f), (dice.nextUnipolar() < 0.65f ? 1.0f : -1.0f) * some (4.0f, 8.0f) };
                if (dice.nextUnipolar() < 0.8f * p.breaks) q.leaps[(size_t) next++] = { q.breath0 + some (0.0f, 0.03f), some (0.03f, 0.07f), some (3.0f, 7.0f) };
                if (dice.nextUnipolar() < 0.8f * p.breaks) q.leaps[(size_t) next++] = { q.ends + 0.4f * q.falls, some (0.05f, 0.12f), some (4.0f, 9.0f) };
            }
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
        ChantMouth::Person who[kFour];
        for (int i = 0; i < kFour; ++i)
        {
            const auto& q = people[(size_t) (r * kFour + i)];
            auto& w = who[i];
            w.kind = q.kind; w.second = two && cm[i] < middle; w.size = clampf (cm[i] / 18.0f, 0.6f, 1.2f);
            const int v[3] = { word.a, word.b, breathes() ? 6 : word.a };
            const float has = (float) (w.second ? mouth.pieces - mouth.start : mouth.pieces) * mouth.piece, larger = has / cm[i] - 1.0f, f0 = midiNoteToHz (q.key);
            for (int k = 0; k < 3; ++k)
            {
                w.vowel[k] = v[k];
                for (int f = 0; f < 5; ++f) w.off[k][f] = larger + ChantMouth::bendsBy (q.kind, v[k], f) + 0.045f * dice.nextBipolar();
                // The jaw drops: whoever shouts has the first resonance far higher than in speech, and near the second overtone
                // or the ground tone where that can be
                if (k < 2 && ! breathes())
                {
                    const float hz = ChantMouth::hzFor (q.kind, v[k], 0), a = ChantMouth::hzFor (q.kind, 0, 0), force = 0.35f + 0.65f * q.hard;
                    w.opens[k] = clampf ((v[k] == 0 ? 0.0f : kJaw) * force * (k == 1 ? 0.55f : 1.0f), 0.0f, 1.0f);
                    const float now = hz + (a - hz) * w.opens[k], aim = std::max (now * (1.0f + kFirstUp * force), std::min (1.05f * f0, 1.45f * a));
                    if (aim > a) w.opens[k] = 1.0f - (1.0f - w.opens[k]) * 0.5f;
                    w.off[k][0] += clampf (aim / now - 1.0f, 0.0f, 0.55f);
                    w.off[k][1] += kSecondUp * force;
                }
            }
            mouth.shapeFor (i, w);
        }
        // As loud as any other key: what gets out of these mouths of the overtones of this peak
        if (! breathes())
        {
            Four all = 0.0f;
            float hz[kFour];
            for (int i = 0; i < kFour; ++i) hz[i] = midiNoteToHz (people[(size_t) (r * kFour + i)].key);
            for (int k = 1; k <= 14; ++k)
                for (int i = 0; i < kFour; ++i)
                {
                    const float f = hz[i] * (float) k;
                    if (f > 6000.0f) continue;
                    float got[kFour];
                    (mouth.passes (0, f, sr) * 0.6f + mouth.passes (0, f * 0.9f, sr) * 0.4f).to (got);
                    const float s = 1.0f / ((float) k * (1.0f + f * f / 9.0e6f));
                    float add[kFour] = {}; add[i] = got[i] * s * s;
                    all = all + Four::from (add);
                }
            float e[kFour];
            all.to (e);
            for (int i = 0; i < kFour; ++i) people[(size_t) (r * kFour + i)].even = 1.0f / std::sqrt (std::max (0.05f, e[i]));
        }
    }

    static float ease (float x) noexcept { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }

    void row (int r, float bend, float* left, float* right) noexcept
    {
        auto& q = rows[(size_t) r];
        auto& mouth = mouths[(size_t) r];
        const auto kind = (ShoutKind) p.kind;
        const Word word = wordOf (p.says);
        const bool in = kind == ShoutKind::gasp || kind == ShoutKind::shudder;
        float inc[kFour], amp[kFour], air[kFour], open[kFour], tilt[kFour], shelf[kFour], vowel[kFour], wider[kFour], rough[kFour], sway1[kFour] = {}, sway2[kFour] = {}, gl[kFour], gr[kFour], apart[kFour], throat[kFour];
        for (int i = 0; i < kFour; ++i)
        {
            auto& w = people[(size_t) (r * kFour + i)];
            const float t = seconds - w.late;
            const float to = (float) mouth.every / sr;
            // ---- when it ends -----
            const float least = w.tops * 1.15f;
            const float asked = p.oneShot || breathes() ? w.ends : upAt >= 0.0f ? std::max (least, upAt - w.late) : 1.0e9f;
            const float gone = clampf ((t - asked) / w.falls, 0.0f, 1.0f);
            if (gone >= 1.0f || ! w.sings) w.out = w.out || t > asked + w.falls + 0.25f || ! w.sings;
            const float body = std::isfinite (asked) && asked < 1.0e8f ? asked : std::max (t, w.ends);

            // ---- what never holds still -----
            if (--w.slowLeft <= 0) { w.slowTo = dice.nextBipolar(); w.loudTo = dice.nextBipolar(); w.slowLeft = (int) (some (0.05f, 0.16f) / dt); }
            w.slow1 += (w.slowTo - w.slow1) * (1.0f - std::exp (-dt / 0.030f)); w.slow2 += (w.slow1 - w.slow2) * (1.0f - std::exp (-dt / 0.030f));
            w.loud1 += (w.loudTo - w.loud1) * (1.0f - std::exp (-dt / 0.040f));
            w.quick += (dice.nextBipolar() - w.quick) * (1.0f - std::exp (-dt / 0.006f));
            if (--w.roughLeft <= 0) { w.roughTo = dice.nextUnipolar(); w.roughLeft = (int) (some (0.06f, 0.22f) / dt); }
            w.roughNow += (w.roughTo - w.roughNow) * (1.0f - std::exp (-dt / 0.025f));

            // ---- how high -----
            const float v0 = w.breath0 * 0.6f, up = ease ((t - v0) / std::max (0.02f, w.tops - v0));
            float st = w.key + bend - w.from * (1.0f - up) - w.sag * clampf ((t - w.tops) / std::max (0.15f, body - w.tops), 0.0f, 1.6f) - w.down * std::pow (gone, 1.5f);
            st += kWanders * w.slow2 + kQuivers * w.quick;
            w.shakeAt += w.shakeHz * dt; w.shakeAt -= std::floor (w.shakeAt);
            const float shaken = std::sin (kTwoPi * w.shakeAt) * w.shakes * ease ((t - w.tops) / 0.35f);
            st += 0.9f * shaken;
            float light = 0.0f;                                 // (another register: thinner)
            for (const auto& l : w.leaps)
            {
                const float in1 = clampf ((t - l.at) / 0.009f, 0.0f, 1.0f), out1 = clampf ((t - l.at - l.lasts) / 0.014f, 0.0f, 1.0f), on = in1 * (1.0f - out1);
                st += l.by * on;
                light = std::max (light, on * (l.by > 0.0f ? 1.0f : 0.4f));
            }
            inc[i] = std::min (0.45f, midiNoteToHz (st) * to);

            // ---- how hard, how loud -----
            const float arc = ease ((t - v0) / std::max (0.02f, w.tops - v0)) * (1.0f - 0.75f * gone), hard = w.hard * (0.45f + 0.55f * arc) * (1.0f - 0.45f * light);
            const float starts = clampf ((t - v0) / (0.018f + 0.35f * (w.tops - v0)), 0.0f, 1.0f);
            float level = starts * (0.42f + 0.58f * arc / std::max (0.25f, 1.0f - 0.75f * gone)) * (gone < 1.0f ? std::pow (1.0f - gone, w.dies) : 0.0f);
            level *= std::exp2 (kUneven * w.loud1 + 0.5f * kUneven * w.quick + 0.35f * shaken) * (1.0f - 0.35f * light) * std::exp2 (1.1f * (w.hard - 1.0f));
            // ---- the breath -----
            float breath = 0.0f, wide = 0.0f, hoarse = 0.0f;
            if (! breathes())
            {
                const float before = clampf (t / 0.018f, 0.0f, 1.0f) * (1.0f - clampf ((t - w.breath0) / 0.05f, 0.0f, 1.0f));
                const float after  = asked < 1.0e8f ? ease ((t - asked - 0.35f * w.falls) / (0.5f * w.falls)) * (1.0f - clampf ((t - asked - 0.8f * w.falls) / 0.16f, 0.0f, 1.0f)) : 0.0f;
                breath = ((word.h ? kLipsOff * (0.8f + 0.7f * w.air) : 0.08f) * before + 0.5f * w.air * after + level * w.air * kBreathy) * 0.5f;
                wide = std::max (before, 0.8f * after);
            }
            else
            {
                const float rise = clampf (t / w.tops, 0.0f, 1.0f);
                if (kind == ShoutKind::gasp)
                {
                    // (whoever is startled draws air in so fast that the folds are caught by it and squeak; then only the air is left)
                    const float ends1 = clampf ((t - asked) / (0.35f * w.falls), 0.0f, 1.0f);
                    level *= 0.75f * (1.0f - ends1) * (1.0f - 0.6f * w.air);
                    breath = ease (rise) * (0.30f + 0.70f * ease ((t - 0.6f * asked) / (0.5f * asked))) * std::pow (1.0f - gone, 1.5f);
                    wide = ease ((t - 0.7f * asked) / (0.4f * asked));
                    hoarse = 0.3f;
                }
                else
                {
                    float shape = (rise < 1.0f ? ease (rise) : 1.0f) * std::pow (1.0f - gone, kind == ShoutKind::lastBreath ? 2.2f : 1.7f);
                    const float has = kind == ShoutKind::knocked ? 0.75f * std::pow (1.0f - gone, 2.5f) : kind == ShoutKind::lastBreath ? 0.22f * std::pow (1.0f - gone, 3.0f) : 0.30f * ease ((rise - 0.2f) * 2.0f) * (1.0f - gone);
                    level = has * (1.0f - 0.8f * w.air) * clampf (t / 0.02f, 0.0f, 1.0f);
                    if (kind == ShoutKind::shudder)
                    {
                        const float catches = std::pow (0.5f + 0.5f * std::sin (kTwoPi * w.shakeAt), 1.5f);
                        shape *= 0.35f + 0.65f * catches;
                        level *= catches;
                    }
                    breath = shape;
                    wide = kind == ShoutKind::knocked ? 0.35f + 0.65f * gone : 0.8f;
                    hoarse = 0.6f;
                }
                breath *= std::exp2 (0.5f * w.loud1 + 0.25f * w.quick) * (0.6f + 0.6f * w.hard) * 0.55f;
            }
            amp[i]  = w.sings ? level * w.loud * w.even * kVoice : 0.0f;
            air[i]  = w.sings ? breath * w.loud * kBreath : 0.0f;
            apart[i] = wide;
            throat[i] = in ? 0.8f : 0.25f;
            open[i] = clampf (0.72f - kFold * hard + 0.2f * light + 0.2f * hoarse, 0.38f, 0.95f);
            const float cut = (900.0f + kCut * hard * hard) * (1.0f - 0.4f * light);
            tilt[i]  = 1.0f - std::exp (-kTwoPi * cut * to);
            shelf[i] = 0.25f + kShelf * hard;
            const float strain = clampf ((w.roughNow - kGate) * 2.2f, 0.0f, 1.0f) * (0.35f + 0.65f * arc) + 0.35f * ease (gone * 2.0f);
            rough[i] = clampf (w.rough * strain * (1.0f - 0.8f * light), 0.0f, 1.0f);
            const float opens = ease (t / std::max (0.02f, w.opens));
            vowel[i] = opens - 1.0f < -1.0e-3f && breathes() ? opens - 1.0f : ease ((t - w.tops) / std::max (0.08f, (body + w.falls - w.tops) * w.vowelBy)) * word.moves;
            wider[i] = -0.45f + 0.45f * opens + kWiden * hard * opens - 0.5f * gone;
            sway1[i] = -0.10f * (1.0f - opens) - 0.08f * gone + 0.03f * w.slow2;
            sway2[i] = 0.03f * w.loud1 + (in ? 0.06f : 0.0f);
            const float angle = (0.5f + 0.5f * w.pan) * kPi * 0.5f;
            gl[i] = std::cos (angle) * 1.41421f * norm;
            gr[i] = std::sin (angle) * 1.41421f * norm;
        }

        ChantMouth::Finger none[ChantMouth::numLimbs];
        for (auto& f : none) f = { Four (ChantMouth::kOpenWide), Four (1.0f), Four (2.0f) };
        const Four sways[ChantMouth::kSways] = { Four::from (sway1), Four::from (sway2) };
        mouth.stand (Four::from (vowel), 0.0f, none, 0.0f, Four::from (wider), sways, seconds <= 0.0f);
        Four y[kBlock];
        if      (mouth.every == 2) voice<2> (q, mouth, inc, amp, air, open, tilt, shelf, rough, apart, throat, y);
        else if (mouth.every == 4) voice<4> (q, mouth, inc, amp, air, open, tilt, shelf, rough, apart, throat, y);
        else                       voice<8> (q, mouth, inc, amp, air, open, tilt, shelf, rough, apart, throat, y);
        const Four l = Four::from (gl), rr = Four::from (gr);
        for (int j = 0; j < kBlock; ++j) { left[j] += (y[j] * l).sum(); right[j] += (y[j] * rr).sum(); }
    }

    template <int every>
    void voice (Row& q, ChantMouth& mouth, const float* incTo, const float* ampTo, const float* airTo, const float* open, const float* tilts, const float* shelfs, const float* roughs, const float* aparts, const float* throats, Four* out) noexcept
    {
        constexpr int steps = kBlock / every;
        const auto of = [] (const float* x) { return Four::from (x); };
        const float* white0 = noise().data() + (dice.nextU32() >> 16);
        const Four part = 1.0f / (float) steps;
        Four phase = of (q.phase), lp1 = of (q.lp1), lp2 = of (q.lp2), low = of (q.low), air1 = of (q.air1), air2 = of (q.air2), jit = of (q.jit), beat = of (q.beat), beats = of (q.beats), grip = of (q.grip), press = of (q.press), soft = of (q.soft), ins = of (q.ins);
        Four amp = of (q.amp), air = of (q.air), inc = seconds <= 0.0f ? of (incTo) : of (q.inc);
        const Four ampStep = (of (ampTo) - amp) * part, airStep = (of (airTo) - air) * part, incStep = (of (incTo) - inc) * part;
        const Four op = of (open), over = 1.0f / op, tilt = of (tilts), round = 1.0f - (1.0f - tilt) * (1.0f - tilt), shelf = of (shelfs), rough = of (roughs), apart = of (aparts), throat = of (throats);
        const float rate = sr / (float) every;
        const float shelfBy = 1.0f - std::exp (-kTwoPi * 1000.0f / rate), softly = 1.0f - std::exp (-kTwoPi * kAirTop / rate), topBy = 1.0f - std::exp (-kTwoPi * kTop / rate), from1 = 1.0f - std::exp (-kTwoPi * 350.0f / rate), loudBy = std::sqrt (rate / 24000.0f);
        const float pressBy = 1.0f - std::exp (-kTwoPi * 260.0f / rate);
        const Four none[ChantMouth::numLimbs] = { 0.0f, 0.0f, 0.0f };
        constexpr int glides = std::max (1, steps / ChantMouth::kGlides), atOnce = std::max (1, ChantMouth::kGlides / steps);
        // (the false folds swing some 70 times in a second: once for so many swings of the voice)
        const Four many = greater (1.6f, inc * (rate / kFalseHz));
        for (int k = 0; k < steps; ++k, out += every)
        {
            if (k % glides == 0) for (int i = 0; i < atOnce; ++i) mouth.goOn();
            const Four white = of (white0 + k * kFour), white2 = of (white0 + 1024 + k * kFour);
            inc = inc + incStep; amp = amp + ampStep; air = air + airStep;
            // How far the false folds have closed: slowly shut, and quickly out of the way
            const Four along = lesser (1.0f, (beat + phase) / beats), shut = along * along * (3.0f - 2.0f * along);
            press = press + pressBy * (rough * grip * (2.0f * shut - 0.75f) - press);
            const Four holds = greater (0.06f, 1.0f - kPresses * press);
            const Four pulls = 1.0f - kPulls * press;
            const Four at = phase * over;
            const Four flow = whereUnder (at, 1.0f, 6.75f * at * at * (1.0f - at));
            Four y = whereUnder (at, 1.0f, at * (2.0f - 3.0f * at)), after = phase - op;
            after = after + whereUnder (after, 0.0f, 1.0f);
            const Four go = inc * pulls * (1.0f + jit), inv = 1.0f / greater (go, 1.0e-4f);
            const auto snap = [] (Four x) { const Four a = greater (0.0f, 2.0f - x), b = greater (0.0f, 1.0f - x), a2 = a * a, b2 = b * b; return a2 * a2 - 4.0f * b2 * b2; };
            y = y + (snap ((1.0f - after) * inv) - snap (after * inv)) * (1.0f / 24.0f);
            const Four next = phase + go, wraps = whole (next);
            phase = next - wraps;
            beat = beat + wraps;
            const Four goesOn = whereUnder (beat, beats - 0.01f, 1.0f), anew = 1.0f - goesOn;
            // (how many it is the next time, and how hard they press then: never twice the same)
            beats = beats + anew * (greater (1.0f, whole (many * (1.0f + 0.45f * rough * white) + 0.5f)) - beats);
            grip  = grip + anew * (greater (0.1f, 1.0f + 0.55f * white2) - grip);
            beat  = beat * goesOn;
            jit = jit + wraps * ((0.010f + kJitter * rough) * white - jit);

            lp1 = lp1 + tilt * (y * (1.0f + 6.0f * jit) - lp1);
            lp2 = lp2 + round * (lp1 - lp2);
            soft = soft + topBy * (lp2 - soft);
            low = low + shelfBy * (soft - low);
            const Four sings = (soft + shelf * (soft - low)) * amp * holds;
            air1 = air1 + softly * (white - air1);
            ins = ins + softly * (air1 - ins);
            air2 = air2 + from1 * (ins - air2);
            // (air goes by where the folds are open: in puffs under a voice, in one stream when they stand apart)
            const Four stream = (ins - air2) * air * loudBy, gust = apart + (1.0f - apart) * (0.25f + 1.2f * flow) * (0.5f + holds * 0.5f);
            // (a throat that presses rushes where the false folds nearly touch)
            const Four rush = (ins - air2) * amp * rough * greater (0.0f, press) * (kRushes * loudBy);
            (void) throat;
            mouth.spread<every> (mouth.step (sings + rush + stream * gust * 0.5f, stream, 0.25f + 0.75f * apart * 1.0f, kGives - kShut * flow - 0.25f * apart, none, nullptr), out);
        }
        phase.to (q.phase); lp1.to (q.lp1); lp2.to (q.lp2); low.to (q.low); air1.to (q.air1); air2.to (q.air2); jit.to (q.jit); beat.to (q.beat); beats.to (q.beats); grip.to (q.grip); press.to (q.press); soft.to (q.soft); ins.to (q.ins);
        amp.to (q.amp); air.to (q.air); inc.to (q.inc);
    }

    static constexpr float kVoice = 0.42f, kBreath = 0.9f, kLevel = 0.25f;
    // Settled against recorded people (tools/bench/shouts/settle.py)
   #ifndef JOUSIMIES_SETTLING_SHOUTS
    static constexpr
   #else
    public: static inline
   #endif
    float kBreathy = 0.043f, kLipsOff = 0.666f, kFirstUp = 0.395f, kJaw = 0.578f, kSecondUp = 0.10f, kCut = 6460.0f, kShelf = 12.0f, kPresses = 0.35f, kFalseHz = 30.6f, kRushes = 0.121f,
          kJitter = 0.0176f, kWanders = 0.9f, kQuivers = 0.35f, kGives = 0.25f, kShut = 0.193f, kPulls = 0.132f, kUneven = 0.786f, kWiden = 0.903f, kFold = 0.318f, kEndings = 0.9f, kGate = 0.592f, kAirTop = 2000.0f, kTop = 7520.0f;
   #ifdef JOUSIMIES_SETTLING_SHOUTS
    private:
   #endif

    ShoutParams p;
    float sr = 48000.0f, dt = 0.001f, seconds = 0.0f, upAt = -1.0f, norm = 1.0f;
    float ahead[2][kBlock] = {}, wasL = 0.0f, wasR = 0.0f;
    int   live = 0, waiting = 0;
    bool  gainFresh = true;
    bool  done = true;
    std::array<Person, kMost> people;
    std::array<Row, kRows> rows;
    std::array<ChantMouth, kRows> mouths;
    Random dice;
};

} // namespace jousimies::dsp
