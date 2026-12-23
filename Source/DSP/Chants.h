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
    (the vowel begins within 75 ms, behind two of them within 82), and those before the
    second vowel come early enough for that vowel to stand on the beat.

    The consonants are those of sixteen recorded singers of a Latin motet, sound by sound,
    as quick as in speech; the vowels between them are sung, not spoken: a word that goes
    by on one pitch as quickly as it is said sounds like a machine that talks. V, G and the
    two taps of an R at the start of a word are from print. docs/V08_CHANT_NOTES.md has the
    table.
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

/** What lungs, folds and mouth do for a consonant. */
struct SoundShape
{
    float first, between, last;     // how long it takes: at the start of a chant, after another sound, at the end (seconds)
    float way;                      // the narrowest place in the mouth: 0 shut .. 1 as open as for a vowel
    float folds;                    // how far the vocal folds go apart: 0 they meet (a voice) .. 1 as for a breath
    float mouth;                    // how much of the voice gets past the narrow place
    float bite, hissHz, hissQ;      // what breath that is pressed through it sounds like: how loud, where, how broad
    float air;                      // > 0: a puff, and so long after it the voice is back
    float locus[3], pull[3];        // where the first three formants are drawn to, and how far. The rest is the vowel's: the tongue is on its way to it already
    float travels;                  // how quickly tongue and lips get there and back (a time constant they pass twice: they have weight)
    float gap;                      // > 0: the voice goes through the nose, and the shut mouth takes this gap out of it (Hz)
    float dip;                      // how far the pitch gives way (cents)
};

