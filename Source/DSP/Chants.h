/*
  ==============================================================================
    Jousimies - Chants.h

    SHORT CHANTS for the choir of VoicesChoir.h, one or two syllables each, over by
    themselves a moment later: 48 beginnings of Latin words (Resu, Domi, Incar, Lumi ...)
    and 48 words of a language of our own (Torrak, Vihkar, Sielva ...). And five vowels
    without a word (Ah, Eh, Ee, Oh, Oo), which are held for as long as the key is.

    A letter of "Starts with" is one consonant in front of a vowel. A chant is a row
    of sounds, and most of its consonants stand between two vowels or at the end. So
    there are four things here:

      Sound, SoundShape: what the tongue, the lips, the nose and the folds do for each
          consonant, and how long it takes them at the start of a chant, between two
          sounds and at the end of it.
      kChants: the chants and the sounds they are made of, as they are sung in church:
          pure vowels, a rolled R, C before E and I as "ch", GN as "ny", X as "ks", QU
          as "kw", no H.
      ChantVerse: up to eight of them, of which every key sings the next one.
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

/** What a chant is made of: the vowels (in the order of ChantShapes.h; Oo is the O with a tilde of Estonian), then the consonants. Ie and Uo are the first
    halves of two double vowels of Finnish: a real I or U, and the E or O behind it is sung. Vv is the V of Finnish, which is next to a vowel itself. */
enum class Sound : unsigned char { A, E, I, O, U, Ae, Oe, Ue, Oo, D, B, G, T, K, P, S, M, N, L, W, Y, R, V, F, Ng, Ny, Ch, H, Sh, Rr, Tt, Kk, Pp, Ss, Kh, Ie, Uo, Vv, count };
constexpr bool isVowel (Sound s) noexcept { return s <= Sound::Oo; }
constexpr int  kNumChantVowels = (int) Sound::D;
constexpr bool isLong (Sound s) noexcept { return s >= Sound::Rr && s <= Sound::Ss; }

/** What lungs, folds and mouth do for a consonant. */
struct SoundShape
{
    float first, between, last;     // how long it takes: at the start of a chant, after another sound, at the end (seconds)
    int   limb;                     // what comes down in the mouth: 0 the lips, 1 the tip of the tongue, 2 its back, -1 nothing
    float room, least, where;       // how hard it is pressed on (cm2 under nothing: so it hits and lets go at full speed; over nothing: it never gets there), how much room is left when it touches (cm2), and how far behind the lips (cm)
    float nose;                     // how wide the way to the nose stands open (cm2)
    float folds;                    // how far the vocal folds go apart: 0 they meet (a voice) .. 1 as for a breath
    float bite, hissHz, hissQ;      // what breath that is pressed through it sounds like where it begins: how loud, where, how broad
    float air;                      // > 0: a puff, and so long after it the voice is back
    float shuts, opens;             // how quickly it comes down and lets go (time constants it passes twice: it has weight)
    float dip;                      // how far the pitch gives way (cents)
    float sings;                    // between two vowels a voice sings on through it: so much room is left there for that (cm2; 0: it shuts as it does anywhere)
};

inline constexpr float kFoldsApart = 0.2f;              // further apart than that they do not swing
inline constexpr SoundShape kSounds[(size_t) Sound::count - kNumChantVowels] = {
    // first   between last    limb room   least  where nose   folds  bite   Hz       Q     air     shuts    opens   dip    sings
    { 0.036f, 0.046f, 0.055f,  1, -1.2f, 0.00f, 1.5f, 0.0f, 0.00f, 3.00f, 3000.0f, 0.5f, 0.000f, 0.0050f, 0.0130f, 15.0f, 0.20f },    // D
    { 0.036f, 0.050f, 0.055f,  0, -1.4f, 0.00f, 0.0f, 0.0f, 0.00f, 1.15f, 1200.0f, 0.6f, 0.000f, 0.0055f, 0.0130f, 50.0f, 0.25f },    // B
    { 0.036f, 0.046f, 0.055f,  2, -1.2f, 0.00f, 5.8f, 0.0f, 0.00f, 1.90f, 2000.0f, 0.8f, 0.000f, 0.0070f, 0.0180f, 40.0f, 0.20f },    // G
    { 0.004f, 0.056f, 0.060f,  1, -1.4f, 0.00f, 1.5f, 0.0f, 0.30f, 3.40f, 3200.0f, 0.5f, 0.012f, 0.0045f, 0.0120f,  0.0f, 0.00f },    // T
    { 0.004f, 0.056f, 0.065f,  2, -1.4f, 0.00f, 5.8f, 0.0f, 0.30f, 1.30f, 2200.0f, 0.8f, 0.020f, 0.0060f, 0.0160f,  0.0f, 0.00f },    // K (where the tongue touches is up to the vowel that follows, see ChantPlan::touches)
    { 0.004f, 0.058f, 0.060f,  0, -1.6f, 0.00f, 0.0f, 0.0f, 0.30f, 0.70f, 1200.0f, 0.6f, 0.010f, 0.0050f, 0.0110f,  0.0f, 0.00f },    // P
    { 0.064f, 0.080f, 0.105f,  1, -0.3f, 0.09f, 1.9f, 0.0f, 0.85f, 4.00f, 7000.0f, 2.4f, 0.000f, 0.0065f, 0.0110f,  0.0f, 0.00f },    // S
    { 0.056f, 0.090f, 0.090f,  0, -1.4f, 0.00f, 0.0f, 1.0f, 0.00f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0055f, 0.0180f, 20.0f, 0.00f },    // M
    { 0.054f, 0.075f, 0.095f,  1, -1.2f, 0.00f, 1.5f, 1.4f, 0.00f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0055f, 0.0180f, 25.0f, 0.00f },    // N
    { 0.052f, 0.060f, 0.090f,  1, -0.4f, 0.13f, 1.7f, 0.0f, 0.00f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0060f, 0.0120f, 40.0f, 0.32f },    // L
    { 0.042f, 0.054f, 0.065f,  0, 0.25f, 0.00f, 0.0f, 0.0f, 0.00f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0130f, 0.0170f, 10.0f, 0.00f },    // W
    { 0.040f, 0.050f, 0.065f,  2, 0.22f, 0.00f, 4.2f, 0.0f, 0.00f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0120f, 0.0170f, 15.0f, 0.00f },    // Y
    { 0.060f, 0.036f, 0.070f,  1, -0.6f, 0.00f, 1.5f, 0.0f, 0.00f, 0.48f, 2500.0f, 0.7f, 0.000f, 0.0033f, 0.0045f, 40.0f, 0.05f },    // R, rolled: see ChantPlan::taps
    { 0.046f, 0.056f, 0.080f,  0, -0.3f, 0.12f, 0.6f, 0.0f, 0.07f, 2.30f, 5000.0f, 0.3f, 0.000f, 0.0065f, 0.0110f, 40.0f, 0.16f },    // V
    { 0.060f, 0.074f, 0.095f,  0, -0.3f, 0.08f, 0.6f, 0.0f, 0.85f, 2.10f, 6000.0f, 0.3f, 0.000f, 0.0065f, 0.0110f,  0.0f, 0.00f },    // F
    { 0.046f, 0.056f, 0.080f,  2, -1.2f, 0.00f, 5.8f, 1.4f, 0.00f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0070f, 0.0170f, 20.0f, 0.00f },    // Ng, the N before a K
    { 0.052f, 0.072f, 0.090f,  2, -1.2f, 0.00f, 3.8f, 1.4f, 0.00f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0080f, 0.0190f, 25.0f, 0.00f },    // Ny
    { 0.058f, 0.092f, 0.110f,  1, -0.5f, 0.10f, 2.6f, 0.0f, 0.75f, 5.50f, 3400.0f, 1.2f, 0.000f, 0.0055f, 0.0120f,  0.0f, 0.00f },    // Ch: a T that opens into a Sh
    { 0.050f, 0.066f, 0.080f, -1,  6.0f, 0.00f, 0.0f, 0.0f, 0.80f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0100f, 0.0100f,  0.0f, 0.00f },    // H
    { 0.064f, 0.084f, 0.110f,  1, -0.4f, 0.11f, 2.6f, 0.0f, 0.85f, 5.50f, 3000.0f, 1.2f, 0.000f, 0.0070f, 0.0120f,  0.0f, 0.00f },    // Sh
    { 0.098f, 0.148f, 0.120f,  1, -0.7f, 0.00f, 1.5f, 0.0f, 0.00f, 0.66f, 2500.0f, 0.7f, 0.000f, 0.0033f, 0.0045f, 40.0f, 0.03f },    // Rr, rolled for longer
    { 0.004f, 0.128f, 0.090f,  1, -1.6f, 0.00f, 1.5f, 0.0f, 0.28f, 3.80f, 3400.0f, 0.5f, 0.012f, 0.0045f, 0.0110f,  0.0f, 0.00f },    // Tt, Kk, Pp: the breath is held behind them for longer, and it breaks out harder
    { 0.004f, 0.128f, 0.095f,  2, -1.6f, 0.00f, 5.8f, 0.0f, 0.28f, 1.50f, 2200.0f, 0.8f, 0.015f, 0.0060f, 0.0145f,  0.0f, 0.00f },    // Kk
    { 0.004f, 0.128f, 0.090f,  0, -1.8f, 0.00f, 0.0f, 0.0f, 0.28f, 0.80f, 1200.0f, 0.6f, 0.010f, 0.0050f, 0.0100f,  0.0f, 0.00f },    // Pp
    { 0.090f, 0.140f, 0.150f,  1, -0.3f, 0.09f, 1.9f, 0.0f, 0.85f, 4.00f, 7000.0f, 2.4f, 0.000f, 0.0065f, 0.0110f,  0.0f, 0.00f },    // Ss
    { 0.060f, 0.070f, 0.090f,  2, -0.4f, 0.13f, 5.8f, 0.0f, 0.75f, 1.00f, 1900.0f, 0.4f, 0.000f, 0.0075f, 0.0130f,  0.0f, 0.00f },    // Kh: the H before a K or a T, rough, with the back of the tongue nearly where a K touches
    { 0.000f, 0.000f, 0.000f, -1,  6.0f, 0.00f, 0.0f, 0.0f, 0.00f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0100f, 0.0100f,  0.0f, 0.00f },    // Ie, Uo: no consonants, but what a vowel begins as (see ChantPlan::half)
    { 0.000f, 0.000f, 0.000f, -1,  6.0f, 0.00f, 0.0f, 0.0f, 0.00f, 0.00f, 1000.0f, 1.0f, 0.000f, 0.0100f, 0.0100f,  0.0f, 0.00f },
    { 0.046f, 0.056f, 0.080f,  0, 0.30f, 0.00f, 0.6f, 0.0f, 0.00f, 0.35f, 5000.0f, 0.3f, 0.000f, 0.0085f, 0.0140f, 20.0f, 0.00f },    // Vv: lips and teeth come near each other, and there is hardly a hiss
};
constexpr const SoundShape& shapeOf (Sound s) noexcept { return kSounds[(size_t) s - (size_t) kNumChantVowels]; }
/** The folds go on swinging behind it. (For a T, a K or a P they part, if only a little, and for an S they stand wide apart.) */
inline bool isVoiced (Sound s) noexcept { return isVowel (s) || shapeOf (s).folds < kFoldsApart; }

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
    // Elvish: a language of our own that nobody speaks, spoken as a Finn would: every R is rolled, T and K are dry, and twice as long where they are
    // written twice, an H before them is rough and has the colour of the vowel before it, V is next to a vowel, IE and UO begin with a real I and U, the
    // first syllable leads, and A, O and U never stand in one word with Ä, Ö and Y (vowel harmony). TS and SK come from Estonian and Sámi.
    { "Torrak", "to-Rak", 3, "thunder" }, { "Vihkar", "ViH-kar", 3, "oath" }, { "Skarro", "ska-Ro", 4, "cliff" }, { "Rekkor", "re-Kor", 3, "stone" },
    { "Tahkur", "taH-kur", 3, "wolf" }, { "Murrok", "mu-Rok", 3, "mountain" }, { "Verrak", "Ve-Rak", 3, "blood" }, { "Kettor", "ke-Tor", 3, "ember" },
    { "Raskor", "ras-kor", 3, "iron" }, { "Tsarrik", "tsa-Rik", 4, "crown" }, { "Jahkur", "yaH-kur", 3, "hunter" }, { "Sörräk", "sq-Rxk", 3, "ash" },
    { "Hurrok", "hu-Rok", 3, "storm" }, { "Körryn", "kq-Rzn", 3, "hail" }, { "Nahkor", "naH-kor", 3, "armour" }, { "Äkkär", "x-Kxr", 2, "anger" },
    { "Iskor", "is-kor", 2, "strike" }, { "Uhkor", "uH-kor", 2, "threat" }, { "Tyrrek", "tz-Rek", 3, "tower" }, { "Hörkän", "hqr-kxn", 3, "owl" },
    { "Kauhtor", "kawH-tor", 4, "dread" }, { "Särrök", "sx-Rqk", 3, "shard" }, { "Louhkan", "lowH-kan", 4, "rock" }, { "Drohkan", "droH-kan", 4, "dragon" },
    { "Sielva", "sIel-Va", 4, "clear" }, { "Aurrin", "aw-Rin", 3, "sun" }, { "Nievra", "nIe-Vra", 3, "snow" }, { "Näirö", "nxy-rq", 3, "mist" },
    { "Yllen", "z-len", 2, "sky" }, { "Väirel", "Vxy-rel", 3, "river" }, { "Söinä", "sqy-nx", 3, "song" }, { "Meiru", "mey-ru", 3, "sea" },
    { "Vierno", "VIer-no", 4, "road" }, { "Kaivre", "kay-Vre", 3, "spring" }, { "Öirin", "qy-rin", 2, "night" }, { "Tuivor", "tuy-Vor", 3, "hope" },
    { "Rahk", "raHk", 0, "frost" }, { "Korr", "koR", 0, "horn" }, { "Ruohk", "rUoHk", 0, "reed" }, { "Veihk", "VeyHk", 0, "brother" },
    { "Tsirr", "tsiR", 0, "spark" }, { "Murr", "muR", 0, "earth" }, { "Rökk", "rqK", 0, "roar" }, { "Nesk", "nesk", 0, "nettle" },
    { "Hyrr", "hzR", 0, "whirl" }, { "Järk", "yxrk", 0, "mind" }, { "Šarr", "XaR", 0, "blade" }, { "Čahk", "CaHk", 0, "ice" },
    // No word at all, but a voice on one vowel, for as long as the key is held: what singers warm up on, and what shows their
    // throats and registers best. (The word beside each of them says how the vowel sounds.)
    { "Ah", "a", 0, "as in father" }, { "Eh", "e", 0, "as in bed" }, { "Ee", "i", 0, "as in see" }, { "Oh", "o", 0, "as in more" }, { "Oo", "u", 0, "as in moon" },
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
inline constexpr ChantKind kChantKinds[] = { { "Creed", 0 }, { "Triumph", 4 }, { "Light", 12 }, { "Dark", 20 }, { "Calm", 28 }, { "One syllable", 36 },
                                             { "Elvish, hard", 48 }, { "Elvish, bright", 72 }, { "Elvish, one syllable", 84 }, { "Held vowels", 96 } };

