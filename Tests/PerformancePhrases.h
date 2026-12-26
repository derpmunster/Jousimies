/*
  ==============================================================================
    Phrases for the Performance Strings: what each preset of that category is
    made to play. One phrase to a job (the stabs on the off-beat, the pad under
    the vocal, the run into the drop), written as a producer would draw it in a
    piano roll: places and lengths in beats, velocities as FL Studio has them
    (its usual 78 % for a plain note), and the colour of a note where a preset
    gives the other colours something to do.

    The render tests play every preset with its phrase (section 35), and
    tools/bench/phrases.cpp renders them for listening.
  ==============================================================================
*/
#pragma once

#include <cmath>
#include <iterator>
#include <string_view>
#include <vector>

namespace jousimies::phrases
{

/** A note of a phrase. at, len: beats. colour: 0 is the first colour of the piano roll. */
struct Note { double at, len; int note; float vel; int colour = 0; };

/** A bend of the note with this number, at a beat (a slide note of FL Studio is a row of them). */
struct Bend { double at; int index; float semis; };

struct Phrase
{
    std::vector<Note> notes;
    std::vector<Bend> bends;
    double beats = 16.0;
};

} // namespace jousimies::phrases

#include "PerformanceScores.h"

namespace jousimies::phrases
{

/** What a preset plays: the phrase, the tempo of its genre, and how far up or down. */
struct Job { const char* preset; const char* phrase; double bpm; int transpose; };

inline constexpr float kPlain = 0.78f, kSoft = 0.5f, kSofter = 0.3f, kAccent = 0.92f, kHard = 1.0f;

inline constexpr Job kJobs[] = {
    // Pop and ballad
    { "Pop Vocal Pad Strings",     "pad",          96.0,   0 },
    { "Pop Chorus Lift",           "lift",        110.0,   0 },
    { "Pop Verse Quartet",        "emperor",               72.0,   0 },
    { "Pop Octave Hook",           "hook",        118.0,   0 },
    { "Ballad Swell Strings",      "pad",          68.0,  -2 },
    { "Pop Pizzicato Bounce",      "bounce",      108.0,   0 },
    // Hip-hop, trap and R&B
    { "Trap Dark Staccato",       "winter",                56.0,   0 },
    { "Trap Pizzicato Melody",     "trap melody", 140.0,   0 },
    { "R&B Spiccato Riff",        "rondo",                208.0,   0 },
    { "Soul Section Slides",      "ave maria",             66.0,   0 },
    { "Trap Tremolo Tension",      "tension",     130.0,   0 },
    { "Boom Bap Chamber Stabs",   "allegretto",            76.0,   0 },
    // House, disco and trance
    { "Disco Stabs",              "disco",                124.0,   0 },
    { "House Off-Beat Staccato",   "off-beat",    124.0,   0 },
    { "Breakdown Pad Strings",     "pad",         128.0,   3 },
    { "Trance Run and Tremolo",   "summer",               150.0,   0 },
    { "Trance Pluck Arp",          "arp",         138.0,   0 },
    { "Disco Lush Section",       "sweep",                122.0,   0 },
    // Film, game and trailer
    { "Film Ostinato Low",         "ostinato",    120.0, -12 },
    { "Film Ostinato High",        "ostinato",    126.0,  12 },
    { "Film Legato Violins",      "aase violins",          50.0,   0 },
    { "Film Legato Cellos",       "aase",                  50.0,   0 },
    { "Film Sul Tasto Bed",        "bed",          60.0,   0 },
    { "Film Suspense Tremolo",     "suspense",     80.0,   0 },
    { "Trailer Marcato Hits",      "hits",        100.0,   0 },
    { "Action Col Legno",          "action",      132.0,   0 },
    // Indie, folk and singer-songwriter
    { "Indie Close Violin",        "greensleeves", 84.0,   0 },
    { "Indie Solo Cello",         "prelude",               70.0,   0 },
    { "Folk Uneven Quartet",       "quartet",      92.0,   2 },
    { "Folk Fiddle Slides",        "washerwoman", 112.0,   0 },
    { "Indie Warm Pizzicato",     "air",                   50.0,   0 },
    // Ambient and modern classical
    { "Ambient Harmonics",         "glass",        60.0,   0 },
    { "Ambient Slow Swell",        "bed",          50.0,  -3 },
    { "Felt Quiet Quartet",        "quartet",      60.0,  -2 },
    { "Ambient Tremolo Shimmer",   "shimmer",      60.0,   0 },
    { "Modern Classical Sul Tasto", "bed",         66.0,   5 },
    // Ensembles by size
    { "All-Round Solo Violin",    "gavotte",              144.0,   0 },
    { "All-Round Quartet",         "canon",        54.0,   0 },
    { "All-Round Chamber Strings","nachtmusik",           132.0,   0 },
    { "All-Round Full Section",    "all-round",   104.0,   0 },
    // The one for a whole arrangement
    { "Intelligent Strings",      "spring and nachtmusik",100.0,   0 },
};

/** The phrase of that name, in A minor or C major around the middle of the keyboard. */
inline Phrase phrase (std::string_view name)
{
    Phrase p;
    auto& n = p.notes;
    const auto add   = [&] (double at, double len, int note, float vel, int colour = 0) { n.push_back ({ at, len, note, vel, colour }); };
    const auto chord = [&] (double at, double len, std::initializer_list<int> notes, float vel, int colour = 0) { for (int k : notes) add (at, len, k, vel, colour); };
    // Am, F, C, G: the four bars most songs have been through
    static constexpr int kChords[4][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 60, 64 }, { 55, 59, 62 } };
    static constexpr int kRoots[4] = { 45, 41, 48, 43 };

