/*
  ==============================================================================
    Jousimies - AcousticReading.h

    INTELLIGENT STRINGS: the players read the notes.

    A string player does not change instruments to pluck a note. They read what
    is written and change their hands. With Intelligent on (acIntelligent), every
    note of the Acoustic engine is read before it is played, and gets the stroke,
    the ornament and the intonation that its place in the music asks for. No key
    switches. What is read:

      1. the COLOUR of the note: in FL Studio's piano roll, elsewhere its MIDI
         channel. A colour is a row of desks of its own, and has a way of
         playing (StrokeLane). The first colour reads by itself (Auto).
      2. how LONG the note is, where the host says so when it starts (FL Studio
         does for the notes of its piano roll: that is all the looking ahead
         there is). Where nobody knows, the key going up tells: see below.
      3. how HARD the key is struck: four dynamics, which change the sound and
         not only the loudness (Dynamics).
      4. what was played BEFORE it in its colour: how long ago, how far away,
         how fast (legato, bows that go down and up in turn, tremolo, a grace
         note, a slide into a note after a rest).
      5. what goes on while it sounds: its bend (a slide note of FL Studio is
         one), the mod wheel, expression and pressure. All of them belong to the
         note or to its colour, never to the whole instrument.

    Three things here are left to chance, each with a generator of its own: how
    far a fast run strays (kLoose), what makes no two notes of a player alike
    (kNuance: the bow a hair heavier or nearer the bridge, a vibrato that
    begins a moment sooner), and which slides are carried and how long each one
    takes (kCarried); the last two with Human, and nothing of them at Human 0.
    The generators begin anew with the reader, so the same song from its start
    is played the same way every time.

    A HELD NOTE IS NOT HELD STILL (with Human, nothing at Human 0). A down-bow
    begins at the heavy end of the bow and ends at its tip, an up-bow the other
    way round (kLean); the arm never keeps its weight and its place on the
    string for long (kMoves: a new place every third of a second or so, which
    the voice walks to: PerNoteVoice); and a line is played toward its high
    notes and away from its low ones (kContour).

    A CHANGE OF STROKE is prepared. The first note of another kind of stroke in
    a colour (a tremolo after bowed notes, a bowed note after staccato, a pluck
    after the bow), or of a colour that comes in with another kind than the one
    that was just being played, is not thrown in: a tremolo and a bowed note
    grow out of a lighter bow, a short stroke or a pluck begins softer and a
    little longer (kPoise). And a note that COMES IN UNDER NOTES OF ITS COLOUR
    that are already sounding (a tremolo that gets another pitch, a long note
    added to a chord) begins far below them and grows to match (kComesIn).

    ------------------------------------------------------------------------
    THE STROKE OF A NOTE IN AUTO (StringReader::down)

      by its length, where it is known:
        under 150 ms (kVeryShort), or under a sixteenth of the song up to 250 ms
            a key softer than Stroke sensitivity (64 at 50 %)      PIZZICATO
            a harder one                                           SPICCATO
        under 400 ms (kShort)                                      STACCATO, as long as the note
        any length, begun under the held note before it (a slur)  BOWED on, on the same bow
        under 1.2 s (kLong)                                        BOWED, a new bow for every note,
                                                                   a slight vibrato after 300 ms
        longer                                                     BOWED with the whole bow: a soft key
                                                                   swells in twice as slowly, the vibrato
                                                                   grows for 0.9 s, the bow gains weight
        the same pitch again within a sixth of a second            TREMOLO, from the second note on
      by its velocity, on top of that:
        106 and over, a pluck                                      SNAP PIZZICATO (Bartok)
        76 and over, a staccato                                    hammered: see MARTELE below
        24 and under (at Frills 50 %), from G5 up, 1.2 s or more   a HARMONIC

    WHERE NOBODY KNOWS THE LENGTH (a played keyboard, a host that does not say)
    a note in Auto begins bowed, with the start its velocity asks for, and the
    key going up decides what it was (NoteReading::endsAfter):
        up within 150 ms    the string is left to ring, as a plucked one (a soft key: 0.45 s on
                            violins .. 1.1 s on basses) or as a bounced bow leaves it (a hard
                            key: 0.22 .. 0.36 s)
        up within 400 ms    the bow stops on the string: 60 to 100 ms
        later               the Release of the sound
    So a short tap is a short ringing note, though it began with the bow: a
    pluck needs a finger from the first moment, which only a known length or the
    Pizzicato colour can give.

    THE OTHER COLOURS play their stroke whatever the length, and velocity, length
    and bend shape it all the same: a forced pluck snaps at ff, a forced staccato
    is as long as its note, a forced bow goes from the fingerboard to the bridge.

    ------------------------------------------------------------------------
    THE FOUR DYNAMICS (Dynamics; every figure runs from the soft end of its
    dynamic to the loud one, and goes over into the next within seven velocities)

        velocity      the bow comes in   where it sits        weight   rosin     vibrato
        1 to 35  pp   150 to 95 ms       over the fingerboard  lighter  -2 dB     hardly any, late
        36 to 75 mp   60 to 45 ms        natural               as set   as set    as set
        76 to 105 f   38 to 28 ms        nearer the bridge     firmer   +2 dB     deeper, sooner
        106 to 127 ff 22 to 16 ms        at the bridge         hardest  +4 dB     deepest, soonest
    (On top of what the players do with velocity anyway: see AcousticNote::render.)

    HOW A BOWED NOTE BEGINS. A string does not sound the moment the bow moves: on
    a violin the tone takes 70 to 130 ms to build up to nine tenths of what it
    will be, and only two to five attacks in ten are clean (Guettler and
    Askenfelt, "Acceptance limits for the duration of pre-Helmholtz transients
    in bowed string attacks", JASA 1997). So the times above are on top of the
    Attack of the sound, a note that is read begins low and grows into itself
    rather than leaping (NoteReading::late), and with Human no two begin alike:
    one takes a third longer than the next, one starts lower (kNuance, kLate).

    ------------------------------------------------------------------------
    ONE COLOUR, ONE LINE
      Notes of one colour that overlap are slurred: the same players, no new
      start, and the finger gets there (glideSeconds: 20 ms for a semitone, 35 ms
      for a minor third, 60 ms for a fifth, 90 ms for an octave or more, at Legato
      glide 50 %, for a soloist; a quartet takes 0.8 of that and a desk 0.6;
      twice that at 100 %, a finger that falls at 0 %): quickly, as
      a finger that is put down or a hand that shifts, so that the slide is
      there and is not a bend. With Human above nothing no two are alike, and
      now and then, from a minor third on, the hand carries the note over: a
      slide that is meant, twice as long, which leaves late and lands softly
      (kCarried). Notes that
      touch, or leave less than 60 ms between them, are the same players with a
      turned bow (detache). After a longer gap the note is a new one, and the bow
      goes down and up in turn in every colour, an up-bow 1.5 dB softer; after
      0.9 s of rest it begins down-bow again.
      Notes of different colours never join and never stop each other: they are
      other desks (divisi).

    ------------------------------------------------------------------------
    NOT THERE YET, and not faked ([MISSING - needs model]):
      MARTELE as a stroke of its own. A hammered stroke presses the string
        before the bow moves and stops dead. The nearest thing here is a firm
        staccato, a tenth longer than a plain one: that is what a hard key gets.
      THE RUB OF A FINGERTIP that slides along the string. A slide here is the
        pitch alone, and the bow lets up on the way (glideDip).
      Intonation by the CHORD that sounds. The key of the music is guessed from
        what has been played (KeyGuess), not from the notes that sound together.
  ==============================================================================
*/
#pragma once

#include "Acoustic.h"

namespace jousimies::dsp
{

/** How the notes of a colour are played. automatic: read note by note (see the top of the file). The others
    play one stroke of AcousticArticulation whatever comes. New entries only ever go at the end: sounds and
    automation store the index. */
enum class StrokeLane : int { automatic = 0, bowed, staccato, spiccato, pizzicato, tremolo, marcato, harmonics, snapPizzicato, colLegno, count };
inline constexpr const char* kStrokeLaneNames[] = { "Auto", "Bowed", "Staccato", "Spiccato", "Pizzicato", "Tremolo", "Marcato",
                                                    "Harmonics", "Snap pizzicato", "Col legno" };
/** The parameters that hold a lane have room for this many: the list can grow at its end without moving a lane's
    place in a host's automation. */
inline constexpr int kStrokeLaneSlots = 32;

/** The stroke a colour plays (automatic: bowed, until the note has been read). */
inline constexpr int strokeOfLane (int lane) noexcept
{
    constexpr AcousticArticulation strokes[(int) StrokeLane::count] = {
        AcousticArticulation::sustain, AcousticArticulation::sustain, AcousticArticulation::staccato, AcousticArticulation::spiccato,
        AcousticArticulation::pizzicato, AcousticArticulation::tremolo, AcousticArticulation::marcato, AcousticArticulation::harmonics,
        AcousticArticulation::snapPizzicato, AcousticArticulation::colLegno };
    return (int) strokes[lane >= 0 && lane < (int) StrokeLane::count ? lane : 0];
}

/** The colours as they come: the first one reads (FL Studio's own green, and MIDI channel 1, which is where everything
    arrives that knows nothing of colours), the next nine play one stroke each, and the last six read again: parts of
    their own for whoever writes divisi. */
inline constexpr int kLaneOfColour[16] = {
    (int) StrokeLane::automatic, (int) StrokeLane::bowed,     (int) StrokeLane::staccato,      (int) StrokeLane::spiccato,
    (int) StrokeLane::pizzicato, (int) StrokeLane::tremolo,   (int) StrokeLane::marcato,       (int) StrokeLane::harmonics,
    (int) StrokeLane::snapPizzicato, (int) StrokeLane::colLegno, (int) StrokeLane::automatic,  (int) StrokeLane::automatic,
    (int) StrokeLane::automatic, (int) StrokeLane::automatic, (int) StrokeLane::automatic,     (int) StrokeLane::automatic };

/** What the player has set: the controls of Intelligent strings, and what else a note is read by. */
struct ReadingParams
{
    static constexpr int kColours = 16;
    int   lanes[kColours] = { kLaneOfColour[0],  kLaneOfColour[1],  kLaneOfColour[2],  kLaneOfColour[3],  kLaneOfColour[4],  kLaneOfColour[5],
                              kLaneOfColour[6],  kLaneOfColour[7],  kLaneOfColour[8],  kLaneOfColour[9],  kLaneOfColour[10], kLaneOfColour[11],
                              kLaneOfColour[12], kLaneOfColour[13], kLaneOfColour[14], kLaneOfColour[15] };
    float sense      = 0.5f;    // Stroke sensitivity: a very short note softer than this is plucked (0.5: velocity 64)
    float glide      = 0.5f;    // Legato glide: 0 the finger falls .. 0.5 as players slide .. 1 twice as slowly
    float vibrato    = 0.5f;    // the Vibrato knob (so that no vibrato gets wider than kVibratoMost)
    float vibDelay   = 0.4f;    // Vibrato delay: seconds until it begins at mp, 0.25 .. 0.6
    float frills     = 0.5f;    // Frills: 0 none .. 1 all of them, as far as they go
    float intonation = 0.5f;    // Intonation: 0 perfect .. 0.5 natural .. 1 expressive
    int   frill      = 0;       // the Frill of the panel: what a note gets where nothing else is chosen for it
    float length     = 0.5f;    // the Length of the panel: a short stroke is as long as its note, and by this much longer or shorter
    bool  alone      = false;   // one player to a note, and nobody behind: a soloist
    float sixteenth  = 0.0f;    // seconds a sixteenth of the song lasts (0: it stands still)
    // What a sound made for one job settles about Auto (all of them as the top of the file says where they stand so):
    int   shortPlays = 0;       // ShortPlays: what a very short note is
    float lengths    = 0.5f;    // Note lengths: the limits between very short, short and long notes, 0 half .. 0.5 as written .. 1 three times
    bool  tremolo    = true;    // one pitch more than six times a second becomes a tremolo
    float plain      = kPlainKey;   // Plain at: the velocity (of 1) that is played plainly, in the middle of mp and mf
    float shakes     = 1.0f;    // Tremolo: how hard a tremolo shakes, 0 a shimmer .. 1 as built .. 2 every stroke apart
    float human      = 0.0f;    // Human: how unlike two notes of the same player are, 0 not at all (the rules as written) .. 0.5 as players .. 1 twice that
    int   players    = 1;       // how many play a note, with the ones behind them: one differs most, a desk evens out

