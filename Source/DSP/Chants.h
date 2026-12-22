/*
  ==============================================================================
    Jousimies - Chants.h

    SHORT LATIN CHANTS for the choir of VoicesChoir.h: Resu, Domi, Incar, Lumi and
    44 more, one or two syllables each, over at once.

    A letter of "Starts with" is one consonant in front of a vowel. A chant is a row
    of sounds, and most of its consonants stand between two vowels or at the end. So
    there are three things here:

      Sound, SoundShape: what the tongue, the lips, the nose and the folds do for each
          consonant, and how long it takes them at the start of a chant, between two
          sounds and at the end of it.
      kChants: the chants and the sounds they are made of, as they are sung in church:
          pure vowels, a rolled R, C before E and I as "ch", GN as "ny", X as "ks", QU
          as "kw", no H.
      ChantPlan: a chant with a time for everything the mouth does in it. It is made
          when the note starts. Every singer then goes through it in their own time.

    A choir on a stage sings its consonants ahead of the beat. A key cannot be known in
    advance, so the consonants before the first vowel are as quick as they can be spoken
    (the vowel is there within 60 ms), and those before the second vowel come early
    enough for that vowel to stand on the beat.

    The figures are those of sixteen recorded singers of a Latin motet, sound by sound,
    at the speed of a word that is spoken. V, G and the two taps of an R at the start of a
    word are from print. docs/V08_CHANT_NOTES.md has the table.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include "Formant.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace jousimies::dsp
{

/** What a chant is made of: the five vowels, then the consonants. */
enum class Sound : unsigned char { A, E, I, O, U, D, B, G, T, K, P, S, M, N, L, W, Y, R, V, F, Ng, Ny, Ch, count };
constexpr bool isVowel (Sound s) noexcept { return s <= Sound::U; }

/** What a mouth does for a consonant. Times in seconds, levels against the vowel beside it. */
struct SoundShape
{
    float first, between, last;     // how long it takes: at the start of a chant, after another sound, at the end
    float voice, mouth;             // how much the folds give meanwhile, and how much of the throat gets out
    float hiss, hissHz, hissQ;      // the rush of air past the teeth or the lip
    float puff, puffHz, puffQ;      // the puff when the mouth opens ...
    float air;                      // ... and how long only breath follows it before the voice is back
    float locus[3], pull, leaves;   // where the first three formants are drawn to, how far, and the time constant of their way back
    float gap;                      // > 0: the voice goes through the nose, and the shut mouth takes this gap out of it (Hz)
};

