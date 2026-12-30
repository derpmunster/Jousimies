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
      - The tear. A throat that is torn is not a buzz that is shaken, nor a voice with
        noise beside it. In recorded screams every overtone has an unrest of its own,
        hardly any near the note and more the further up, and takes the power for it from
        itself; and every few swings a slower throat above the folds shuts on all of them.
        Noise in a place of its own is heard as hiss, a steady tone under the note as a
        machine that drones (docs/V15_CRIES_NOTES.md has the figures).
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
enum class CrySays { ah = 0, eh, oh, ay, oo, hah, heh, hoh, hey, yah, yeah, yoh, count };
inline constexpr const char* kCryKindNames[(int) CryKind::count] = { "Off", "Belt", "Scream", "Growl", "Shriek", "Gasp" };
inline constexpr const char* kCrySaysNames[(int) CrySays::count] = { "Ah", "Eh", "Oh", "Ay", "Oo", "Hah", "Heh", "Hoh", "Hey", "Yah", "Yeah", "Yoh" };

struct CryParams
{
    int   kind = 0, says = 0, people = 1;
    float force = 0.8f;            // how hard they do it
    float grit = 0.0f;             // how torn the voice is
    float woman = 0.0f;            // 0 men, 1 women, between them some of each
    float scoop = 0.15f;           // from how far under the note they come (1: five semitones)
    float fall = 0.15f;            // how far the note falls when it ends (1: an octave)
    float air = 0.2f;
    float bite = 0.0f;             // how fierce it is
    float steady = 0.0f;           // how still they hold the pitch: what it gives up, the loudness takes
    float diction = 0.0f;          // how clearly the start of the word is spoken
    float size = 0.0f;             // -1 a smaller head .. 1 a larger one
    float width = 0.6f;            // how far apart they stand
    float vibrato = 0.0f, vibratoHz = 5.5f, vibratoAfter = 0.4f;     // cents to either side, how fast, and after how long
    int   singer = 0;              // who it is: the same one sounds alike from note to note
};