    /** The velocity of 56, the middle of the plain dynamic. */
    static constexpr float kPlainKey = 56.0f / 127.0f;
    /** A key as hard as `plain` is read as kPlainKey, the softest and the hardest key stay what they are, and it runs
        straight in between. So a host whose usual velocity is high (FL Studio: 78 %) can be met in the middle. */
    static float readAs (float velocity01, float plain) noexcept
    {
        const float v = clampf (velocity01, 0.0f, 1.0f), p = clampf (plain, 0.2f, 0.95f);
        if (std::abs (p - kPlainKey) < 1.0e-4f) return v;
        return v <= p ? v * (kPlainKey / p) : kPlainKey + (v - p) * ((1.0f - kPlainKey) / (1.0f - p));
    }
    /** How many times the written limits a note may last (see lengths). */
    static float lengthsTimes (float lengths) noexcept
    {
        const float x = clampf (lengths, 0.0f, 1.0f);
        return x <= 0.5f ? 0.5f + x : 1.0f + 4.0f * (x - 0.5f);
    }
};

/** What Auto plays for a very short note. bothByKey: a pluck under Stroke sensitivity, a bounced bow over it. bowed:
    no note is short to it, however short: the bow is drawn, and a key let go at once has the Release of the sound (a
    pad never taps). New ones at the end only. */
enum class ShortPlays : int { bothByKey = 0, plucked, bounced, staccato, bowed, marked, count };
inline constexpr const char* kShortPlaysNames[] = { "Pluck or bounce", "Pluck", "Bounce", "Staccato", "Bow", "Staccato, marked" };

/** The four dynamics: what a key's velocity does to the bow, besides how loud the note is. Every row has eight
    figures: for the soft and the loud end of pp, mp, f and ff, at the velocities of kAt. In between they run straight,
    also from one dynamic into the next (from 32 to 39, from 72 to 79, from 102 to 109): a key that is one step harder
    is never another instrument. */
struct Dynamics
{
    static constexpr int kPlaces = 8;
    static constexpr float kAt[kPlaces]         = { 1.0f,   32.0f,  39.0f, 72.0f, 79.0f, 102.0f, 109.0f, 127.0f };
    // how long the bow takes to bring a held note in, in ms, on top of the Attack of the sound
    static constexpr float kAttackMs[kPlaces]   = { 150.0f, 95.0f,  60.0f, 45.0f, 38.0f, 28.0f,  22.0f,  16.0f };
    // where the bow sits, against Position: toward the fingerboard (sul tasto) or the bridge (sul ponticello)
    static constexpr float kPosition[kPlaces]   = { -0.12f, -0.08f, 0.0f,  0.0f,  0.04f, 0.08f,  0.18f,  0.25f };
    // its weight, against Bow
    static constexpr float kBow[kPlaces]        = { -0.06f, -0.03f, 0.0f,  0.0f,  0.05f, 0.08f,  0.12f,  0.18f };
    // its noise, against Rosin. Measured on a recorded solo violin, a loud held note has its noise 30 dB under its
    // tone and a soft one 23 dB: a firm bow holds the string and a light one lets air through.
    static constexpr float kRosin[kPlaces]      = { 1.0f,   1.0f,   1.0f,  1.0f,  0.8f,  0.6f,   0.4f,   0.3f };
    // (a short stroke scratches more the harder it is played: its noise is the stroke's own)
    static constexpr float kRosinStroke[kPlaces] = { 0.8f,  0.85f,  1.0f,  1.0f,  1.2f,  1.3f,   1.45f,  1.6f };
    // How a held note lands. The hair meets the string before the string sounds: for the first few hundredths of a
    // second a recorded loud note is as much noise as tone (2 dB between them, 7 dB in a soft one), and it is 2.5 dB
    // over its held level 60 ms in, before the bow settles. So many times the start's noise (AcousticParams::Begins::
    // hiss), and so many dB over (NoteReading::lands).
    static constexpr float kStartHiss[kPlaces]  = { 1.0f,   1.3f,   1.7f,  2.2f,  2.6f,  3.2f,   4.0f,   4.4f };
    static constexpr float kLandsDb[kPlaces]    = { 0.0f,   0.0f,   0.0f,  0.5f,  1.2f,  1.8f,   2.5f,   3.0f };
    // how deep the vibrato gets, against Vibrato (at 50 %: 15 cents either way)
    static constexpr float kVibDeep[kPlaces]    = { 0.1f,   0.3f,   0.65f, 0.78f, 0.86f, 1.0f,   1.1f,   1.2f };
    // and when it begins, against Vibrato delay
    static constexpr float kVibDelay[kPlaces]   = { 1.5f,   1.4f,   1.05f, 0.95f, 0.85f, 0.75f,  0.7f,   0.65f };

    // From which velocity on a staccato is hammered, and a pluck snaps (the first of f, the first of ff).
    static constexpr float kHammered = 75.5f, kSnaps = 105.5f;

    static float at (const float (&row)[kPlaces], float velocity127) noexcept
    {
        if (velocity127 <= kAt[0]) return row[0];
        for (int i = 1; i < kPlaces; ++i)
            if (velocity127 <= kAt[i]) return row[i - 1] + (row[i] - row[i - 1]) * (velocity127 - kAt[i - 1]) / (kAt[i] - kAt[i - 1]);
        return row[kPlaces - 1];
    }
};

/** What a note has been read as: told to its voice when it starts (PerNoteVoice::read). reads false: it is played as
    the panel says, and nothing here is looked at. */
struct NoteReading
{
    // The lengths that part the strokes, in seconds (see the top of the file).
    static constexpr float kVeryShort = 0.15f, kSixteenthMost = 0.25f, kShort = 0.4f, kLong = 1.2f;

