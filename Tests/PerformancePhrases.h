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

/** How loud a colour of notes is from a beat on, 0..1, as the expression of its part says it (a row of them is the
    line a player's bow arm draws through held notes: a swell, a note that fades into its end). */
struct Level { double at; int colour; float level; };

struct Phrase
{
    std::vector<Note> notes;
    std::vector<Bend> bends;
    std::vector<Level> levels;
    double beats = 16.0;
};

} // namespace jousimies::phrases

#include "PerformanceScores.h"
#include "PerformancePlayed.h"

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
    { "Soul Section Slides",      "soul",                  70.0,   0 },
    { "Trap Tremolo Tension",      "tension",     130.0,   0 },
    { "Boom Bap Chamber Stabs",   "boom bap",              90.0,   0 },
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
    { "Indie Solo Cello",         "ave cello",             60.0,   0 },
    { "Folk Uneven Quartet",       "quartet",      92.0,   2 },
    { "Folk Fiddle Slides",        "soldiers joy", 96.0,   0 },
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
    { "All-Round Chamber Strings","dissonance",            60.0,   0 },
    { "All-Round Full Section",    "all-round",   104.0,   0 },
    // The one for a whole arrangement
    { "Intelligent Strings",      "spring and summer",    100.0,   0 },
};

/** A score as players play it. under: how far under the leading part (the colour that lies highest) the others play;
    pulse: how much lighter a note is that repeats the pitch before it within a beat, which is also made a third shorter;
    rises: how much louder a part is an octave over its own middle. (Velocities of 1.) */
inline void asPlayed (Phrase& p, float under, float pulse, float rises, bool shorter = true)
{
    double sum[17] = {}; int count[17] = {};
    for (const auto& n : p.notes) { sum[n.colour % 17] += n.note; ++count[n.colour % 17]; }
    int lead = 0;
    for (int c = 0; c < 17; ++c) if (count[c] > 0 && (count[lead] == 0 || sum[c] / count[c] > sum[lead] / count[lead])) lead = c;
    struct Last { double at = -100.0, before = -100.0; int now[4] = { -1, -1, -1, -1 }, was[4] = { -1, -1, -1, -1 }, held = 0; };
    Last last[17];
    for (auto& n : p.notes)
    {
        auto& l = last[n.colour % 17];
        if (n.at > l.at + 1.0e-6) { for (int i = 0; i < 4; ++i) { l.was[i] = l.now[i]; l.now[i] = -1; } l.before = l.at; l.at = n.at; l.held = 0; }
        if (l.held < 4) l.now[l.held++] = n.note;
        bool again = false;
        for (int k : l.was) again = again || (k == n.note && n.at - l.before <= 1.0 && n.len <= 0.55);
        const double beat = n.at - std::floor (n.at), middle = sum[n.colour % 17] / std::max (1, count[n.colour % 17]);
        float vel = n.vel - (n.colour % 17 == lead ? 0.0f : under);
        if (again) { vel -= pulse; if (shorter && n.len <= 0.55) n.len *= 0.68; }
        vel += beat < 0.01 ? 0.04f : std::abs (beat - 0.5) < 0.01 ? 0.0f : -0.04f;
        vel += rises * (float) std::clamp ((n.note - middle) / 12.0, -1.0, 1.0);
        n.vel = std::clamp (vel, 0.15f, 1.0f);
    }
}

/** How a group of players plays a page, for the pieces these sounds are tried with. A score, or a pattern written by
    hand, says which notes and when; struck exactly so it is a file read out, not a performance. `perform` does what
    players do with it, and nothing of it is left to chance that could not be played again: the same piece comes out
    the same every time.

      - One part leads (the highest, or `lead`), the others play under it and the lowest a little under those.
      - A phrase has a shape: it grows toward a place past its middle and falls away, and its last note is the lightest.
      - The bar has weight: its first beat most, its middle some, what lies between less.
      - A line is a little louder where it is higher.
      - A little time is taken at the end of a phrase, by every part alike, where the music breathes. A piece with a
        steady pulse takes none: slowed and caught up again, a pulse stumbles.
      - The parts are not on one grid. Each is a few thousandths of a second before or after the others, and wanders;
        notes of one part that are struck together stay together.
      - A bow has to turn: a note that is not slurred into the next ends a little before it. Notes that overlap
        (slurs) are left as they are.

    `tools/bench/played.py` plays the result part by part and says what is still wrong with it. */
struct Playing
{
    int    lead     = -1;        // the colour that leads (-1: the part that is highest)
    float  under    = 0.08f;     // how far under the lead the other parts play (velocity), ..
    float  bass     = 0.04f;     // .. and the lowest part under those
    double phrase   = 8.0;       // a phrase is so many beats long, ..
    double upbeat   = 0.0;       // .. and the first one begins so many beats before beat 0
    float  arc      = 0.10f;     // how much a phrase grows and falls (velocity, peak against its ends)
    double bar      = 4.0;       // beats in a bar
    float  weight   = 0.04f;     // the first beat of the bar is so much heavier, what lies between the beats lighter
    float  rises    = 0.05f;     // louder by this an octave over the middle of its part
    double breath   = 0.03;      // beats taken at the end of a phrase (all parts alike; more only where the music breathes)
    double apart    = 0.01;      // how far the parts are from each other, beats (about 10 ms at 60 to the minute)
    double turn     = 0.07;      // beats a bow needs to turn between two notes that are not slurred
    unsigned seed   = 1;
};