class CryNote
{
public:
    static constexpr int kFour = Four::kSize, kRows = 6, kMost = kRows * kFour, kBlock = 2 * kControlBlock, kSoloists = 3, kTakes = 4, kSides = 40;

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
        still = 1.0f - mix (frays() ? kFraysSteady : kSteady[0], kSteady[1], clampf ((float) (p.people - 1) / 7.0f, 0.0f, 1.0f)) * p.steady;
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
        float kind = 2, high = 0, key = 60, loud = 1, pan = 0, bright = 0, even = 1, far = 0, head1 = 0, head2 = 0, strays = 1;
        ChantSwing swings;
        float shape1 = 0, shape2 = 0;
        // how they sing this one: when they come in, how long breath goes before the voice, how long the mouth stays with a Y, how long the folds take to swing wide, the jaw to drop, the pitch to be there, the voice to go
        float hard = 0.8f, fierce = 0, late = 0, breath0 = 0, waits = 0, rises = 0.05f, opens = 0.08f, lands = 0.08f, falls = 0.15f, holds = 1.0e9f;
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
        float amp[kFour] = {}, air[kFour] = {}, inc[kFour] = {}, ring1[kFour] = {}, top1[kFour] = {}, top2[kFour] = {}, hiss1[kFour] = {}, hiss2[kFour] = {};
        // the tear: what stands beside every overtone, where it goes next, and what the overtone is by itself
        float besideC[kSides][kFour] = {}, besideS[kSides][kFour] = {}, goesC[kSides][kFour] = {}, goesS[kSides][kFour] = {}, lineC[kSides][kFour] = {}, lineS[kSides][kFour] = {}, restC[kSides][kFour] = {}, restS[kSides][kFour] = {};
        float slowLeft[kFour] = {}, slowFor[kFour] = { 1, 1, 1, 1 }, slowDeep[kFour] = {};
        int   sides = 0, sideLeft = 0;
    };
    /** What folds and lungs do in one block. */
    struct Turn { float rings[kFour], inc[kFour], amp[kFour], air[kFour], apart[kFour], pulsed[kFour], open[kFour], tilt[kFour], shelf[kFour], blows[kFour], head1[kFour], head2[kFour], rough[kFour], clean[kFour], slow[kFour], topG[kFour], topA[kFour], topBy[kFour], topAir[kFour], restless[kFour], slowHz; };

    static float ease (float x) noexcept { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
    static float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }
    float some (float a, float b) noexcept { return a + (b - a) * dice.nextUnipolar(); }
    float bell() noexcept { return (dice.nextBipolar() + dice.nextBipolar() + dice.nextBipolar()) * 0.7f; }                // (nearly always between -1.5 and 1.5)
    float about (float x, float by) noexcept { return x * std::exp2 (by * bell()); }
    float theirs() noexcept { return (who.nextBipolar() + who.nextBipolar() + who.nextBipolar()) * 0.7f; }                   // the same for every note of a singer
    /** A man's figure or a woman's. */
    static float at (float his, float hers, float high) noexcept { return his + (hers - his) * high; }
    static float at (const float (&of)[2], float high) noexcept { return of[0] + (of[1] - of[0]) * high; }
    /** The same for who belts (the first two), who growls (the last two) and who does anything else. */
    float set (const float (&of)[6], float high) const noexcept { const int k = p.kind == (int) CryKind::belt ? 0 : p.kind == (int) CryKind::growl ? 4 : 2; return of[k] + (of[k + 1] - of[k]) * high; }
    /** The same for the uppermost of a fierce voice: who belts (the first two), who screams, who shrieks (the last two). */
    float frayed (const float (&of)[6], float high) const noexcept { const int k = p.kind == (int) CryKind::belt ? 0 : p.kind == (int) CryKind::shriek ? 4 : 2; return of[k] + (of[k + 1] - of[k]) * high; }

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
            case CrySays::yeah: return { false, 5, 0, 0.7f, 2 };
            case CrySays::yoh: return { false, 3, 8, 0.15f, 2 };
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
    bool screams() const noexcept  { return p.kind == (int) CryKind::scream || p.kind == (int) CryKind::growl || p.kind == (int) CryKind::shriek; }
    /** The uppermost of a fierce voice frays into the air that goes with it, and nothing drives it into distortion. (The growls were settled before that.) */
    bool frays() const noexcept    { return p.bite > 0.0f && p.kind != (int) CryKind::growl && kFrays > 0.0f; }
    bool isTorn() const noexcept   { return ! breathes() && (p.grit > 0.0f || p.force > 0.6f); }                                // (nobody is angry with a clean throat)

    /** How the folds swing that hard: how much of a cycle they are open, where the voice begins to round off (Hz), and how much more there is above a thousand Hertz. */
    struct Swing { float open, hz, top; };
    Swing swingsAt (const Person& q, float hard) const noexcept
    {
        const float x = clampf ((hard - 0.2f) * (2.0f / 0.6f), 0.0f, 2.0f);
        const int   k = std::min (1, (int) x);
        const auto  by = [k, t = x - (float) k] (const float (&of)[3]) { return mix (of[k], of[k + 1], t); };
        Swing w;
        w.open = std::max (0.40f, mix (by (kFoldsOpen[0]) - 0.011f * clampf (q.key - 53.0f, 0.0f, 14.0f) * (1.0f - q.high), by (kFoldsOpen[1]), q.swings.thin) - set (kPressed, q.high) * q.swings.weight);
        w.hz   = std::exp2 (mix (std::log2 (12500.0f), std::log2 (by (kFoldsHz)), q.swings.thin) - (screams() ? at (p.kind == (int) CryKind::growl ? kGrowlDull : kDulls, q.high) * kDullsBy[p.kind] * (0.3f + 0.7f * p.grit) * (1.0f - kBiteClears * p.bite) : 0.0f) + kBiteSnaps * p.bite);          // (torn folds do not snap shut)
        w.top  = mix (by (kFoldsTop[0]), by (kFoldsTop[1]), q.swings.thin) * std::exp2 (q.bright + kBiteTops * p.bite) * set (kTops, q.high);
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
            q.fierce = breathes() ? 0.0f : ease ((q.hard - 0.55f) * 2.5f);
            q.strays = alone && kind == CryKind::belt ? at (kStrays, q.high) : 1.0f;                     // (how far they stray from the note: she who sings alone hardly does)
            q.key  = key + q.strays * (many ? kApart * mix (0.4f, 1.0f, crowd) : kOff) * still * bell();
            q.kind = kindFor (q.key, q.high) + (many ? 0.7f : 0.35f) * theirs() - 0.8f * p.size;
            q.kind = q.high > 0.5f ? clampf (q.kind, 4.0f, 6.0f) : clampf (q.kind, 0.0f, 2.0f);
            q.swings = swingOf (q.kind, q.key, kind == CryKind::shriek ? ChantRegister::mixed : ChantRegister::chest);
            q.bright = ofVoice (q.kind, [] (const ChantVoice& x) { return x.bright; }) + 0.3f * theirs() + 0.15f * bell();
            q.late = many && n > 0 ? kLate * (1.0f - kBiteAtOnce * p.bite) * mix (0.4f, 1.0f, crowd) * std::abs (bell()) : 0.0f;
            q.pan  = many ? p.width * (2.0f * ((float) ((n * 7) % p.people) + 0.5f) / (float) p.people - 1.0f) : 0.0f;
            q.loud = many ? about (1.0f, 0.35f) : 1.0f;
            if (alone && n > 0) q.loud *= std::max (0.3f, 1.0f - kBehind * p.steady);                      // (the further the other takes stand behind the first, the less they rub against it: where two are equally loud the pitch jumps)

            // ---- how they sing this one -----
            q.breath0 = breathes() ? about (kGaspsIn, 0.4f) * (word.h ? 1.3f : 1.0f) : word.h ? about (kAitch, 0.4f) : 0.004f;
            q.holds  = breathes() ? about (kGaspHolds, 0.4f) : 1.0e9f;
            q.rises  = about (breathes() ? kGaspRises : 0.072f - 0.040f * q.hard, 0.4f);
            q.opens  = about (word.h ? 0.07f : 0.11f, 0.4f) * (1.0f - 0.5f * q.fierce);
            const float slides = about (1.0f, 0.5f);                                                       // (one draw to a statement: of two in one the compiler chooses which comes first, and Windows sang other takes than the rest)
            q.from   = 5.0f * p.scoop * slides + 0.25f + 0.35f * dice.nextUnipolar();
            q.lands  = about (0.055f + 0.018f * std::min (5.0f, q.from), 0.4f);
            q.past   = q.strays * q.strays * (kPast[0] + kPast[1] * p.scoop) * (1.0f + 0.7f * bell());   q.pastFor = about (0.07f + 0.10f * std::min (1.0f, 2.0f * p.scoop), 0.4f);
            q.leansOn = about (kLeansOn, 0.6f) + kBiteHits * p.bite;   q.leansFor = about (0.14f, 0.5f);
            q.swells = kSwells * (1.0f + 0.7f * bell());   q.swellsBy = about (0.75f, 0.5f);   q.gives = about (1.2f, 0.8f);
            q.falls  = about (breathes() ? kGaspFalls : 0.12f, breathes() ? 0.2f : 0.4f) * (1.0f + 1.2f * p.fall);
            q.down   = 12.0f * p.fall * about (1.0f, 0.4f) + 0.5f;
            q.shakes = std::max (p.vibrato, kShakes) * (1.0f - (frays() ? kFraysShakes : kSteadyShakes) * p.steady) * about (std::exp2 (0.25f * theirs()), 0.25f);          // (nobody holds a note at full force quite straight)
            q.shakeHz = p.vibratoHz * std::exp2 (0.07f * theirs() + 0.04f * bell());
            q.shakeAfter = about (p.vibratoAfter, 0.35f);   q.shakeBuilds = about (0.55f, 0.4f);   q.shakeAt = many ? dice.nextUnipolar() : 0.0f;   q.shakeLeans = 0.15f * bell();
            if (p.diction > 0.0f && ! breathes())
            {
                // ---- Whoever speaks clearly takes the time for it: the tongue stays up for a Y until the voice is there, an H is a push of breath, and a vowel breaks out of folds that were shut -----
                const float well = p.diction, longer = std::exp2 (0.25f * bell()), quicker = std::exp2 (0.2f * bell());
                if (word.h) q.breath0 = mix (q.breath0, kAitchClear * longer, well);
                if (word.starts >= 0 && ! word.h) { q.waits = kStaysClear * well * longer;   q.opens = mix (q.opens, kOpensClear * quicker, well); }
                q.rises = mix (q.rises, kRisesClear * quicker, well);
                q.leansOn += kLeansClear * well;
            }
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
                w.fronts[k] = v[k] == 0 || w.opens[k] > 0.0f ? std::min (1.0f, set (kFronts, q.high) + p.bite * (p.people > kTakes ? kBiteFronts[0] * (float) (((r * kFour + i) * 5 + 2) % 8) / 7.0f : kBiteFronts[1])) * force * force : 0.0f;                 // (the tongue comes forward and the corners of the mouth go apart: teeth are shown)
                const float now = hz + (a - hz) * w.opens[k];
                float aim = now * (1.0f + set (kFirstUp, q.high) * force);
                for (int h = 1; h <= 3; ++h) { const float near = 1.03f * f0 * (float) h; if (near > 0.8f * aim && near < 1.3f * aim) { aim += kFollows * (near - aim); break; } }
                if (1.02f * f0 > aim) aim = std::min (1.02f * f0, 1.5f * a);
                w.off[k][0] += clampf (aim / now - 1.0f, -0.5f, 0.6f);
                w.off[k][1] += (set (kSecondUp, q.high) + (screams() ? at (kSecondTorn, q.high) * std::min (1.0f, 1.6f * p.grit) : 0.0f)) * force;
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
                    if (h == 1) first[i] = power; else if (h <= 3 || f < 1500.0f) next[i] = std::max (next[i], power);
                    e[i] += power * f * f / (f * f + 202500.0f) * (f > 1500.0f ? 1.6f : 1.0f);
                }
            }
            // (nobody's lowest overtone is ever so weak that the note has no chest; and a shriek goes over into the head voice on its way up: there the first overtone carries it, whatever the mouth does.
            // Nor is it so strong, in a chest that belts, that the voice hoots)
            const float up = kind == CryKind::shriek ? ease (std::log2 (f0 / kHeadFrom) * 2.0f) : 0.0f;
            for (int i = 0; i < kFour; ++i)
            {
                auto& q = people[(size_t) (r * kFour + i)];
                const float least = mix (kind == CryKind::growl ? at (kGrowlChest, q.high) - 10.0f : at (screams() ? kChestTorn : kChest, q.high), at (kHead, q.high), up);
                const float ratio = next[i] / std::max (1.0e-9f, first[i]), most = kind == CryKind::belt ? at (kMostChest, q.high) : kind == CryKind::growl ? at (kGrowlChest, q.high) : 60.0f;
                const float more = std::min (std::max (1.0f, std::sqrt (ratio * std::exp2 (least * (1.0f / 3.0103f)))), std::max (0.05f, std::sqrt (ratio * std::exp2 (most * (1.0f / 3.0103f))))) - 1.0f;
                const float a = kTwoPi * w[i].open, c = std::cos (a), s = std::sin (a), by2 = 1.0f / (a * a), by3 = by2 / a;
                q.head1 =  more * 2.0f * w[i].open * (2.0f * (c + a * s - 1.0f) * by2 - 3.0f * (s / a + 2.0f * c * by2 - 2.0f * s * by3));
                q.head2 = -more * 2.0f * w[i].open * (2.0f * (a * c - s) * by2 - 3.0f * (c / a - 2.0f * s * by2 - 2.0f * c * by3 + 2.0f * by3));
                e[i] += first[i] * ((1.0f + more) * (1.0f + more) - 1.0f) * f0 * f0 / (f0 * f0 + 202500.0f);
            }
            for (int i = 0; i < kFour; ++i) people[(size_t) (r * kFour + i)].even = 1.0f / std::sqrt (std::max (1.0e-5f, e[i]));

            // (and of a torn voice every overtone by itself, as the folds make it: cosine and sine)
            auto& own = rows[(size_t) r];
            own.sides = isTorn() ? std::clamp ((int) (kSidesTo * (p.people > 8 ? 0.7f : 1.0f) / f0), 4, kSides) : 0;          // (in a crowd nobody hears the uppermost ones of anybody)
            for (int h = 0; h < own.sides; ++h)
                for (int i = 0; i < kFour; ++i)
                {
                    const float a = kTwoPi * (float) (h + 1) * w[i].open, c = std::cos (a), s = std::sin (a), by = 1.0f / a, by2 = by * by, by3 = by2 * by;
                    own.lineC[h][i] =  2.0f * w[i].open * (2.0f * (c + a * s - 1.0f) * by2 - 3.0f * (s * by + 2.0f * c * by2 - 2.0f * s * by3));
                    own.lineS[h][i] = -2.0f * w[i].open * (2.0f * (a * c - s) * by2 - 3.0f * (c * by - 2.0f * s * by2 - 2.0f * c * by3 + 2.0f * by3));
                }
            if (kind == CryKind::growl) for (int i = 0; i < kFour; ++i) { own.lineC[0][i] += people[(size_t) (r * kFour + i)].head1; own.lineS[0][i] += people[(size_t) (r * kFour + i)].head2; }
        }
    }

    void row (int r, float bend, float* left, float* right) noexcept
    {
        auto& q = rows[(size_t) r];
        auto& mouth = mouths[(size_t) r];
        const Word word = wordOf (p.says);
        Turn m {};
        float vowel[kFour], wider[kFour], sway1[kFour], sway2[kFour], gl[kFour], gr[kFour];
        const float steps = sr / (float) mouth.every, to = 1.0f / steps;
        const auto nears = [this] (float seconds_) { return 1.0f - std::exp (-dt / seconds_); };
        const float slowBy = nears (0.12f), loudBy = nears (0.10f), tintBy = nears (0.08f), quickBy = nears (0.010f);
        const float few = p.people > kTakes ? kFewOf : 1.0f;                                       // (in a crowd the voices rub against each other: that is unrest enough)
        const float stays = frays() ? -1.0f : std::max (0.0f, 1.0f - kBiteStills * p.bite);
        float together = 0.0f;
        for (int i = 0; i < kFour; ++i)
        {
            auto& w = people[(size_t) (r * kFour + i)];
            const float t = seconds - w.late, v0 = w.breath0, said = v0 + w.rises + 0.03f + (w.waits > 0.0f ? w.waits + 0.7f * w.opens : 0.0f);          // (however short the key, the word is said)
            const float asked = std::min (v0 + w.holds, upAt >= 0.0f ? std::max (said, upAt - w.late) : 1.0e9f);
            const float gone = clampf ((t - asked) / w.falls, 0.0f, 1.0f);
            if (gone >= 1.0f || ! w.sings) w.out = w.out || t > asked + w.falls + (breathes() ? kGaspAfter : 0.2f) || ! w.sings;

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
            if (r == 0 && i == 0 && p.people <= kTakes) together = std::min (3.0f, kTogether * p.vibrato) * p.steady * wave;          // (the vibrato goes over into the loudness, and the takes of one voice swell and give way as one)

            // ---- The one who stands alone has a life of their own (see ChantLife) -----
            const bool lives1 = alone && r == 0 && w.sings;
            const float alive = lives1 ? kAlive * (frays() ? kFraysAlive : 1.0f) * (0.4f + 0.6f * ease ((t - v0) / 0.35f)) : 0.0f;
            if (lives1)
            {
                auto& life = lives[(size_t) i];
                life.go (dt, alive, cents * (1.0f / 50.0f), kBlock);
                life.standsOn (w.high > 0.5f ? midiNoteToHz (w.key + bend) : 0.0f, alive, kBlock);
            }

            // ---- How high -----
            const float there = ease ((t - 0.6f * v0) / w.lands), over = (t - 0.6f * v0 - 0.7f * w.lands) / w.pastFor;
            const float st = w.key + bend - w.from * (1.0f - there) + (over > 0.0f ? w.past * over * std::exp (1.0f - over) : 0.0f) - w.down * gone * (0.4f + 0.6f * gone)
                           + 0.01f * (cents + (lives1 ? w.strays * still * lives[(size_t) i].centsNow() : 0.0f) + w.strays * still * kWanders * w.slow2 + (kQuivers + kTenses * w.fierce) * still * w.quick2);
            m.inc[i] = std::min (0.45f, midiNoteToHz (st) * to);

            // ---- How loud: the blow, what grows behind it, and how it goes -----
            const float dies = 1.0f - gone, swung = ease ((t - v0) / w.rises) * (breathes() ? dies * dies * std::sqrt (dies) : 1.0f - ease (gone * gone)), top = v0 + w.swellsBy;          // (the pitch falls first, the voice goes after it)
            const float opens = ease ((t - 0.5f * v0 - w.waits) / w.opens);
            const float dB = w.leansOn * std::exp (-std::max (0.0f, t - v0 - w.rises - w.waits) / w.leansFor) - (w.waits > 0.0f ? kUnderClear * p.diction * (1.0f - opens) : 0.0f) + w.swells * (ease ((t - v0) / w.swellsBy) - 1.0f) - w.gives * std::max (0.0f, t - top) + kUneven * w.loud2 + kPulses * wave + together;
            const float on = w.sings ? w.loud * w.even * std::exp2 (dB * (1.0f / 6.0206f)) * std::exp2 (1.6f * (w.hard - 1.0f)) : 0.0f;
            const float before = breathes() ? kGaspAir * ease (t / (0.7f * v0)) * (1.0f - ease ((t - v0 + 0.02f) / 0.05f)) : clampf (t / 0.012f, 0.0f, 1.0f) * (1.0f - clampf ((t - v0) / 0.04f, 0.0f, 1.0f)) * (word.h ? 1.0f + kAitchLouder[p.kind == (int) CryKind::belt ? 0 : 1] * p.diction : 0.08f);
            const float goes   = (t - asked - (breathes() ? 0.15f : 0.7f) * w.falls) / (breathes() ? 0.85f * w.falls + kGaspAfter - 0.02f : 0.14f), left_ = clampf (1.0f - goes, 0.0f, 1.0f);
            const float after  = asked < 1.0e8f ? (breathes() ? kGaspAir : 1.0f) * ease ((t - asked - (breathes() ? 0.0f : 0.3f * w.falls)) / ((breathes() ? 0.25f : 0.6f) * w.falls)) * (goes > 0.0f ? left_ * left_ * (breathes() ? left_ * (1.0f + kGaspTrembles * (w.quick2 * 6.0f + w.loud2)) : 1.0f) : 1.0f) : 0.0f;
            const float full = std::min (1.0f, 1.1f * swung), least = 0.08f + kAtOnce * w.fierce, touch = least + (1.0f - least) * full * std::sqrt (full);          // (an angry voice is as bright in its first moment as later)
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
            m.rings[i] = set (kRings, w.high) * w.hard * touch * std::exp2 (1.5f * tells) * (1.0f - kTornRings * (1.0f - p.bite) * std::min (1.0f, 1.5f * p.grit)) * (1.0f + kBiteRings * p.bite);
            const float f0 = midiNoteToHz (w.key + bend), less = std::min (1.0f, 520.0f / f0);
            m.blows[i] = alone ? at (kBlows, w.high) * std::min (1.0f, 5.0f * p.air) * (0.3f + 0.4f * w.hard) * (less * less) * (less * less) * less : p.kind == (int) CryKind::growl ? at (kGrowlBlows, w.high) : 0.0f;

            // ---- The tear: worst where the voice breaks in, and never the same for long -----
            const float since = std::max (0.0f, t - v0), moves = 1.0f + kTearsMoves * (w.slow2 + 0.5f * w.loud2) + 0.3f * gone;
            const float torn = isTorn() ? clampf (moves * (p.grit * (0.55f + 0.45f * w.hard) * (1.0f + kTearsIn * std::exp (-since / 0.12f)) + at (kAnger, w.high) * w.fierce * (kAngerStays * (stays >= 0.0f ? stays : few * at (kFraysStays, w.high)) + std::exp (-since / kAngerFor))), 0.0f, 1.0f) : 0.0f;
            const bool growls = p.kind == (int) CryKind::growl;
            m.rough[i] = torn * torn * std::exp2 (at (growls ? kGrowlBeside : kBeside, w.high) * (1.0f / 3.0103f));
            const float knee = f0 * f0 / (kCleanMost * kCleanMost), upTo = f0 / std::sqrt (std::sqrt (1.0f + knee * knee)) / at (growls ? kGrowlCleanTo : kCleanTo, w.high) * std::pow (torn, kCleanBy);          // (below so many Hertz the overtones stay clean; of a high note so many overtones)
            m.clean[i] = upTo * upTo * upTo;
            m.slow[i]  = torn * at (growls ? kGrowlSlow : kSlow, w.high) * std::min (1.0f, 400.0f / f0) * (frays() ? kFraysSlow : 1.0f);
            m.head1[i] = w.head1;   m.head2[i] = w.head2;
            if (frays())
            {
                const float turn = std::tan (kPi * std::min (0.45f, frayed (kTopHz, w.high) * to));
                m.topG[i]   = turn;
                m.topA[i]   = 1.0f / (1.0f + turn * (turn + kTopRound));
                m.topBy[i]  = 1.0f - std::exp (-kTwoPi * std::min (0.45f * steps, kTopRush * frayed (kTopHz, w.high)) * to);
                m.topAir[i] = frayed (kTopAir, w.high) * p.bite * w.hard * touch;
                m.restless[i] = few * frayed (kRestless, w.high) * f0;
            }

            vowel[i] = word.starts >= 0 && opens < 1.0f ? opens - 1.0f : ease ((t - v0 - 0.08f) / 0.35f) * word.moves;
            wider[i] = -0.35f * (1.0f - w.fierce) * (1.0f - opens) + set (kWiden, w.high) * w.hard * opens - (breathes() ? kGaspShuts * ease ((t - asked) / (w.falls + kGaspAfter)) : 0.35f * gone);          // (a breath that dies away goes through a mouth that slowly comes to rest)
            sway1[i] = w.shape1 + kSways * (0.6f * w.loud2 + 0.4f * w.slow2) + 0.006f * wave;
            sway2[i] = w.shape2 + 0.5f * kSways * (w.slow2 - 0.8f * w.loud2) + 0.004f * wave;
            const float angle = (0.5f + 0.5f * w.pan) * kPi * 0.5f;
            gl[i] = std::cos (angle) * 1.41421f * norm;
            gr[i] = std::sin (angle) * 1.41421f * norm;
        }

        ChantMouth::Finger none[ChantMouth::numLimbs];
        for (auto& f : none) f = { Four (ChantMouth::kOpenWide), Four (1.0f), Four (2.0f) };
        m.slowHz = kSlowHz / sr;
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
        // ---- A fierce voice is more than a microphone takes: every one of them by themselves goes over the top of it -----
        if (p.bite > 0.0f && ! frays())
        {
            const Four much = kBiteDrive * p.bite;
            for (int j = 0; j < kBlock; ++j) { const Four hot = y[j] * much; y[j] = y[j] / root (1.0f + hot * hot); }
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
        Four top1 = of (q.top1), top2 = of (q.top2), hiss1 = of (q.hiss1), hiss2 = of (q.hiss2);
        const Four topA1 = of (m.topA), topA2 = topA1 * of (m.topG), topA3 = topA2 * of (m.topG), topBy = of (m.topBy), topAir = of (m.topAir);
        const bool frayed = frays();
        Four ring1 = of (q.ring1), slowLeft = of (q.slowLeft), slowFor = of (q.slowFor), slowDeep = of (q.slowDeep), shut = 0.0f;
        Four amp = of (q.amp), air = of (q.air), inc = blocks == 0 ? of (m.inc) : of (q.inc);
        const Four ampStep = (of (m.amp) - amp) * part, airStep = (of (m.air) - air) * part, incStep = (of (m.inc) - inc) * part;
        const Four open = of (m.open), over = 1.0f / open, tilt = of (m.tilt), round = 1.0f - (1.0f - tilt) * (1.0f - tilt), shelf = of (m.shelf), apart = of (m.apart), pulsed = of (m.pulsed), blows = of (m.blows);
        const float rate = sr / (float) every;
        const auto by = [rate] (float hz) { return 1.0f - std::exp (-kTwoPi * hz / rate); };
        const Four rings = of (m.rings);
        const float shelfBy = by (1000.0f), ringsBy = by (kRingsFrom), softly = by (2800.0f), from1 = by (kAirFrom), whirls = 3.0f / std::sqrt ((float) every);
        const Four blowsFrom = 1.0f - exp (inc * (-kTwoPi * 1.8f));
        const Four give = ChantMouth::kFoldsGive - 0.45f * apart, swallows = 0.32f * pulsed;
        const Four none[ChantMouth::numLimbs] = { 0.0f, 0.0f, 0.0f };
        const bool torn = isTorn(), blown_ = alone || p.kind == (int) CryKind::growl;
        const Four head1 = of (m.head1), head2 = of (m.head2);
        const auto turned = [] (Four x) { x = x - whole (x) - 0.5f; const Four s = x * (16.0f * abs (x) - 8.0f); return s * (0.775f + 0.225f * abs (s)); };        // the sine of x turns
        // (what stands beside every overtone goes from one place to the next once in a swing)
        const int sides = torn ? q.sides : 0, swing = std::max (4, (int) (1.0f / std::max (1.0e-4f, 0.25f * of (m.inc).sum()) + 0.5f));
        const Four slow = of (m.slow), slowOf = m.slowHz * (float) every / greater (of (m.inc), 1.0e-5f);
        Four besideC[kSides], besideS[kSides], stepC[kSides], stepS[kSides];
        for (int k = 0; k < sides; ++k) { besideC[k] = of (q.besideC[k]); besideS[k] = of (q.besideS[k]); stepC[k] = of (q.goesC[k]); stepS[k] = of (q.goesS[k]); }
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
            y = y + head1 * turned (phase + 0.25f) + head2 * turned (phase);
            const Four here = phase, next = phase + inc * (1.0f + jit), wraps = whole (next);
            phase = next - wraps;
            jit = jit + wraps * 0.45f * (white * kShaky - jit);
            if (torn)
            {
                // Beside every overtone stands what the tear makes of it: unrest of its own that goes with the note wherever it goes
                if (--q.sideLeft <= 0) { q.sideLeft = swing; tears (q, m, swing, rate, besideC, besideS, stepC, stepS); }
                const Four c1 = turned (here + 0.25f), s1 = turned (here);
                Four c = c1, s = s1, beside = 0.0f;
                for (int k = 0; k < sides; ++k)
                {
                    besideC[k] = besideC[k] + stepC[k];
                    besideS[k] = besideS[k] + stepS[k];
                    beside = beside + besideC[k] * c + besideS[k] * s;
                    const Four further = c * c1 - s * s1;
                    s = s * c1 + c * s1;
                    c = further;
                }
                y = y + beside;
                // The slow throat above them: every few swings it shuts on the voice, now after four of them, now after six
                const Four white3 = of (white0 + 2048 + j * kFour), white4 = of (white0 + 3072 + j * kFour);
                slowLeft = slowLeft - wraps;
                const Four again = whereUnder (slowLeft, 0.5f, wraps), lasts = greater (2.0f, whole (0.5f + greater (0.05f, 1.0f / slowOf) * (1.0f + kSlowWanders * white3)));
                slowFor  = slowFor + again * (lasts - slowFor);
                slowLeft = slowLeft + again * (lasts - slowLeft);
                slowDeep = slowDeep + again * (slow * (0.5f + 0.7f * abs (white4)) - slowDeep);
                const Four along = lesser (1.0f, greater (0.0f, (slowLeft - phase) / slowFor));
                shut = 4.0f * slowDeep * along * (1.0f - along);
                y = y * (1.0f - shut);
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
            if (blown_)
            {
                // (the air that goes with the voice of somebody who sings alone, from the third overtone up: without it a voice repeats itself like a machine)
                under1 = under1 + blowsFrom * (white - under1);
                const Four rest = white - under1;
                under2 = under2 + blowsFrom * (rest - under2);
                const Four now = rest - under2;
                breath = breath + (now + blown) * (blows * amp);
                blown = now;
            }
            if (frayed)
            {
                // In the uppermost of a voice no swing is like the last: there the folds are heard less than the air that rushes through them
                const Four above = tone - top2, top = topA1 * top1 + topA2 * above;
                tone = top2 + topA2 * top1 + topA3 * above;
                top1 = 2.0f * top - top1;
                top2 = 2.0f * tone - top2;
                hiss1 = hiss1 + topBy * (white - hiss1);
                const Four rushes = white - hiss1;
                hiss2 = hiss2 + topBy * (rushes - hiss2);
                breath = breath + (rushes - hiss2) * (topAir * amp);
            }
            const Four sings = tone * amp;
            mouth.spread<every> (mouth.step (sings, breath, 1.0f + pulsed * (1.4f * flow - 0.65f), give - swallows * flow, none, nullptr), out);
        }
        phase.to (q.phase); jit.to (q.jit); lp1.to (q.lp1); lp2.to (q.lp2); low.to (q.low); air1.to (q.air1); air2.to (q.air2); air3.to (q.air3); under1.to (q.under1); under2.to (q.under2); blown.to (q.blown);
        top1.to (q.top1); top2.to (q.top2); hiss1.to (q.hiss1); hiss2.to (q.hiss2);
        ring1.to (q.ring1); slowLeft.to (q.slowLeft); slowFor.to (q.slowFor); slowDeep.to (q.slowDeep);
        for (int k = 0; k < sides; ++k) { besideC[k].to (q.besideC[k]); besideS[k].to (q.besideS[k]); stepC[k].to (q.goesC[k]); stepS[k].to (q.goesS[k]); }
        amp.to (q.amp); air.to (q.air); inc.to (q.inc);
    }
    /** Where what stands beside every overtone goes in the next swing. Near the note little stands there; above a certain height there is more of it than of the overtone, which gives up as much as that takes. */
    void tears (Row& q, const Turn& m, int swing, float rate, const Four* nowC, const Four* nowS, Four* stepC, Four* stepS) noexcept
    {
        const float* w = noise().data() + (dice.nextU32() >> 16);
        const Four rough = Four::from (m.rough), clean = Four::from (m.clean), part = 1.0f / (float) swing;
        const float keeps = std::sqrt (1.0f - kNeighbours * kNeighbours);
        Four c = 0.0f, s = 0.0f;
        // (what a voice does by itself is slower than a swing: an overtone comes and goes over some of them)
        const bool  rests = frays();
        const float stay = rests ? std::exp (-kTwoPi * kRestlessHz * (float) swing / rate) : 0.0f, news = std::sqrt (1.0f - stay * stay);
        const Four  restless = Four::from (m.restless);
        for (int k = 0; k < q.sides; ++k, w += 2 * kFour)
        {
            const float h = (float) (k + 1);
            const Four much = rough + clean * (h * h * h), line = 1.0f / root (1.0f + much), beside = line * root (much) * 1.2247f, lineC = Four::from (q.lineC[k]), lineS = Four::from (q.lineS[k]);
            c = kNeighbours * c + keeps * Four::from (w);
            s = kNeighbours * s + keeps * Four::from (w + kFour);
            Four louder = line - 1.0f + beside * c, higher = beside * s;
            if (rests)
            {
                const Four x = restless * h, deep = line * lesser (1.0f, x) * kRestlessMost, rc = stay * Four::from (q.restC[k]) + news * Four::from (w + 2 * kFour * kSides), rs = stay * Four::from (q.restS[k]) + news * Four::from (w + 2 * kFour * kSides + kFour);
                rc.to (q.restC[k]);   rs.to (q.restS[k]);
                louder = louder + deep * rc;   higher = higher + deep * rs;
            }
            stepC[k] = (lineC * louder + lineS * higher - nowC[k]) * part;
            stepS[k] = (lineS * louder - lineC * higher - nowS[k]) * part;
        }
    }
    static Four exp (Four x) noexcept { float v[kFour]; x.to (v); for (float& a : v) a = std::exp (a); return Four::from (v); }

    static constexpr float kLevel = 0.08f, kVoice = 1.0f, kBreath = 0.9f;
    static constexpr float kFoldsOpen[2][3] = { { 0.68f, 0.63f, 0.56f }, { 0.71f, 0.67f, 0.60f } }, kFoldsHz[3] = { 2150.0f, 3050.0f, 4150.0f }, kFoldsTop[2][3] = { { 0.27f, 1.2f, 2.9f }, { 0.34f, 1.45f, 3.4f } };      // (as in the chants: see VoicesChoir.h)
    static constexpr float kShaky = 0.0015f, kDullsBy[(int) CryKind::count] = { 0.0f, 0.0f, 0.9f, 1.0f, 0.35f, 0.0f };
    static constexpr float kAirFrom = 700.0f;
   #ifndef JOUSIMIES_SETTLING_CRIES
    static constexpr
   #else
    public: static inline
   #endif
    float kPressed[6] = { 0.08f, 0.06f, 0.05f, 0.01f, -0.1f, -0.1f }, kTops[6] = { 0.8f, 0.7f, 1.0f, 1.0f, 0.8f, 1.9f }, kShorter[2] = { 0.03f, 0.03f }, kFirstUp[6] = { 0.0f, 0.1f, 0.08f, 0.15f, -0.45f, -0.28f }, kSecondUp[6] = { -0.03f, -0.03f, 0.02f, 0.02f, -0.25f, -0.1f }, kWiden[6] = { 0.0f, 0.35f, 0.35f, 0.35f, 0.6f, 0.9f }, kBlows[2] = { 0.04f, 0.03f }, kRings[6] = { 1.2f, 1.4f, 0.7f, 0.6f, 0.0f, 0.0f }, kPast[2] = { 0.12f, 0.8f }, kBeside[2] = { -7.5f, -7.5f }, kCleanTo[2] = { 1000.0f, 1150.0f }, kSlow[2] = { 0.5f, 0.45f }, kSecondTorn[2] = { 0.14f, 0.04f }, kDulls[2] = { 6.2f, 5.0f }, kFronts[6] = { 0.1f, 0.45f, 0.25f, 0.25f, 0.0f, 0.0f }, kMostChest[2] = { -12.0f, -20.0f }, kChest[2] = { -8.0f, -22.0f }, kChestTorn[2] = { -14.0f, -14.0f }, kAnger[2] = { 0.45f, 0.4f }, kHead[2] = { 4.0f, 10.0f }, kGrowlDull[2] = { 4.0f, 4.4f }, kGrowlBeside[2] = { 0.0f, 0.0f }, kGrowlCleanTo[2] = { 350.0f, 400.0f }, kGrowlSlow[2] = { 0.35f, 0.35f }, kGrowlChest[2] = { -12.0f, -28.0f }, kGrowlBlows[2] = { 0.1f, 0.1f }, kStrays[2] = { 1.0f, 0.5f }, kBiteFronts[2] = { 0.6f, 0.1f }, kSteady[2] = { 0.3f, 0.7f }, kTopHz[6] = { 4700.0f, 4800.0f, 5000.0f, 5000.0f, 5500.0f, 5500.0f }, kTopAir[6] = { 0.25f, 0.18f, 0.6f, 0.6f, 1.2f, 1.2f }, kFraysStays[2] = { 0.6f, 0.4f }, kAitchLouder[2] = { 0.0f, 1.5f }, kRestless[6] = { 0.001f, 0.0007f, 0.001f, 0.001f, 0.001f, 0.001f };
   #ifndef JOUSIMIES_SETTLING_CRIES
    static constexpr
   #else
    static inline
   #endif
    float kJaw = 0.8f, kFollows = 0.3f, kPeople = 0.03f, kApart = 0.3f, kOff = 0.04f, kLate = 0.022f, kAitch = 0.028f, kAfter = 0.1f, kOthers = 1.0f, kLeansOn = 3.5f, kSwells = 1.2f, kAlive = 1.3f, kShakes = 10.0f, kPulses = 0.8f, kWanders = 12.0f, kQuivers = 20.0f, kUneven = 1.0f, kBrightens = 0.10f, kTints = 0.25f, kSways = 0.06f, kLipsOff = 0.6f, kBreathy = 0.05f,
          kSidesTo = 5500.0f, kCleanBy = 0.8f, kCleanMost = 400.0f, kNeighbours = 0.3f, kTearsIn = 0.5f, kAngerFor = 0.07f, kAngerStays = 0.2f, kAtOnce = 0.6f, kTenses = 80.0f, kTearsMoves = 0.3f, kSlowHz = 80.0f, kSlowWanders = 0.15f, kRingsFrom = 2000.0f, kTornRings = 0.7f, kHeadFrom = 280.0f,
          kBiteClears = 0.8f, kBiteSnaps = 0.5f, kBiteTops = 0.5f, kBiteRings = 1.5f, kBiteHits = 2.0f, kBiteAtOnce = 0.5f, kBiteDrive = 0.12f, kBiteStills = 4.0f, kSteadyShakes = 0.6f, kTogether = 0.1f, kBehind = 1.2f, kFrays = 1.0f, kTopRound = 1.1f, kTopRush = 0.8f, kFraysSlow = 0.0f, kRestlessHz = 10.0f, kRestlessMost = 0.15f, kFraysAlive = 0.7f, kFewOf = 0.0f, kFraysSteady = 0.8f, kFraysShakes = 0.9f, kAitchClear = 0.055f, kStaysClear = 0.05f, kOpensClear = 0.08f, kRisesClear = 0.02f, kLeansClear = 3.0f, kUnderClear = 3.0f,
          kGaspsIn = 0.2f, kGaspVoice = 1.0f, kGaspFalls = 0.7f, kGaspAfter = 1.15f, kGaspTrembles = 0.2f, kGaspShuts = 0.8f, kGaspRises = 0.13f, kGaspHolds = 0.12f, kGaspAir = 1.1f, kGaspBreathy = 2.3f, kGaspOpen = 0.25f;
   #ifdef JOUSIMIES_SETTLING_CRIES
    private:
   #endif

    CryParams p;
    float sr = 48000.0f, dt = 0.001f, seconds = 0.0f, upAt = -1.0f, norm = 1.0f, still = 1.0f;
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