    bool  reads     = false;
    int   part      = 0;        // whose line it belongs to: 1..16 the colours, 0 a note without one
    int   lane      = 0;        // StrokeLane of its colour
    int   stroke    = 0;        // AcousticArticulation
    int   frill     = 0;        // AcousticFrill
    float frillAmount = 0.5f;
    bool  watched   = false;    // nobody has said how long it lasts
    bool  stops     = true;     // a key let go soon stops the bow on the string (not where Auto bows everything)
    float louder    = 0.0f;     // how much harder the key was than it is read as (Plain at): its note is as loud as the key was
    float poise     = 0.0f;     // it is the first of another kind of stroke: how much of a prepared change it gets, 0 none .. 1 all
    bool  rings     = false;    // a key that is let go at once leaves the string ringing (Auto)
    bool  again     = false;    // the same pitch comes again so soon that it is a tremolo: the string that still rings is bowed on
    int   graceOf   = -1;       // the key of the grace note that leads into it (-1: there is none)
    float lasts     = 0.0f;     // seconds, where the host has said (0: it has not)
    float veryShort = kVeryShort;   // what counted as very short when it began (the song's sixteenth may, and Note lengths)
    float shortBelow = kShort, longFrom = kLong;    // and as short, and as long
    float pluckBelow = 0.5f;    // the velocity under which a very short note is a pluck
    // the bow
    float attack    = 0.0f;     // seconds it takes to bring a held note in, on top of Attack
    float late      = 0.0f;     // how low it begins before it grows: 0 as the sound's envelope says .. 1 well under a straight line
    float vibRate   = 1.0f;     // the speed of the vibrato, against the players' own
    float bow       = 0.0f;     // its weight, against Bow
    float position  = 0.0f;     // its place, against Position
    float rosin     = 1.0f;     // its noise, against Rosin
    float arc       = 0.0f;     // how much weight it gains on the way into a long note
    float length    = -1.0f;    // the Length of a short stroke (below nothing: the panel's)
    int   bowGoes   = 0;        // a held note begins 1 down-bow, -1 up-bow, 0 as it comes
    float level     = 1.0f;     // an up-bow has less weight
    float bowLasts  = 1.0f;     // how long a full bow is made to last, against a desk player's 2 to 3 s
    float turnTime  = 1.0f, turnDeep = 1.0f;    // a turn of the bow, against a desk player's 40 to 70 ms and 3 to 5 dB
    // the left hand
    float vibDeep   = 1.0f;     // the vibrato's depth, against Vibrato
    float vibDelay  = -1.0f;    // seconds until it begins (below nothing: as the players have it)
    float vibGrows  = 0.3f;     // and how long it takes to grow
    float vibUnder  = 0.0f;     // cents its middle lies under the note
    float cents     = 0.0f;     // where the finger is put, against the keyboard's pitch
    float settles   = 0.0f;     // how far off the note begins (AcousticParams::settles)
    float tuned     = -1.0f;    // how far apart the desk tunes (AcousticParams::tuned)
    float glideFrom = 0.0f;     // the finger slides in from so many semitones away ..
    float glideSeconds = 0.0f;  // .. in this time (0: it falls)
    float glideDip  = 0.0f;     // and the bow lets up by this much on the way
    float glideLate = 0.0f;     // 0: it leaves and lands alike .. 1: it leaves late and lands softly (a slide that is carried)
    bool  glideOwn  = false;    // a slide that a section means: every player makes it alone (AcousticParams::slideFrom), and nothing is slid here
    // what goes on within a held note
    float lean      = 0.0f;     // the weight the bow has more at the note's start than in its middle, and less at its end (below nothing: the other way round)
    float moves     = 0.0f;     // how far the arm wanders while the note sounds: 1 a soloist at Human 50 %
    uint32_t seed   = 1u;       // where that wandering begins
    AcousticParams::Begins begins;      // how a short stroke or a pluck begins (all 1: as the stroke is written)
    // how the bow catches the string of a bowed note: no two catches are alike
    float bite      = 0.0f;     // so many times more of the bow's noise at the very start ..
    float biteBow   = 0.0f;     // .. with the bow this much heavier (it creaks) or lighter (it slips) ..
    float biteFor   = 0.05f;    // .. and both are gone after about this long (seconds)
    struct Flick { float at = 0.0f, lasts = 0.0f, semis = 0.0f; };
    float slideFrom = 0.0f, slideFor = 0.0f, slideCurve = 1.0f;     // a fiddler's upslide: semitones under the note, seconds, and how it hurries (under 1 at its start, over 1 at its end)
    float slideWaits = 0.0f;    // .. and in three parts: this share of its time the finger stays low and creeps, then it goes, then it lands softly (0: one curve)
    /** How far a slide has come (0..1) after this share of its time. In three parts it waits low while the bow takes the
        string, so that the low pitch is heard, goes faster and faster, and slows down onto the note. */
    float slideCome (float x) const noexcept
    {
        if (slideWaits <= 0.0f) return std::pow (x, slideCurve);
        const float crept = kSlideCreeps * std::min (1.0f, x / slideWaits);
        if (x <= slideWaits) return crept;
        const float u = (x - slideWaits) / (1.0f - slideWaits);
        // (hurrying at its start: most of the way at once and a long landing; at its end: a run-up and a short landing)
        const float goes = slideCurve < 1.0f ? 1.0f - std::pow (1.0f - u, 2.4f) : u * u * (3.0f - 2.0f * u);
        return crept + (1.0f - kSlideCreeps) * goes;
    }
    static constexpr float kSlideCreeps = 0.12f;       // how much of the way the finger creeps while it waits
    float fallAt = 0.0f, fallFor = 0.0f;                             // and a downslide: when it begins, how long it takes (a half step down)
    Flick flicks[2];            // a fiddler's cuts and taps in this note (lasts 0: none)
    float enters    = 0.0f;     // a part that comes in: how far its start is kept low and let grow late (0..1; halfway in, 18 dB under at 1)
    float lands     = 0.0f;     // a bow that lands on the string: the note is this many dB over its level at first ..
    float evens     = 1.0f;     // what makes up for a bow that was given more weight (StringReader::kFirm): the note is as loud as before
    float apart     = 1.0f;     // how far apart the players of a desk come in, against what Human says (a quick note: together)
    float landsFor  = 0.15f;    // .. and settles in about this long (seconds)
    // who plays it
    int   person    = 0;        // the player of this note (of a desk: its first chair), see AcousticParams::person
    float persons   = 0.0f;     // how much of the players' lasting characters is heard (AcousticParams::persons)
    /** Where a flicking finger has the pitch now, in semitones off the note (it is down within 4 ms and off as fast). */
    float flicksAt (float seconds) const noexcept
    {
        float off = 0.0f;
        if (slideFor > 0.0f && seconds < slideFor) off += slideFrom * (1.0f - slideCome (clampf (seconds / slideFor, 0.0f, 1.0f)));
        if (fallFor > 0.0f && seconds > fallAt)    off -= std::pow (clampf ((seconds - fallAt) / fallFor, 0.0f, 1.0f), 1.6f);
        for (const auto& f : flicks)
            if (f.lasts > 0.0f && seconds >= f.at && seconds < f.at + f.lasts)
                off += f.semis * clampf (std::min (seconds - f.at + 0.001f, f.at + f.lasts - seconds) * kFlickEdge, 0.0f, 1.0f);
        return off;
    }
    /** A flick is a hand at work, not a change of pitch alone: how far the tapping finger is down now (0..1). While it
        is, it damps the string and the bow rides lighter. */
    float flickIn (float seconds) const noexcept
    {
        for (const auto& f : flicks)
            if (f.lasts > 0.0f && seconds >= f.at && seconds < f.at + f.lasts)
                return clampf (std::min (seconds - f.at + 0.001f, f.at + f.lasts - seconds) * kFlickEdge, 0.0f, 1.0f);
        return 0.0f;
    }
    /** .. and when the finger is off again the bow has to catch the string anew (1 at that moment, gone in a twentieth of a second). */
    float flickCatch (float seconds) const noexcept
    {
        for (const auto& f : flicks)
            if (f.lasts > 0.0f && seconds >= f.at + f.lasts && seconds < f.at + f.lasts + 8.0f * kFlickCatches)
                return std::exp (-(seconds - f.at - f.lasts) / kFlickCatches);
        return 0.0f;
    }
    static constexpr float kFlickEdge    = 125.0f;      // a finger is down within 8 ms and off as fast (1 / seconds)
    static constexpr float kFlickDipDb   = 5.0f;        // how much quieter the string is under the tapping finger
    static constexpr float kFlickLight   = 0.15f;       // .. and how much lighter the bow
    static constexpr float kFlickCatch   = 0.9f, kFlickCatches = 0.012f;      // how much more the rosin grips as the string is caught again, and for how long (seconds)
    float landsAt (float seconds) const noexcept { return lands != 0.0f && seconds < 8.0f * landsFor ? lands * std::exp (-seconds / landsFor) : 0.0f; }
    float biteAt (float seconds) const noexcept { return seconds < 8.0f * biteFor ? std::exp (-seconds / biteFor) : 0.0f; }

