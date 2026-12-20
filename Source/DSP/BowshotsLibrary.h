/*
  ==============================================================================
    Jousimies - BowshotsLibrary.h

    The Bowshots phrase library. A phrase is written once, in scale degrees,
    and Bowshots plays it from whatever key you hold, in any key and scale,
    in time with the song (see Bowshots.h).

    Writing a phrase
      - Time is in ticks, 12 per beat (48 per 4/4 bar), as in TapparSAW's
        Axechops, so phrases can move between the two instruments.
      - deg: scale degree above the root. 0 = root, 2 = third, 4 = fifth,
        7 = the octave, negative = below the root.
      - alt: chromatic alteration in semitones (-1 .. +2), usually 0.
      - vel: loudness 1 .. 16.
      - The written scale is the one the degrees were thought in; a held
        chord (or the Scale setting) can turn the phrase major or minor.

    Roles
      Swell        sustained chords that bloom (the default Bowshots sound)
      Progression  chord changes with rhythm
      Sequence     harmonic sequences: notes that enter one by one and ring
      Line         one note at a time (melody or bass line)

    ONLY TEST PHRASES FOR NOW. The real library (beautiful, dark,
    transcendent, groovy and melancholic swells, progressions and harmonic
    sequences) is written after the synth itself has been tested.
  ==============================================================================
*/
#pragma once

#include <cstdint>

namespace jousimies::dsp
{

struct BowWritten { int16_t at, len; int8_t deg, alt; uint8_t vel; };

struct BowInfo
{
    const char* name;
    uint8_t mood, role, bars, scale, swing;   // scale: index into kBowScaleNames; swing 0..100
    const BowWritten* notes;
    int numNotes;
};

constexpr int kBowMoods = 5, kBowRoles = 4;
inline const char* const kBowMoodNames[kBowMoods] = { "Beautiful", "Dark", "Transcendent", "Groovy", "Melancholic" };
inline const char* const kBowRoleNames[kBowRoles] = { "Swell", "Progression", "Sequence", "Line" };
enum BowRole { kRoleSwell = 0, kRoleProgression = 1, kRoleSequence = 2, kRoleLine = 3 };

namespace bowdata
{
    // ---- Test 1: Melancholy, i - VI - III - VII, one swelling chord per bar (natural minor)
    inline constexpr BowWritten melancholy[] = {
        {   0, 48,  0, 0, 13 }, {   0, 48,  4, 0, 12 }, {   0, 48,  7, 0, 12 }, {   0, 48,  9, 0, 13 },   // i   (1 5 8 10)
        {  48, 48, -2, 0, 12 }, {  48, 48,  2, 0, 12 }, {  48, 48,  5, 0, 12 }, {  48, 48,  7, 0, 13 },   // VI
        {  96, 48, -5, 0, 12 }, {  96, 48,  2, 0, 12 }, {  96, 48,  4, 0, 12 }, {  96, 48,  6, 0, 13 },   // III
        { 144, 48, -1, 0, 13 }, { 144, 48,  3, 0, 12 }, { 144, 48,  6, 0, 13 }, { 144, 48,  8, 0, 14 },   // VII
    };

    // ---- Test 2: Rising harmonics, I - vi - IV - V, each chord built note by note (major)
    inline constexpr BowWritten risingHarmonics[] = {
        {   0, 48,  0, 0, 11 }, {  12, 36,  4, 0, 11 }, {  24, 24,  9, 0, 12 }, {  36, 12,  8, 0, 13 },
        {  48, 48, -2, 0, 11 }, {  60, 36,  2, 0, 11 }, {  72, 24,  7, 0, 12 }, {  84, 12,  6, 0, 13 },
        {  96, 48, -4, 0, 11 }, { 108, 36,  0, 0, 11 }, { 120, 24,  5, 0, 12 }, { 132, 12,  4, 0, 13 },
        { 144, 48, -3, 0, 12 }, { 156, 36,  1, 0, 12 }, { 168, 24,  6, 0, 13 }, { 180, 12,  5, 0, 14 },
    };

    // ---- Test 3: Dark pulse, i - bII with a syncopated, swung push (Phrygian)
    inline constexpr BowWritten darkPulse[] = {
        {  0,  9, 0, 0, 14 }, {  0,  9, 2, 0, 12 }, {  0,  9, 4, 0, 12 }, {  0,  9, 7, 0, 13 },
        { 18,  6, 0, 0, 10 }, { 18,  6, 2, 0,  9 }, { 18,  6, 4, 0,  9 }, { 18,  6, 7, 0, 10 },
        { 30, 15, 0, 0, 12 }, { 30, 15, 2, 0, 11 }, { 30, 15, 4, 0, 11 }, { 30, 15, 7, 0, 12 },
        { 48,  9, 1, 0, 14 }, { 48,  9, 3, 0, 12 }, { 48,  9, 5, 0, 12 }, { 48,  9, 8, 0, 13 },
        { 66,  6, 1, 0, 10 }, { 66,  6, 3, 0,  9 }, { 66,  6, 5, 0,  9 }, { 66,  6, 8, 0, 10 },
        { 78, 18, 1, 0, 12 }, { 78, 18, 3, 0, 11 }, { 78, 18, 5, 0, 11 }, { 78, 18, 8, 0, 12 },
    };

    // ---- Test 4: Lament, a single line that falls and leans on the leading tone (harmonic minor)
    inline constexpr BowWritten lament[] = {
        {   0, 24,  4, 0, 12 }, {  24, 12,  3, 0, 11 }, {  36, 12,  2, 0, 11 },
        {  48, 36,  1, 0, 12 }, {  84, 12,  2, 0, 10 },
        {  96, 24,  0, 0, 12 }, { 120, 12, -1, 0, 11 }, { 132, 12,  0, 0, 11 },
        { 144, 18,  2, 0, 12 }, { 162,  6,  1, 0, 10 }, { 168, 24, -1, 0, 12 },
    };
}

#define JOUS_BOW_COUNT(a) (int) (sizeof (a) / sizeof ((a)[0]))
inline constexpr BowInfo kBowPhrases[] = {
    { "Test - Melancholy (i VI III VII)", 4, kRoleSwell,       4, 0, 0,  bowdata::melancholy,      JOUS_BOW_COUNT (bowdata::melancholy) },
    { "Test - Rising Harmonics",          2, kRoleSequence,    4, 1, 0,  bowdata::risingHarmonics, JOUS_BOW_COUNT (bowdata::risingHarmonics) },
    { "Test - Dark Pulse",                1, kRoleProgression, 2, 3, 30, bowdata::darkPulse,       JOUS_BOW_COUNT (bowdata::darkPulse) },
    { "Test - Lament (line)",             4, kRoleLine,        4, 6, 0,  bowdata::lament,          JOUS_BOW_COUNT (bowdata::lament) },
};
#undef JOUS_BOW_COUNT

constexpr int kNumBowPhrases = (int) (sizeof (kBowPhrases) / sizeof (kBowPhrases[0]));

} // namespace jousimies::dsp