inline constexpr SoundShape kSounds[(size_t) Sound::count - 5] = {
    // first   between  last     voice  mouth   hiss   Hz      Q      puff   Hz      Q      air      locus                   pull   leaves   gap
    { 0.030f, 0.040f, 0.050f,   0.70f, 0.30f,  0.0f,  1000.0f, 1.0f,  0.12f, 3600.0f, 0.9f,  0.0f,   { 200, 1800, 2750 },  0.90f, 0.028f, 0.0f },      // D
    { 0.030f, 0.046f, 0.050f,   0.80f, 0.40f,  0.0f,  1000.0f, 1.0f,  0.06f,  900.0f, 0.8f,  0.0f,   { 200,  850, 2200 },  0.85f, 0.020f, 0.0f },      // B
    { 0.030f, 0.040f, 0.050f,   0.70f, 0.30f,  0.0f,  1000.0f, 1.0f,  0.12f, 1900.0f, 1.4f,  0.0f,   { 200, 2000, 2350 },  0.80f, 0.030f, 0.0f },      // G
    { 0.004f, 0.046f, 0.050f,   0.0f,  0.0f,   0.0f,  1000.0f, 1.0f,  0.45f, 4000.0f, 0.9f,  0.030f, { 250, 1800, 2750 },  0.80f, 0.026f, 0.0f },      // T
    { 0.004f, 0.044f, 0.060f,   0.0f,  0.0f,   0.0f,  1000.0f, 1.0f,  0.75f, 1900.0f, 1.8f,  0.036f, { 250, 2000, 2350 },  0.75f, 0.030f, 0.0f },      // K (its puff has the colour of the vowel that follows, see ChantPlan::puffColour)
    { 0.004f, 0.050f, 0.050f,   0.0f,  0.0f,   0.0f,  1000.0f, 1.0f,  0.60f, 1000.0f, 0.7f,  0.024f, { 250,  850, 2200 },  0.65f, 0.016f, 0.0f },      // P
    { 0.052f, 0.068f, 0.085f,   0.0f,  0.0f,   0.85f, 6800.0f, 1.5f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 250, 1700, 2700 },  0.55f, 0.022f, 0.0f },      // S
    { 0.050f, 0.056f, 0.085f,   1.0f,  0.62f,  0.0f,  1000.0f, 1.0f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 230,  950, 2200 },  0.90f, 0.016f,  910.0f },   // M
    { 0.050f, 0.052f, 0.080f,   1.0f,  0.75f,  0.0f,  1000.0f, 1.0f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 230, 1700, 2600 },  0.90f, 0.016f, 1650.0f },   // N
    { 0.050f, 0.050f, 0.080f,   1.0f,  0.65f,  0.0f,  1000.0f, 1.0f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 340, 1450, 2800 },  0.88f, 0.014f, 0.0f },      // L
    { 0.036f, 0.045f, 0.060f,   1.0f,  0.75f,  0.0f,  1000.0f, 1.0f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 300,  700, 2300 },  1.00f, 0.026f, 0.0f },      // W
    { 0.030f, 0.034f, 0.060f,   0.9f,  0.70f,  0.0f,  1000.0f, 1.0f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 270, 2250, 3050 },  0.90f, 0.030f, 0.0f },      // Y
    { 0.048f, 0.022f, 0.054f,   0.90f, 0.22f,  0.0f,  1000.0f, 1.0f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 300, 1500, 2250 },  0.75f, 0.010f, 0.0f },      // R (once between two sounds, twice at either end)
    { 0.036f, 0.046f, 0.070f,   0.9f,  0.42f,  0.14f, 6500.0f, 0.6f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 240,  950, 2250 },  0.80f, 0.016f, 0.0f },      // V
    { 0.052f, 0.062f, 0.080f,   0.0f,  0.0f,   0.36f, 7700.0f, 0.5f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 240,  950, 2250 },  0.70f, 0.018f, 0.0f },      // F
    { 0.040f, 0.046f, 0.070f,   1.0f,  0.70f,  0.0f,  1000.0f, 1.0f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 240, 2100, 2400 },  0.80f, 0.020f, 3000.0f },   // Ng, the N before a K
    { 0.044f, 0.062f, 0.080f,   1.0f,  0.72f,  0.0f,  1000.0f, 1.0f,  0.0f,  1000.0f, 1.0f,  0.0f,   { 240, 2250, 3000 },  0.95f, 0.024f, 2300.0f },   // Ny
    { 0.046f, 0.082f, 0.100f,   0.0f,  0.0f,   0.75f, 3300.0f, 1.6f,  0.5f,  3600.0f, 1.2f,  0.0f,   { 260, 2050, 2700 },  0.65f, 0.024f, 0.0f },      // Ch: a T that opens into a hiss
};
constexpr const SoundShape& shapeOf (Sound s) noexcept { return kSounds[(size_t) s - 5]; }

//==============================================================================
/** The chants. sounds: one letter each (N is the "ng" of sanctus, J the "ny" of magnificat, C the "ch" of pace), a
    hyphen between two syllables. split: how many letters of the name are the first syllable (0: it has only one). word: the
    Latin word it is, or the beginning of. New ones only ever go at the end: presets and automation store the index. */