/** Verses that are ready to be sung, for the window's menu: the Latin ones follow the parts of a Mass, word by word; then the Elvish
    ones, and what they tell of. The words are chosen, not stored: a sound keeps the chants, not the verse. */
struct ReadyVerse { const char* name; const char* words; };
inline constexpr ReadyVerse kReadyVerses[] = {
    { "Kyrie", "Kyri Domi Mise Salve Libe Cor Pace Amen" },
    { "Gloria", "Glori Caeli Pace Lauda Bene Magni Regna Amen" },
    { "Credo", "Credo Omni Caeli Domi Lumi Incar Resu Amen" },
    { "Sanctus", "Sanctu Domi Caeli Glori Hosa Bene Alle Amen" },
    { "Agnus Dei", "Agnu Mise Dona Pace Lux Aeter Salve Amen" },
    { "Requiem", "Requi Aeter Dona Domi Lux Lumi Libe Amen" },
    { "Dies irae", "Dies Irae Lacri Mors Tene Crux Libe Requi" },
    { "Short words", "Rex Lux Crux Nox Vox Cor Sol Pax" },
    { "The storm", "Torrak Vihkar Hurrok Murrok Tahkur Skarro Rekkor Korr" },
    { "The hunt", "Jahkur Tahkur Vihkar Hörkän Verrak Uhkor Äkkär Rökk" },
    { "The forge", "Raskor Kettor Louhkan Rekkor Iskor Nahkor Särrök Šarr" },
    { "The crown", "Tsarrik Tyrrek Drohkan Kauhtor Vihkar Nahkor Skarro Korr" },
    { "The dawn", "Sielva Aurrin Väirel Söinä Meiru Yllen Tuivor Öirin" },
    { "The snow", "Nievra Näirö Rahk Vierno Sielva Körryn Yllen Čahk" },
    { "The road", "Vierno Kaivre Väirel Meiru Aurrin Söinä Tuivor Nesk" },
    { "Short words", "Rahk Korr Nesk Murr Veihk Tsirr Järk Čahk" },
};
constexpr int kNumReadyVerses = (int) (sizeof (kReadyVerses) / sizeof (kReadyVerses[0])), kElvishVerses = 8;       // (the first Elvish one)

/** Sixteen words that belong together, for an arrangement of several voices. The first eight can be sung as a verse and the eighth closes
    it; four more answer them; and the last four are held vowels, for whoever sings the chords under the words. (The set of vowels has them first.) */
inline constexpr ReadyVerse kReadySets[] = {
    { "A Mass",          "Sanctu Domi Caeli Glori Hosa Bene Alle Amen Kyri Pace Dona Lumi Ah Eh Oh Oo" },
    { "A requiem",       "Requi Aeter Dona Domi Lux Lumi Libe Amen Dies Irae Lacri Morti Ah Eh Oh Oo" },
    { "A feast",         "Glori Lauda Exul Victo Magni Regna Alle Amen Stella Salve Omni Sol Ah Eh Oh Oo" },
    { "The storm",       "Torrak Vihkar Hurrok Murrok Tahkur Skarro Rekkor Korr Raskor Kettor Rökk Murr Ah Eh Oh Oo" },
    { "The hunt",        "Jahkur Tahkur Vihkar Hörkän Verrak Uhkor Äkkär Rökk Särrök Nahkor Järk Veihk Ah Eh Oh Oo" },
    { "The dawn",        "Sielva Aurrin Väirel Söinä Meiru Yllen Tuivor Öirin Nievra Näirö Vierno Kaivre Ah Eh Oh Oo" },
    { "Vowels and Amen", "Ah Eh Ee Oh Oo Ave Alle Amen Dona Pace Lumi Salve Sol Lux Cor Pax" },
};
constexpr int kNumReadySets = (int) (sizeof (kReadySets) / sizeof (kReadySets[0]));

/** The word-th chant of a verse that is written down: its number in the list, from 1 on, or 0 where there is none. */
constexpr int chantIn (const char* words, int word) noexcept
{
    for (; word > 0 && *words != 0; ++words) if (*words == ' ') --word;
    if (*words == 0) return 0;
    for (int i = 0; i < kNumChants; ++i)
    {
        const char *a = words, *b = kChants[i].name;
        while (*b != 0 && *a == *b) { ++a; ++b; }
        if (*b == 0 && (*a == 0 || *a == ' ')) return i + 1;
    }
    return -1;
}
static_assert ([] { for (auto& v : kReadyVerses) for (int i = 0; i < 8; ++i) if (chantIn (v.words, i) < 1) return false; return true; }(), "a verse has a word that is not in the list");
static_assert ([] { for (auto& v : kReadySets) for (int i = 0; i < 16; ++i) if (chantIn (v.words, i) < 1) return false; return true; }(), "a set has a word that is not in the list, or too few");

/** A chant, letter by letter. */
struct ChantWord
{
    static constexpr int kMost = 8;
    Sound sound[kMost] = {};
    int   count = 0, syllables = 1, begins[3] = { 0, 0, 0 };      // begins: the first sound of either syllable, then the end

