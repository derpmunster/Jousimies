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
    { "Pop Verse Quartet",         "emperor",      66.0,   0 },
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
    { "Indie Solo Cello",          "swan",         84.0,   0 },
    { "Folk Uneven Quartet",       "quartet",      92.0,   2 },
    { "Folk Fiddle Slides",        "washerwoman", 112.0,   0 },
    { "Indie Warm Pizzicato",      "air",          60.0,   0 },
    // Ambient and modern classical
    { "Ambient Harmonics",         "glass",        60.0,   0 },
    { "Ambient Slow Swell",        "bed",          50.0,  -3 },
    { "Felt Quiet Quartet",        "quartet",      60.0,  -2 },
    { "Ambient Tremolo Shimmer",   "shimmer",      60.0,   0 },
    { "Modern Classical Sul Tasto", "bed",         66.0,   5 },
    // Ensembles by size
    { "All-Round Solo Violin",     "nachtmusik solo", 132.0, 0 },
    { "All-Round Quartet",         "canon",        72.0,   0 },
    { "All-Round Chamber Strings", "spring",      100.0,   0 },
    { "All-Round Full Section",    "all-round",   104.0,   0 },
    // The one for a whole arrangement
    { "Intelligent Strings",       "spring",      100.0,   0 },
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
    else if (name == "emperor")
    {   // The theme of the slow movement of Haydn's quartet op. 76 no. 3 (1797), its first four bars, set simply in four
        // parts and written down from memory: the tune slurred in pairs, the others in halves and quarters.
        const struct { int key; double len; bool slurs; } tune[] = {
            { 67, 1.5, true }, { 69, 0.5, false }, { 71, 1, true }, { 69, 1, false },   { 72, 1, true }, { 71, 1, false }, { 69, 0.5, true }, { 66, 0.5, false }, { 67, 1, false },
            { 76, 1, true }, { 74, 1, false }, { 72, 1, true }, { 71, 1, false },   { 69, 1, false }, { 71, 0.5, true }, { 67, 0.5, false }, { 74, 2, false } };
        double at = 0.0;
        for (const auto& k : tune) { add (at, k.len + (k.slurs ? 0.07 : -0.08), k.key, kPlain); at += k.len; }
        // (second violin, viola and cello: a note to a beat, or to two)
        const struct { double at, len; int second, viola, cello; } under[] = {
            { 0, 2, 62, 59, 55 }, { 2, 1, 62, 59, 55 }, { 3, 1, 66, 57, 50 },   { 4, 1, 64, 55, 48 }, { 5, 1, 62, 55, 47 }, { 6, 1, 62, 57, 50 }, { 7, 1, 62, 59, 43 },
            { 8, 1, 67, 60, 48 }, { 9, 1, 67, 62, 47 }, { 10, 1, 64, 60, 45 }, { 11, 1, 62, 59, 43 },   { 12, 1, 66, 60, 50 }, { 13, 1, 64, 59, 52 }, { 14, 2, 66, 57, 50 } };
        for (const auto& k : under) { add (k.at, k.len - 0.06, k.second, kSoft + 0.12f); add (k.at, k.len - 0.06, k.viola, kSoft + 0.12f); add (k.at, k.len - 0.04, k.cello, kPlain - 0.08f); }
        p.beats = 16.5;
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
    {   // half-time trap at 140: a low figure with a roll of sixteenths in it, answered a third lower; a held root in colour 2
        // for the last bar, and a shake in colour 3
        const double hits[] = { 0, 0.5, 0.75, 1.5, 2.5, 3, 3.25, 3.5 };
        const int    keys[2][8] = { { 45, 45, 45, 48, 45, 52, 50, 48 }, { 41, 41, 41, 45, 41, 40, 40, 43 } };
        for (int bar = 0; bar < 3; ++bar)
            for (int i = 0; i < 8; ++i)
            {
                const int key = keys[bar % 2][i] + (bar == 2 && i >= 5 ? 2 : 0);
                const float vel = i == 0 || i == 5 ? kHard : i == 1 || i == 2 || i == 6 ? kPlain - 0.12f : kPlain;
                add (4.0 * bar + hits[i], 0.3, key, vel); add (4.0 * bar + hits[i], 0.3, key + 12, vel - 0.08f);
            }
        add (12.0, 3.0, 45, kPlain, 1); add (12.0, 3.0, 57, kPlain, 1);
        add (15.0, 1.0, 64, kAccent, 2);
    }
    else if (name == "trap melody")
    {   // a plucked tune in A minor that steps down bar by bar (a sequence, as tunes of this kind are made), and comes home
        // on a hard high note
        const int    key[4][7] = { { 69, 72, 76, 74, 72, 71, 0 }, { 68, 71, 74, 72, 71, 69, 0 }, { 65, 69, 72, 71, 69, 68, 71 }, { 69, 76, 0, 0, 0, 0, 0 } };
        const double len[7]    = { 0.5, 0.5, 1, 0.5, 0.5, 1, 0 };
        for (int bar = 0; bar < 4; ++bar)
        {
            double at = 4.0 * bar;
            for (int i = 0; i < 7; ++i)
            {
                if (key[bar][i] == 0) break;
                const double l = bar == 2 && i >= 5 ? 0.5 : len[i];
                add (at, l >= 1.0 ? 0.9 : 0.35, key[bar][i], i == 2 ? kPlain + 0.08f : i % 2 == 1 ? kPlain - 0.12f : kPlain);
                at += l;
            }
        }
        add (14.0, 1.0, 81, kHard);
    }
    else if (name == "riff")
    {   // a riff of sixteenths in D minor with holes in it, as a guitar would pick it, a tone lower every second bar; a
        // bowed answer in colour 2 at the end of every second bar
        const int bar0[16] = { 74, 0, 77, 74, 0, 69, 0, 72, 74, 0, 77, 79, 0, 77, 74, 0 };
        for (int bar = 0; bar < 4; ++bar)
            for (int i = 0; i < 16; ++i)
                if (bar0[i] != 0 && ! (bar % 2 == 1 && i >= 8))
                    add (4.0 * bar + 0.25 * i, 0.2, bar0[i] - (bar % 2 == 1 ? 2 : 0), i % 4 == 0 ? kAccent : kPlain - 0.1f);
        add (6.0, 1.9, 81, kPlain, 1); add (14.0, 1.9, 77, kPlain, 1);
    }
    else if (name == "soul")
    {   // a section answering a singer, in octaves: short lines whose notes overlap, so that the hand shifts under one
        // bow, a rest, and a long high note to end on (which a section slides into from below)
        const struct { double at, len; int key; } t[] = {
            { 0, 1.1, 71 }, { 1, 0.6, 74 }, { 1.5, 1.6, 76 }, { 3, 0.9, 79 },
            { 4, 0.6, 78 }, { 4.5, 0.6, 76 }, { 5, 1.1, 74 }, { 6, 1.8, 71 },
            { 9, 0.6, 69 }, { 9.5, 0.6, 71 }, { 10, 1.1, 74 }, { 11, 0.9, 76 },
            { 12, 1.1, 79 }, { 13, 0.6, 81 }, { 13.5, 0.6, 79 }, { 14, 1.6, 76 },
            { 17, 4.0, 83 } };
        for (const auto& k : t) { add (k.at, k.len, k.key, kPlain); add (k.at, k.len, k.key - 12, kPlain - 0.08f); }
        p.beats = 21.5;
    }
    else if (name == "tension")
    {   // a chord that shakes and grows by its keys: soft, plain, hard; then two stabs in colour 3
        chord (0.0, 4.0, { 57, 60, 64 }, kSofter); chord (4.0, 4.0, { 57, 60, 65 }, kPlain); chord (8.0, 6.0, { 56, 59, 64, 68 }, kHard);
        add (0.0, 14.0, 45, kPlain, 1);
        chord (14.5, 0.25, { 45, 57, 64, 69 }, kHard, 2); chord (15.25, 0.25, { 45, 57, 64, 69 }, kHard, 2);
    }
    else if (name == "chops")
    {   // four jazz chords without their roots, as cut from a record: a stab on the one, two short ones around the
        // third beat, a stab that leans into the next bar, and a long bowed chord to end on
        static constexpr int kJazz[4][4] = { { 53, 57, 60, 64 }, { 53, 57, 59, 64 }, { 52, 55, 59, 62 }, { 52, 55, 58, 61 } };
        for (int bar = 0; bar < 4; ++bar)
        {
            const double at = 4.0 * bar; const int* c = kJazz[bar];
            chord (at, 0.9, { c[0], c[1], c[2], c[3] }, kPlain);
            chord (at + 1.5, 0.4, { c[0], c[1], c[2], c[3] }, kPlain - 0.08f); chord (at + 2.0, 0.4, { c[0], c[1], c[2], c[3] }, kAccent);
            if (bar < 3) chord (at + 3.5, 0.45, { kJazz[bar + 1][0], kJazz[bar + 1][1], kJazz[bar + 1][2], kJazz[bar + 1][3] }, kPlain);
        }
        chord (15.0, 3.0, { 50, 57, 60, 65 }, kPlain - 0.1f);
        p.beats = 18.5;
    }
    else if (name == "disco")
    {   // what a disco section is there for: stabs on the off-beats in octaves; a run of four sixteenths up the pentatonic
        // scale that ends on the last sixteenth before the bar; and in colour 2 a held octave that is let fall, then a
        // fall on every beat of the last bar
        for (int bar = 0; bar < 4; ++bar)
        {
            const int* c = kChords[bar];
            const double at = 4.0 * bar;
            for (double off : { 0.5, 1.5, 2.5 }) if (bar < 3) chord (at + off, 0.22, { c[1] + 12, c[2] + 12, c[1] + 24 }, kAccent);
        }
        const int run[4] = { 76, 79, 81, 84 };
        for (int i = 0; i < 4; ++i) { add (3.0 + 0.25 * i, 0.2, run[i], kPlain - 0.1f + 0.05f * (float) i); add (11.0 + 0.25 * i, 0.2, run[i] + 3, kPlain - 0.1f + 0.05f * (float) i); }
        chord (4.0, 1.4, { 76, 88 }, kAccent, 1);
        for (int beat = 0; beat < 4; ++beat) chord (12.0 + beat, 0.4, { 79 - 2 * beat, 91 - 2 * beat }, kAccent - 0.03f * (float) beat, 1);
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
    else if (name == "run")
    {   // two bars of broken chords in sixteenths, a scale that climbs a bar long, one pitch hammered eight times in a
        // beat, and a tremolo in colour 2 that comes in under it and is held into the drop
        static constexpr int kBroken[2][3] = { { 69, 76, 81 }, { 65, 72, 77 } };
        for (int bar = 0; bar < 2; ++bar)
            for (int i = 0; i < 16; ++i) { const int which[4] = { 0, 1, 2, 1 }; add (4.0 * bar + 0.25 * i, 0.2, kBroken[bar][which[i % 4]] + (i >= 8 && i % 4 == 2 ? 3 : 0), i % 4 == 2 ? kAccent : kPlain - 0.08f); }
        const int scale[16] = { 67, 69, 71, 72, 74, 76, 77, 79, 81, 83, 84, 86, 88, 86, 88, 91 };
        for (int i = 0; i < 16; ++i) add (8.0 + 0.25 * i, 0.2, scale[i], kPlain + 0.012f * (float) i);
        for (int i = 0; i < 16; ++i) add (12.0 + 0.125 * i, 0.1, 93, kAccent);
        chord (12.0, 8.0, { 69, 76, 81, 88 }, kPlain, 1);      // (it comes in under the hammered note and grows: nothing is swapped)
        p.beats = 20.5;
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
    {   // a high line in octaves over a groove: a long note, a run up the pentatonic scale into the next one, a turn, and
        // the same again a step higher, ending on the top
        const struct { double at, len; int key; } t[] = {
            { 0, 3.0, 76 }, { 3, 0.24, 79 }, { 3.25, 0.24, 81 }, { 3.5, 0.24, 84 }, { 3.75, 0.24, 86 },
            { 4, 2.6, 88 }, { 6.5, 0.6, 86 }, { 7, 1.1, 84 },
            { 8, 3.0, 81 }, { 11, 0.24, 84 }, { 11.25, 0.24, 86 }, { 11.5, 0.24, 88 }, { 11.75, 0.24, 91 },
            { 12, 4.0, 93 } };
        for (const auto& k : t) { add (k.at, k.len, k.key, kPlain); add (k.at, k.len, k.key - 12, kPlain - 0.1f); }
        p.beats = 16.5;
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
    {   // a theme of seven bars in D minor that moves by step more than by leap: slurred within the bar, a new bow at
        // every bar line, the top of the line played out and the end soft
        const struct { int key; double len; float vel; } t[] = {
            { 62, 2, kPlain }, { 65, 1, kPlain }, { 69, 1, kPlain },   { 67, 3, kPlain }, { 65, 0.5, kPlain - 0.06f }, { 64, 0.5, kPlain - 0.06f },
            { 65, 2, kPlain }, { 69, 1, kPlain + 0.04f }, { 74, 1, kAccent },   { 72, 3, kAccent }, { 70, 1, kPlain },
            { 69, 2, kPlain }, { 67, 1, kPlain - 0.04f }, { 65, 1, kPlain - 0.04f },   { 64, 3, kPlain - 0.06f }, { 61, 1, kSoft + 0.1f },
            { 62, 5, kSoft + 0.1f } };
        double at = 0.0;
        for (const auto& k : t)
        {
            const double next = at + k.len, bar = std::floor (next / 4.0 + 1.0e-9) * 4.0;
            add (at, k.len + (std::abs (next - bar) < 1.0e-6 ? -0.06 : 0.1), k.key, k.vel);       // (a new bow at the bar line)
            at = next;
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
    else if (name == "swan")
    {   // The opening of "The Swan" from Saint-Saens' "Carnival of the Animals" (1886), for one cello, written down from
        // memory: six quarters to the bar, one bow to a bar, everything sung.
        const struct { int key; double len; float vel; } t[] = {
            { 67, 2, kPlain }, { 66, 1, kPlain - 0.04f }, { 59, 1, kPlain - 0.06f }, { 64, 1, kPlain }, { 62, 1, kPlain - 0.04f },
            { 55, 3, kPlain - 0.06f }, { 57, 1, kPlain - 0.04f }, { 59, 1, kPlain }, { 60, 1, kPlain + 0.04f },
            { 67, 2, kPlain + 0.06f }, { 66, 1, kPlain }, { 59, 1, kPlain - 0.06f }, { 64, 1, kPlain }, { 62, 1, kPlain - 0.04f },
            { 55, 3, kPlain - 0.08f }, { 57, 1, kPlain - 0.06f }, { 59, 1, kPlain - 0.04f }, { 60, 1, kPlain },
            { 62, 6, kSoft + 0.14f } };
        double at = 0.0;
        for (const auto& k : t)
        {
            const double next = at + k.len, bar = std::floor (next / 6.0 + 1.0e-9) * 6.0;
            add (at, k.len + (std::abs (next - bar) < 1.0e-6 ? -0.08 : 0.08), k.key, k.vel);
            at = next;
        }
        p.beats = at + 0.5;
    }
    else if (name == "air")
    {   // The beginning of the Air from Bach's third orchestral suite (about 1730), written down from memory: the bass
        // that walks in octaves is plucked, and the tune is bowed in colour 2.
        const int bass[16] = { 50, 62, 61, 49, 47, 59, 57, 45, 43, 55, 56, 44, 45, 57, 55, 43 };
        for (int i = 0; i < 16; ++i) add (0.5 * i, 0.4, bass[i], i % 4 == 0 ? kPlain : kPlain - 0.1f);
        add (8.0, 0.4, 42, kPlain); add (8.5, 0.4, 54, kPlain - 0.1f); add (9.0, 1.5, 50, kPlain - 0.06f);
        const struct { int key; double len; float vel; } t[] = {
            { 78, 4.5, kSoft + 0.16f }, { 83, 0.5, kPlain }, { 79, 0.5, kPlain - 0.04f }, { 76, 0.25, kPlain - 0.06f }, { 74, 0.25, kPlain - 0.06f },
            { 73, 0.25, kPlain - 0.06f }, { 74, 0.25, kPlain - 0.06f }, { 73, 1.0, kPlain - 0.04f }, { 69, 0.5, kSoft + 0.14f }, { 81, 2.5, kPlain } };
        double at = 0.0;
        for (int i = 0; i < 10; ++i) { add (at, t[i].len + (i == 0 || i == 7 || i == 9 ? -0.05 : 0.06), t[i].key, t[i].vel, 1); at += t[i].len; }
        p.beats = 11.0;
    }
    else if (name == "spring")
    {   // The beginning of "Spring" from Vivaldi's "Four Seasons" (1725), written down from memory: the first violins,
        // the seconds a third below them, the violas holding, and the basses in eighths. Short notes and long ones in
        // one tune.
        struct Step { int key; double len; };
        const Step bar[] = { { 80, 0.5 }, { 80, 0.5 }, { 80, 0.5 }, { 78, 0.25 }, { 76, 0.25 }, { 83, 1.5 }, { 83, 0.25 }, { 81, 0.25 } };
        const Step last[] = { { 80, 0.5 }, { 81, 0.25 }, { 83, 0.25 }, { 81, 0.5 }, { 80, 0.5 }, { 78, 0.5 }, { 75, 0.5 }, { 71, 1.5 } };
        const auto third = [] (int key) { return key == 80 ? 76 : key == 78 ? 75 : key == 76 ? 73 : key == 83 ? 80 : key == 81 ? 78 : key == 75 ? 71 : 68; };
        add (0.0, 0.4, 76, kPlain); add (0.0, 0.4, 73, kPlain - 0.08f);
        double at = 0.5;
        for (int b = 0; b < 3; ++b)
            for (int i = 0; i < 8; ++i)
            {
                const auto& k = b < 2 ? bar[i] : last[i];
                const double len = k.len >= 1.0 ? k.len - 0.1 : k.len * 0.8;
                const float vel = (i == 0 || k.len >= 1.0 ? kAccent - 0.04f : kPlain) - (b == 1 ? 0.14f : 0.0f);       // (the second time softly, as an echo)
                add (at, len, k.key, vel); add (at, len, third (k.key), vel - 0.08f);
                at += k.len;
            }
        for (int b = 0; b < 3; ++b)
        {
            for (int i = 0; i < (b < 2 ? 8 : 6); ++i) add (0.5 + 4.0 * b + 0.5 * i, 0.35, b == 2 && i >= 4 ? 47 : 52, (i % 2 == 0 ? kPlain - 0.06f : kPlain - 0.16f) - (b == 1 ? 0.1f : 0.0f));
            chord (0.5 + 4.0 * b, b < 2 ? 3.9 : 3.0, { 56, 59 }, kSoft + (b == 1 ? 0.0f : 0.1f));
        }
        add (11.5, 1.5, 52, kPlain - 0.06f);
        p.beats = 13.5;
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
        // leant on, the first two are often slurred, and the last note is slid into from a semitone below over the open strings.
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
        // (the open strings below ring, and only the note on top is slid into)
        add (last, 2.0, 55, kPlain - 0.1f); add (last, 2.0, 62, kPlain - 0.1f); add (last, 2.0, 67, kPlain);
        for (int i = 0; i <= 20; ++i) p.bends.push_back ({ last + 0.2 * i / 20.0, (int) n.size() - 1, -1.0f + (float) (i * (40 - i)) / 400.0f });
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
    else if (name == "nachtmusik solo")
    {   // The first four bars of Mozart's "Eine kleine Nachtmusik" (1787): quarters that are bowed and eighths that are
        // short, by one violin, and then a note that is held and swells.
        const struct { double at, len; int key; float vel; } t[] = {
            { 0, 0.9, 67, kAccent }, { 1.5, 0.4, 62, kPlain }, { 2, 0.9, 67, kPlain + 0.06f }, { 3.5, 0.4, 62, kPlain },
            { 4, 0.4, 67, kPlain }, { 4.5, 0.4, 62, kPlain - 0.04f }, { 5, 0.4, 67, kPlain }, { 5.5, 0.4, 71, kPlain + 0.04f }, { 6, 1.2, 74, kAccent },
            { 8, 0.9, 72, kAccent - 0.04f }, { 9.5, 0.4, 69, kPlain }, { 10, 0.9, 72, kPlain + 0.04f }, { 11.5, 0.4, 69, kPlain },
            { 12, 0.4, 72, kPlain }, { 12.5, 0.4, 69, kPlain - 0.04f }, { 13, 0.4, 66, kPlain - 0.04f }, { 13.5, 0.4, 69, kPlain }, { 14, 1.2, 62, kPlain + 0.06f } };
        for (const auto& k : t) add (k.at, k.len, k.key, k.vel);
        add (16.0, 6.0, 79, kSoft + 0.1f);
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