struct Chant { const char* name; const char* sounds; int split; const char* word; };
inline constexpr Chant kChants[] = {
    { "Resu", "re-su", 2, "resurrexit" }, { "Domi", "do-mi", 2, "Domine" }, { "Incar", "iN-kar", 2, "incarnatus" }, { "Lumi", "lu-mi", 2, "lumine" },
    { "Glori", "glo-ri", 3, "gloria" }, { "Victo", "vik-to", 3, "victoria" }, { "Magni", "ma-Ji", 3, "magnificat" }, { "Regna", "re-Ja", 3, "regnavit" },
    { "Omni", "om-ni", 2, "omnipotens" }, { "Fortu", "for-tu", 3, "fortuna" }, { "Exul", "ek-sul", 2, "exultate" }, { "Credo", "kre-do", 3, "credo" },
    { "Sanctu", "saNk-tu", 4, "sanctus" }, { "Hosa", "o-sa", 2, "hosanna" }, { "Lauda", "law-da", 3, "laudate" }, { "Stella", "ste-la", 4, "stella" },
    { "Caeli", "Ce-li", 3, "caeli" }, { "Alle", "a-le", 2, "alleluia" }, { "Bene", "be-ne", 2, "benedictus" }, { "Salve", "sal-ve", 3, "salve" },
    { "Mise", "mi-se", 2, "miserere" }, { "Dies", "di-yes", 2, "dies" }, { "Irae", "i-re", 1, "irae" }, { "Lacri", "la-kri", 2, "lacrimosa" },
    { "Morti", "mor-ti", 3, "mortis" }, { "Tene", "te-ne", 2, "tenebrae" }, { "Noctu", "nok-tu", 3, "noctu" }, { "Libe", "li-be", 2, "libera" },
    { "Kyri", "ki-ri", 2, "kyrie" }, { "Agnu", "a-Ju", 2, "agnus" }, { "Pace", "pa-Ce", 2, "pace" }, { "Aeter", "e-ter", 2, "aeternam" },
    { "Requi", "re-kwi", 2, "requiem" }, { "Dona", "do-na", 2, "dona" }, { "Ave", "a-ve", 1, "ave" }, { "Amen", "a-men", 1, "amen" },
    { "Rex", "reks", 0, "rex" }, { "Lux", "luks", 0, "lux" }, { "Pax", "paks", 0, "pax" }, { "Nox", "noks", 0, "nox" },
    { "Vox", "voks", 0, "vox" }, { "Crux", "kruks", 0, "crux" }, { "Sol", "sol", 0, "sol" }, { "Mors", "mors", 0, "mors" },
    { "Cor", "kor", 0, "cor" }, { "Sanc", "saNk", 0, "sanctus" }, { "Glo", "glo", 0, "gloria" }, { "Dom", "dom", 0, "Dominus" },
};
constexpr int kNumChants = (int) (sizeof (kChants) / sizeof (kChants[0]));

/** When the second syllable comes: as the word is spoken, or on a beat (its vowel, with the consonants just before it). New
    ones only ever go at the end. */
inline constexpr const char* kChantPaceNames[] = { "Spoken", "1/32", "1/16 T", "1/16", "1/8 T", "1/16 D", "1/8" };
constexpr int kNumChantPaces = (int) (sizeof (kChantPaceNames) / sizeof (kChantPaceNames[0]));
/** That time in quarter notes, 0 as it is spoken. */
constexpr float chantBeats (int pace) noexcept
{
    constexpr float quarters[kNumChantPaces] = { 0.0f, 0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.375f, 0.5f };
    return pace >= 0 && pace < kNumChantPaces ? quarters[pace] : 0.0f;
}
/** What one key sings. New ones only ever go at the end. */
inline constexpr const char* kChantKeyNames[] = { "Whole chant", "One syllable" };

/** Where a new kind of chant begins in the list, for the window's menu. The first four are words of the Creed. */
struct ChantKind { const char* name; int from; };
inline constexpr ChantKind kChantKinds[] = { { "Creed", 0 }, { "Triumph", 4 }, { "Light", 12 }, { "Dark", 20 }, { "Calm", 28 }, { "One syllable", 36 } };

/** A chant, letter by letter. */
struct ChantWord
{
    static constexpr int kMost = 8;
    Sound sound[kMost] = {};
    int   count = 0, syllables = 1, begins[3] = { 0, 0, 0 };      // begins: the first sound of either syllable, then the end