    static constexpr ChantWord read (const char* text) noexcept
    {
        constexpr const char* letters = "aeiouxqzQdbgtkpsmnlwyrvfNJChXRTKPSHIUV";      // (in the order of Sound)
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
/** It is one of the Elvish words. */
constexpr bool isElvish (int chant) noexcept { return chant > 48 && chant <= 96; }
/** It is only a vowel: that lasts as long as the key, whatever Length says. */
constexpr bool isHeldVowel (int chant) noexcept { return chant > 0 && chant <= kNumChants && kChantWords[(size_t) chant - 1].count == 1; }

//==============================================================================
/** How a word is sung this time: what the hand of the director shows to everybody who sings it (see ChantDirections.h). As it stands
    here it shows nothing at all. */
struct ChantGesture
{
    int   leads = 0;                    // which syllable leads
    float time = 1.0f, lasts = 1.0f;    // how much time the word takes, and how much more of it the last vowel
    float push = 1.0f, accent = 1.0f;   // how hard the lungs press, and how far the syllable that leads stands out
    float swells = 0.0f;                // -1 it falls away from its first moment on .. 1 it grows to its end
    float below = 0.0f;                 // 0 begun straight on the note .. 1 from well below it
    float colour = 0.0f;                // darker (under nothing) or brighter: octaves of the slope of the folds
    float ends = 0.0f;                  // -1 it dies away .. 1 it is cut off
    float bites = 1.0f;                 // how strong its consonants are, against the usual
};

/** What a note is told to chant. */
struct ChantCall
{
    int   chant = 0;           // 1.. : which one (0: none)
    int   syllable = -1;       // one syllable alone, or -1: the whole chant
    float length = 0.75f;      // 0..1: how long a syllable lasts. At the top the last one lasts as long as the key
    float beat = 0.0f;         // seconds from the key to the second vowel, or 0: as it is sung when nobody counts
    float ahead = 0.0f;        // how long the first note of the same chord has been chanting already
    float next = 0.0f;         // seconds from the key to where the next word may be expected, or 0: nobody knows
    float spent = 0.0f;        // 0..1: how much of their breath is sung away already
    float force = 0.8f;        // 0..1: how hard the key was struck
    int   singer = 0;          // who sings it (ChantSingers.h)
    int   place = 0;           // which note of its chord it is: the same people sing the next one in this place
    int   turn = 0;            // in which of the sixteen places the chant stands (for the window)
    int   colour = 0;          // the colour of its note, where every colour has a word of its own
    int   chord = 0;           // the number of its chord: whoever sang before that one may go on to it
    int   sung = 1;            // how many words have been sung without a rest, this one included
    bool  free = false;        // every colour is a part of its own: nobody is hurried on by what the others sing
    bool  inVerse = false, closes = false;     // it is one word of a verse, and the last one
    bool  phraseEnds = false;                  // two to four words are sung on one breath: this is the last of them
    float lasts = 0.0f;        // how long the key will be held, in seconds from then on (0: nobody knows)
    float likely = 0.0f;       // ... and how long it most likely will be, going by the last ones (0: nobody knows)
    bool  goesOn = false;      // whoever plays holds every key until the next one: so does this word, if it can
    bool  joins = false;       // the word before this one is still being sung: it goes over into this one, without a new start
    bool  carries = false;     // and it is the same mouths that go on: what they still have to say of the syllable before comes first
    bool  runs = false;        // it is the vowel of the syllable before that goes on, on another note
    float firm = 0.0f;         // 0..1: how firmly a D, a B or a G shuts the mouth. (In a choir they are only leaned on, and somebody alone who does that says an L)
    float diction = 0.0f;      // 0..1: how plainly somebody alone says a word: longer at a T, a K, a P, an S, and singing on through an M, an N, an L
    static constexpr int kMostLeft = 4;
    Sound left[kMostLeft] = {};
    int   lefts = 0;
    ChantGesture how;          // the hand of the director
};

/** How it is settled which of the chants a key sings. The choice is stored as a number: new ones at the end only. */
enum class WordsBy : int { turn = 0, colour, lowKeys };
inline constexpr const char* kWordsByNames[] = { "In turn", "Note colour", "Low keys" };       // (outside FL Studio a colour is a MIDI channel)
inline constexpr int kNumWordsBy = 3;

/** The chants of a sound, up to sixteen in numbered places. Every key, or every chord, sings the next one; or the colour of a note
    says which, or a low key (see WordsBy). */
struct ChantVerse
{
    static constexpr int kMost = 16;
    static constexpr int kLowKeys = 24;                     // the key that calls for the first of them; the others follow it, and none of them sounds (the lowest note of a bass is well above)
    int word[kMost] = {}, turn[kMost] = {}, count = 0;      // which chants (1..), and which of the places each of them has
    void add (int chant, int place) noexcept
    {
        if (chant < 1 || chant > kNumChants || count >= kMost) return;
        word[count] = chant;
        turn[count++] = place;
    }
    int syllables (int which) const noexcept { return kChantWords[(size_t) word[which] - 1].syllables; }
    /** Which of them stands in that place. Where there is none it is the first one: no note is silent for want of a word. */
    int in (int place) const noexcept
    {
        for (int i = 0; i < count; ++i) if (turn[i] == place) return i;
        return 0;
    }
};

/** What can move in a body that speaks. The first three shut the mouth. */
enum class Part : unsigned char { lips = 0, tip, back, nose, tongue, folds, lungs, note };

/** One of them sets out for somewhere. It has weight: it gets there in its own time. */
struct Gesture
{
    float at = 0.0f;                              // seconds after the key (see ChantPlan::moment)
    /** Where to. Lips, tip and back: how far they are from where they touch (cm2, under nothing: pressed on). Nose: how wide the way
        to it is (cm2). Tongue: which of the two vowels it says. Folds: how far they are apart. Lungs: how hard they press.
        Note: how far the pitch gives way (cents). */
    float to = 0.0f;
    float by = 0.01f;                             // how quickly: a time constant, passed twice
    float least = 0.0f, where = 1.5f;             // lips, tip and back: how much room is left when they touch (cm2), how far behind the lips that is (cm)
    float bite = 0.0f, hz = 1000.0f, q = 1.0f;    // and what breath sounds like that is pressed through there
    Part  part = Part::lungs;
    unsigned char clock = 0;                      // whose clock it follows, see ChantPlan::Apart
    unsigned char aside = 0;                      // note: how far beside it a voice goes, see ChantPlan::Aside
    bool  ends = false;                           // lungs: that was the last breath
    bool  rests = false;                          // lungs: they only rest, for an eyeblink
};

/** A chant with a time for everything. */
class ChantPlan
{
public:
    static constexpr int kMost = 96;
    /** What the singers of a group do not do in the same moment. */
    enum Apart : unsigned char { opening = 0, firstVowel, middle, secondVowel, ending, drawing, numApart };
    /** When a voice is not on its note: as it comes in, between two syllables, as it lets go. */
    enum Aside : unsigned char { onNote = 0, comingIn, onTheWay, lettingGo, numAside };

    static constexpr float kFirstVowel = 0.075f, kFirstVowelMore = 0.012f;      // so long the consonant before the first vowel takes at most, and so much longer each further one
    /** How long the first of two vowels lasts when nobody counts, against the usual: where its syllable leads it is broad, where it is
        on its way to the one that leads it is light, and in both cases shorter where the syllable closes with a consonant, which takes
        its share of the time. So a heavy syllable is longer than a light one, and no two words have the same rhythm. */
    static constexpr float kLeads = 1.55f, kLeadsShut = 1.25f, kLight = 1.0f, kLightShut = 0.85f;
    static constexpr float kLastLeads = 1.45f, kLastLight = 0.95f, kOnly = 1.2f;       // and the last vowel: where it leads, where it lets go, and where there is no other
    static constexpr float kStandsBack = 0.035f, kLetsGoOf = 0.015f;                    // the push under a first syllable that does not lead gives way by so much, and under a second one, over kSecond
    static constexpr float kQuickest = 0.130f;              // nobody speaks two syllables faster than that
    static constexpr float kLeast = 0.060f;                 // so much of a vowel is always left
    /** The breath under a syllable. Trained singers do not strike a tone and let it fall: the belly pushes for every syllable, the
        push grows as long as the vowel lasts, and then it lets go at once. (Recorded choristers: the middle of a voice takes 40 to
        80 ms behind a consonant until it is all there, and after 100 ms it is still a little darker than later on.) */
    static constexpr float kOpensAtEnd = 0.14f;            // so far the folds go apart as a voice ends: any further, and it ends in a sigh
    static constexpr float kSoftlyBy = 0.035f;             // a word that begins with a vowel: the lungs begin to press this slowly (seconds)
    static constexpr float kBegins = 0.78f, kThere = 0.93f, kGrows = 1.07f, kGrowsBy = 0.30f;    // how hard the lungs press as a vowel begins, once it is there, and what they are on their way to for as long as it lasts, and how quickly (time constant, for each second of it)
    static constexpr float kComes = 0.18f, kComesLeast = 0.008f, kComesMost = 0.022f;            // how quickly it is there (the same, and between which bounds)
    static constexpr float kBetween = 0.78f;                // one breath carries the whole word: so much of the push is left behind the consonants between
    static constexpr float kSecond = 0.94f, kSecondElvish = 0.85f;      // the second syllable is lighter, and in Elvish, where the first one leads every word as it does in Finnish, by more
    static constexpr float kSinks = 0.70f, kSinksFor = 0.3f;                                     // a last vowel is not cut off: for so much of it the push dies away, down to this, and the voice gets darker before it gets softer
    /** Breath comes from the lungs. When a word is out they fall back; then they widen, with the folds wide apart, and air goes in, until
        shortly before the next word. (Sixteen recorded choristers in 250 pauses: they draw for four to five tenths of a second,
        40 to 50 dB under their singing, and hold it for the last two tenths before they sing.) A key cannot be known in advance,
        but whoever plays in time can be breathed with. Where there is no time for it between two words nobody breathes; and when
        nobody knows what comes, only whoever has come to the end of a phrase. Who of a choir breathes is up to ChoirNote::breathes. */
    static constexpr float kDraws = 0.42f, kDrawsLeast = 0.26f, kHolds = 0.20f;                  // how long that takes, at least, and how long it is held (seconds)
    static constexpr float kRests = 0.30f, kRestsLeast = 0.10f;                                  // so long after a word when nobody knows what comes, and at least
    static constexpr float kPulls = 0.8f, kRushes = 2.6f;                                                         // how hard the lungs pull
    /** Whoever knows when the next word is due sings this one in time for it: the vowels give way, down to so much of them, and the
        word is out this long before (seconds). A word that is still not out by then is sung to its end all the same. */
    static constexpr float kTightest = 0.5f, kOutBefore = 0.03f;
    /** A line without gaps: where whoever plays holds each key until the next one, the vowels last until then, by so many times what they
        have by themselves. One word that is sung again and again does so where not much is missing, and so do short ones (see Length).
        A verse sings on: its last vowels last for as long as they can, and where nobody knows what comes, as long as the key is held.
        A first vowel that leads has its share of that, one that does not has less. At the end of a phrase so many seconds are left for
        the breath. The word that follows begins with so much of the push: the breath is there already. */
    static constexpr float kFills = 1.0f, kFillsMore = 5.0f, kUsual = 0.75f, kShort = 0.60f, kFromShort = 0.20f, kBreathHas = 0.56f, kFirstHas = 0.55f, kLightHas = 0.25f, kGoesOver = 0.02f, kCarries = 0.92f;
    /** Where the same mouths sing both: the lips or the tongue are there so long after the key, and the vowel begins; every further consonant on the
        way takes so much longer; and from vowel to vowel it is as long as this, with a new push of the breath behind it (seconds). */
    static constexpr float kReaches = 0.030f, kGoesOverAll = 0.082f, kGoesOverMore = 0.022f, kVowelToVowel = 0.050f, kNewVowel = 0.80f;
    static constexpr float kCloses = 0.034f;                // so long after its key the mouth of the word before is shut for the next consonant
    static constexpr float kLastSinks = 0.86f;              // the push under the last word of a verse dies away further
    static constexpr float kFoldsMeet = 0.026f;             // so long the folds take to meet
    static constexpr float kVoiceGrows = 0.008f;            // and so long after that there is a voice again
    static constexpr float kFoldsPart = 0.014f, kFoldsPartBy = 0.0085f;             // so long before the mouth is shut for a T or an S the folds set out to part, and how quickly, where nothing goes over into it
    /** One breath, one line: a syllable goes over into the next one. Before a T or an S the vowel closes: for so long the breath eases, so slowly
        and so far, and the folds part. Through an M, an L or a B it goes on, with next to all of the push. The tongue sets out for the next vowel so
        long before the mouth shuts, and takes this time constant for it. And lips and tongue come down and let go that much more slowly than in
        speech, and a T with less of a burst. A hard word has less of all this, and one with strong consonants so much less. (Fitted to sixteen recorded choristers.) */
    static constexpr float kEasesFor = 0.080f, kEasesBy = 0.032f, kEasesTo = 0.45f, kPartsFor = 0.035f, kPartsBy = 0.014f;
    /** The eyeblink between two syllables: with every consonant the breath rests, so far and so quickly, and the voice sinks before the mouth is
        shut and grows again as it opens. Inside a word it rests less, and sets out for it so long before. */
    static constexpr float kBlinks = 0.35f, kBlinksInside = 0.55f, kBlinksBy = 0.012f, kBlinksFor = 0.030f, kWakes = 0.045f;
    static constexpr float kSingsOn = 0.93f, kTurns = 0.030f, kTurnsBy = 0.024f, kShutsGently = 1.8f, kOpensGently = 2.0f, kLetsGoSoftly = 0.6f, kHardens = 2.0f;
    static constexpr float kGivesWay = 1.8f;                // how much further the pitch gives way between two vowels than at the beginning of a word
    static constexpr float kHalfHas = 0.085f, kHalfMost = 0.4f, kHalfBy = 0.018f;      // IE and UO: so long after the voice sets in the mouth leaves the I or the U, or after so much of a short vowel, and so quickly it goes over to the E or the O
    static constexpr float kDry = 0.6f, kDryFolds = 0.75f, kAtTheTeeth = 0.8f;  // the T, K and P of Elvish: so much of the puff behind them, and so far the folds part for them, against the usual; and the T so much nearer to the teeth
    static constexpr float kDryTicks = 0.6f;                // so much of its burst a dry T or K has at the start of a word
    static constexpr float kNoseOpens = 0.045f, kNoseShuts = 0.012f;    // so long before an M the way to the nose opens, and so long before the lips let go it begins to shut
    /** The R is rolled, as classical singers roll it and as every R in Finnish is: the tongue lies loosely behind the teeth, the stream of breath makes it
        flutter, and the voice goes on behind it. Twice between two vowels, three times beside another consonant and at either end of a word, and a long
        one four or five times; less often where there is no time for that. (Recorded choristers: three to five taps, 42 ms apart, 16 ms long, 8 to 16 dB
        deep.) From one tap to the next; how quickly they follow each other at most; how far one comes sooner or later than that; how long the tongue
        stays; how far it goes back between two of them (cm2), and how quickly. */
    static constexpr float kFlutter = 0.042f, kFlutterLeast = 0.035f, kFlutters = 0.10f, kTapStays = 0.020f, kTapRoom = 1.2f, kTapOpens = 0.003f, kTapClears = 0.008f, kFirstFlutter = 0.037f, kRollLoosens = 0.03f;
    static constexpr float kRollWaits = 0.038f, kRollWaitsVoiced = 0.022f, kWaitsLeast = 0.75f, kWaitsMost = 0.4f, kWaitsBreath = 0.035f;    // behind a T or a K the first tap comes so much later: where time is short at least so much of that, and never more than so much of the whole R
    // An R at the start of a word: the tongue lies on the ridge when the key comes, and so soon the breath pushes it off. That is its first tap. So long the voice takes to come up
    // behind it before the tongue taps again; so long that last tap stays before a vowel; so hard the lungs press from the start; and so quickly a D lets go into a roll.
    static constexpr float kPushedOff = 0.008f, kVoiceUp = 0.040f, kFirstStays = 0.017f, kRollsOn = 0.93f, kLetsGoInto = 0.006f;
    static constexpr float kRollEases = 0.022f, kRollEasesBy = 0.014f;       // so long before a T or a K that follows a roll the breath lets go, and so quickly
    static constexpr int   kMostTaps = 6;
    /** The time for that comes from the vowel before, down to so much of it (seconds). Where there is none the vowel behind may come later by so much; where one syllable goes over
        into the next with an R, the first tap is there so soon after the key; and what stands beside the R is spoken more quickly, down to so much of its time, before that has less than two taps.
        And where the next word comes after kFast seconds or sooner, the vowel behind the first R of this one does not wait for a third tap. */
    static constexpr float kRollDies = 0.060f, kRollLeaves = 0.075f, kRollMore = 0.020f, kRollFirst = 0.027f, kRollsSooner = 0.012f, kGivesTime = 0.62f, kOrdinary = 0.050f, kFast = 0.4f;
    static constexpr float kSetsOut = 0.12f;                // so long before a second syllable begins nothing is on its way to it yet
    static constexpr float kNever = 1.0e9f;

    /** How long a syllable's vowel lasts, in seconds: 75 to 185 ms over most of the knob, then longer. */
    static float vowelSeconds (float length) noexcept
    {
        const float x = clampf (length, 0.0f, 1.0f);
        return x <= 0.7f ? 0.075f + x * (0.11f / 0.7f) : 0.185f * std::exp2 ((x - 0.7f) * (2.0f / 0.3f));
    }
    /** That of the first of two vowels: it does not go all the way with the last one. */
    static float firstSeconds (float length) noexcept { return length <= 0.7f ? vowelSeconds (length) : 0.185f * std::exp2 ((std::min (length, 1.0f) - 0.7f) * (0.35f / 0.3f)); }
    /** Length at its top: the last syllable lasts as long as the key. */
    static bool lastsWithKey (float length) noexcept { return length >= 0.995f; }

    int   size() const noexcept                       { return count; }
    const Gesture& operator[] (int g) const noexcept  { return row[(size_t) g]; }
    /** When this gesture comes: what follows a vowel that lasts as long as the key waits for the key. */
    float moment (int g) const noexcept               { return row[(size_t) g].at + (g >= heldFrom ? keyUp : 0.0f); }
    int   vowel (int which) const noexcept            { return which == kHalf ? halfIs : vowels[which]; }
    /** The first vowel begins as another one, as in the IE and the UO of Finnish: as which, or -1 where it does not. The tongue stands at -1 for it. */
    int   half() const noexcept                       { return halfIs; }
    static constexpr int kHalf = 2;                         // (vowel (kHalf))
    /** The time from which on nothing is to be heard any more; and when the word was out. */
    float over() const noexcept                       { return holds() ? kNever : overAt + (heldFrom < kMost ? keyUp : 0.0f); }
    float wordOver() const noexcept                   { return holds() ? kNever : outAt + (heldFrom < kMost ? keyUp : 0.0f); }
    /** The first of the things that are done when the last vowel ends. */
    int   endFrom() const noexcept                    { return heldFrom; }
    /** What stands behind the last vowel: whoever goes on to the next syllable says it on the way. */
    int   behindIt (Sound (&sounds)[ChantCall::kMostLeft]) const noexcept { std::copy (tail, tail + tails, sounds); return tails; }
    /** From this gesture on it is the breath for the next word; and they do without it. */
    int   breathFrom() const noexcept                 { return drawsFrom; }
    void  noBreath() noexcept                         { count = std::min (count, drawsFrom); overAt = outAt; }
    /** It is one syllable of the word. */
    bool  isAlone() const noexcept                    { return alone >= 0; }
    /** The same mouths are about to sing the next syllable: this one ends here, whatever was still to come. */
    void  endNow (float at) noexcept
    {
        count = since = 0; bent = false;
        heldFrom = drawsFrom = kMost;
        keyUp = kNever;
        waitsForKey = false;
        breathe (at, kLetsGo, ending, 0.010f, true);
        fold (at + 0.02f, 0.24f, ending, 0.020f);
        outAt = overAt = at + kFades;
    }
    /** It is on its last vowel, or has only just begun to let it go: the same people can go on to another word from here. (With what
        follows that vowel they are not done until they have spoken it.) */
    bool  canGoOn (float at) const noexcept           { return heldFrom < kMost && at >= lastVowelAt + kLeast && at <= keyUp + (endsOnVowel ? 0.06f : 0.0f); }
    /** The next word is there while this one can still go on to it. The same people sing both: there is no end and no new start, the
        mouth goes straight on to what the next one begins with. (What follows this vowel is still spoken.) False if there is nothing
        to go on from. */
    bool  goesInto (float at, const ChantCall& next) noexcept
    {
        if (heldFrom >= kMost || at < lastVowelAt + kLeast || at > keyUp + 0.06f) return false;
        noBreath();
        if (! endsOnVowel)
        {
            if (at > keyUp) return false;
            keyUp = at;
            return true;
        }
        const auto& w = kChantWords[(size_t) std::clamp (next.chant - 1, 0, kNumChants - 1)];
        const auto  first = w.sound[next.syllable >= 0 ? w.begins[next.syllable % w.syllables] : 0];
        count = since = heldFrom; bent = false;
        keyUp = at;
        for (auto& x : room) x = kAway;
        float t = 0.0f;
        if (! isVowel (first))
        {
            const auto& s = shapeOf (first);
            t = kCloses;
            if (s.limb >= 0) shut (s.limb, t, s.room, s.shuts, ending).least = std::max (0.0f, s.least);
            if (! isVoiced (first)) fold (t - kFoldsPart, s.folds, ending);
        }
        breathe (t, kLetsGo, ending, 0.016f, true);
        fold (t + 0.02f, 0.24f, ending, 0.02f);
        outAt = overAt = t + kFades;
        return true;
    }
    bool  holds() const noexcept                      { return heldFrom < kMost && keyUp >= kNever; }
    /** The last vowel goes on because the key is held, or will. */
    bool  waits (float at) const noexcept             { return heldFrom < kMost && waitsForKey && at < keyUp; }
    /** The key is up: a syllable that lasted as long as it did comes to its end, and one that waited for the next word to the end it has by itself.
        And where it comes sooner than anybody thought, what was added to the first vowel is not sung any more: the rest of the word follows now. */
    bool  letGo (float at) noexcept
    {
        const float was = keyUp, sets = secondFrom - kSetsOut, sooner = heldFrom < kMost ? std::min (stretched, sets - at) : 0.0f;
        if (sooner > 0.0f)
        {
            for (int g = 0; g < heldFrom; ++g) if (row[(size_t) g].at >= sets) row[(size_t) g].at -= sooner;
            for (float* x : { &secondFrom, &vowelAt[1], &lastVowelAt, &byItself }) *x -= sooner;
            if (! holds()) keyUp -= sooner;
            stretched = 0.0f;
        }
        if (heldFrom < kMost && at < keyUp) keyUp = std::min (keyUp, std::max (at, holds() ? lastVowelAt + kLeast : byItself));
        return keyUp != was;
    }
    float firstVowelAt() const noexcept               { return vowelAt[0]; }
    float secondVowelAt() const noexcept              { return vowelAt[1]; }
    /** How quickly the jaw opens for a vowel (a time constant it passes twice): it has less time to do so in a short one. */
    float jawOpensBy() const noexcept                 { return jawBy; }
    /** The word begins with a rolled R: breath and voice are there for it at once. */
    bool  stopsFirmly() const noexcept                { return firm > 0.0f; }
    bool  rollsIn() const noexcept                    { return rollsFirst; }
    /** Which syllable is being spoken: 0 or 1 (or the one that is sung alone), -1 when it is over. */
    int   syllableAt (float at) const noexcept        { return at >= wordOver() - kFades ? -1 : alone >= 0 ? alone : at >= secondFrom ? 1 : 0; }

    /** Puts a time to everything. takesTime: how much of it they give a word, against the usual. random (): -1..1, another one at every call. */
    template <typename Draw> void make (const ChantCall& call, float takesTime, Draw&& random) noexcept
    {
        const auto& w = kChantWords[(size_t) std::clamp (call.chant - 1, 0, kNumChants - 1)];
        alone = call.syllable >= 0 ? call.syllable % w.syllables : -1;
        const int from = alone >= 0 ? w.begins[alone] : 0, to = alone >= 0 ? w.begins[alone + 1] : w.count;
        count = since = 0; bent = false;
        heldFrom = kMost;
        keyUp = secondFrom = kNever;
        stretched = 0.0f;
        for (auto& x : room) x = kAway;
        for (auto& x : flutters) x = random();

        // Where the vowels are, and what stands before, between and behind them.
        int at[2] = { from, -1 }, found = 0;
        for (int i = from; i < to; ++i) if (isVowel (w.sound[i]) && found < 2) at[found++] = i;
        if (found < 2) at[1] = at[0];
        for (int v = 0; v < 2; ++v) vowels[v] = (int) w.sound[at[v]];
        halfIs = at[0] > from && isHalf (w.sound[at[0] - 1]) ? (int) asVowel (w.sound[at[0] - 1]) : -1;
        const int   opens = halfIs >= 0 ? at[0] - 1 : at[0];       // (where the voice sets in)
        const Sound into = asVowel (w.sound[opens]);

        const auto& how = call.how;
        softly = clampf (1.0f + kHardens * (1.0f - how.bites), 0.2f, 1.3f);
        dry = isElvish (call.chant);
        firm = call.firm;
        diction = call.diction;
        rollsFirst = ! call.carries && opens > from && rolled (w.sound[from]);
        const float lighter = dry ? kSecondElvish : kSecond;
        flows = call.joins || call.carries;
        const bool  leadsLast = alone >= 0 ? alone == how.leads : how.leads == 1;
        const float slowly = takesTime * how.time, quick = 1.0f + 0.5f * (slowly - 1.0f);      // (when there is more time or less, it is the vowels that have it)
        const float first = slowly * firstSeconds (call.length) * (1.0f + 0.02f * random());
        float length = slowly * vowelSeconds (call.length) * how.lasts * (1.0f + 0.02f * random());
        const auto  sound = [&] (int i) { return i < to ? asVowel (w.sound[i]) : Sound::count; };
        tails = 0;
        for (int i = (found == 2 ? at[1] : at[0]) + 1; i < to && tails < ChantCall::kMostLeft; ++i) tail[tails++] = w.sound[i];

        // ---- Before the first vowel: as quickly as it can be spoken ---------------------
        const auto before = [&] (int i) { return i == from ? firstSeconds (w.sound[i], sound (i + 1)) : (rolled (w.sound[i]) ? 1.0f : 0.8f) * seconds (w.sound[i - 1], w.sound[i], sound (i + 1)); };
        float t = 0.0f;
        if (call.carries) t = goOver (call, &w.sound[from], opens - from, into, quick);
        else
        {
            Haste haste;
            for (int i = from; i < opens; ++i) haste.add (i == from ? Sound::count : w.sound[i - 1], w.sound[i], sound (i + 1), before (i));
            haste.fit (kFirstVowel + kFirstVowelMore * (float) std::max (0, opens - from - 1) + (haste.rolls > 0.0f && ! (call.next > 0.0f && call.next < kFast) ? kRollFirst : 0.0f), quick);      // (in fast music it is a short roll)
            breathe (0.0f, call.joins ? kCarries : rollsFirst ? kRollsOn : kBegins, opening, opens > from || call.joins ? 0.014f : kSoftlyBy);      // (a tongue flutters only in a stream of breath)
            say (halfIs >= 0 ? -1 : 0, 0.0f, 0.001f, opening);
            pitch (0.0f, 0.0f, onNote, opening);
            const bool hisses = opens > from && ! isVoiced (w.sound[from]);
            fold (0.0f, hisses ? shapeOf (w.sound[from]).folds : 0.0f, opening);
            for (int i = from; i < opens; ++i)
            {
                const float pace = haste.of (w.sound[i]), d = pace * before (i);
                speak (w.sound[i], t, d, { i == from ? Place::first : Place::between, i == from ? Sound::count : w.sound[i - 1], sound (i + 1), into, pace, opening, firstVowel });
                t += d;
            }
        }
        vowelAt[0] = vowelAt[1] = t;
        if (halfIs >= 0) say (0, t + std::min (kHalfHas, kHalfMost * (found == 2 ? first : length)), kHalfBy, firstVowel);

        // ---- How much time there is until the next word ----------------------------------------
        int last = found == 2 ? at[1] : at[0];
        const int between = last - at[0] - 1;
        Haste wants;                                               // what stands between the vowels
        float apart = 0.0f, behind = 0.0f;                         // from one vowel to the other, and what follows the last one
        if (found == 2)
        {
            float longer = 0.0f;                                   // (what a roll takes more than another consonant it has from the vowel before it)
            for (int i = at[0] + 1; i < at[1]; ++i)
            {
                const float d = seconds (w.sound[i - 1], w.sound[i], sound (i + 1));
                wants.add (w.sound[i - 1], w.sound[i], sound (i + 1), d);
                if (rolled (w.sound[i])) longer += std::max (0.0f, d - kOrdinary);
            }
            const bool shuts = w.begins[1] > at[0] + 1 || (between > 0 && isLong (w.sound[at[0] + 1]));      // (a long consonant closes the syllable before it)
            const float stays = how.leads == 0 ? (shuts ? kLeadsShut : kLeads) : shuts ? kLightShut : kLight;
            apart = call.beat > 0.0f ? std::max (kQuickest, call.beat - kHeardAfter - t) : std::max (kQuickest, quick * wants.all() + std::max (std::min (stays * first, kRollLeaves), stays * first - quick * longer));
        }
        for (int i = last + 1; i < to; ++i) behind += i + 1 == to ? lastSeconds (w.sound[i - 1], w.sound[i]) : seconds (w.sound[i - 1], w.sound[i], sound (i + 1));
        const float weight = found == 2 ? (leadsLast ? kLastLeads : kLastLight) : alone >= 0 ? kOnly * (leadsLast ? 1.1f : 0.9f) : kOnly, usual = apart;
        float fills = 0.0f;
        waitsForKey = lastsWithKey (call.length);
        // (where it is known how long the key will be down, the first vowel has its share of that; and whoever sings a part of its own has said the word by then)
        const float known = found == 2 && call.beat <= 0.0f && call.inVerse ? (call.lasts > 0.0f ? call.lasts : call.likely) : 0.0f, share = how.leads == 0 ? kFirstHas : kLightHas;
        if (waitsForKey && known > 0.0f)
        {
            const float gives = weight * slowly * vowelSeconds (kUsual) + apart, left = known - t - behind;
            if (left >= gives) apart += share * std::min (left - gives, (kFills + kFillsMore) * gives);
            else if (call.free) apart = std::max (kQuickest, clampf (left / gives, kTightest, 1.0f) * apart);
        }
        if (! waitsForKey)
        {
            const float gives = weight * length + (call.beat > 0.0f ? 0.0f : apart), stays = t + behind + (call.beat > 0.0f ? apart : 0.0f);
            const float lasting = call.inVerse ? clampf ((call.length - kShort) * (1.0f / kFromShort), 0.0f, 1.0f) : 0.0f, most = (kFills + kFillsMore * lasting) * gives;
            float spare = kNever;
            if (call.next > 0.0f)
            {
                const float left = call.next - (call.goesOn ? 0.0f : kOutBefore) - stays, tight = clampf (left / gives, kTightest, 1.0f);
                length *= tight;
                if (found == 2 && call.beat <= 0.0f) apart = std::max (kQuickest, tight * apart);
                spare = left - gives - (call.phraseEnds ? kBreathHas : 0.0f);
            }
            if (call.goesOn && spare > 0.0f && (spare < most || lasting > 0.0f))
            {
                const float more = std::min (spare, most), ofFirst = found == 2 && call.beat <= 0.0f ? share * more : 0.0f;
                apart += ofFirst;
                fills = more - ofFirst + (call.phraseEnds || more < spare ? 0.0f : kGoesOver);
            }
            else if (known > 0.0f && lasting > 0.0f)
            {
                const float left = known - stays;
                if (left >= gives) apart += lasting * share * std::min (left - gives, most);
                else if (call.free)
                {
                    const float tight = 1.0f - lasting * (1.0f - clampf (left / gives, kTightest, 1.0f));
                    length *= tight;
                    apart = std::max (kQuickest, tight * apart);
                }
            }
            waitsForKey = lasting > 0.0f && ! (call.goesOn && call.phraseEnds);
            if (waitsForKey) fills = std::max (fills, lasting * most);       // (for so long at most: until the key goes up)
        }
        stretched = std::max (0.0f, apart - usual);
        jawBy = clampf (0.2f * length, 0.012f, 0.045f);
        const float runsOut = clampf (0.35f * length, 0.026f, 0.050f) * std::exp2 (-0.5f * how.ends);          // (a voice that is cut short stops sooner)

        // ---- The second vowel, and what stands between ----------------------------------------
        if (found == 2)
        {
            wants.fit (apart - kLeast, quick);
            const float second = t + apart, shut = second - wants.takes();
            // (two vowels that meet have no pause: with nothing between them, or only the way from the one to the other, as in Dies)
            const bool  meet = std::all_of (w.sound + at[0] + 1, w.sound + at[1], [] (Sound s) { return s == Sound::Y || s == Sound::W; });
            // (a long way to the next syllable, because somebody counts: the breath stops this one before its consonants come)
            const bool stopped = call.beat > 0.0f && ! call.goesOn && t + length + 0.10f < shut;
            grow (t, (how.leads == 0 ? 1.0f : 1.0f - kStandsBack * how.accent) * (1.0f - 0.012f * how.swells), how.swells, stopped ? t + length : shut, firstVowel);
            if (stopped)
            {
                breathe (t + length, kSpent, middle, 0.018f);
                fold (t + length, 0.5f, middle);
                const float back = shut - (w.sound[at[0] + 1] == Sound::R || between == 0 ? 0.045f : 0.025f);
                breathe (back, lighter, middle);
                if (between == 0 || isVoiced (w.sound[at[0] + 1])) fold (back, 0.0f, middle);
                pitch (back, 0.0f, onTheWay, middle);
            }
            else if (between == 0 || isVoiced (w.sound[at[0] + 1]))
            {
                if (meet || std::any_of (w.sound + at[0] + 1, w.sound + at[1], rolled)) breathe (shut - 0.02f, kSingsOn, middle, 0.02f);
                else rest (shut - kBlinksFor, rests (kBlinksInside, w.sound[at[0] + 1], kHumsInside), middle);
            }
            secondFrom = shut;
            // (the tongue is on its way to the next vowel as soon as the mouth has something else to do)
            say (1, between > 0 ? shut - kTurns : second - 0.03f, between > 0 ? kTurnsBy : 0.022f, middle);
            t = shut;
            for (int i = at[0] + 1; i < at[1]; ++i)
            {
                const float pace = wants.of (w.sound[i]), d = pace * seconds (w.sound[i - 1], w.sound[i], sound (i + 1));
                if (! stopped) ease (w.sound[i], w.sound[i - 1], t, middle);
                speak (w.sound[i], t, d, { Place::between, w.sound[i - 1], sound (i + 1), w.sound[at[1]], pace, middle, secondVowel });
                t += d;
            }
            if (stopped) breathe (second - 0.02f, kBegins * lighter, secondVowel, 0.012f);
            else if (! meet && isVoiced (w.sound[at[1] - 1])) breathe (second - kWakes, kNewVowel, secondVowel, kBlinksBy);
            pitch (second, 0.0f, onNote, secondVowel);
            vowelAt[1] = t = second;
        }
        lastVowelAt = t;

        // ---- The end: the breath stops the voice, or what is still to be spoken does ---------------
        const float yields = leadsLast || (alone < 0 && found < 2) ? 1.0f : 1.0f - kLetsGoOf * how.accent;
        const float push = (found == 2 ? (leadsLast ? 1.0f : lighter) * (1.0f + 0.025f * how.swells) : 1.0f) * yields, lasts = std::max (kLeast, length * weight - (last + 1 == to ? 0.6f * runsOut : 0.0f));      // (what dies away is still heard for a while)
        const bool  held = lastsWithKey (call.length), sinks = last + 1 == to;
        grow (t, push, how.swells, held ? t + 0.25f : t + lasts, found == 2 ? secondVowel : firstVowel);
        const float dies = sinks ? clampf (kSinksFor * (1.0f - 0.45f * how.ends) * (held ? 0.25f : lasts), 0.03f, 0.18f) : 0.0f;
        // (from here on everything waits for the last vowel to end: when its time has come, with the key, or because the next word is there)
        const float early = sinks ? dies : std::min (0.05f, 0.8f * lasts);
        heldFrom = since = count;
        endsOnVowel = sinks;
        byItself = t + lasts - early;
        keyUp = held ? kNever : byItself + fills;
        t = early;
        if (sinks) breathe (t - dies, kSinks * (1.0f + 0.12f * how.ends) * push * (call.closes ? kLastSinks : 1.0f), ending, 0.5f * dies);
        for (int i = last + 1; i < to; ++i)
        {
            const bool ends = i + 1 == to;
            const float d = quick * (ends ? lastSeconds (w.sound[i - 1], w.sound[i]) * (isVoiced (w.sound[i]) && ! rolled (w.sound[i]) ? 1.0f - 0.35f * std::min (0.0f, how.ends) : 1.0f) : seconds (w.sound[i - 1], w.sound[i], sound (i + 1)));      // (an N hums away)
            speak (w.sound[i], t, d, { ends ? Place::last : Place::between, w.sound[i - 1], sound (i + 1), Sound::A, quick, ending, ending });
            t += d;
        }
        if (last + 1 < to) t -= ! isVoiced (w.sound[to - 1]) ? 0.02f : rolled (w.sound[to - 1]) ? kRollDies : 0.045f;      // (a voice takes its time to die away, a hiss does not. A rolled R ends with its last tap: what still sounds behind it is another vowel)
        const bool voiced = sinks || isVoiced (w.sound[to - 1]);
        breathe (t, kLetsGo, ending, voiced ? runsOut : 0.012f, true);
        fold (t + (voiced ? 1.3f * runsOut : 0.0f), voiced ? kOpensAtEnd : 0.5f, ending, voiced ? runsOut : 0.012f);
        pitch (t, 0.0f, lettingGo, ending);
        outAt = overAt = t + kFades;
        // (where the length of the note is known, a held word that ends in an S or a K is out when the note is)
        if (waitsForKey && call.lasts > 0.0f && last + 1 < to && ! isVoiced (w.sound[last + 1])) keyUp = std::min (keyUp, std::max (lastVowelAt + kLeast, call.lasts - t));

        // ---- And the breath for the next word --------------------------------------------------
        drawsFrom = since = count;
        float draws = kDraws * (1.0f + 0.15f * random()), in = t + kRests;
        if (call.next > 0.0f && ! held)
        {
            const float until = call.next - kHolds - keyUp;
            if (until - t < kRestsLeast + kDrawsLeast) return;
            draws = std::min (draws, until - t - kRestsLeast);
            in = until - draws;
        }
        else if (! call.phraseEnds) return;
        fold (in - 0.04f, 1.0f, drawing, 0.030f);
        auto& back = add (Part::back, in - 0.12f, 0.7f, 0.020f, drawing);      // (it rushes between the tongue and the roof of the mouth)
        back.where = 6.8f;
        back.bite = kRushes;
        back.hz = 1400.0f;
        back.q = 0.7f;
        breathe (in, -kPulls, drawing, 0.045f);
        breathe (in + draws - 0.05f, 0.0f, drawing, 0.022f);
        fold (in + draws, 0.3f, drawing, 0.030f);
        add (Part::back, in + draws + 0.05f, kAway, 0.030f, drawing);
        overAt = in + draws + kFades;
    }

    /** How many time constants something that sets out from one place for another is under way until it gets to a third one between
        them (it passes each time constant twice). */
    static float after (float from, float to, float there) noexcept
    {
        const float left = clampf ((there - to) / (from - to), 0.0005f, 0.9995f);        // (1 + u) exp (-u) = left
        float u = left > 0.5f ? std::sqrt (2.0f * (1.0f - left)) : 1.0f - 1.3f * std::log (left);
        for (int i = 0; i < 4; ++i) u += ((1.0f + u) * std::exp (-u) - left) / std::max (1.0e-3f, u * std::exp (-u));
        return u;
    }

private:
    static constexpr float kAway = 6.0f;                    // lips or tongue are out of the way (ChantMouth::kOpenWide)
    static constexpr float kSoonest = 0.001f, kHeldAtFirst = -0.4f, kPeelsAtFirst = 0.006f, kTicks = 0.45f;      // a T, a K or a P at the start of a word: when the key comes the mouth is shut, lightly, with the breath behind it, and only then it begins to let go; and so much of its hiss a T has there
    static constexpr float kSlit = 0.20f, kPeels = 0.007f;   // a tongue that begins to let go: how wide the slit is, and how quickly it gets that wide
    static constexpr float kStaysShut = 0.14f;              // an M, an N or an L at the end stays shut until the voice has died away: a mouth that opens before that says another vowel
    static constexpr float kFades = 0.20f;                  // so long after the last sound the last of it is gone
    static constexpr float kLetsGo = -0.15f;                // when the last word is out the belly springs back: the stream ends, it does not fade for ever
    static constexpr float kHeardAfter = 0.022f;            // a vowel that is to be heard on the beat begins so much before it: it grows
    static constexpr float kSpent = 0.15f;                  // what the lungs still press between two syllables that are far apart
    enum class Place { first, between, last };

    /** T, K and P before another T or an S let nothing go: what is behind the tongue is the next sound's. */
    static bool swallowed (Sound s, Sound after) noexcept
    {
        return shapeOf (s).air > 0.0f && after != Sound::count && ! isVowel (after) && (shapeOf (after).air > 0.0f || after == Sound::S || after == Sound::Sh || after == Sound::Ss);
    }
    static constexpr bool rolled (Sound s) noexcept { return s == Sound::R || s == Sound::Rr; }
    static constexpr bool  isHalf (Sound s) noexcept  { return s == Sound::Ie || s == Sound::Uo; }         // the first half of a double vowel ...
    static constexpr Sound asVowel (Sound s) noexcept { return s == Sound::Ie ? Sound::I : s == Sound::Uo ? Sound::U : s; }      // ... and the vowel it is
    /** How often the tongue taps when there is time for it, and how long that takes: into a vowel it is over with the last tap. */
    static int taps (Sound before, Sound s, Sound after) noexcept
    {
        if (s == Sound::Rr) return after == Sound::count ? 5 : 4;
        const bool glides = before == Sound::Y || before == Sound::W;        // (the second half of a double vowel, as in Näirö: that R stands between two vowels)
        return before != Sound::count && (isVowel (before) || glides || rollWaits (before) > 0.0f) && after != Sound::count && isVowel (after) ? 2 : 3;
    }
    /** Behind a T, a K or a D the voice is there again before the tongue begins to flutter: so much later that is. */
    static float rollWaits (Sound before) noexcept
    {
        if (before == Sound::count || isVowel (before) || shapeOf (before).room >= -1.0f || shapeOf (before).nose > 0.0f) return 0.0f;
        return isVoiced (before) ? kRollWaitsVoiced : kRollWaits;      // (behind a D the voice never left)
    }
    static float rollSeconds (int many, Sound after, float flutter) noexcept
    {
        return after != Sound::count && isVowel (after) ? flutter * (float) (many - 1) + kTapStays + kTapClears : flutter * (float) many;
    }
    /** How far the breath rests before a consonant: whoever says a word plainly sings on through an M, an N and an L. */
    float rests (float usual, Sound s, float sings = kHumsOn) const noexcept { return isNasal (s) || s == Sound::L ? usual + sings * diction * (1.0f - usual) : usual; }
    /** ... and an N stays bright (cm2). */
    static constexpr float singsMore (Sound s) noexcept { return s == Sound::N ? kLeavesMore : 0.0f; }
    float puff (Sound s) const noexcept { return shapeOf (s).air * (dry ? kDry : 1.0f); }
    float seconds (Sound before, Sound s, Sound after) const noexcept
    {
        return rolled (s) ? rollWaits (before) + rollSeconds (taps (before, s, after), after, kFlutter) : shapeOf (s).between * (isVoiced (s) ? 1.0f : 1.0f + kSaysLonger * diction) + (swallowed (s, after) ? 0.0f : puff (s)) + (isVoicedStop (s) ? kFirmBetween * firm : 0.0f);
    }
    /** ... and when it is the first or the last sound of a word. */
    float firstSeconds (Sound s, Sound after) const noexcept { return rolled (s) ? kVoiceUp + kFirstFlutter + (after != Sound::count && isVowel (after) ? kFirstStays + kTapClears : kFirstFlutter) : shapeOf (s).first + puff (s) + (isVoicedStop (s) ? kFirmFirst * firm : 0.0f); }
    static constexpr bool isNasal (Sound s) noexcept { return s != Sound::count && ! isVowel (s) && shapeOf (s).nose > 0.0f; }
    static constexpr bool isVoicedStop (Sound s) noexcept { return s == Sound::D || s == Sound::B || s == Sound::G; }
    float lastSeconds (Sound before, Sound s) const noexcept { return rolled (s) ? seconds (before, s, Sound::count) : shapeOf (s).last; }

    /** How much quicker than usual some consonants are spoken for which there is only so much time: an R, and the others beside it. */
    struct Haste
    {
        float others = 0.0f, rolls = 0.0f, least = 0.0f;       // what they need: the others, the Rs, and an R of two taps
        void add (Sound before, Sound s, Sound after, float d) noexcept { if (rolled (s)) { rolls += d; least += rollWaits (before) > 0.0f ? kWaitsLeast * rollWaits (before) + kTapStays + kTapClears : rollSeconds (2, after, kFlutterLeast); } else others += d; }
        float all() const noexcept { return others + rolls; }
        /** They may take so long, and are never spoken slower than usual by more than this. */
        void fit (float time, float slowest) noexcept
        {
            other = roll = all() > 0.0f ? std::min (slowest, time / all()) : 1.0f;
            if (rolls <= 0.0f || roll * rolls >= least) return;
            if (others > 0.0f) other = std::min (other, std::max (kGivesTime, (time - least) / others));
            roll = std::max (roll, least / rolls);
        }
        float of (Sound s) const noexcept { return rolled (s) ? roll : other; }
        float takes() const noexcept { return other * others + roll * rolls; }
        float other = 1.0f, roll = 1.0f;
    };

    /** One thing more to do, in its place among the others. */
    Gesture& add (Part part, float at, float to, float by, unsigned char clock) noexcept
    {
        if (count >= kMost) --count;                        // (never: the longest chant has about sixty)
        int g = count++;
        at = std::max (0.0f, at);
        for (; g > since && row[(size_t) g - 1].at > at; --g) row[(size_t) g] = row[(size_t) g - 1];
        auto& x = row[(size_t) g];
        x = {};
        x.part = part;
        x.at = at;
        x.to = to;
        x.by = by;
        x.clock = clock;
        return x;
    }
    void breathe (float at, float push, unsigned char clock, float by = 0.014f, bool ends = false) noexcept { add (Part::lungs, at, push, by, clock).ends = ends; }
    void rest (float at, float push, unsigned char clock) noexcept                                          { add (Part::lungs, at, push, kBlinksBy, clock).rests = true; }
    void fold (float at, float apart, unsigned char clock, float by = 0.0085f) noexcept                     { add (Part::folds, at, apart, by, clock); }
    void say (int vowel, float at, float by, unsigned char clock) noexcept                                  { add (Part::tongue, at, (float) vowel, by, clock); }
    void pitch (float at, float dip, Aside aside, unsigned char clock) noexcept                             { add (Part::note, at, dip, 0.011f, clock).aside = aside; }

    /** What a consonant does as it is spoken, and as it is sung: a hard word lies between the two. */
    float eased (float spoken, float sung) const noexcept { return spoken + (sung - spoken) * std::min (1.0f, softly); }

    /** The breath gives way before the first of the sounds that need no voice. */
    void ease (Sound sound, Sound before, float at, unsigned char clock) noexcept
    {
        if (isVoiced (sound) || (! isVowel (before) && ! isVoiced (before))) return;
        if (rolled (before)) breathe (at - kRollEases, kBetween, clock, kRollEasesBy);          // (a tongue flutters only as long as there is breath: that lets go with its last tap)
        else breathe (at - eased (0.020f, kEasesFor), eased (kBetween, kEasesTo), clock, eased (0.020f, kEasesBy));
    }

    /** The same mouths go on from the last vowel of the syllable before, without a stop: first what that still has to say, then the beginning
        of this one, as between two syllables of a word. Returns when the vowel begins. */
    float goOver (const ChantCall& call, const Sound* begins, int many, Sound vowel, float quick) noexcept
    {
        Sound row1[ChantCall::kMostLeft + ChantWord::kMost];
        int   n = 0;
        for (int i = 0; i < call.lefts; ++i) row1[n++] = call.left[i];
        for (int i = 0; i < many; ++i) row1[n++] = begins[i];
        const auto next = [&] (int i) { return i + 1 < n ? row1[i + 1] : vowel; };
        if (n == 0 && call.runs) {}                                                              // (one syllable on several notes: the voice just goes there)
        else if (n == 0) breathe (0.0f, kNewVowel, opening);
        else if (std::any_of (row1, row1 + n, rolled)) breathe (0.0f, kSingsOn, opening);         // (a tongue flutters only as long as there is breath)
        else if (isVoiced (row1[0])) rest (0.0f, rests (kBlinks, row1[0]), opening);
        pitch (0.0f, 0.0f, onNote, opening);
        if (n == 0)
        {
            say (halfIs >= 0 ? -1 : 0, 0.0f, kTurnsBy, opening);
            return kVowelToVowel;
        }
        const auto was = [&] (int i) { return i == 0 ? vowel : row1[i - 1]; };
        float t = rolled (row1[0]) ? kRollsSooner : kReaches;
        Haste haste;
        for (int i = 0; i < n; ++i) haste.add (was (i), row1[i], next (i), seconds (was (i), row1[i], next (i)));
        haste.fit (kGoesOverAll + kGoesOverMore * (float) (n - 1) - t + (std::all_of (row1, row1 + n, isVoiced) ? 0.0f : kSaysOver * diction) + (haste.rolls > 0.0f ? kRollMore : 0.0f), quick);
        say (halfIs >= 0 ? -1 : 0, std::max (0.0f, t - kTurns), kTurnsBy, opening);
        for (int i = 0; i < n; ++i)
        {
            const float pace = haste.of (row1[i]), d = pace * seconds (was (i), row1[i], next (i));
            ease (row1[i], was (i), t, opening);
            speak (row1[i], t, d, { Place::between, was (i), next (i), vowel, pace, opening, firstVowel });
            t += d;
        }
        if (isVoiced (row1[n - 1])) breathe (t - kWakes, kNewVowel, opening, kBlinksBy);
        return t;
    }

    /** The push of the lungs grows under a vowel, for as long as that lasts: a little more where the word swells. Where it falls away
        the vowel is there with more of it at once, and then it gives way. */
    void grow (float from, float push, float swells, float until, unsigned char clock) noexcept
    {
        const float comes = clampf (kComes * (until - from), kComesLeast, kComesMost), falls = std::max (0.0f, -swells), rises = std::max (0.0f, swells);
        breathe (from - comes, (kThere + 0.06f * falls - 0.035f * rises) * push, clock, comes);
        breathe (from + 2.5f * comes, (kGrows - 0.16f * falls + 0.045f * rises) * push, clock, clampf (kGrowsBy * (until - from), 0.02f, 0.09f));
    }

    /** Lips or tongue come down so that they touch at this moment. */
    Gesture& shut (int limb, float at, float to, float by, unsigned char clock) noexcept
    {
        const float from = room[limb];
        auto& g = add ((Part) limb, at - by * (to < from && to < 0.0f && from > 0.0f ? after (from, to, 0.0f) : 1.6f), to, by, clock);
        room[limb] = to;
        return g;
    }
    /** ... and let go so that there is a way out from this moment on. */
    void open (int limb, float at, float by, unsigned char clock, float to = kAway, float soonest = 0.0f) noexcept
    {
        if (room[limb] >= to) return;
        add ((Part) limb, std::max (soonest, at - by * (room[limb] < 0.0f ? after (room[limb], to, 0.0f) : 0.5f)), to, by, clock);
        room[limb] = to;
    }

    /** Where the back of the tongue meets the roof of the mouth is up to the vowel that follows (cm behind the lips). */
    static float touches (Sound s, Sound vowel) noexcept
    {
        constexpr float back[kNumChantVowels] = { 5.8f, 4.7f, 4.2f, 6.5f, 6.8f, 5.3f, 5.0f, 4.5f, 5.8f };        // A E I O U AE OE Y OO
        return shapeOf (s).where > 5.0f ? back[(size_t) vowel] : shapeOf (s).where;
    }
    /** Lips that are round for an O or a U already make every hiss darker. */
    static float darker (Sound vowel) noexcept
    {
        constexpr float round[kNumChantVowels] = { 1.0f, 1.02f, 1.04f, 0.91f, 0.85f, 1.0f, 0.92f, 0.88f, 1.0f };
        return round[(size_t) vowel];
    }

    /** The H before a K or a T is that of "ach" behind an A, an O or a U, and that of "ich" behind an I or a Y (Hz). */
    static constexpr float kRoughHz[kNumChantVowels] = { 1500.0f, 2400.0f, 3200.0f, 1200.0f, 1100.0f, 2000.0f, 1800.0f, 2800.0f, 1500.0f };        // A E I O U AE OE Y OO

    /** Where a consonant stands: what comes right before and right after it (count: nothing), the vowel it leads to, how much slower
        it is spoken than the table has it, and whose clock it follows. What lets go into a vowel is in time with that. */
    struct Spot { Place place; Sound before, after, leadsTo; float pace; unsigned char clock, vowelClock; };

    /** One consonant, from t on for d seconds. */
    void speak (Sound sound, float t, float d, const Spot& spot) noexcept
    {
        const auto& s = shapeOf (sound);
        const bool  first = spot.place == Place::first, last = spot.place == Place::last;
        const float soonest = first ? kSoonest : 0.0f;
        const bool  toVowel = spot.after != Sound::count && isVowel (spot.after), gone = swallowed (sound, spot.after);
        const unsigned char late = toVowel && ! (first && s.air > 0.0f) ? spot.vowelClock : spot.clock;      // (what is shut when the key comes cannot let go any sooner)
        const float opensAt = t + d - (gone || last ? 0.0f : puff (sound) * std::min (1.0f, spot.pace)), apart = s.folds * (dry && s.air > 0.0f ? kDryFolds : 1.0f);      // when the mouth lets go, and how far the folds part
        const auto  sameLimb = [] (Sound a, Sound b) { return ! isVowel (a) && ! isVowel (b) && shapeOf (a).limb == shapeOf (b).limb; };
        const bool  goesOn = spot.after != Sound::count && s.limb >= 0 && sameLimb (sound, spot.after);
        const bool  sings = spot.place == Place::between && isVoiced (sound);                             // (a voice goes on through it)
        const bool  humsIn = first && toVowel && isVoiced (sound) && s.least > 0.0f && s.bite <= 0.0f;    // (an L at the start of a word: the voice hums in through it, and a high voice gets through no less room than that)
        const bool  stops = firm > 0.0f && isVoicedStop (sound);
        const float leaves = std::max (s.least, sings || humsIn ? (s.sings + (sings ? diction * singsMore (sound) : 0.0f)) * softly * (stops ? 1.0f - firm : 1.0f) : 0.0f), gently = spot.place == Place::between ? eased (1.0f, kShutsGently) : 1.0f, letsGo = spot.place == Place::between ? eased (1.0f, kOpensGently) : 1.0f;
        const Sound from = spot.before == Sound::Y ? Sound::I : spot.before == Sound::W ? Sound::U : spot.before != Sound::count && isVowel (spot.before) ? spot.before : spot.leadsTo;      // (the vowel before an H)
        const auto  breath = [&] (Gesture& g, float loud) { g.least = std::max (0.0f, leaves); g.where = touches (sound, sound == Sound::Kh ? from : spot.leadsTo) * (dry && s.limb == kTip && s.air > 0.0f ? kAtTheTeeth : 1.0f); g.bite = s.bite * loud * (stops ? 1.0f + kFirmBite * firm : 1.0f) * ((spot.place == Place::between || flows) && s.air > 0.0f ? eased (1.0f, kLetsGoSoftly) : 1.0f); g.hz = sound == Sound::Kh ? kRoughHz[(size_t) from] : s.hissHz * darker (spot.leadsTo); g.q = s.hissQ; };

        // ---- Lips and tongue --------------------------------------------------------------------
        if (sound == Sound::R || sound == Sound::Rr)
        {
            if (first)
            {
                // (The tongue lies behind the teeth when the breath comes, and that pushes it off: the first tap. The voice is up before the second.)
                breath (add (Part::tip, 0.0f, s.room, 0.001f, spot.clock), 1.0f);
                room[kTip] = s.room;
                open (kTip, t + kPushedOff, kTapOpens, spot.clock, kTapRoom);
                const float ends = toVowel ? kFirstStays + kTapClears : 0.0f, up = std::min (1.0f, spot.pace) * kVoiceUp, left = std::max (0.0f, d - ends - up), stays = std::min (kFirstStays, 0.6f * d);
                const int   many = std::clamp ((int) (left / kFlutterLeast + 1.15f), 1, 2);
                const float each = many > 1 ? std::min (1.15f * kFlutter, left) : 0.0f, from = t + d - ends - each * (float) (many - 1);
                for (int i = 0; i < many; ++i)
                {
                    const float at = from + each * ((float) i + (i > 0 ? 0.0f : kFlutters * flutters[0] * (float) (many - 1)));
                    breath (shut (kTip, at, s.room, s.shuts, spot.clock), 1.0f);
                    if (i + 1 < many || ! toVowel) open (kTip, at + stays, kTapOpens, spot.clock, kTapRoom);
                    else open (kTip, at + stays, 0.008f, late);
                }
                if (kRollLoosens > 0.0f) { fold (from - 0.010f, kRollLoosens, spot.clock, 0.012f); if (toVowel) fold (t + d - ends + 0.5f * stays, 0.0f, late, 0.012f); }
            }
            else
            {
                const float waits = std::min (std::min (1.0f, spot.pace) * rollWaits (spot.before), kWaitsMost * d), ends = toVowel ? kTapStays + kTapClears : 0.0f;
                if (waits > 0.0f)
                {
                    if (sameLimb (spot.before, sound)) open (kTip, t, kLetsGoInto, spot.clock, kTapRoom);      // (a D lets go into the roll, and that is its first tap)
                    breathe (t - kWaitsBreath, kSingsOn, spot.clock, kBlinksBy);      // (and the breath is there before the voice)
                    t += waits;
                    d -= waits;
                }
                const float fits = (d - ends) / kFlutterLeast + (toVowel ? 1.0f : 0.0f) + 0.15f;
                const int   many = std::clamp ((int) fits, 1, taps (spot.before, sound, spot.after));
                const float each = std::min (1.15f * kFlutter, toVowel ? (d - ends) / (float) std::max (1, many - 1) : d / (float) many), stays = std::min (kTapStays, 0.6f * d);
                for (int i = 0; i < many; ++i)
                {
                    const float at = t + (float) i * each + (many > 1 ? (i > 0 ? kFlutters * each * flutters[i % kMostTaps] : 0.0f) : waits > 0.0f ? std::max (0.0f, d - ends) : 0.5f * (d - ends - stays));      // (a single tap behind a T or a K is the last thing before the vowel)
                    breath (shut (kTip, at, s.room, s.shuts, spot.clock), 1.0f);
                    if (i + 1 < many || goesOn || last) open (kTip, at + stays, kTapOpens, spot.clock, kTapRoom);      // (between two taps it is never far away; and what still sounds behind the last one of a word is no other vowel)
                    else open (kTip, at + stays, 0.008f, late);
                }
                if (kRollLoosens > 0.0f) { fold (t - 0.010f, kRollLoosens, spot.clock, 0.012f); if (toVowel) fold (t + (float) (many - 1) * each + 0.5f * stays, 0.0f, late, 0.012f); }
            }
        }
        else if (s.limb >= 0)
        {
            const float by = s.shuts * gently * clampf (spot.pace, 0.7f, 1.0f);
            if (sound == Sound::Ch)
            {
                auto& stop = shut (s.limb, first ? 0.0f : t, s.room, by, spot.clock);        // (the T of it lets go into a hiss)
                breath (stop, 1.0f);
                stop.least = 0.0f;
                auto& hiss = add (Part::tip, first ? 0.004f : t + 0.42f * d, s.room, by, spot.clock);
                breath (hiss, 1.0f);
            }
            else breath (shut (s.limb, first ? 0.0f : t, first && s.air > 0.0f ? kHeldAtFirst : s.room, by, spot.clock), last && s.air > 0.0f ? 0.45f : 1.0f);
            if (goesOn) {}
            else if (s.air > 0.0f && s.limb > 0 && ! gone && ! last)
            {
                // (the tongue of a T or a K peels off: for a moment there is a slit, and what was held back hisses through it)
                const float peels = first ? kPeelsAtFirst : kPeels;
                breath (add ((Part) s.limb, std::max (soonest, opensAt - peels * after (room[s.limb], kSlit, 0.0f)), kSlit, peels, late), (first && s.limb == kTip ? kTicks : 1.0f) * (first && dry ? kDryTicks : 1.0f));
                room[s.limb] = kSlit;
                open (s.limb, opensAt + 0.45f * puff (sound) * std::min (1.0f, spot.pace), s.opens * letsGo, late, kAway, soonest);
            }
            else if (stops && ! gone && ! last)
            {
                // (firmly: the tongue peels off here too, and what was held back is heard as a D and not as a click)
                breath (add ((Part) s.limb, std::max (soonest, opensAt - kFirmPeels * after (room[s.limb], kFirmSlit, 0.0f)), kFirmSlit, kFirmPeels, late), 1.0f);
                room[s.limb] = kFirmSlit;
                open (s.limb, opensAt + kFirmHisses, s.opens * letsGo * (1.0f - kFirmOpens * firm), late, kAway, soonest);
            }
            else open (s.limb, opensAt + (gone ? 0.012f : last && s.air <= 0.0f && isVoiced (sound) ? kStaysShut : 0.0f), s.opens * letsGo, late, kAway, soonest);
        }

        // ---- The way to the nose --------------------------------------------------------------------
        if (s.nose > 0.0f)
        {
            const bool wasNasal = spot.before != Sound::count && ! isVowel (spot.before) && shapeOf (spot.before).nose > 0.0f;
            if (! wasNasal) add (Part::nose, first ? 0.0f : t - kNoseOpens, s.nose * (1.0f + kNoseMore * diction), first ? 0.001f : 0.013f, spot.clock);
            if (spot.after == Sound::count) {}                                       // (nothing follows: it stays open)
            else add (Part::nose, toVowel ? opensAt - kNoseShuts : t + d - 0.020f, kNoseShut, toVowel ? 0.012f : 0.007f, late);
        }

        else if (stops && toVowel && ! gone && ! isNasal (spot.before))
        {
            // (A singer lets the voice sound behind the shut mouth, and what is heard of it comes through a nose that is not quite closed: that
            // tells a D from a T, and because the way is shut before the tongue lets go, from an N.)
            add (Part::nose, first ? 0.0f : t - 0.5f * kNoseOpens, first ? kFirmNose[0] : kFirmNose[1], first ? 0.001f : 0.008f, spot.clock);
            add (Part::nose, opensAt - kFirmNoseShuts, kNoseShut, 0.005f, late);
        }

        // ---- The folds ---------------------------------------------------------------------------
        const bool apartBefore = spot.before != Sound::count && ! isVowel (spot.before) && ! isVoiced (spot.before);
        if (s.folds > 0.05f)
        {
            const bool over = spot.place == Place::between && ! apartBefore;
            if (! first) fold (t - (apartBefore ? 0.0f : over ? eased (kFoldsPart, kPartsFor) : kFoldsPart), apart, spot.clock, over ? eased (kFoldsPartBy, kPartsBy) : kFoldsPartBy);
            const bool apartAfter = spot.after != Sound::count && ! isVowel (spot.after) && ! isVoiced (spot.after);
            if (! last && ! apartAfter) fold (std::max (soonest, t + d - kFoldsMeet - kVoiceGrows), 0.0f, late);
        }
        if (s.dip > 0.0f)
        {
            pitch (first ? 0.0f : t - 0.01f, s.dip * (first || last ? 1.0f : kGivesWay), first ? onNote : last ? lettingGo : onTheWay, spot.clock);
            if (toVowel) pitch (opensAt, 0.0f, onNote, late);
        }
        // (an L that is carried over from the word before, and an S, a T or a K behind it: the L has let go of the pitch, and here it comes back)
        else if (toVowel && bent) pitch (opensAt, 0.0f, onNote, late);
        if (toVowel) bent = false; else if (s.dip > 0.0f) bent = true;
    }

    static constexpr int   kTip = (int) Part::tip;
    static constexpr float kNoseShut = -0.35f;              // (it is pressed shut: the way is closed before it gets there)

    std::array<Gesture, (size_t) kMost> row {};
    float room[3] = { kAway, kAway, kAway };                // where lips and tongue are, while the plan is made
    int   count = 0, since = 0, heldFrom = kMost, drawsFrom = kMost, alone = -1, vowels[2] = { 0, 0 }, halfIs = -1;      // heldFrom: the first of the things that are done when the last vowel ends. Their times count from there
    bool  endsOnVowel = false, flows = false, waitsForKey = false;      // nothing is spoken behind that vowel; nobody has stopped before the first sound; the last vowel lasts as long as the key, or nearly so
    Sound tail[ChantCall::kMostLeft] = {};                  // what stands behind the last vowel
    int   tails = 0;
    float flutters[kMostTaps] = {};                         // no roll is as even as another
    float firm = 0.0f;                                      // how firmly a D, a B or a G shuts the mouth (ChantCall::firm)
    static constexpr float kFirmBite = 2.0f, kFirmFirst = 0.055f, kFirmBetween = 0.014f, kFirmOpens = 0.45f, kFirmSlit = 0.12f, kFirmPeels = 0.004f, kFirmHisses = 0.008f, kFirmNose[2] = { 0.6f, 0.12f }, kFirmNoseShuts = 0.020f;      // and so many times more it is heard letting go, so much longer it is shut (seconds; at the start of a word, between two sounds), and so much quicker it opens
    float diction = 0.0f;                                   // how plainly the word is said (ChantCall::diction)
    static constexpr float kSaysLonger = 0.4f, kSaysOver = 0.030f, kHumsOn = 1.3f, kHumsInside = 0.4f, kLeavesMore = 0.2f, kNoseMore = 0.5f;      // (fitted to sixteen recorded singers: tools/bench/singers/words.py) ... so many times longer, inside a word; so much more time from key to key (seconds); so much of the rest is not taken, from key to key and inside a word; the tongue of an N leaves so much room beside it (cm2); and the way to the nose is so much wider
    float softly = 1.0f;                                    // how much one syllable goes over into the next: less in a hard word
    bool  bent = false;                                     // a consonant has let go of the pitch, and no vowel has come yet
    bool  rollsFirst = false;                               // the word begins with a rolled R
    bool  dry = false;                                      // T, K and P without a puff: it is an Elvish word
    float byItself = 0.0f, stretched = 0.0f;                // when it ends if nobody holds it any longer; how much longer than usual the first of two vowels is, because the key was thought to stay down
    float keyUp = kNever, overAt = 0.0f, outAt = 0.0f, lastVowelAt = 0.0f, secondFrom = kNever, vowelAt[2] = { 0.0f, 0.0f }, jawBy = 0.02f;
};

} // namespace jousimies::dsp