inline void perform (Phrase& p, const Playing& how)
{
    if (p.notes.empty()) return;
    // (numbers that look like chance and are the same every time)
    const auto drawn = [&how] (unsigned a, unsigned b)
    {
        unsigned x = (a + 1u) * 2654435761u ^ (b + 1u) * 2246822519u ^ how.seed * 3266489917u;
        x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
        return (double) (x & 0xffffffu) / (double) 0x800000 - 1.0;              // -1 .. 1
    };
    double sum[17] = {}; int count[17] = {};
    for (const auto& n : p.notes) { sum[n.colour % 17] += n.note; ++count[n.colour % 17]; }
    int lead = how.lead, lowest = -1;
    for (int c = 0; c < 17; ++c)
    {
        if (count[c] == 0) continue;
        if (how.lead < 0 && (lead < 0 || sum[c] / count[c] > sum[lead] / count[lead])) lead = c;
        if (lowest < 0 || sum[c] / count[c] < sum[lowest] / count[lowest]) lowest = c;
    }
    int parts = 0; for (int c : count) parts += c > 0 ? 1 : 0;

    // The bow turns: a note that is not slurred into the next one of its part ends before it.
    for (auto& n : p.notes)
    {
        double next = 1.0e9;
        for (const auto& m : p.notes) if (m.colour == n.colour && m.at > n.at + 1.0e-6) next = std::min (next, m.at);
        const double room = next - n.at;
        if (next < 1.0e8 && n.at + n.len <= next + 1.0e-6 && n.at + n.len > next - how.turn) n.len = std::max (0.5 * room, room - how.turn * std::min (1.0, room));
    }

    // Level: who leads, the shape of the phrase, the weight of the bar, the height of the line.
    double last = 0.0; for (const auto& n : p.notes) last = std::max (last, n.at);
    for (auto& n : p.notes)
    {
        const int c = n.colour % 17;
        const double inPhrase = std::fmod (n.at + how.upbeat + 64.0 * how.phrase, how.phrase) / how.phrase;        // 0 .. 1
        const double inBar = std::fmod (n.at + 64.0 * how.bar, how.bar), beat = inBar - std::floor (inBar + 1.0e-6);
        // (it grows to a place past the middle of the phrase and falls from there, faster than it grew)
        const double shape = inPhrase < 0.62 ? std::sin (0.5 * 3.14159265 * inPhrase / 0.62) : std::cos (0.5 * 3.14159265 * (inPhrase - 0.62) / 0.38);
        float vel = n.vel - (c == lead ? 0.0f : how.under) - (c == lowest && c != lead && parts > 2 ? how.bass : 0.0f);
        vel += how.arc * ((float) shape - 0.5f);
        vel += inBar < 0.01 ? how.weight : std::abs (inBar - 0.5 * how.bar) < 0.01 ? 0.5f * how.weight : std::abs (beat) < 0.01 ? 0.0f : -0.5f * how.weight;
        vel += how.rises * (float) std::clamp ((n.note - sum[c] / std::max (1, count[c])) / 12.0, -1.0, 1.0);
        n.vel = std::clamp (vel, 0.15f, 1.0f);
    }

    // Time: taken at the end of every phrase by all, and each part a little off the others.
    for (auto& n : p.notes)
    {
        const int c = n.colour % 17;
        const double at = n.at + how.upbeat, inPhrase = std::fmod (at + 64.0 * how.phrase, how.phrase) / how.phrase;
        // (the last fifth of a phrase slows down a little, and the next one begins in time: a pulse that is kept must
        // not stumble, so a piece with a steady beat takes next to nothing)
        const double slows = inPhrase > 0.8 ? (inPhrase - 0.8) / 0.2 : 0.0;
        const double taken = how.breath * slows * slows;
        // (a part is early or late by its nature and wanders slowly about that; the part that leads sits in the middle)
        const double slowly = drawn ((unsigned) c, (unsigned) std::floor (n.at / 3.0)), nature = drawn ((unsigned) c, 9999u);
        const double off = c == lead && parts > 1 ? 0.0 : how.apart * (0.8 * nature + 0.6 * slowly);
        if (n.at > 1.0e-6 || parts > 1) n.at = std::max (0.0, n.at + taken + off);
    }
}

/** The grace notes of a score as a player plays them. A score's MIDI has a grace note as a note of its own, a few
    hundredths of a second long, just before the beat: struck as written it is a bow stroke too short to sound, and
    a stumble in the time. A player takes it on the same bow as the note it leads to, a little earlier and lighter.
    (A note shorter than a tenth of a beat with a note of its colour right after it; before: how long before, in beats.) */
inline void graces (Phrase& p, double before)
{
    for (auto& g : p.notes)
    {
        if (g.len >= 0.1) continue;
        for (const auto& n : p.notes)
            if (&n != &g && n.colour == g.colour && n.at > g.at && n.at - g.at < g.len + 0.1 && n.len >= 0.1)
            {
                g.at  = n.at - before;
                g.len = before + 0.06;                          // (it overlaps the note it leads to: one bow)
                g.vel = std::max (0.15f, n.vel - 0.1f);
                break;
            }
    }
}