    static constexpr ChantWord read (const char* text) noexcept
    {
        constexpr const char* letters = "aeioudbgtkpsmnlwyrvfNJC";      // (in the order of Sound)
        ChantWord w;
        for (; *text != 0; ++text)
        {
            if (*text == '-') { w.begins[w.syllables++] = w.count; continue; }
            int s = 0;
            while (letters[s] != *text) ++s;                            // (a letter that is not there ends the build)
            w.sound[w.count++] = (Sound) s;
        }
        w.begins[w.syllables] = w.count;
        return w;
    }
};
inline constexpr auto kChantWords = []
{
    std::array<ChantWord, (size_t) kNumChants> words {};
    for (int i = 0; i < kNumChants; ++i) words[(size_t) i] = ChantWord::read (kChants[i].sounds);
    return words;
}();

//==============================================================================
/** What a note is told to chant. */
struct ChantCall
{
    int   chant = 0;           // 1.. : which one (0: none)
    int   syllable = -1;       // one syllable alone, or -1: the whole chant
    float length = 0.35f;      // 0..1: how long a syllable lasts. At the top the last one lasts as long as the key
    float beat = 0.0f;         // seconds from the key to the second vowel, or 0: as it is spoken
    float ahead = 0.0f;        // how long the first note of the same chord has been chanting already
};

/** One thing the mouth does, from its moment on: everything moves to these values, at these speeds. */
struct Gesture
{
    float at = 0.0f;                                        // seconds after the key (see ChantPlan::moment)
    float voice = 0.0f, mouth = 1.0f, boost = 0.0f;         // the folds, the lips, breath through the throat
    float nose = 0.0f, velum = 0.0f, gap = 910.0f;          // shut off and through the nose, the way to the nose open, the gap the mouth takes out
    float hiss = 0.0f, puff = 0.0f, hz = 1000.0f, q = 1.0f;
    float locus[3] = { 0, 0, 0 }, pull = 0.0f;
    float moves = 0.012f, shuts = 0.004f, speaks = 0.006f;  // time constants: of the formants, of the mouth, of the folds
    unsigned char vowel = 0;                                // which of the two vowels the tongue goes for
    unsigned char apart = 0;                                // whose clock it follows, see ChantPlan::Apart
};

/** A chant with a time for everything. */
class ChantPlan
{
public:
    static constexpr int kMost = 32;
    /** What the singers of a group do not do in the same moment. */
    enum Apart : unsigned char { opening = 0, firstVowel, middle, secondVowel, ending, numApart };

    static constexpr float kFirstVowel = 0.050f;            // so long the consonants before the first vowel take at most
    static constexpr float kSpoken = 0.176f, kSpokenMore = 0.014f;      // from vowel to vowel as it is spoken, and for each consonant more than one
    static constexpr float kQuickest = 0.120f;              // nobody speaks two syllables faster than that
    static constexpr float kLeast = 0.050f;                 // so much of a vowel is always left
    static constexpr float kSecond = 0.80f;                 // the second syllable is lighter
    static constexpr float kReach = 0.026f;                 // so long before a consonant the formants are on their way to it
    static constexpr float kNever = 1.0e9f;

    /** How long a syllable's vowel lasts, in seconds: 60 to 150 ms over most of the knob, then longer. */
    static float vowelSeconds (float length) noexcept
    {
        const float x = clampf (length, 0.0f, 1.0f);
        return x <= 0.7f ? 0.06f + x * (0.09f / 0.7f) : 0.15f * std::exp2 ((x - 0.7f) * (2.0f / 0.3f));
    }
    /** Length at its top: the last syllable lasts as long as the key. */
    static bool lastsWithKey (float length) noexcept { return length >= 0.995f; }

    int   size() const noexcept                       { return count; }
    const Gesture& operator[] (int g) const noexcept  { return row[(size_t) g]; }
    /** When this gesture comes: what follows a vowel that lasts as long as the key waits for the key. */
    float moment (int g) const noexcept               { return row[(size_t) g].at + (g >= heldFrom ? keyUp : 0.0f); }
    int   vowel (int which) const noexcept            { return vowels[which]; }
    /** The time from which on nothing is spoken any more. */
    float over() const noexcept                       { return holds() ? kNever : overAt + (heldFrom < kMost ? keyUp : 0.0f); }
    bool  holds() const noexcept                      { return heldFrom < kMost && keyUp >= kNever; }
    /** The key is up: a syllable that lasted as long as it did comes to its end. */
    void  letGo (float now) noexcept                  { if (holds()) keyUp = std::max (now, lastVowelAt + kLeast); }
    float firstVowelAt() const noexcept               { return vowelAt[0]; }
    /** Which syllable is being spoken: 0 or 1 (or the one that is sung alone), -1 when it is over. */
    int   syllableAt (float now) const noexcept       { return now >= over() ? -1 : alone >= 0 ? alone : now >= secondFrom ? 1 : 0; }