    /** How the bow's weight goes along a long note: it grows into the note, and where the end is known, it eases
        toward it (0..1). */
    float arcAt (float seconds) const noexcept
    {
        if (arc <= 0.0f) return 0.0f;
        if (lasts > 0.0f) return std::sin (kPi * clampf (seconds / lasts, 0.0f, 1.0f));
        const float x = clampf ((seconds - 0.3f) * (1.0f / 1.2f), 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }

    /** Where the sliding finger is: how many semitones off the note, so long after its start; and how much of its
        level the note has meanwhile. */
    float glideAt (float seconds) const noexcept
    {
        if (glideOwn || glideSeconds <= 0.0f || seconds >= glideSeconds) return 0.0f;
        float x = clampf (seconds / glideSeconds, 0.0f, 1.0f);
        if (glideLate > 0.0f) { const float late = x * x; x += glideLate * 0.6f * (late - x); }     // (it stays longer where it was)
        return glideFrom * (1.0f - x * x * (3.0f - 2.0f * x));
    }
    /** How the bow's weight goes along a held note that leans (-1 .. 1, see lean). Where nobody knows how long it lasts,
        a bow of a second and a half is taken. */
    float leanAt (float seconds) const noexcept
    {
        return 1.0f - 2.0f * clampf (seconds / (lasts > 0.0f ? lasts : 1.5f), 0.0f, 1.0f);
    }
    float glideLevel (float seconds) const noexcept
    {
        if (glideOwn || glideDip <= 0.0f || glideSeconds <= 0.0f || seconds >= glideSeconds) return 1.0f;
        const float x = clampf (seconds / glideSeconds, 0.0f, 1.0f);
        // (a slide that is carried begins with a light bow, and the weight comes back as the finger arrives)
        return 1.0f - glideDip * std::sin (kPi * (glideLate > 0.0f ? std::sqrt (x) : x));
    }

    /** The key of a bowed note has gone up: how long the string is heard after it, in seconds to 60 dB down (below
        nothing: for as long as the Release of the sound says). heldFor: how long the key was down. place: 0 basses ..
        3 violins. See the top of the file. */
    float endsAfter (float heldFor, float velocity01, float place) const noexcept
    {
        if (! reads || stroke != (int) AcousticArticulation::sustain) return -1.0f;
        const float low = clampf (1.0f - place * (1.0f / 3.0f), 0.0f, 1.0f);
        if (rings && heldFor < veryShort) return velocity01 < pluckBelow ? 0.45f + 0.65f * low : 0.22f + 0.14f * low;
        if (stops && heldFor < shortBelow) return 0.06f + 0.04f * low;
        return -1.0f;
    }
};

/** Which key the music is in, by ear: every note that is played is remembered for a while, and what is remembered is
    held against the twenty-four keys. The figures are Krumhansl and Kessler's (1982): how well each of the twelve
    notes fits a major and a minor key, by the judgement of listeners. A key is only named when four different notes
    have been heard, and only given up for one that fits clearly better. */
class KeyGuess
{
public:
    static constexpr float kMajor[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static constexpr float kMinor[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    static constexpr float kRemembers = 12.0f;      // seconds after which a note counts for a third of what it did
    static constexpr float kClearly   = 0.05f;      // how much better another key has to fit (of 1)

    void reset() noexcept { for (auto& h : heard) h = 0.0f; key = -1; }

    /** A note is played. weight: 1 for a note like any other, more for one that is known to last. gone: seconds since
        the note before. */
    void hear (int midiNote, float weight, float gone) noexcept
    {
        const float left = std::exp (-std::max (0.0f, gone) * (1.0f / kRemembers));
        float all = 0.0f, mean = 0.0f;
        int   different = 0;
        for (auto& h : heard) h *= left;
        heard[(size_t) (((midiNote % 12) + 12) % 12)] += weight;
        for (const float h : heard) { all += h; if (h > 0.15f) ++different; }
        if (all < 1.0f) key = -1;                       // (it has been quiet for long: what was is forgotten)
        if (different < 4) return;
        mean = all * (1.0f / 12.0f);
        float spread = 0.0f;
        for (const float h : heard) spread += (h - mean) * (h - mean);
        if (spread <= 0.0f) return;
        float fits[24], best = -2.0f;
        int   which = -1;
        for (int k = 0; k < 24; ++k)
        {
            const auto& profile = k < 12 ? kMajor : kMinor;
            float pm = 0.0f, ps = 0.0f, both = 0.0f;
            for (const float p : profile) pm += p;
            pm *= 1.0f / 12.0f;
            for (int i = 0; i < 12; ++i)
            {
                const float p = profile[i] - pm;
                ps   += p * p;
                both += p * (heard[(size_t) ((i + k) % 12)] - mean);
            }
            fits[k] = both / std::sqrt (ps * spread);
            if (fits[k] > best) { best = fits[k]; which = k; }
        }
        if (key < 0 || best > fits[key] + kClearly) key = which;
    }

    bool isKnown() const noexcept { return key >= 0; }
    bool isMajor() const noexcept { return key >= 0 && key < 12; }
    /** Which step of the key a note is: 0 its keynote .. 11 the semitone under it (-1: no key is known). */
    int  stepOf (int midiNote) const noexcept { return key < 0 ? -1 : (((midiNote - key) % 12) + 12) % 12; }
    /** For the tests: 0..11 C major .. B major, 12..23 C minor .. B minor, -1 none. */
    int  get() const noexcept { return key; }

private:
    float heard[12] = {};
    int   key = -1;
};

//==============================================================================
/** Reads the notes of the Acoustic engine (see the top of the file). One of these for the whole instrument: it
    remembers, for every colour, what was played there and when. */
class StringReader
{
public:
    static constexpr int kColours = ReadingParams::kColours;
    static constexpr int kParts   = kColours + 1;           // a note without a colour is a part of its own

    // ---- Time ----------------------------------------------------------------------------------
    static constexpr float kChord         = 0.03f;          // notes that begin within this are one chord, and one stroke of the bow
    static constexpr float kTremoloWithin = 1.0f / 6.0f;    // the same pitch again within this: more than six notes a second
    static constexpr float kBowRests      = 0.9f;           // after so long a rest a colour begins down-bow again
    // No two notes alike, at Human 50 % and for a soloist (a quartet has 0.8 of it, a desk half): the most either way.
    struct Nuance { float bow, position, rosin, levelDb, vibDeep, vibDelay, attack, length, cents, settles; };
    static constexpr Nuance kNuance       = { 0.03f, 0.015f, 0.08f, 0.6f, 0.12f, 0.10f, 0.30f, 0.04f, 1.2f, 0.2f };
    // How a short stroke begins, at Human 50 % and for a soloist. Nobody lands a bow twice the same way: it bites a
    // little sooner or later, leans in more or less, scratches, rubs and knocks more or less. And a player who is
    // not a machine lands it a shade more gently than the stroke as it is written: the bow is set down, not dropped.
    struct Lands { float riseSlower, accentLess, knockLess, rise, accent, scratch, rubs, knock; };
    static constexpr Lands kLands         = { 1.25f, 0.88f, 0.8f, 0.4f, 0.12f, 0.4f, 0.35f, 0.4f };     // the first three: what is gentler; the others: how far one stroke is from the next, either way (rise in octaves)
    static constexpr float kLate          = 0.6f;           // how low a bowed note begins (NoteReading::late) at Human 50 %, and by half of that more or less from one to the next
    static constexpr float kVibratoSlower = 0.92f;          // the vibrato of a read note against the players' own speed (with Human: 6 % faster or slower from note to note)
    static constexpr float kMoodStays     = 0.7f;           // how much of the way the player held the bow for the note before is still there
    // A change of stroke that is prepared (see the top of the file).
    static constexpr float kPoiseWithin   = 2.0f;           // another kind of stroke within so long after the last one of its colour is a change
    static constexpr float kPoiseAcross   = 1.0f;           // .. and a colour that comes in so soon after another colour's other kind is half of one
    static constexpr float kPoiseRested   = 0.4f;           // .. where it has not played for this long itself
    static constexpr float kPoiseShakes   = 0.3f;           // a tremolo grows in over this much longer
    static constexpr float kPoiseDraws    = 0.2f;           // a bowed note over this much longer
    static constexpr float kPoiseLighter  = 0.04f;          // both with a bow this much lighter
    static constexpr float kPoiseSofterDb = -3.0f;          // a short stroke or a pluck is this much softer
    static constexpr float kPoiseLonger   = 0.08f;          // and a short stroke this much longer (of Length)
    /** How the bow catches the string (for a soloist at Human 50 %): the share of clean starts and of starts where
        the string slips (the rest creak), how much more of the bow's noise each kind has at its very start, how much
        lighter or heavier the bow is then, how much later a start that slips is there, and how long the catch takes. */
    struct Bite { float clean, slips, cleanNoise, slipNoise, creakNoise, bow, slipLater, least, most; };
    static constexpr Bite kBite = { 0.55f, 0.33f, 0.4f, 1.0f, 0.6f, 0.06f, 0.15f, 0.035f, 0.08f };
    /** A bowed short stroke of a soloist. The short strokes take the bow's wave into the string slowly, which was fitted
        to desks: measured on one violin, a staccato G4 had its overtones 15 dB lower than the same G4 held, and sounded
        like a pipe. A soloist's firm bow gives the string so much more of the wave's top (ShortStroke::Plan::crisp);
        two or three players half of it. */
    static constexpr float kStrokeBright = 4.0f;
    static constexpr float kQuickNone = 0.12f, kQuickAll = 0.5f;     // a bowed note this short comes in at once, one this long as a long note does; between them more and more of it
    static constexpr float kQuickApart = 0.2f;          // and the players of a desk are this close together on it, against a long note (30 to 55 ms at Human 50 %)
    static constexpr float kQuickSlide = 0.02f;         // and the finger of the shortest takes no longer than this to be there (seconds)
    static constexpr float kLowHush   = 0.7f;            // the lowest held notes of one to three players (C3 and under) have this much less of the bow's noise, G4 and higher all of it
    static constexpr float kLowLands  = 0.6f;            // .. and this much less of the landing's noise, and nothing of its overshoot
    static constexpr float kLowUnder  = 3.0f;            // .. it begins this many dB under its level instead
    static constexpr float kLowTakes  = 0.04f;           // .. and a loud one takes this much longer to be there (seconds)
    static constexpr float kFirm[3]   = { 0.25f, 0.45f, 0.45f };     // a soft held note of one player, of two or three, of a desk: so much more of Bow (nothing of it at the loudest)
    static constexpr float kForward[3]   = { 0.38f, 0.25f, 0.1f };   // a held note of one player, of two or three, of a desk: so much nearer the bridge
    static constexpr float kLandsFull    = 0.4f;            // a note this long has all of a landing (seconds)
    static constexpr int    kChairs  = 4;                   // the players a colour can tell apart
    static constexpr double kManyFor = 5.0;                 // so long after several notes of a colour sounded at once, its notes are still shared out
    static constexpr float kComesIn       = 1.6f;           // a note that comes in under sounding notes of its colour grows in over this much longer
    static constexpr float kEntersAfter   = 1.0f;           // a colour that has rested this long and comes in with a held note or a tremolo while others play: an entry ..
    static constexpr float kShakeBright   = 3.0f;           // a read tremolo gets this much more of the wave's top (ShortStroke::Plan::crisp), twice that at its softest ..
    static constexpr float kShakeLess     = 0.06f;          // .. and is turned down by this much for each of it, to be as loud as before
    static constexpr float kShakeSoftDb   = 7.0f;           // a soft tremolo begins this much further under itself ..
    static constexpr float kShakeSoftFor  = 0.35f;          // .. and takes this much longer to be there
    static constexpr float kEntersAmong   = 1.5f;           // .. others play when one of them struck a note within this many seconds, held or not
    static constexpr float kEnters        = 1.0f;           // .. which grows in this much as far (1: as far as a note that joins its own colour)
    static constexpr float kComesInLate   = 0.8f;           // and both keep their level back this much longer (of NoteReading::late)
    // A held note is not held still (see the top of the file): at Human 50 % and for a soloist, as kNuance.
    static constexpr float kLean          = 0.05f;          // of Bow: a down-bow is this much heavier at its start and lighter at its end ..
    static constexpr float kLeanDb        = 0.8f;           // .. and this much louder and softer
    static constexpr float kContourDb     = 0.2f;           // a note is this much louder for every semitone it lies over where its line has been ..
    static constexpr float kContourMost   = 1.2f;           // .. up to this much, in dB either way
    static constexpr float kContourStays  = 0.7f;           // (how much of that place a new note leaves)
    struct Moves { float bow, position, levelDb, vibrato, least, most, takes; };
    static constexpr float kMarkedUpTo    = 1.5f, kMarkedFrom = 0.62f;       // Staccato, marked: a note shorter than this (seconds) that is not slurred is marked, from this velocity on (a soft one is bowed)
    static constexpr float kMovesAlone    = 1.9f;           // a player alone wanders this much further: recorded held notes of one cello and one violin move twice as much in level and brightness as ours did
    static constexpr Moves kMoves         = { 0.06f, 0.035f, 0.6f, 0.3f, 0.25f, 0.7f, 0.18f };    // how far the arm wanders (of Bow, of Position, in dB) and the vibrato with it (of its depth), how many seconds it stays, how long it takes to get somewhere
    // Slides, with Human (nothing of it at Human 0):
    static constexpr float kSlideVaries   = 0.3f;           // one takes up to this much longer or shorter than the next
    static constexpr float kCarried       = 0.12f;          // of the slurs from a minor third on, this many are carried over (at Legato glide 50 %; none at 0, twice as many at 100 %)
    static constexpr float kCarriedTimes  = 2.2f;           // .. and take so many times as long
    static constexpr float kSlidesFrom    = 0.75f, kSlidesAll = 0.85f;      // a section means its slides from this Legato glide on, and every one of them from this
    static constexpr float kSlidesStep    = 1.5f, kSlidesLonger = 0.5f, kSlidesSung = 0.7f;        // .. then slurs from so many semitones less are slid, a slide takes this much longer, and the bow lets up and the finger waits this much less
    static constexpr float kFingerFalls   = 0.15f;          // a player alone: this much of a slur's way is heard (semitones) ..
    static constexpr float kFingerTakes   = 0.025f;         // .. in so long (seconds, at Legato glide 50 %; twice that at 100 %), unless the slide is carried ..
    static constexpr float kCarriedOnto   = 0.25f;          // .. which a player alone does only onto a note that lasts (seconds), a sixth away at most
    // A fiddle (Frills from kLiftFrom on) ornaments with the fingers, on the bow that is going: a cut is a flick of the
    // finger above before a note that repeats the one before it, and a roll goes round a long note: the note, a cut,
    // the note, a tap of the finger below, the note. A flick is too short to be heard as a note of its own.
    static constexpr float kFlickStrays   = 0.04f;          // how far a tap of a roll strays from its third of the note (of the note's length)
    static constexpr float kFlickFor      = 0.028f;         // a cut or a tap lasts so long (seconds; a quarter more or less from one to the next)
    static constexpr float kRollFrom      = 0.3f;           // a note this long can be rolled (seconds) ..
    static constexpr float kRollTo        = 0.9f;           // .. but not a longer one ..
    static constexpr float kRollOf        = 0.3f;           // .. and this many of them are (all at Human 0)
    static constexpr float kCutOf         = 0.15f;          // of the other bowed notes of a fiddle, this many begin with a cut (repeated notes: all)
    static constexpr float kLiftFrom      = 0.9f;           // Frills from here on: a fiddle ..
    static constexpr float kLiftKey       = 108.0f;         // .. whose notes struck this hard are lifted into from below ..
    static constexpr float kLiftLong      = 0.5f;           // .. and those that last this long (seconds): a fiddler slides into the notes that have room for it ..
    static constexpr float kLiftRoom      = 0.28f, kLiftOfRoomy = 0.35f;   // .. this many of those that last at least so long ..
    static constexpr float kLiftOfOthers  = 0.12f;          // .. and this many of its other notes ..
    static constexpr float kSlideShare    = 0.32f, kSlideLeast = 0.05f, kSlideMost = 0.26f;      // .. in this much of the note, seconds at least and at most
    static constexpr float kSlideWaits[2] = { 0.22f, 0.38f };                                    // .. of which the finger waits low this long, in a slide that hurries at its start and in one that hurries at its end
    static constexpr float kFallOf        = 0.2f;           // of a fiddle's longer notes, this many end with a downslide
    static constexpr float kLiftOf        = 0.7f;           // .. this many of them (all at Human 0)
    static constexpr float kSlideInOf     = 0.25f;          // of the long notes after a rest, this many slide in from below (all of them at Human 0)
    /** The kinds of stroke between which a change is one: a bow that is drawn, a short bow, a plucked or struck string, a shaken bow. */
    static constexpr int kindOf (int stroke) noexcept
    {
        using Stroke = AcousticArticulation;
        return stroke == (int) Stroke::tremolo ? 3 : isPlucked (stroke) || stroke == (int) Stroke::colLegno ? 2
             : stroke == (int) Stroke::sustain || stroke == (int) Stroke::harmonics ? 0 : 1;
    }
    static constexpr float kHandMoves     = 0.15f;          // from a pluck to the bow a hand needs this long: a bowed note that comes sooner comes in softer
    static constexpr float kUpBowDb       = -1.5f;          // an up-bow against a down-bow
    // ---- A staccato as long as its note ----------------------------------------------------------
    static constexpr float kStaccatoShare = 0.55f;          // the bow is on the string for this much of the note ..
    static constexpr float kStaccatoBow   = 0.13f;          // .. where a plain staccato takes this long (seconds, Length 50 %)
    static constexpr float kHammeredLonger = 0.05f;         // a hammered one: a tenth longer (in units of Length), and firmer by
    static constexpr float kHammeredFirmer = 0.05f;
    // ---- A long note -----------------------------------------------------------------------------
    static constexpr float kArc           = 0.06f;          // the weight the bow gains into it (of Bow; about 3 dB of upper overtones)
    static constexpr float kBowLasts      = 1.5f;           // its bows are saved: the first turn comes after some 3 s (2.3 to 3.6 s)
    static constexpr float kTurnTime      = 0.727f;         // and takes 30 to 50 ms
    // ---- Vibrato ---------------------------------------------------------------------------------
    static constexpr float kVibratoMost   = 36.0f;          // cents either way: no vibrato gets wider
    static constexpr float kVibratoSlight = 0.6f;           // a note under 1.2 s has this much of it, after 300 ms
    static constexpr float kVibratoGrown  = 1.0f;           // a long one grows to this much, within 0.9 s
    static constexpr float kVibratoUnder  = 10.0f;          // cents: how far under the note its middle lies (Intonation 100 %)
    // ---- Frills (at Frills 50 %) -------------------------------------------------------------------
    static constexpr float kFrillsFrom    = 0.1f;           // below this much of Frills there are none
    static constexpr float kSlideInRest   = 0.5f;           // a long note after so long a rest slides in: 45 cents in 78 ms ..
    static constexpr float kSlideInMost   = 75.5f;          // .. unless its key is struck this hard (an accent does not creep)
    static constexpr int   kHarmonicFrom  = 79;             // from G5 up a long note with a very soft key is a harmonic
    static constexpr float kGraceWithin   = 0.25f;          // a very short note this soon before a longer one, a step away: a grace note
    static constexpr float kGraceFalls    = 0.05f;          // the finger falls from it onto the note in this time
    // ---- Intonation: cents at Natural (50 %), and what Expressive (100 %) adds ------------------------
    static constexpr float kLeading[2]    = { 8.0f, 8.0f };     // the leading note and the major third of the key are played high: 8, then 16
    static constexpr float kSolo[2]       = { 4.0f, 4.0f };     // a soloist plays a shade over the others: 4, then 8
    static constexpr float kLoose[2]      = { 7.5f, 7.5f };     // a fast run strays: up to 7.5 either way, then 15 ..
    static constexpr float kLooseFrom     = 4.0f, kLooseAll = 8.0f;   // .. from four notes a second on, all of it at eight
    static constexpr float kSettles[2]    = { 0.7f, 0.3f };     // a note begins off: 7 to 17.5 cents, then 10 to 25 (see AcousticParams::settles)
    static constexpr float kTuned[2]      = { 1.0f, 1.0f };     // the players of a desk sit 3 to 6 cents off its middle, then 6 to 12 (at Human 50 %: see AcousticParams::tuned)
    static constexpr float kUnder[2]      = { 0.5f, 0.5f };     // of kVibratoUnder: 5, then 10
    static constexpr float kCentres[2]    = { 1.0f, 0.5f };     // of kCentre
    // Where each colour has its middle, in cents: no two desks agree to the cent. The first colour is the pitch itself.
    static constexpr float kCentre[kColours] = { 0.0f, 3.0f, -3.0f, 2.0f, -4.0f, 4.0f, -2.0f, 1.0f, -1.0f, 3.5f, -3.5f, 2.5f, -2.5f, 1.5f, -1.5f, 0.5f };

    void reset() noexcept
    {
        clock = 0.0;
        for (auto& p : parts) p = {};
        key.reset();
        lastHeard = -100.0;
        dice.setSeed (0x57A1B0D5u);
        nuance.setSeed (0x2B0E57A9u);
        slideDice.setSeed (0x51D3A7C5u);
        strokeDice.setSeed (0x6C8E9CF5u);
        biteDice.setSeed (0x3B1E55A9u);
        landDice.setSeed (0x7A4D19C3u);
        rollDice.setSeed (0x51C0FFEEu);
        shakeDice.setSeed (0x1F83D9ABu);
        heldNow = 0;
        lastKind = -1; lastKindPart = -1; lastKindAt = -100.0;
    }

    /** Time goes by (once per control block). held: a bit for every part that has a key down. */
    void advance (float seconds, uint32_t held) noexcept
    {
        clock += (double) seconds;
        for (int i = 0; i < kParts; ++i) if (((held >> i) & 1u) != 0) parts[i].lastSound = clock;
        heldNow = held;
    }

    /** How long a finger takes to slide so many semitones, in seconds (see the top of the file). */
    static float glideSeconds (float semitones, float glide) noexcept
    {
        const float far = std::abs (semitones);
        const float ms  = far <= 1.0f ? 20.0f * far : far <= 3.0f ? 20.0f + 7.5f * (far - 1.0f)
                        : far <= 7.0f ? 35.0f + 6.25f * (far - 3.0f) : far <= 12.0f ? 60.0f + 6.0f * (far - 7.0f) : 90.0f;
        return 0.001f * ms * 2.0f * clampf (glide, 0.0f, 1.0f);
    }
    /** How much the bow lets up while it does: nothing for a step, a fifth of the level for an octave. */
    static float glideDip (float semitones) noexcept { return 0.2f * clampf ((std::abs (semitones) - 2.0f) * 0.1f, 0.0f, 1.0f); }
    /** How much of the way is heard. A hand that shifts does not rub the whole way along the string as a wheel bends
        a note: the finger is lifted or light on the way, lands just short of the note and rolls into it. A step is a
        finger put down; of a fifth about a tone and a half is heard, of an octave two tones. A slide that is carried
        is meant to be heard: up to twice as much, never more than a fourth. */
    static float glideHeard (float semitones, bool carried) noexcept
    {
        const float far = std::abs (semitones), heard = std::min (far, (carried ? 2.4f : 1.2f) + (carried ? 0.14f : 0.07f) * far);
        return semitones < 0.0f ? -heard : heard;
    }

    /** The note that was read last is slurred from another one, so many semitones away: how its finger gets there.
        (Three draws for every slur, whatever is set.) */
    void glides (NoteReading& r, float semitones, const ReadingParams& rp) noexcept
    {
        const float human = clampf (rp.human * 2.0f, 0.0f, 2.0f), vary = slideDice.nextBipolar(), which = slideDice.nextUnipolar(), how = slideDice.nextUnipolar();
        r.glideFrom    = glideHeard (semitones, false);
        // (a desk does not slide as one finger: the more players, the shorter, and the fewer slides are meant)
        const float size = rp.players <= 1 ? 1.0f : rp.players <= 4 ? 0.8f : 0.6f, meant = rp.players <= 1 ? 1.0f : rp.players <= 4 ? 0.7f : 0.4f;
        r.glideSeconds = glideSeconds (semitones, rp.glide) * size;
        r.glideDip     = glideDip (semitones);
        r.glideLate    = 0.0f;
        r.glideOwn     = false;
        // One player alone: a slur is a finger put down or another string taken, and a shift is made with a finger as
        // light as for a harmonic, so that nothing of the way is heard. What is left is the finger arriving: a seventh
        // of a semitone at most, in a fortieth of a second. Only a slide that is meant (carried, below) is heard.
        if (rp.players <= 1 && r.glideSeconds > 0.0f)
        {
            r.glideFrom    = clampf (semitones, -kFingerFalls, kFingerFalls);
            r.glideSeconds = std::min (r.glideSeconds, kFingerTakes * 2.0f * clampf (rp.glide, 0.0f, 1.0f));
            r.glideDip     = 0.0f;
        }
        // (a quick note is slurred with the fingers alone: the bow does not let up, nobody carries a slide into it, and the
        // way takes no longer than the note has room for)
        const float room = r.lasts > 0.0f ? clampf ((r.lasts - kQuickNone) * (1.0f / (kQuickAll - kQuickNone)), 0.0f, 1.0f) : 1.0f;
        r.glideDip    *= room;
        r.glideSeconds = std::min (r.glideSeconds, kQuickSlide + 0.3f * room);
        if (human <= 0.0f || r.glideSeconds <= 0.0f) return;
        r.glideSeconds *= 1.0f + kSlideVaries * std::min (human, 1.5f) * vary;
        // (A section whose Legato glide is over three quarters means its slides, as the sections of soul records do:
        // more and more of its slurs are carried, from a whole step on, and they take longer. Up to three quarters,
        // and for a player alone, the players slur as they always did.)
        const float wanted = rp.players > 1 ? clampf ((rp.glide - kSlidesFrom) / (kSlidesAll - kSlidesFrom), 0.0f, 1.0f) : 0.0f;
        if (std::abs (semitones) >= 3.0f - kSlidesStep * wanted && (r.lasts <= 0.0f || r.lasts >= kCarriedOnto) && (rp.players > 1 || std::abs (semitones) <= 9.0f)
            && which < kCarried * meant * 2.0f * clampf (rp.glide, 0.0f, 1.0f) * std::min (human, 1.5f) + wanted)
        {
            if (rp.players <= 1) r.glideSeconds = glideSeconds (semitones, rp.glide) * (1.0f + kSlideVaries * std::min (human, 1.5f) * vary);
            r.glideSeconds *= (rp.players <= 1 ? 0.7f * kCarriedTimes : kCarriedTimes) * (1.0f + kSlidesLonger * wanted);
            r.glideLate     = (0.5f + 0.5f * how) * (1.0f - kSlidesSung * wanted);
            r.glideFrom     = glideHeard (semitones, true);
            r.glideDip      = std::min (0.45f, 0.15f + 1.5f * r.glideDip) * (1.0f - kSlidesSung * wanted);
            if (wanted > 0.0f)
            {
                // (every player goes the way of a recorded one: AcousticNote::slides)
                r.glideOwn  = true;
                r.glideFrom = semitones;
            }
        }
    }

    /** The Length that makes a staccato as long as its note. */
    static float staccatoLength (float lasts, float knob) noexcept
    {
        return clampf (0.5f + std::log2 (std::max (0.02f, kStaccatoShare * lasts) / kStaccatoBow) * (1.0f / 3.0f) + (clampf (knob, 0.0f, 1.0f) - 0.5f), 0.0f, 1.0f);
    }

    /** A key goes down: how its note is played. colour: 0..15, or -1 where nobody has said. lasts: seconds, 0 where
        nobody knows. under: it begins while the note before it in its colour is still held for a moment, as a slur is
        drawn: then it is bowed on, however short it is. (What only the voices can tell is settled by the engine
        afterwards: which note it goes on from, and from where its finger slides. See JousimiesEngine::startVoice.) */
    NoteReading down (const ReadingParams& rp, int midiNote, float velocity01, int colour, float lasts, bool under = false) noexcept
    {
        using Stroke = AcousticArticulation;
        NoteReading r;
        r.reads = true;
        r.part  = colour < 0 ? 0 : 1 + std::min (colour, kColours - 1);
        r.lane  = colour < 0 ? (int) StrokeLane::automatic : std::clamp (rp.lanes[std::min (colour, kColours - 1)], 0, (int) StrokeLane::count - 1);
        auto& part = parts[r.part];

        const float hard   = clampf (velocity01, 0.0f, 1.0f), vel = hard * 127.0f;
        const bool  known  = lasts > 0.0f, reading = r.lane == (int) StrokeLane::automatic;
        const float since  = (float) std::min (100.0, clock - part.lastOnset);      // seconds since the note before it began, in its colour
        const float rest   = (float) std::min (100.0, clock - part.lastSound);      // and for how long no key of its colour has been down
        const float again  = (float) std::min (100.0, clock - part.lastAt (midiNote));   // and since this pitch was last played there
        const bool  chord  = since < kChord;                                        // it begins with the note before it
        r.watched    = ! known;

        // ---- Who plays it ---------------------------------------------------------------------------
        // A colour has four chairs. A line by itself stays with the player who has it. Where several notes of a
        // colour sound at once (a quartet written in one colour, a section in parts), a note goes to the free chair
        // whose last note was nearest: so the second violin of the first bar is the second violin of the last.
        {
            constexpr double kBusy = 0.25;          // a player with this long still to play cannot take another note
            bool busy = false;
            for (const double ends : part.chairEnds) busy = busy || ends - clock > kBusy;
            if (busy || chord) part.lastMany = clock;
            int chair = part.lastChair;
            if (chair < 0 || clock - part.lastMany < kManyFor)
            {
                float best = 1.0e9f;
                for (int v = 0; v < kChairs; ++v)
                {
                    const float cost = std::abs ((float) midiNote - part.chairAt[v]) + (part.chairEnds[v] - clock > kBusy ? 100.0f : 0.0f);
                    if (cost < best) { best = cost; chair = v; }
                }
            }
            part.lastChair = chair;
            part.chairAt[chair]   = (float) midiNote;
            part.chairEnds[chair] = clock + (double) (known ? lasts : 0.15f);
            r.person  = r.part * kChairs + chair;
            r.persons = clampf (rp.human * 2.0f, 0.0f, 1.0f);
        }
        const int   shortSet = reading ? std::clamp (rp.shortPlays, 0, (int) ShortPlays::count - 1) : (int) ShortPlays::bothByKey;
        // (Staccato, marked: short notes as Staccato has them, and a longer note among them is marked, see below)
        const bool  marks   = shortSet == (int) ShortPlays::marked;
        const int   shortIs = marks ? (int) ShortPlays::staccato : shortSet;
        const float times   = reading ? ReadingParams::lengthsTimes (rp.lengths) : 1.0f;
        r.rings      = reading && shortIs <= (int) ShortPlays::bounced;
        r.stops      = shortIs != (int) ShortPlays::bowed;
        r.lasts      = known ? lasts : 0.0f;
        r.veryShort  = times * std::max (NoteReading::kVeryShort, std::min (NoteReading::kSixteenthMost, 0.97f * rp.sixteenth));
        r.shortBelow = times * NoteReading::kShort;
        r.longFrom   = times * NoteReading::kLong;
        r.pluckBelow = shortIs == (int) ShortPlays::plucked ? 2.0f : shortIs == (int) ShortPlays::bounced ? -1.0f : clampf (rp.sense, 0.0f, 1.0f);

        // How fast this colour is being played, in notes a second, over its last three notes (a chord is one note, and
        // one quick note is no run).
        if (! chord)
        {
            part.pace = since < 1.0f && part.gap < 1.0f ? 2.0f / std::max (since + part.gap, 0.1f) : 0.0f;
            part.gap  = since;
        }

        // ---- The stroke ------------------------------------------------------------------------
        int stroke = strokeOfLane (r.lane);
        if (reading)
        {
            if (shortIs == (int) ShortPlays::bowed) {}
            else if (under) {}                                // (a slurred note is no stroke of its own)
            else if (known && lasts < r.veryShort)
                stroke = (int) (shortIs == (int) ShortPlays::staccato ? Stroke::staccato : hard < r.pluckBelow ? Stroke::pizzicato : Stroke::spiccato);
            else if (known && lasts < r.shortBelow)           stroke = (int) Stroke::staccato;
            // (Staccato, marked, for fast movements: a longer note that is not slurred is not laid on the string like the
            // note of an adagio. It is marked, a stroke that goes on into the held note. Bowed plainly, its start is not
            // heard among the strokes: on ten bars of Mozart for four parts 38 of 56 written starts were not heard as
            // starts, and 23 with the longer notes marked.)
            else if (marks && known && lasts < kMarkedUpTo && hard >= kMarkedFrom)
                stroke = (int) Stroke::marcato;
            // (the same pitch again, sooner than a sixth of a second after it was last played, and not a note that is known to be held)
            if (rp.tremolo && again < kTremoloWithin && again >= kChord && (! known || lasts < r.shortBelow))
            {
                stroke  = (int) Stroke::tremolo;
                r.again = true;
            }
            // (a very soft key, high up, for long: the finger only touches the string)
            // (only the softest keys: the piano of a melody is bowed, or a soft high note of a tune hisses as a harmonic does)
            const float softest = 0.04f + 0.16f * clampf (rp.frills, 0.0f, 1.0f);       // velocity 15 at Frills 50 %
            if (stroke == (int) Stroke::sustain && known && lasts >= r.longFrom && midiNote >= kHarmonicFrom
                && rp.frills >= kFrillsFrom && hard <= softest)
                stroke = (int) Stroke::harmonics;
        }
        if (stroke == (int) Stroke::pizzicato && vel >= Dynamics::kSnaps) stroke = (int) Stroke::snapPizzicato;
        r.stroke = stroke;
        const bool held   = stroke == (int) Stroke::sustain || stroke == (int) Stroke::harmonics;      // a bow that is drawn for as long as the key is down
        const bool bowed  = ! isPlucked (stroke);
        const bool isLong = held && (! known || lasts >= r.longFrom);

        // ---- The bow: the four dynamics ----------------------------------------------------------
        r.position = Dynamics::at (Dynamics::kPosition, vel);
        // (Measured on a recorded solo violin, soft: the overtones from the sixth on lie 17 to 22 dB under the strongest,
        // and here they lay 24 to 33 dB under it, which is a flute. A player alone bows nearer the bridge than the
        // middle of a section does: so much of Position further, and half of that at the loudest, where it was right.)
        if (! startsItself (stroke))
            r.position += kForward[rp.players <= 1 ? 0 : rp.players <= 3 ? 1 : 2] * (1.0f - 0.5f * clampf ((vel - 79.0f) * (1.0f / 48.0f), 0.0f, 1.0f));
        r.bow      = Dynamics::at (Dynamics::kBow, vel);
        // (Measured on a recorded violin section: the overtones from 2.5 kHz up of a soft held A lie 14 dB under the whole
        // note and the noise between them 18 dB under those. Here they lay 27 dB under it and the noise 12 dB under them:
        // air with little string in it, which is a flute. A soft note is not bowed with a weak arm: the bow keeps its
        // weight and moves slowly. So a soft held note gets so much of Bow back, a loud one none.)
        if (! startsItself (stroke) && stroke != (int) Stroke::tremolo)
        {
            const float firm = kFirm[rp.players <= 1 ? 0 : rp.players <= 3 ? 1 : 2] * clampf ((108.0f - vel) * (1.0f / 64.0f), 0.0f, 1.0f);
            r.bow += firm;
            r.evens = 1.025f / (1.025f + 0.5f * firm);          // (a heavier bow is a louder one: the note stays as loud as its key)
        }
        r.rosin    = Dynamics::at (startsItself (stroke) || stroke == (int) Stroke::tremolo ? Dynamics::kRosinStroke : Dynamics::kRosin, vel);
        // (The noise between the overtones of a recorded cello lies 32 to 40 dB under the note, at every dynamic. Here it
        // lay 23 to 27 dB under it: the hair of a player alone on a low string is heard so much less.)
        if (! startsItself (stroke) && stroke != (int) Stroke::tremolo && rp.players <= 3)
            r.rosin *= 1.0f - kLowHush * clampf ((67.0f - (float) midiNote) * (1.0f / 19.0f), 0.0f, 1.0f);
        if (! startsItself (stroke))
        {
            r.attack = 0.001f * Dynamics::at (Dynamics::kAttackMs, vel);
            // (a long note with a soft key swells in twice as slowly; from mf on as any other)
            if (held && known && lasts >= r.longFrom) r.attack *= 1.0f + clampf ((0.6f - hard) * (1.0f / 0.3f), 0.0f, 1.0f);
            // (the hand has just plucked: the bow is not back on the string yet)
            const float plucked = (float) std::min (100.0, clock - part.lastPluck);
            if (plucked < kHandMoves) r.attack += 0.5f * (kHandMoves - plucked);
        }
        if (stroke == (int) Stroke::staccato)
        {
            const bool hammered = vel >= Dynamics::kHammered;                       // (what stands in for a martele)
            r.length = known ? staccatoLength (lasts, rp.length) : clampf (rp.length, 0.0f, 1.0f);
            if (hammered) { r.length = std::min (1.0f, r.length + kHammeredLonger); r.bow += kHammeredFirmer; }
        }
        if (held)
        {
            // Down and up in turn, in every colour; the notes of a chord are one stroke. (A note that goes on from
            // another one keeps that one's bow, or turns it: the engine sees to that.)
            if ((float) std::min (100.0, clock - part.lastBow) > kChord) { part.wasUp = part.up; part.up = rest < kBowRests ? ! part.up : false; }
            part.lastBow = clock;
            r.bowGoes  = part.up ? -1 : 1;
            r.level    = part.up ? dbToGain (kUpBowDb) : 1.0f;
            r.bowLasts = kBowLasts;
            r.turnTime = kTurnTime;
            r.turnDeep = 0.2f + 0.8f * clampf (rp.frills, 0.0f, 1.0f);              // (a turn of 1.8 to 3 dB at Frills 50 %, all of its 3 to 5 at the top)
            if (isLong) r.arc = kArc;
        }

        // ---- The left hand: vibrato ----------------------------------------------------------------
        const float knob  = clampf (rp.vibrato, 0.0f, 1.0f);
        const float cents = knob <= 0.5f ? 30.0f * knob : 15.0f + 22.0f * (knob - 0.5f);      // (what the Vibrato knob stands for, see AcousticNote::render)
        r.vibDeep  = Dynamics::at (Dynamics::kVibDeep, vel);
        r.vibDelay = clampf (clampf (rp.vibDelay, 0.25f, 0.6f) * Dynamics::at (Dynamics::kVibDelay, vel), 0.25f, 0.6f);
        if (held && known && lasts < r.longFrom) { r.vibDelay = 0.3f; r.vibDeep *= kVibratoSlight; r.vibGrows = 0.3f; }
        else                                             { r.vibDeep *= kVibratoGrown; r.vibGrows = 0.9f; }
        r.vibDeep = std::min (r.vibDeep, kVibratoMost / std::max (1.0f, cents));
        // (no vibrato on a pluck, on the wood, or on a bow that is gone at once; a tremolo keeps what the players give it)
        if (hasItsString (stroke) && stroke != (int) Stroke::tremolo) r.vibDeep = 0.0f;

        // ---- Intonation ----------------------------------------------------------------------------
        const float natural = clampf (rp.intonation * 2.0f, 0.0f, 1.0f), expressive = clampf (rp.intonation * 2.0f - 1.0f, 0.0f, 1.0f);
        const auto  by = [natural, expressive] (const float (&both)[2]) noexcept { return both[0] * natural + both[1] * expressive; };
        key.hear (midiNote, known ? std::min (2.0f, 0.5f + lasts) : 1.0f, (float) std::min (100.0, clock - lastHeard));
        lastHeard = clock;
        const int step = key.stepOf (midiNote);
        if (step == 11 || (step == 4 && key.isMajor())) r.cents += by (kLeading);
        if (rp.alone)                                   r.cents += by (kSolo);
        if (r.part > 0)                                 r.cents += kCentre[r.part - 1] * by (kCentres);
        // (the one thing here that is drawn: a generator of its own. The same pitch again is the same finger, which
        // has not moved: a tremolo does not wander from stroke to stroke.)
        const float strays = midiNote == part.lastNote ? part.lastStray : dice.nextBipolar();
        part.lastStray = strays;
        r.cents  += strays * by (kLoose) * clampf ((part.pace - kLooseFrom) / (kLooseAll - kLooseFrom), 0.0f, 1.0f);
        r.settles = by (kSettles);
        r.tuned   = by (kTuned);
        r.vibUnder = kVibratoUnder * by (kUnder);

        // ---- Frills --------------------------------------------------------------------------------
        const float frills = clampf (rp.frills, 0.0f, 1.0f), slideIn = slideDice.nextUnipolar();      // (one draw for every note, whatever is set)
        r.frill       = rp.frill;
        r.frillAmount = frills;
        if (stroke == (int) Stroke::sustain && frills >= kFrillsFrom && known && rp.frill == (int) AcousticFrill::none)
        {
            // A grace note: a very short note just before a longer one, a step away. It has been played already, as its
            // own length said. The longer one takes it up: its finger falls from there (see JousimiesEngine::startVoice).
            const int away = std::abs (midiNote - part.lastNote);
            if (lasts >= r.shortBelow && part.lastNote >= 0 && part.lastLasts > 0.0f && part.lastLasts < r.veryShort
                && since >= kChord && since < kGraceWithin && (away == 1 || away == 2))
                r.graceOf = part.lastNote;
            // A slide into a long note after a rest: the finger lands 30 to 55 cents flat and rolls up, in 68 to 90 ms.
            else if (lasts >= r.longFrom && rest >= kSlideInRest && vel < kSlideInMost
                     && (rp.human <= 0.0f || slideIn < kSlideInOf))
            {
                r.frill       = (int) AcousticFrill::scoop;
                r.frillAmount = 0.1f + 0.4f * frills;
                r.settles    *= 0.3f;                       // (it does not miss the note on top of that)
            }
            // A fiddler's lift: with Frills all the way up, a bowed note that is leant on is slid into with the finger
            // that plays it, from a quarter tone to a semitone below, in a tenth of a second or less. (Not a glide from
            // the note before: that is what folk players do not do.)
            else if (frills >= kLiftFrom && known && (rp.human <= 0.0f || slideIn < (vel >= kLiftKey || lasts >= kLiftLong ? kLiftOf : lasts >= kLiftRoom ? kLiftOfRoomy : kLiftOfOthers)))
            {
                // (the same finger a half step below, and up while the bow is going; quick on a quick note, slower on a
                // long one, and never in a straight line: it hurries at its start or at its end)
                const float shape = slideIn / kLiftOf;
                r.slideFrom  = -(0.8f + 0.2f * std::min (1.0f, shape));
                r.slideFor   = clampf (kSlideShare * lasts, kSlideLeast, kSlideMost) * (0.85f + 0.3f * std::min (1.0f, shape));
                r.slideCurve = shape < 0.5f ? 0.55f : 1.8f;
                r.slideWaits = shape < 0.5f ? kSlideWaits[0] : kSlideWaits[1];
                r.settles   *= 0.3f;
            }
            // A fiddler's cuts and rolls (their own generator).
            {
                const float rolls = rollDice.nextUnipolar(), a = rollDice.nextBipolar(), b = rollDice.nextBipolar(), up = rollDice.nextUnipolar();
                // (a downslide: the finger glides a half step down as the bow runs out, on some longer notes)
                if (frills >= kLiftFrom && r.frill == 0 && r.slideFor == 0.0f && known && lasts >= kRollFrom && lasts <= kRollTo && rp.human > 0.0f && rolls > kRollOf && rolls < kRollOf + kFallOf)
                {
                    r.fallFor = clampf (0.3f * lasts, 0.08f, 0.2f);
                    r.fallAt  = lasts - r.fallFor;
                }
                if (frills >= kLiftFrom && r.frill == 0 && r.slideFor == 0.0f && part.lastNote >= 0)
                {
                    const float over = up < 0.7f ? 2.0f : 1.0f;
                    if (known && lasts >= kRollFrom && lasts <= kRollTo && (rp.human <= 0.0f || rolls < kRollOf))
                    {
                        // (a hand does not divide a note in three by the clock: each tap comes a little early or late)
                        r.flicks[0] = { lasts * (1.0f / 3.0f + kFlickStrays * b),  kFlickFor * (1.0f + 0.25f * a), over };
                        r.flicks[1] = { lasts * (2.0f / 3.0f - kFlickStrays * a),  kFlickFor * (1.0f + 0.25f * b), -2.0f };
                    }
                    else if (r.fallFor == 0.0f && (midiNote == part.lastNote || (rp.human > 0.0f && rolls > 1.0f - kCutOf)))
                        r.flicks[0] = { 0.0f, kFlickFor * (1.0f + 0.25f * a), over };
                }
            }
        }

        // ---- A change of stroke is prepared ---------------------------------------------------------
        const float human = clampf (rp.human * 2.0f, 0.0f, 2.0f);
        const int   kind  = kindOf (stroke);
        if (chord) r.poise = part.poise;                    // (the notes of a chord are one stroke)
        else
        {
            const float sinceAny = (float) std::min (100.0, clock - lastKindAt);
            if (part.lastKind >= 0 && part.lastKind != kind && since < kPoiseWithin)                        r.poise = 1.0f;
            else if (lastKind >= 0 && lastKind != kind && lastKindPart != r.part && sinceAny >= kChord
                     && sinceAny < kPoiseAcross && rest >= kPoiseRested)                                    r.poise = 0.5f;
            r.poise *= std::min (human, 1.5f);
            part.poise = r.poise;
            // (keys of its colour are down, and it is not one of their chord: it comes in under them)
            const bool under = ((heldNow >> r.part) & 1u) != 0 && since >= kChord && ! r.again
                            && (kind == 3 || (kind == 0 && known && lasts >= r.longFrom));
            // (others play: a key of another colour is down, or one was struck a moment ago, as plucked and short notes are)
            bool others = (heldNow & ~(1u << r.part)) != 0;
            for (int i = 0; i < kParts; ++i) if (i != r.part && clock - parts[i].lastOnset < kEntersAmong) others = true;
            const bool enters = ! under && others && rest >= kEntersAfter && ! r.again
                             && (kind == 3 || (kind == 0 && known && lasts >= r.longFrom));
            part.comesIn = under ? std::min (human, 1.5f) : enters ? kEnters * std::min (human, 1.5f) : 0.0f;
        }
        if (part.comesIn > 0.0f && ! startsItself (stroke))
        {
            // (it takes its time, but not more than three quarters of a note whose length is known; and it stays low for most
            // of that time, see NoteReading::enters)
            const float takes = kComesIn * part.comesIn;
            r.attack += known ? std::min (takes, std::max (0.4f, 0.75f * lasts)) : takes;
            r.enters  = std::min (1.0f, part.comesIn);
        }
        if (r.poise > 0.0f)
        {
            if (kind == 3)      { r.attack += kPoiseShakes * r.poise; r.bow -= kPoiseLighter * r.poise; }
            else if (kind == 0) { r.attack += kPoiseDraws * r.poise;  r.bow -= kPoiseLighter * r.poise; }
            else
            {
                r.level *= dbToGain (kPoiseSofterDb * r.poise);
                if (r.length >= 0.0f) r.length = std::min (1.0f, r.length + kPoiseLonger * r.poise);
            }
        }

        // ---- No two notes alike --------------------------------------------------------------------
        // What the player does differently from one note to the next without meaning to. Part of it stays from note
        // to note (how the bow is held just now), part of it is new every time. The same string shaken on is one hand.
        {
            const float size = rp.players <= 1 ? 1.0f : rp.players <= 4 ? 0.8f : 0.5f, by = human * size * (r.again ? 0.3f : 1.0f);
            float draws[12];
            for (auto& d : draws) d = nuance.nextBipolar();     // (always as many, so that a setting does not move the notes after it)
            part.mood[0] = kMoodStays * part.mood[0] + (1.0f - kMoodStays) * draws[0];
            part.mood[1] = kMoodStays * part.mood[1] + (1.0f - kMoodStays) * draws[1];
            if (by > 0.0f)
            {
                // (a short stroke or a pluck has its own beginning, see kLands: of these it gets a third)
                const float drawn = startsItself (stroke) ? by * (1.0f / 3.0f) : by;
                r.bow      += kNuance.bow * drawn * (0.5f * draws[2] + part.mood[0]);
                r.position += kNuance.position * drawn * (0.5f * draws[3] + part.mood[1]);
                r.rosin    *= 1.0f + kNuance.rosin * by * draws[4];
                r.level    *= dbToGain (kNuance.levelDb * drawn * draws[5]);
                r.vibDeep  *= 1.0f + kNuance.vibDeep * by * draws[6];
                r.vibDelay  = clampf (r.vibDelay * (1.0f + kNuance.vibDelay * by * draws[7]), 0.25f, 0.6f);
                r.attack   *= 1.0f + kNuance.attack * by * draws[8];
                if (r.length >= 0.0f) r.length = clampf (r.length + kNuance.length * by * draws[9], 0.0f, 1.0f);
                r.cents    += kNuance.cents * by * natural * draws[6];
                r.settles  *= 1.0f + kNuance.settles * by * draws[7];
            }
            // How a bowed note begins: low, and then it grows; no two alike.
            r.vibRate = kVibratoSlower * (1.0f + 0.06f * std::min (by, 1.5f) * draws[11]);
            if (by > 0.0f && ! startsItself (stroke)) r.late = clampf (kLate * std::min (by, 1.5f) * (1.0f + 0.5f * draws[8]), 0.0f, 1.0f);
            if (part.comesIn > 0.0f && ! startsItself (stroke)) r.late = std::min (1.0f, r.late + kComesInLate * part.comesIn);
            // How the bow lands (Dynamics::kStartHiss, kLandsDb): no two landings are alike, a note inside a slur has
            // none, and a quick note has no more of it than its length carries: all of it only from kLandsFull on.
            // (Two draws for every note, whatever is set.)
            {
                const float much = landDice.nextUnipolar(), over = landDice.nextUnipolar();
                if (! startsItself (stroke) && stroke != (int) Stroke::tremolo && ! r.again && ! under)
                {
                    const float room = known ? clampf (lasts * (1.0f / kLandsFull), 0.25f, 1.0f) : 1.0f, own = std::min (by, 1.5f);
                    r.begins.hiss = 1.0f + (Dynamics::at (Dynamics::kStartHiss, vel) - 1.0f) * room * (1.0f + 0.8f * own * (much - 0.5f));
                    r.lands       = Dynamics::at (Dynamics::kLandsDb, vel) * room * (1.0f + 1.2f * own * (over - 0.5f));
                    r.landsFor    = 0.12f + 0.08f * much;
                    // (A recorded cello played loud is at half its level after 54 to 92 ms, never over its level, and its
                    // start has the tone no further under the noise than a violin's. A long thick string takes the bow
                    // slowly: the lower the note, the less of the landing, and a loud one is given its time.)
                    const float low = clampf ((67.0f - (float) midiNote) * (1.0f / 19.0f), 0.0f, 1.0f);
                    r.lands        = r.lands * (1.0f - low) - kLowUnder * low;
                    r.begins.hiss  = 1.0f + (r.begins.hiss - 1.0f) * (1.0f - kLowLands * low);
                    r.attack      += kLowTakes * low * clampf ((vel - 72.0f) * (1.0f / 40.0f), 0.0f, 1.0f);
                }
            }
            // How the bow catches the string. Of the bowed starts of a good player about every second one is clean; in
            // the others the string slips under a bow that is too light before it catches (airy, a moment late), or
            // creaks under one that is too heavy. (Three draws for every note, whatever is set.)
            {
                const float which = biteDice.nextUnipolar(), much = biteDice.nextUnipolar(), lasts = biteDice.nextUnipolar();
                if (by > 0.0f && ! startsItself (stroke) && ! r.again)
                {
                    const float own = std::min (by, 1.5f);
                    r.biteFor = kBite.least + (kBite.most - kBite.least) * lasts;
                    if (which < kBite.clean)                    r.bite = kBite.cleanNoise * much * own;
                    else if (which < kBite.clean + kBite.slips) { r.bite = kBite.slipNoise * much * own; r.biteBow = -kBite.bow * own * (0.5f + 0.5f * much); r.attack *= 1.0f + kBite.slipLater * own; }
                    else                                        { r.bite = (kBite.creakNoise + kBite.creakNoise * much) * own; r.biteBow = kBite.bow * own * (0.5f + 0.5f * much); }
                }
            }
            // How a tremolo begins: the arm does not shake at full depth from the first stroke. It comes in 5 to 8 dB
            // under itself and is there after a quarter of a second, its strokes die away half as far as written
            // (more or less from note to note), and the first is not knocked. (Two draws for every note.)
            {
                const float deep = shakeDice.nextUnipolar(), grows = shakeDice.nextUnipolar();
                if (rp.human > 0.0f && stroke == (int) Stroke::tremolo)
                {
                    const float own = std::min (rp.human * 2.0f, 1.0f);
                    r.begins.shake  = 1.0f - own * (0.4f + 0.2f * deep);
                    r.begins.accent = 1.0f - 0.5f * own;
                    r.begins.knock  = 1.0f - 0.6f * own;
                    // (the softer the longer it takes to be there: a section's soft tremolo grows for half a second)
                    const float softly = clampf ((102.0f - vel) * (1.0f / 58.0f), 0.0f, 1.0f);
                    r.lands         = -own * (5.0f + 3.0f * grows + kShakeSoftDb * softly);
                    r.landsFor      = 0.12f + 0.08f * deep + kShakeSoftFor * softly;
                    // (the hair moves fast and turns often: a tremolo is brighter and rougher than the held note beside it)
                    r.begins.bright = kShakeBright * own * (1.0f + softly) * clampf (rp.shakes, 0.0f, 2.0f);
                    r.level        *= 1.0f / (1.0f + kShakeLess * r.begins.bright);
                }
            }
            // How a short stroke or a pluck begins: never twice alike (five draws for every note, whatever is set).
            {
                float lands[5];
                for (auto& d : lands) d = strokeDice.nextBipolar();
                const float own = std::min (by, 1.5f);
                // (a bowed short stroke of one to three players is played with the firm, bright bow of a soloist)
                if (isShortStroke (stroke) && ! isPlucked (stroke) && rp.players <= 3) r.begins.bright = kStrokeBright * (rp.players <= 1 ? 1.0f : 0.5f);
                if (own > 0.0f && (isShortStroke (stroke) || isPlucked (stroke) || stroke == (int) Stroke::marcato))
                {
                    const float gentle = std::min (own, 1.0f);
                    r.begins.rise    = (1.0f + (kLands.riseSlower - 1.0f) * gentle) * std::exp2 (kLands.rise * own * lands[0]);
                    r.begins.accent  = (1.0f + (kLands.accentLess - 1.0f) * gentle) * (1.0f + kLands.accent * own * lands[1]);
                    r.begins.scratch = 1.0f + kLands.scratch * own * lands[2];
                    r.begins.rubs    = 1.0f + kLands.rubs * own * lands[3];
                    r.begins.knock   = (1.0f + (kLands.knockLess - 1.0f) * gentle) * (1.0f + kLands.knock * own * lands[4]);
                }
            }
            // A held note is not held still: the bow leans, the arm wanders, the line has a shape.
            r.seed = (uint32_t) (draws[10] * 2147483647.0f) | 1u;
            if (by > 0.0f && (held || kind == 3))
            {
                r.moves = std::min (by, 1.5f) * (rp.alone ? kMovesAlone : 1.0f);
                r.lean  = kLean * std::min (by, 1.5f) * (float) r.bowGoes;
            }
            if (! chord) part.centre = part.lastNote < 0 || since > 4.0f ? (float) midiNote : part.centre;
            if (by > 0.0f) r.level *= dbToGain (clampf (kContourDb * ((float) midiNote - part.centre), -kContourMost, kContourMost) * std::min (by, 1.5f));
            if (! chord) part.centre = kContourStays * part.centre + (1.0f - kContourStays) * (float) midiNote;
        }

        // ---- What the next note will want to know ------------------------------------------------------
        if (! chord) { part.lastKind = kind; lastKind = kind; lastKindPart = r.part; lastKindAt = clock; }
        part.remember (midiNote, clock);
        part.lastOnset = clock;
        part.lastNote  = midiNote;
        part.lastLasts = known ? lasts : 0.0f;
        if (! bowed) part.lastPluck = clock;
        // A quick bowed note does not wait: what a long note takes to come in, it has no time for.
        if (known && lasts < kQuickAll && ! startsItself (stroke) && part.comesIn <= 0.0f)
        {
            // (Eighths at 132 to the minute were heard 15 to 130 ms after their place, no two alike: a part that drags.
            // The shorter the note, the less of all that: under an eighth of a second nothing of it is left, and a finger
            // has no time to slide.)
            const float room = clampf ((lasts - kQuickNone) * (1.0f / (kQuickAll - kQuickNone)), 0.0f, 1.0f);
            r.attack *= room * room;
            r.late   *= room;
            r.glideSeconds = std::min (r.glideSeconds, kQuickSlide + 0.15f * room);
            if (r.biteBow < 0.0f) r.biteBow *= room;
            r.apart = kQuickApart + (1.0f - kQuickApart) * room;
        }
        return r;
    }

    /** The note that was read last goes on under the bow of the one before it (a slur): the bow of its colour has not
        turned after all, and the note has the weight of the stroke it is a part of. */
    void slurs (NoteReading& r, float levelBefore) noexcept
    {
        auto& part = parts[(size_t) std::clamp (r.part, 0, kParts - 1)];
        part.up   = part.wasUp;
        r.bowGoes = 0;
        r.lean    = 0.0f;
        r.level   = levelBefore;
    }

    /** For the tests and the window: the key the music is in (KeyGuess::get), and how fast a colour is played. */
    int   keyNow() const noexcept             { return key.get(); }
    float paceOf (int part) const noexcept    { return parts[(size_t) std::clamp (part, 0, kParts - 1)].pace; }

private:
    struct Part
    {
        static constexpr int kRemembered = 16;
        double lastOnset = -100.0, lastSound = -100.0, lastBow = -100.0, lastPluck = -100.0;
        int    lastNote = -1, next = 0;
        // the four chairs of the colour: who played last, when several last played at once, where each one's hand is
        // and until when each is busy
        int    lastChair = -1;
        double lastMany = -100.0, chairEnds[kChairs] = { -100.0, -100.0, -100.0, -100.0 };
        float  chairAt[kChairs] = { 76.0f, 67.0f, 60.0f, 48.0f };
        float  lastLasts = 0.0f, pace = 0.0f, gap = 100.0f, lastStray = 0.0f, poise = 0.0f, comesIn = 0.0f, mood[2] = {}, centre = 60.0f;
        int    lastKind = -1;
        bool   up = false, wasUp = false;
        int    notes[kRemembered] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
        double times[kRemembered] = {};

        void remember (int midiNote, double at) noexcept
        {
            // (a pitch that is there already keeps its place: a repeated chord does not push itself out)
            int where = -1;
            for (int i = 0; i < kRemembered; ++i) if (notes[i] == midiNote) where = i;
            if (where < 0) { where = next; next = (next + 1) % kRemembered; }
            notes[where] = midiNote;
            times[where] = at;
        }
        double lastAt (int midiNote) const noexcept
        {
            for (int i = 0; i < kRemembered; ++i) if (notes[i] == midiNote) return times[i];
            return -100.0;
        }
    };

    double   clock = 0.0, lastHeard = -100.0;
    Part     parts[kParts];
    KeyGuess key;
    Random   dice { 0x57A1B0D5u };
    Random   nuance { 0x2B0E57A9u };        // what makes no two notes alike: a generator of its own
    Random   shakeDice { 0x1F83D9ABu };     // how deep the arm shakes in each tremolo
    Random   rollDice { 0x51C0FFEEu };      // a fiddler's cuts and rolls
    Random   landDice { 0x7A4D19C3u };      // how the bow lands on the string of each held note
    Random   biteDice { 0x3B1E55A9u };      // how the bow catches the string of each bowed note: another one again
    Random   slideDice { 0x51D3A7C5u };     // which slides are carried, how long each takes, which long note slides in: another
    Random   strokeDice { 0x6C8E9CF5u };    // how each short stroke begins: another
    uint32_t heldNow = 0;                   // the parts that have a key down
    int      lastKind = -1, lastKindPart = -1;      // the kind of stroke that was begun last, in any colour, by whom ..
    double   lastKindAt = -100.0;                   // .. and when
};

} // namespace jousimies::dsp
