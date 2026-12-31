/*
  ==============================================================================
    Jousimies - AcousticScore.h

    Seventeen bars that show what Intelligent strings read (AcousticReading.h): what
    "To piano roll" writes into FL Studio, and what other hosts get as a MIDI file.
    Four phrases, to listen to and to change. They are written for 80 to 140 beats a
    minute: slower or faster, a note gets too long or too short for the stroke it is
    meant to show.

      bars 1 to 4     A MELODY IN AUTO, all in the first colour that reads by itself
        1    three notes that overlap: one bow, the finger slides
        2    four notes of half a beat: staccato, two plain and two hammered
        3    eight very short notes: four soft ones are plucked, four hard ones bounced
        4    one pitch eight times in a beat: a tremolo. Then a grace note, a step
             under a long soft note that swells in and gets its vibrato late

      bars 5 to 9     A COLOUR FOR EVERY STROKE: bowed, staccato, spiccato, pizzicato,
                      tremolo, marcato, harmonics, snap pizzicato, col legno, each in
                      the colour that plays it, a soft note and then a loud one: the
                      velocity still shapes the stroke. Under them one low note in
                      another colour that reads by itself: it is somebody else's,
                      and sounds on through all of it

      bars 10 to 13   SLIDES AND SLURS
        10   a long note, and a second one of its colour that begins inside it.
             Make the second a slide note in FL Studio: the first slides up to it
        11   four notes that overlap, a step apart: short slides
        12   an octave that overlaps: a long slide
        13   two colours cross: each slurs its own notes and leaves the other alone

      bars 14 to 17   SHORT AGAINST LONG, SOFT AGAINST LOUD
        14, 15   one pitch, one velocity, four lengths: plucked, staccato, a bow, the
                 whole bow
        16, 17   one length, four velocities: over the fingerboard, plain, accented,
                 near the bridge
  ==============================================================================
*/
#pragma once

#include "AcousticReading.h"
#include "BowshotsMidi.h"

namespace jousimies::dsp
{

inline constexpr int kStrokeScoreBars = 17;

/** Those bars, in beats from their beginning. lanes: how each of the sixteen colours plays (StrokeLane). A stroke that no colour
    plays is left out, and so is the second part where only one colour reads by itself. */
inline std::vector<BowMidiEvent> strokeScore (const int* lanes)
{
    std::vector<BowMidiEvent> notes;
    const auto colourOf = [&] (StrokeLane lane, int after = -1)
    {
        for (int c = after + 1; c < ReadingParams::kColours; ++c)
            if (lanes[c] == (int) lane) return c;
        return -1;
    };
    const int automatic = colourOf (StrokeLane::automatic), other = automatic < 0 ? -1 : colourOf (StrokeLane::automatic, automatic);
    const auto add = [&] (int colour, double at, double lasts, int note, float velocity)
    {
        if (colour >= 0) notes.push_back ({ at, lasts, note, velocity, colour });
    };
    constexpr float pp = 0.2f, soft = 0.3f, mf = 0.45f, f = 0.72f, hard = 0.8f, ff = 0.95f;     // (Auto plucks a very short note under 0.5)
    constexpr int D3 = 50, A3 = 57, D4 = 62, E4 = 64, F4 = 65, G4 = 67, Gs4 = 68, A4 = 69, B4 = 71, C5 = 72, D5 = 74, E5 = 76;

    // ---- Bars 1 to 4: a melody in Auto ----
    add (automatic, 0.0, 2.1, A4, mf);                                              // (a tenth of a beat under the next note: a slur)
    add (automatic, 2.0, 1.1, B4, mf);
    add (automatic, 3.0, 1.0, C5, mf);
    const int quavers[4] = { E5, D5, C5, B4 };
    for (int i = 0; i < 4; ++i) add (automatic, 4.0 + i, 0.5, quavers[i], i < 2 ? mf : f);
    const int broken[4] = { A4, C5, E5, C5 };
    for (int i = 0; i < 8; ++i) add (automatic, 8.0 + 0.5 * i, 0.2, broken[i % 4], i < 4 ? soft : hard);
    for (int i = 0; i < 8; ++i) add (automatic, 12.0 + 0.125 * i, 0.1, E5, 0.6f);
    add (automatic, 13.0, 0.125, Gs4, mf);
    add (automatic, 13.125, 2.875, A4, soft);

    // ---- Bars 5 to 9: a colour for every stroke ----
    constexpr StrokeLane forced[] = { StrokeLane::bowed, StrokeLane::staccato, StrokeLane::spiccato, StrokeLane::pizzicato, StrokeLane::tremolo,
                                      StrokeLane::marcato, StrokeLane::harmonics, StrokeLane::snapPizzicato, StrokeLane::colLegno };
    double at = 16.0;
    for (const auto lane : forced)
    {
        const int colour = colourOf (lane);
        add (colour, at,       0.9, lane == StrokeLane::harmonics ? D5 : D4, soft);
        add (colour, at + 1.0, 0.9, lane == StrokeLane::harmonics ? A4 + 12 : A4, ff);
        at += 2.0;
    }
    add (other, 16.0, 18.0, D3, mf);

    // ---- Bars 10 to 13: slides and slurs ----
    add (automatic, 36.0, 4.0, D4, mf);
    add (automatic, 38.0, 1.5, A4, mf);                                             // (the one to make a slide note)
    const int steps[4] = { D4, E4, F4, G4 };
    for (int i = 0; i < 4; ++i) add (automatic, 40.0 + i, i < 3 ? 1.08 : 1.0, steps[i], mf);
    add (automatic, 44.0, 2.08, A3, mf);
    add (automatic, 46.0, 2.0,  A4, mf);
    add (automatic, 48.0, 2.08, A4, mf);
    add (automatic, 50.0, 2.0,  D4, mf);
    add (other,     48.0, 2.08, D4, mf);
    add (other,     50.0, 2.0,  A4, mf);

    // ---- Bars 14 to 17: short against long, soft against loud ----
    add (automatic, 52.0, 0.2, A4, mf);
    add (automatic, 53.0, 0.5, A4, mf);
    add (automatic, 54.0, 1.5, A4, mf);
    add (automatic, 56.0, 3.5, A4, mf);
    const float dynamics[4] = { pp, mf, f, ff };
    for (int i = 0; i < 4; ++i) add (automatic, 60.0 + 2.0 * i, 1.9, A4, dynamics[i]);
    return notes;
}

} // namespace jousimies::dsp