    /** Puts a time to everything. random (): -1..1, another one at every call. */
    template <typename Draw> void make (const ChantCall& call, Draw&& random) noexcept
    {
        const auto& w = kChantWords[(size_t) std::clamp (call.chant - 1, 0, kNumChants - 1)];
        alone = call.syllable >= 0 ? call.syllable % w.syllables : -1;
        const int from = alone >= 0 ? w.begins[alone] : 0, to = alone >= 0 ? w.begins[alone + 1] : w.count;
        count = 0;
        heldFrom = kMost;
        keyUp = kNever;
        secondFrom = kNever;
        puffLeft = 0.0f;
        leaves = 0.012f;
        afterPuff = false;

        // Where the vowels are, and what stands before, between and behind them.
        int at[2] = { from, -1 }, found = 0;
        for (int i = from; i < to; ++i) if (isVowel (w.sound[i]) && found < 2) at[found++] = i;
        if (found < 2) at[1] = at[0];
        for (int v = 0; v < 2; ++v) vowels[v] = (int) w.sound[at[v]];          // (the first five of Sound are the first five of Vowel)

        const float quick = 1.0f + 0.07f * random(), pace = 1.0f + 0.035f * random(), length = vowelSeconds (call.length) * (1.0f + 0.06f * random());

        // ---- Before the first vowel: as quickly as it can be spoken ---------------------
        const auto before = [&] (int i) { return seconds (w.sound[i], w.sound[i + 1], i == from ? shapeOf (w.sound[i]).first : 0.72f * shapeOf (w.sound[i]).between); };
        float need = 0.0f;
        for (int i = from; i < at[0]; ++i) need += before (i);
        const float squeeze = std::min (quick, need > 0.0f ? kFirstVowel / need : 1.0f);
        float t = 0.0f;
        for (int i = from; i < at[0]; ++i)
        {
            const float d = squeeze * before (i);
            speak (w.sound[i], t, d, { i == from ? Place::first : Place::between, w.sound[i + 1], w.sound[at[0]], 0, 1.0f, squeeze, opening, firstVowel });
            t += d;
        }
        vowelAt[0] = vowelAt[1] = t;
        open (t, 0, 1.0f, firstVowel);

        // ---- The second vowel, and what stands between ----------------------------------------
        int last = at[0];
        if (found == 2)
        {
            const int between = at[1] - at[0] - 1;
            float wants = 0.0f;
            for (int i = at[0] + 1; i < at[1]; ++i) wants += seconds (w.sound[i], w.sound[i + 1], shapeOf (w.sound[i]).between);
            const float apart = call.beat > 0.0f ? std::max (kQuickest, call.beat - t) : (kSpoken + kSpokenMore * (float) std::max (0, between - 1)) * pace;
            const float fit = wants > 0.0f ? std::min (quick, (apart - kLeast) / wants) : 1.0f;
            const float second = t + apart, shut = second - fit * wants;
            // (a long way to the next syllable: the breath stops this one before its consonants come)
            const bool stopped = t + length + 0.05f < shut;
            if (stopped) stop (t + length, 0, middle);
            t = shut;
            secondFrom = shut;
            for (int i = at[0] + 1; i < at[1]; ++i)
            {
                const float d = fit * seconds (w.sound[i], w.sound[i + 1], shapeOf (w.sound[i]).between);
                if (i == at[0] + 1 && ! stopped) reachFor (w.sound[i], t - kReach, 0, middle);
                speak (w.sound[i], t, d, { Place::between, w.sound[i + 1], w.sound[at[1]], 1, kSecond, fit, middle, secondVowel });
                t += d;
            }
            open (second, 1, kSecond, secondVowel);
            vowelAt[1] = t = second;
            last = at[1];
        }
        lastVowelAt = t;

        // ---- The end: the breath stops the voice, or what is still to be spoken does ---------------
        const unsigned char v = found == 2 ? 1 : 0;
        const float weight = found == 2 ? kSecond : 1.0f;
        if (lastsWithKey (call.length)) { heldFrom = count; t = 0.0f; }
        else t += length * (found == 2 ? 1.0f : 1.15f);
        if (last + 1 == to) stop (t, v, ending);
        for (int i = last + 1; i < to; ++i)
        {
            const bool ends = i + 1 == to;
            const Sound after = ends ? Sound::count : w.sound[i + 1];
            const float d = quick * seconds (w.sound[i], after, ends ? shapeOf (w.sound[i]).last : shapeOf (w.sound[i]).between);
            if (i == last + 1) reachFor (w.sound[i], t - (heldFrom < kMost ? 0.0f : kReach), v, ending);
            speak (w.sound[i], t, d, { ends ? Place::last : Place::between, after, Sound::A, v, weight, quick, ending, ending });
            t += d;
            if (ends) stop (t, v, ending);
        }
        overAt = t + 0.10f;
    }

private:
    enum class Place { first, between, last };

