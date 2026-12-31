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
      - vel: loudness 1 .. 16 (1 .. 127 in the last two roles).
      - colour: only in the last two roles, see below.
      - The written scale is the one the degrees were thought in; a held
        chord (or the Scale setting) can turn the phrase major or minor.

    Roles
      Swell        sustained chords that bloom (the default Bowshots sound)
      Progression  chord changes with rhythm
      Sequence     harmonic sequences: notes that enter one by one and ring
      Line         one note at a time (melody or bass line)
      Players      several parts for strings that read their notes: every note
                   has a colour and a length that is known when it starts
      Singers      the same for a choir whose words go by note colour: every
                   note sings a whole word

    In the last two a note says which of the sixteen note colours it has, as if
    it was drawn in the piano roll. A note that is written a tick longer than
    the way to the next one of its part is slurred into it, whatever Length
    says. One part leads: it is the one that Flair varies (the others keep
    still), and its notes may be doubled an octave below, in every variation.

    The library is written by tools/make_bowshots.py into BowshotsLibraryData.h
    (never edited by hand): 1,200 phrases for any sound (200 classical, 200
    cinematic, 100 jazz, 100 soul, 100 gospel, 200 trance, 200 house and 100
    hip-hop), and after them the ones for players and singers, which are written
    by hand in tools/bowshots_parts.py. A song or a preset stores a phrase by its number, so phrases are
    only ever added at the END of the library.
  ==============================================================================
*/
#pragma once

#include <cstdint>