inline constexpr SoundShape kSounds[(size_t) Sound::count - 5] = {
    // first   between last     way    folds  mouth  bite   Hz       Q     air     locus                pull                  travels  gap      dip
    { 0.036f, 0.044f, 0.055f,  0.0f,  0.0f,  0.55f, 2.20f, 3600.0f, 0.9f, 0.0f,   { 220, 1850, 2750 }, { 0.92f, 0.80f, 0.70f }, 0.0150f, 0.0f,    15.0f },    // D
    { 0.036f, 0.048f, 0.055f,  0.0f,  0.0f,  0.55f, 1.30f,  900.0f, 0.8f, 0.0f,   { 220,  850, 2200 }, { 0.92f, 0.32f, 0.35f }, 0.0065f, 0.0f,    50.0f },    // B
    { 0.036f, 0.044f, 0.055f,  0.0f,  0.0f,  0.50f, 2.20f, 1900.0f, 1.4f, 0.0f,   { 220, 2150, 2350 }, { 0.92f, 0.48f, 0.50f }, 0.0120f, 0.0f,    40.0f },    // G
    { 0.004f, 0.050f, 0.055f,  0.0f,  0.42f, 0.0f,  0.90f, 4000.0f, 0.9f, 0.022f, { 280, 1850, 2750 }, { 0.80f, 0.60f, 0.55f }, 0.0095f, 0.0f,     0.0f },    // T
    { 0.004f, 0.048f, 0.060f,  0.0f,  0.42f, 0.0f,  1.95f, 1900.0f, 1.8f, 0.028f, { 280, 2150, 2400 }, { 0.80f, 0.50f, 0.50f }, 0.0120f, 0.0f,     0.0f },    // K (its puff has the colour of the vowel that follows, see ChantPlan::puffColour)
    { 0.004f, 0.052f, 0.055f,  0.0f,  0.42f, 0.0f,  0.80f, 1000.0f, 0.7f, 0.018f, { 280,  850, 2200 }, { 0.80f, 0.30f, 0.30f }, 0.0065f, 0.0f,     0.0f },    // P
    { 0.064f, 0.076f, 0.100f,  0.07f, 0.85f, 0.0f,  1.20f, 6800.0f, 1.5f, 0.0f,   { 280, 1750, 2700 }, { 0.75f, 0.55f, 0.50f }, 0.0105f, 0.0f,     0.0f },    // S
    { 0.050f, 0.070f, 0.080f,  0.0f,  0.0f,  0.62f, 0.0f,  1000.0f, 1.0f, 0.0f,   { 240,  950, 2250 }, { 0.92f, 0.50f, 0.45f }, 0.0085f,  910.0f, 25.0f },    // M
    { 0.050f, 0.056f, 0.090f,  0.0f,  0.0f,  0.90f, 0.0f,  1000.0f, 1.0f, 0.0f,   { 240, 1750, 2650 }, { 0.92f, 0.60f, 0.55f }, 0.0085f, 1650.0f, 45.0f },    // N
    { 0.050f, 0.054f, 0.085f,  0.35f, 0.0f,  0.72f, 0.0f,  1000.0f, 1.0f, 0.0f,   { 340, 1450, 2800 }, { 0.90f, 0.60f, 0.50f }, 0.0085f, 0.0f,    85.0f },    // L
    { 0.042f, 0.050f, 0.065f,  0.45f, 0.0f,  0.75f, 0.0f,  1000.0f, 1.0f, 0.0f,   { 310,  700, 2300 }, { 0.95f, 0.90f, 0.50f }, 0.0130f, 0.0f,    10.0f },    // W
    { 0.038f, 0.044f, 0.065f,  0.30f, 0.0f,  0.70f, 0.0f,  1000.0f, 1.0f, 0.0f,   { 280, 2250, 3050 }, { 0.92f, 0.90f, 0.80f }, 0.0130f, 0.0f,    15.0f },    // Y
    { 0.056f, 0.024f, 0.060f,  0.05f, 0.0f,  0.22f, 0.0f,  1000.0f, 1.0f, 0.0f,   { 330, 1450, 2250 }, { 0.70f, 0.50f, 0.60f }, 0.0050f, 0.0f,    85.0f },    // R (once between two sounds, twice at either end)
    { 0.044f, 0.052f, 0.075f,  0.10f, 0.10f, 0.60f, 0.30f, 6500.0f, 0.6f, 0.0f,   { 260,  950, 2250 }, { 0.85f, 0.30f, 0.30f }, 0.0075f, 0.0f,    40.0f },    // V
    { 0.060f, 0.070f, 0.090f,  0.08f, 0.85f, 0.0f,  0.36f, 7700.0f, 0.5f, 0.0f,   { 260,  950, 2250 }, { 0.80f, 0.30f, 0.30f }, 0.0075f, 0.0f,     0.0f },    // F
    { 0.044f, 0.050f, 0.075f,  0.0f,  0.0f,  0.70f, 0.0f,  1000.0f, 1.0f, 0.0f,   { 250, 2150, 2400 }, { 0.90f, 0.50f, 0.50f }, 0.0110f, 3000.0f, 20.0f },    // Ng, the N before a K
    { 0.052f, 0.068f, 0.085f,  0.0f,  0.0f,  0.72f, 0.0f,  1000.0f, 1.0f, 0.0f,   { 250, 2250, 3000 }, { 0.95f, 0.92f, 0.85f }, 0.0150f, 2300.0f, 25.0f },    // Ny
    { 0.058f, 0.088f, 0.105f,  0.09f, 0.75f, 0.0f,  1.20f, 3300.0f, 1.6f, 0.0f,   { 280, 2050, 2700 }, { 0.75f, 0.70f, 0.60f }, 0.0115f, 0.0f,     0.0f },    // Ch: a T that opens into a hiss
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

/** When the second syllable comes: freely, as a choir sings the word when nobody counts, or on a beat (its vowel, with the
    consonants just before it). New ones only ever go at the end. */
inline constexpr const char* kChantPaceNames[] = { "Free", "1/32", "1/16 T", "1/16", "1/8 T", "1/16 D", "1/8" };
constexpr int kNumChantPaces = (int) (sizeof (kChantPaceNames) / sizeof (kChantPaceNames[0]));
/** That time in quarter notes, 0 where nobody counts. */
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
    float beat = 0.0f;         // seconds from the key to the second vowel, or 0: as it is sung when nobody counts
    float ahead = 0.0f;        // how long the first note of the same chord has been chanting already
};