    /** T, K and P before another T or an S let nothing go, and at the end only a little. (The mouth is shut a little longer then.) */
    static bool swallowed (Sound s, Sound after) noexcept { return shapeOf (s).air > 0.0f && (after == Sound::T || after == Sound::S || after == Sound::count); }
    static float seconds (Sound s, Sound after, float whole) noexcept { return whole + (swallowed (s, after) ? 0.016f : shapeOf (s).air); }

    Gesture& add (float at, unsigned char vowel, unsigned char apart) noexcept
    {
        auto& g = row[(size_t) std::min (count, kMost - 1)];
        count = std::min (count + 1, kMost);
        g = {};
        g.at = std::max (0.0f, at);
        g.vowel = vowel;
        g.apart = apart;
        return g;
    }

    static void locate (Gesture& g, const SoundShape& s) noexcept { for (int f = 0; f < 3; ++f) g.locus[f] = s.locus[f]; }

    /** The mouth opens and the vowel is there. */
    void open (float at, unsigned char vowel, float weight, unsigned char apart) noexcept
    {
        auto& g = add (at, vowel, apart);
        g.voice = weight;
        g.puff = puffLeft;  g.hz = puffHz;  g.q = puffQ;
        if (puffLeft > 0.0f) g.boost = 0.04f;
        g.moves = leaves;
        g.shuts = 0.005f;
        puffLeft = 0.0f;
        weightNow = weight;
    }

    /** The breath stops the voice: the folds let go, the mouth stays open. */
    void stop (float at, unsigned char vowel, unsigned char apart) noexcept
    {
        auto& g = add (at, vowel, apart);
        g.speaks = 0.013f;
        g.moves = 0.03f;
    }

    /** While the vowel still sounds the tongue is on its way to the next consonant, and the way to the nose opens. */
    void reachFor (Sound next, float at, unsigned char vowel, unsigned char apart) noexcept
    {
        const auto& s = shapeOf (next);
        auto& g = add (at, vowel, apart);
        g.voice = weightNow;
        locate (g, s);
        g.pull = 0.85f * s.pull;
        g.moves = 0.013f;
        if (s.gap > 0.0f) { g.velum = 0.5f; g.gap = s.gap; }
    }

    /** The puff of a K has the colour of the vowel that follows: the tongue meets the roof of the mouth where that vowel has it. */
    static float puffColour (Sound s, Sound vowel) noexcept
    {
        constexpr float at[5] = { 1700.0f, 2300.0f, 2900.0f, 1350.0f, 1200.0f };       // A E I O U
        return s == Sound::K || s == Sound::G ? at[(size_t) vowel] : shapeOf (s).puffHz;
    }

    /** Where a consonant stands: what comes right after it (count: nothing), the vowel it leads to, which of the two that
        is, how loud its syllable is, how much slower it is spoken than the table has it, and whose clock it follows. What
        stands right before a vowel is in time with that. */
    struct Spot { Place place; Sound after, leadsTo; unsigned char vowel; float weight, pace; unsigned char clock, vowelClock; };