namespace jousimies::dsp
{

struct BowWritten { int16_t at, len; int8_t deg, alt; uint8_t vel; uint8_t colour = 0; };     // (the byte was free: the older phrases leave it out)
constexpr uint8_t kBowColour = 31, kBowLeads = 32, kBowDoubled = 64;     // what is in that byte: 1 + the note's colour (0: none), it belongs to the part that leads, it is doubled an octave below

/** How a note of a phrase in parts is played (kBowTouches; made by tools/bowshots_parts.py). Its start and its end are off the
    grid by so many hundredths of half a beat; `pan` is where its part sits, -100..100. `arm` is the course of its loudness:
    it begins as many dB under itself as the high four bits say and ends as many under as the low four. */
struct BowTouch
{
    int8_t late = 0, tail = 0; uint8_t arm = 0; int8_t pan = 0;                 // (pan: -100..100, or kStraight)
    static constexpr int8_t kStraight = 127;    // in the middle, and the finger goes straight to the note: a fiddle does not slide into it or fall off it
    bool  straight() const noexcept { return pan == kStraight; }
    float seat() const noexcept     { return straight() ? 0.0f : 0.01f * (float) pan; }
};
constexpr float kBowTouchBeat = 200.0f;          // of these make a beat

/** Where the arm of a note stands `t` (0..1) of the way through it, in dB: nothing or below. It gives quickly at first, comes
    to rest at its peak and falls away from there. */
inline float bowArmAt (uint8_t arm, float t) noexcept
{
    const float from = (float) (arm >> 4), to = (float) (arm & 15);
    if (arm == 0) return 0.0f;
    const float peak = to <= 0.0f ? 1.0f : from <= 0.0f ? 0.0f : 0.15f + 0.6f * from / (from + to);
    const float x = t < peak ? 1.0f - t / peak : peak < 1.0f ? (t - peak) / (1.0f - peak) : 0.0f;
    return -(t < peak ? from : to) * x * x;
}

struct BowInfo
{
    const char* name;
    const char* chords;                              // the progression in Roman numerals ("" if the phrase has none)
    uint8_t genre, mood, role, bars, scale, swing;   // scale: index into kBowScaleNames; swing 0..100
    int32_t first, numNotes;                         // its notes in bowdata::kNotes
};

constexpr int kBowGenres = 11, kBowMoods = 5, kBowRoles = 6;
inline const char* const kBowGenreNames[kBowGenres] = { "Classical", "Cinematic", "Jazz", "Soul", "Gospel", "Trance", "House", "Hip-hop", "Pop", "Folk", "Ambient" };
inline const char* const kBowMoodNames[kBowMoods] = { "Beautiful", "Dark", "Transcendent", "Groovy", "Melancholic" };
inline const char* const kBowRoleNames[kBowRoles] = { "Swell", "Progression", "Sequence", "Line", "Players", "Singers" };
enum BowRole { kRoleSwell = 0, kRoleProgression = 1, kRoleSequence = 2, kRoleLine = 3, kRolePlayers = 4, kRoleSingers = 5 };
/** The notes of such a phrase have colours and lengths, for sounds that read them. */
constexpr bool bowInParts (int role) noexcept { return role >= kRolePlayers; }

/** The Phrase parameter has this many places, so the library can grow without moving
    a phrase's place in a host's automation. */
constexpr int kBowPhraseSlots = 4096;

//==============================================================================
// Automation: what a phrase moves besides its notes. Up to four lanes, each with a target, a shape, the time one shape takes
// and an amount either way. It runs in the phrase and not in the host, so it does the same in every kind of plugin. A few
// phrases have some written into them (kBowAutomation); most have none, and the player can put lanes of their own in its place.
// New targets, shapes and times only at the END of their lists: presets and songs store the number.
enum class BowMove : int { none = 0, cutoff, resonance, pan, volume, bowPressure, bowPosition, vowel, granular, ensemble, modX, modY, count };
inline constexpr const char* kBowMoveNames[]  = { "Nothing", "Cutoff", "Resonance", "Pan", "Volume", "Bow pressure", "Bow position", "Vowel morph", "Granular mix", "Ensemble mix",
                                                  "Brightness (Mod X)", "Pressure (Mod Y)" };
enum class BowShape : int { rise = 0, fall, swell, wave, step, random, count };
inline constexpr const char* kBowShapeNames[] = { "Rise", "Fall", "Swell", "Wave", "Step", "Random" };
enum class BowOver : int { note = 0, beat, bar, twoBars, fourBars, phrase, count };
inline constexpr const char* kBowOverNames[]  = { "Each note", "1 beat", "1 bar", "2 bars", "4 bars", "Whole phrase" };
constexpr int kBowLanes = 4;

struct BowLane
{
    int32_t target = 0, shape = 0, over = 0; float amount = 0.5f;   // amount: -1..1
    bool moves() const noexcept { return target > 0 && target < (int) BowMove::count && amount != 0.0f; }
    /** The vowel and the two mixes are one for the whole sound; everything else is each note's own. */
    bool isForAll() const noexcept { return target == (int) BowMove::vowel || target == (int) BowMove::granular || target == (int) BowMove::ensemble; }
};
/** How far an amount of 100 % goes: octaves of cutoff, and parts of the whole way for the rest. */
inline float bowMoveScale (int target) noexcept
{
    switch ((BowMove) target)
    {
        case BowMove::cutoff:       return 3.0f;
        case BowMove::resonance:
        case BowMove::granular:     return 0.4f;
        case BowMove::volume:       return 0.9f;
        case BowMove::bowPressure:
        case BowMove::bowPosition:
        case BowMove::modX:         return 0.5f;
        default:                    return 1.0f;
    }
}

/** The lanes that are written into a phrase. */
struct BowAutomation { int phrase; BowLane lane[kBowLanes]; };

} // namespace jousimies::dsp

#include "BowshotsLibraryData.h"

namespace jousimies::dsp
{

constexpr int kNumBowPhrases = (int) (sizeof (kBowPhrases) / sizeof (kBowPhrases[0]));
static_assert (kNumBowPhrases <= kBowPhraseSlots);

/** How note `index` of bowdata::kNotes is played (the older phrases: as it is written). */
inline BowTouch bowTouchOf (int index) noexcept { return index >= bowdata::kTouchFrom ? bowdata::kTouches[index - bowdata::kTouchFrom] : BowTouch {}; }

/** The lanes written into a phrase, or nullptr where there are none. */
inline const BowLane* bowAutomationOf (int phrase) noexcept
{
    for (const auto& a : kBowAutomation) if (a.phrase == phrase) return a.lane;
    return nullptr;
}

} // namespace jousimies::dsp
