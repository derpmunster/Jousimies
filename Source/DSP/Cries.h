/*
  ==============================================================================
    Jousimies - Cries.h

    Voices at full force that are played like an instrument: a belt, a scream, a
    growl, a shriek, a gasp; one of them, or a crowd that strikes at once. The key
    is the note.

    Who sings here is who sings in the chants: the same throats (ChantMouth.h), the
    same folds, which swing wide and close cleanly and hardly ever differ from one
    swing to the next, the same air under a voice that stands alone, and the same life
    in its color, every band by itself (ChantLife.h). What is new:

      - The posture of a belt. The jaw drops, the mouth is wide, the chest voice goes
        all the way up, and the first resonance climbs towards an overtone of the note.
      - The performance. Nobody hits a note like a key: they come from below, land,
        lean on it, swell, let the vibrato grow out of it, and fall away from it.
        No two notes of a singer do that alike, and no two of a crowd.
      - The tear. A throat that is torn is not a buzz that is shaken. In recorded screams
        every band goes up and down by itself, and what lies between the overtones is
        noise in the time of the folds, never a steady tone under the note (that is
        heard as a machine that drones; docs/V15_CRIES_NOTES.md has the figures).
  ==============================================================================
*/
#pragma once

#include "ChantLife.h"
#include "ChantMouth.h"
#include "ChantSingers.h"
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
    float grit = 0.0f;             // how torn the voice is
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
    static constexpr int kFour = Four::kSize, kRows = 6, kMost = kRows * kFour, kBlock = 2 * kControlBlock, kSoloists = 3, kTakes = 4;

    void prepare (float sampleRate, int index) noexcept
    {
        sr = sampleRate;
        const uint32_t seed = 0x3C6EF372u ^ (0x9E3779B9u * (uint32_t) (index + 1));
        dice.setSeed (seed);
        (void) noise();
        dt = (float) kBlock / sr;
        for (auto& m : mouths) m.silence();
        for (int i = 0; i < kSoloists; ++i) lives[(size_t) i].prepare (sr, seed ^ (0xA54FF53Au * (uint32_t) (i + 1)));
        for (int r = 0; r < kRows; ++r) shades[(size_t) r].prepare (sr, seed ^ (0x510E527Fu * (uint32_t) (r + 1)));
        done = true;
    }

    bool  finished() const noexcept     { return done && waiting <= 0; }

    void start (const CryParams& params, float key, float velocity) noexcept
    {
        p = params;
        p.people = std::clamp (p.people, 1, kMost); p.kind = std::clamp (p.kind, 1, (int) CryKind::count - 1);
        seconds = 0.0f; upAt = -1.0f; done = false; waiting = 0; gainFresh = true; blocks = 0;
        live = (p.people + kFour - 1) / kFour;
        norm = std::pow ((float) p.people, -0.42f);
        alone = p.people <= kSoloists;
        for (int r = 0; r < live; ++r) seat (r, key, clampf (p.force * (0.4f + 0.6f * velocity), 0.0f, 1.0f));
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
        for (int r = 0; r < live; ++r)
        {
            bool all = true;
            for (int i = 0; i < kFour; ++i) all = all && people[(size_t) (r * kFour + i)].out;
            if (all) continue;
            done = false;
            row (r, bend, left, right);
        }
        seconds += dt;
        ++blocks;
    }