/** What a body goes for from one moment on. It gets there in its own time. */
struct Gesture
{
    float at = 0.0f;                                        // seconds after the key (see ChantPlan::moment)
    float push = 1.0f, folds = 0.0f, way = 1.0f;            // how hard the lungs press, how far the folds are apart, how far the mouth is open at its narrowest place
    float mouth = 1.0f, nose = 0.0f, velum = 0.0f;          // how much of the voice gets past that place, the mouth shut off behind the nose, the way to the nose open
    float gap = 910.0f;                                     // what the shut mouth takes out of the nose (Hz)
    float bite = 0.0f, hz = 1000.0f, q = 1.0f;              // what breath sounds like that is pressed through it
    float locus[3] = { 0, 0, 0 }, pull[3] = { 0, 0, 0 }, dip = 0.0f;
    float shuts = 0.0035f, moves = 0.010f;                  // time constants, each passed twice: of the narrow place, of the formants
    float fades = 0.0f;                                     // > 0: the end of a voice. The breath runs out and the folds drift apart, with this time constant (passed twice too)
    unsigned char vowel = 0;                                // which of the two vowels the tongue goes for
    unsigned char apart = 0;                                // whose clock it follows, see ChantPlan::Apart
    unsigned char aside = 0;                                // how far beside its note a voice goes, see ChantPlan::Aside
};

/** A chant with a time for everything. */
class ChantPlan
{
public:
    static constexpr int kMost = 40;
    /** What the singers of a group do not do in the same moment. */
    enum Apart : unsigned char { opening = 0, firstVowel, middle, secondVowel, ending, numApart };
    /** When a voice is not on its note: as it comes in, between two syllables, as it lets go. */
    enum Aside : unsigned char { onNote = 0, comingIn, onTheWay, lettingGo, numAside };

    static constexpr float kFirstVowel = 0.075f, kFirstVowelMore = 0.007f;      // so long the consonant before the first vowel takes at most, and so much longer each further one
    static constexpr float kSung = 0.25f, kSungMore = 0.018f;                   // from vowel to vowel when nobody counts, and for each consonant more than one (spoken it would be 0.2)
    static constexpr float kQuickest = 0.130f;              // nobody speaks two syllables faster than that
    static constexpr float kLeast = 0.055f;                 // so much of a vowel is always left
    static constexpr float kStruck = 1.12f, kSettled = 0.94f, kSettles = 0.075f;     // a syllable begins with a push, which is spent so long after
    static constexpr float kSecond = 0.82f;                 // the second syllable is lighter
    static constexpr float kReach = 0.030f;                 // so long before a consonant tongue and nose are on their way to it
    static constexpr float kThere = 1.7f;                   // whoever passes a time constant twice is half way there after so many of them
    static constexpr float kFoldsMeet = 0.028f;             // so long before the tongue lets go of an S the folds set out to meet
    static constexpr float kVoiceGrows = 0.010f;            // and so long after that there is a voice again
    static constexpr float kNever = 1.0e9f;

    /** How long a syllable's vowel lasts, in seconds: 75 to 185 ms over most of the knob, then longer. */
    static float vowelSeconds (float length) noexcept
    {
        const float x = clampf (length, 0.0f, 1.0f);
        return x <= 0.7f ? 0.075f + x * (0.11f / 0.7f) : 0.185f * std::exp2 ((x - 0.7f) * (2.0f / 0.3f));
    }
    /** Length at its top: the last syllable lasts as long as the key. */
    static bool lastsWithKey (float length) noexcept { return length >= 0.995f; }

    int   size() const noexcept                       { return count; }
    const Gesture& operator[] (int g) const noexcept  { return row[(size_t) g]; }
    /** When this gesture comes: what follows a vowel that lasts as long as the key waits for the key. */
    float moment (int g) const noexcept               { return row[(size_t) g].at + (g >= heldFrom ? keyUp : 0.0f); }
    int   vowel (int which) const noexcept            { return vowels[which]; }
    /** The time from which on nothing is to be heard any more. */
    float over() const noexcept                       { return holds() ? kNever : overAt + (heldFrom < kMost ? keyUp : 0.0f); }
    bool  holds() const noexcept                      { return heldFrom < kMost && keyUp >= kNever; }
    /** The key is up: a syllable that lasted as long as it did comes to its end. */
    void  letGo (float at) noexcept                   { if (holds()) keyUp = std::max (at, lastVowelAt + kLeast); }
    float firstVowelAt() const noexcept               { return vowelAt[0]; }
    float secondVowelAt() const noexcept              { return vowelAt[1]; }
    /** Which syllable is being spoken: 0 or 1 (or the one that is sung alone), -1 when it is over. */
    int   syllableAt (float at) const noexcept        { return at >= over() - kFades ? -1 : alone >= 0 ? alone : at >= secondFrom ? 1 : 0; }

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
        afterPuff = sudden = false;
        lead = 0.0f;
        now = {};