/** The phrase of that name, in A minor or C major around the middle of the keyboard. */
/** The line a bow arm draws through the held notes of one colour. Measured on four recorded players (PerformancePlayed.h,
    34 notes of 0.8 s and longer): a held note is not held. Its level grows until about two thirds of the note and falls
    again, 8.8 dB between the quietest and the loudest moment of its middle, where a note that is only held down moves
    4.4 dB. What the note's own beginning and end do is taken off here; the rest is this course, in dB under the peak at
    every tenth of the note. A note under 0.4 s is not shaped, one of 0.8 s and longer in full. No two notes get quite
    the same: the peak lies earlier or later and the swell is deeper or shallower, by a number drawn from the note. */
struct BowArm
{
    double spb    = 1.0;      // seconds a beat lasts
    float  depth  = 1.0f;     // 1: as the players measured did
    float  rests  = 3.0f;     // dB under the peak at which short notes and the rests lie
    unsigned seed = 1;
};

inline void bowArm (Phrase& p, int colour, const BowArm& how)
{
    static constexpr float kCourse[11] = { 8.0f, 8.0f, 7.0f, 4.0f, 2.0f, 1.0f, 0.0f, 0.0f, 2.0f, 4.0f, 8.0f };
    std::vector<Note> mine;
    for (const auto& n : p.notes) if (n.colour == colour) mine.push_back (n);
    std::stable_sort (mine.begin(), mine.end(), [] (const Note& a, const Note& b) { return a.at < b.at; });
    const auto level = [] (float under) { return std::pow (10.0f, -std::max (0.0f, under) / 40.0f); };      // (the level follows the square of the expression)
    for (size_t i = 0; i < mine.size(); ++i)
    {
        const auto& n = mine[i];
        if (i > 0 && n.at - mine[i - 1].at < 1.0e-6) continue;                                             // (a chord is one stroke)
        double len = n.len, next = 1.0e9;
        for (size_t j = i + 1; j < mine.size(); ++j)
            if (mine[j].at - n.at < 1.0e-6) len = std::max (len, mine[j].len); else { next = mine[j].at; break; }
        const float share = (float) std::min (1.0, std::max (0.0, (len * how.spb - 0.4) / 0.4));
        unsigned h = how.seed * 2654435761u + (unsigned) i * 40503u + (unsigned) colour * 9176u;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
        const float a = (float) (h & 0xffff) / 65535.0f, b = (float) ((h >> 16) & 0xffff) / 65535.0f;
        if (share <= 0.0f) { p.levels.push_back ({ n.at, colour, level (how.rests * how.depth) }); continue; }
        const float bend = 0.8f + 0.5f * a, deep = how.depth * share * (0.75f + 0.5f * b);                   // (where the peak lies; how deep the swell is)
        for (int k = 0; k <= 10; ++k)
        {
            const double at = n.at + len * 0.1 * k;
            if (at >= next - 1.0e-6) break;
            const float x = std::pow (0.1f * (float) k, bend) * 10.0f;
            const int   c = std::min (9, (int) x);
            p.levels.push_back ({ at, colour, level (deep * (kCourse[c] + (kCourse[c + 1] - kCourse[c]) * (x - (float) c)) + how.rests * how.depth * (1.0f - share)) });
        }
    }
}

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
        { "aase violins", kAaseViolins, std::size (kAaseViolins), kAaseViolinsBeats }, { "ave maria", kAveMaria, std::size (kAveMaria), kAveMariaBeats }, { "ave cello", kAveMaria, std::size (kAveMaria), kAveMariaBeats },
        { "air", kAir, std::size (kAir), kAirBeats },                          { "prelude", kPrelude, std::size (kPrelude), kPreludeBeats },
        { "gavotte", kGavotte, std::size (kGavotte), kGavotteBeats },
        { "spring and summer", kSpringAndSummer, std::size (kSpringAndSummer), kSpringAndSummerBeats },
        { "allegretto sung", kAllegrettoSung, std::size (kAllegrettoSung), kAllegrettoSungBeats },
        { "aase played", kAase, std::size (kAase), kAaseBeats } };
    // The piece that is played as four people played it (PerformancePlayed.h): its beats are seconds, so its tempo is 60
    if (name == "dissonance")
    {
        p.notes.assign (played::kDissonance, played::kDissonance + std::size (played::kDissonance));
        p.levels.assign (played::kDissonanceLevels, played::kDissonanceLevels + std::size (played::kDissonanceLevels));
        // (a bow lands before the note is counted: our players begin that much sooner, as the recorded ones do)
        for (auto& n : p.notes) n.at = std::max (0.0, n.at - 0.024);
        p.beats = played::kDissonanceSeconds + 0.5;
        return p;
    }
    for (const auto& score : kScores)
        if (name == score.name)
        {
            p.notes.assign (score.notes, score.notes + score.count);
            p.beats = score.beats + 0.5;
            // (The two concertos for four parts are balanced as a conductor balances them: the score gives every part
            // the same dynamic, the first violins lead, the inner parts play a little under them and the bass under
            // those, and a tutti fortissimo is not every part at its loudest.)
            if (name == "spring and nachtmusik" || name == "spring and summer")
                for (auto& n : p.notes)
                {
                    if (n.vel > 0.86f) n.vel = 0.86f + 0.5f * (n.vel - 0.86f);
                    n.vel -= n.colour == 0 ? 0.0f : n.colour == 12 ? 0.16f : 0.08f;
                }
            // (A score says what is played, not how. Players who read these parts do more than strike every note at the
            // dynamic that stands over the bar: the part that has the tune leads and the others stay under it; a note
            // that is repeated as a pulse is the accompaniment, played lightly, off the string and a little apart, with
            // the weight on the beat; and a line rises a little in level as it rises in pitch.)
            // (the pulse keeps its written length here: made shorter, the eighths of the Mozart were heard cut off)
            if (name == "nachtmusik")            { graces (p, 0.2);  asPlayed (p, 0.14f, 0.06f, 0.06f, false); }
            if (name == "spring and nachtmusik") { graces (p, 0.15); asPlayed (p, 0.0f, 0.05f, 0.05f, false); }
            // (the melody of the Ave Maria an octave lower, where a cello sings it: it swells as it rises)
            if (name == "ave cello")             { for (auto& n : p.notes) n.note -= 12; asPlayed (p, 0.0f, 0.0f, 0.2f); }
            if (name == "summer")                asPlayed (p, 0.1f, 0.12f, 0.05f);
            if (name == "spring and summer")     asPlayed (p, 0.0f, 0.05f, 0.05f, false);
            // (Aase's Death as a small group plays it from the page: the first violins lead, the phrases of four bars rise and
            // fall, everyone breathes between them, and no held note is held still)
            if (name == "aase played")
            {
                Playing how; how.lead = 0; how.under = 0.05f; how.bass = 0.03f; how.bar = 4.0; how.phrase = 8.0; how.arc = 0.16f; how.breath = 0.05; how.apart = 0.018; how.seed = 39;
                perform (p, how);
                BowArm arm; arm.spb = 60.0 / 50.0; arm.seed = 39; arm.depth = 0.8f;
                for (int colour = 0; colour < 5; ++colour) bowArm (p, colour, arm);
            }
            // (the theme of the Allegretto is played a degree louder than the page says, so that the tune against it can sing over it)
            if (name == "allegretto sung")
            {
                for (auto& n : p.notes) n.vel += n.colour == 3 ? 0.32f : n.colour == 0 ? 0.3f : 0.06f;
                // (violas and cellos sing their tune under long slurs: a note goes on into the next one)
                for (size_t i = 0; i < p.notes.size(); ++i)
                    if (auto& n = p.notes[i]; n.colour == 1 || n.colour == 2)
                        for (size_t j = i + 1; j < p.notes.size(); ++j)
                            if (p.notes[j].colour == n.colour && p.notes[j].at > n.at + 0.01)
                            {
                                if (p.notes[j].at - n.at - n.len < 0.3 && p.notes[j].note != n.note) n.len = p.notes[j].at - n.at + 0.06;
                                break;
                            }
                Playing how; how.lead = 1; how.under = 0.0f; how.bass = 0.0f; how.bar = 2.0; how.phrase = 8.0; how.arc = 0.14f; how.breath = 0.0; how.seed = 39;
                perform (p, how);
            }
            return p;
        }

    // A part that enters softly is drawn so, as its writer would draw it: the line of its colour begins so many dB under
    // and rises over so many beats. (The players do not decide it: a part is as loud as its notes say.)
    const auto entersSoftly = [&p] (int colour, double at, double over, float dB)
    {
        for (int k = 0; k <= 4; ++k) p.levels.push_back ({ at + 0.25 * over * k, colour, std::pow (10.0f, -dB * (1.0f - 0.25f * (float) k) / 40.0f) });
        std::stable_sort (p.levels.begin(), p.levels.end(), [] (const Level& a, const Level& b) { return a.at < b.at; });
    };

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
        entersSoftly (1, 12.0, 2.0, 12.0f);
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
    {   // a plucked figure that bounces along, eight bars of it, and a line in colour 2 that comes in over it in the third
        // bar and sings: long notes that lead into each other under one bow, a new bow where the line breathes, rising
        // to the sixth bar and coming home
        for (int bar = 0; bar < 8; ++bar)
        {
            const int* c = kChords[bar % 4];
            const int figure[8] = { c[0] - 12, c[1], c[2], c[1], c[0], c[2], c[1] + 12, c[2] };
            for (int i = 0; i < 8; ++i) add (4.0 * bar + 0.5 * i, 0.3, figure[i], i % 4 == 0 ? kAccent : kPlain - 0.1f);
        }
        struct Sung { double at, len; int note; float vel; };
        const Sung line[] = { { 8, 3.1, 76, kSoft + 0.1f }, { 11, 1.1, 79, kSoft + 0.14f }, { 12, 3.7, 74, kSoft + 0.16f },
                              { 16, 2.1, 72, kPlain - 0.1f }, { 18, 2.1, 76, kPlain - 0.04f }, { 20, 3.1, 81, kPlain + 0.04f }, { 23, 0.9, 79, kPlain - 0.04f },
                              { 24, 2.1, 76, kPlain - 0.08f }, { 26, 1.1, 74, kPlain - 0.12f }, { 27, 1.1, 72, kPlain - 0.14f }, { 28, 3.8, 74, kSoft + 0.1f } };
        for (const auto& n : line) add (n.at, n.len, n.note, n.vel, 1);
        entersSoftly (1, 8.0, 6.0, 14.0f);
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
    else if (name == "soul")
    {   // Eight slow bars for a soul section, at 70, in C minor (Cm, Ab, Cm, Ab, Fm, Bb, Cm, Ab): a new part in the manner
        // of those records, marked as a session arranger marks it. The violins sing one line in octaves, with room to
        // breathe. Nearly every note has a bow of its own, as the players measured for PerformancePlayed.h join their
        // notes; three times in the eight bars a long note is slid into, on the same bow and by a leap (a fourth, a
        // sixth, a third up to the highest note): a slide is something a section chooses, not what it does to every
        // slur. Under the line violas and cellos hold the chord, bar by bar, and no held note is held still (bowArm).
        struct Sung { double at, len; int key; bool into; };       // into: the next note is slid into
        static constexpr Sung kLine[] = {
            { 2.0, 1.0, 67, true }, { 3.0, 3.0, 72, false },   { 6.0, 1.0, 75, false }, { 7.0, 0.9, 74, false },
            { 8.0, 2.4, 72, false }, { 11.0, 1.0, 67, true }, { 12.0, 3.2, 75, false },
            { 16.0, 1.5, 77, false }, { 17.5, 1.5, 74, false }, { 19.0, 2.9, 70, false },
            { 22.0, 1.0, 67, false }, { 23.0, 1.0, 70, false }, { 24.0, 2.0, 72, false }, { 26.0, 1.0, 75, true }, { 27.0, 2.0, 79, false },
            { 29.0, 3.0, 75, false } };
        // (A slide is made before the beat and arrives on it: the note that is slid into begins a little early, by the
        // time its slide takes.)
        const double early = 0.12;
        for (size_t i = 0; i < std::size (kLine); ++i)
        {
            const auto& s = kLine[i];
            const bool slidInto = i > 0 && kLine[i - 1].into;
            for (int octave = 0; octave < 2; ++octave)
                add (s.at - (slidInto ? early : 0.0), s.len + (slidInto ? early : 0.0) + (s.into ? -early + 0.07 : 0.0), s.key + 12 * octave,
                     s.len >= 1.5 ? kPlain : kPlain - 0.12f, octave);
        }
        // (no voice stays on one note from bar to bar: a note held through the changes is heard as a drone under the line)
        static constexpr int kHeld[8][2] = { { 63, 55 }, { 60, 56 }, { 63, 55 }, { 60, 51 }, { 60, 53 }, { 62, 58 }, { 63, 55 }, { 60, 56 } };
        for (int bar = 0; bar < 8; ++bar)
            for (int voice = 0; voice < 2; ++voice)
                add (4.0 * bar, 4.0, kHeld[bar][voice], kSoft - 0.08f, 2 + voice);
        // (the players measured are 22 ms from their middle where they begin together)
        Playing how; how.under = 0.02f; how.bass = 0.0f; how.phrase = 16.0; how.arc = 0.14f; how.breath = 0.06; how.apart = 0.022; how.seed = 10;
        perform (p, how);
        BowArm arm; arm.spb = 60.0 / 70.0; arm.seed = 10;
        arm.depth = 0.8f; bowArm (p, 0, arm); bowArm (p, 1, arm);
        arm.depth = 0.5f; bowArm (p, 2, arm); bowArm (p, 3, arm);
        p.beats = 33.0;
    }
    else if (name == "disco")
    {   // Eight bars for the strings of a pop-disco track, at 124, in A minor: Am, F, C, G, twice, nothing a listener has
        // to think about. The groove is in where the bows fall. A bar of stabs in octaves (on one, a light pick-up before
        // the off-beat that is leant on, two more, and a last one pushed an eighth ahead of the bar line and held into
        // it) is answered by a bar in which the violins play four notes down or up the scale, the last one held and let
        // fall, over the drum, which has the downbeat to itself. The last answer runs up into a stab on the downbeat after the eighth bar, and over
        // the last two bars a high line grows in. Violas and cellos double the stabs on the chord's root.
        struct Hit { double at, len; int key; float vel; };
        static constexpr double kAt[6]   = { 0.0, 0.75, 1.5, 2.5, 3.0, 3.5 };
        static constexpr double kLast[6] = { 0.22, 0.18, 0.32, 0.22, 0.22, 1.0 };
        static constexpr float  kHow[6]  = { 0.72f, 0.46f, 0.68f, 0.55f, 0.62f, 0.73f };      // (ghosted, leant on, thrown away: nothing is at its loudest)
        static constexpr float  kPair[4] = { -0.02f, 0.01f, -0.14f, 0.02f };                  // two bars at a time: said, said again, taken back, and home
        static constexpr int kCall[4][6] = { { 76, 76, 79, 76, 74, 76 }, { 79, 79, 81, 79, 76, 79 }, { 76, 76, 79, 76, 79, 81 }, { 79, 79, 81, 79, 81, 84 } };
        static constexpr Hit kAnswer[3][4] = { { { 1.0, 0.42, 81, kPlain - 0.06f }, { 1.5, 0.42, 79, kPlain - 0.08f }, { 2.0, 0.9, 76, kPlain }, { 3.0, 0.8, 72, kPlain + 0.04f } },
                                               { { 1.0, 0.42, 79, kPlain - 0.06f }, { 1.5, 0.42, 81, kPlain - 0.04f }, { 2.0, 0.9, 83, kPlain + 0.02f }, { 3.0, 0.8, 86, kPlain + 0.1f } },
                                               { { 1.0, 0.42, 84, kPlain - 0.04f }, { 1.5, 0.42, 81, kPlain - 0.08f }, { 2.0, 0.9, 79, kPlain }, { 3.0, 0.8, 81, kPlain + 0.06f } } };
        static constexpr int kRoot[9] = { 57, 53, 60, 55, 57, 53, 60, 55, 57 };
        const auto stab = [&] (double at, double len, int key, float vel, int root)
        {
            chord (at, len, { key - 12, key }, vel);        // (the violins in octaves around the A over middle C, where they have body)
            add (at, len, root, vel - 0.08f, 10);           // (violas and cellos are parts of their own, in colours that are read as the first)
            add (at, len, root - 12, vel - 0.12f, 11);
        };
        for (int bar = 0; bar < 8; ++bar)
        {
            if (bar % 2 == 0)
            {
                for (int i = 0; i < 6; ++i) stab (4.0 * bar + kAt[i], kLast[i], kCall[bar / 2][i], kHow[i] + kPair[bar / 2], kRoot[i == 5 ? bar + 1 : bar]);
                // (the sixteenth before the off-beat of three: the bow bounces once more on its way, hardly heard)
                stab (4.0 * bar + 2.25, 0.12, kCall[bar / 2][3], kHow[3] - 0.16f + kPair[bar / 2], kRoot[bar]);
            }
            else if (bar < 7)
            {
                // An answer does not walk to its long note in eighths: the violins run at it in sixteenths, four notes of
                // the scale from the far side, each a little louder, and the long note is where the run lands.
                const auto& ans = kAnswer[bar / 2];
                const int   dir = ans[1].key > ans[0].key || (ans[1].key == ans[0].key && ans[2].key > ans[1].key) ? 1 : -1;
                int         key = ans[2].key;
                int         run[4];
                for (int i = 3; i >= 0; --i)
                {
                    do key -= dir; while (key % 12 == 1 || key % 12 == 3 || key % 12 == 6 || key % 12 == 8 || key % 12 == 10);
                    run[i] = key;
                }
                for (int i = 0; i < 4; ++i)
                    chord (4.0 * bar + 1.0 + 0.25 * i, 0.2, { run[i] - 12, run[i] }, kPlain - 0.3f + 0.05f * (float) i + kPair[bar / 2]);
                for (const auto& a : ans) if (a.at >= 2.0) chord (4.0 * bar + a.at, a.len, { a.key - 12, a.key }, a.vel - 0.1f + kPair[bar / 2] + (a.at == 1.5 ? -0.12f : 0.0f), a.at == 3.0 ? 1 : 0);      // (its last note is held, in the colour that is bowed and falls)
            }
        }
        // (the last answer: two notes, the run up the scale of five notes, and all desks on the downbeat)
        chord (29.0, 0.42, { 71, 83 }, 0.62f); chord (29.5, 0.42, { 74, 86 }, 0.5f);
        const int run[8] = { 67, 69, 71, 74, 76, 79, 81, 83 };
        for (int i = 0; i < 8; ++i) chord (30.0 + 0.25 * i, 0.2, { run[i], run[i] + 12 }, 0.44f + 0.05f * (float) i);
        stab (32.0, 0.5, 81, 0.78f, kRoot[8]);
        // (a rhythm section of strings is tight, but it is people: half as far apart as the players of a slow movement)
        Playing how; how.lead = 0; how.under = 0.0f; how.bass = 0.0f; how.phrase = 8.0; how.arc = 0.08f; how.weight = 0.03f; how.rises = 0.03f;
        how.breath = 0.0; how.apart = 0.022; how.turn = 0.0; how.seed = 13;
        perform (p, how);
        BowArm arm; arm.spb = 60.0 / 124.0; arm.depth = 0.9f; arm.rests = 0.0f; arm.seed = 13;
        bowArm (p, 1, arm);
        // The long line of a disco record, over the second half: the violins in octaves climb the chords a bar at a time (A, C,
        // E, G) and land on the last stab. Such a note is not sung as a slow movement's is: the bow is on the string at once,
        // the note is held bright and keeps growing, and the last one grows into the downbeat.
        static constexpr int kLong[4] = { 81, 84, 88, 91 };
        p.levels.erase (std::remove_if (p.levels.begin(), p.levels.end(), [] (const Level& l) { return l.colour == 1 && l.at >= 15.9; }), p.levels.end());
        const auto under = [] (float dB) { return std::pow (10.0f, -dB / 40.0f); };
        for (int i = 0; i < 4; ++i)
        {
            const double at = 16.0 + 4.0 * i, len = 3.9;                         // (a bow to the bar)
            add (at, len, kLong[i], 0.8f + 0.04f * (float) i, 1); add (at, len, kLong[i] - 12, 0.76f + 0.04f * (float) i, 1);
            const float top = 3.0f - (float) i;                                    // (dB under the loudest: every bar a little more)
            p.levels.push_back ({ at, 1, under (top + 4.0f) });
            p.levels.push_back ({ at + 0.35, 1, under (top + 1.5f) });
            p.levels.push_back ({ at + 2.0, 1, under (top + 0.8f) });
            p.levels.push_back ({ at + 3.9, 1, under (top) });
        }
        std::stable_sort (p.levels.begin(), p.levels.end(), [] (const Level& a, const Level& b) { return a.at < b.at; });
        p.beats = 33.5;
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
        entersSoftly (1, 4.0, 3.0, 12.0f); entersSoftly (1, 10.0, 3.0, 12.0f);
    }
    else if (name == "hits")
    {   // five hits and the hole after each, a bar of staccato in colour 2, and a tremolo in colour 3 to rise out of it
        const double hits[] = { 0, 1.5, 3, 4, 6 };
        for (int i = 0; i < 5; ++i) chord (hits[i], i == 4 ? 1.8 : 0.9, { 33, 45, 52, 57, 60, 64 }, kHard);
        for (int i = 0; i < 8; ++i) chord (8.0 + 0.5 * i, 0.25, { 45, 52, 57 }, i % 2 == 0 ? kAccent : kPlain, 1);
        chord (12.0, 4.0, { 45, 57, 64, 69, 76 }, kAccent, 2);
        entersSoftly (2, 12.0, 3.0, 12.0f);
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
    {   // a high chord that shivers, and a second one that joins it (in a colour of its own, which plays as the first, so
        // that it can be drawn in softly); glass in colour 2 above
        chord (0.0, 16.0, { 69, 76 }, kSoft); chord (6.0, 10.0, { 72, 79, 84 }, kPlain - 0.1f, 5);
        add (9.0, 7.0, 93, kSoft, 1);
        entersSoftly (5, 6.0, 4.0, 12.0f); entersSoftly (1, 9.0, 3.0, 10.0f);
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
    else if (name == "grace")
    {   // "Amazing Grace" (the tune "New Britain", traditional, 1829), in G, as a fiddler plays a slow air: the long notes
        // have room to be slid into, the two eighths of a bar are slurred, and the phrase breathes before it goes on.
        // After it the first bars of "The Irish Washerwoman" (a traditional jig), where there is room only for cuts.
        // The slides, cuts and rolls are the player's (StringReader, Frills all the way up): none is written here.
        struct Sung { double at, len; int note; float vel; };
        const Sung air[] = { { 0, 0.95, 62, kPlain - 0.12f },
                             { 1, 2.0, 67, kPlain + 0.04f }, { 3, 0.56, 71, kPlain - 0.06f }, { 3.5, 0.45, 67, kPlain - 0.14f },
                             { 4, 1.95, 71, kPlain + 0.08f }, { 6, 0.9, 69, kPlain - 0.08f },
                             { 7, 1.95, 67, kPlain + 0.02f }, { 9, 0.9, 64, kPlain - 0.12f },
                             { 10, 1.7, 62, kPlain - 0.04f }, { 12, 0.95, 62, kPlain - 0.1f },
                             { 13, 2.0, 67, kPlain + 0.06f }, { 15, 0.56, 71, kPlain - 0.04f }, { 15.5, 0.45, 67, kPlain - 0.12f },
                             { 16, 1.95, 71, kPlain + 0.1f }, { 18, 0.95, 69, kPlain },
                             { 19, 4.4, 74, kAccent - 0.04f } };
        for (const auto& a : air) add (a.at, a.len, a.note, a.vel);
        const int jig[] = { 74, 71, 67, 67, 62, 67, 67, 71, 67, 71, 74, 72, 71 };
        const double third = 1.0 / 4.0, from = 24.5;         // (the jig goes at 112 dotted beats to the minute: three notes in three quarters of a beat here)
        for (int i = 0; i < 13; ++i)
        {
            const int inBeat = (i + 2) % 3;
            const bool slurs = inBeat == 0 && (i / 3) % 2 == 0;
            add (from + i * third, third * (slurs ? 1.15 : 0.8), jig[i], inBeat == 0 ? kPlain + 0.06f : kPlain - 0.1f);
        }
        add (from + 13 * third, 2.0, 72, kPlain + 0.04f);
        p.beats = from + 13 * third + 2.5;
    }
    else if (name == "joe clark")
    {   // "Old Joe Clark" (a traditional American fiddle tune, in A with the lowered seventh), from memory as fiddlers play
        // it for a dance at an easy pace: quarters with room to be slid into, the second half in eighths with two under a
        // bow here and there, and a long note to end each half. Slides, cuts and rolls are the player's (Frills all the way up).
        struct Bowed { double at, len; int note; float vel; };
        const Bowed first[] = { { 0, 0.9, 76, kPlain + 0.06f }, { 1, 0.9, 78, kPlain - 0.06f }, { 2, 0.9, 79, kPlain + 0.04f }, { 3, 0.9, 78, kPlain - 0.08f },
                                { 4, 0.9, 76, kPlain + 0.04f }, { 5, 0.9, 74, kPlain - 0.08f }, { 6, 1.8, 73, kPlain + 0.02f },
                                { 8, 0.9, 76, kPlain + 0.06f }, { 9, 0.9, 78, kPlain - 0.06f }, { 10, 0.9, 79, kPlain + 0.06f }, { 11, 0.9, 78, kPlain - 0.08f },
                                { 12, 1.9, 76, kPlain + 0.08f }, { 14, 1.7, 76, kPlain - 0.04f },
                                { 16, 0.9, 76, kPlain + 0.06f }, { 17, 0.9, 78, kPlain - 0.06f }, { 18, 0.9, 79, kPlain + 0.06f }, { 19, 0.9, 78, kPlain - 0.08f },
                                { 20, 0.9, 76, kPlain + 0.04f }, { 21, 0.9, 74, kPlain - 0.08f }, { 22, 0.9, 73, kPlain }, { 23, 0.9, 69, kPlain - 0.1f },
                                { 24, 0.9, 71, kPlain + 0.04f }, { 25, 0.9, 69, kPlain - 0.08f }, { 26, 0.9, 67, kPlain + 0.02f }, { 27, 0.9, 64, kPlain - 0.1f },
                                { 28, 3.6, 69, kPlain + 0.08f } };
        for (const auto& n : first) add (n.at, n.len, n.note, n.vel);
        const int second[4][8] = { { 69, 69, 71, 73, 73, 71, 69, 71 }, { 67, 67, 69, 71, 71, 69, 67, 64 }, { 69, 69, 71, 73, 76, 73, 76, 78 }, { 74, 71, 67, 71, 69, 69, 69, 69 } };
        for (int bar = 0; bar < 4; ++bar)
            for (int i = 0; i < 8; ++i)
            {
                if (bar == 3 && i >= 5) continue;
                const bool last = bar == 3 && i == 4, slurs = ! last && i % 4 == 2;       // (the third and fourth eighth of a half bar under one bow)
                add (32.0 + 4.0 * bar + 0.5 * i, last ? 3.4 : slurs ? 0.58 : 0.4, second[bar][i], i % 4 == 0 ? kPlain + 0.08f : i % 2 == 0 ? kPlain - 0.02f : kPlain - 0.1f);
            }
        p.beats = 52.0;
    }
    else if (name == "soldiers joy")
    {   // "Soldier's Joy" (a traditional reel, in D major), its first part twice, from memory, as it is fiddled for a dance:
        // a shuffle bow (two eighths under one bow, then two apart), the weight on the off-beats, and quarters that have
        // room to be slid into. A tune in plain major: with the lowered seventh of "Old Joe Clark" a fiddle is a bagpipe.
        const int tune[8][8] = { { 69, 66, 62, 66, 69, 66, 62, 66 }, { 69, 0, 74, 0, 74, 0, 73, 71 }, { 69, 66, 62, 66, 69, 66, 62, 66 }, { 67, 0, 64, 0, 64, 0, 66, 67 },
                                 { 69, 66, 62, 66, 69, 66, 62, 66 }, { 69, 0, 74, 0, 74, 0, 74, 76 }, { 78, 81, 78, 74, 76, 79, 76, 73 }, { 74, 0, 74, 0, 74, 0, 0, 0 } };
        add (-1.0, 0.45, 66, kPlain - 0.08f); add (-0.5, 0.45, 67, kPlain - 0.04f);            // (the two notes that lead in)
        for (int rep = 0; rep < 2; ++rep)
            for (int bar = 0; bar < 8; ++bar)
                for (int i = 0; i < 8; ++i)
                {
                    const int k = tune[bar][i];
                    if (k == 0) continue;
                    const bool quarter = i < 7 && tune[bar][i + 1] == 0, longest = bar == 7 && i == 4;
                    const bool slurs = ! quarter && i % 4 == 0;                                  // (the first two eighths of a half bar under one bow)
                    const double len = longest ? 1.6 : quarter ? 0.82 : slurs ? 0.58 : 0.36;
                    const float vel = i % 4 == 2 ? kPlain + 0.1f : i % 2 == 1 ? kPlain - 0.08f : kPlain;      // (the off-beat has the weight)
                    add (32.0 * rep + 4.0 * bar + 0.5 * i, len, k, vel);
                }
        for (auto& x : n) x.at += 1.0;
        p.beats = 66.0;
    }
    else if (name == "boom bap")
    {   // Eight bars as a chamber group is cut into a boom bap beat, at 90: Am9, Fmaj7, Dm7, E7, twice. Every chord is
        // voiced as five players sit (cello on the root, viola a fifth or so over it, the violins on top in the octave
        // over middle C), every stab of a figure is the same length, the weight is on the one, and at the end of every
        // second bar the group holds the chord and lets it go before the next one.
        static constexpr int kVoiced[4][5] = { { 45, 52, 60, 67, 71 }, { 41, 48, 57, 64, 69 }, { 50, 57, 60, 65, 69 }, { 40, 47, 56, 62, 64 } };
        for (int bar = 0; bar < 8; ++bar)
        {
            const int* c = kVoiced[bar % 4];
            const auto all = [&] (double at, double len, float vel) { for (int i = 0; i < 5; ++i) add (4.0 * bar + at, len, c[i], vel - (i == 4 ? 0.0f : i == 0 ? 0.04f : 0.1f)); };
            all (0.0, 0.42, kAccent - 0.04f);
            if (bar % 2 == 0) { all (1.5, 0.42, kPlain - 0.04f); all (2.5, 0.42, kPlain - 0.1f); all (3.5, 0.42, kPlain - 0.02f); }
            else              { all (1.5, 2.2, kPlain - 0.02f); }
        }
        p.beats = 32.5;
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