private:
    /** One of them, this time. */
    struct Person
    {
        bool  out = true, sings = false;
        // who it is
        float kind = 2, high = 0, key = 60, loud = 1, pan = 0, bright = 0, even = 1, far = 0, head1 = 0, head2 = 0;
        ChantSwing swings;
        float shape1 = 0, shape2 = 0;
        // how they sing this one: when they come in, how long breath goes before the voice, how long the folds take to swing wide, the jaw to drop, the pitch to be there, the voice to go
        float hard = 0.8f, late = 0, breath0 = 0, rises = 0.05f, opens = 0.08f, lands = 0.08f, falls = 0.15f, holds = 1.0e9f;
        float from = 1, past = 0.2f, pastFor = 0.07f, down = 2;                              // semitones: under the note at first, past it once, and down at the end
        float leansOn = 2, leansFor = 0.15f, swells = 1, swellsBy = 0.8f, gives = 1;       // dB, seconds: the blow, what grows behind it, and what is lost in a second after that
        float shakes = 0, shakeHz = 5.3f, shakeAfter = 0.4f, shakeBuilds = 0.5f, shakeAt = 0, shakeLeans = 0;
        // what never holds still
        float slowTo = 0, slow1 = 0, slow2 = 0, loudTo = 0, loud1 = 0, loud2 = 0, tintTo = 0, tint1 = 0, tint2 = 0, quick1 = 0, quick2 = 0;
        int   slowLeft = 0, loudLeft = 0, tintLeft = 0;
    };
    struct Row
    {
        float phase[kFour] = {}, jit[kFour] = {}, lp1[kFour] = {}, lp2[kFour] = {}, low[kFour] = {}, air1[kFour] = {}, air2[kFour] = {}, air3[kFour] = {}, under1[kFour] = {}, under2[kFour] = {}, blown[kFour] = {};
        float tear1[kFour] = {}, tear2[kFour] = {}, tear3[kFour] = {}, tear4[kFour] = {}, wild1[kFour] = {}, wild2[kFour] = {}, wild3[kFour] = {};
        float amp[kFour] = {}, air[kFour] = {}, inc[kFour] = {}, tears[kFour] = {}, ring1[kFour] = {};
    };
    /** What folds and lungs do in one block. */
    struct Turn { float rings[kFour], inc[kFour], amp[kFour], air[kFour], apart[kFour], pulsed[kFour], open[kFour], tilt[kFour], shelf[kFour], blows[kFour], tears[kFour], tearFrom[kFour], wildPitch[kFour], wildLoud[kFour], head1[kFour], head2[kFour]; };

    static float ease (float x) noexcept { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
    static float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }
    float some (float a, float b) noexcept { return a + (b - a) * dice.nextUnipolar(); }
    float bell() noexcept { return (dice.nextBipolar() + dice.nextBipolar() + dice.nextBipolar()) * 0.7f; }                // (nearly always between -1.5 and 1.5)
    float about (float x, float by) noexcept { return x * std::exp2 (by * bell()); }
    float theirs() noexcept { return (who.nextBipolar() + who.nextBipolar() + who.nextBipolar()) * 0.7f; }                   // the same for every note of a singer
    /** A man's figure or a woman's. */
    static float at (float his, float hers, float high) noexcept { return his + (hers - his) * high; }
    static float at (const float (&of)[2], float high) noexcept { return of[0] + (of[1] - of[0]) * high; }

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
        const float man = clampf ((key - 38.0f) / 9.0f, 0.4f, 2.0f), her = clampf (4.0f + (key - 57.0f) / 9.0f, 4.0f, 6.0f);
        return woman < 0.5f ? man : her;
    }
    /** The same figure of all kinds of voice, and of what lies between two of them. */
    template <typename Of>
    static float ofVoice (float kind, Of of) noexcept
    {
        const float v = clampf (kind, 0.0f, (float) kNumChantVoices - 1.001f);
        return mix (of (kChantVoices[(int) v]), of (kChantVoices[(int) v + 1]), v - (float) (int) v);
    }

    bool breathes() const noexcept { return p.kind == (int) CryKind::gasp; }
    bool isTorn() const noexcept   { return p.grit > 0.0f && ! breathes(); }

    /** How the folds swing that hard: how much of a cycle they are open, where the voice begins to round off (Hz), and how much more there is above a thousand Hertz. */
    struct Swing { float open, hz, top; };
    static Swing swingsAt (const Person& q, float hard) noexcept
    {
        const float x = clampf ((hard - 0.2f) * (2.0f / 0.6f), 0.0f, 2.0f);
        const int   k = std::min (1, (int) x);
        const auto  by = [k, t = x - (float) k] (const float (&of)[3]) { return mix (of[k], of[k + 1], t); };
        Swing w;
        w.open = mix (by (kFoldsOpen[0]) - 0.011f * clampf (q.key - 53.0f, 0.0f, 14.0f) * (1.0f - q.high), by (kFoldsOpen[1]), q.swings.thin) - at (kPressed, q.high) * q.swings.weight;
        w.hz   = std::exp2 (mix (std::log2 (12500.0f), std::log2 (by (kFoldsHz)), q.swings.thin));
        w.top  = mix (by (kFoldsTop[0]), by (kFoldsTop[1]), q.swings.thin) * std::exp2 (q.bright) * at (kTops, q.high);
        return w;
    }
    /** The power such folds put into one overtone: that of the pulse of a cycle, and what is left of it (see sentWords in VoicesChoir.h). */
    static float sent (const Swing& w, float f0, int h) noexcept
    {
        const float a = kTwoPi * (float) h * w.open, c = std::cos (a), s = std::sin (a), by = 1.0f / a, by2 = by * by, by3 = by2 * by;
        const float re = 2.0f * (c + a * s - 1.0f) * by2 - 3.0f * (s * by + 2.0f * c * by2 - 2.0f * s * by3);
        const float im = 2.0f * (a * c - s) * by2 - 3.0f * (c * by - 2.0f * s * by2 - 2.0f * c * by3 + 2.0f * by3);
        const float hz = f0 * (float) h, t3 = hz * 0.001f, t1 = hz / w.hz, t2 = 0.5f * t1, top = 1.0f + w.top;
        return w.open * w.open * (re * re + im * im) * (1.0f + top * top * t3 * t3) / ((1.0f + t1 * t1) * (1.0f + t2 * t2) * (1.0f + t3 * t3));
    }

    void seat (int r, float key, float hard) noexcept
    {
        rows[(size_t) r] = Row();
        auto& mouth = mouths[(size_t) r];
        float cm[kFour];
        const auto kind = (CryKind) p.kind;
        const Word word = wordOf (p.says);
        const bool many = p.people > 1;
        const float crowd = clampf ((float) (p.people - 1) / 7.0f, 0.0f, 1.0f);
        for (int i = 0; i < kFour; ++i)
        {
            const int n = r * kFour + i;
            auto& q = people[(size_t) n];
            q = Person();
            who.setSeed (0x9E3779B9u ^ (0x85EBCA6Bu * (uint32_t) (p.singer * 64 + n + 1))); (void) who.nextU32(); (void) who.nextU32();
            q.sings = n < p.people; q.out = ! q.sings;
            q.hard = clampf (hard * some (0.95f, 1.04f), 0.0f, 1.0f);
            q.high = ((float) n + 0.5f) / (float) p.people < p.woman ? 1.0f : 0.0f;
            q.key  = key + (many ? kApart * mix (0.4f, 1.0f, crowd) : kOff) * bell();
            q.kind = kindFor (q.key, q.high) + (many ? 0.7f : 0.35f) * theirs() - 0.8f * p.size;
            q.kind = q.high > 0.5f ? clampf (q.kind, 4.0f, 6.0f) : clampf (q.kind, 0.0f, 2.0f);
            q.swings = swingOf (q.kind, q.key, kind == CryKind::shriek ? ChantRegister::mixed : ChantRegister::chest);
            q.bright = ofVoice (q.kind, [] (const ChantVoice& x) { return x.bright; }) + 0.3f * theirs() + 0.15f * bell();
            q.late = many && n > 0 ? kLate * mix (0.4f, 1.0f, crowd) * std::abs (bell()) : 0.0f;
            q.pan  = many ? p.width * (2.0f * ((float) ((n * 7) % p.people) + 0.5f) / (float) p.people - 1.0f) : 0.0f;
            q.loud = many ? about (1.0f, 0.35f) : 1.0f;

            // ---- how they sing this one -----
            q.breath0 = breathes() ? about (kGaspsIn, 0.4f) * (word.h ? 1.3f : 1.0f) : word.h ? about (kAitch, 0.4f) : 0.004f;
            q.holds  = breathes() ? about (kGaspHolds, 0.4f) : 1.0e9f;
            q.rises  = about (breathes() ? kGaspRises : 0.072f - 0.040f * q.hard, 0.4f);
            q.opens  = about (word.h ? 0.07f : 0.11f, 0.4f);
            q.from   = 5.0f * p.scoop * about (1.0f, 0.5f) + 0.25f + 0.35f * dice.nextUnipolar();
            q.lands  = about (0.055f + 0.018f * std::min (5.0f, q.from), 0.4f);
            q.past   = (kPast[0] + kPast[1] * p.scoop) * (1.0f + 0.7f * bell());   q.pastFor = about (0.07f + 0.10f * std::min (1.0f, 2.0f * p.scoop), 0.4f);
            q.leansOn = about (kLeansOn, 0.6f);   q.leansFor = about (0.14f, 0.5f);
            q.swells = kSwells * (1.0f + 0.7f * bell());   q.swellsBy = about (0.75f, 0.5f);   q.gives = about (1.2f, 0.8f);
            q.falls  = about (breathes() ? kGaspFalls : 0.12f, 0.4f) * (1.0f + 1.2f * p.fall);
            q.down   = 12.0f * p.fall * about (1.0f, 0.4f) + 0.5f;
            q.shakes = std::max (p.vibrato, kShakes) * about (std::exp2 (0.25f * theirs()), 0.25f);          // (nobody holds a note at full force quite straight)
            q.shakeHz = p.vibratoHz * std::exp2 (0.07f * theirs() + 0.04f * bell());
            q.shakeAfter = about (p.vibratoAfter, 0.35f);   q.shakeBuilds = about (0.55f, 0.4f);   q.shakeAt = many ? dice.nextUnipolar() : 0.0f;   q.shakeLeans = 0.15f * bell();
            q.shape1 = 0.03f * theirs() + 0.02f * bell();   q.shape2 = 0.03f * theirs() + 0.02f * bell();
            cm[i] = ChantMouth::longFor (q.kind) * (1.0f + 0.10f * p.size + 0.02f * theirs()) * (1.0f - at (kShorter, q.high) * q.hard);
            if (r == 0 && alone && q.sings)
            {
                auto& life = lives[(size_t) i];
                life.clear();
                life.begin (false, q.high > 0.5f, q.breath0 + q.late, 0.0f);
                life.comesIn();
            }
        }
        shades[(size_t) r].clear();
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
            who.setSeed (0x9E3779B9u ^ (0xC2B2AE35u * (uint32_t) (p.singer * 64 + r * kFour + i + 1))); (void) who.nextU32(); (void) who.nextU32();
            ChantMouth::Person w;
            w.kind = q.kind; w.second = two && cm[i] < middle; w.size = clampf (cm[i] / 18.0f, 0.6f, 1.2f);
            const int v[3] = { word.a, word.b, word.starts < 0 ? word.a : word.starts };
            const float has = (float) (w.second ? mouth.pieces - mouth.start : mouth.pieces) * mouth.piece, larger = has / cm[i] - 1.0f, f0 = midiNoteToHz (q.key), scale = ChantMouth::longFor (q.kind) / cm[i];
            for (int k = 0; k < 3; ++k)
            {
                w.vowel[k] = v[k];
                for (int f = 0; f < 5; ++f) w.off[k][f] = larger + ChantMouth::bendsBy (q.kind, v[k], f) + kPeople * (p.people > 1 ? kOthers : 1.0f) * (0.8f * theirs() + 0.4f * bell());
                if (k == 2 || breathes()) continue;
                // The jaw drops: whoever sings at full force has the first resonance far higher than in speech, and near an overtone where that can be
                const float hz = ChantMouth::hzFor (q.kind, v[k], 0) * scale, a = ChantMouth::hzFor (q.kind, 0, 0) * scale, force = q.hard;
                w.opens[k] = clampf ((v[k] == 1 || v[k] == 2 || v[k] == 5 ? kJaw : 0.0f) * force, 0.0f, 1.0f);      // (Eh, Ee and their like: closed ones bleat when they are shouted. Oh and Oo stay round)
                const float now = hz + (a - hz) * w.opens[k];
                float aim = now * (1.0f + at (kFirstUp, q.high) * force);
                for (int h = 1; h <= 3; ++h) { const float near = 1.03f * f0 * (float) h; if (near > 0.8f * aim && near < 1.3f * aim) { aim += kFollows * (near - aim); break; } }
                if (1.02f * f0 > aim) aim = std::min (1.02f * f0, 1.5f * a);
                w.off[k][0] += clampf (aim / now - 1.0f, -0.2f, 0.6f);
                w.off[k][1] += at (kSecondUp, q.high) * force;
            }
            mouth.shapeFor (i, w);
        }
        // As loud as any other note, whoever sings it: what gets out of these mouths of the overtones of this note, as the ear has it
        {
            float e[kFour] = {}, first[kFour] = {}, next[kFour] = {};
            Swing w[kFour];
            for (int i = 0; i < kFour; ++i) w[i] = swingsAt (people[(size_t) (r * kFour + i)], people[(size_t) (r * kFour + i)].hard);
            const float f0 = midiNoteToHz (key);
            for (int h = 1; h <= 28 && f0 * (float) h < 6000.0f; ++h)
            {
                const float f = f0 * (float) h;
                float got[kFour];
                Four through = mouth.passes (0, f, sr);
                if (h == 1) through = 0.7f * through + 0.15f * (mouth.passes (0, f * 0.955f, sr) + mouth.passes (0, f * 1.047f, sr));
                through.to (got);
                for (int i = 0; i < kFour; ++i)
                {
                    const float power = got[i] * sent (w[i], f0, h);
                    if (h == 1) first[i] = power; else if (h <= 3) next[i] = std::max (next[i], power);
                    e[i] += power * f * f / (f * f + 202500.0f) * (f > 1500.0f ? 1.6f : 1.0f);
                }
            }
            // (a shriek goes over into the head voice on its way up: there the first overtone carries it, whatever the mouth does)
            const float up = kind == CryKind::shriek ? ease (std::log2 (f0 / kHeadFrom) * 2.0f) : 0.0f;
            for (int i = 0; i < kFour && up > 0.0f; ++i)
            {
                auto& q = people[(size_t) (r * kFour + i)];
                const float more = std::sqrt (std::max (1.0f, next[i] / std::max (1.0e-9f, first[i]) * std::exp2 ((at (kHead, q.high) - 24.0f * (1.0f - up)) * (1.0f / 3.0103f)))) - 1.0f;
                const float a = kTwoPi * w[i].open, c = std::cos (a), s = std::sin (a), by2 = 1.0f / (a * a), by3 = by2 / a;
                q.head1 =  more * 2.0f * w[i].open * (2.0f * (c + a * s - 1.0f) * by2 - 3.0f * (s / a + 2.0f * c * by2 - 2.0f * s * by3));
                q.head2 = -more * 2.0f * w[i].open * (2.0f * (a * c - s) * by2 - 3.0f * (c / a - 2.0f * s * by2 - 2.0f * c * by3 + 2.0f * by3));
                e[i] += first[i] * ((1.0f + more) * (1.0f + more) - 1.0f) * f0 * f0 / (f0 * f0 + 202500.0f);
            }
            for (int i = 0; i < kFour; ++i) people[(size_t) (r * kFour + i)].even = 1.0f / std::sqrt (std::max (1.0e-5f, e[i]));
        }
    }

    void row (int r, float bend, float* left, float* right) noexcept
    {
        auto& q = rows[(size_t) r];
        auto& mouth = mouths[(size_t) r];
        const Word word = wordOf (p.says);
        Turn m;
        float vowel[kFour], wider[kFour], sway1[kFour], sway2[kFour], gl[kFour], gr[kFour];
        const float steps = sr / (float) mouth.every, to = 1.0f / steps;
        const auto nears = [this] (float seconds_) { return 1.0f - std::exp (-dt / seconds_); };
        const float slowBy = nears (0.12f), loudBy = nears (0.10f), tintBy = nears (0.08f), quickBy = nears (0.010f);
        for (int i = 0; i < kFour; ++i)
        {
            auto& w = people[(size_t) (r * kFour + i)];
            const float t = seconds - w.late, v0 = w.breath0, asked = std::min (v0 + w.holds, upAt >= 0.0f ? std::max (v0 + w.rises + 0.03f, upAt - w.late) : 1.0e9f);
            const float gone = clampf ((t - asked) / w.falls, 0.0f, 1.0f);
            if (gone >= 1.0f || ! w.sings) w.out = w.out || t > asked + w.falls + (breathes() ? 0.6f : 0.2f) || ! w.sings;

            // ---- What never holds still -----
            if (--w.slowLeft <= 0) { w.slowTo = dice.nextBipolar(); w.slowLeft = (int) (some (0.12f, 0.4f) / dt); }
            if (--w.loudLeft <= 0) { w.loudTo = dice.nextBipolar(); w.loudLeft = (int) (some (0.10f, 0.35f) / dt); }
            if (--w.tintLeft <= 0) { w.tintTo = dice.nextBipolar(); w.tintLeft = (int) (some (0.08f, 0.30f) / dt); }
            w.slow1 += (w.slowTo - w.slow1) * slowBy;   w.slow2 += (w.slow1 - w.slow2) * slowBy;
            w.loud1 += (w.loudTo - w.loud1) * loudBy;   w.loud2 += (w.loud1 - w.loud2) * loudBy;
            w.tint1 += (w.tintTo - w.tint1) * tintBy;   w.tint2 += (w.tint1 - w.tint2) * tintBy;
            w.quick1 += (dice.nextBipolar() - w.quick1) * quickBy;   w.quick2 += (w.quick1 - w.quick2) * quickBy;

            // ---- The vibrato grows out of the note; no two of its swings are alike -----
            w.shakeAt += w.shakeHz * dt * (1.0f + 0.10f * w.slow2 + 1.2f * w.quick2);   w.shakeAt -= std::floor (w.shakeAt);
            const float grown = ease ((t - v0 - w.shakeAfter) / w.shakeBuilds) * (1.0f - gone), sine = std::sin (kTwoPi * w.shakeAt);
            const float wave = (sine + w.shakeLeans * (sine * sine - 0.5f)) * grown * (1.0f + 0.7f * w.loud2), cents = w.shakes * wave;

            // ---- The one who stands alone has a life of their own (see ChantLife) -----
            const bool lives1 = alone && r == 0 && w.sings;
            const float alive = lives1 ? kAlive * (0.4f + 0.6f * ease ((t - v0) / 0.35f)) : 0.0f;
            if (lives1)
            {
                auto& life = lives[(size_t) i];
                life.go (dt, alive, cents * (1.0f / 50.0f), kBlock);
                life.standsOn (w.high > 0.5f ? midiNoteToHz (w.key + bend) : 0.0f, alive, kBlock);
            }

            // ---- How high -----
            const float there = ease ((t - 0.6f * v0) / w.lands), over = (t - 0.6f * v0 - 0.7f * w.lands) / w.pastFor;
            const float st = w.key + bend - w.from * (1.0f - there) + (over > 0.0f ? w.past * over * std::exp (1.0f - over) : 0.0f) - w.down * gone * (0.4f + 0.6f * gone)
                           + 0.01f * (cents + (lives1 ? lives[(size_t) i].centsNow() : 0.0f) + kWanders * w.slow2 + kQuivers * w.quick2);
            m.inc[i] = std::min (0.45f, midiNoteToHz (st) * to);

            // ---- How loud: the blow, what grows behind it, and how it goes -----
            const float swung = ease ((t - v0) / w.rises) * (1.0f - ease (gone * gone)) , top = v0 + w.swellsBy;          // (the pitch falls first, the voice goes after it)
            const float dB = w.leansOn * std::exp (-std::max (0.0f, t - v0 - w.rises) / w.leansFor) + w.swells * (ease ((t - v0) / w.swellsBy) - 1.0f) - w.gives * std::max (0.0f, t - top) + kUneven * w.loud2 + 0.004f * cents;
            const float on = w.sings ? w.loud * w.even * std::exp2 (dB * (1.0f / 6.0206f)) * std::exp2 (1.6f * (w.hard - 1.0f)) : 0.0f;
            const float before = breathes() ? kGaspAir * ease (t / (0.7f * v0)) * (1.0f - ease ((t - v0 + 0.02f) / 0.05f)) : clampf (t / 0.012f, 0.0f, 1.0f) * (1.0f - clampf ((t - v0) / 0.04f, 0.0f, 1.0f)) * (word.h ? 1.0f : 0.08f);
            const float goes   = (t - asked - 0.7f * w.falls) / (breathes() ? 0.4f : 0.14f), left_ = clampf (1.0f - goes, 0.0f, 1.0f);
            const float after  = asked < 1.0e8f ? (breathes() ? kGaspAir : 1.0f) * ease ((t - asked - 0.3f * w.falls) / (0.6f * w.falls)) * (goes > 0.0f ? left_ * left_ : 1.0f) : 0.0f;
            const float full = std::min (1.0f, 1.1f * swung), touch = 0.08f + 0.92f * full * std::sqrt (full);
            m.amp[i] = on * swung * (breathes() ? kGaspVoice : kVoice);                               // (the course of its loudness is the cry's own: ChantLife lets some notes grow slowly, and lets go at once)
            m.air[i] = on * kBreath * (kLipsOff * (0.6f + 0.9f * p.air) * before + (breathes() ? 0.3f + 0.7f * p.air : kAfter * p.air) * after + (breathes() ? kGaspBreathy : kBreathy) * (0.3f + p.air) * swung);
            m.apart[i] = std::max (before, 0.8f * after);
            m.pulsed[i] = std::min (1.0f, 1.3f * swung);

            // ---- The folds -----
            const Swing s = swingsAt (w, w.hard);
            const float tells = kBrightens * dB + kTints * w.tint2 - 0.3f * w.far;
            m.open[i]  = clampf (s.open + 0.10f * (1.0f - full) + (breathes() ? kGaspOpen : 0.0f), 0.40f, 0.95f);
            m.tilt[i]  = 1.0f - std::exp (-kTwoPi * std::min (0.45f * steps, s.hz * touch * std::exp2 (0.5f * tells)) * to);
            m.shelf[i] = s.top * touch * std::exp2 (tells);
            m.rings[i] = at (kRings, w.high) * w.hard * touch * std::exp2 (1.5f * tells) * (isTorn() ? 1.0f - kTornRings * std::min (1.0f, 1.5f * p.grit) : 1.0f);
            const float f0 = midiNoteToHz (w.key + bend), less = std::min (1.0f, 520.0f / f0);
            m.blows[i] = alone ? at (kBlows, w.high) * std::min (1.0f, 5.0f * p.air) * (0.3f + 0.4f * w.hard) * (less * less) * (less * less) * less : 0.0f;

            // ---- The tear -----
            const float torn = isTorn() ? p.grit * (0.5f + 0.5f * w.hard) * (0.5f + 0.5f * ease ((t - v0) / 0.09f)) : 0.0f;
            const float sits = f0 / (at (kTearAt, w.high) * (p.kind == (int) CryKind::growl ? 0.5f : 1.0f));            // (a low note has less tone in every band, and would drown in the same tear)
            m.tears[i] = torn * at (kTear, w.high) * std::exp2 (kTearLess * std::log2 (std::min (1.2f, sits)));
            m.tearFrom[i] = 1.0f - std::exp (-kTwoPi * at (kTearFrom, w.high) * to);
            m.wildPitch[i] = torn * at (kWildPitch, w.high);
            m.wildLoud[i]  = torn * at (kWildLoud, w.high);
            m.head1[i] = w.head1;   m.head2[i] = w.head2;

            const float opens = ease ((t - 0.5f * v0) / w.opens);
            vowel[i] = word.starts >= 0 && opens < 1.0f ? opens - 1.0f : ease ((t - v0 - 0.08f) / 0.35f) * word.moves;
            wider[i] = -0.35f * (1.0f - opens) + at (kWiden, w.high) * w.hard * opens - 0.35f * gone;
            sway1[i] = w.shape1 + kSways * (0.6f * w.loud2 + 0.4f * w.slow2) + 0.006f * wave;
            sway2[i] = w.shape2 + 0.5f * kSways * (w.slow2 - 0.8f * w.loud2) + 0.004f * wave;
            const float angle = (0.5f + 0.5f * w.pan) * kPi * 0.5f;
            gl[i] = std::cos (angle) * 1.41421f * norm;
            gr[i] = std::sin (angle) * 1.41421f * norm;
        }

        ChantMouth::Finger none[ChantMouth::numLimbs];
        for (auto& f : none) f = { Four (ChantMouth::kOpenWide), Four (1.0f), Four (2.0f) };
        const Four sways[ChantMouth::kSways] = { Four::from (sway1), Four::from (sway2) };
        if ((blocks & 1) == 0 || seconds < 0.3f) mouth.stand (Four::from (vowel), 0.0f, none, 0.0f, Four::from (wider), sways, blocks == 0);
        Four y[kBlock];
        if      (mouth.every == 2) voice<2> (q, mouth, m, y);
        else if (mouth.every == 4) voice<4> (q, mouth, m, y);
        else                       voice<8> (q, mouth, m, y);

        // ---- What is alive in the color of a voice: of one alone band by band, of a crowd in three broad ones for everybody -----
        if (alone)
        {
            for (int j = 0; j < kBlock; ++j)
            {
                float x[kFour];
                y[j].to (x);
                for (int i = 0; i < p.people; ++i) x[i] = lives[(size_t) i].process (x[i]);
                y[j] = Four::from (x);
            }
        }
        else
        {
            shades[(size_t) r].go (dt, 1.0f, kBlock, 1.0f, r == 0);
            for (int j = 0; j < kBlock; ++j) y[j] = shades[(size_t) r].process (y[j]);
        }
        const Four l = Four::from (gl), rr = Four::from (gr);
        for (int j = 0; j < kBlock; ++j) { left[j] += (y[j] * l).sum(); right[j] += (y[j] * rr).sum(); }
    }

    template <int every>
    void voice (Row& q, ChantMouth& mouth, const Turn& m, Four* out) noexcept
    {
        constexpr int steps = kBlock / every;
        const auto of = [] (const float* x) { return Four::from (x); };
        const float* white0 = noise().data() + (dice.nextU32() >> 16);
        const Four part = 1.0f / (float) steps;
        Four phase = of (q.phase), jit = of (q.jit), lp1 = of (q.lp1), lp2 = of (q.lp2), low = of (q.low), air1 = of (q.air1), air2 = of (q.air2), air3 = of (q.air3), under1 = of (q.under1), under2 = of (q.under2), blown = of (q.blown);
        Four ring1 = of (q.ring1), tear1 = of (q.tear1), tear2 = of (q.tear2), tear3 = of (q.tear3), tear4 = of (q.tear4), wild1 = of (q.wild1), wild2 = of (q.wild2), wild3 = of (q.wild3), tears = of (q.tears);
        Four amp = of (q.amp), air = of (q.air), inc = blocks == 0 ? of (m.inc) : of (q.inc);
        const Four ampStep = (of (m.amp) - amp) * part, airStep = (of (m.air) - air) * part, incStep = (of (m.inc) - inc) * part, tearStep = (of (m.tears) - tears) * part;
        const Four open = of (m.open), over = 1.0f / open, tilt = of (m.tilt), round = 1.0f - (1.0f - tilt) * (1.0f - tilt), shelf = of (m.shelf), apart = of (m.apart), pulsed = of (m.pulsed), blows = of (m.blows), wildPitch = of (m.wildPitch), wildLoud = of (m.wildLoud);
        const float rate = sr / (float) every;
        const auto by = [rate] (float hz) { return 1.0f - std::exp (-kTwoPi * hz / rate); };
        const Four rings = of (m.rings);
        const float shelfBy = by (1000.0f), ringsBy = by (kRingsFrom), softly = by (2800.0f), from1 = by (kAirFrom), whirls = 3.0f / std::sqrt ((float) every), noisy = std::sqrt (rate / 24000.0f), tearTo = by (kTearTo), stays = kTearStays, tearLoud = noisy;
        const Four tearFrom = of (m.tearFrom);
        const Four blowsFrom = 1.0f - exp (inc * (-kTwoPi * 1.8f));
        const Four give = ChantMouth::kFoldsGive - 0.45f * apart, swallows = 0.32f * pulsed;
        const Four none[ChantMouth::numLimbs] = { 0.0f, 0.0f, 0.0f };
        const bool torn = isTorn(), heady = p.kind == (int) CryKind::shriek;
        const Four head1 = of (m.head1), head2 = of (m.head2);
        const auto turned = [] (Four x) { x = x - whole (x) - 0.5f; const Four s = x * (16.0f * abs (x) - 8.0f); return s * (0.775f + 0.225f * abs (s)); };        // the sine of x turns
        constexpr int glides = std::max (1, steps / ChantMouth::kGlides), atOnce = std::max (1, ChantMouth::kGlides / steps);
        for (int j = 0; j < steps; ++j, out += every)
        {
            if (j % glides == 0) for (int i = 0; i < atOnce; ++i) mouth.goOn();
            const Four white = of (white0 + j * kFour);
            inc = inc + incStep; amp = amp + ampStep; air = air + airStep;
            // The flow through the folds over one cycle is x^2 - x^3 while they are open; they snap shut, and that step is smoothed over two points on either side
            const Four at = phase * over, flow = whereUnder (at, 1.0f, 6.75f * at * at * (1.0f - at)), inv = 1.0f / greater (inc, 1.0e-4f);
            Four y = whereUnder (at, 1.0f, at * (2.0f - 3.0f * at)), after = phase - open;
            after = after + whereUnder (after, 0.0f, 1.0f);
            const auto snap = [] (Four x) { const Four a = greater (0.0f, 2.0f - x), b = greater (0.0f, 1.0f - x), a2 = a * a, b2 = b * b; return a2 * a2 - 4.0f * b2 * b2; };
            y = y + (snap ((1.0f - after) * inv) - snap (after * inv)) * (1.0f / 24.0f);
            if (heady) y = y + head1 * turned (phase + 0.25f) + head2 * turned (phase);
            const Four next = phase + inc * (1.0f + jit), wraps = whole (next);
            phase = next - wraps;
            jit = jit + wraps * 0.45f * (white * kShaky - jit);
            if (torn)
            {
                // (torn folds are uneven, but one swing is much like the one before it: what jumps from swing to swing is heard as a rasp)
                const Four white3 = of (white0 + 2048 + j * kFour);
                wild1 = wild1 + wraps * (kWildFollows * (white3 * wildPitch - wild1));
                wild3 = wild3 + wraps * (kWildEvens * (wild1 - wild3));                  // (and what one swing is too long the next ones are too short, or the note drifts off its key)
                jit   = jit + wraps * (wild1 - wild3);
                wild2 = wild2 + wraps * (kWildFollows * (of (white0 + 3072 + j * kFour) * wildLoud - wild2));
                y = y * (1.0f + wild2);
            }
            lp1 = lp1 + tilt * (y * (1.0f + 10.0f * jit) - lp1);
            lp2 = lp2 + round * (lp1 - lp2);
            low = low + shelfBy * (lp2 - low);
            Four tone = lp2 + shelf * (lp2 - low);
            ring1 = ring1 + ringsBy * (tone - ring1);
            tone = tone + rings * (tone - ring1);
            // Breath: a puff in every cycle of a voice, a stream when the folds stand apart
            air1 = air1 + softly * (white - air1);
            air2 = air2 + from1 * (air1 - air2);
            const Four high = air1 - air2;
            air3 = air3 + from1 * (high - air3);
            Four breath = (high - air3) * (whirls * air + 1.0e-18f);
            if (alone)
            {
                // (the air that goes with the voice of somebody who sings alone, from the third overtone up: without it a voice repeats itself like a machine)
                under1 = under1 + blowsFrom * (white - under1);
                const Four rest = white - under1;
                under2 = under2 + blowsFrom * (rest - under2);
                const Four now = rest - under2;
                breath = breath + (now + blown) * (blows * amp);
                blown = now;
            }
            Four sings = tone * amp;
            if (torn)
            {
                // (the tear: what a rough throat puts between the overtones, in the time of the folds, and as much duller towards the top as the voice itself: louder up there it is a rasp)
                tears = tears + tearStep;
                tear1 = tear1 + tearTo * (of (white0 + 1024 + j * kFour) - tear1);
                tear4 = tear4 + tearTo * (tear1 - tear4);
                tear2 = tear2 + tearFrom * (tear4 - tear2);
                const Four above = tear4 - tear2;
                tear3 = tear3 + tearFrom * (above - tear3);
                sings = sings + (above - tear3) * amp * tears * tearLoud * (stays + (1.0f - stays) * 2.4f * flow);
            }
            mouth.spread<every> (mouth.step (sings, breath, 1.0f + pulsed * (1.4f * flow - 0.65f), give - swallows * flow, none, nullptr), out);
        }
        phase.to (q.phase); jit.to (q.jit); lp1.to (q.lp1); lp2.to (q.lp2); low.to (q.low); air1.to (q.air1); air2.to (q.air2); air3.to (q.air3); under1.to (q.under1); under2.to (q.under2); blown.to (q.blown);
        ring1.to (q.ring1); tear1.to (q.tear1); tear2.to (q.tear2); tear3.to (q.tear3); tear4.to (q.tear4); wild1.to (q.wild1); wild2.to (q.wild2); wild3.to (q.wild3); of (m.tears).to (q.tears);
        amp.to (q.amp); air.to (q.air); inc.to (q.inc);
    }
    static Four exp (Four x) noexcept { float v[kFour]; x.to (v); for (float& a : v) a = std::exp (a); return Four::from (v); }

    static constexpr float kLevel = 0.08f, kVoice = 1.0f, kBreath = 0.9f;
    static constexpr float kFoldsOpen[2][3] = { { 0.68f, 0.63f, 0.56f }, { 0.71f, 0.67f, 0.60f } }, kFoldsHz[3] = { 2150.0f, 3050.0f, 4150.0f }, kFoldsTop[2][3] = { { 0.27f, 1.2f, 2.9f }, { 0.34f, 1.45f, 3.4f } };      // (as in the chants: see VoicesChoir.h)
    static constexpr float kShaky = 0.0015f;
    static constexpr float kAirFrom = 700.0f;
   #ifndef JOUSIMIES_SETTLING_CRIES
    static constexpr
   #else
    public: static inline
   #endif
    float kPressed[2] = { 0.05f, 0.01f }, kTops[2] = { 1.0f, 1.0f }, kShorter[2] = { 0.03f, 0.03f }, kFirstUp[2] = { 0.08f, 0.10f }, kSecondUp[2] = { 0.02f, 0.02f }, kWiden[2] = { 0.35f, 0.35f }, kBlows[2] = { 0.04f, 0.03f }, kRings[2] = { 0.7f, 0.3f }, kPast[2] = { 0.12f, 0.8f }, kTear[2] = { 6.0f, 5.0f }, kTearFrom[2] = { 300.0f, 400.0f }, kTearAt[2] = { 260.0f, 440.0f }, kWildPitch[2] = { 0.05f, 0.02f }, kWildLoud[2] = { 0.2f, 0.08f }, kHead[2] = { 12.0f, 14.0f };
   #ifndef JOUSIMIES_SETTLING_CRIES
    static constexpr
   #else
    static inline
   #endif
    float kJaw = 0.8f, kFollows = 0.3f, kPeople = 0.03f, kApart = 0.8f, kOff = 0.04f, kLate = 0.022f, kAitch = 0.028f, kAfter = 0.1f, kOthers = 1.0f, kLeansOn = 3.5f, kSwells = 1.2f, kAlive = 1.3f, kShakes = 35.0f, kWanders = 12.0f, kQuivers = 20.0f, kUneven = 1.0f, kBrightens = 0.10f, kTints = 0.25f, kSways = 0.06f, kLipsOff = 0.6f, kBreathy = 0.05f,
          kTearTo = 1200.0f, kTearStays = 0.7f, kTearLess = 1.0f, kWildFollows = 0.3f, kWildEvens = 0.25f, kRingsFrom = 2000.0f, kTornRings = 0.7f, kHeadFrom = 280.0f,
          kGaspsIn = 0.2f, kGaspVoice = 1.0f, kGaspFalls = 0.05f, kGaspRises = 0.13f, kGaspHolds = 0.2f, kGaspAir = 1.5f, kGaspBreathy = 1.5f, kGaspOpen = 0.25f;
   #ifdef JOUSIMIES_SETTLING_CRIES
    private:
   #endif

    CryParams p;
    float sr = 48000.0f, dt = 0.001f, seconds = 0.0f, upAt = -1.0f, norm = 1.0f;
    float ahead[2][kBlock] = {}, wasL = 0.0f, wasR = 0.0f;
    int   live = 0, waiting = 0, blocks = 0;
    bool  gainFresh = true, done = true, alone = true;
    std::array<Person, kMost> people;
    std::array<Row, kRows> rows;
    std::array<ChantMouth, kRows> mouths;
    std::array<ChantLife, kSoloists> lives;
    std::array<ChantShades, kRows> shades;
    Random dice, who;
};

} // namespace jousimies::dsp