        // Where the vowels are, and what stands before, between and behind them.
        int at[2] = { from, -1 }, found = 0;
        for (int i = from; i < to; ++i) if (isVowel (w.sound[i]) && found < 2) at[found++] = i;
        if (found < 2) at[1] = at[0];
        for (int v = 0; v < 2; ++v) vowels[v] = (int) w.sound[at[v]];          // (the first five of Sound are the first five of Vowel)

        const float quick = 1.0f + 0.07f * random(), pace = 1.0f + 0.035f * random(), length = vowelSeconds (call.length) * (1.0f + 0.06f * random());
        runsOut = clampf (0.4f * length, 0.028f, 0.055f);          // (a voice that is cut short stops sooner)

        // ---- Before the first vowel: as quickly as it can be spoken ---------------------
        const auto before = [&] (int i) { return seconds (w.sound[i], w.sound[i + 1], i == from ? shapeOf (w.sound[i]).first : 0.8f * shapeOf (w.sound[i]).between); };
        float need = 0.0f;
        for (int i = from; i < at[0]; ++i) need += before (i);
        const float most = kFirstVowel + kFirstVowelMore * (float) std::max (0, at[0] - from - 1), squeeze = std::min (quick, need > 0.0f ? most / need : 1.0f);
        float t = 0.0f;
        for (int i = from; i < at[0]; ++i)
        {
            const float d = squeeze * before (i);
            speak (w.sound[i], t, d, { i == from ? Place::first : Place::between, w.sound[i + 1], w.sound[at[0]], 0, kStruck, squeeze, opening, firstVowel });
            t += d;
        }
        vowelAt[0] = vowelAt[1] = t;
        open (t, 0, kStruck, firstVowel);

        // ---- The second vowel, and what stands between ----------------------------------------
        int last = at[0];
        if (found == 2)
        {
            const int between = at[1] - at[0] - 1;
            float wants = 0.0f;
            for (int i = at[0] + 1; i < at[1]; ++i) wants += seconds (w.sound[i], w.sound[i + 1], shapeOf (w.sound[i]).between);
            const float apart = call.beat > 0.0f ? std::max (kQuickest, call.beat - t) : (kSung + kSungMore * (float) std::max (0, between - 1)) * pace;
            const float fit = wants > 0.0f ? std::min (quick, (apart - kLeast) / wants) : 1.0f;
            const float second = t + apart, shut = second - fit * wants;
            // (a long way to the next syllable: the breath stops this one before its consonants come)
            const bool stopped = t + length + 0.08f < shut;
            settle (t, 1.0f, stopped ? t + length : shut - kReach, firstVowel);
            if (stopped)
            {
                stop (t + length, 0, middle);
                if (shapeOf (w.sound[at[0] + 1]).folds < 0.3f) comeBack (shut - (w.sound[at[0] + 1] == Sound::R ? 0.035f : 0.015f), 1, kSecond, middle);
            }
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
        const float push = found == 2 ? kSecond : kStruck * kSettled, lasts = std::max (kLeast, length * (found == 2 ? 1.0f : 1.15f) - (last + 1 == to ? 0.7f * runsOut : 0.0f));      // (what dies away is still heard for a while)
        const bool  held = lastsWithKey (call.length);
        settle (t, found == 2 ? kSecond : 1.0f, held ? kNever : t + lasts, found == 2 ? secondVowel : firstVowel);
        if (held) { heldFrom = count; t = 0.0f; }
        else t += lasts;
        if (last + 1 == to) stop (t, v, ending);
        for (int i = last + 1; i < to; ++i)
        {
            const bool ends = i + 1 == to;
            const Sound after = ends ? Sound::count : w.sound[i + 1];
            const float d = quick * seconds (w.sound[i], after, ends ? shapeOf (w.sound[i]).last : shapeOf (w.sound[i]).between);
            if (i == last + 1) reachFor (w.sound[i], t - (held ? 0.0f : kReach), v, ending);
            speak (w.sound[i], t, d, { ends ? Place::last : Place::between, after, Sound::A, v, push, quick, ending, ending });
            t += d;
            if (ends) stop (t - (shapeOf (w.sound[i]).folds < 0.3f ? 0.05f : 0.02f), v, ending);      // (a voice takes its time to die away, a hiss does not)
        }
        overAt = t + kFades;
    }

private:
    static constexpr float kFades = 0.18f;                  // so long after the last sound the last of it is gone
    enum class Place { first, between, last };