    // The pieces that are played note for note (PerformanceScores.h)
    using namespace scores;
    static constexpr struct { std::string_view name; const Note* notes; size_t count; double beats; } kScores[] = {
        { "emperor", kEmperor, std::size (kEmperor), kEmperorBeats },          { "winter", kWinter, std::size (kWinter), kWinterBeats },
        { "nachtmusik", kNachtmusik, std::size (kNachtmusik), kNachtmusikBeats },
        { "spring and nachtmusik", kSpringAndNachtmusik, std::size (kSpringAndNachtmusik), kSpringAndNachtmusikBeats },
        { "summer", kSummer, std::size (kSummer), kSummerBeats },              { "rondo", kRondo, std::size (kRondo), kRondoBeats },
        { "allegretto", kAllegretto, std::size (kAllegretto), kAllegrettoBeats }, { "aase", kAase, std::size (kAase), kAaseBeats },
        { "aase violins", kAaseViolins, std::size (kAaseViolins), kAaseViolinsBeats }, { "ave maria", kAveMaria, std::size (kAveMaria), kAveMariaBeats },
        { "air", kAir, std::size (kAir), kAirBeats },                          { "prelude", kPrelude, std::size (kPrelude), kPreludeBeats },
        { "gavotte", kGavotte, std::size (kGavotte), kGavotteBeats } };
    for (const auto& score : kScores)
        if (name == score.name)
        {
            p.notes.assign (score.notes, score.notes + score.count);
            p.beats = score.beats + 0.5;
            // (The two concertos for four parts are balanced as a conductor balances them: the score gives every part
            // the same dynamic, the first violins lead, the inner parts play a little under them and the bass under
            // those, and a tutti fortissimo is not every part at its loudest.)
            if (name == "spring and nachtmusik")
                for (auto& n : p.notes)
                {
                    if (n.vel > 0.86f) n.vel = 0.86f + 0.5f * (n.vel - 0.86f);
                    n.vel -= n.colour == 0 ? 0.0f : n.colour == 12 ? 0.16f : 0.08f;
                }
            return p;
        }

