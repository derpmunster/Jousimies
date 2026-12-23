/*
  ==============================================================================
    Jousimies - ChantDirections.h

    HOW A CHANT IS SUNG: what a choir director writes over every word, and what
    the hand does when it is sung.

    Two syllables that are equally strong and equally long are a machine that reads
    out letters. In every word one syllable leads and the other one lets go, a word
    of thunder is not sung like one of mist, and light words lead to heavy ones. So
    each of the chants of Chants.h has directions of its own (kChantDirections): which
    syllable leads, how much time the word takes, whether it swells or falls away, how
    it is begun, coloured and let go. The leading syllables are the accents of church
    Latin; Elvish leads with the first one, as Finnish does.

    A word that is sung twice is never sung the same way twice. But it is the hand that
    differs, not the singers: a little quicker or broader, darker or brighter, straight
    onto the note or from just below, and everybody goes along with it. ChantDirector
    draws that anew for every chord (a ChantGesture), and all of its notes are sung by it.
    What each of the singers does beside it is small, and up to VoicesChoir.h.

    The robot knows nothing of this.
  ==============================================================================
*/
#pragma once

#include "Chants.h"

namespace jousimies::dsp
{

/** What the director has written over a word. */
struct ChantDirection
{
    const char* name;       // (the chant it belongs to: they stand in the same order)
    int   leads;            // which syllable leads: 0 the first one, 1 the second
    float broad;            // how much time the word takes, against the usual
    float swells;           // -1 it falls away from its first moment on .. 1 it grows to its end
    float below;            // 0 begun straight on the note .. 1 from well below it
    float colour;           // darker (under nothing) or brighter (over it): octaves of the slope of the folds
    float ends;             // -1 it dies away .. 1 it is cut off
    float bites;            // how strong its consonants are, against the usual
};

inline constexpr ChantDirection kChantDirections[] = {
    //            leads  broad   swells  below  colour  ends   bites
    { "Resu",      1,    0.96f,   0.6f,  0.2f,   0.10f,  0.2f,  1.00f },     // it rises
    { "Domi",      0,    1.05f,  -0.4f,  0.2f,  -0.08f,  0.0f,  1.00f },
    { "Incar",     1,    1.00f,   0.3f,  0.4f,  -0.08f,  0.2f,  1.10f },
    { "Lumi",      0,    1.02f,   0.3f,  0.1f,   0.18f, -0.4f,  0.90f },
    { "Glori",     0,    1.06f,  -0.1f,  0.0f,   0.15f,  0.0f,  1.05f },
    { "Victo",     1,    0.92f,   0.3f,  0.0f,   0.12f,  0.6f,  1.25f },     // short, long: a fanfare
    { "Magni",     1,    1.03f,   0.5f,  0.1f,   0.12f,  0.0f,  1.00f },
    { "Regna",     1,    1.06f,   0.3f,  0.3f,  -0.05f,  0.1f,  1.05f },
    { "Omni",      1,    1.00f,   0.4f,  0.2f,   0.00f,  0.0f,  1.00f },
    { "Fortu",     1,    0.93f,   0.2f,  0.2f,  -0.12f,  0.4f,  1.20f },
    { "Exul",      0,    0.92f,   0.1f,  0.0f,   0.18f,  0.4f,  1.15f },
    { "Credo",     0,    1.00f,  -0.3f,  0.0f,   0.00f,  0.3f,  1.10f },     // firm, straight on
    { "Sanctu",    0,    1.10f,  -0.4f,  0.3f,   0.02f,  0.0f,  1.00f },
    { "Hosa",      1,    1.02f,   0.6f,  0.5f,   0.18f,  0.0f,  1.00f },
    { "Lauda",     0,    1.02f,  -0.2f,  0.1f,   0.10f,  0.0f,  1.00f },
    { "Stella",    0,    1.04f,  -0.3f,  0.1f,   0.12f, -0.5f,  0.90f },
    { "Caeli",     0,    1.08f,  -0.3f,  0.2f,   0.10f, -0.5f,  0.90f },
    { "Alle",      0,    0.95f,   0.5f,  0.1f,   0.14f,  0.1f,  1.00f },     // on its way to the rest of the alleluia
    { "Bene",      0,    1.00f,  -0.3f,  0.2f,  -0.04f, -0.3f,  0.90f },
    { "Salve",     0,    1.08f,  -0.4f,  0.5f,  -0.05f, -0.3f,  0.95f },
    { "Mise",      0,    1.05f,  -0.5f,  0.6f,  -0.10f, -0.6f,  0.85f },
    { "Dies",      0,    0.96f,  -0.3f,  0.0f,  -0.08f,  0.3f,  1.15f },
    { "Irae",      0,    0.92f,  -0.5f,  0.0f,   0.10f,  0.5f,  1.20f },     // wrath
    { "Lacri",     0,    1.08f,  -0.6f,  0.7f,  -0.15f, -0.7f,  0.90f },     // tears
    { "Morti",     0,    1.05f,  -0.5f,  0.3f,  -0.22f, -0.1f,  1.05f },
    { "Tene",      0,    1.04f,  -0.4f,  0.3f,  -0.22f, -0.4f,  0.90f },
    { "Noctu",     0,    0.98f,  -0.3f,  0.2f,  -0.18f,  0.0f,  1.00f },
    { "Libe",      0,    1.00f,   0.4f,  0.4f,   0.05f,  0.0f,  1.00f },     // a plea
    { "Kyri",      0,    1.06f,   0.3f,  0.3f,  -0.04f, -0.2f,  1.00f },
    { "Agnu",      0,    1.05f,  -0.4f,  0.4f,  -0.06f, -0.4f,  0.90f },
    { "Pace",      0,    1.10f,  -0.4f,  0.3f,  -0.08f, -0.7f,  0.80f },
    { "Aeter",     1,    1.05f,   0.3f,  0.2f,  -0.04f,  0.0f,  1.00f },
    { "Requi",     0,    1.10f,  -0.5f,  0.3f,  -0.14f, -0.7f,  0.85f },
    { "Dona",      0,    1.04f,  -0.3f,  0.5f,  -0.02f, -0.5f,  0.85f },
    { "Ave",       0,    1.08f,  -0.3f,  0.3f,   0.05f, -0.5f,  0.90f },
    { "Amen",      0,    1.14f,  -0.5f,  0.2f,   0.00f, -0.6f,  1.00f },     // broad, and it hums away
    { "Rex",       0,    0.95f,  -0.2f,  0.0f,   0.10f,  0.8f,  1.20f },
    { "Lux",       0,    0.98f,   0.2f,  0.0f,   0.25f,  0.6f,  1.10f },
    { "Pax",       0,    1.05f,  -0.3f,  0.1f,   0.00f,  0.2f,  0.90f },
    { "Nox",       0,    1.03f,  -0.3f,  0.3f,  -0.22f,  0.3f,  1.00f },
    { "Vox",       0,    1.00f,   0.1f,  0.0f,   0.08f,  0.5f,  1.10f },
    { "Crux",      0,    1.00f,  -0.5f,  0.0f,  -0.08f,  0.7f,  1.30f },
    { "Sol",       0,    1.10f,   0.4f,  0.1f,   0.18f, -0.3f,  1.00f },
    { "Mors",      0,    1.10f,  -0.6f,  0.4f,  -0.25f, -0.2f,  1.00f },
    { "Cor",       0,    1.04f,   0.2f,  0.4f,  -0.08f, -0.2f,  0.95f },
    { "Sanc",      0,    1.06f,  -0.3f,  0.2f,   0.02f,  0.3f,  1.05f },
    { "Glo",       0,    1.04f,   0.4f,  0.0f,   0.15f,  0.0f,  1.05f },
    { "Dom",       0,    1.10f,  -0.3f,  0.2f,  -0.10f, -0.5f,  1.00f },     // a bell

    { "Torrak",    0,    0.97f,  -0.3f,  0.0f,  -0.08f,  0.6f,  1.20f },
    { "Vihkar",    0,    1.00f,   0.0f,  0.0f,   0.00f,  0.4f,  1.15f },
    { "Skarro",    0,    1.05f,   0.3f,  0.0f,   0.05f,  0.3f,  1.20f },
    { "Rekkor",    0,    1.02f,   0.0f,  0.0f,  -0.08f,  0.4f,  1.20f },
    { "Tahkur",    0,    0.93f,  -0.3f,  0.3f,  -0.14f,  0.4f,  1.15f },
    { "Murrok",    0,    1.12f,  -0.2f,  0.3f,  -0.22f,  0.0f,  0.95f },     // large and slow
    { "Verrak",    0,    0.95f,  -0.5f,  0.0f,  -0.08f,  0.6f,  1.20f },
    { "Kettor",    0,    0.94f,  -0.3f,  0.0f,   0.05f,  0.3f,  1.15f },
    { "Raskor",    0,    1.00f,   0.1f,  0.0f,   0.08f,  0.5f,  1.25f },
    { "Tsarrik",   0,    1.05f,   0.3f,  0.0f,   0.10f,  0.4f,  1.10f },
    { "Jahkur",    0,    0.92f,  -0.2f,  0.3f,   0.00f,  0.4f,  1.20f },
    { "Sõrrak",    0,    1.02f,  -0.5f,  0.3f,  -0.14f,  0.0f,  0.95f },
    { "Hurrok",    0,    0.93f,   0.5f,  0.2f,  -0.04f,  0.6f,  1.20f },     // a storm that comes up
    { "Kõrrun",    0,    0.93f,  -0.3f,  0.0f,   0.02f,  0.2f,  1.25f },
    { "Nahkor",    0,    1.05f,   0.0f,  0.1f,  -0.08f,  0.3f,  1.10f },
    { "Äkkär",     0,    0.90f,  -0.5f,  0.0f,   0.14f,  0.7f,  1.30f },
    { "Iskor",     0,    0.90f,  -0.5f,  0.0f,   0.10f,  0.6f,  1.30f },
    { "Uhkor",     0,    1.06f,   0.5f,  0.5f,  -0.22f,  0.3f,  1.05f },
    { "Tyrrek",    0,    1.07f,   0.4f,  0.0f,   0.05f,  0.4f,  1.15f },
    { "Hõrkan",    0,    1.10f,  -0.4f,  0.6f,  -0.14f, -0.5f,  0.90f },
    { "Kauhtor",   0,    1.08f,   0.3f,  0.5f,  -0.25f,  0.1f,  1.05f },
    { "Särrök",    0,    0.92f,  -0.5f,  0.0f,   0.16f,  0.7f,  1.30f },
    { "Louhkan",   0,    1.07f,  -0.2f,  0.2f,  -0.10f,  0.0f,  1.05f },
    { "Drohkan",   0,    1.05f,   0.4f,  0.2f,  -0.18f,  0.2f,  1.20f },
    { "Sielva",    0,    1.05f,  -0.3f,  0.1f,   0.20f, -0.6f,  0.85f },
    { "Aurrin",    0,    1.07f,   0.5f,  0.1f,   0.18f, -0.2f,  1.00f },     // it comes up
    { "Nievra",    0,    1.05f,  -0.4f,  0.2f,   0.12f, -0.7f,  0.80f },
    { "Näiro",     0,    1.12f,  -0.3f,  0.4f,  -0.05f, -0.7f,  0.80f },
    { "Yllen",     0,    1.08f,   0.4f,  0.1f,   0.12f, -0.4f,  0.90f },
    { "Väirel",    0,    1.07f,  -0.2f,  0.3f,   0.04f, -0.5f,  0.85f },
    { "Sõina",     0,    1.10f,   0.3f,  0.4f,   0.04f, -0.5f,  0.85f },
    { "Meiru",     0,    1.14f,   0.3f,  0.3f,  -0.08f, -0.5f,  0.90f },     // one long wave
    { "Vierno",    0,    1.00f,  -0.1f,  0.1f,   0.02f,  0.0f,  1.00f },
    { "Kaivre",    0,    0.96f,   0.2f,  0.0f,   0.16f,  0.0f,  1.00f },
    { "Öirin",     0,    1.12f,  -0.4f,  0.4f,  -0.18f, -0.6f,  0.85f },
    { "Tuivor",    0,    1.05f,   0.6f,  0.3f,   0.08f,  0.0f,  1.00f },
    { "Rahk",      0,    0.96f,  -0.3f,  0.0f,   0.08f,  0.7f,  1.20f },
    { "Korr",      0,    1.10f,   0.5f,  0.1f,   0.05f, -0.1f,  1.05f },     // a horn
    { "Ruohk",     0,    1.00f,  -0.4f,  0.2f,  -0.08f,  0.2f,  0.95f },
    { "Veihk",     0,    1.00f,   0.0f,  0.2f,   0.02f,  0.3f,  1.05f },
    { "Tsirr",     0,    0.90f,  -0.4f,  0.0f,   0.25f,  0.3f,  1.20f },
    { "Murr",      0,    1.14f,  -0.3f,  0.3f,  -0.25f, -0.2f,  0.95f },
    { "Rõkk",      0,    0.96f,  -0.2f,  0.0f,  -0.08f,  0.7f,  1.30f },
    { "Nesk",      0,    0.92f,  -0.3f,  0.0f,   0.08f,  0.7f,  1.20f },
    { "Hyrr",      0,    1.05f,   0.4f,  0.4f,   0.00f,  0.0f,  1.00f },
    { "Järk",      0,    1.00f,   0.0f,  0.1f,   0.05f,  0.4f,  1.05f },
    { "Šarr",      0,    0.96f,  -0.3f,  0.0f,   0.20f,  0.3f,  1.20f },
    { "Čahk",      0,    0.92f,  -0.5f,  0.0f,   0.16f,  0.7f,  1.25f },
    { "Ah",        0,    1.00f,   0.2f,  0.2f,   0.00f, -0.5f,  1.00f },     // begun softly, let go softly
    { "Eh",        0,    1.00f,   0.2f,  0.2f,   0.00f, -0.5f,  1.00f },
    { "Ee",        0,    1.00f,   0.2f,  0.2f,   0.00f, -0.5f,  1.00f },
    { "Oh",        0,    1.00f,   0.2f,  0.2f,   0.00f, -0.5f,  1.00f },
    { "Oo",        0,    1.00f,   0.2f,  0.2f,   0.00f, -0.5f,  1.00f },
};
static_assert (sizeof (kChantDirections) / sizeof (kChantDirections[0]) == (size_t) kNumChants, "a chant has no directions");
static_assert ([]
{
    for (int i = 0; i < kNumChants; ++i)
    {
        const char *a = kChantDirections[i].name, *b = kChants[i].name;
        while (*a != 0 && *a == *b) { ++a; ++b; }
        if (*a != *b || kChantDirections[i].leads >= kChantWords[(size_t) i].syllables) return false;
    }
    return true;
}(), "the directions do not stand in the order of the chants");

/** Where a word stands in its phrase. */
struct ChantPlace
{
    float weight = 0.0f;    // -1 a light word, on its way to the next one .. 1 the main word
    float level  = 0.0f;    // how much louder than the others (dB)
    float grows  = 0.0f;    // 1 the line grows here .. -1 it eases
};

/** The hand of the director: how the next chord is to be sung. */
class ChantDirector
{
public:
    /** chant: 1 .. closes: the last of a verse. */
    ChantGesture next (int chant, const ChantPlace& place, bool closes) noexcept
    {
        const auto& d = directionsOf (chant);
        const float weight = place.weight;
        const auto  bell = [this] { return 0.5f * (dice.nextBipolar() + dice.nextBipolar()); };      // -1..1, mostly in the middle
        ChantGesture g;
        g.leads  = d.leads;
        g.time   = d.broad * (1.0f + kTimes * bell()) * (1.0f + kHeavier * weight) * (closes ? kBroadens : 1.0f);
        g.lasts  = (1.0f + kTimes * bell()) * (weight > 0.0f ? 1.0f + kArrives * weight : 1.0f) * (closes ? kClosing : 1.0f);
        g.push   = (1.0f + kPushes * bell()) * (1.0f + kPushFor * place.level);
        g.accent = 1.0f + 0.35f * bell();
        g.swells = clampf (d.swells + 0.3f * bell() + kGrowsOn * place.grows, -1.0f, 1.0f);
        g.below  = clampf (d.below + 0.4f * bell(), 0.0f, 1.0f);
        g.colour = d.colour + kTints * bell();
        g.ends   = clampf (d.ends + 0.3f * bell(), -1.0f, 1.0f);
        g.bites  = d.bites * (1.0f + 0.1f * bell());
        return g;
    }