    /** T, K and P before another T or an S let nothing go: what is behind the tongue is the next sound's. (The mouth is shut a little longer then.) */
    static bool swallowed (Sound s, Sound after) noexcept { return shapeOf (s).air > 0.0f && (after == Sound::T || after == Sound::S); }
    static float seconds (Sound s, Sound after, float whole) noexcept { return whole + (swallowed (s, after) || after == Sound::count ? 0.016f : shapeOf (s).air); }

    /** From this moment on the body goes for what `now` says. */
    void go (float at, unsigned char apart) noexcept
    {
        auto& g = row[(size_t) std::min (count, kMost - 1)];
        count = std::min (count + 1, kMost);
        g = now;
        g.at = std::max (0.0f, at);
        g.apart = apart;
    }

    /** Mouth, nose and tongue let go of a consonant. */
    void letLoose() noexcept
    {
        now.way = now.mouth = 1.0f;
        now.nose = now.velum = now.dip = 0.0f;
        for (auto& p : now.pull) p = 0.0f;
    }

    /** The mouth opens and the vowel is there. */
    void open (float at, unsigned char vowel, float push, unsigned char apart) noexcept
    {
        letLoose();
        now.push = push;
        now.folds = 0.0f;
        now.vowel = vowel;
        now.aside = onNote;
        now.shuts = sudden ? 0.0016f : 0.0035f;             // (a mouth that was shut tight springs open)
        go (at - lead, apart);
        lead = 0.0f;
        afterPuff = sudden = false;
    }

    /** The breath that struck a syllable is spent, if it has not come to its end by then. */
    void settle (float from, float push, float until, unsigned char apart) noexcept
    {
        if (from + kSettles + 0.01f > until) return;
        now.push = kSettled * push;
        go (from + kSettles, apart);
    }

    /** The breath stops the voice: the lungs let off, the folds go apart. */
    void stop (float at, unsigned char vowel, unsigned char apart) noexcept
    {
        now.push  = apart == ending ? 0.0f : kSpent;
        now.fades = apart == ending && now.folds < 0.3f ? runsOut : 0.0f;       // (a voice dies away, a hiss just stops)
        now.folds = std::max (now.folds, apart == ending ? 0.2f : 0.6f);
        now.vowel = vowel;
        now.aside = lettingGo;
        now.moves = 0.02f;
        go (at, apart);
    }

    /** ... and comes back for the next syllable. */
    void comeBack (float at, unsigned char vowel, float push, unsigned char apart) noexcept
    {
        now.push  = push;
        now.folds = 0.0f;
        now.vowel = vowel;
        now.aside = onTheWay;
        go (at, apart);
    }

    /** While the vowel still sounds the tongue sets out for the next consonant, and the way to the nose opens. */
    void reachFor (Sound next, float at, unsigned char vowel, unsigned char apart) noexcept
    {
        const auto& s = shapeOf (next);
        now.vowel = vowel;
        now.moves = 1.3f * s.travels;
        for (int f = 0; f < 3; ++f) { now.locus[f] = s.locus[f]; now.pull[f] = 0.6f * s.pull[f]; }
        if (s.gap > 0.0f) { now.velum = 0.6f; now.gap = s.gap; }
        go (at, apart);
    }

    /** The colour of a hiss or a puff before this vowel. The puff of a K or a G is where the tongue meets the roof of the mouth
        for that vowel, and lips that are round for an O or a U already make every hiss darker. */
    static float puffColour (Sound s, Sound vowel) noexcept
    {
        constexpr float at[5] = { 1700.0f, 2300.0f, 2900.0f, 1350.0f, 1200.0f }, round[5] = { 1.0f, 1.02f, 1.04f, 0.91f, 0.85f };       // A E I O U
        return s == Sound::K || s == Sound::G ? at[(size_t) vowel] : shapeOf (s).hissHz * round[(size_t) vowel];
    }

    /** Where a consonant stands: what comes right after it (count: nothing), the vowel it leads to, which of the two that
        is, how hard its syllable is pushed, how much slower it is spoken than the table has it, and whose clock it follows.
        What stands right before a vowel is in time with that. */
    struct Spot { Place place; Sound after, leadsTo; unsigned char vowel; float push, pace; unsigned char clock, vowelClock; };

