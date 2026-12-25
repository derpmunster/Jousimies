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

/** What a preset plays: the phrase, the tempo of its genre, and how far up or down. */
struct Job { const char* preset; const char* phrase; double bpm; int transpose; };

inline constexpr float kPlain = 0.78f, kSoft = 0.5f, kSofter = 0.3f, kAccent = 0.92f, kHard = 1.0f;

inline constexpr Job kJobs[] = {
    // Pop and ballad
    { "Pop Vocal Pad Strings",     "pad",          96.0,   0 },
    { "Pop Chorus Lift",           "lift",        110.0,   0 },
    { "Pop Verse Quartet",         "quartet",      84.0,   0 },
    { "Pop Octave Hook",           "hook",        118.0,   0 },
    { "Ballad Swell Strings",      "pad",          68.0,  -2 },
    { "Pop Pizzicato Bounce",      "bounce",      108.0,   0 },
    // Hip-hop, trap and R&B
    { "Trap Dark Staccato",        "dark riff",   140.0,   0 },
    { "Trap Pizzicato Melody",     "trap melody", 140.0,   0 },
    { "R&B Spiccato Riff",         "riff",         92.0,   0 },
    { "Soul Section Slides",       "soul",         88.0,   0 },
    { "Trap Tremolo Tension",      "tension",     130.0,   0 },
    { "Boom Bap Chamber Stabs",    "chops",        90.0,   0 },
    // House, disco and trance
    { "Disco Stabs",               "disco",       122.0,   0 },
    { "House Off-Beat Staccato",   "off-beat",    124.0,   0 },
    { "Breakdown Pad Strings",     "pad",         128.0,   3 },
    { "Trance Run and Tremolo",    "run",         138.0,   0 },
    { "Trance Pluck Arp",          "arp",         138.0,   0 },
    { "Disco Lush Section",        "sweep",       120.0,   0 },
    // Film, game and trailer
    { "Film Ostinato Low",         "ostinato",    120.0, -12 },
    { "Film Ostinato High",        "ostinato",    126.0,  12 },
    { "Film Legato Violins",       "theme",        72.0,  12 },
    { "Film Legato Cellos",        "theme",        66.0, -12 },
    { "Film Sul Tasto Bed",        "bed",          60.0,   0 },
    { "Film Suspense Tremolo",     "suspense",     80.0,   0 },
    { "Trailer Marcato Hits",      "hits",        100.0,   0 },
    { "Action Col Legno",          "action",      132.0,   0 },
    // Indie, folk and singer-songwriter
    { "Indie Close Violin",        "greensleeves", 84.0,   0 },
    { "Indie Solo Cello",          "tune",         80.0, -12 },
    { "Folk Uneven Quartet",       "quartet",      92.0,   2 },
    { "Folk Fiddle Slides",        "washerwoman", 112.0,   0 },
    { "Indie Warm Pizzicato",      "bounce",       96.0,  -5 },
    // Ambient and modern classical
    { "Ambient Harmonics",         "glass",        60.0,   0 },
    { "Ambient Slow Swell",        "bed",          50.0,  -3 },
    { "Felt Quiet Quartet",        "quartet",      60.0,  -2 },
    { "Ambient Tremolo Shimmer",   "shimmer",      60.0,   0 },
    { "Modern Classical Sul Tasto", "bed",         66.0,   5 },
    // Ensembles by size
    { "All-Round Solo Violin",     "nachtmusik solo", 132.0, 0 },
    { "All-Round Quartet",         "canon",        72.0,   0 },
    { "All-Round Chamber Strings", "nachtmusik",  132.0,   0 },
    { "All-Round Full Section",    "all-round",   104.0,   0 },
    // The one for a whole arrangement
    { "Intelligent Strings",       "nachtmusik",  132.0,   0 },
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
    {   // a hook in octaves: detached eighths and quarters, then one long note to land on
        const int tune[]   = { 76, 76, 79, 76, 81, 79, 76, 74, 76, 76, 79, 76, 84, 83, 81 };
        const double len[] = { 0.5, 0.5, 0.5, 0.5, 1, 0.5, 0.5, 1, 0.5, 0.5, 0.5, 0.5, 1, 1, 4 };
        double at = 0.0;
        for (int i = 0; i < 15; ++i) { const double l = i == 14 ? len[i] : len[i] * 0.8; add (at, l, tune[i], kPlain); add (at, l, tune[i] - 12, kPlain); at += len[i]; }
        p.beats = at;
    }
    else if (name == "bounce")
    {   // a plucked figure that bounces along, two bars of it twice, and a held third in colour 2 over the second time
        for (int bar = 0; bar < 4; ++bar)
        {
            const int* c = kChords[bar];
            const int figure[8] = { c[0] - 12, c[1], c[2], c[1], c[0], c[2], c[1] + 12, c[2] };
            for (int i = 0; i < 8; ++i) add (4.0 * bar + 0.5 * i, 0.3, figure[i], i % 4 == 0 ? kAccent : kPlain - 0.1f);
        }
        add (8.0, 3.9, 72, kSoft + 0.1f, 1); add (12.0, 3.9, 71, kSoft + 0.1f, 1);
    }
    else if (name == "dark riff")
    {   // half-time trap at 140: low eighths with holes in them, a held root in colour 2 for the last bar, and a shake in colour 3
        const double hits[] = { 0, 0.75, 1.5, 3, 3.5, 4, 4.75, 5.5, 7, 7.25, 7.5, 8, 8.75, 9.5, 11, 11.5 };
        const int    keys[] = { 45, 45, 48, 45, 44, 45, 45, 48, 52, 50, 48, 41, 41, 45, 41, 40 };
        for (int i = 0; i < 16; ++i) { add (hits[i], 0.4, keys[i], i % 4 == 0 ? kHard : kPlain); add (hits[i], 0.4, keys[i] + 12, i % 4 == 0 ? kAccent : kPlain - 0.1f); }
        add (12.0, 3.0, 45, kPlain, 1); add (12.0, 3.0, 57, kPlain, 1);
        add (15.0, 1.0, 64, kAccent, 2);
    }
    else if (name == "trap melody")
    {   // a minor melody of eighths and sixteenths, two bars, said twice with another ending; the last note is struck hard
        const double at[]  = { 0, 0.5, 1, 1.75, 2, 3, 3.25, 3.5, 4, 4.5, 5, 5.75, 6, 7 };
        const int    key[] = { 69, 72, 76, 74, 72, 69, 71, 72, 68, 71, 76, 74, 71, 68 };
        for (int rep = 0; rep < 2; ++rep)
            for (int i = 0; i < 14; ++i) add (8.0 * rep + at[i], i % 5 == 4 ? 0.9 : 0.35, key[i] + (rep == 1 && i >= 11 ? 1 : 0), kPlain - (i % 2 == 1 ? 0.12f : 0.0f));
        add (15.5, 0.5, 81, kHard);
    }
    else if (name == "riff")
    {   // sixteenths that skip, as a guitar would chop them, with a bowed answer in colour 2 at the end of every second bar
        const int pattern[16] = { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0 };
        for (int bar = 0; bar < 4; ++bar)
            for (int i = 0; i < 16; ++i)
                if (pattern[i]) chord (4.0 * bar + 0.25 * i, 0.2, { kChords[bar][1] + 12, kChords[bar][2] + 12 }, i % 4 == 0 ? kAccent : kPlain - 0.1f);
        add (6.0, 1.9, 76, kPlain, 1); add (14.0, 1.9, 79, kPlain, 1);
    }
    else if (name == "soul")
    {   // a section answering a singer: a line that slides between its notes, and a long note that slides up a tone near its end
        const int tune[]   = { 64, 67, 69, 72, 71, 67, 69, 64, 67, 72, 76, 74 };
        const double len[] = { 1, 0.5, 1.5, 1, 1, 0.5, 2.5, 1, 1, 1, 1, 4 };
        double at = 0.0;
        for (int i = 0; i < 12; ++i) { add (at, len[i] + (i != 6 && i != 11 ? 0.12 : -0.2), tune[i], kPlain); add (at, len[i] + (i != 6 && i != 11 ? 0.12 : -0.2), tune[i] + 12, kPlain - 0.08f); at += len[i]; }
        for (int i = 0; i <= 20; ++i) for (const int which : { 22, 23 }) p.bends.push_back ({ 14.5 + 0.3 * i / 20.0, which, 2.0f * (float) (i * i * (60 - 2 * i)) / 8000.0f });      // (a short slide note, eased at both ends)
        p.beats = at;
    }
    else if (name == "tension")
    {   // a chord that shakes and grows by its keys: soft, plain, hard; then two stabs in colour 3
        chord (0.0, 4.0, { 57, 60, 64 }, kSofter); chord (4.0, 4.0, { 57, 60, 65 }, kPlain); chord (8.0, 6.0, { 56, 59, 64, 68 }, kHard);
        add (0.0, 14.0, 45, kPlain, 1);
        chord (14.5, 0.25, { 45, 57, 64, 69 }, kHard, 2); chord (15.25, 0.25, { 45, 57, 64, 69 }, kHard, 2);
    }
    else if (name == "chops")
    {   // chords of a beat and of half a beat, as cut from a record, and a long one to end each two bars
        for (int half = 0; half < 2; ++half)
        {
            const double at = 8.0 * half; const int* a = kChords[half * 2]; const int* b = kChords[half * 2 + 1];
            chord (at, 0.9, { a[0], a[1], a[2] }, kPlain); chord (at + 1.5, 0.45, { a[0], a[1], a[2] }, kPlain); chord (at + 2.5, 0.45, { a[0], a[1], a[2] }, kAccent);
            chord (at + 3.0, 0.9, { b[0], b[1], b[2] }, kPlain); chord (at + 4.5, 3.3, { b[0], b[1], b[2] }, kPlain - 0.1f);
        }
    }
    else if (name == "disco")
    {   // stabs on the off-beats in octaves, and at the end of every two bars a run up the scale into a chord in colour 2 that is held and falls
        for (int bar = 0; bar < 4; ++bar)
        {
            const int* c = kChords[bar];
            const double at = 4.0 * bar;
            for (double off : { 0.5, 1.5, 2.25, 2.75 }) if (! (bar % 2 == 1 && off > 2.0)) chord (at + off, 0.22, { c[1] + 12, c[2] + 12, c[1] + 24 }, kAccent);
            if (bar % 2 == 1)
            {
                // (a run of sixteenths up the scale into the held chord, as disco sections play it, and the chord falls)
                const int top = c[1] + 24;
                int run[6], k = 6;
                for (int note = top - 1; k > 0; --note) { const int step = ((note - 57) % 12 + 12) % 12; if (step == 0 || step == 2 || step == 3 || step == 5 || step == 7 || step == 8 || step == 10) run[--k] = note; }
                for (int i = 0; i < 6; ++i) add (at + 1.0 + 0.25 * i, 0.2, run[i], kPlain - 0.12f + 0.04f * (float) i);
                chord (at + 2.5, 1.2, { c[1] + 12, c[2] + 12, top }, kAccent, 1);
            }
        }
    }
    else if (name == "off-beat")
    {   // the chord on every off-beat, tight, and a lighter bounced run in colour 2 into the fourth bar
        for (int bar = 0; bar < 4; ++bar)
            for (int beat = 0; beat < 4; ++beat) chord (4.0 * bar + beat + 0.5, 0.2, { kChords[bar][0], kChords[bar][1], kChords[bar][2] }, kPlain + (beat == 3 ? 0.14f : 0.0f));
        const int run[8] = { 69, 71, 72, 74, 76, 77, 79, 81 };
        for (int i = 0; i < 8; ++i) add (10.0 + 0.25 * i, 0.2, run[i], kPlain, 1);
    }
    else if (name == "run")
    {   // a scale in sixteenths up to the top, one pitch hammered eight times in a beat, and a tremolo in colour 2 held into the drop
        const int scale[] = { 57, 59, 60, 62, 64, 65, 67, 69, 71, 72, 74, 76, 77, 79, 81, 83 };
        for (int i = 0; i < 16; ++i) add (0.25 * i, 0.2, scale[i], kPlain);
        for (int i = 0; i < 16; ++i) add (4.0 + 0.25 * i, 0.2, scale[i] + (i >= 8 ? 12 : 0) - (i >= 8 ? 14 : 0) + 12, kPlain + 0.1f);
        for (int i = 0; i < 16; ++i) add (8.0 + 0.125 * i, 0.1, 84, kAccent);
        chord (8.0, 8.0, { 69, 76, 81, 88 }, kPlain, 1);      // (it comes in under the hammered note and grows: nothing is swapped)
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
    {   // high lines over a groove: a long note, a quick climb that glides, and the answer a third lower
        const int tune[]   = { 81, 83, 84, 88, 86, 84, 79, 81, 83, 86, 84, 83, 81 };
        const double len[] = { 3, 0.5, 0.5, 2, 1, 1, 3, 0.5, 0.5, 2, 1, 1, 4 };
        double at = 0.0;
        for (int i = 0; i < 13; ++i) { add (at, len[i] + (i < 12 ? 0.1 : 0.0), tune[i], kPlain); add (at, len[i] + (i < 12 ? 0.1 : 0.0), tune[i] - (i % 2 == 0 ? 3 : 4), kPlain - 0.1f); at += len[i]; }
        p.beats = at;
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
    else if (name == "theme")
    {   // a theme of eight bars in three: it rises, turns with a grace note and comes home, and every note overlaps the next
        const int tune[]   = { 57, 60, 64, 62, 60, 59, 60, 64, 69, 67, 64, 65, 64, 62, 60, 59, 57 };
        const double len[] = { 2, 1, 3, 1, 1, 1, 2, 1, 3, 2, 1, 1.5, 0.5, 1, 2, 1, 5 };
        double at = 0.0;
        for (int i = 0; i < 17; ++i)
        {
            if (i == 8) add (at - 0.12, 0.12, 67, kSoft);                  // (a grace note into the top of the line)
            add (at, len[i] + (i < 16 ? 0.1 : 0.0), tune[i], i >= 7 && i <= 9 ? kAccent : i >= 15 ? kSoft : kPlain);
            at += len[i];
        }
        p.beats = at;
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
    else if (name == "tune")
    {   // a song without words for one player: slurred pairs, a grace note, a long note after a rest, two short ones to close
        const struct { double at, len; int key; float vel; } t[] = {
            { 0, 1.1, 57, kPlain }, { 1, 1.0, 60, kPlain }, { 2, 2.1, 64, kPlain }, { 4, 0.6, 62, kPlain }, { 4.5, 0.6, 60, kPlain }, { 5, 1.9, 59, kPlain },
            { 7.88, 0.12, 62, kSoft }, { 8, 3.0, 64, kPlain }, { 12, 1.1, 69, kAccent }, { 13, 1.1, 67, kPlain }, { 14, 0.6, 64, kPlain }, { 14.5, 0.6, 62, kPlain }, { 15, 2.5, 60, kSoft },
            { 18.5, 3.0, 57, kSoft }, { 22, 0.3, 52, kPlain }, { 22.5, 0.3, 57, kPlain } };
        for (const auto& k : t) add (k.at, k.len, k.key, k.vel);
        p.beats = 24.0;
    }
    else if (name == "fiddle")
    {   // a reel: eighths that are bowed in pairs, a shake on the open string, and a slide up into the last note
        const int reel[16] = { 69, 71, 73, 76, 73, 71, 69, 66, 64, 66, 69, 71, 73, 71, 69, 64 };
        for (int rep = 0; rep < 2; ++rep)
            for (int i = 0; i < 16; ++i) add (8.0 * rep + 0.5 * i, i % 2 == 0 ? 0.56 : 0.4, reel[i] + (rep == 1 && i >= 12 ? 3 : 0), i % 4 == 0 ? kAccent : kPlain - 0.08f);
        for (int i = 0; i < 8; ++i) add (16.0 + 0.125 * i, 0.1, 76, kPlain);
        add (17.0, 3.0, 79, kPlain);
        for (int i = 0; i <= 20; ++i) p.bends.push_back ({ 17.0 + 0.25 * i / 20.0, (int) n.size() - 1, -1.0f + (float) (i * (40 - i)) / 400.0f });      // (from a semitone below, landing softly)
        p.beats = 20.0;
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
        // leant on, the first two are often slurred, and the last note is slid into from a semitone below.
        const int jig[] = { 74,
                            71, 67, 67, 62, 67, 67,   71, 67, 71, 74, 72, 71,   72, 69, 69, 64, 69, 69,   72, 69, 72, 76, 74, 72,
                            71, 67, 67, 62, 67, 67,   71, 67, 71, 74, 72, 71,   72, 71, 72, 69, 74, 72,   71, 67, 67 };
        const double third = 1.0 / 3.0;
        const int count = (int) (sizeof (jig) / sizeof (jig[0]));
        for (int i = 0; i < count; ++i)
        {
            const int inBeat = (i + 2) % 3;                         // (the first note is an upbeat)
            const bool slurs = inBeat == 0 && (i / 3) % 2 == 0 && i + 1 < count;
            add ((i - 1 + 3) * third, third * (slurs ? 1.15 : 0.8), jig[i], inBeat == 0 ? ((i + 5) % 6 == 0 ? kAccent : kPlain + 0.04f) : kPlain - 0.1f);
        }
        const double last = (count - 1 + 3) * third;
        add (last, 2.0, 67, kPlain); add (last, 2.0, 62, kPlain - 0.08f);
        for (int i = 0; i <= 20; ++i) p.bends.push_back ({ last + 0.25 * i / 20.0, (int) n.size() - 2, -1.0f + (float) (i * (40 - i)) / 400.0f });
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
    else if (name == "nachtmusik" || name == "nachtmusik solo")
    {   // The first four bars of Mozart's "Eine kleine Nachtmusik" (1787): quarters that are bowed and eighths that are
        // short, by all in octaves (or by one violin), and then a chord that is held and swells.
        const bool solo = name == "nachtmusik solo";
        const struct { double at, len; int key; float vel; } t[] = {
            { 0, 0.9, 67, kAccent }, { 1.5, 0.4, 62, kPlain }, { 2, 0.9, 67, kPlain + 0.06f }, { 3.5, 0.4, 62, kPlain },
            { 4, 0.4, 67, kPlain }, { 4.5, 0.4, 62, kPlain - 0.04f }, { 5, 0.4, 67, kPlain }, { 5.5, 0.4, 71, kPlain + 0.04f }, { 6, 1.2, 74, kAccent },
            { 8, 0.9, 72, kAccent - 0.04f }, { 9.5, 0.4, 69, kPlain }, { 10, 0.9, 72, kPlain + 0.04f }, { 11.5, 0.4, 69, kPlain },
            { 12, 0.4, 72, kPlain }, { 12.5, 0.4, 69, kPlain - 0.04f }, { 13, 0.4, 66, kPlain - 0.04f }, { 13.5, 0.4, 69, kPlain }, { 14, 1.2, 62, kPlain + 0.06f } };
        for (const auto& k : t) { add (k.at, k.len, k.key, k.vel); if (! solo) { add (k.at, k.len, k.key - 12, k.vel - 0.06f); add (k.at, k.len, k.key - 24, k.vel - 0.08f); } }
        if (solo) add (16.0, 6.0, 79, kSoft + 0.1f);
        else      chord (16.0, 6.0, { 43, 55, 62, 71, 79 }, kSoft + 0.1f);
        p.beats = 23.0;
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