    /** One breath carries two to four words, and it has one goal: the main word. That is the last one, or the one before it if that is
        written to swell more. The line grows towards it and eases behind it, and before a heavy word stands a light one. chants: the
        words of the phrase (1 ..), which: 0 the first of them. (256 phrases of sixteen recorded choristers: they grow for a third of
        their time, are loudest a little before or behind the middle, and ease by 3 to 5 dB at the end.) */
    static ChantPlace placeOf (const int* chants, int which, int words) noexcept
    {
        if (words < 2) return {};
        const int  goal  = words > 2 && directionsOf (chants[words - 2]).swells > directionsOf (chants[words - 1]).swells ? words - 2 : words - 1;
        const auto level = [goal] (int i) { return i <= goal ? -kRisesBy * (float) (goal - i) : -kEasesBy * (float) (i - goal); };
        float mean = 0.0f;
        for (int i = 0; i < words; ++i) mean += level (i) / (float) words;
        ChantPlace p;
        p.level  = level (which) - mean;
        p.weight = which == goal ? 1.0f : which > goal ? kBehind : ((goal - which) & 1) != 0 ? -1.0f : 0.0f;
        p.grows  = which == goal ? 0.0f : which < goal ? 1.0f : -1.0f;
        return p;
    }

private:
    static const ChantDirection& directionsOf (int chant) noexcept { return kChantDirections[(size_t) std::clamp (chant - 1, 0, kNumChants - 1)]; }

    static constexpr float kRisesBy = 1.4f, kEasesBy = 1.6f, kBehind = 0.3f;    // from word to word towards the main one, and behind it (dB); and what a word behind it weighs
    static constexpr float kPushFor = 0.02f, kGrowsOn = 0.5f;                   // the push of the lungs for a dB; and how much more a word swells that is on its way there
    static constexpr float kTimes = 0.09f, kPushes = 0.02f, kTints = 0.16f;     // how far two performances of a word may be apart: its time, the push of the lungs (1.02: 1 dB louder), its colour
    static constexpr float kHeavier = 0.06f, kArrives = 0.10f;                  // what a heavy word has more of the time than the usual, and a light one less; and the vowel where a phrase arrives is longer
    static constexpr float kBroadens = 1.12f, kClosing = 1.20f;                 // a verse broadens before it rests: its last word, and the vowel at the end of that
    Random dice { 0x51C7E11Bu };
};

} // namespace jousimies::dsp
