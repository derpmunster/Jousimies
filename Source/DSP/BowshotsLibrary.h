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

    The library: 1,200 phrases, written by tools/make_bowshots.py into
    BowshotsLibraryData.h (never edited by hand): 200 classical, 200
    cinematic, 100 jazz, 100 soul, 100 gospel, 200 trance, 200 house and 100
    hip-hop. A song or a preset stores a phrase by its number, so phrases are
    only ever added at the END of the library.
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
    const char* chords;                              // the progression in Roman numerals ("" if the phrase has none)
    uint8_t genre, mood, role, bars, scale, swing;   // scale: index into kBowScaleNames; swing 0..100
    int32_t first, numNotes;                         // its notes in bowdata::kNotes
};

constexpr int kBowGenres = 8, kBowMoods = 5, kBowRoles = 4;
inline const char* const kBowGenreNames[kBowGenres] = { "Classical", "Cinematic", "Jazz", "Soul", "Gospel", "Trance", "House", "Hip-hop" };
inline const char* const kBowMoodNames[kBowMoods] = { "Beautiful", "Dark", "Transcendent", "Groovy", "Melancholic" };
inline const char* const kBowRoleNames[kBowRoles] = { "Swell", "Progression", "Sequence", "Line" };
enum BowRole { kRoleSwell = 0, kRoleProgression = 1, kRoleSequence = 2, kRoleLine = 3 };

/** The Phrase parameter has this many places, so the library can grow without moving
    a phrase's place in a host's automation. */
constexpr int kBowPhraseSlots = 4096;

} // namespace jousimies::dsp

#include "BowshotsLibraryData.h"

namespace jousimies::dsp
{

constexpr int kNumBowPhrases = (int) (sizeof (kBowPhrases) / sizeof (kBowPhrases[0]));
static_assert (kNumBowPhrases <= kBowPhraseSlots);

} // namespace jousimies::dsp