    if (name == "pad")
    {   // whole-bar chords that overlap a little, so that every voice slurs into the next; the last bar played softly
        for (int bar = 0; bar < 4; ++bar)
            for (int k : kChords[bar]) add (4.0 * bar, bar < 3 ? 4.15 : 4.0, k, bar == 3 ? kSoft : kPlain);
        for (int bar = 0; bar < 4; ++bar) add (4.0 * bar, bar < 3 ? 4.15 : 4.0, kRoots[bar], bar == 3 ? kSoft : kPlain);
    }
    else if (name == "lift")
    {   // held chords under a line of half notes that climbs, two stabs before every change, a tremolo in colour 2 to end on
        for (int bar = 0; bar < 3; ++bar)
        {
            chord (4.0 * bar, 3.0, { kChords[bar][0], kChords[bar][1], kChords[bar][2] }, kPlain);
            chord (4.0 * bar + 3.0, 0.25, { kChords[bar][0], kChords[bar][1], kChords[bar][2] }, kAccent);
            chord (4.0 * bar + 3.5, 0.25, { kChords[bar][0], kChords[bar][1], kChords[bar][2] }, kAccent);
        }
        const int line[6] = { 72, 76, 77, 81, 79, 84 };
        for (int i = 0; i < 6; ++i) add (2.0 * i, 2.1, line[i], kPlain + 0.03f * (float) i);
        chord (12.0, 4.0, { 55, 59, 62, 67, 79 }, kAccent, 1);
    }
    else if (name == "quartet")
    {   // four parts, one player each: the top one sings, the middle two move in quarters, the bottom one holds
        const int top[]    = { 72, 71, 72, 76, 74, 72, 71, 69, 72 };
        const double tlen[] = { 1.5, 0.5, 1, 1, 1.5, 0.5, 1, 1, 4 };
        double at = 0.0;
        for (int i = 0; i < 9; ++i) { add (at, tlen[i] + (i < 8 ? 0.08 : 0.0), top[i], kPlain); at += tlen[i]; }
        const int second[] = { 64, 65, 64, 62, 65, 64, 62, 64, 65, 64, 62, 60 }, third[] = { 60, 60, 59, 57, 57, 60, 59, 57, 57, 55, 55, 57 };
        for (int i = 0; i < 12; ++i) { add (1.0 * i, 0.95, second[i], kSoft + 0.1f); add (1.0 * i, 0.95, third[i], kSoft + 0.1f); }
        for (int bar = 0; bar < 3; ++bar) add (4.0 * bar, 4.05, kRoots[bar], kPlain);
        p.beats = 12.5;
    }
    else if (name == "hook")
    {   // a hook in octaves, four bars that turn round: a pick-up of two eighths into a held note, an answer that steps
        // down, the same a third higher, and a last bar that leaves room for the next one
        const struct { double at, len; int key; float vel; } t[] = {
            { 0, 0.45, 69, kPlain }, { 0.5, 0.45, 72, kPlain }, { 1, 1.58, 76, kAccent }, { 2.5, 0.45, 74, kPlain }, { 3, 0.58, 72, kPlain }, { 3.5, 0.5, 74, kPlain },
            { 4, 0.45, 72, kPlain }, { 4.5, 0.45, 69, kPlain }, { 5, 2.0, 67, kPlain }, { 7.5, 0.45, 67, kPlain },
            { 8, 0.45, 72, kPlain }, { 8.5, 0.45, 76, kPlain }, { 9, 1.58, 79, kAccent }, { 10.5, 0.45, 77, kPlain }, { 11, 0.58, 76, kPlain }, { 11.5, 0.5, 77, kPlain },
            { 12, 0.45, 76, kPlain }, { 12.5, 0.45, 72, kPlain }, { 13, 3.0, 74, kPlain } };
        for (const auto& k : t) { add (k.at, k.len, k.key, k.vel); add (k.at, k.len, k.key + 12, k.vel); }
        p.beats = 16.5;
    }
    else if (name == "bounce")
    {   // a plucked figure that bounces along, two bars of it twice, and a held third in colour 2 over the second time
        for (int bar = 0; bar < 4; ++bar)
        {
            const int* c = kChords[bar];
            const int figure[8] = { c[0] - 12, c[1], c[2], c[1], c[0], c[2], c[1] + 12, c[2] };
            for (int i = 0; i < 8; ++i) add (4.0 * bar + 0.5 * i, 0.3, figure[i], i % 4 == 0 ? kAccent : kPlain - 0.1f);
        }
        // (the held third comes in under the plucks and has two bars to grow; its second note is slurred from the first)
        add (8.0, 4.1, 72, kSoft + 0.1f, 1); add (12.0, 3.9, 71, kSoft + 0.1f, 1);
    }
    else if (name == "trap melody")
    {   // a loop of two bars for a trap beat, played twice: it ends where it begins, has no build, and every note is the
        // same kind of pluck, so that it can be cut, moved and repeated
        const double at[]  = { 0, 0.75, 1.5, 2, 2.75, 3.5, 4, 4.75, 5.5, 6, 6.5, 7, 7.5 };
        const int    key[] = { 69, 72, 76, 72, 69, 72, 68, 71, 76, 71, 68, 71, 64 };
        for (int rep = 0; rep < 2; ++rep)
            for (int i = 0; i < 13; ++i) add (8.0 * rep + at[i], 0.35, key[i], i == 0 || i == 6 ? kPlain + 0.06f : kPlain - 0.04f);
    }
    else if (name == "tension")
    {   // a chord that shakes and grows by its keys: soft, plain, hard; then two stabs in colour 3
        chord (0.0, 4.0, { 57, 60, 64 }, kSofter); chord (4.0, 4.0, { 57, 60, 65 }, kPlain); chord (8.0, 6.0, { 56, 59, 64, 68 }, kHard);
        add (0.0, 14.0, 45, kPlain, 1);
        chord (14.5, 0.25, { 45, 57, 64, 69 }, kHard, 2); chord (15.25, 0.25, { 45, 57, 64, 69 }, kHard, 2);
    }
    else if (name == "disco")
    {   // Eight bars as the strings of a disco record play them, at 124, in A minor (Am7, Dm7, G7, Cmaj7, Fmaj7, Bm7b5,
        // E7, E7): a new part made of the habits of those records. The strings are a rhythm instrument here: octave
        // stabs in a pattern of two bars that pushes (the last stab of the first bar comes a sixteenth before the
        // second, whose downbeat is left to the drum), short ones light and the pushed one leant on; in the gap of
        // every second bar the violins answer with a turn of sixteenths in unison; a run up the five-note scale ends
        // on the last sixteenth before bars 5 and 8; and in colour 2 a high octave grows in over the last two bars.
        static constexpr int kTop[8][2] = { { 76, 79 }, { 77, 81 }, { 74, 77 }, { 76, 79 }, { 76, 81 }, { 74, 77 }, { 76, 80 }, { 76, 80 } };
        static constexpr double kFirst[]  = { 0.0, 1.5, 2.5, 3.75 }, kSecond[] = { 0.75, 1.5 };
        for (int bar = 0; bar < 8; ++bar)
        {
            const bool second = bar % 2 == 1;
            for (double hit : kFirst)
            {
                if (second) break;
                if (bar == 6 && hit > 2.9) continue;                    // (the run has this beat)
                const bool pushed = hit > 3.5;
                const int key = kTop[pushed ? bar + 1 : bar][hit == 0.0 || hit == 2.5 ? 0 : 1];
                chord (4.0 * bar + hit, pushed ? 0.45 : 0.2, { key, key + 12 }, pushed || hit == 0.0 ? kAccent : kPlain - 0.06f);
            }
            for (double hit : kSecond)
            {
                if (! second) break;
                chord (4.0 * bar + hit, 0.2, { kTop[bar][1], kTop[bar][1] + 12 }, kPlain - 0.06f);
            }
            // (the answer: a turn round the chord's top note, detached, and its last note held a little)
            if (second && bar != 3 && bar != 7)
            {
                const int t = kTop[bar][0];
                const int turn[5] = { t, t + 2, t, t - 2, t };
                for (int i = 0; i < 5; ++i) add (4.0 * bar + 2.5 + 0.25 * i, i == 4 ? 0.45 : 0.2, turn[i] + 12, i == 4 ? kPlain + 0.04f : kPlain - 0.1f);
            }
        }
        const int run[4] = { 76, 79, 81, 84 };
        for (int i = 0; i < 4; ++i)
        {
            chord (15.0 + 0.25 * i, 0.2, { run[i], run[i] + 12 }, kPlain - 0.08f + 0.05f * (float) i);
            chord (27.0 + 0.25 * i, 0.2, { run[i] + 4, run[i] + 16 }, kPlain - 0.08f + 0.05f * (float) i);
        }
        chord (24.0, 7.0, { 88, 100 }, kPlain - 0.1f, 1);
        p.beats = 32.5;
    }
    else if (name == "off-beat")
    {   // the chord on every off-beat, tight, its top note a tune of its own from bar to bar; and a lighter bounced run
        // in colour 2 down the scale into the fourth bar
        static constexpr int kHouse[4][3] = { { 53, 57, 60 }, { 55, 59, 62 }, { 57, 60, 64 }, { 52, 55, 59 } };
        static constexpr int kTop[4][4] = { { 72, 72, 77, 76 }, { 74, 74, 79, 77 }, { 76, 76, 81, 79 }, { 76, 74, 71, 76 } };
        for (int bar = 0; bar < 4; ++bar)
            for (int beat = 0; beat < 4; ++beat) chord (4.0 * bar + beat + 0.5, 0.2, { kHouse[bar][0], kHouse[bar][1], kHouse[bar][2], kTop[bar][beat] }, kPlain + (beat == 3 ? 0.14f : 0.0f));
        const int run[8] = { 88, 86, 84, 81, 79, 76, 74, 72 };
        for (int i = 0; i < 8; ++i) add (10.0 + 0.25 * i, 0.2, run[i], kPlain, 1);
    }
    else if (name == "arp")
    {   // sixteenths up and down each chord, two octaves, with the top note of every beat struck harder
        for (int bar = 0; bar < 4; ++bar)
        {
            const int* c = kChords[bar];
            const int steps[8] = { c[0], c[1], c[2], c[0] + 12, c[1] + 12, c[2] + 12, c[1] + 12, c[0] + 12 };
            for (int i = 0; i < 16; ++i) add (4.0 * bar + 0.25 * i, 0.2, steps[i % 8], i % 4 == 3 ? kAccent : kPlain - 0.08f);
        }
    }
    else if (name == "sweep")
    {   // What the violins of a disco record of the late seventies play over the groove, at 122 and in A minor (Am, Am,
        // Dm7, G, C, F, Dm7, E7), in octaves throughout. A new part made of the habits of those records, none of their
        // melodies: a singing line that comes down the scale in long and short notes and is tied over the bar line
        // (bars 1, 3 and 7); short detached answers in the gap the singer would leave (bars 2 and 4); a run up the
        // five-note scale that ends on the last sixteenth before the bar; a high note held over the change of chord
        // (bars 5 and 6); and the leading note at the end, rising into the repeat.
        const struct { double at, len; int key; float vel; } t[] = {
            { 0, 1.58, 81, kPlain + 0.04f }, { 1.5, 0.58, 79, kPlain }, { 2, 1.08, 76, kPlain }, { 3, 0.58, 74, kPlain - 0.04f }, { 3.5, 1.6, 76, kPlain },
            { 6, 0.2, 69, kPlain - 0.06f }, { 6.25, 0.2, 72, kPlain - 0.06f }, { 6.5, 0.2, 74, kPlain - 0.04f }, { 6.75, 0.2, 76, kPlain }, { 7, 0.4, 79, kPlain + 0.04f }, { 7.5, 0.5, 76, kPlain },
            { 8, 1.58, 77, kPlain + 0.04f }, { 9.5, 0.58, 76, kPlain }, { 10, 1.08, 74, kPlain }, { 11, 0.58, 72, kPlain - 0.04f }, { 11.5, 1.6, 74, kPlain },
            { 13.5, 0.4, 71, kPlain - 0.06f }, { 14, 0.4, 74, kPlain - 0.04f }, { 14.5, 0.4, 71, kPlain - 0.06f },
            { 15, 0.24, 72, kPlain - 0.08f }, { 15.25, 0.24, 74, kPlain - 0.04f }, { 15.5, 0.24, 76, kPlain }, { 15.75, 0.3, 79, kPlain + 0.04f },
            { 16, 6.0, 84, kAccent - 0.04f }, { 22.5, 0.58, 81, kPlain }, { 23, 0.58, 79, kPlain }, { 23.5, 0.55, 77, kPlain },
            { 24, 1.58, 77, kPlain + 0.04f }, { 25.5, 0.58, 76, kPlain }, { 26, 1.58, 74, kPlain }, { 27.5, 0.55, 72, kPlain - 0.04f },
            { 28, 1.08, 71, kPlain }, { 29, 0.58, 74, kPlain }, { 29.5, 0.55, 76, kPlain + 0.04f }, { 30, 1.08, 80, kPlain + 0.06f }, { 31, 1.4, 83, kAccent - 0.04f } };
        for (const auto& k : t) { add (k.at, k.len, k.key, k.vel); add (k.at, k.len, k.key - 12, k.vel - 0.08f); }
        p.beats = 33.0;
    }
    else if (name == "ostinato")
    {   // the pattern of a chase: sixteenths with accents in threes, the root and its fifth, and a bar in colour 2 and in colour 3
        const int accents[16] = { 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0 };
        for (int bar = 0; bar < 4; ++bar)
        {
            const int root = kRoots[bar] + 12, colour = bar == 2 ? 1 : bar == 3 ? 2 : 0;
            for (int i = 0; i < 16; ++i)
            {
                if (colour == 2 && i % 4 != 0) continue;
                chord (4.0 * bar + 0.25 * i, colour == 2 ? 0.8 : 0.2, { root, root + 7 }, accents[i] ? kHard : kPlain - 0.12f, colour);
            }
        }
    }
    else if (name == "bed")
    {   // two chords, eight beats each, that hardly move: the second a breath softer
        chord (0.0, 8.2, { 45, 57, 64, 69, 72 }, kPlain - 0.1f);
        chord (8.0, 8.0, { 41, 57, 60, 65, 72 }, kSoft);
    }
    else if (name == "suspense")
    {   // a cluster that shakes, a held bass in colour 3, and two high notes in colour 2 that hang over it
        chord (0.0, 8.0, { 57, 58, 64 }, kSoft); chord (8.0, 8.0, { 56, 59, 60, 65 }, kPlain + 0.1f);
        add (0.0, 16.0, 33, kPlain, 2);
        add (4.0, 6.0, 88, kSoft, 1); add (10.0, 6.0, 91, kSoft, 1);
    }
    else if (name == "hits")
    {   // five hits and the hole after each, a bar of staccato in colour 2, and a tremolo in colour 3 to rise out of it
        const double hits[] = { 0, 1.5, 3, 4, 6 };
        for (int i = 0; i < 5; ++i) chord (hits[i], i == 4 ? 1.8 : 0.9, { 33, 45, 52, 57, 60, 64 }, kHard);
        for (int i = 0; i < 8; ++i) chord (8.0 + 0.5 * i, 0.25, { 45, 52, 57 }, i % 2 == 0 ? kAccent : kPlain, 1);
        chord (12.0, 4.0, { 45, 57, 64, 69, 76 }, kAccent, 2);
    }
    else if (name == "action")
    {   // wood on the strings in sixteenths, a snapped pluck in colour 2 on the turns, and bounced bows in colour 3 for the last bar
        for (int bar = 0; bar < 3; ++bar)
            for (int i = 0; i < 16; ++i)
                if (i % 8 != 7) chord (4.0 * bar + 0.25 * i, 0.15, { 50, 57 }, i % 4 == 0 ? kAccent : kPlain - 0.1f);
        for (int bar = 0; bar < 3; ++bar) add (4.0 * bar + 3.75, 0.25, 38, kHard, 1);
        for (int i = 0; i < 16; ++i) chord (12.0 + 0.25 * i, 0.2, { 50 + (i / 4), 57 + (i / 4) }, kPlain + 0.012f * (float) i, 2);
    }
    else if (name == "glass")
    {   // slow high notes, one after another, that are left to hang, over a low fifth in colour 2
        const int high[] = { 81, 84, 88, 86, 91, 88 };
        for (int i = 0; i < 6; ++i) add (2.5 * i, 4.0, high[i], kSoft + 0.05f * (float) (i % 3));
        chord (0.0, 16.0, { 45, 52 }, kSoft, 1);
    }
    else if (name == "shimmer")
    {   // a high chord that shivers, and a second one that joins it; glass in colour 2 above
        chord (0.0, 16.0, { 69, 76 }, kSoft); chord (6.0, 10.0, { 72, 79, 84 }, kPlain - 0.1f);
        add (9.0, 7.0, 93, kSoft, 1);
    }
    else if (name == "greensleeves")
    {   // "Greensleeves" (English, 16th century), in A minor, for one player: an eighth is half a beat here. The dotted
        // figures are slurred, every bar begins with a new bow.
        const struct { int key; double len; bool slurs; float vel; } t[] = {
            { 69, 0.5, false, kSoft + 0.16f },
            { 72, 1.0, true, kPlain }, { 74, 0.5, false, kPlain }, { 76, 0.75, true, kPlain + 0.06f }, { 77, 0.25, true, kPlain }, { 76, 0.5, false, kPlain },
            { 74, 1.0, true, kPlain }, { 71, 0.5, false, kPlain - 0.06f }, { 67, 0.75, true, kPlain - 0.08f }, { 69, 0.25, true, kPlain - 0.08f }, { 71, 0.5, false, kPlain - 0.04f },
            { 72, 1.0, true, kPlain }, { 69, 0.5, false, kPlain - 0.06f }, { 69, 0.75, true, kPlain - 0.08f }, { 68, 0.25, true, kPlain - 0.1f }, { 69, 0.5, false, kPlain - 0.06f },
            { 71, 1.0, true, kPlain }, { 68, 0.5, false, kPlain - 0.08f }, { 64, 1.0, false, kSoft + 0.14f }, { 69, 0.5, false, kSoft + 0.16f },
            { 72, 1.0, true, kPlain + 0.02f }, { 74, 0.5, false, kPlain + 0.02f }, { 76, 0.75, true, kPlain + 0.1f }, { 77, 0.25, true, kPlain + 0.04f }, { 76, 0.5, false, kPlain },
            { 74, 1.0, true, kPlain }, { 71, 0.5, false, kPlain - 0.06f }, { 67, 0.75, true, kPlain - 0.08f }, { 69, 0.25, true, kPlain - 0.08f }, { 71, 0.5, false, kPlain - 0.04f },
            { 72, 0.75, true, kPlain }, { 71, 0.25, true, kPlain - 0.06f }, { 69, 0.5, false, kPlain - 0.06f }, { 68, 0.75, true, kPlain - 0.1f }, { 66, 0.25, true, kPlain - 0.12f }, { 68, 0.5, false, kPlain - 0.1f },
            { 69, 3.0, false, kSoft + 0.14f } };
        double at = 0.0;
        for (const auto& k : t) { add (at, k.len + (k.slurs ? 0.06 : -0.08), k.key, k.vel); at += k.len; }
        p.beats = at;
    }
    else if (name == "washerwoman")
    {   // "The Irish Washerwoman" (a traditional jig), in G: a beat is three eighths. The first of every three is
        // leant on (which a fiddle lifts into from below), the first two are often slurred, and the last note stands over the open strings.
        // The cuts and the rolls are the player's (StringReader, Frills all the way up): none is written here.
        const int jig[] = { 74,
                            71, 67, 67, 62, 67, 67,   71, 67, 71, 74, 72, 71,   72, 69, 69, 64, 69, 69,   72, 69, 72, 76, 74, 72,
                            71, 67, 67, 62, 67, 67,   71, 67, 71, 74, 72, 71,   72, 71, 72, 69, 74, 72,   71, 67, 67 };
        const double third = 1.0 / 3.0;
        const int count = (int) (sizeof (jig) / sizeof (jig[0]));
        for (int i = 0; i < count; ++i)
        {
            const int inBeat = (i + 2) % 3;                         // (the first note is an upbeat)
            // (the third and the fifth bar begin with a long note in place of three, as fiddlers vary a tune: a note to roll)
            if (i == 13 || i == 25) { add ((i - 1 + 3) * third, 0.95, jig[i], kPlain + 0.04f); i += 2; continue; }
            const bool slurs = inBeat == 0 && (i / 3) % 2 == 0 && i + 1 < count;
            add ((i - 1 + 3) * third, third * (slurs ? 1.15 : 0.8), jig[i], inBeat == 0 ? ((i + 5) % 6 == 0 ? kAccent : kPlain + 0.04f) : kPlain - 0.1f);
        }
        const double last = (count - 1 + 3) * third;
        // (the open strings below ring, and only the note on top is slid into)
        add (last, 2.0, 55, kPlain - 0.1f); add (last, 2.0, 62, kPlain - 0.1f); add (last, 2.0, 67, kAccent);
        p.beats = last + 2.5;
    }
    else if (name == "canon")
    {   // Pachelbel's Canon in D (about 1680), as a quartet plays its beginning: the bass that never changes in the
        // fourth colour, and the three violins coming in two bars apart with the same line, each in a colour of its own.
        const int bass[8]   = { 50, 45, 47, 42, 43, 38, 43, 45 };
        const int first[8]  = { 78, 76, 74, 73, 71, 69, 71, 73 };
        const int second[8] = { 74, 73, 71, 69, 67, 66, 67, 64 };
        const int third[16] = { 62, 66, 69, 67, 66, 62, 66, 64, 62, 59, 62, 69, 67, 71, 69, 67 };
        for (int bar = 0; bar < 6; ++bar) for (int i = 0; i < 4; ++i) add (4.0 * bar + i, 0.94, bass[(4 * bar + i) % 8], kPlain - 0.06f, 3);
        for (int voice = 0; voice < 3; ++voice)
        {
            const double from = 8.0 * voice;
            const float vel = voice == 0 ? kPlain : kPlain - 0.06f;
            for (int i = 0; i < 8; ++i) add (from + i, 0.94, first[i], vel + (i == 0 ? 0.06f : 0.0f), voice);
            if (voice < 2) for (int i = 0; i < 8; ++i) add (from + 8.0 + i, 0.94, second[i], vel, voice);
            if (voice < 1) for (int i = 0; i < 16; ++i) add (from + 16.0 + 0.5 * i, 0.52, third[i], vel + (i % 4 == 0 ? 0.06f : -0.04f), voice);
        }
        add (24.0, 3.0, 38, kPlain, 3); add (24.0, 3.0, 57, kPlain - 0.06f, 2); add (24.0, 3.0, 66, kPlain - 0.06f, 1); add (24.0, 3.0, 74, kPlain, 0);
        p.beats = 28.0;
    }
    else if (name == "all-round")
    {   // what any section is asked for in one song: a bar of short chords, a held chord, a tune that is slurred, and short notes to end
        for (int i = 0; i < 8; ++i) chord (0.5 * i, 0.25, { 57, 60, 64 }, i % 4 == 0 ? kAccent : kPlain);
        chord (4.0, 4.0, { 53, 57, 60, 65 }, kPlain);
        const int tune[]   = { 72, 74, 76, 79, 77, 76, 74, 72 };
        const double len[] = { 1, 1, 1.5, 0.5, 1, 1, 1, 1 };
        double at = 8.0;
        for (int i = 0; i < 8; ++i) { add (at, len[i] + 0.08, tune[i], kPlain); at += len[i]; }
        chord (8.0, 8.0, { 48, 55, 64 }, kSoft + 0.1f);
        for (int i = 0; i < 4; ++i) chord (16.0 + 0.5 * i, 0.25, { 55, 59, 62 }, kPlain);
        chord (18.0, 2.0, { 48, 55, 60, 64, 72 }, kAccent);
        p.beats = 20.0;
    }
    return p;
}

/** The phrase as a preset plays it. */
inline Phrase phraseOf (const Job& job)
{
    Phrase p = phrase (job.phrase);
    for (auto& k : p.notes) k.note += job.transpose;
    return p;
}

} // namespace jousimies::phrases