    /** One consonant, from t on for d seconds. */
    void speak (Sound sound, float t, float d, const Spot& at) noexcept
    {
        const auto& s = shapeOf (sound);
        const unsigned char late = isVowel (at.after) ? at.vowelClock : at.clock;
        leaves = s.leaves;

        if (sound == Sound::R)
        {
            // The tongue taps: once between two sounds, twice at either end. The voice goes on behind it.
            const auto tap = [&] (float when, bool shut)
            {
                auto& g = add (when, at.vowel, late);
                g.voice  = (shut ? s.voice : 1.0f) * at.weight;
                g.mouth  = shut ? s.mouth : 0.8f;
                locate (g, s);
                g.pull   = (shut ? 1.0f : 0.45f) * s.pull;
                g.moves  = 0.004f;
                g.shuts  = shut ? 0.0025f : 0.003f;
            };
            if (at.place != Place::between) { tap (t, true); tap (t + 0.35f * d, false); tap (t + 0.64f * d, true); }
            else if (afterPuff)             { tap (t, false); tap (t + 0.3f * d, true); }        // (as in KR: the voice comes in for a moment before the tongue is up)
            else                              tap (t, true);
            afterPuff = false;
            return;
        }
        afterPuff = false;

        // ---- The mouth shuts, or leaves a narrow way ------------------------------------------------
        const bool isCh = sound == Sound::Ch;
        {
            auto& g = add (t, at.vowel, isCh && at.place == Place::first ? late : at.clock);
            g.voice  = s.voice * at.weight;
            g.mouth  = s.mouth;
            locate (g, s);
            g.pull   = s.pull;
            g.moves  = 0.6f * s.leaves;
            g.speaks = s.voice > 0.0f ? 0.006f : 0.0045f;
            if (s.gap > 0.0f) { g.nose = g.velum = 1.0f; g.gap = s.gap; }
            if (s.hiss > 0.0f && ! isCh) { g.hiss = s.hiss * at.weight; g.hz = s.hissHz; g.q = s.hissQ; }
        }

        if (isCh)
        {
            // (the T of it lets go into a hiss)
            auto& g = add (t + (at.place == Place::first ? 0.003f : 0.42f * d), at.vowel, late);
            g.voice = g.mouth = 0.0f;
            locate (g, s);
            g.pull  = s.pull;
            g.hiss  = s.hiss * at.weight;
            g.puff  = s.puff * at.weight;
            g.hz    = s.hissHz;
            g.q     = s.hissQ;
        }
        else if (s.puff > 0.0f && s.air <= 0.0f)
        {
            puffLeft = s.puff * at.weight;                 // (D, B, G: it comes with the vowel)
            puffHz = puffColour (sound, at.leadsTo);
            puffQ = s.puffQ;
        }
        else if (s.puff > 0.0f)
        {
            // T, K, P: the puff, then breath, then the voice.
            const bool shut = swallowed (sound, at.after);
            auto& g = add (t + std::max (0.002f, shut ? d : d - s.air * at.pace), at.vowel, late);
            g.voice  = 0.0f;
            g.mouth  = shut ? 0.0f : 1.0f;
            g.puff   = s.puff * at.weight * (! shut ? 1.0f : at.after == Sound::count ? 0.7f : 0.25f);
            g.boost  = shut ? 0.0f : 0.8f * at.weight;
            g.hz     = puffColour (sound, at.leadsTo);
            g.q      = s.puffQ;
            g.speaks = 0.004f;
            locate (g, s);
            g.pull   = shut ? s.pull : 0.0f;
            g.moves  = s.leaves;
            afterPuff = ! shut;
        }
    }

    std::array<Gesture, (size_t) kMost> row {};
    int   count = 0, heldFrom = kMost, alone = -1, vowels[2] = { 0, 0 };
    float keyUp = kNever, overAt = 0.0f, lastVowelAt = 0.0f, secondFrom = kNever, vowelAt[2] = { 0.0f, 0.0f };
    float puffLeft = 0.0f, puffHz = 1000.0f, puffQ = 1.0f, leaves = 0.012f, weightNow = 1.0f;
    bool  afterPuff = false;
};

} // namespace jousimies::dsp