    /** One consonant, from t on for d seconds. */
    void speak (Sound sound, float t, float d, const Spot& at) noexcept
    {
        const auto& s = shapeOf (sound);
        const bool  first = at.place == Place::first;
        const unsigned char late = isVowel (at.after) ? at.vowelClock : at.clock;

        now.push  = at.push;
        now.vowel = at.vowel;
        now.aside = first ? onNote : at.place == Place::last ? lettingGo : onTheWay;
        now.folds = s.folds;
        now.way   = s.way;
        now.mouth = s.mouth;
        now.nose  = now.velum = s.gap > 0.0f ? 1.0f : 0.0f;
        if (s.gap > 0.0f) now.gap = s.gap;
        now.bite  = s.bite;
        now.hz    = puffColour (sound, at.leadsTo);
        now.q     = s.hissQ;
        now.dip   = s.dip;
        now.moves = s.travels * clampf (at.pace, 0.7f, 1.0f);
        for (int f = 0; f < 3; ++f) { now.locus[f] = s.locus[f]; now.pull[f] = s.pull[f]; }

        if (sound == Sound::R)
        {
            // The tongue taps: once between two sounds, twice at either end. The voice goes on behind it.
            const auto tap = [&] (float when, bool up)
            {
                now.way   = up ? s.way : 0.6f;
                now.mouth = up ? s.mouth : 0.85f;
                now.shuts = 0.0022f;
                for (int f = 0; f < 3; ++f) now.pull[f] = (up ? 1.0f : 0.7f) * s.pull[f];
                go (when, late);
            };
            if (at.place != Place::between) { tap (t, true); tap (t + 0.30f * d, false); tap (t + 0.58f * d, true); }
            else if (afterPuff)             tap (t + 0.3f * d, true);        // (as in KR: the voice comes in for a moment before the tongue is up)
            else                            tap (t - kThere * 0.0022f, true);
            afterPuff = false;
            return;
        }
        afterPuff = false;
        sudden = s.way <= 0.0f && s.gap <= 0.0f;
        lead = sudden ? 0.004f : 0.8f * kThere * now.moves;

        // ---- The mouth shuts, or leaves a narrow way ------------------------------------------------
        now.shuts = s.gap > 0.0f ? 0.002f : 0.0035f;        // (lips and tongue shut quickly where the voice goes on through the nose)
        if (sound == Sound::Ch)
        {
            now.way = 0.0f;
            if (! first) go (t - kThere * now.shuts, at.clock);
            now.way = s.way;                               // (the T of it lets go into a hiss)
            now.shuts = 0.002f;
            go (first ? t : t + 0.42f * d, late);
        }
        else go (first ? t : t - kThere * now.shuts, at.clock);

        if (s.air > 0.0f)
        {
            // T, K, P: what has gathered behind the tongue bursts out, then breath, then the folds have met and the voice is back.
            if (swallowed (sound, at.after)) return;
            letLoose();
            lead = 0.0f;
            now.folds = 0.0f;
            if (at.after == Sound::count) { now.folds = 0.4f; now.bite *= 0.45f; now.push *= 0.3f; }      // (at the end of a word it hardly lets go)
            now.shuts = 0.0016f;
            go (t + std::max (0.002f, d - (at.after == Sound::count ? 0.016f : s.air) * at.pace), late);
            afterPuff = at.after != Sound::count;
        }
        else if (s.folds > 0.3f && isVowel (at.after))
        {
            now.folds = 0.0f;                              // S, F: the folds set out to meet before the tongue lets go
            lead += kVoiceGrows;
            go (t + d - lead - kFoldsMeet, late);
        }
    }

    static constexpr float kSpent = 0.25f;                  // what the lungs still press at the end

    std::array<Gesture, (size_t) kMost> row {};
    Gesture now;                                            // what the body goes for, while the plan is made
    int   count = 0, heldFrom = kMost, alone = -1, vowels[2] = { 0, 0 };
    float keyUp = kNever, overAt = 0.0f, lastVowelAt = 0.0f, secondFrom = kNever, vowelAt[2] = { 0.0f, 0.0f };
    float runsOut = 0.05f;                                  // how long the last breath takes
    float lead = 0.0f;                                      // so long before a vowel is to be heard the mouth sets out for it
    bool  afterPuff = false, sudden = false;
};

} // namespace jousimies::dsp
