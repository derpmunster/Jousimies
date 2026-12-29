/*
  ==============================================================================
    Jousimies - Acoustic.h

    THE ACOUSTIC ENGINE: bowed strings as players on wooden instruments.

    The string machine (EngineA.h) is saws through a filter and an ensemble
    effect. This engine is built like a string section:

      every note = a small group of PLAYERS, each with
          a bowed string: the sawtooth-like pull of the string on the bridge,
          rounded off by the pressure of the bow, thinned by where the bow
          sits on the string, with the rosin's noise on top,
          their own tuning, slow drift, vibrato (speed, depth and the moment
          it starts), a slightly early or late entry, and a bow of their own
          that travels from frog to tip and back: it turns where its hair
          ends, thins toward the tip, and takes more of itself when the note
          swells (see AcousticNote),
          and one of the instrument's four STRINGS under the finger: each has
          its own colour, and goes darker the higher up it is stopped (see
          AcousticStrings),
          The same string can also be PLUCKED, struck, or bowed for a moment
          only. Then nobody keeps the wave going: something is done to a
          string, and it rings by itself in a wooden box of its own
          (AcousticStrokes.h). However long the key is held, the note is over
          when the string is still. Velocity is force, no stroke is quite like
          the last, and the players' waves are dealt out so that no note of a
          fast run falls into a hole.
          The bow can also shake (TREMOLO: a few centimetres to and fro, every
          player at their own speed), the finger can only touch the string
          (HARMONICS: a flute of a tone), or the wood of the bow strikes it
          (COL LEGNO). And a note can have an ORNAMENT: a scoop, a slide, a
          fall, a grace note, a trill, a swell or a fortepiano, each player's
          a little different from the next one's.
      -> the BODIES: one left and one right box per instrument family
          (basses, cellos, violas, violins). A body does not follow the note.
          Its resonances stay where they are, so every note lights up another
          part of it, and a vibrato moves every overtone up and down its
          peaks: each overtone gets a tremolo of its own. That is most of what
          tells the ear "a real string" from "a sawtooth". On the way in, the
          instrument's open strings ring along with the notes that suit them.
      -> a STAGE: a few early reflections, not a reverb.

    Up to sixteen more players can sit behind these (Section), and all of them
    can be moved from close by to their desks on a stage (Stage): that is what
    makes a string section of a few good players. See AcousticSection.h.

    It is a model of the signal, not of the friction between bow and string:
    cheaper, easier to control, and in a section the difference is small.

    No samples, no recorded impulse responses: waves, noise and resonators.
  ==============================================================================
*/
#pragma once

#include "AcousticSection.h"
#include "AcousticStrokes.h"
#include "AnalogDrift.h"
#include "Formant.h"
#include <algorithm>
#include <array>
#include <complex>
#include <numeric>
#include <vector>

#include "BowedString.h"

namespace jousimies::dsp
{

/** Which instruments play. orchestra: basses at the bottom of the keyboard, then cellos, violas
    and violins. New entries only ever go at the end: presets and automation store the index. */
enum class AcousticInstrument : int { orchestra = 0, violins, violas, cellos, basses, count };
inline constexpr const char* kAcousticInstrumentNames[] = { "Orchestra (by key)", "Violins", "Violas", "Cellos", "Basses" };

/** What the strings are. even: one ideal string for every note, the same all along the
    instrument, and nothing rings along. The other three give every instrument its four strings
    (AcousticStrings) and let the open ones ring along (AcousticBodies): cores of gut, of a
    synthetic fibre, or of steel. New entries only ever go at the end. */
enum class AcousticStringSet : int { even = 0, gut, synthetic, steel, count };
inline constexpr const char* kAcousticStringSetNames[] = { "Even", "Gut", "Synthetic", "Steel" };

/** The box of the violins (AcousticBodies). full: a strong middle, and overtones that swell and
    fade with the vibrato. smooth: the same balance, the overtones at rest. bright: less middle
    and more top. New entries only ever go at the end. */
enum class AcousticViolin : int { full = 0, smooth, bright, count };
inline constexpr const char* kAcousticViolinNames[] = { "Full", "Smooth", "Bright" };

/** The boxes of the violas, cellos and basses (AcousticBodies). smooth: their big resonances alone,
    the overtones at rest. full: as complete as the violins' full one, and set against recorded
    players. New entries only ever go at the end. */
enum class AcousticLowStrings : int { smooth = 0, full, count };
inline constexpr const char* kAcousticLowStringsNames[] = { "Smooth", "Full" };

/** How the notes are played. New entries only ever go at the end. */
enum class AcousticArticulation : int { sustain = 0, staccato, spiccato, marcato, pizzicato, snapPizzicato, tremolo, harmonics, colLegno, count };
inline constexpr const char* kAcousticArticulationNames[] = { "Sustain", "Staccato", "Spiccato", "Marcato", "Pizzicato", "Snap pizzicato",
                                                              "Tremolo", "Harmonics", "Col legno" };

/** A stroke of the bow with a length of its own: a key held longer does not stretch it, and one let
    go sooner does not cut it. */
inline constexpr bool isShortStroke (int articulation) noexcept
{
    return articulation == (int) AcousticArticulation::staccato || articulation == (int) AcousticArticulation::spiccato;
}
/** A string that is plucked, or struck with the wood of the bow, and not bowed: it rings for as long as
    it does, and shorter when the key is let go. */
inline constexpr bool isPlucked (int articulation) noexcept
{
    return articulation == (int) AcousticArticulation::pizzicato || articulation == (int) AcousticArticulation::snapPizzicato
        || articulation == (int) AcousticArticulation::colLegno;
}

/** Strokes that are done to a string which then rings by itself (AcousticStrokes.h): all but the held
    notes, their harmonics, and what a marcato goes on into. */
inline constexpr bool hasItsString (int articulation) noexcept
{
    return isShortStroke (articulation) || isPlucked (articulation) || articulation == (int) AcousticArticulation::tremolo;
}

/** The ornament a note gets. New entries only ever go at the end. */
enum class AcousticFrill : int { none = 0, scoop, slideUp, fall, graceBelow, graceAbove, trillHalf, trillWhole, swell, fortepiano, count };
inline constexpr const char* kAcousticFrillNames[] = { "None", "Scoop", "Slide up", "Fall", "Grace below", "Grace above",
                                                       "Trill half step", "Trill whole step", "Swell", "Fortepiano" };

/** The ornament of these that a way of playing can carry (0: none of them). The wood of the bow has no
    pitch to speak of, nothing makes a plucked string grow, and a short stroke is over before it could
    grow, shake or fall. */
inline constexpr int frillFor (int articulation, int frill) noexcept
{
    const bool grows = frill == (int) AcousticFrill::swell || frill == (int) AcousticFrill::fortepiano;
    const bool lasts = grows || frill == (int) AcousticFrill::fall || frill == (int) AcousticFrill::trillHalf || frill == (int) AcousticFrill::trillWhole;
    if (articulation == (int) AcousticArticulation::colLegno) return 0;
    if (isPlucked (articulation)) return grows ? 0 : frill;
    return isShortStroke (articulation) && lasts ? 0 : frill;
}

/** Notes that begin by themselves, with a bow that bites or a finger that lets go: the attack of the
    volume envelope is not for them (its decay, sustain and release are). A fortepiano gives a held
    note or a tremolo such a start. */
inline constexpr bool startsItself (int articulation, int frill = 0) noexcept
{
    const bool hard = frill == (int) AcousticFrill::fortepiano && (articulation == (int) AcousticArticulation::sustain || articulation == (int) AcousticArticulation::tremolo);
    return isShortStroke (articulation) || isPlucked (articulation) || articulation == (int) AcousticArticulation::marcato || hard;
}

/** The parts of the travelling bow. Each has a switch of its own for the test bench:
    a listening pair then changes one thing, and any part can be left out without touching the
    others. They are not parameters: the instrument always plays with all of them. */
namespace AcousticPart
{
    enum : int
    {
        stroke   = 1,     // the shape of a stroke: from frog to tip the bow thins
        turns    = 2,     // the rise into a turn, the tremble after it, firm turns at the frog and airy ones at the tip
        dynamics = 4,     // louder is more bow: speed, force and contact point
        starts   = 8,     // the bite of a hard start, the surface sound of a soft one
        flatten  = 16,    // a firm bow flattens the note
        grain    = 64,    // uneven rosin, and noise that follows the bow
        jitter   = 128,   // the tone's own small grain
        all      = 255,
        noiseOnly = 256   // not a part: the strings fall silent and the bow's noise is left alone (to measure it, or to hear it)
    };
}

class AcousticBowing;

/** Soft starts: how many seconds longer than its Attack a held note takes to swell in, with the control all the way
    up. Players bow a quiet note in slowly. Measured on held notes that were recorded soft and loud (65 notes of
    violins, violas, cellos and a bass): a soft one grows in a straight line, over a second and a half in the middle of
    them, and a loud one is there within a twentieth of a second. So nothing for a key struck at 80 % or harder, all of
    it at 30 % and softer, and little in between until the key is soft indeed. */
inline float acousticSwellsIn (float velocity01) noexcept
{
    const float soft = clampf ((0.8f - velocity01) * 2.0f, 0.0f, 1.0f);
    return 1.5f * soft * soft;
}

/** What every note of the Acoustic engine is told, once per control block. */
/** What a person is like, whatever the note: a number from -1 to 1 for each player and each trait, the same in every
    song (no generator runs for it: the same person sits on the same chair every time). */
inline float personTrait (int who, int which) noexcept
{
    uint32_t x = (uint32_t) (who * 31 + which) * 0x9E3779B1u + 0x7F4A7C15u;
    x ^= x >> 16; x *= 0x85EBCA6Bu; x ^= x >> 13; x *= 0xC2B2AE35u; x ^= x >> 16;
    return (float) (x & 0xFFFFFFu) * (2.0f / 16777215.0f) - 1.0f;
}

struct AcousticParams
{
    int   articulation = 0;     // AcousticArticulation: how the note is played (settled when it starts)
    int   players     = 4;      // 1..6 per note
    int   quality     = 1;      // 0 eco (three players at most), 1 normal (four), 2 high (six)
    float bow         = 0.55f;  // the pressure of the bow: 0 airy .. 1 hard
    float position    = 0.5f;   // where the bow sits: 0 over the fingerboard .. 0.5 natural .. 1 at the bridge
    float vibrato     = 0.5f;   // 0 none .. 0.5 as a section plays .. 1 wide
    float human       = 0.5f;   // 0 all players as one .. 0.5 a good section .. 1 a loose one
    float rosin       = 0.5f;   // the noise of the bow
    int   instrument  = 0;      // AcousticInstrument
    float vibratoRate = 1.0f;   // the Vibrato Rate knob against its usual 5 Hz
    /** How this one short stroke or pluck begins, against the way the stroke is written (ShortStroke::Plan): how long
        the bow takes to bite, how hard it leans in, how much it scratches and rubs, how much the box knocks (all 1:
        as written), and how much more of the bow's overtones the string gets (0: as written, see ShortStroke::Plan::crisp). (A note that is read gets its own: AcousticReading.h.) */
    struct Begins { float rise = 1.0f, accent = 1.0f, scratch = 1.0f, rubs = 1.0f, knock = 1.0f, bright = 0.0f, hiss = 1.0f, shake = 1.0f; };
    Begins begins;
    /** The players as persons (for a note that is read: AcousticReading.h). persons: how much of each player's lasting
        character is in what is drawn for a note, 0 none (every note is drawn anew, as before) .. 1 all of it. person:
        who plays the first chair of this note; the others of its desk are the next ones. See AcousticNote::readAnew. */
    float persons = 0.0f;
    int   person  = 0;
    float spread      = 0.3f;   // the Stereo Spread knob: how far apart the players sit
    float size        = 0.0f;   // the size of the boxes (AcousticBodies), -1 smaller .. +1 larger: the players know their instruments
    float movement    = 0.5f;   // how much of the bow's travel is heard: 0 a bow that only turns .. 0.5 as players bow .. 1 twice that, a restless bow
    float texture     = 0.5f;   // what the bow's noise is made of: 0 a steady hiss .. 0.5 the grain of hair and rosin .. 1 a close, gritty bow
    float sustain     = 1.0f;   // the sustain level of the note's volume envelope: the loudness this note calls normal
    float strung      = 0.0f;   // 0 one ideal string for every note .. 1 the four strings of the instrument (in between only while one hands over to the other)
    float core        = 1.0f;   // what the four strings are made of: 0 gut, 1 synthetic, 2 steel (in between as above)
    float solo        = 0.0f;   // the habits of one player alone: 0 none .. 1 a soloist
    float bright      = 0.0f;   // the violins' box: 0 the full one .. 1 the bright one
    float low         = 0.0f;   // the boxes of the violas, cellos and basses: 0 the smooth ones .. 1 the full ones
    float wood        = 1.0f;   // how much of the violins' small resonances is heard (both: the players know their instruments)
    float body        = 0.0f;   // Body: how much more of the wooden box is heard, 0 as the boxes were built .. 1 as recorded instruments measure (AcousticBodies::kBody)
    float shakes      = 1.0f;   // Tremolo: how far a tremolo's strokes die away between the turns of the bow, 0 hardly .. 1 as built .. 2 twice that
    float alive       = 0.0f;   // held notes: how much every overtone moves by itself, 0 as built .. 1 as recorded players (see ALIVE)
    float tune        = 0.0f;   // how far the instruments are tuned off the usual pitch, in semitones (-0.5 .. 0.5)
    float mute        = 0.0f;   // the mute on the bridge (AcousticBodies): under it a plucked string rings shorter
    int   frill       = 0;      // AcousticFrill: the ornament of the note (settled when it starts)
    float frillAmount = 0.5f;   // how far it goes: 0 a hint of it .. 1 all of it (how deep, how long or how fast: see AcousticNote::ornament and growth)
    float frillSpeed  = 0.5f;   // how fast it goes: 0 half as fast .. 0.5 as players do it .. 1 twice as fast
    float fallAfter   = 0.0f;   // a fall: the seconds the note stays on its pitch after the key is let go, before the finger slides away (0: at once)
    float length      = 0.5f;   // short strokes: how long they sound, 0 a third as long .. 0.5 as players play them .. 1 three times as long
    float knock       = 0.5f;   // short strokes: how much the wooden box is knocked, 0 not at all .. 0.5 as measured .. 1 twice that
    int   section     = 0;      // held notes: how many more players sit behind these, 0..16 (AcousticSection.h)
    float stage       = 0.0f;   // held notes: 0 the players are close, through the boxes of AcousticBodies .. 1 at their desks on the stage
    float softStarts  = 0.0f;   // held notes: how much of a quiet note's slow start a soft key has, 0 none of it .. 1 all of it (acousticSwellsIn)
    float swellsIn    = 0.0f;   // while a soft key swells in: how much of the note's start that is, 0 none .. 1 nearly all (the bow keeps its weight and its place meanwhile)
    bool  crowded     = false;  // very many notes sound: one that has all but faded makes do with two players
    // What a note is told that has been read (Intelligent strings, AcousticReading.h). As they stand here nothing of
    // it is heard: every note is played as it was before there was any reading.
    float vibAfter    = -1.0f;  // seconds until the vibrato begins (below nothing: when the players begin it, 0.3 s)
    float vibGrows    = 0.3f;   // and how long it then takes to grow
    float vibDeep     = 1.0f;   // its depth, against what Vibrato says
    float vibUnder    = 0.0f;   // cents: how far under the note its middle lies, so that its top just reaches over the note (at most two thirds of its depth)
    float tuned       = -1.0f;  // how far apart a desk tunes: 0 not at all, 1 by 6 to 12 cents at Human 50 % (below nothing: 4 to 10, and the note is not read)
    float settles     = 0.0f;   // how far off a note begins: at 1 a bowed one 10 to 25 cents under it, a plucked one 10 to 25 over it (for a note that is read)
    float turnTime    = 1.0f;   // a turn of the bow: how long it takes, against 40 to 70 ms ..
    float turnDeep    = 1.0f;   // .. and how deep its dip is, against 3 to 5 dB
    float bowLasts    = 1.0f;   // how long a full bow is made to last, against 2 to 3 s
    float apart       = 1.0f;   // how far apart the players come in, against what Human says (a quick note is played together: AcousticReading.h)
    float slideFrom   = 0.0f;   // every player slides in from so many semitones away, each at a moment and in a way of their own (AcousticNote::slides) ..
    float slideTakes  = 0.0f;   // .. in about so many seconds
    int   bowGoes     = 0;      // the bow a held note begins with: 1 down, -1 up, 0 as it comes
    AcousticBowing* bowing = nullptr;        // what one short stroke hands on to the next
    AcousticBowing* bowings = nullptr;       // the same for every part of the notes that are read (StringReader::kParts of them): each colour turns its own bows
    SectionChairs*  chairs = nullptr;        // who of a quartet played what last

    /** How much of a soloist plays: all of Solo with one player, half of it with two, a quarter with three. */
    float alone() const noexcept { return clampf (solo, 0.0f, 1.0f) * (players <= 1 ? 1.0f : players == 2 ? 0.5f : players == 3 ? 0.25f : 0.0f); }
    int   parts       = AcousticPart::all;   // for the test bench only: which parts of the bow run
    float colours     = 1.0f;                // for the test bench only: how far the four strings differ in colour (1 as built)
};

//==============================================================================
/** The strings of the four instruments: what the players and the boxes both have to know.

    Every instrument has four, a fifth apart (a fourth on basses). A note is played on the highest
    string whose open note lies below it: so each string carries a fifth (a fourth), the top string
    everything above, and only the lowest note of an instrument is an open string. (A violinist
    could take D4 on the open D string, but a held note wants a finger on it: no finger, no
    vibrato. So D4 is the last note of the G string.)

    The core of a string is gut, a synthetic fibre or steel, and the two lower strings of every
    instrument carry the heavy windings that let a short string sound low. */
struct AcousticStrings
{
    static constexpr int kFamilies = 4, kStrings = 4;

    /** The open strings as MIDI notes, the thickest first: basses E1 A1 D2 G2, cellos C2 G2 D3 A3,
        violas C3 G3 D4 A4, violins G3 D4 A4 E5. */
    static constexpr float kOpen[kFamilies][kStrings] = {
        { 28.0f, 33.0f, 38.0f, 43.0f }, { 36.0f, 43.0f, 50.0f, 57.0f }, { 48.0f, 55.0f, 62.0f, 69.0f }, { 55.0f, 62.0f, 69.0f, 76.0f } };

    /** The string a player takes for a note: 0 the thickest .. 3 the thinnest.
        late: how many semitones later than the book this player goes over to the next string (in
        a section everyone crosses at their own place). */
    static int stringFor (int family, float pitch, float late = 0.0f) noexcept
    {
        const auto& open = kOpen[(size_t) std::clamp (family, 0, kFamilies - 1)];
        int string = 0;
        for (int k = 1; k < kStrings; ++k) if (pitch - late > open[k] + 0.5f) string = k;
        return string;
    }

    /** One of the figures that each core has its own of. core: 0 gut, 1 synthetic, 2 steel. */
    static float byCore (float core, float gut, float synthetic, float steel) noexcept
    {
        if (core == 1.0f) return synthetic;
        return core < 1.0f ? gut + (synthetic - gut) * std::max (0.0f, core) : synthetic + (steel - synthetic) * std::min (1.0f, core - 1.0f);
    }

    /** How bright a harmonic is: the corner of its tone against its pitch, at a natural bow. */
    static constexpr float kTouchedCorner = 1.78f;

};

/** One stereo bus per instrument family for one control block: the players of a note write
    into the bus of their instrument, and AcousticBodies puts each bus through its boxes.
    Beside it runs a second one with every note's overtones alone (the note without its
    fundamental): that is what goes round the small resonances of a box, see AcousticBodies. */
struct AcousticBus
{
    static constexpr int kFamilies = 4;   // 0 basses, 1 cellos, 2 violas, 3 violins

    void begin() noexcept { for (auto& u : used) u = false; }

    /** Clears a family's bus the first time a note asks for it in a block. */
    void open (int family) noexcept
    {
        if (used[family]) return;
        std::fill (l[family], l[family] + kControlBlock, 0.0f);
        std::fill (r[family], r[family] + kControlBlock, 0.0f);
        std::fill (overL[family], overL[family] + kControlBlock, 0.0f);
        std::fill (overR[family], overR[family] + kControlBlock, 0.0f);
        used[family] = true;
    }

    float l[kFamilies][kControlBlock], r[kFamilies][kControlBlock];
    float overL[kFamilies][kControlBlock], overR[kFamilies][kControlBlock];
    bool  used[kFamilies] = { false, false, false, false };
};

//==============================================================================
/** The wooden bodies: for each family a left and a right box, a few per cent apart, so that the
    players on the two sides of the stage do not ring in the same places.

    A box is a steep low cut under its air resonance (below it a box gives out little sound: the
    lowest notes of every string instrument are mostly overtones, which is their woody tone),
    thirteen resonances (the air inside, the wood, and broader ones above them), a wide dip in
    the middle and a wide hill above it where the larger instruments have them, and a steep
    fall over the top.

    The violin's resonances are published ones (air 270-290 Hz, wood 430-480 and 510-580 Hz,
    bridge hill 2-3 kHz), and its balance is set against measured violin tones (Fletcher,
    Blackham and Geertsen 1965: on G4 the second and third overtone stand within 3 dB of the
    fundamental, the tenth 28 dB under it): it has neither the dip nor the wide hill, and its top
    falls from 4 kHz. The larger instruments are set lower by their size and by the pitch of
    their wolf notes (cello between E and F sharp, bass near G sharp).

    THE BRIGHT VIOLIN is a second box for the violins, with the same resonances in another
    balance: it holds the middle back around 1 kHz and lifts 2.5 kHz. Next to the measured
    tones its middle (800 to 1300 Hz) is some 5 dB short and its top (2.5 to 5 kHz) 3 to 4 dB
    over: thin and cutting for a single player, clear through a full mix. As the two differ in
    their gains and tops alone, one can turn into the other under a held note.

    THE SMALL RESONANCES. Above its few big resonances a box has very many small ones, some
    50 Hz apart, and a vibrato carries every overtone up and down their slopes: on a violin
    some overtones swell and fade by 10 to 20 dB with every wave of the hand while others
    hardly move, some rising while others fall (Fletcher and Sanders 1967). Thirteen peaks
    cannot do that: measured, a vibrato moved the overtones by 1 to 2 dB, and the tone stood
    still under its vibrato. So what the notes have above the big resonances also goes round
    four short lines of unequal lengths that feed each other (21 ms of line in all, which is a
    resonance every 50 Hz; each pass swallows more of the top, so that they ring for 80 ms at
    1 kHz and 40 ms at 2 kHz, as wood does), and stands beside the direct sound, 1 dB under
    it. That makes peaks and valleys some 10 dB apart above 1.6 kHz, which is where players
    judged a violin with electronic resonances to sound best: level, the tone was "even, but
    slightly harsh" and unresponsive to vibrato; at 20 dB it was hollow, the notes uneven
    (Mathews and Kohut 1973, as told by Gough). The direct sound gives up what the lines add:
    they change how a box rings, not how loud or how bright it is.

    Only a note's overtones go round, not its fundamental (AcousticBus carries them apart; see
    kOverFrom). A real box does not make that difference, but the fundamental of a note is its
    loudness and its place between left and right, and with the whole note going round, both
    swayed with the vibrato on the violin's upper notes (the level by up to 9 dB, and one side
    against the other by more), and the notes came out uneven. With the overtones alone the
    notes stay nearly as even and as still as without the lines, and the tone moves inside
    them. The violins have them (see Wood); the larger boxes do not yet.

    THE OPEN STRINGS RING ALONG. The bridge also shakes the strings that are not being played,
    and each of them answers where a note shares an overtone with it: a D5 wakes the open D
    string an octave below it, and the fourth overtone of a B4 meets the third of the open E
    string. Notes that suit the open strings bloom and ring on, others (an E flat) stay dry,
    which is why string music rings in some keys and not in others. Every instrument has four
    lines for it, each one wave of its open string long, that lose a little on every pass and
    more of their top: they ring for 1 to 2 s at their own pitch (steel longest, gut shortest,
    and the mute halves it) and a third as long at the top. They hear the notes as the bridge
    gets them and are heard through the box. A held note that sits exactly on an open string
    gets some 20 dB under itself back from it, so the ring adds no more than 1 dB while a note
    is held: it is heard when the note has stopped.

    The boxes are the same for every note, so their cost does not grow with the notes played,
    and a family nobody plays costs nothing. */
class AcousticBodies
{
public:
    static constexpr int kFamilies = AcousticBus::kFamilies;
    static constexpr int kViolins  = kFamilies - 1;
    static constexpr int kPeaks    = 13;
    static constexpr int kFitted   = 9;            // what Body adds of a recorded instrument's own resonances (kBodyFit)
    static constexpr int kSections = kPeaks + 7 + kFitted;   // two low cuts, the peaks, dip, hill, the mute, two cuts over the top, the fitted ones
    static constexpr int kLines    = 4;            // the lines of the small resonances

    enum class Kind { highpass, lowpass, bell, highShelf };
    struct Section { Kind kind; float hz, gainDb, q; };

    /** How the boxes and their open strings are set, once per control block. (As it starts out:
        the usual boxes with nothing ringing along.) */
    struct Setting
    {
        float size    = 0.0f;    // -1 smaller .. +1 larger instruments
        float mute    = 0.0f;    // 0..1, the mute on the bridge
        float bright  = 0.0f;    // the violins: 0 the full box .. 1 the bright one
        float wood    = 1.0f;    // how much of the violins' small resonances is heard
        float low     = 0.0f;    // the violas, cellos and basses: 0 the smooth boxes .. 1 the full ones
        float body    = 0.0f;    // 0 the boxes as built .. 1 as recorded instruments measure (kBody)
        float ringing = 0.0f;    // how much of the open strings that ring along is heard
        float core    = 1.0f;    // what the strings are made of: 0 gut, 1 synthetic, 2 steel
        float tune    = 0.0f;    // how far the instruments are tuned off the usual pitch, in semitones
    };

    /** The small resonances of one family's boxes (see the top of the class). */
    struct Wood
    {
        float level;                 // how much of what went round is added
        float direct;                // what the direct sound keeps of what goes round, so that the two together are as loud as it was alone
        float feedHz;                // only what lies above this goes round (24 dB per octave): below it a box has its few big resonances
        float ringLow;               // seconds to 60 dB down for the lowest of it
        float ring, ringHz;          // and at ringHz: the wood swallows more of the top on every pass
        float lines[2][kLines];      // the lengths of the lines of the left and the right box, in 48000ths of a second
    };

    /** A note's way to the small resonances has a high-pass at kOverFrom times its pitch (12 dB
        per octave): its fundamental stays out of them, its overtones go round. */
    static constexpr float kOverFrom = 2.0f, kOverQ = 0.7f;

    /** The violins' line lengths are chosen (from a few hundred sets with no common divisor) so
        that the two boxes together give every semitone about the same share: within 0.8 dB,
        measured in semitone bands from 600 Hz to 5 kHz. */
    static constexpr Wood kWood[kFamilies] = {
        { 0.320f, 0.747f, 180.0f, 0.28f, 0.065f, 900.0f, { { 389.0f, 539.0f, 925.0f, 1123.0f }, { 433.0f, 653.0f, 863.0f, 1026.0f } } },
        { 0.318f, 0.747f, 300.0f, 0.24f, 0.055f, 1300.0f, { { 293.0f, 475.0f, 587.0f, 757.0f }, { 338.0f, 461.0f, 581.0f, 731.0f } } },
        { 0.295f, 0.747f, 480.0f, 0.20f, 0.045f, 1800.0f, { { 179.0f, 273.0f, 365.0f, 479.0f }, { 193.0f, 293.0f, 367.0f, 443.0f } } },
        // (what comes round four lines is 6.3 dB stronger than what went in: 0.321 of it is 1 dB
        // under a direct sound of 0.747, and the two together are as strong as 1)
        { 0.321f, 0.747f, 700.0f, 0.18f, 0.042f, 2000.0f, { { 143.0f, 210.0f, 281.0f, 383.0f }, { 116.0f, 233.0f, 255.0f, 349.0f } } },
    };

    /** BODY. Measured on single notes against a recorded cello (soft, medium and loud, G2 to B3) and a recorded
        violin (soft and loud, G3 to A5), the boxes as built are too even: neighbouring overtones of a note differ
        by 2.4 to 3.1 dB where the recorded ones differ by 4 to 6, which is the tone of an organ pipe more than of
        wood. The bright violin and the smooth low boxes have no small resonances at all. And the cello has 5 to
        8 dB too much between 500 and 800 Hz and 6 to 9 dB too little from 1.6 to 2 kHz, at every loudness.
        Body (AcousticParams::body) mends that by as much as it is turned up, and at nothing every box is as it
        was: the small resonances are heard in every box and by up to kBodyMore more (beyond that the direct
        sound is gone and the tone is hollow and even again: measured, 1.35 gives 3.4 to 4.5 dB), and the wide dip
        and the wide hill of a box move to where its recorded instrument has them (how many times higher, and by
        how many dB; the basses and violas have no recording and stay). */
    struct BodyMore { float dipTimes, dipDb, hillTimes, hillDb; };
    static constexpr BodyMore kBody[kFamilies] = { { 1.0f, 0.0f, 1.0f, 0.0f }, { 1.4f, -6.0f, 1.5f, 4.5f }, { 1.0f, 0.0f, 1.0f, 0.0f }, { 1.6f, -6.0f, 1.5f, 3.0f } };
    static constexpr float kBodyMore = 0.35f;

    /** And what a recorded instrument's box does that the built one does not, overtone by overtone: every
        overtone of every recorded note against the same overtone of ours at the same pitch, pooled over the
        notes in sixth-octave bands (tools: the notes on the string model). What stands at the same frequency
        soft, medium and loud is the box and not the bow: resonances and the gaps beside them, in pairs. */
    struct Fitted { float hz, gainDb, q; };
    static constexpr Fitted kBodyFit[kFamilies][kFitted] = {
        { { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f } },
        // cellos (University of Iowa, one cello, G2 to B3 at three dynamics)
        { { 153.5f, -7.6f, 7.0f }, { 219.5f, 12.0f, 4.4f }, { 253.5f, -3.0f, 8.0f }, { 417.7f, 12.0f, 1.7f }, { 600.0f, -11.1f, 5.0f }, { 900.2f, 10.5f, 2.7f }, { 1054.3f, -11.1f, 8.0f }, { 1954.3f, 4.6f, 5.8f }, { 8000.0f, 12.0f, 2.2f } },
        { { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f }, { 100.0f, 0.0f, 1.0f } },
        // violins (one recorded violin, eight notes from G3 to E5, soft and loud: fewer notes than the cello has, so 0.7 of what
        // the fit gave, and its gap at 432 Hz, which one note decided, at a quarter)
        { { 280.0f, 6.9f, 4.5f }, { 431.9f, -3.0f, 6.0f }, { 550.0f, 6.6f, 3.9f }, { 1348.6f, -1.1f, 1.4f }, { 805.4f, -5.5f, 8.0f }, { 2187.5f, -4.3f, 1.3f }, { 2360.9f, 5.5f, 5.7f }, { 4177.8f, 4.7f, 3.7f }, { 8000.0f, 4.1f, 0.7f } },
    };

    /** The open strings that ring along: how long the thickest one rings at its own pitch on
        synthetic strings (seconds to 60 dB down; every thinner string a tenth less), where a
        ring is a third as long, and how much a string gives back of a held note that sits on it
        (less on cellos and basses, where a note finds two of its strings at once more often). */
    static constexpr float kRingSeconds[kFamilies] = { 1.8f, 1.5f, 1.25f, 1.1f };
    static constexpr float kRingTopHz[kFamilies]   = { 900.0f, 1300.0f, 2000.0f, 2600.0f };
    static constexpr float kRingLevel[kFamilies]   = { 0.08f, 0.08f, 0.11f, 0.11f };

    /** Every family has two boxes. The violins': the full one, and the bright one it can be turned
        into. The others': the smooth one, and the full one. Only the full ones have small resonances. */
    static constexpr bool isFull (int family, bool second) noexcept { return (family == kViolins) != second; }

    /** What the small resonances of a family's full box do at one frequency: what is left of the
        direct sound plus what came round the lines (a complex gain).
        overtone: which overtone of its note the frequency is (1 the fundamental, 2 the octave
        above it and so on; it need not be whole). 0: a sound that goes round whole, as a click
        or a noise does. */
    static std::complex<float> woodGain (int family, int side, float hz, float overtone = 0.0f) noexcept
    {
        const auto& w = kWood[(size_t) std::clamp (family, 0, kFamilies - 1)];
        using C = std::complex<double>;
        // the lines: out = D (A G out + in), with D the delays, G the losses, A the crossing (each
        // line gets itself minus half the sum of all four)
        C delay[kLines], loss[kLines], m[kLines][kLines + 1];
        for (int k = 0; k < kLines; ++k)
        {
            const double t      = (double) w.lines[side][k] / 48000.0;
            const double extra  = 60.0 * t * (1.0 / (double) w.ring - 1.0 / (double) w.ringLow);
            const double corner = (double) w.ringHz / std::sqrt (std::max (1.0e-9, std::pow (10.0, 0.1 * extra) - 1.0));
            delay[k] = std::polar (1.0, -2.0 * 3.14159265358979323846 * (double) hz * t);
            loss[k]  = std::pow (10.0, -3.0 * t / (double) w.ringLow) / C (1.0, (double) hz / corner);
        }
        for (int i = 0; i < kLines; ++i)
        {
            for (int k = 0; k < kLines; ++k)
                m[i][k] = (i == k ? C (1.0, 0.0) : C (0.0, 0.0)) - delay[i] * ((i == k ? 1.0 : 0.0) - 2.0 / (double) kLines) * loss[k];
            m[i][kLines] = delay[i] * (double) kLineIn[i];
        }
        for (int c = 0; c < kLines; ++c)        // (four equations: solved by elimination)
        {
            int best = c;
            for (int r = c + 1; r < kLines; ++r) if (std::abs (m[r][c]) > std::abs (m[best][c])) best = r;
            if (best != c) for (int k = 0; k <= kLines; ++k) std::swap (m[c][k], m[best][k]);
            if (std::abs (m[c][c]) < 1.0e-12) return { 1.0f, 0.0f };
            for (int r = 0; r < kLines; ++r)
            {
                if (r == c) continue;
                const C by = m[r][c] / m[c][c];
                for (int k = c; k <= kLines; ++k) m[r][k] -= by * m[c][k];
            }
        }
        C round (0.0, 0.0);
        for (int i = 0; i < kLines; ++i) round += (double) kLineOut[i] * m[i][kLines] / m[i][i];
        const C s (0.0, (double) hz / (double) w.feedHz);
        const C feed = s * s / (s * s + s * (double) (1.0f / kFeedQ) + 1.0);
        // (how much of this overtone its note sends round: see kOverFrom)
        C share (1.0, 0.0);
        if (overtone > 0.0f)
        {
            const C o (0.0, (double) overtone / (double) kOverFrom);
            share = o * o / (o * o + o * (double) (1.0f / kOverQ) + 1.0);
        }
        const C all = 1.0 + share * feed * feed * ((double) w.direct - 1.0 + (double) w.level * round);
        return { (float) all.real(), (float) all.imag() };
    }

    /** The filters of one box. side: 0 left, 1 right. size: -1 smaller .. +1 larger instruments.
        mute: 0..1, the mute on the bridge (the hill sinks and moves down, the top goes dull).
        second: 0..1, how far the family's box is turned into its second one (see isFull). */
    static std::array<Section, kSections> design (int family, int side, float size, float mute, float second = 0.0f, float body = 0.0f) noexcept
    {
        Box t = kBoxes[(size_t) std::clamp (family, 0, kFamilies - 1)];
        if (second > 0.0f)
        {
            // (one resonance of the one goes to one of the other: the violins' stand in the same places)
            const float b = std::min (1.0f, second);
            const Box& other = kSecondBoxes[(size_t) std::clamp (family, 0, kFamilies - 1)];
            auto toward = [b] (float& from, float to) noexcept { from += (to - from) * b; };
            auto peak = [&toward] (Peak& from, const Peak& to) noexcept { toward (from.hz, to.hz); toward (from.gainDb, to.gainDb); toward (from.q, to.q); };
            toward (t.lowCutHz, other.lowCutHz);
            for (int i = 0; i < kPeaks; ++i) peak (t.peaks[i], other.peaks[i]);
            peak (t.dip, other.dip);
            peak (t.hill, other.hill);
            toward (t.topHz,  other.topHz);
            toward (t.top2Hz, other.top2Hz);
        }
        if (body > 0.0f)
        {
            const auto& more = kBody[(size_t) std::clamp (family, 0, kFamilies - 1)];
            const float b = std::min (1.0f, body);
            t.dip.hz  *= 1.0f + (more.dipTimes - 1.0f) * b;    t.dip.gainDb  += more.dipDb * b;
            t.hill.hz *= 1.0f + (more.hillTimes - 1.0f) * b;   t.hill.gainDb += more.hillDb * b;
        }
        const float m = clampf (mute, 0.0f, 1.0f);
        const float scale = std::exp2 (-clampf (size, -1.0f, 1.0f) * 0.263f) * (side == 0 ? 0.985f : 1.017f);
        std::array<Section, kSections> out;
        size_t k = 0;
        out[k++] = { Kind::highpass, t.lowCutHz * scale, 0.0f, 0.75f };
        out[k++] = { Kind::highpass, t.lowCutHz * scale, 0.0f, 0.75f };
        for (int i = 0; i < kPeaks; ++i)
        {
            const auto& pk = t.peaks[i];
            // (no two boxes are built alike: every resonance a little off its book value)
            const float own   = 1.0f + 0.012f * kOwn[(size_t) ((i * 2 + side * 5 + family * 3) % 16)];
            const float muted = pk.hz > t.muteHz ? 1.0f - 0.6f * m : 1.0f;
            out[k++] = { Kind::bell, pk.hz * scale * own, pk.gainDb * muted, pk.q };
        }
        out[k++] = { Kind::bell,      t.dip.hz * scale,                      t.dip.gainDb,             t.dip.q };
        out[k++] = { Kind::bell,      t.hill.hz * scale * (1.0f - 0.3f * m), t.hill.gainDb - 8.0f * m, t.hill.q };
        // (the top of a box does not reach the listener as its middle does: it leaves the instrument
        // in narrow beams. Measured against long-term spectra of sections, the boxes alone were some
        // 5 dB too bright between 2 and 4 kHz; the mute then takes much more.)
        out[k++] = { Kind::highShelf, t.muteHz * scale,                      -3.5f - 9.0f * m,         0.7f };
        out[k++] = { Kind::lowpass,   t.topHz * scale,                       0.0f,                     0.75f };
        out[k++] = { Kind::lowpass,   t.top2Hz * scale,                      0.0f,                     0.7f };
        // (at Body nothing these are bells of 0 dB, which are left out: a box as it was built)
        const auto& fit = kBodyFit[(size_t) std::clamp (family, 0, kFamilies - 1)];
        const float b = clampf (body, 0.0f, 1.0f);
        for (int i = 0; i < kFitted; ++i) out[k++] = { Kind::bell, fit[i].hz * scale, fit[i].gainDb * b, fit[i].q };
        return out;
    }

    /** What one filter of a box does at one frequency. */
    static std::complex<float> sectionGain (const Section& sec, float hz) noexcept
    {
        const float A = std::pow (10.0f, sec.gainDb / 40.0f), k = 1.0f / sec.q;
        float w = hz / sec.hz;
        if (sec.kind == Kind::highShelf) w /= std::sqrt (A);
        const std::complex<float> s (0.0f, w);
        const float kk = sec.kind == Kind::bell ? 1.0f / (sec.q * A) : k;
        const std::complex<float> den = s * s + kk * s + 1.0f, bp = s / den, lp = 1.0f / den;
        std::complex<float> h (1.0f, 0.0f);
        switch (sec.kind)
        {
            case Kind::highpass:  h = s * s / den; break;
            case Kind::lowpass:   h = lp; break;
            case Kind::bell:      h = 1.0f + kk * (A * A - 1.0f) * bp; break;
            case Kind::highShelf: h = A * A + k * (1.0f - A) * A * bp + (1.0f - A * A) * lp; break;
        }
        return h;
    }

    /** What the big resonances and the cuts of a box do at one frequency, in dB: all of the box
        but its small resonances. */
    static float sectionsDb (int family, int side, float size, float mute, float hz, float second = 0.0f) noexcept
    {
        float db = 0.0f;
        for (const auto& sec : design (family, side, size, mute, second))
            db += 20.0f * std::log10 (std::max (1.0e-6f, std::abs (sectionGain (sec, hz))));
        return db;
    }

    /** What a family's first or second box does to an overtone of a note, as a complex gain: the wave's height
        and its delay. */
    static std::complex<float> boxGain (int family, int side, float hz, float overtone, bool second = false) noexcept
    {
        std::complex<float> h = isFull (family, second) ? woodGain (family, side, hz, overtone) : std::complex<float> (1.0f, 0.0f);
        for (const auto& sec : design (family, side, 0.0f, 0.0f, second ? 1.0f : 0.0f)) h *= sectionGain (sec, hz);
        return h;
    }

    /** What a box does at one frequency, in dB, small resonances and all (for the tests).
        overtone: as for woodGain; left out, it is what the box does to a click. */
    static float responseDb (int family, int side, float size, float mute, float hz, float overtone = 0.0f, bool second = false) noexcept
    {
        const float small = isFull (family, second) ? std::abs (woodGain (family, side, hz, overtone)) : 1.0f;
        return sectionsDb (family, side, size, mute, hz, second ? 1.0f : 0.0f) + 20.0f * std::log10 (std::max (1.0e-6f, small));
    }

    //==============================================================================
    /** How loud each box makes each note. A box lifts a note that sits on one of its resonances
        by several dB over its neighbours; the players even most of that out (AcousticNote::render). */
    struct NoteLevels
    {
        static constexpr int kPerSemitone = 4, kLowNote = 12, kHighNote = 108;
        static constexpr int kSize = (kHighNote - kLowNote) * kPerSemitone + 1;
        static constexpr int kBoth = 2 * kFamilies;    // (the four families' first boxes, then their second ones)

        /** One way of playing: bowed, what the box does to the level of the note at that pitch (both
            sides together); touched, how loud a harmonic comes out of it (all but its fundamental, so
            it goes with the box more than any other note). (Short strokes have a box of their own, with
            a table of its own: StrokeBodies.) */
        struct Table
        {
            float db[kBoth][kSize];
            float mean[kBoth];               // the average over the instrument's own notes
        };
        Table bowed, touched;
        enum class Played { bowed, touched };

        static float dbFor (const Table& t, int box, float pitch) noexcept
        {
            const float x = clampf ((pitch - (float) kLowNote) * (float) kPerSemitone, 0.0f, (float) (kSize - 1) - 0.001f);
            const int   i = (int) x;
            return t.db[box][i] + (t.db[box][i + 1] - t.db[box][i]) * (x - (float) i);
        }

        /** The gain that brings a note to the common level: all of what the box does on average,
            and kEvenOut of what it does to this note more or less than to the others.
            second: how far the family's box is turned into its second one. */
        float gainFor (int family, float pitch, float second = 0.0f, Played how = Played::bowed) const noexcept
        {
            const Table& t = how == Played::touched ? touched : bowed;
            if (second <= 0.0f) return gainOf (t, family, pitch);
            if (second >= 1.0f) return gainOf (t, family + kFamilies, pitch);
            const float first = gainOf (t, family, pitch);
            return first + (gainOf (t, family + kFamilies, pitch) - first) * second;
        }

    private:
        static float gainOf (const Table& t, int box, float pitch) noexcept
        {
            const float own = dbFor (t, box, pitch) - t.mean[box];
            return std::exp2 (-(t.mean[box] + kEvenOut * own) * 0.16609640f);     // (dB to gain: 2^(dB / 6.02))
        }
    };
    static constexpr float kEvenOut = 0.7f;

    /** Worked out once, the first time it is asked for (prepare asks, so never while playing). */
    static const NoteLevels& noteLevels() noexcept { static const NoteLevels table = makeNoteLevels(); return table; }

    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        tailBlocks = (int) (0.7f * sr / (float) kControlBlock);   // a box rings on for a third of a second at most
        ringBlocks = (int) (4.0f * sr / (float) kControlBlock);   // and its open strings for four seconds at most
        lastSize = lastMute = lastBright = lastLow = 1.0e9f;
        (void) noteLevels();
        for (int f = 0; f < kFamilies; ++f)
        {
            for (int side = 0; side < 2; ++side)
                wood[f][side].prepare (kWood[f], side, sr);
            open[f].prepare (f, sr);
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& family : state) for (auto& side : family) for (auto& s : side) s = {};
        for (auto& family : wood) for (auto& side : family) side.reset();
        for (auto& family : open) family.reset();
        for (auto& t : tail) t = 0;
        goingRound = lowGoRound = ringingAlong = false;
    }

    /** Puts every family's bus through its two boxes and adds the result into outL / outR
        (the bus of the notes' overtones goes round the small resonances on the way, and the
        open strings ring along). */
    void process (AcousticBus& bus, const Setting& set, float* outL, float* outR, int n) noexcept
    {
        if (std::abs (set.size - lastSize) > 1.0e-5f || std::abs (set.mute - lastMute) > 1.0e-5f)
        {
            lastSize = set.size; lastMute = set.mute;
            for (auto& d : dirty) d = true;
        }
        if (set.bright != lastBright) { lastBright = set.bright; dirty[kViolins] = true; }
        if (set.low != lastLow)       { lastLow = set.low; for (int f = 0; f < kViolins; ++f) dirty[f] = true; }
        if (set.body != lastBody)     { lastBody = set.body; for (auto& d : dirty) d = true; }

        // (what is switched off is not worked out, and forgets what it held: switched on again it
        // starts from silence, not from an old note)
        const bool round = set.wood > 0.0f || set.body > 0.0f, lowRound = set.low > 0.0f || set.body > 0.0f, rings = set.ringing > 0.0f;
        if (goingRound && ! round)   for (auto& side : wood[kViolins]) side.reset();
        if (lowGoRound && ! lowRound) for (int f = 0; f < kViolins; ++f) for (auto& side : wood[f]) side.reset();
        if (ringingAlong && ! rings) for (auto& family : open) family.reset();
        goingRound = round; lowGoRound = lowRound; ringingAlong = rings;

        for (int f = 0; f < kFamilies; ++f)
        {
            if (bus.used[f]) tail[f] = rings ? ringBlocks : tailBlocks;
            else if (tail[f] > 0)
            {
                // nobody plays this instrument any more: let the boxes ring out, then they rest
                if (--tail[f] == 0)
                {
                    for (auto& side : state[f]) for (auto& s : side) s = {};
                    for (auto& side : wood[f]) side.reset();
                    open[f].reset();
                    continue;
                }
                std::fill (bus.l[f], bus.l[f] + n, 0.0f);
                std::fill (bus.r[f], bus.r[f] + n, 0.0f);
                std::fill (bus.overL[f], bus.overL[f] + n, 0.0f);
                std::fill (bus.overR[f], bus.overR[f] + n, 0.0f);
            }
            else continue;

            if (dirty[f]) { tune (f); dirty[f] = false; }

            // The open strings hear the notes as the bridge gets them: before the box has shaped
            // them, and both sides of the stage as one.
            float ring[kControlBlock];
            if (rings)
            {
                open[f].set (set.tune, set.core, set.mute);
                const float loudest = open[f].process (bus.l[f], bus.r[f], ring, n, set.ringing);
                // (nobody plays, the box has rung out and the strings are down to nothing: rest)
                if (! bus.used[f] && tail[f] < ringBlocks - tailBlocks && loudest < 1.0e-7f) tail[f] = 1;
            }

            for (int side = 0; side < 2; ++side)
            {
                float* x = side == 0 ? bus.l[f] : bus.r[f];
                // the small resonances first: they hear the notes' overtones alone, and what comes
                // round them passes the big resonances with everything else
                if (f == kViolins ? round : lowRound) wood[f][side].process (x, side == 0 ? bus.overL[f] : bus.overR[f], n, set.body > 0.0f ? std::max (f == kViolins ? set.wood : set.low, std::min (1.0f, set.body)) * (1.0f + kBodyMore * std::min (1.0f, set.body)) : f == kViolins ? set.wood : set.low);
                if (rings)
                {
                    const float g = side == 0 ? open[f].gainL : open[f].gainR;
                    for (int j = 0; j < n; ++j) x[j] += g * ring[j];
                }
                for (int k = 0; k < kSections; ++k)
                {
                    const auto& c = coeff[f][side][k];
                    if (! c.on) continue;
                    auto& st = state[f][side][k];
                    float z1 = st.z1, z2 = st.z2;
                    for (int j = 0; j < n; ++j)
                    {
                        const float v3 = x[j] - z2, v1 = c.a1 * z1 + c.a2 * v3, v2 = z2 + c.a2 * z1 + c.a3 * v3;
                        z1 = 2.0f * v1 - z1;
                        z2 = 2.0f * v2 - z2;
                        x[j] = c.m0 * x[j] + c.m1 * v1 + c.m2 * v2;
                    }
                    // (a box that rings out must end at nothing: numbers too small to hear cost a lot to add up)
                    st.z1 = std::abs (z1) < 1.0e-15f ? 0.0f : z1;
                    st.z2 = std::abs (z2) < 1.0e-15f ? 0.0f : z2;
                }
                float* out = side == 0 ? outL : outR;
                for (int j = 0; j < n; ++j) out[j] += x[j];
            }
        }
    }

private:
    struct Peak { float hz, gainDb, q; };
    struct Box
    {
        float lowCutHz;          // three quarters of the air resonance, twice over (24 dB per octave)
        Peak  peaks[kPeaks];
        Peak  dip, hill;
        float muteHz, topHz, top2Hz;
    };

    static constexpr Box kBoxes[kFamilies] = {
        // basses: the air near 60 Hz, the wood near 104 and 122 Hz (the wolf sits near G sharp)
        { 46.0f,
          { { 61.0f, 7.0f, 9.0f }, { 82.0f, 2.0f, 11.0f }, { 104.0f, 8.0f, 13.0f }, { 122.0f, 7.0f, 13.0f }, { 165.0f, 4.5f, 9.0f },
            { 212.0f, 4.5f, 9.0f }, { 272.0f, 4.0f, 8.0f }, { 350.0f, 4.0f, 8.0f }, { 455.0f, 4.0f, 8.0f }, { 590.0f, 3.5f, 8.0f },
            { 950.0f, 3.5f, 7.0f }, { 1250.0f, 3.0f, 7.0f }, { 1700.0f, 2.5f, 6.0f } },
          { 310.0f, -3.0f, 0.9f }, { 780.0f, 3.0f, 1.1f }, 640.0f, 2500.0f, 4200.0f },
        // cellos: the air near 100 Hz, the wood at 170 and 196 Hz (the wolf sits between E and F sharp)
        { 75.0f,
          { { 100.0f, 8.0f, 11.0f }, { 138.0f, 2.5f, 13.0f }, { 170.0f, 9.0f, 15.0f }, { 196.0f, 9.0f, 15.0f }, { 262.0f, 5.0f, 10.0f },
            { 335.0f, 5.0f, 10.0f }, { 430.0f, 4.0f, 9.0f }, { 560.0f, 4.0f, 8.0f }, { 720.0f, 4.0f, 8.0f }, { 930.0f, 4.0f, 8.0f },
            { 1400.0f, 4.0f, 8.0f }, { 1800.0f, 3.0f, 7.0f }, { 2400.0f, 3.0f, 6.0f } },
          { 480.0f, -3.0f, 0.9f }, { 1200.0f, 3.5f, 1.1f }, 950.0f, 3400.0f, 5500.0f },
        // violas: a body that is small for its tuning, which gives the veiled tone
        { 171.0f,
          { { 228.0f, 8.0f, 13.0f }, { 332.0f, 3.0f, 15.0f }, { 376.0f, 8.0f, 16.0f }, { 449.0f, 9.0f, 16.0f }, { 570.0f, 5.0f, 10.0f },
            { 730.0f, 5.0f, 10.0f }, { 960.0f, 5.0f, 9.0f }, { 1240.0f, 4.0f, 8.0f }, { 1530.0f, 4.0f, 8.0f }, { 1900.0f, 4.0f, 8.0f },
            { 2350.0f, 4.0f, 8.0f }, { 2850.0f, 3.0f, 7.0f }, { 3500.0f, 3.0f, 6.0f } },
          { 850.0f, -2.5f, 0.9f }, { 2100.0f, 3.0f, 1.2f }, 1500.0f, 4500.0f, 7000.0f },
        // violins: air 278 Hz, wood 458 and 548 Hz, a strong middle around 1 kHz, the bridge hill at
        // 2.2 to 3.4 kHz, a steep fall over 4 kHz; no wide dip and no wide hill (see the top of the class)
        { 208.0f,
          { { 278.0f, 9.0f, 14.0f }, { 405.0f, 3.0f, 16.0f }, { 458.0f, 9.0f, 18.0f }, { 548.0f, 10.0f, 18.0f }, { 690.0f, 2.0f, 10.0f },
            { 880.0f, 4.5f, 10.0f }, { 1150.0f, 5.5f, 9.0f }, { 1480.0f, 2.0f, 8.0f }, { 1820.0f, 2.0f, 8.0f }, { 2250.0f, 4.0f, 8.0f },
            { 2800.0f, 5.0f, 8.0f }, { 3350.0f, 4.0f, 7.0f }, { 4100.0f, 2.0f, 6.0f } },
          { 1000.0f, 0.0f, 0.9f }, { 2500.0f, 0.0f, 1.2f }, 1800.0f, 4000.0f, 6500.0f },
    };

    // The second box of every family (see isFull).
    static constexpr Box kSecondBoxes[kFamilies] = {
        //SECOND
        // basses
        { 52.0f,
          { { 61.0f, 7.6f, 10.0f }, { 82.0f, 2.1f, 10.0f }, { 104.0f, 10.0f, 10.0f }, { 122.0f, 8.0f, 10.0f }, { 141.0f, 4.1f, 5.0f },
            { 178.0f, 4.0f, 5.0f }, { 284.0f, -3.3f, 5.0f }, { 318.0f, -3.7f, 5.5f }, { 444.0f, 2.1f, 5.0f }, { 787.0f, -2.3f, 5.0f },
            { 1110.0f, 3.7f, 5.0f }, { 1459.0f, 3.9f, 5.0f }, { 2046.0f, -2.8f, 6.5f } },
          { 389.0f, 0.0f, 0.9f }, { 1286.0f, 6.0f, 1.1f }, 640.0f, 2470.0f, 4790.0f },
        // cellos
        { 84.0f,
          { { 100.0f, 7.5f, 16.5f }, { 138.0f, 2.8f, 10.0f }, { 170.0f, 7.5f, 19.5f }, { 196.0f, 8.2f, 18.0f }, { 240.0f, -0.8f, 8.0f },
            { 317.0f, 4.4f, 5.0f }, { 354.0f, 5.6f, 5.0f }, { 464.0f, -2.2f, 11.0f }, { 520.0f, -2.3f, 5.0f }, { 719.0f, 3.0f, 7.0f },
            { 995.0f, -1.7f, 5.0f }, { 2125.0f, 3.1f, 5.0f }, { 2529.0f, 2.5f, 5.0f } },
          { 300.0f, -2.5f, 0.9f }, { 996.0f, 5.2f, 1.1f }, 950.0f, 4070.0f, 5370.0f },
        // violas
        { 192.0f,
          { { 228.0f, 9.6f, 10.0f }, { 332.0f, 6.1f, 10.0f }, { 376.0f, 9.1f, 10.0f }, { 449.0f, 10.0f, 10.0f }, { 562.0f, 4.5f, 5.0f },
            { 899.0f, -3.2f, 14.5f }, { 1513.0f, 3.2f, 6.5f }, { 1965.0f, 0.9f, 10.5f }, { 2504.0f, -1.1f, 10.0f }, { 2803.0f, 1.7f, 5.0f },
            { 3134.0f, 4.0f, 5.0f }, { 3890.0f, 1.7f, 5.0f }, { 4736.0f, -0.8f, 11.0f } },
          { 1132.0f, 0.0f, 0.9f }, { 2046.0f, 6.0f, 1.2f }, 1500.0f, 5510.0f, 8750.0f },
        // the bright violin: the same resonances, the middle held back by a wide dip, the top lifted by
        // a wide hill and let out farther
        { 208.0f,
          { { 278.0f, 9.0f, 14.0f }, { 405.0f, 3.0f, 16.0f }, { 458.0f, 9.0f, 18.0f }, { 548.0f, 10.0f, 18.0f }, { 690.0f, 5.0f, 10.0f },
            { 880.0f, 5.0f, 10.0f }, { 1150.0f, 4.0f, 9.0f }, { 1480.0f, 4.0f, 8.0f }, { 1820.0f, 5.0f, 8.0f }, { 2250.0f, 4.0f, 8.0f },
            { 2800.0f, 5.0f, 8.0f }, { 3350.0f, 4.0f, 7.0f }, { 4100.0f, 3.0f, 6.0f } },
          { 1000.0f, -4.0f, 0.9f }, { 2500.0f, 3.5f, 1.2f }, 1800.0f, 5200.0f, 8000.0f },
    };

    // how the lines of the small resonances are fed and heard (the signs keep what comes round
    // from adding up at the bottom), and the two high-passes in front of them
    static constexpr float kLineIn[kLines]  = { 1.0f, -1.0f, 1.0f, -1.0f };
    static constexpr float kLineOut[kLines] = { 1.0f, 1.0f, -1.0f, -1.0f };
    static constexpr float kFeedQ = 0.75f;

    // the notes each instrument plays (for the average of its box, see NoteLevels): basses E1 to C4,
    // cellos C2 to E5, violas C3 to C6, violins G3 to E7
    static constexpr int kRanges[kFamilies][2] = { { 28, 60 }, { 36, 76 }, { 48, 84 }, { 55, 100 } };

    static NoteLevels makeNoteLevels() noexcept
    {
        NoteLevels t {};
        constexpr int kPerOctave = 96, kGrid = kPerOctave * 10 + 1;      // 16 Hz to 16 kHz
        std::array<float, (size_t) kGrid> power[2];
        for (int box = 0; box < NoteLevels::kBoth; ++box)
        {
            const bool second = box >= kFamilies;
            const int  f = box % kFamilies;
            // the big resonances and the cuts on a fine grid first: each side, as power
            for (int side = 0; side < 2; ++side)
                for (int g = 0; g < kGrid; ++g)
                    power[side][(size_t) g] = std::pow (10.0f, 0.1f * sectionsDb (f, side, 0.0f, 0.0f, 16.0f * std::exp2 ((float) g / (float) kPerOctave), second ? 1.0f : 0.0f));
            const bool lines = isFull (f, second);
            // then every note: its overtones at a natural bow (a sawtooth, rounded off above twelve
            // times its pitch, see AcousticNote), each one through the box, and what the small
            // resonances make of each (they are too narrow for the grid: worked out where the
            // overtone stands)
            for (int i = 0; i < NoteLevels::kSize; ++i)
            {
                const float pitch  = (float) NoteLevels::kLowNote + (float) i / (float) NoteLevels::kPerSemitone;
                const float f0     = midiNoteToHz (pitch);
                const float corner = 12.5f * f0 * std::exp2 (0.025f * std::max (0.0f, 57.0f - pitch));
                double in = 0.0, out = 0.0, touchedOut = 0.0;
                for (int k = 1; k <= 80; ++k)
                {
                    const float hz = f0 * (float) k;
                    if (hz > 15000.0f) break;
                    const float roll  = 1.0f / (1.0f + (hz / corner) * (hz / corner));
                    const float tone  = roll * roll / (float) (k * k);
                    const float x     = clampf (std::log2 (hz / 16.0f) * (float) kPerOctave, 0.0f, (float) (kGrid - 1) - 0.001f);
                    const int   gi    = (int) x;
                    float gain = 0.0f;
                    for (int side = 0; side < 2; ++side)
                    {
                        const float big = power[side][(size_t) gi] + (power[side][(size_t) gi + 1] - power[side][(size_t) gi]) * (x - (float) gi);
                        // (nothing goes round far below feedHz; past the fortieth overtone they count as
                        // their average, which is 1)
                        const bool  goesRound = lines && hz > 0.3f * kWood[f].feedHz && k <= 40;
                        gain += 0.5f * big * (goesRound ? std::norm (woodGain (f, side, hz, (float) k)) : 1.0f);
                    }
                    in  += (double) tone;
                    out += (double) (tone * gain);
                    const float flute = 1.0f / (1.0f + (float) (k * k) * (1.0f / (AcousticStrings::kTouchedCorner * AcousticStrings::kTouchedCorner)));
                    touchedOut += (double) (flute * flute * gain / (float) (k * k));
                }
                t.bowed.db[box][i]   = (float) (10.0 * std::log10 (std::max (1.0e-9, out / std::max (1.0e-12, in))));
                t.touched.db[box][i] = (float) (10.0 * std::log10 (std::max (1.0e-9, touchedOut / std::max (1.0e-12, in))));
            }
            for (auto* table : { &t.bowed, &t.touched })
            {
                double sum = 0.0;
                int    notes = 0;
                for (int i = (kRanges[f][0] - NoteLevels::kLowNote) * NoteLevels::kPerSemitone; i <= (kRanges[f][1] - NoteLevels::kLowNote) * NoteLevels::kPerSemitone; ++i)
                {
                    sum += (double) table->db[box][i];
                    ++notes;
                }
                table->mean[box] = (float) (sum / (double) notes);
            }
        }
        return t;
    }

    // how far each resonance of a box sits off the book (fixed: the same boxes every time)
    static constexpr float kOwn[16] = { 0.62f, -0.81f, 0.17f, -0.44f, 0.93f, -0.29f, -0.68f, 0.38f,
                                        -0.12f, 0.77f, -0.95f, 0.51f, 0.05f, -0.57f, 0.84f, -0.33f };

    void tune (int family) noexcept
    {
        for (int side = 0; side < 2; ++side)
        {
            const auto sections = design (family, side, lastSize, lastMute, family == kViolins ? lastBright : lastLow, lastBody);
            for (int i = 0; i < kSections; ++i)
            {
                const auto& sec = sections[(size_t) i];
                auto& c = coeff[family][side][i];
                const float A = std::pow (10.0f, sec.gainDb / 40.0f);
                float g = std::tan (kPi * clampf (sec.hz, 10.0f, sr * 0.45f) / sr), k = 1.0f / sec.q;
                c.m0 = 1.0f; c.m1 = 0.0f; c.m2 = 0.0f;
                c.on = true;
                switch (sec.kind)
                {
                    case Kind::highpass:  c.m1 = -k; c.m2 = -1.0f; break;
                    case Kind::lowpass:   c.m0 = 0.0f; c.m2 = 1.0f; break;
                    case Kind::bell:      k = 1.0f / (sec.q * A); c.m1 = k * (A * A - 1.0f); c.on = std::abs (sec.gainDb) > 0.01f; break;
                    case Kind::highShelf: g *= std::sqrt (A); c.m0 = A * A; c.m1 = k * (1.0f - A) * A; c.m2 = 1.0f - A * A; c.on = std::abs (sec.gainDb) > 0.01f; break;
                }
                c.a1 = 1.0f / (1.0f + g * (g + k));
                c.a2 = g * c.a1;
                c.a3 = g * c.a2;
            }
        }
    }

    struct Coeff { float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, m0 = 1.0f, m1 = 0.0f, m2 = 0.0f; bool on = false; };
    struct State { float z1 = 0.0f, z2 = 0.0f; };

    /** The lines of one box (see Wood). They do not follow Size: a larger box has its small
        resonances elsewhere, but as many of them, and as strong. */
    struct WoodLines
    {
        void prepare (const Wood& w, int side, float sampleRate)
        {
            level  = w.level;
            direct = w.direct;
            const float perSample = sampleRate / 48000.0f;
            size_t size = 16;
            for (int k = 0; k < kLines; ++k) while ((float) size < w.lines[side][k] * perSample + 4.0f) size <<= 1;
            mask = size - 1;
            for (int k = 0; k < kLines; ++k)
            {
                buffer[k].assign (size, 0.0f);
                // (a line is as long in time at every sample rate: between two samples where it has to be)
                const float length = w.lines[side][k] * perSample;
                whole[k] = (size_t) length;
                part[k]  = length - (float) whole[k];
                // what a pass keeps of everything, and the low-pass that brings the ring at ringHz down
                // to w.ring (the same corner as in woodGain; its phase counts, it places the resonances)
                const float seconds = w.lines[side][k] / 48000.0f;
                keep[k] = std::pow (10.0f, -3.0f * seconds / w.ringLow);
                const float extra  = 60.0f * seconds * (1.0f / w.ring - 1.0f / w.ringLow);
                const float corner = w.ringHz / std::sqrt (std::max (1.0e-9f, std::pow (10.0f, 0.1f * extra) - 1.0f));
                const float g = std::tan (kPi * std::min (corner, sampleRate * 0.45f) / sampleRate);
                damp[k] = g / (1.0f + g);
            }
            const float g = std::tan (kPi * w.feedHz / sampleRate), k = 1.0f / kFeedQ;
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
            feedK = k;
            reset();
        }

        void reset() noexcept
        {
            for (auto& b : buffer) std::fill (b.begin(), b.end(), 0.0f);
            for (auto& v : low) v = 0.0f;
            for (auto& f : feed) f = {};
            at = 0;
        }

        /** Sends `over` (the notes without their fundamentals) round the lines, adds to x what
            comes back, and takes as much of `over` off the direct sound.
            amount: 1 as built, less for weaker resonances (the two stay as loud together). */
        void process (float* x, const float* over, int n, float amount) noexcept
        {
            const float wet  = level * amount;
            const float less = std::sqrt (std::max (0.0f, 1.0f - amount * amount * (1.0f - direct * direct))) - 1.0f;
            for (int j = 0; j < n; ++j)
            {
                // only what lies above the big resonances goes round
                float in = over[j];
                for (auto& f : feed)
                {
                    const float v3 = in - f.z2, v1 = a1 * f.z1 + a2 * v3, v2 = f.z2 + a2 * f.z1 + a3 * v3;
                    f.z1 = 2.0f * v1 - f.z1;
                    f.z2 = 2.0f * v2 - f.z2;
                    in = in - feedK * v1 - v2;
                }
                float out[kLines], back[kLines], sum = 0.0f;
                for (int k = 0; k < kLines; ++k)
                {
                    const size_t from = (at - whole[k]) & mask;
                    out[k] = buffer[k][from] + part[k] * (buffer[k][(from - 1) & mask] - buffer[k][from]);
                    const float v = (out[k] * keep[k] - low[k]) * damp[k];
                    back[k] = v + low[k];
                    low[k]  = back[k] + v;
                    sum += back[k];
                }
                sum *= 2.0f / (float) kLines;
                for (int k = 0; k < kLines; ++k) buffer[k][at] = back[k] - sum + kLineIn[k] * in;
                at = (at + 1) & mask;
                x[j] += less * in + wet * (kLineOut[0] * out[0] + kLineOut[1] * out[1] + kLineOut[2] * out[2] + kLineOut[3] * out[3]);
            }
            // (lines that ring out must end at nothing)
            for (auto& v : low) if (std::abs (v) < 1.0e-15f) v = 0.0f;
            for (auto& f : feed) { if (std::abs (f.z1) < 1.0e-15f) f.z1 = 0.0f; if (std::abs (f.z2) < 1.0e-15f) f.z2 = 0.0f; }
        }

        std::vector<float> buffer[kLines];
        size_t mask = 0, at = 0, whole[kLines] = { 1, 1, 1, 1 };
        float  part[kLines] = { 0.0f, 0.0f, 0.0f, 0.0f }, keep[kLines] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float  damp[kLines] = { 1.0f, 1.0f, 1.0f, 1.0f }, low[kLines] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float  a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, feedK = 1.0f, level = 0.0f, direct = 1.0f;
        State  feed[2];
    };

    /** The open strings of one instrument that ring along (see the top of the class): a line
        per string, as long as one wave of it. */
    struct OpenStrings
    {
        static constexpr int kStrings = AcousticStrings::kStrings;

        void prepare (int whichFamily, float sampleRate)
        {
            family = whichFamily;
            sr = sampleRate;
            // (the longest line: the thickest string, tuned half a semitone down)
            size_t size = 16;
            while ((float) size < sr / midiNoteToHz (AcousticStrings::kOpen[family][0] - 0.5f) + 8.0f) size <<= 1;
            mask = size - 1;
            for (auto& b : buffer) b.assign (size, 0.0f);
            balanceA = 1.0f - std::exp (-(float) kControlBlock / (0.05f * sr));
            lastFine = lastCore = lastMute = 1.0e9f;
            reset();
        }

        void reset() noexcept
        {
            for (auto& b : buffer) std::fill (b.begin(), b.end(), 0.0f);
            for (auto& v : low) v = 0.0f;
            at = 0;
            balance = 0.5f; gainL = gainR = 1.0f;
        }

        /** Tunes the strings and says how long they ring. */
        void set (float fine, float core, float mute) noexcept
        {
            if (fine == lastFine && core == lastCore && mute == lastMute) return;
            lastFine = fine; lastCore = core; lastMute = mute;
            for (int k = 0; k < kStrings; ++k)
            {
                const float hz      = midiNoteToHz (AcousticStrings::kOpen[family][k] + fine);
                const float seconds = kRingSeconds[family] * (1.15f - 0.1f * (float) k)
                                    * AcousticStrings::byCore (core, 0.6f, 1.0f, 1.8f) * (1.0f - 0.5f * clampf (mute, 0.0f, 1.0f));
                // What a pass keeps at the string's own pitch, and the low-pass that takes so much
                // more at the top that the ring there is a third as long.
                const float pass   = std::pow (10.0f, -3.0f / (hz * seconds));
                const float more   = std::min (4.0f, std::pow (10.0f, 12.0f / (hz * seconds)));       // (a pass at the top against one at the bottom, as power)
                const float topHz  = std::max (kRingTopHz[family], 3.0f * hz);
                const float corner = std::min (std::sqrt ((topHz * topHz - more * hz * hz) / (more - 1.0f)), 0.45f * sr);
                const float g = std::tan (kPi * corner / sr), w = kTwoPi * hz / sr, t = std::tan (0.5f * w) / g;
                damp[k] = g / (1.0f + g);
                keep[k] = std::min (0.99995f, pass * std::sqrt (1.0f + t * t));
                // (the line is one wave of the string long, less what the low-pass holds the wave back)
                const float length = sr / hz - std::atan (t) / w;
                whole[k] = (size_t) length;
                part[k]  = length - (float) whole[k];
                // (a held note on the string's own pitch comes round 1 / (1 - pass) times as strong
                // as it went in: this brings that to kRingLevel)
                out[k] = kRingLevel[family] * (1.0f - pass) / pass;
            }
        }

        /** Writes into `ring` what the strings give back for the n samples of the bus l / r.
            Returns the loudest sample of it (before `amount`, which is 1 as built). */
        float process (const float* l, const float* r, float* ring, int n, float amount) noexcept
        {
            float loudest = 0.0f, powerL = 0.0f, powerR = 0.0f;
            for (int j = 0; j < n; ++j)
            {
                const float in = 0.5f * (l[j] + r[j]);
                powerL += l[j] * l[j];
                powerR += r[j] * r[j];
                float sum = 0.0f;
                for (int k = 0; k < kStrings; ++k)
                {
                    const size_t from = (at - whole[k]) & mask;
                    const float back = buffer[k][from] + part[k] * (buffer[k][(from - 1) & mask] - buffer[k][from]);
                    const float v = (back * keep[k] - low[k]) * damp[k];
                    const float y = v + low[k];
                    low[k] = y + v;
                    buffer[k][at] = in + y;
                    sum += out[k] * y;
                }
                at = (at + 1) & mask;
                ring[j] = sum * amount;
                loudest = std::max (loudest, std::abs (sum));
            }
            for (auto& v : low) if (std::abs (v) < 1.0e-15f) v = 0.0f;
            // The ring comes from where the notes sit that feed it (and stays there when they stop).
            if (powerL + powerR > 1.0e-12f)
            {
                balance += (powerL / (powerL + powerR) - balance) * balanceA;
                gainL = std::sqrt (2.0f * balance);
                gainR = std::sqrt (2.0f * (1.0f - balance));
            }
            return loudest;
        }

        std::vector<float> buffer[kStrings];
        size_t mask = 0, at = 0, whole[kStrings] = { 1, 1, 1, 1 };
        float  part[kStrings] = { 0.0f, 0.0f, 0.0f, 0.0f }, keep[kStrings] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float  damp[kStrings] = { 1.0f, 1.0f, 1.0f, 1.0f }, low[kStrings] = { 0.0f, 0.0f, 0.0f, 0.0f }, out[kStrings] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float  sr = 48000.0f, balance = 0.5f, balanceA = 1.0f, gainL = 1.0f, gainR = 1.0f;
        float  lastFine = 1.0e9f, lastCore = 1.0e9f, lastMute = 1.0e9f;
        int    family = 0;
    };

    Coeff coeff[kFamilies][2][kSections];
    State state[kFamilies][2][kSections];
    WoodLines wood[kFamilies][2];
    OpenStrings open[kFamilies];
    int   tail[kFamilies] = { 0, 0, 0, 0 }, tailBlocks = 2000, ringBlocks = 12000;
    bool  dirty[kFamilies] = { true, true, true, true };
    bool  goingRound = false, lowGoRound = false, ringingAlong = false;
    float sr = 48000.0f, lastSize = 1.0e9f, lastMute = 1.0e9f, lastBright = 1.0e9f, lastLow = 1.0e9f, lastBody = 1.0e9f;
};

//==============================================================================
/** The stage the players sit on: four single reflections between 11 and 43 ms, 14 to 20 dB
    down. Too early and too quiet to be heard as echoes or as a reverb; they are why a dry
    recording of a section still sounds like people sitting somewhere. One for all notes. */
class AcousticStage
{
public:
    void prepare (float sampleRate)
    {
        size_t size = 1;
        while ((float) size < sampleRate * 0.05f) size <<= 1;
        for (auto& b : buffer) b.assign (size, 0.0f);
        mask = size - 1;
        lowCut = 1.0f - std::exp (-kTwoPi * 22.0f / sampleRate);   // (basses reach 41 Hz: only what lies under them goes)
        const float ms[4] = { 0.011f, 0.019f, 0.031f, 0.043f };
        for (int i = 0; i < 4; ++i) tap[i] = (size_t) (sampleRate * ms[i]);
        at = 0;
    }

    void reset() noexcept { for (auto& b : buffer) std::fill (b.begin(), b.end(), 0.0f); for (auto& v : low) v = 0.0f; }

    void process (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            low[0] += lowCut * (l[i] - low[0]);   l[i] -= low[0];
            low[1] += lowCut * (r[i] - low[1]);   r[i] -= low[1];
            buffer[0][at] = l[i];
            buffer[1][at] = r[i];
            // the floor in front (11 ms, 19 ms), then the side walls, crossed over (31 ms, 43 ms)
            l[i] += 0.2f   * buffer[0][(at - tap[0]) & mask] + 0.126f * buffer[1][(at - tap[2]) & mask];
            r[i] += 0.158f * buffer[1][(at - tap[1]) & mask] + 0.1f   * buffer[0][(at - tap[3]) & mask];
            at = (at + 1) & mask;
        }
        for (auto& v : low) if (std::abs (v) < 1.0e-15f) v = 0.0f;
    }

private:
    std::vector<float> buffer[2];
    size_t mask = 0, at = 0, tap[4] = { 0, 0, 0, 0 };
    float lowCut = 0.0f, low[2] = { 0.0f, 0.0f };
};

//==============================================================================
/** The bow arm of a passage: what one short stroke hands on to the next. Strokes go down and up in
    turn, each begins on the hair where the last one ended, and after a rest a new phrase begins
    down-bow again. Notes that begin together (a chord) are one stroke. There is one of these for
    the whole engine, and every instrument has its own arm in it: the cellos do not turn their bows
    because the violins do. */
class AcousticBowing
{
public:
    static constexpr int kChairs = 6, kFamilies = AcousticBus::kFamilies;

    struct Stroke
    {
        bool  up = false;             // up-bow (from the tip toward the frog)
        float from[kChairs] = {};     // where each chair's bow begins on the hair, 0 frog .. 1 tip
        float gap = 10.0f;            // seconds since the stroke before it began
    };

    void reset() noexcept { for (auto& a : arms) a = {}; }

    /** Time goes by (once per control block, before the notes are played). */
    void advance (float seconds) noexcept { for (auto& a : arms) a.since = std::min (10.0f, a.since + seconds); }

    /** A note begins a stroke. home: the part of the hair this kind of stroke likes best.
        travel: how much of the hair it takes. */
    const Stroke& begin (int family, float home, float travel) noexcept
    {
        auto& a = arms[(size_t) std::clamp (family, 0, kFamilies - 1)];
        if (a.since > kTogether)
        {
            const bool rested = a.since > kRest;
            a.stroke.gap = a.since;
            a.stroke.up = ! rested && ! a.stroke.up;
            for (int i = 0; i < kChairs; ++i)
            {
                // (an arm that has wandered off finds its way back over a few strokes)
                a.stroke.from[i] = rested ? home : a.next[i] + 0.3f * (home - a.next[i]);
                a.next[i] = clampf (a.stroke.from[i] + (a.stroke.up ? -travel : travel), 0.02f, 0.98f);
            }
            a.since = 0.0f;
        }
        return a.stroke;
    }

private:
    static constexpr float kTogether = 0.025f, kRest = 0.9f;      // seconds
    struct Arm { Stroke stroke; float next[kChairs] = {}; float since = 10.0f; };
    Arm arms[kFamilies];
};

//==============================================================================
/** One note of the Acoustic engine: up to six players on the same pitch (see the top of the file).

    Every player has a BOW THAT TRAVELS: a place on the hair (0 at the frog, 1 at the tip), a
    direction and a speed. A stroke ends where the hair ends, and what the bow does on its way is
    heard: firm and bright at the frog, thinner toward the tip, faster and harder when the note
    swells, a small rise into every turn and a tremble after it. The bow's noise has a grain of
    its own: it swells and fades as the hair passes, and follows what the bow does. Movement and
    Texture (AcousticParams) say how much of that is heard: at nothing the bow only turns, and
    its noise is an even hiss.

    THE STRINGS. On Even strings (AcousticStringSet) every note has the same ideal string. With
    a core chosen, every player has the note on one of the instrument's four strings
    (AcousticStrings): the thick ones are darker and the thin ones brighter, a string goes darker
    and rings shorter the higher up it is stopped, and the first note on the next string is open
    and bright again. In a section everyone crosses to the next string at their own place, so its
    colour changes gradually; one player has a clear crossing. The lowest note of an instrument is
    its open bottom string: bright, long to ring, and with little vibrato, as no finger is on it.
    What the strings are made of (gut, a synthetic fibre or steel) colours all of it.

    ONE PLAYER ALONE can be a soloist (Solo), who shapes a held note where a desk player holds
    it: the note blooms over its first second and eases into every turn of the bow, the vibrato
    is deeper in the middle of a stroke and never keeps its speed for long, the first bow of a
    note is saved, and the turns are joined up. Two players have half of these habits, three a
    quarter, a desk of four none.
    A soloist also has only one bow and one left hand, so a note that follows another one goes on
    from it (goOnFrom): the same person, whose vibrato goes on, and a new finger under the same
    bow. The bow turns with the note where its hair ends, on an accent, or when the same pitch
    comes again. Nothing slides from note to note there: that is what the ornaments are for.
    (Where the players read the notes, the finger does slide under a slur: AcousticReading.h.)

    THE SHORT STROKES (staccato, spiccato, plucks, tremolo, the wood of the bow, and the start of a
    marcato) have strings, boxes and a stage of their own: see AcousticStrokes.h for what a hand does to a
    string, and planFor and renderStrokes for who does it when. From four players on every player has
    another one beside them who does the same a moment later: a desk of four sounds like eight.

    TREMOLO: the bow goes to and fro on a few centimetres of hair, some 10 to 13 times a second, and dies
    away into every turn. Every player has a speed of their own and no two strokes are alike, so the
    players of a note are never in step: one player shakes, a section shimmers.

    HARMONICS: the finger touches the string where it would divide it, and does not press. What is
    left is a flute of a tone, two or three overtones deep, with the air of the bow around it; it
    takes 80 ms to speak and hardly has a vibrato. It sounds where the key is. As a player finds it
    an octave or more above the open string, a larger instrument takes the note than would stop it there.

    COL LEGNO: the wood of the bow strikes the string and jumps off. What is heard is above all the string,
    short and round; the tick of the wood comes with it, and a section never lands together.

    THE ORNAMENTS (AcousticFrill) are fingers or bows, and every player's own. A scoop, a slide, a grace
    note and a trill move the finger under a bow that goes on as if nothing were (see ornament): no new
    start, no gap. A fall begins when the key is let go: the finger slides off the note while the bow
    lets it fade. A swell and a fortepiano are the bow's (see growth): its pressure goes with its
    loudness, so the tone opens as the note grows. */
class AcousticNote
{
public:
    static constexpr int kMaxPlayers = 6;
    static constexpr int kFamilies   = AcousticBus::kFamilies;

    void prepare (float sampleRate, int index) noexcept
    {
        sr = sampleRate;
        const float controlRate = sr / (float) kControlBlock;
        rng.setSeed (0xB0D1E5u * (uint32_t) (index + 5) ^ 0x3C6EF372u);
        rng2.setSeed (0x7A11B0u * (uint32_t) (index + 3) ^ 0x51ED270Bu);
        rng3.setSeed (0x6A09E7u * (uint32_t) (index + 7) ^ 0x1F83D9ABu);
        rng4.setSeed (0x3C6EF3u * (uint32_t) (index + 9) ^ 0x9B05688Cu);
        rng5.setSeed (0xA54FF5u * (uint32_t) (index + 13) ^ 0x5BE0CD19u);
        rng6.setSeed (0x510E52u * (uint32_t) (index + 17) ^ 0xCBBB9D5Du);
        rng7.setSeed (0x428A2Fu * (uint32_t) (index + 19) ^ 0x71374491u);
        rng8.setSeed (0x9E3779B9u * (uint32_t) (index + 23) ^ 0x2545F491u);
        rng9.setSeed (0x5BE0CDu * (uint32_t) (index + 29) ^ 0x1F83D9ABu);
        rng10.setSeed (0x9B05688u * (uint32_t) (index + 31) ^ 0x510E527Fu);
        rng11.setSeed (0x1F83D9u * (uint32_t) (index + 37) ^ 0xA54FF53Au);
        for (int i = 0; i < kMaxPlayers; ++i) bowed[(size_t) (i / 4)].setSeed (i % 4, 0x71374491u * (unsigned) (index * kMaxPlayers + i + 41));
        // the strings of the short strokes: each way of each holds one wave of the lowest note there is (16 Hz);
        // and what the player beside each player is still to play
        size_t size = 64, besideSize = 64;
        while ((float) size < sr / 16.0f + 8.0f) size <<= 1;
        while ((float) besideSize < sr * 0.042f) besideSize <<= 1;
        strings.assign (size * (size_t) (StrokeString::kWays * kMaxPlayers), 0.0f);
        beside.assign (besideSize * (size_t) kMaxPlayers, 0.0f);
        besideMask = besideSize - 1;
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            auto& s = players[(size_t) i];
            s.wire.attach (strings.data() + size * (size_t) (StrokeString::kWays * i), size);
            s.hand.prepare (sr);
            s.beside = beside.data() + besideSize * (size_t) i;
        }
        for (int i = 0; i < kMaxPlayers; ++i)
            players[(size_t) i].drift.prepare (controlRate, (0x9E3779B9u * (uint32_t) (index * kMaxPlayers + i + 11)) | 1u, 1.3f + 0.4f * (float) i);
        // (white noise is spread over everything up to half the sample rate: this keeps the hiss the same at any rate)
        rateTrim = std::sqrt (sr / 48000.0f);
        loudFall = std::exp (-1.0f / (0.02f * controlRate));
        (void) meeting();
        rates = {};
        section.prepare (sr, index);
        hardReset();
    }

    void hardReset() noexcept
    {
        for (auto& s : players)
        {
            s.lp1 = s.lp2 = 0.0f; s.amp = 0.0f; s.onset = 0.0f; s.a = 0.0f; s.present = 0.0f;
            for (auto& w : s.wanderPitch) w = 0.0f;
            for (auto& w : s.wanderLevel) w = 0.0f;
            for (auto& w : s.jitter)      w = 0.0f;
            for (auto& w : s.grain)       w = 0.0f;
            s.surface = s.surfNow = s.surfHold = 0.0f; s.cycle = 1.0f; s.biteLeft = 0; s.tremble = 0.0f; s.leadHeld = 0.0f;
            s.vibLife[0] = s.vibLife[1] = 0.0f; s.easeHeld = 0.0f;
            s.shape = 1.0f;
            s.trill = 0.0f;
        }
        for (auto& b : noiseBand) b.reset();
        noiseNow[0] = noiseNow[1] = 0.0f;
        for (auto& z : overZ) z = 0.0f;
        quietStrings();
        section.reset();
        chair = -1;
        joined = Joined::no;
        for (auto& v : deskLast) v = 0.0f;
        for (auto& v : deskFade) v = 0.0f;
        lastLevel = 0.0f;
        loud = contact = 0.0f;
        alone = 0.0f;
        ringNow = 1.0f;
        lastOut[0] = lastOut[1] = fade[0] = fade[1] = 0.0f;
        how = frill = 0;
        sinceUp = -1.0f;
        grown = 0.0f;
        led = {};
        done = false;
        live = 0;
        block = 0;
        store.left = 0;
        sits = false;
    }

    /** A note starts. fresh = the voice was silent (not a new stroke on a note that still sounds). */
    void start (bool isFresh) noexcept
    {
        if (isFresh) hardReset();
        // Sharp and flat take turns along the desk, and which comes first changes from note to
        // note: the group stays centred on the pitch however few play.
        const float first = rng.nextBipolar() < 0.0f ? -1.0f : 1.0f;
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            auto& s = players[(size_t) i];
            if (isFresh)
            {
                s.phase    = rng.nextUnipolar();
                s.vibPhase = rng.nextUnipolar();
                s.drift.randomiseStart();
            }
            // What makes this player a person on this note (what the numbers mean is worked
            // out in render, where Human and the instrument are known).
            s.tuning     = ((i & 1) ? -first : first) * (0.4f + 0.6f * rng.nextUnipolar());
            s.vibRate    = rng.nextBipolar();
            s.vibDepth   = rng.nextBipolar();
            s.vibDelay   = rng.nextBipolar();
            s.entry      = rng.nextUnipolar();
            s.levelDb    = rng.nextBipolar() * 1.5f;
            s.bowOff     = rng.nextBipolar();
            s.posOff     = rng.nextBipolar();
            // most strokes catch a little under the note, one in five a little over it (two draws, so two
            // statements: within one, every compiler may take them in an order of its own)
            const float missedBy = 5.0f + 10.0f * rng.nextUnipolar();
            s.startCents = rng.nextUnipolar() < 0.8f ? missedBy : -missedBy;
            s.pace       = rng.nextBipolar();      // a quick bow or a slow one
            s.tilt = s.skew = s.hold = s.box = 0.0f;      // (a person only where the note is read: readAnew)
            s.starting   = 1.0f;
            // (what a soloist makes of the note, see render: how long its bloom takes and how deep
            // it is. Drawn from a generator of their own, as the bows are.)
            s.bloomIn     = 0.5f + 0.5f * rng4.nextUnipolar();
            s.bloomDb     = 1.5f + 0.5f * rng4.nextUnipolar();
            s.firstStroke = true;
            s.sinceStroke = 0.0f;
        }

        // The bows. Three notes in four begin down-bow near the frog, the rest up-bow near the tip.
        // The players of one note go the same way, as a section does, each from a slightly
        // different place on the hair. (These draws have a generator of their own: the players
        // themselves stay who they were before the bows travelled.)
        const bool down = rng2.nextUnipolar() < 0.75f;
        notePace = rng2.nextUnipolar();
        for (auto& s : players)
        {
            const float from = 0.02f + 0.13f * rng2.nextUnipolar();
            s.bowDir = down ? 1.0f : -1.0f;
            s.bowAt  = down ? from : 1.0f - from;
            s.bowEnd = strokeEnd (s.bowDir);
            nextTurn (s);
            s.turnAge = -1.0f;
            s.flipped = s.struck = false;
            s.tremble = 0.0f;
            s.biteLeft = 0;
            s.cycle = 1.0f;
            s.surface = s.surfHold = 0.0f;
            s.leadHeld = 0.0f;
        }
        section.start (isFresh);
        joined = Joined::no;                 // (until goOnFrom says otherwise)
        sinceTurn = 10.0f;
        seconds = 0.0f;
        bowContact = 1.0f;
        releaseLevel = 1.0f;
        wasReleased = false;
        isAgain = ! isFresh;
        done = false;
        block = 0;
    }

    /** How a note goes on from the one before it (see goOnFrom). */
    static constexpr float kSlideLate = 0.03f, kSlideLightFor = 0.035f, kSlideAgreed = 0.65f, kFingerLands = 0.009f;      // a slide of a section: how much later than the first another player may leave, how soon the bow is back, how many share the first one's fingering, and how fast a finger falls
    enum class Joined { no, slurred, turned };
    static constexpr int kOwnBands = 16, kOwnTurns = 8;     // (two of the bands of a player are looked after in every block: they move slowly)
    static constexpr int kStringAims = 4;                   // how many samples the finger and the bow of an Alive string stay where they are
    static constexpr std::array<float, kOwnBands> kOwnAt   { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 11.5f, 13.5f, 15.5f, 18.0f, 21.5f, 26.0f };
    static constexpr std::array<float, kOwnBands> kOwnWide { 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 1.4f, 1.4f, 1.4f, 2.2f, 3.2f, 4.2f };

    /** This note has just started, and the same players play it who played another one a moment ago: a soloist has
        one bow and one left hand. So they are the same people, their vibrato goes on, and the bow stands where it
        stood. A new finger under a bow that goes on is a slur: no new start. If the bow has come to the end of its
        hair, or the note is to be a new one (the same pitch again, an accent), the bow turns with the note.
        legato: they play legato (Legato), however many they are, and the players behind go on with them
        (SectionPlayers::goOnFrom). A desk follows the bow of its first player, as an orchestra bows together.
        Returns how it went. */
    Joined goOnFrom (const AcousticNote& before, bool wantsNewBow, bool legato = false) noexcept
    {
        const auto& first = before.players[0];
        const float hairLeft = first.bowDir > 0.0f ? first.bowEnd - first.bowAt : first.bowAt - first.bowEnd;
        joined = wantsNewBow || first.turnAge >= 0.0f || hairLeft < 0.18f ? Joined::turned : Joined::slurred;
        if (legato) section.goOnFrom (before.section);
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            auto& s = players[(size_t) i];
            const auto& o = before.players[(size_t) i];
            s.drift.goOnFrom (o.drift);
            if (o.strung) bowed[(size_t) (i / 4)].goOnFrom (i % 4, before.bowed[(size_t) (i / 4)], i % 4);
            s.strung = o.strung; s.halfPeriod = o.halfPeriod; s.bowRuns = o.bowRuns; s.pullWas = o.pullWas; s.placeMiddle = o.placeMiddle; s.thick1 = o.thick1; s.thick2 = o.thick2; s.airy = o.airy;
            s.aliveSlow[0] = o.aliveSlow[0]; s.aliveSlow[1] = o.aliveSlow[1]; s.ownBy = o.ownBy; s.ownSlow = o.ownSlow; s.ownFast = o.ownFast; s.ownSin = o.ownSin; s.ownCos = o.ownCos; s.ownGain = o.ownGain; s.tilts = o.tilts; s.fineBy = o.fineBy; s.aliveWay[0] = o.aliveWay[0]; s.aliveWay[1] = o.aliveWay[1];
            s.tuning = o.tuning; s.levelDb = o.levelDb; s.bowOff = o.bowOff; s.posOff = o.posOff; s.pace = o.pace;
            s.tilt = o.tilt; s.skew = o.skew; s.hold = o.hold; s.sway = o.sway; s.swayHz = o.swayHz; s.box = o.box;
            s.vibRate = o.vibRate; s.vibDepth = o.vibDepth; s.vibDelay = o.vibDelay; s.vibPhase = o.vibPhase;
            for (int k = 0; k < 2; ++k) { s.vibLife[k] = o.vibLife[k]; s.grain[k] = o.grain[k]; }
            for (int k = 0; k < 3; ++k) { s.wanderPitch[k] = o.wanderPitch[k]; s.wanderLevel[k] = o.wanderLevel[k]; }
            s.bowAt  = o.bowAt;
            s.bowDir = o.bowDir;
            s.bowEnd = o.bowEnd;
            if (joined == Joined::slurred)
            {
                s.starting = 0.0f;
                s.struck = true;
                s.firstStroke = o.firstStroke; s.sinceStroke = o.sinceStroke; s.easeHeld = o.easeHeld;
                s.tremble = o.tremble; s.tremPhase = o.tremPhase; s.tremHz = o.tremHz;
            }
            else
            {
                // (in the middle of a turn the bow may have set off the other way already)
                if (o.turnAge < 0.0f || ! o.flipped) { s.bowDir = -o.bowDir; s.bowEnd = strokeEnd (s.bowDir); }
                s.starting = 0.6f;
                s.firstStroke = false;
            }
        }
        notePace  = before.notePace;
        sinceTurn = before.sinceTurn;
        contact   = before.contact;
        loud      = before.loud;
        return joined;
    }

    /** How far a held note is played ahead of the engine, at the most: four control blocks at once (see render). And
        for how many seconds after it has begun, and after its key has gone up, it is two. */
    static constexpr int   kSpan  = 4 * kControlBlock;
    static constexpr float kQuick = 0.1f;

    /** Adds n (<= kControlBlock) samples into the bus of the note's instrument.
        pitchIn: fractional MIDI note with the note's bend, without any vibrato (each player has their own).
        level: the note's volume envelope now (the bow's speed; the ramp from the last call is made here).
        A note that starts itself (startsItself) wants one without an attack.
        brightHz: where the Cutoff knob, the filter envelope, velocity and the note's own modulation
        have the filter: here it is how bright the bow may get.
        released: the key is up, so the bow has left the string and the note rings out.

        What a bow does on a held note moves slowly: where it is on its hair, how it presses, where the hand's vibrato
        is. All of that is worked out once for four control blocks (kSpan samples), which are played into a store of the
        note's own and handed out from there; what is left of them comes first the next time. Where more happens it is
        two blocks: in the first kQuick seconds of a note, as long after its key has gone up (the bow leaves the string),
        and all along a note whose pitch has an ornament. So a held note hears what it is told (its pitch, its level, the key going
        up) up to three control blocks later than a short one. Chance is still drawn once per control block and in the
        same order (see play), so a note is the same take of itself as when every block was worked out alone. The short
        strokes, a marcato and the bowed string (Alive) are worked out block by block as ever: they have things in them
        that are over within a few thousandths of a second. */
    void render (const AcousticParams& p, float pitchIn, float level, float brightHz, float velocity01,
                 float pressure, float timbre, bool released, float gainL, float gainR, AcousticBus& bus, StrokeBus& strokes, SectionBus& desks, int n) noexcept
    {
        upFor = released ? std::min (upFor + n, 1 << 24) : 0;
        int at = 0;
        if (store.left > 0)
        {
            at = std::min (n, store.left);
            pour (bus, desks, 0, at);
            if (at == n)
            {
                // (a soloist who sits on a chair of the stage keeps it, see SectionChairs)
                if (sits && ! released && p.chairs != nullptr) p.chairs->stay (chair);
                return;
            }
        }
        const int  way   = block == 0 ? p.articulation : how;
        const bool ahead = p.alive <= 0.0f && ! hasItsString (way) && way != (int) AcousticArticulation::marcato;
        if (ahead)
        {
            // (an ornament of the pitch moves all along: a swell and a fortepiano are shapes of the level, and slow)
            const bool moves = frill != 0 && frill != (int) AcousticFrill::swell && frill != (int) AcousticFrill::fortepiano;
            const bool quick = block == 0 || seconds < kQuick || (released && (float) upFor < kQuick * sr) || moves;
            play (p, pitchIn, level, brightHz, velocity01, pressure, timbre, released, gainL, gainR, bus, strokes, desks, quick ? 2 * kControlBlock : kSpan, &store);
            if (store.left > 0) pour (bus, desks, at, n - at);
        }
        else if (at == 0) play (p, pitchIn, level, brightHz, velocity01, pressure, timbre, released, gainL, gainR, bus, strokes, desks, n, nullptr);
        else
        {
            // (the block began with what was left in the store: the rest of it is played apart and put behind that)
            AcousticBus b; StrokeBus s; SectionBus d;
            b.begin(); s.begin(); d.begin();
            play (p, pitchIn, level, brightHz, velocity01, pressure, timbre, released, gainL, gainR, b, s, d, n - at, nullptr);
            for (int f = 0; f < AcousticBus::kFamilies; ++f)
            {
                if (b.used[f])
                {
                    bus.open (f);
                    for (int k = 0; k < n - at; ++k)
                    {
                        bus.l[f][at + k] += b.l[f][k];         bus.r[f][at + k] += b.r[f][k];
                        bus.overL[f][at + k] += b.overL[f][k]; bus.overR[f][at + k] += b.overR[f][k];
                    }
                }
                if (s.used[f])
                {
                    strokes.open (f);
                    for (int k = 0; k < n - at; ++k)
                    {
                        strokes.l[f][at + k] += s.l[f][k];       strokes.r[f][at + k] += s.r[f][k];
                        strokes.airL[f][at + k] += s.airL[f][k]; strokes.airR[f][at + k] += s.airR[f][k];
                    }
                }
                if (d.used[f])
                {
                    desks.open (f);
                    for (int k = 0; k < n - at; ++k)
                        for (int i = 0; i < SectionBus::kDesks; ++i) desks.x[f][at + k][i] += d.x[f][k][i];
                }
            }
        }
    }

private:
    /** What a held note has played ahead (see render): for the two instruments that may share it, what goes into
        their buses and to their desks, and what was heard in every sample (the note's own sound, and what of it
        came from every desk), for a stroke that takes the string over in the middle of it. */
    struct Ahead
    {
        float l[2][kSpan], r[2][kSpan], overL[2][kSpan], overR[2][kSpan];
        float desk[2][kSpan][SectionBus::kDesks];
        float out[kSpan][2];
        int   lower = 0, at = 0, left = 0;
        bool  to[2] = { false, false }, over[2] = { false, false }, desks[2] = { false, false };
    };

    /** Hands n samples of what was played ahead to the engine, from the place k on in its block. */
    void pour (AcousticBus& bus, SectionBus& desks, int k, int n) noexcept
    {
        const int from = store.at;
        const auto add = [n] (float* to, const float* what) noexcept
        {
            int j = 0;
            for (; j + Four::kSize <= n; j += Four::kSize) (Four::from (to + j) + Four::from (what + j)).to (to + j);
            for (; j < n; ++j) to[j] += what[j];
        };
        for (int f = 0; f < 2; ++f)
        {
            const int family = store.lower + f;
            if (store.to[f])
            {
                bus.open (family);
                add (bus.l[family] + k, store.l[f] + from);
                add (bus.r[family] + k, store.r[f] + from);
                if (store.over[f])
                {
                    add (bus.overL[family] + k, store.overL[f] + from);
                    add (bus.overR[family] + k, store.overR[f] + from);
                }
            }
            if (store.desks[f])
            {
                desks.open (family);
                for (int j = 0; j < n; ++j)
                    (Four::from (desks.x[family][k + j]) + Four::from (store.desk[f][from + j])).to (desks.x[family][k + j]);
            }
        }
        // (what was heard last: a stroke that takes the string over lets it fade from there)
        const int last = from + n - 1;
        lastOut[0] = store.out[last][0]; lastOut[1] = store.out[last][1];
        if (store.desks[0] || store.desks[1])
            for (int d = 0; d < SectionBus::kDesks; ++d)
                deskLast[d] = (store.desks[0] ? store.desk[0][last][d] : 0.0f) + (store.desks[1] ? store.desk[1][last][d] : 0.0f);
        store.at += n; store.left -= n;
    }

    /** Works n samples of the note out and adds them into the buses, or, where ahead is given, puts them into that
        store (n is two or four control blocks then, all at once, with the chance of each). */
    void play (const AcousticParams& p, float pitchIn, float level, float brightHz, float velocity01,
               float pressure, float timbre, bool released, float gainL, float gainR, AcousticBus& bus, StrokeBus& strokes, SectionBus& desks, int n, Ahead* ahead) noexcept
    {
        const float dt = (float) n / sr;
        seconds += dt;
        const bool first = block == 0;
        const int  ownTurn = block % kOwnTurns;
        ++block;
        if (n != rates.n) rates.set (n, dt);
        // Several control blocks at once: chance is drawn for each of them as ever, at the pace of one block (odds), and
        // everything else is worked out once for all of them.
        const int   blocks  = ahead != nullptr && n > kControlBlock ? n / kControlBlock : 1;
        const bool  several = blocks > 1;
        const int   oddsN   = several ? kControlBlock : n;
        const float oddsDt  = several ? dt / (float) blocks : dt;
        if (several && chance.n != oddsN) chance.set (oddsN, oddsDt);
        Rates& odds = several ? chance : rates;

        // How the note is played is settled when it starts, and so is its ornament.
        const int before = how;
        if (first)
        {
            how      = p.articulation;
            frill    = frillFor (how, p.frill);
            frillFar = clampf (p.frillAmount, 0.0f, 1.0f);
            fallWaits = clampf (p.fallAfter, 0.0f, 1.0f);
            frillQuick = std::exp2 (2.0f * clampf (p.frillSpeed, 0.0f, 1.0f) - 1.0f);       // (1 at the middle: nothing changes there)
            frillTakes = 1.0f / frillQuick;
            sinceUp  = -1.0f;
            grown    = 0.0f;
            led      = {};
            if (p.tuned >= 0.0f) readAnew (p);
        }
        const bool brief    = isShortStroke (how);
        const bool byItself = startsItself (how, frill);
        const bool trembles = how == (int) AcousticArticulation::tremolo, touched = how == (int) AcousticArticulation::harmonics;
        const bool bites    = how == (int) AcousticArticulation::marcato;          // (its start is a short stroke, see renderStrokes)
        const bool startsHard = byItself && ! bites;                               // (of the held notes only a fortepiano)
        if (done) return;                              // (a short note is over, though its key may still be down)
        letGo = released;
        if (p.alive > 0.0f)
        {
            // (a bow that eases off or leaves the string: the top of the note goes first)
            const float now = level * (gainL + gainR);
            fellTop = std::max (now, first ? now : fellTop * std::exp (-dt / kAliveFallKept));
            const float fell = std::min (24.0f, 20.0f * std::log10 (std::max (1.0e-6f, fellTop) / std::max (1.0e-6f, now)));
            fellBy += (std::max (0.0f, fell - kAliveFallFrom) - fellBy) * (first ? 1.0f : 1.0f - std::exp (-dt / 0.01f));
        }
        if (brief) released = false;                   // (a stroke that has begun is finished, whatever the key does)
        if (released && frill == (int) AcousticFrill::fall)
        {
            // (a fall: the bow stays on the string while the finger slides away, and the note is gone when
            // it has arrived. So for all that follows the key is still down, at the level the note had)
            if (sinceUp < 0.0f) { sinceUp = 0.0f; fallsFrom = first ? level : lastLevel; }
            else                sinceUp += dt;
            if (sinceUp > fallTime()) { done = true; return; }
            level    = fallsFrom;
            released = false;
        }
        // (how loud the bow plays the note is one thing, how far a swell or a fortepiano has got another)
        const float levelIn = level;
        if (frill == (int) AcousticFrill::swell || frill == (int) AcousticFrill::fortepiano)
        {
            if (! released) grown = growth (seconds);
            level *= dbToGain (grown);
        }
        const float grownBy = grown * (1.0f / 6.0206f);        // (in doublings of loudness)

        const float human = clampf (p.human, 0.0f, 1.0f) * 2.0f;     // 1 at the usual 50 %
        const float apart = std::min (1.0f, human);
        // The quality mode only ever takes players away, never what makes each one a person.
        // (With Human at nothing they would all play the very same thing: then one player does.)
        const int wanted = std::clamp (std::min (p.players, p.quality <= 0 ? 3 : p.quality == 1 ? 4 : kMaxPlayers), 1, kMaxPlayers);
        const int count  = human > 0.0f ? wanted : 1;

        // Movement and Texture: 1 at the usual 50 %, 2 at the top, where every depth is doubled.
        // (What only fades in below 50 % and does not double goes by moved and texed.)
        const float move = clampf (p.movement, 0.0f, 1.0f) * 2.0f, moved = std::min (1.0f, move);
        const float tex  = clampf (p.texture,  0.0f, 1.0f) * 2.0f, texed = std::min (1.0f, tex);
        const bool shaped    = (p.parts & AcousticPart::stroke)   != 0 && move > 0.0f;
        const bool turning   = (p.parts & AcousticPart::turns)    != 0 && move > 0.0f;
        const bool dynamic   = (p.parts & AcousticPart::dynamics) != 0 && move > 0.0f;
        const bool biting    = (p.parts & AcousticPart::starts)   != 0 && move > 0.0f;
        const bool flattened = (p.parts & AcousticPart::flatten)  != 0 && move > 0.0f;
        const bool grainy    = (p.parts & AcousticPart::grain)    != 0 && tex > 0.0f;
        const bool jittery   = (p.parts & AcousticPart::jitter)   != 0 && tex > 0.0f;

        // How much of a soloist plays: Solo says how much one player alone is one. Two players have
        // half of it, three a quarter, a desk of four nothing (by the Players knob: a quality mode
        // that takes players away does not turn the rest into soloists). Movement scales the
        // habits: habit for what a soloist does or does not, habits for what can be done twice as much.
        const float aloneTarget = p.alone();
        if (first) alone = aloneTarget;
        else       alone += (aloneTarget - alone) * rates.aloneA;
        if (alone < 1.0e-4f) alone = 0.0f;
        const float habit = alone * moved, habits = alone * move;

        // The string follows the pitch at once. What is shaped from the pitch (brightness, the
        // instrument) follows it slowly: re-shaping a tone in steps, block after block, is heard
        // as a thin noise under it.
        if (first) pitchSlow = pitchIn;
        pitchSlow += (pitchIn - pitchSlow) * (1.0f - std::exp (-dt / 0.08f));
        const float f0Now = midiNoteToHz (pitchIn), f0 = midiNoteToHz (pitchSlow);

        // ---- Which instrument plays the note -----------------------------------------
        const float asPlayed = touched ? 12.0f : 0.0f;                      // (a harmonic lies an octave or more over the string it is played on)
        const float place   = placeOf (p.instrument, pitchSlow - asPlayed); // 0 basses .. 3 violins
        placeNow = place;
        const int   lower   = std::clamp ((int) place, 0, kFamilies - 2);
        const float between = clampf (place - (float) lower, 0.0f, 1.0f);
        const auto& ta = kTraits[(size_t) lower];
        const auto& tb = kTraits[(size_t) lower + 1];
        const float vibHz     = mix (ta.vibratoHz,     tb.vibratoHz,     between);
        const float vibWidth  = mix (ta.vibratoSpread, tb.vibratoSpread, between);
        const float vibDepth  = mix (ta.vibratoDepth,  tb.vibratoDepth,  between);
        const float catchSecs = mix (ta.catchSeconds,  tb.catchSeconds,  between);
        const float rosinHz   = mix (ta.rosinHz,       tb.rosinHz,       between);
        const float rosinTrim = mix (ta.rosinGain,     tb.rosinGain,     between);
        const float biteSecs  = mix (ta.biteSeconds,   tb.biteSeconds,   between);
        // How long this note's full bow lasts (each player's own differs by up to 15 %, see below).
        const float bowTime   = mix (ta.bowSeconds + ta.bowRange * notePace, tb.bowSeconds + tb.bowRange * notePace, between);
        // How thick the string under the note is: 1 on the instrument's lowest string .. 0 on its
        // top string. (By the pitch alone, for the one ideal string of an Even set.)
        const float thick     = mix (clampf (1.0f - (pitchSlow - ta.lowestNote) * ta.perString, 0.0f, 1.0f),
                                     clampf (1.0f - (pitchSlow - tb.lowestNote) * tb.perString, 0.0f, 1.0f), between);

        if (first) startAnew (p, before, place, level, velocity01, apart);

        // ---- The strings ----------------------------------------------------------------
        // Which string every player has the note on is settled when the note starts (a slide stays
        // on its string; where two instruments share a note, each has its own). What the string
        // does to the tone follows the pitch: worked out again only when something of it changes.
        // strung: 0 one ideal string for every note, 1 the instrument's own four. (The figures of
        // a synthetic core are those of the ideal string, so an Even set counts as one.)
        const float strung  = clampf (p.strung, 0.0f, 1.0f);
        const float core    = 1.0f + strung * (clampf (p.core, 0.0f, 2.0f) - 1.0f);
        const float fretted = pitchSlow - p.tune - asPlayed;                // the note as the players read it
        if (first)
            for (int i = 0; i < kMaxPlayers; ++i)
                for (int f = 0; f < kFamilies; ++f)
                    players[(size_t) i].string[f] = AcousticStrings::stringFor (f, pitchIn - p.tune - asPlayed, kLate[i] * apart);
        if (first || fretted != strungPitch || core != strungCore || strung != strungBy || p.instrument != strungInstrument || count != strungCount)
        {
            strungPitch = fretted; strungCore = core; strungBy = strung; strungInstrument = p.instrument; strungCount = count;
            float rings = 0.0f, plains = 0.0f;
            for (int i = 0; i < kMaxPlayers; ++i)
            {
                auto& s = players[(size_t) i];
                // (the ideal string: no colour of its own, its thickness by the pitch alone)
                s.tone = 1.0f; s.thick = thick; s.plain = 0.0f; s.high = 0.0f; s.open = 0.0f; s.rings = 1.0f;
                if (strung > 0.0f)
                {
                    s.tone = s.thick = s.rings = 0.0f;
                    for (int which = 0; which < 2; ++which)
                    {
                        const float share = which == 0 ? 1.0f - between : between;
                        if (share <= 0.0f) continue;
                        const int   f  = lower + which, k = s.string[f];
                        const float up = clampf (fretted - AcousticStrings::kOpen[f][k], 0.0f, 24.0f);       // semitones up the string
                        // The bottom string cannot be stopped below its open note: an instrument's lowest
                        // note, and whatever is asked of it below that, is the open string. No finger can
                        // shake it, it is brighter than a stopped note and rings on for longer.
                        const float isOpen = k == 0 ? clampf (1.5f - 2.0f * (fretted - AcousticStrings::kOpen[f][0]), 0.0f, 1.0f) : 0.0f;
                        // (on synthetic and steel sets the violin's top string is plain steel)
                        const float colour = f == kFamilies - 1 && k == AcousticStrings::kStrings - 1 ? AcousticStrings::byCore (core, kStringTone[k], kPlainSteel, kPlainSteel) : kStringTone[k];
                        // Up a string the tone darkens by 2 % for every semitone and rings 3 % shorter:
                        // the last notes before a crossing are veiled, the first on the next string open.
                        s.tone  += share * colour * std::exp2 (-0.0291463f * up) * (1.0f + 0.15f * isOpen);
                        s.rings += share * std::exp2 (-0.0439433f * up) * (1.0f + 1.5f * isOpen);
                        s.thick += share * kStringThick[k];
                        s.plain += share * (k >= 2 ? 1.0f : 0.0f);
                        s.high  += share * kStringThick[k] * std::min (1.0f, up * (1.0f / 7.0f));
                        s.open  += share * isOpen;
                    }
                    if (p.colours != 1.0f) s.tone = std::pow (s.tone, p.colours);
                    // (one kind of string hands over to the other: a little of each)
                    s.tone  = 1.0f  + strung * (s.tone - 1.0f);
                    s.thick = thick + strung * (s.thick - thick);
                    s.rings = 1.0f  + strung * (s.rings - 1.0f);
                    s.plain *= strung; s.high *= strung; s.open *= strung;
                }
                if (i < count) { rings += s.rings; plains += s.plain; }
            }
            ringNote  = rings / (float) count;
            plainNote = plains / (float) count;
        }
        // What the strings are made of. Gut is soft and warm and follows the bow most closely; a
        // synthetic core is round and clear; steel is clear to hard, quick and clean, steady in
        // pitch and long to ring.
        const float coreTone   = AcousticStrings::byCore (core, 0.75f, 1.0f, 1.3f);      // the corner of the wave
        const float follow     = AcousticStrings::byCore (core, 1.3f, 1.0f, 1.0f);       // how much every change along a stroke counts
        const float startNoise = AcousticStrings::byCore (core, 1.41f, 1.0f, 0.79f);     // the noise of a start: 3 dB more, 2 dB less
        const float wanders    = AcousticStrings::byCore (core, 1.5f, 1.0f, 0.7f);       // how far the pitch wanders
        const float flatCents  = AcousticStrings::byCore (core, 6.0f, 4.0f, 2.0f);       // how far a hard bow flattens the note
        // How long the note rings when the bow has left, against the release of its volume
        // envelope: by the string (see above) and by its core. The voice asks, see ringTime().
        ringNow = ringNote * AcousticStrings::byCore (core, 0.6f, 1.0f, 1.8f);

        // ---- The bow -----------------------------------------------------------------
        // Key up: the bow leaves the string within a few hundredths of a second, and what is
        // left of the note is the string and the box ringing out (the volume envelope's release).
        if (released && ! wasReleased) releaseLevel = std::max (lastLevel, 1.0e-4f);
        wasReleased = released;
        const float ring = released ? clampf (level / releaseLevel, 0.0f, 1.0f) : 1.0f;
        bowContact += ((released ? 0.0f : 1.0f) - bowContact) * (1.0f - std::exp (-dt / 0.012f));
        if (bowContact < 1.0e-5f) bowContact = 0.0f;

        // How loud the note is being played, against what it calls normal (the sustain level of
        // its volume envelope), in doublings: -1 at half of that or less .. +1 at twice or more.
        if (! released)
        {
            // (A soft key that swells in is another matter: the bow gathers speed, and its weight and its place are
            // those of the note it is growing into. Recorded quiet notes are as bright on their way in as when held.)
            const float now = std::log2 (clampf (levelIn / std::max (0.25f, p.sustain), 0.5f, 2.0f)) * (1.0f - p.swellsIn);
            loud = first && joined == Joined::no ? now : loud + (now - loud) * rates.loudA;
        }

        // Louder is more bow. Measured on violinists, piano is 0.5 N at 40 mm from the bridge and
        // forte 2 N at 20 mm, at nearly the same speed: so for every doubling of loudness the bow
        // presses twice as hard (0.11 of the Bow knob, which is 5 dB of upper overtones) and moves
        // a sixth of the Position range toward the bridge, a third at the most. A swell or an
        // accent takes more bow on top: up to one and a half times the speed, so the hair runs
        // out sooner. Velocity and pressure pressed the bow before; now the volume envelope does
        // too, and all three move it along the string.
        const float bowBase = clampf (p.bow + (velocity01 - 0.7f) * 0.35f + pressure * 0.4f, 0.0f, 1.0f);
        const float played  = (velocity01 - 0.7f) * 3.2f + pressure * 3.6f;      // (the same two in doublings of force)
        float bow = bowBase, hurry = 1.0f, nearer = 0.0f, swell = 1.0f;
        if (dynamic)
        {
            bow    = clampf (bowBase + 0.11f * loud * move, 0.0f, 1.0f);
            hurry  = 1.0f + 0.5f * clampf (std::max (0.0f, loud) + pressure, 0.0f, 1.0f) * move;
            nearer = clampf ((loud + played) * move * (1.0f / 6.0f), -1.0f / 3.0f, 1.0f / 3.0f);
            swell  = 1.0f + 0.5f * pressure * move;       // more bow is more sound
        }
        if (grown != 0.0f)
        {
            // (a swell and a fortepiano are the bow's work at any Movement: they press less, farther from the
            // bridge, as far as they are under the full note)
            bow    = clampf (bow + 0.11f * grownBy, 0.0f, 1.0f);
            nearer = clampf (nearer + grownBy * (1.0f / 6.0f), -1.0f / 3.0f, 1.0f / 3.0f);
        }
        // (No bow jumps along the string: it takes a quarter of a second to get somewhere else.
        // A note starts where its velocity puts the bow.)
        if (first && joined == Joined::no) contact = dynamic ? clampf (played * move * (1.0f / 6.0f), -1.0f / 3.0f, 1.0f / 3.0f) : 0.0f;
        else                               contact += (nearer - contact) * rates.contactA;
        const float posMid = clampf (p.position + (timbre - 0.5f) * 0.8f + contact, 0.0f, 1.0f);

        // The start of a stroke: it takes the string a few hundredths of a second to settle into
        // its even stick-and-slip (about 50 ms on a violin, 90 ms on a cello or bass; longer than
        // that is heard as a scratch). A firmer bow catches sooner.
        // The plain upper strings catch a fifth sooner than the wound lower ones, and so does steel.
        const float alive      = clampf (p.alive, 0.0f, 1.0f);
        float catchT           = catchSecs * (1.0f / 3.0f) * (1.3f - 0.6f * bowBase)
                               * (1.0f - 0.2f * plainNote) * AcousticStrings::byCore (core, 1.0f, 1.0f, 0.8f);
        // (a short stroke and a marcato press before they move, and catch at once; an up-bow has less
        // weight at its start and takes longer)
        if (byItself) catchT *= gesture.quick * (upBow ? 1.4f : 1.0f);
        if (touched)  catchT = 0.045f;                                 // (a harmonic has to be coaxed: 80 ms until it is all there)
        if (joined == Joined::slurred) catchT = std::min (catchT, 0.008f);     // (a finger falls under a bow that is on its way)
        if (alive > 0.0f && joined != Joined::slurred && ! byItself && ! touched) catchT *= 1.0f - (1.0f - kAliveCatch) * alive * (joined == Joined::turned ? 1.0f : 1.0f - p.swellsIn);
        const float startDecay = std::exp (-dt / catchT);
        const float onsetA     = 1.0f - std::exp (-dt / (catchT * 0.6f));
        const float lowNote    = clampf ((60.0f - pitchSlow) * (1.0f / 12.0f), 0.0f, 1.0f);
        // Low notes keep a little more of their top: a cello's low C is not dull. (220 Hz is note 57.)
        const float lowBoost   = std::exp2 (0.025f * std::max (0.0f, 57.0f - pitchSlow));
        const float brightCap  = std::max (60.0f, brightHz);
        const float ringDark   = released ? 0.3f + 0.7f * std::sqrt (ring) : 1.0f;   // ringing out, the top dies first
        // Vibrato depth: 15 cents either way at "as a section plays", 26 at "wide" (a soloist's).
        const float vibKnob    = clampf (p.vibrato, 0.0f, 1.0f);
        float vibCents         = (vibKnob <= 0.5f ? 30.0f * vibKnob : 15.0f + 22.0f * (vibKnob - 0.5f)) * vibDepth * (1.0f + pressure);
        // (a finger that hardly touches the string hardly shakes it, a hand that bows a tremolo has less of it, one
        // that trills has none to spare, and it grows with a swell)
        if (touched)  vibCents *= 0.3f;
        if (trembles) vibCents *= 0.6f;
        if (frill == (int) AcousticFrill::trillHalf || frill == (int) AcousticFrill::trillWhole) vibCents = 0.0f;
        if (grown != 0.0f) vibCents *= 1.0f + 0.0333f * grown;
        if (p.vibDeep != 1.0f) vibCents *= std::max (0.0f, p.vibDeep);
        const float vibAfter = p.vibAfter < 0.0f ? 0.3f : p.vibAfter;      // (when the vibrato begins: every player a little sooner or later than that)

        // The tone's own grain: hair and rosin never grip twice alike, so the pitch is never quite
        // still. Small on purpose (measured on a violin's G string: 2.3 cents, far less on thin
        // strings, and a listener hears 5): up to 2 cents on the thickest strings and 0.5 on the
        // thinnest, slow and smoothed three times over like the wander below. Never from cycle to
        // cycle: that is a rattle. Slower still on low notes, whose overtones stand close together.
        if (jittery && (odds.jitterN != oddsN || std::abs (f0 - odds.jitterF0) > 0.03f * odds.jitterF0)) odds.setJitter (oddsN, oddsDt, f0);

        // Where the players sit: a fixed chair for each, spread over the stage by Spread.
        const float width = std::min (1.0f, clampf (p.spread, 0.0f, 1.0f) * 1.5f);
        if (first || count != seatCount || std::abs (width - seatWidth) > 1.0e-4f)
        {
            seatCount = count; seatWidth = width;
            for (int i = 0; i < count; ++i)
            {
                const float seat  = ((float) (2 * kSeats[count - 1][i] + 1) / (float) count - 1.0f) * width;
                const float angle = (seat + 1.0f) * (kPi * 0.25f);
                players[(size_t) i].panL = std::cos (angle) * 1.41421356f;
                players[(size_t) i].panR = std::sin (angle) * 1.41421356f;
            }
        }

        // A short stroke has a string and a box of its own.
        const Moment moment { first, released, dt, level, human, apart, tex, place, between, lower, count, pitchIn, f0Now, fretted, core, strung, coreTone, startNoise, wanders,
                              vibHz, vibWidth, vibCents, velocity01, bowBase, posMid, brightCap * ringDark, gainL, gainR };
        if (hasItsString (how))
        {
            if (deskFade[0] != 0.0f || deskFade[1] != 0.0f || deskFade[2] != 0.0f || deskFade[3] != 0.0f)
            {
                // (what a section has left on its desks for the short stroke that took the string over)
                desks.open (lower);
                for (int k = 0; k < n; ++k)
                    for (int d = 0; d < SectionBus::kDesks; ++d) { deskFade[d] *= fadeFall; desks.x[lower][k][d] += deskFade[d]; }
                for (auto& v : deskFade) if (std::abs (v) < 1.0e-7f) v = 0.0f;
            }
            renderStrokes (p, moment, nullptr, bus, strokes, n);
            return;
        }

        float inc[kMaxPlayers], incStep[kMaxPlayers], ampStep[kMaxPlayers], aStep[kMaxPlayers], betaStep[kMaxPlayers], comb[kMaxPlayers], heavy[kMaxPlayers][4];
        float surfStep[kMaxPlayers], fingers[kMaxPlayers], leaves[kMaxPlayers];
        bool  soft[kMaxPlayers];
        for (int i = 0; i < kMaxPlayers; ++i) inc[i] = players[(size_t) i].inc;          // (who has gone home may still have a stroke that rings: it stays where it was)
        float noiseTarget[2] = { 0.0f, 0.0f }, crowd = 0.0f, landing = 0.0f;
        // (Very many notes at once, a chord whose predecessors still ring under it: a note that has faded by
        // 12 dB makes do with two players, who then carry it alone.)
        const bool thinned = p.crowded && released && ! first && level < 0.25f * releaseLevel;
        const int  playing = thinned ? std::min (count, 2) : count;
        const int  run     = first ? count : std::max (playing, live);   // (players who leave fade out, see present)
        int   stillHere = playing;
        const float perSecond = p.bowLasts == 1.0f ? hurry / bowTime : hurry / (bowTime * p.bowLasts);     // hair lengths per second at this note's pace
        // (near the bridge a hard bow's noise grows: 6 dB at Texture 50 %, 10 dB at the top)
        const float nearDb = tex <= 1.0f ? 6.0f * tex : 2.0f + 4.0f * tex;
        sinceTurn = std::min (10.0f, sinceTurn + dt);
        const bool  lively = alive > 0.0f;
        float tiltA = 1.0f;
        const float fellHz = std::max (2.0f * f0, 14000.0f * std::exp2 (-kAliveFallHalves * fellBy * alive));
        const float fellA = 1.0f - std::exp (-kTwoPi * std::min (0.45f, fellHz / sr)), fellMix = clampf (fellBy * 0.5f, 0.0f, 1.0f);
        const float edgeA = 1.0f - std::exp (-kTwoPi * kAliveEdgeHz / sr);

        if (first && byItself && ! isAgain && count > 1) strokeGain *= deal (count, f0Now, human, wanders, 0.15f);

        // What chance does to a player in one control block. Every kind of it has a generator of its own and is
        // drawn player after player, so it may all be drawn ahead of what the players then do with it.
        const auto dealt = [&] (Player& s) noexcept
        {
            s.drifted = s.drift.next();
            // Life: nobody holds a bow dead still. Pitch and level wander a little, slower than 12 Hz.
            // Slow on purpose, and smoothed three times over: whatever of this movement is faster than
            // a few tens of Hz is no longer life, it is a noise beside every overtone of the note
            // (measured: one smoothing left it only 29 dB under the tone, three leave nothing to find).
            s.wanderPitch[0] += odds.wanderA * (rng.nextBipolar() - s.wanderPitch[0]);
            s.wanderPitch[1] += odds.wanderA * (s.wanderPitch[0] - s.wanderPitch[1]);
            s.wanderPitch[2] += odds.wanderA * (s.wanderPitch[1] - s.wanderPitch[2]);
            s.wanderLevel[0] += odds.wanderA * (rng.nextBipolar() - s.wanderLevel[0]);
            s.wanderLevel[1] += odds.wanderA * (s.wanderLevel[0] - s.wanderLevel[1]);
            s.wanderLevel[2] += odds.wanderA * (s.wanderLevel[1] - s.wanderLevel[2]);
            // (a soloist's vibrato never keeps its speed for long, see below)
            if (habit > 0.0f)
            {
                s.vibLife[0] += odds.lifeA * (rng4.nextBipolar() - s.vibLife[0]);
                s.vibLife[1] += odds.lifeA * (s.vibLife[0] - s.vibLife[1]);
            }
            // (the tone's own grain, see above)
            if (jittery)
            {
                s.jitter[0] += odds.jitterA * (rng3.nextBipolar() - s.jitter[0]);
                s.jitter[1] += odds.jitterA * (s.jitter[0] - s.jitter[1]);
                s.jitter[2] += odds.jitterA * (s.jitter[1] - s.jitter[2]);
            }
            // (the grain of the rosin, see below)
            if (grainy)
            {
                s.grain[0] += odds.grainA * (rng3.nextBipolar() - s.grain[0]);
                s.grain[1] += odds.grainA * (s.grain[0] - s.grain[1]);
            }
        };
        // Several blocks at once: the chance of the first, the hiss of the first (it has the generator of the players'
        // wander, and comes between them), the chance of the second, and so on. So every generator gives what it gave
        // when the blocks were worked out one after the other, and what the players do is where it was at the end of them.
        const bool hissSoon = (clampf (p.rosin, 0.0f, 1.0f) > 0.0f && bowContact > 0.0f) || noiseNow[0] != 0.0f || noiseNow[1] != 0.0f;
        float hissDrawn[2 * (kSpan - kControlBlock)];
        int   drawn = 0;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < run; ++i) dealt (players[(size_t) i]);
            if (hissSoon && b + 1 < blocks) for (int k = 0; k < 2 * kControlBlock; ++k) hissDrawn[drawn++] = rng.nextBipolar();
        }

        for (int i = 0; i < run; ++i)
        {
            auto& s = players[(size_t) i];
            const float drift = s.drifted;

            // A player who joins or leaves while the note sounds (the Players knob, the quality
            // mode) fades in or out over a hundredth of a second.
            const bool plays = i < playing;
            if (first) s.present = plays ? 1.0f : 0.0f;
            else       s.present += ((plays ? 1.0f : 0.0f) - s.present) * rates.presentA;
            if (! plays && s.present < 1.0e-3f) { s.present = 0.0f; if (thinned) s.onset = 0.0f; }
            if (s.present > 0.0f) stillHere = std::max (stillHere, i + 1);
            crowd += s.present;

            // Nobody comes in together: one player is on time, the others up to 30 ms late (at
            // Human 50 %). Too short to hear as an echo, long enough that the start is a group's.
            // (On a marcato 12 ms are enough to blur the start, and the whole desk is never twice equally early.)
            const float entryAt = byItself ? strokeLate + (i == 0 ? 0.0f : kStrokeApart * s.entry * human) : i == 0 ? 0.0f : 0.03f * s.entry * human * p.apart;
            const float since   = seconds - entryAt;
            if (since >= 0.0f) { s.starting *= startDecay; if (s.starting < 1.0e-4f) s.starting = 0.0f; }

            // Vibrato: every player's own, never the same speed, depth or start twice. One
            // vibrato shared by all is one instrument through a chorus, however many strings
            // there are. It starts a moment into the note and grows.
            // (A soloist's vibrato never keeps its speed for long: it drifts by a quarter of a Hz
            // either way, over a second or two.)
            const float life = habit > 0.0f ? 0.25f * s.vibLife[1] * odds.lifeUnit * habits : 0.0f;
            // (A soloist's hand is a little slower than a desk player's: 5 to 5.5 times a second on a violin, as measured.)
            const float rate = (vibHz * (1.0f - 0.14f * alone) + vibWidth * s.vibRate * human + life) * p.vibratoRate * (1.0f + 0.05f * drift * apart) * (1.0f + alive * (kAliveRate + kAliveUneven * 0.35f * s.aliveSlow[1] * rates.aliveUnit + kAliveUneven * 0.35f * s.aliveWay[1] * rates.wayUnit));
            s.vibPhase += rate * dt;
            if (s.vibPhase >= 1.0f) s.vibPhase -= 1.0f;
            // (A soloist's comes sooner. From one note to the next in the same line it goes on, a little less under the new finger.)
            const float delay  = std::max (0.05f, (vibAfter + 0.15f * s.vibDelay * human) * (1.0f - 0.5f * alone));
            float fadeIn = clampf ((since - delay) / p.vibGrows, 0.0f, 1.0f);
            // (Alive: the hand is in the note sooner, and grows evenly. Four recorded players shake a long note by 7 cents after
            // 0.3 s and by 11 after 0.5; ours came to 3 by then.)
            if (lively) fadeIn = std::sqrt (clampf ((since - delay) / (kAliveGrows * p.vibGrows), 0.0f, 1.0f));
            if (joined != Joined::no) fadeIn = std::max (fadeIn, 0.5f + 0.5f * clampf (since * 5.0f, 0.0f, 1.0f));
            const float vibrato = vibCents > 0.0f ? std::sin (kTwoPi * s.vibPhase) * fadeIn * fadeIn * vibCents * std::max (0.0f, 1.0f + 0.4667f * s.vibDepth * human) * (lively ? std::max (0.2f, 1.0f + kAliveUneven * alive * s.aliveWay[0] * rates.wayUnit * 0.55f) : 1.0f) : 0.0f;

            // ---- The stroke ------------------------------------------------------------
            // The bow travels: a full bow lasts 2 to 3 s on violins, violas and cellos (0.2 to
            // 0.3 m/s over 65 cm of hair) and 1.3 to 2.2 s on basses, every player a little
            // quicker or slower than the next and never quite even. Where the hair ends the bow
            // has to turn: a dip of a few dB for a twentieth of a second with a touch of rosin.
            // On a long note every player gets there at their own moment, and never two at once
            // (while one turns, the next saves bow: draws it on at a quarter of its speed, to the
            // very end of the hair if need be): that is how a section holds a chord for ever.
            if (since >= 0.0f && ! s.struck)
            {
                s.struck = true;
                strike (s, true, byItself ? std::min (1.0f, velocity01 + gesture.force) : velocity01, p.bow, f0, biteSecs, apart, moved, turning, biting);
                if (byItself && ! isAgain)
                {
                    // (a start runs long or short for a moment, which moves the wave on or back by a part of
                    // itself: taken off here, while nothing is heard yet, so that the players meet as they were dealt)
                    const float moves = (f0Now * s.startCents * catchT + s.biteCents * 0.5f * (float) (s.biteLeft > 0 ? s.biteTotal + 1 : 0)) * 5.7762265e-4f;
                    s.phase += moves - std::floor (moves);
                    if (s.phase >= 1.0f) s.phase -= 1.0f;
                }
            }

            // ---- A hard start ------------------------------------------------------------
            // A fortepiano begins 4 dB over the note that is then held. On a marcato the start is a stroke
            // of its own (see renderStrokes), and the held note opens under it.
            float accent = 0.0f, opens = 1.0f;
            if (bites)
            {
                // (played again on a note that still sounds: what was there makes way in a hundredth of a second)
                const float x = clampf ((since / s.contact - kOpensFrom) * (1.0f / (1.0f - kOpensFrom)), 0.0f, 1.0f);
                opens = std::max (x * x * (3.0f - 2.0f * x), isAgain ? std::exp (-seconds * (1.0f / 0.012f)) : 0.0f);
            }
            else if (startsHard && since >= 0.0f) accent = since < 0.05f ? 1.0f : std::exp ((0.05f - since) * (1.0f / 0.035f));
            float turn = 0.0f, lead = 0.0f, toTurn = 10.0f;     // toTurn: seconds until this player's next turn begins
            s.sinceStroke += dt;
            if (! released && s.struck)
            {
                float speed = perSecond * (1.0f + 0.1f * drift * apart) * (1.0f - 0.15f * s.pace * apart);
                // (a soloist saves the first bow of a note: it lasts a fifth longer)
                if (s.firstStroke) speed *= 1.0f - habit * (1.0f / 6.0f);
                s.bowAt = clampf (s.bowAt + s.bowDir * speed * dt, 0.0f, 1.0f);
                if (s.turnAge < 0.0f)
                {
                    const float hairLeft = s.bowDir > 0.0f ? s.bowEnd - s.bowAt : s.bowAt - s.bowEnd;
                    const float dipAt    = 0.5f * s.changeLen * speed;        // (the dip sits around the end of the stroke)
                    toTurn = std::max (0.0f, hairLeft - dipAt) / speed;
                    if (hairLeft <= dipAt)
                    {
                        lead = 1.0f;
                        const bool room = s.bowDir > 0.0f ? s.bowAt < 0.995f : s.bowAt > 0.005f;
                        if (sinceTurn > 0.09f || ! room)
                        {
                            s.turnAge = 0.0f; s.flipped = false; sinceTurn = 0.0f;
                            // (a soloist joins the strokes up: a dip of 2 to 3 dB where a desk player's is 3 to 5)
                            if (habit > 0.0f) s.changeDip = 1.0f - dbToGain (-(s.dipDb - habit * 0.5f * (s.dipDb - 1.0f)));
                        }
                        else s.bowAt -= s.bowDir * speed * dt * 0.75f;         // (waiting for a neighbour's turn)
                    }
                    else if (hairLeft < dipAt + 0.1f * speed)
                    {
                        // Into the turn the bow speeds up a little: over the last tenth of a second.
                        const float x = 1.0f - (hairLeft - dipAt) / (0.1f * speed);
                        lead = x * x;
                    }
                }
            }
            if (s.turnAge >= 0.0f)
            {
                const float x = s.turnAge / s.changeLen;
                s.turnAge += dt;
                if (x >= 0.5f && ! s.flipped)
                {
                    // the bow stands still for a moment, and sets off the other way
                    s.flipped = true;
                    s.bowDir  = -s.bowDir;
                    s.bowEnd  = strokeEnd (s.bowDir);
                    s.firstStroke = false;
                    s.sinceStroke = 0.0f;
                    if (! released) strike (s, false, velocity01, p.bow, f0, biteSecs, apart, moved, turning, biting);
                }
                if (x >= 1.0f) { s.turnAge = -1.0f; nextTurn (s); turnsAs (s, p); }
                else
                {
                    const float h = std::sin (kPi * x);
                    turn = h * h * apart;
                    if (x < 0.5f) lead = 1.0f - h * h;
                }
            }
            // (a key let go in the middle of all this: what the bow was doing fades with the bow)
            if (released) lead = s.leadHeld * bowContact; else s.leadHeld = lead;
            if (! turning) lead = 0.0f;

            // ---- A soloist shapes the note ---------------------------------------------
            // The bloom: over its first half second to second the note grows by 1.5 to 2 dB, and
            // it eases by 1 dB into every turn of the bow and out of it again (ease: 1 at a turn, 0
            // from 0.45 s before it and from 0.35 s after it). The vibrato goes with it: up to a
            // quarter deeper in the full middle of a stroke, a third shallower at a turn.
            float bloomDb = 0.0f, vibShape = 1.0f - 0.6667f * s.open;      // (an open string has a third of the vibrato: only its neighbours can be shaken)
            if (habit > 0.0f)
            {
                const float in  = s.turnAge >= 0.0f && ! s.flipped ? 1.0f : clampf (1.0f - toTurn * (1.0f / 0.45f), 0.0f, 1.0f);
                const float out = s.firstStroke ? 0.0f : clampf (1.0f - s.sinceStroke * (1.0f / 0.35f), 0.0f, 1.0f);
                const float e   = std::max (in, out);
                float ease = e * e * (3.0f - 2.0f * e);
                if (released) ease = s.easeHeld; else s.easeHeld = ease;
                const float r    = clampf (std::max (0.0f, since - 0.15f) / s.bloomIn + (joined != Joined::no ? 0.5f : 0.0f), 0.0f, 1.0f);
                const float full = r * r * (3.0f - 2.0f * r);
                bloomDb  = habits * (s.bloomDb * (full - 0.5f) - ease);
                vibShape *= 1.0f + habit * (0.25f * full * (1.0f - ease) - 0.3f * ease);
            }

            // The spring: stick and hair bounce after every start and turn, at the rate of the
            // place where the bow stands, and are still again within 0.2 s.
            float trem = 0.0f;
            if (s.tremble > 0.02f)
            {
                s.tremPhase += s.tremHz * dt;
                trem = s.tremble * std::sin (kTwoPi * s.tremPhase) * move * follow;
                s.tremble *= rates.trembleFall;
            }

            // Along the stroke the bow's own weight leaves it: from frog to tip the force falls by
            // a quarter and the bow drifts a tenth farther from the bridge. In sound, at Movement
            // 50 %: about 1 dB softer and 2 dB less in the upper overtones at the tip. So a
            // down-bow thins as it goes, and an up-bow grows. (lean: -0.5 at the frog .. +0.5 at the tip.)
            const float lean = shaped ? (s.bowAt - 0.5f) * move * follow : 0.0f;

            // The pressure of the bow rounds the wave's corner: a light bow leaves a soft, airy
            // tone with few overtones, a heavy one a hard, bright one. (A light bow trembles more.)
            // (A bow tilted onto the edge of its hair grips less. And an instrument is not screwed to a bench: it sways
            // where it rests on its player, a little, two or three times in ten seconds.)
            s.sway += s.swayHz * dt;
            if (s.sway >= 1.0f) s.sway -= 1.0f;
            const float swayed = s.hold * std::sin (kTwoPi * s.sway);
            float bowOwn = clampf (bow + s.bowOff * 0.1f * human - 0.046f * lean - 0.05f * s.tilt - 0.015f * swayed, 0.0f, 1.0f);
            if (byItself) bowOwn = clampf (bowOwn + strokePress + 0.15f * accent, 0.0f, 1.0f);
            const float light = 1.5f - bowOwn;
            bowOwn = clampf (bowOwn + 0.011f * trem * light, 0.0f, 1.0f);

            // Tuning: a fixed place for the whole note, 4 to 10 cents out at Human 50 %, with a
            // slow wander on top. The fixed part makes the steady slow beating of a real section.
            // A firm bow holds the string back and flattens the note: up to 4 cents at the hardest
            // bow, nothing at a natural one. A hard start runs long for its first few cycles (strike).
            float cents = (count > 1 ? s.tuning * human * 10.0f : 0.0f)
                        + drift * human * 3.0f * wanders
                        + s.wanderPitch[2] * odds.wanderUnit * wanders
                        + vibrato * vibShape
                        - s.startCents * s.starting * (1.0f - 0.5f * alone)               // (a soloist's finger is surer)
                        - 2.0f * turn;
            if (lively)
            {
                s.aliveFine[0] += rates.fineA * (rng9.nextBipolar() - s.aliveFine[0]);
                s.aliveFine[1] += rates.fineA * (s.aliveFine[0] - s.aliveFine[1]);
                s.aliveWay[0] += rates.wayA * (rng9.nextBipolar() - s.aliveWay[0]);
                s.aliveWay[1] += rates.wayA * (s.aliveWay[0] - s.aliveWay[1]);
                if (first) s.setsAt = rng11.nextBipolar() + rng11.nextBipolar() + rng11.nextBipolar();      // (three draws together: spread by one)
                cents += kAliveSets * (count > 1 ? kAliveSetsMany : kAliveSetsAlone) * alive * (count > 1 ? s.setsAt : clampf (s.setsAt, -kAliveSetsMost, kAliveSetsMost)) + kAliveFine * s.fineBy * alive * s.aliveFine[1] * rates.fineUnit + kAliveWay * alive * s.aliveWay[1] * rates.wayUnit;
            }
            // (a note that is read: the hand rolls back from the note and up to it again, so the vibrato's middle lies under it)
            if (p.vibUnder > 0.0f && vibCents > 0.0f)
                cents -= std::min (p.vibUnder, 0.6667f * vibCents * std::max (0.0f, 1.0f + 0.4667f * s.vibDepth * human)) * fadeIn * fadeIn * vibShape;
            if (jittery) cents += s.jitter[2] * (odds.jitterUnit * (0.5f + 1.5f * s.thick) * texed);
            // (stopped high on a thick string a note gives twice as much: see s.high)
            if (flattened)      cents -= flatCents * move * clampf ((bowOwn - 0.6f) * 2.5f, 0.0f, 1.0f) * (1.0f + s.high);
            if (s.biteLeft > 0) cents -= s.biteCents * (float) s.biteLeft / (float) s.biteTotal;
            // (a bow that presses so hard pulls the string sharp, and settles)
            if (byItself && since >= 0.0f) cents += s.startCents * s.starting + 10.0f * std::exp (-since * (1.0f / 0.03f)) * moved;
            const float bent = cents * 5.7762265e-4f;                               // 2^(cents/1200), near enough for a semitone
            Ornament frilled;
            if (frill != 0) frilled = ornament (s, since, dt, released, 1.0f);
            if (p.slideFrom != 0.0f) slides (s, i, first, seconds, p, frilled);
            if (i == 0) led = frilled;
            s.off = frilled.semis;
            fingers[i] = fingerAt (s, i, first, pitchIn, f0Now, frilled.semis, human, dt);
            leaves[i]  = frilled.level;
            if (lively && joined == Joined::turned)      // (and the bows behind turn with this one)
            {
                const float x = clampf (since / std::max (0.01f, s.turnsIn), 0.0f, 1.0f);
                leaves[i] *= 1.0f - kAliveTurnBehind * alive * (1.0f - x * x * (3.0f - 2.0f * x));
            }
            inc[i] = std::min (0.45f, fingers[i] * (1.0f + bent + 0.5f * bent * bent) / sr);
            // (several blocks at once: the pitch goes there evenly, as the level does)
            incStep[i] = several && ! first && s.inc > 0.0f ? (inc[i] - s.inc) / (float) n : 0.0f;
            if (incStep[i] == 0.0f) s.inc = inc[i];

            // The bow's place on the string. Where the bow sits, the string cannot swing freely:
            // the overtones that would have a still point there are held back. A second copy of the
            // wave, shifted by the bow's place and taken away, does exactly that; near the bridge it
            // also thins the low overtones and lifts the high ones, as a real bow there does.
            // (A twelfth of the string at the natural place, a fifth over the fingerboard, a twenty-fifth at the bridge.)
            // (a bow that is not drawn at a right angle to the string wanders along it as it travels)
            const float posOwn = clampf (posMid + s.posOff * 0.1f * human + 0.07f * s.skew * (s.bowAt - 0.5f) + 0.012f * swayed, 0.0f, 1.0f);
            const float pos    = clampf (posOwn - 0.06f * lean, 0.0f, 1.0f);
            const float beta = (1.0f / 12.0f) * std::exp2 (pos < 0.5f ? 1.2630344f * (1.0f - 2.0f * pos) : -1.0588936f * (2.0f * pos - 1.0f));
            comb[i] = 0.5f - 0.2f * pos;
            if (lively)
            {
                // (it has been moving before the note began: three draws together spread by one)
                const auto spreadByOne = [this] { const float a1 = rng9.nextBipolar(), a2 = rng9.nextBipolar(), a3 = rng9.nextBipolar(); return a1 + a2 + a3; };
                if (first && joined == Joined::no)
                {
                    s.aliveSlow[0] = s.aliveSlow[1] = spreadByOne() / rates.aliveUnit;
                    for (auto& v : s.ownRing) v = 0.0f;
                }
                s.aliveSlow[0] += rates.aliveA * (rng9.nextBipolar() - s.aliveSlow[0]);
                s.aliveSlow[1] += rates.aliveA * (s.aliveSlow[0] - s.aliveSlow[1]);
                const float shaken = fadeIn * fadeIn, handSin = std::sin (kTwoPi * s.vibPhase) * shaken, handCos = std::cos (kTwoPi * s.vibPhase) * shaken;
                if (first && joined != Joined::slurred) s.ownBy = std::exp2 (kOwnApart * rng9.nextBipolar());
                for (int b = 0; b < kOwnBands; ++b)
                {
                    if (! first && b % kOwnTurns != ownTurn) continue;
                    const auto o = (size_t) b;
                    if (first && joined != Joined::slurred)
                    {
                        // (another place of the bow, another finger: half of it is new)
                        const float fresh = spreadByOne() / rates.ownUnit;
                        s.ownSlow[o] = joined == Joined::no ? fresh : 0.6f * s.ownSlow[o] + 0.8f * fresh;
                        s.ownFast[o] = s.ownSlow[o];
                        s.ownSin[o]  = spreadByOne(); s.ownCos[o] = spreadByOne();
                    }
                    s.ownFast[o] += rates.ownA * (rng9.nextBipolar() - s.ownFast[o]);
                    s.ownSlow[o] += rates.ownA * (s.ownFast[o] - s.ownSlow[o]);
                    const float db = kOwnDb * s.ownBy * s.ownSlow[o] * rates.ownUnit + kOwnHandDb * (b < 10 ? 1.0f : kOwnTopHand) * (s.ownSin[o] * handSin + s.ownCos[o] * handCos);
                    const float to = (dbToGain (clampf (db, -kOwnMost, 0.6f * kOwnMost)) - 1.0f) * alive;
                    if (first && joined == Joined::no) s.ownGain[o] = to;
                    s.ownStep[o] = (to - s.ownGain[o]) * (1.0f / (float) (kOwnTurns * kControlBlock));
                    // (a band around one overtone; where they lie close, around two or three)
                    const float at = kOwnAt[o] * f0, g = std::tan (kPi * std::min (at, 0.42f * sr) / sr), damp = kOwnWide[o] / kOwnAt[o];
                    const float a1 = 1.0f / (1.0f + g * (g + damp));
                    s.ownG[o] = g; s.ownA[o] = a1; s.ownK[o] = at < 0.42f * sr ? damp : 0.0f;
                }
                if (first && joined != Joined::slurred)
                {
                    // (three draws together: spread by one)
                    const float a1 = rng9.nextBipolar(), a2 = rng9.nextBipolar(), a3 = rng9.nextBipolar();
                    s.fineBy = std::exp2 (kAliveFineApart * rng9.nextBipolar());
                    s.bites = dbToGain (kAliveBites * rng9.nextBipolar() + kAliveLower * (3.0f - place));
                    s.turnsIn = kAliveTurnLasts * std::exp2 (kAliveTurnApart * rng9.nextBipolar());
                    s.tilts = joined == Joined::no ? a1 + a2 + a3 : 0.6f * s.tilts + 0.8f * (a1 + a2 + a3);
                }
                s.tiltGain = dbToGain ((clampf (s.tilts, -2.0f, 2.0f) * kAliveTone - kAliveDark * std::max (0.0f, 2.0f - place)) * alive) - 1.0f;
                tiltA = 1.0f - std::exp (-kTwoPi * std::min (0.4f, 4.5f * f0 / sr));
                s.edge = joined == Joined::slurred ? 0.0f : kAliveEdge * s.bites * alive * (since < kAliveEdgeStays ? 1.0f : std::exp ((kAliveEdgeStays - since) * (1.0f / kAliveEdgeLasts))) * (joined == Joined::turned ? 1.0f : 1.0f - p.swellsIn);
                if (s.edge < 1.0e-3f) s.edge = 0.0f;
            }
            const float alike    = 1.0f - 6.0f * beta + 6.0f * beta * beta;      // how alike the wave and its shifted copy are
            const float combNorm = 1.0f / std::sqrt (1.0f + comb[i] * comb[i] - 2.0f * comb[i] * alike);
            if (first) s.beta = beta;
            betaStep[i] = (beta - s.beta) / (float) n;

            // The corner of the wave runs from 3 times the note's pitch to 40 times; darker over
            // the fingerboard, brighter at the bridge. A turn at the frog is firm, one at the tip
            // light and airy (tipSide: -0.8 at the frog .. +0.8 at the tip).
            const float tipSide = turning ? (s.bowAt - 0.5f) * 1.6f * moved : 0.0f;
            // (A string that is only touched is a flute: once and a half to twice its pitch, whatever the bow does.)
            const float open = touched ? (AcousticStrings::kTouchedCorner + 0.5f * (bowOwn - 0.55f)) * std::exp2 ((posOwn - 0.5f) * 0.8f) * f0
                                       : 3.0f * std::exp2 (bowOwn * 3.737f + (posOwn - 0.5f) * 1.6f) * f0 * lowBoost;
            float corner = open
                         * (1.0f - 0.65f * s.starting)                           // a stroke opens from dark
                         * (1.0f - 0.3f * (1.0f + tipSide) * turn)
                         * ringDark
                         * (s.tone * coreTone);                                  // the string the note lies on, and what it is made of
            corner = corner * brightCap / std::sqrt (corner * corner + brightCap * brightCap);
            corner = std::min ({ corner, 12000.0f, sr * 0.45f });
            const float a = 1.0f - std::exp (-kTwoPi * corner / sr);
            if (first || s.a <= 0.0f) s.a = a;
            aStep[i] = (a - s.a) / (float) n;

            // Level: the stroke sets in, every player a little louder or softer than the next,
            // none of them steady; and what the bow does on its way (the lean of the stroke, the
            // rise of 1 dB into a turn, the tremble of half a dB after it).
            s.onset += ((since >= 0.0f ? 1.0f : 0.0f) - s.onset) * onsetA;
            float ampTarget = s.onset * s.present * (1.0f - s.changeDip * turn) * combNorm
                                  * (byItself && count == 1 ? 1.0f : 1.0f + 0.115f * s.levelDb * human + 0.04f * swayed)      // (a short note has a level of its own, see startAnew)
                                  * (1.0f + 0.029f * s.wanderLevel[2] * odds.wanderUnit)
                                  * (1.0f - 0.08f * drift * apart)
                                  * (1.0f - 0.115f * lean + 0.122f * lead * move * follow * apart * (1.0f - habit) + 0.059f * trem * light)
                                  * (1.0f + 0.1151f * bloomDb + 0.00663f * bloomDb * bloomDb)                  // (dB as a gain, near enough for 3 dB)
                                  * ((p.parts & AcousticPart::noiseOnly) != 0 ? 0.0f : 1.0f);
            if (byItself)
            {
                s.shape = opens * strokeGain * (1.0f + 0.585f * accent);
                ampTarget *= s.shape;
            }
            if (lively && joined == Joined::turned)
            {
                const float x = clampf (since / s.turnsIn, 0.0f, 1.0f);
                ampTarget *= 1.0f - kAliveTurn * alive * (1.0f - x * x * (3.0f - 2.0f * x));
            }
            if (frill != 0 || p.slideFrom != 0.0f) ampTarget *= frilled.level;
            if (touched)    ampTarget *= kTouchedLevel;
            ampStep[i] = (ampTarget - s.amp) / (float) n;

            // (the surface sound of a start too light for its speed, see strike: it is there within
            // a few thousandths of a second, stands for half of its 30 to 80 ms and is gone by their end)
            soft[i] = s.surface > 1.0e-4f || s.surfNow > 1.0e-4f;
            surfStep[i] = 0.0f;
            if (soft[i])
            {
                surfStep[i] = (s.surface - s.surfNow) * rates.surfaceA / (float) n;
                if (s.surfHold > 0.0f) s.surfHold -= dt;
                else
                {
                    s.surface *= std::exp (-dt / s.surfFall);
                    if (s.surface < 1.0e-4f) s.surface = 0.0f;
                }
            }
            else s.surfNow = 0.0f;

            // Rosin: the hiss of the hair on the string. More at the start of a stroke and when
            // the bow turns, more for an airy bow or one that is set near the bridge (by Position:
            // what a loud bow adds there is the grain's, below); it comes from the chair.
            const float airy = clampf (std::max ((0.55f - bowOwn) * (1.0f / 0.55f), (posOwn - contact - 0.5f) * 2.0f), 0.0f, 1.0f);
            // (up to 12 dB, as a power of two; the plain upper strings make 2 dB less of it than the wound lower ones)
            float colour = 1.993f * airy - 0.3322f * s.plain, fast = 1.0f;
            if (grainy)
            {
                // The grain: no stretch of hair holds as much rosin as the next, so the noise moves
                // by 2 dB up and down, slower than 25 Hz, every player's own. And it follows the
                // bow: more with its speed, and more where a hard bow sits near the bridge and the
                // width of the hair makes the string slip unevenly.
                colour += 0.16609640f * (s.grain[1] * odds.grainUnit * tex - 0.115f * tex * tex            // (dB as a power of two; the second term keeps the average where it was)
                                         + nearDb * clampf ((bowOwn - 0.55f) * 2.2f, 0.0f, 1.0f) * clampf ((posOwn - 0.5f) * 2.0f, 0.0f, 1.0f));
                fast = 1.0f + (hurry - 1.0f) * texed;
            }
            float hiss = s.onset * s.present * (1.0f + 2.2f * startNoise * s.starting + 1.5f * (1.0f + tipSide) * turn) * (1.0f + s.surfNow) * fast * std::exp2 (colour);
            // (the hair lands before the string sounds: that much of the noise does not wait for the tone, and it
            // is the string's own rattle, lower than the hiss of the rosin)
            if (alive > 0.0f && joined != Joined::slurred) hiss *= 1.0f + kAliveRubs * alive * std::exp (-std::max (0.0f, since) * (1.0f / kAliveRubsLast));
            if (p.begins.hiss > 1.0f)
            {
                const float lands = s.present * (p.begins.hiss - 1.0f) * startNoise * 4.0f * s.starting * (1.0f - s.starting) * fast * std::exp2 (colour) / std::max (level, 0.06f);
                landing = std::max (landing, lands / (hiss + lands + 1.0e-6f));
                hiss += lands;
            }
            if (byItself) hiss = s.onset * s.present * strokeGain * opens * (1.0f + 1.5f * (1.0f + tipSide) * turn) * (1.0f + s.surfNow) * fast * std::exp2 (colour);
            if (frill != 0 || p.slideFrom != 0.0f) hiss *= frilled.level;
            if (touched)    hiss *= kTouchedAir;
            noiseTarget[0] += hiss * s.panL;
            noiseTarget[1] += hiss * s.panR;
        }
        live = stillHere;
        if (bites && (first || strokesLeft)) renderStrokes (p, moment, inc, bus, strokes, n);

        // ---- The section behind them, and the stage (AcousticSection.h) ------------------
        // staged: some of what the players in front play goes to their desks on the stage.
        const int   behind  = human > 0.0f && ! thinned ? std::clamp (p.section, 0, p.quality <= 0 ? SectionPlayers::kRow : SectionPlayers::kMost) : 0;
        const bool  backed  = behind > 0 || section.playing();
        const float stageTo = clampf (p.stage, 0.0f, 1.0f);
        if (first) stageNow = stageTo;
        const bool  staged  = stageTo > 0.0f || stageNow > 0.0f, onDesks = staged || backed;
        const float inBack  = SectionPlayers::kSoft * SectionPlayers::kSoft * (first ? (float) behind : section.crowd());

        // More players do not make the note louder; a firmer bow does, a little.
        const float crowdTrim  = 1.0f / std::sqrt (std::max (1.0f, crowd + inBack));
        float normTarget = kLevel * (0.75f + 0.5f * bowBase) * swell * crowdTrim;
        if (first) normNow = normTarget;
        const float normStep = (normTarget - normNow) / (float) n;
        float lev = lastLevel;
        const float levStep = (level - lastLevel) / (float) n;
        lastLevel = level;

        // The rosin's hiss sits where the instrument sings (around 3 kHz on a violin), some 30 dB
        // under the tone at a natural bow (at Rosin 50 %; on a violin 27 to 33 dB, by the note),
        // 6 dB less on low notes, where there is nothing up there to cover it.
        // (The players behind have no noise of their own: those in front make theirs.)
        float hissLevel = kRosin * rosinTrim * rateTrim * clampf (p.rosin, 0.0f, 1.0f) * 2.0f * dbToGain (-6.0f * lowNote) * bowContact * crowdTrim;
        if (inBack > 0.0f) hissLevel *= std::sqrt ((crowd + inBack) / std::max (1.0f, crowd));
        float noiseStep[2];
        // (on the plain upper strings it sits a quarter higher than on the wound lower ones)
        const float hissHz = rosinHz * (1.0f + 0.25f * plainNote) / (1.0f + 1.5f * landing);
        if (std::abs (hissHz - noiseHz) > 1.0f) { noiseHz = hissHz; for (auto& b : noiseBand) b.set (sr, hissHz, 0.7f); }
        for (int c = 0; c < 2; ++c) noiseStep[c] = (noiseTarget[c] * hissLevel - noiseNow[c]) / (float) n;
        const bool hissing = several ? hissSoon : hissLevel > 0.0f || noiseNow[0] != 0.0f || noiseNow[1] != 0.0f;

        // ---- The instrument's bus (two of them where one instrument hands over to the next) ----
        // Every box makes some notes much louder than others (a note that sits on one of its
        // resonances). A player evens most of that out with the bow, and so does this: the note's
        // colour keeps what the box does to it, its loudness only a part.
        const auto& levels = AcousticBodies::noteLevels();
        const float seenAs = pitchSlow + clampf (p.size, -1.0f, 1.0f) * 3.156f;    // (a larger box: as if the note were higher)
        // (Where two instruments share a note, their boxes get the same players and mostly agree:
        // the two add up as one sound, so the shares add up to one. Measured: with shares of equal
        // power the notes at each hand-over came out 3 dB louder than their neighbours.)
        // (A note with a hard start is over before the two have found together, and came out up to 3 dB
        // softer there: it gets half of that back.)
        const float meet = byItself ? 2.0f / (1.0f + std::sqrt (between * between + (1.0f - between) * (1.0f - between))) : 1.0f;
        using Played = AcousticBodies::NoteLevels::Played;
        const auto manner = touched ? Played::touched : Played::bowed;
        // (how far the box of a family is turned into its second one, see AcousticBodies::isFull)
        const float secondA = lower == AcousticBodies::kViolins ? p.bright : p.low, secondB = lower + 1 == AcousticBodies::kViolins ? p.bright : p.low;
        const float waTarget = (1.0f - between) * levels.gainFor (lower, seenAs, secondA, manner) * meet;
        const float wbTarget = between * levels.gainFor (lower + 1, seenAs, secondB, manner) * meet;
        if (first) { waNow = waTarget; wbNow = wbTarget; glNow = gainL; grNow = gainR; }
        const float waStep = (waTarget - waNow) / (float) n, wbStep = (wbTarget - wbNow) / (float) n;
        const float glStep = (gainL - glNow) / (float) n,    grStep = (gainR - grNow) / (float) n;
        const bool  toA = waTarget > 1.0e-4f || waNow > 1.0e-4f, toB = wbTarget > 1.0e-4f || wbNow > 1.0e-4f;
        if (ahead == nullptr)
        {
            if (toA) bus.open (lower);
            if (toB) bus.open (lower + 1);
        }
        float* al = ahead != nullptr ? ahead->l[0] : bus.l[lower];     float* ar = ahead != nullptr ? ahead->r[0] : bus.r[lower];
        float* bl = ahead != nullptr ? ahead->l[1] : bus.l[lower + 1]; float* br = ahead != nullptr ? ahead->r[1] : bus.r[lower + 1];

        // What of the note goes round the small resonances of its box: its overtones. A note's
        // fundamental is its loudness and its place on the stage, and both would sway with every
        // wave of a vibrato if it went round too (measured on high notes: by up to 9 dB, and from
        // one side to the other). So the note passes a high-pass at twice its pitch on its way there.
        const bool overA = toA && ((lower == AcousticBodies::kViolins ? p.wood : p.low) > 0.0f || p.body > 0.0f);
        const bool overB = toB && ((lower + 1 == AcousticBodies::kViolins ? p.wood : p.low) > 0.0f || p.body > 0.0f);
        const bool over  = overA || overB;
        if (over && (first || pitchSlow != overPitch))
        {
            overPitch = pitchSlow;
            const float g = std::tan (kPi * std::min (AcousticBodies::kOverFrom * (lively ? 1.0f - kAliveUnder * alive : 1.0f) * f0, 0.4f * sr) / sr), k = 1.0f / AcousticBodies::kOverQ;
            overA1 = 1.0f / (1.0f + g * (g + k));
            overA2 = g * overA1;
            overA3 = g * overA2;
        }
        if (! over) for (auto& z : overZ) z = 0.0f;
        float* aol = ahead != nullptr ? ahead->overL[0] : bus.overL[lower];     float* aor = ahead != nullptr ? ahead->overR[0] : bus.overR[lower];
        float* bol = ahead != nullptr ? ahead->overL[1] : bus.overL[lower + 1]; float* bor = ahead != nullptr ? ahead->overR[1] : bus.overR[lower + 1];
        if (ahead != nullptr)
        {
            ahead->lower = lower; ahead->at = 0; ahead->left = n;
            ahead->to[0] = toA; ahead->to[1] = toB; ahead->over[0] = overA; ahead->over[1] = overB;
            ahead->desks[0] = ahead->desks[1] = false;
            if (toA) { std::fill (al, al + n, 0.0f); std::fill (ar, ar + n, 0.0f); }
            if (toB) { std::fill (bl, bl + n, 0.0f); std::fill (br, br + n, 0.0f); }
            if (overA) { std::fill (aol, aol + n, 0.0f); std::fill (aor, aor + n, 0.0f); }
            if (overB) { std::fill (bol, bol + n, 0.0f); std::fill (bor, bor + n, 0.0f); }
        }

        // The desks: what they play in this block, all of the note's level in it. A desk in front has the
        // hiss of its bows too; one player alone sits at the first two desks as a soloist (in the middle), or
        // in the chair of a quartet.
        static_assert (SectionBus::kDesks == Four::kSize);
        float seats[kSpan][SectionBus::kDesks];
        float deskOf[kMaxPlayers][SectionBus::kDesks], hissOf[2][SectionBus::kDesks];
        float closeNow = 1.0f, closeStep = 0.0f, farNow = 0.0f, farStep = 0.0f;
        if (onDesks)
        {
            for (auto& row : seats) for (auto& v : row) v = 0.0f;
            for (auto& row : deskOf) for (auto& v : row) v = 0.0f;
            for (auto& row : hissOf) for (auto& v : row) v = 0.0f;
        }
        sits = false;
        if (staged)
        {
            constexpr float kHalf = 0.70710678f;
            if (first) chair = count == 1 && alone <= 0.0f && p.chairs != nullptr ? p.chairs->take (pitchIn) : -1;
            sits = chair >= 0 && count == 1;
            if (chair >= 0 && count == 1)
            {
                if (! released) p.chairs->stay (chair);
                for (auto& row : deskOf) row[chair] = 1.0f;
                hissOf[0][chair] = hissOf[1][chair] = kHalf;
            }
            else
            {
                if (count == 1) for (auto& row : deskOf) row[0] = row[1] = kHalf;
                else            for (int i = 0; i < kMaxPlayers; ++i) deskOf[i][i & (SectionBus::kDesks - 1)] = 1.0f;
                hissOf[0][0] = hissOf[1][1] = kHalf;
            }
            // (as loud from there as from close by, and in between)
            const float from = stageNow * (kPi * 0.5f), to = stageTo * (kPi * 0.5f);
            closeNow = std::cos (from); closeStep = (std::cos (to) - closeNow) / (float) n;
            farNow   = std::sin (from); farStep   = (std::sin (to) - farNow) / (float) n;
            stageNow = stageTo;
        }

        const bool  fading = fade[0] != 0.0f || fade[1] != 0.0f;

        // Alive: the wave of a player comes off a string under a bow (BowedString.h), one string from note to note. It
        // is stepped twice a sample, or once where the rate is high enough by itself.
        const int   steps    = sr < 64000.0f ? 2 : 1;
        const float fingers1 = 1.0f - std::exp (-(float) kStringAims / (kStringMoves * sr));
        if (lively && first) for (auto& four : bowed) four.setRate ((float) steps * sr);
        if (lively) for (int i = 0; i < run; ++i)
        {
            auto& s = players[(size_t) i];
            if (! s.strung || (first && joined == Joined::no))
            {
                bowed[(size_t) (i / 4)].start (i % 4, (float) steps / inc[i]);
                s.strung = true; s.halfPeriod = 0.5f / inc[i]; s.placeMiddle = s.beta;
                s.bowRuns = s.pullWas = s.thick1 = s.thick2 = s.airy = 0.0f;
            }
            if (first)
            {
                s.bowWeight = clampf (BowedStrings::kWeight * std::exp2 (kStringWeights * rng11.nextBipolar()), BowedStrings::kLeastWeight, BowedStrings::kMostWeight);
                s.bowGains  = std::exp2 (kStringGains * rng11.nextBipolar()) / (kStringTurns * (float) steps * sr);
            }
            // (a thick string gives less of the middle: a bell at kStringHeavyHz, deeper by kStringHeavy dB an octave)
            const float down = std::max (-0.5f, std::log2 (440.0f / (inc[i] * sr))), g = dbToGain (-0.5f * kStringHeavy * down);
            const float w = kTwoPi * std::min (kStringHeavyHz / sr, 0.4f), al = std::sin (w) * (0.5f / 0.7f), a0 = 1.0f / (1.0f + al / g);
            heavy[i][0] = (1.0f + al * g) * a0; heavy[i][1] = -2.0f * std::cos (w) * a0; heavy[i][2] = (1.0f - al * g) * a0; heavy[i][3] = (1.0f - al / g) * a0;
        }
        const float airyA = 1.0f - std::exp (-kTwoPi * std::min (0.4f, kStringAirHz / sr));

        float pulls[kMaxPlayers][kControlBlock];
        if (lively) for (int from = 0; from < run; from += Four::kSize)
        {
            const int here = std::min (Four::kSize, run - from);
            auto&     four = bowed[(size_t) (from / 4)];
            float to[4] = {}, gains[4] = {}, runs[4] = {}, was[4] = {}, weight[4] = {}, places[4] = {};
            for (int i = 0; i < here; ++i)
            {
                const auto& s = players[(size_t) (from + i)];
                to[i] = s.struck ? s.bowDir : 0.0f; gains[i] = s.bowGains; runs[i] = s.bowRuns; was[i] = s.pullWas;
            }
            const Four  toNow = Four::from (to), gain = Four::from (gains);
            Four        runsNow = Four::from (runs), before = Four::from (was);
            // What becomes of the pull: the thick string, the corner of the wave, its level, and what drifts and falls (see above).
            const auto of = [&] (auto what) { float x[4] = {}; for (int i = 0; i < here; ++i) x[i] = what (from + i); return Four::from (x); };
            const auto own = [&] (float Player::* what) { return of ([&] (int i) { return players[(size_t) i].*what; }); };
            const auto keep = [&] (float Player::* what, Four v) { float x[4]; v.to (x); for (int i = 0; i < here; ++i) players[(size_t) (from + i)].*what = x[i]; };
            const Four h0 = of ([&] (int i) { return heavy[i][0]; }), h1 = of ([&] (int i) { return heavy[i][1]; }), h2 = of ([&] (int i) { return heavy[i][2]; }), h3 = of ([&] (int i) { return heavy[i][3]; });
            const Four aSteps = of ([&] (int i) { return aStep[i]; }), ampSteps = of ([&] (int i) { return ampStep[i]; }), edge = own (&Player::edge), tiltGain = own (&Player::tiltGain);
            Four thick1 = own (&Player::thick1), thick2 = own (&Player::thick2), airy = own (&Player::airy), a = own (&Player::a), lp1 = own (&Player::lp1), lp2 = own (&Player::lp2), amp = own (&Player::amp);
            Four edgeLp = own (&Player::edgeLp), tiltLp = own (&Player::tiltLp), fell1 = own (&Player::fell1), fell2 = own (&Player::fell2);
            float over[kControlBlock][4], cycles[kControlBlock][4];
            bool  bitten = false;
            for (int i = 0; i < here; ++i) bitten = bitten || players[(size_t) (from + i)].biteLeft > 0 || players[(size_t) (from + i)].cycle != 1.0f;
            for (int i = 0; i < here; ++i)
            {
                // (the bite of a hard start: every second cycle comes out weaker, see strike)
                auto& s = players[(size_t) (from + i)];
                for (int k = 0; k < n; ++k)
                {
                    s.phase += inc[from + i];
                    if (s.phase >= 1.0f)
                    {
                        s.phase -= 1.0f;
                        if (s.biteLeft > 0) { --s.biteLeft; s.cycle = (s.biteLeft & 1) != 0 ? 1.0f - s.biteDepth : 1.0f; }
                    }
                    if (bitten) cycles[k][i] = s.cycle;
                }
            }
            if (bitten) for (int k = 0; k < n; ++k) for (int i = here; i < 4; ++i) cycles[k][i] = 1.0f;
            for (int k = 0; k < n; ++k)
            {
                if (k % kStringAims == 0) for (int i = 0; i < here; ++i)
                {
                    auto& s = players[(size_t) (from + i)];
                    s.beta       += (float) std::min (kStringAims, n - k) * betaStep[from + i];
                    s.halfPeriod += fingers1 * (0.5f / inc[from + i] - s.halfPeriod);
                    places[i] = std::min (BowedStrings::kFarthest, 0.6f * (s.placeMiddle + kStringStrays * (s.beta - s.placeMiddle)) + 0.03f);
                    weight[i] = std::max (s.bowWeight, BowedStrings::lightest (places[i]));
                    four.aim (i, 2.0f * (float) steps * s.halfPeriod, places[i]);
                }
                // (a slow bow lies lighter on the string: about as the 0.6th power of its speed)
                const auto pull = [&]
                {
                    runsNow = runsNow + greater (Four (0.0f) - gain, lesser (gain, toNow - runsNow));
                    const Four speed = lesser (abs (runsNow), 1.0f), half = root (speed);
                    return four.step (here, runsNow, Four::from (weight) * (Four (kStringRests) + Four (1.0f - kStringRests) * half * (Four (0.87f) + Four (0.13f) * speed)));
                };
                Four y;
                if (steps == 2) { const Four one = pull(), two = pull(); y = Four (0.25f) * before + Four (0.5f) * one + Four (0.25f) * two; before = two; }
                else            y = pull();
                y = y * Four (2.0f) * Four::from (places);
                const Four wide = h0 * y + thick1;
                thick1 = h1 * (y - wide) + thick2; thick2 = h2 * y - h3 * wide;
                airy = airy + airyA * (wide - airy);
                Four pulled = wide + kStringAir * (wide - airy);
                if (bitten) pulled = pulled * Four::from (cycles[k]);
                a = a + aSteps; amp = amp + ampSteps;
                lp1 = lp1 + a * (pulled - lp1); lp2 = lp2 + a * (lp1 - lp2);
                (lp2 * amp).to (over[k]);
            }
            for (int i = 0; i < here; ++i)
            {
                // The overtones that drift: bands side by side, four at a time.
                auto& s = players[(size_t) (from + i)];
                Four sums[kControlBlock];
                for (int k = 0; k < n; ++k) sums[k] = 0.0f;
                // (all sixteen in one go: each waits for its own sample before, and the four fours fill each other's waiting)
                static_assert (kOwnBands == 16);
                {
                    const auto from4 = [] (const auto& x, int by) { return Four::from (x.data() + by); };
                    Four g[4], a1[4], damp[4], step[4], one[4], two[4], gainNow[4];
                    for (int q = 0; q < 4; ++q)
                    {
                        g[q] = from4 (s.ownG, 4 * q); a1[q] = from4 (s.ownA, 4 * q); damp[q] = from4 (s.ownK, 4 * q); step[q] = from4 (s.ownStep, 4 * q);
                        one[q] = from4 (s.ownRing, 4 * q); two[q] = from4 (s.ownRing, kOwnBands + 4 * q); gainNow[q] = from4 (s.ownGain, 4 * q);
                    }
                    for (int k = 0; k < n; ++k)
                    {
                        const Four in = over[k][i];
                        Four sum = sums[k];
                        for (int q = 0; q < 4; ++q)
                        {
                            const Four v1 = a1[q] * (one[q] + g[q] * (in - two[q]));
                            const Four v2 = two[q] + g[q] * v1;
                            one[q] = v1 + v1 - one[q]; two[q] = v2 + v2 - two[q];
                            gainNow[q] = gainNow[q] + step[q];
                            sum = sum + gainNow[q] * damp[q] * v1;
                        }
                        sums[k] = sum;
                    }
                    for (int q = 0; q < 4; ++q) { one[q].to (s.ownRing.data() + 4 * q); two[q].to (s.ownRing.data() + kOwnBands + 4 * q); gainNow[q].to (s.ownGain.data() + 4 * q); }
                }
                for (int k = 0; k < n; ++k) over[k][i] += sums[k].sum();
            }
            for (int k = 0; k < n; ++k)
            {
                Four v = Four::from (over[k]);
                edgeLp = edgeLp + edgeA * (v - edgeLp); v = v + edge * (v - edgeLp);
                tiltLp = tiltLp + tiltA * (v - tiltLp); v = v + tiltGain * (v - tiltLp);
                fell1 = fell1 + fellA * (v - fell1); fell2 = fell2 + fellA * (fell1 - fell2);
                v = v + fellMix * (fell2 - v);
                v.to (over[k]);
                for (int i = 0; i < here; ++i) pulls[from + i][k] = over[k][i];
            }
            runsNow.to (runs); before.to (was);
            for (int i = 0; i < here; ++i) { auto& s = players[(size_t) (from + i)]; s.bowRuns = runs[i]; s.pullWas = was[i]; }
            keep (&Player::thick1, thick1); keep (&Player::thick2, thick2); keep (&Player::airy, airy); keep (&Player::a, a); keep (&Player::lp1, lp1); keep (&Player::lp2, lp2); keep (&Player::amp, amp); keep (&Player::edgeLp, edgeLp); keep (&Player::tiltLp, tiltLp); keep (&Player::fell1, fell1); keep (&Player::fell2, fell2);
        }

        for (int k = 0; k < n; ++k)
        {
            float left = 0.0f, right = 0.0f;
            Four  seat = 0.0f;
            for (int i = 0; i < run; ++i)
            {
                auto& s = players[(size_t) i];
                const float d = s.inc += incStep[i];
                // The string's pull on the bridge is a sawtooth: it follows the bow, then snaps
                // back. Minus its shifted copy (see the bow's place above); both band-limited.
                float v;
                if (lively) v = pulls[i][k];
                else
                {
                    s.beta += betaStep[i];
                    float y = 2.0f * s.phase - 1.0f - polyBlep (s.phase, d);
                    float shifted = s.phase + s.beta;
                    if (shifted >= 1.0f) shifted -= 1.0f;
                    y -= comb[i] * (2.0f * shifted - 1.0f - polyBlep (shifted, d));
                    if (soft[i])
                    {
                        // Too light for its speed, the bow lets the string slip twice in a cycle: the
                        // note loses half of itself to its octave (one more wave, for a few hundredths of a second).
                        s.surfNow += surfStep[i];
                        float twice = s.phase + s.phase;
                        if (twice >= 1.0f) twice -= 1.0f;
                        y += s.surfNow * (0.6f * (2.0f * twice - 1.0f - polyBlep (twice, d + d)) - 0.5f * y);
                    }
                    s.phase += d;
                    if (s.phase >= 1.0f)
                    {
                        s.phase -= 1.0f;
                        // (the bite of a hard start: every second cycle comes out weaker, see strike)
                        if (s.biteLeft > 0) { --s.biteLeft; s.cycle = (s.biteLeft & 1) != 0 ? 1.0f - s.biteDepth : 1.0f; }
                    }

                    s.a   += aStep[i];
                    s.lp1 += s.a * (y * s.cycle - s.lp1);
                    s.lp2 += s.a * (s.lp1 - s.lp2);
                    s.amp += ampStep[i];
                    v = s.lp2 * s.amp;
                }
                left  += v * s.panL;
                right += v * s.panR;
                if (staged) seat = seat + v * Four::from (deskOf[i]);
            }

            if (hissing)
            {
                noiseNow[0] += noiseStep[0];
                noiseNow[1] += noiseStep[1];
                // (drawn already for all but the last of several blocks, see above)
                const int   h  = 2 * k;
                const float nl = noiseBand[0].process (h < drawn ? hissDrawn[h] : rng.nextBipolar());
                const float nr = noiseBand[1].process (h < drawn ? hissDrawn[h + 1] : rng.nextBipolar());
                left  += nl * noiseNow[0];
                right += nr * noiseNow[1];
                if (staged) seat = seat + (nl * noiseNow[0] * Four::from (hissOf[0]) + nr * noiseNow[1] * Four::from (hissOf[1]));
            }

            lev += levStep;  normNow += normStep;  glNow += glStep;  grNow += grStep;  waNow += waStep;  wbNow += wbStep;
            float g = lev * normNow;
            if (staged)
            {
                closeNow += closeStep;
                farNow   += farStep;
                (seat * (g * farNow)).to (seats[k]);
                g *= closeNow;
            }
            float outL = left * g * glNow + 1.0e-18f, outR = right * g * grNow + 1.0e-18f;
            if (fading) { fade[0] *= fadeFall; fade[1] *= fadeFall; outL += fade[0]; outR += fade[1]; }
            if (k == n - 1) { lastOut[0] = outL; lastOut[1] = outR; }
            if (ahead != nullptr) { ahead->out[k][0] = outL; ahead->out[k][1] = outR; }
            if (toA) { al[k] += outL * waNow; ar[k] += outR * waNow; }
            if (toB) { bl[k] += outL * wbNow; br[k] += outR * wbNow; }
            if (over)
            {
                const float kq = 1.0f / AcousticBodies::kOverQ;
                float v3 = outL - overZ[1], v1 = overA1 * overZ[0] + overA2 * v3, v2 = overZ[1] + overA2 * overZ[0] + overA3 * v3;
                overZ[0] = 2.0f * v1 - overZ[0];
                overZ[1] = 2.0f * v2 - overZ[1];
                const float highL = outL - kq * v1 - v2;
                v3 = outR - overZ[3]; v1 = overA1 * overZ[2] + overA2 * v3; v2 = overZ[3] + overA2 * overZ[2] + overA3 * v3;
                overZ[2] = 2.0f * v1 - overZ[2];
                overZ[3] = 2.0f * v2 - overZ[3];
                const float highR = outR - kq * v1 - v2;
                if (overA) { aol[k] += highL * waNow; aor[k] += highR * waNow; }
                if (overB) { bol[k] += highL * wbNow; bor[k] += highR * wbNow; }
            }
        }
        if (! hissing) { noiseNow[0] = noiseNow[1] = 0.0f; }
        if (backed)
        {
            // The players behind have the same string and bow as those in front, without what makes each of
            // these a person: the middle of all of them.
            const auto& s = players[0];
            const float beta = (1.0f / 12.0f) * std::exp2 (posMid < 0.5f ? 1.2630344f * (1.0f - 2.0f * posMid) : -1.0588936f * (2.0f * posMid - 1.0f));
            SectionPlayers::Moment m;
            m.comb = 0.5f - 0.2f * posMid;
            const float combNorm = 1.0f / std::sqrt (1.0f + m.comb * m.comb - 2.0f * m.comb * (1.0f - 6.0f * beta + 6.0f * beta * beta));
            const float open = touched ? (AcousticStrings::kTouchedCorner + 0.5f * (bow - 0.55f)) * std::exp2 ((posMid - 0.5f) * 0.8f) * f0
                                       : 3.0f * std::exp2 (bow * 3.737f + (posMid - 0.5f) * 1.6f) * f0 * lowBoost;
            const float corner = open * ringDark * s.tone * coreTone;
            m.corner   = std::min (12000.0f, corner * brightCap / std::sqrt (corner * corner + brightCap * brightCap));
            m.beta     = beta;
            m.count    = behind;           m.first   = first && ! isAgain;
            m.seconds  = seconds;          m.dt      = dt;
            m.human    = human;            m.wanders = wanders;            m.apart = p.apart;
            m.alive    = alive;            m.anew = joined != Joined::slurred;
            m.hz       = fingers;          m.level   = leaves;          m.leaders = std::max (1, run);
            m.vibHz    = vibHz;            m.vibWidth = vibWidth;       m.vibSpeed = p.vibratoRate;
            m.vibCents = vibCents * (1.0f - 0.6667f * s.open);
            m.catches  = catchT;
            m.loud     = SectionPlayers::kSoft * level * normNow * combNorm * (byItself ? s.shape : 1.0f) * (touched ? kTouchedLevel : 1.0f)
                       * ((p.parts & AcousticPart::noiseOnly) != 0 ? 0.0f : 1.0f);
            section.render (m, seats, n);
        }
        if (onDesks)
        {
            // From the desks into the boxes of the stage: evened out against those, and a note that is panned
            // sounds more from the desks on that side.
            const auto& there = SectionStage::noteLevels();
            const float daTo = (1.0f - between) * there.gainFor (lower, seenAs, touched) * meet, dbTo = between * there.gainFor (lower + 1, seenAs, touched) * meet;
            if (first) { daNow = daTo; dbNow = dbTo; }
            for (int which = 0; which < 2; ++which)
            {
                const float to = which == 0 ? daTo : dbTo;
                float& now = which == 0 ? daNow : dbNow;
                if (to > 1.0e-4f || now > 1.0e-4f)
                {
                    if (ahead == nullptr) desks.open (lower + which);
                    auto* out = ahead != nullptr ? ahead->desk[which] : desks.x[lower + which];
                    if (ahead != nullptr) { ahead->desks[which] = true; for (int k = 0; k < n; ++k) std::fill (out[k], out[k] + SectionBus::kDesks, 0.0f); }
                    const float step = (to - now) / (float) n;
                    float w = now, gl = glNow - glStep * (float) n, gr = grNow - grStep * (float) n;
                    float sits[2][SectionBus::kDesks];                       // (1 for the desks on the left, 1 for those on the right)
                    for (int d = 0; d < SectionBus::kDesks; ++d) { const bool left = SectionStage::kSide[d] < 0.0f; sits[0][d] = left ? 1.0f : 0.0f; sits[1][d] = left ? 0.0f : 1.0f; }
                    const Four onLeft = Four::from (sits[0]), onRight = Four::from (sits[1]);
                    for (int k = 0; k < n; ++k)
                    {
                        w += step; gl += glStep; gr += grStep;
                        (Four::from (out[k]) + Four::from (seats[k]) * (w * gl * onLeft + w * gr * onRight)).to (out[k]);
                    }
                }
                now = to;
            }
            for (int d = 0; d < SectionBus::kDesks; ++d) deskLast[d] = seats[n - 1][d] * (daNow + dbNow) * (SectionStage::kSide[d] < 0.0f ? glNow : grNow);
        }
        if (fading) for (auto& f : fade) if (std::abs (f) < 1.0e-7f) f = 0.0f;
        for (auto& z : overZ) if (std::abs (z) < 1.0e-15f) z = 0.0f;      // (a note that fades must end at nothing)
    }

public:
    /** Where a note sits among the instruments: 0 basses, 1 cellos, 2 violas, 3 violins. By key
        the basses play below C2, the cellos from C2, the violas from G3, the violins from D4,
        handing over across five semitones. (Middle C is C4 here, MIDI note 60.) */
    static float placeOf (int instrument, float pitch) noexcept
    {
        switch ((AcousticInstrument) instrument)
        {
            case AcousticInstrument::violins: return 3.0f;
            case AcousticInstrument::violas:  return 2.0f;
            case AcousticInstrument::cellos:  return 1.0f;
            case AcousticInstrument::basses:  return 0.0f;
            case AcousticInstrument::orchestra: case AcousticInstrument::count: default: break;      // (by key)
        }
        auto step = [] (float x) noexcept { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); };
        return step ((pitch - 33.5f) * 0.2f) + step ((pitch - 52.5f) * 0.2f) + step ((pitch - 59.5f) * 0.2f);
    }

    /** Where a player's bow stands, 0 at the frog .. 1 at the tip, and which way it goes (for the
        picture in the window, and for the tests). */
    float bowPlace (int player) const noexcept    { return players[(size_t) std::clamp (player, 0, kMaxPlayers - 1)].bowAt; }
    bool  bowGoesDown (int player) const noexcept { return players[(size_t) std::clamp (player, 0, kMaxPlayers - 1)].bowDir > 0.0f; }
    int   playersNow() const noexcept             { return live; }
    /** A short stroke or a pluck has rung out: nothing more comes from this note, though its key may still be down. */
    bool  isOver() const noexcept                 { return done; }
    /** How long a note that falls still sounds after its key is let go, in seconds (0: it does not fall).
        The voice keeps the note for that long, whatever Release says. */
    float fallTime() const noexcept               { return frill == (int) AcousticFrill::fall ? fallWaits + (0.2f + 0.2f * frillFar) * 1.25f * frillTakes + 0.06f : 0.0f; }
    /** What the ornament makes of the note now: how far it is off its pitch, in semitones, and how much
        of its level is left (the first player's; for what plays along under the players, and for the tests). */
    struct Ornament { float semis = 0.0f, level = 1.0f; };
    Ornament ornamentNow() const noexcept         { return { led.semis, grown != 0.0f ? led.level * dbToGain (grown) : led.level }; }
    /** How far off the note an ornament has one player's finger now, in semitones (for the tests). */
    float fingerOff (int player) const noexcept   { return players[(size_t) std::clamp (player, 0, kMaxPlayers - 1)].off; }
    /** Which instrument plays the note: 0 basses .. 3 violins, in between where one hands over to the next. */
    float instrumentNow() const noexcept          { return placeNow; }

    /** How long the note rings once the bow has left, against the release time of its volume
        envelope: shorter the higher up its string the note is stopped, two and a half times as
        long on the open bottom string, shorter on gut and longer on steel. (The voice sets the
        release of the note's envelope by it: Release is the ring of an Even string, or of a
        stopped string with a synthetic core.) */
    float ringTime() const noexcept               { return ringNow; }
    /** How long a pluck rings on (or a string that the wood has struck), in seconds, however short its key: nobody
        stops a violin's pluck, it is over too soon. On a bass the key says how long a note is. The voice starts
        the release of its envelope no sooner than that. */
    float ringsAtLeast() const noexcept
    {
        if (! isPlucked (how)) return 0.0f;
        return StrokeBook::at (placeNow)[how == (int) AcousticArticulation::colLegno ? StrokeBook::stickLeast : how == (int) AcousticArticulation::snapPizzicato ? StrokeBook::snapLeast : StrokeBook::fingerLeast];
    }
    /** The string a player has the note on in one of the instruments: 0 the thickest .. 3 (for the tests). */
    int   stringOf (int player, int family) const noexcept
    {
        return players[(size_t) std::clamp (player, 0, kMaxPlayers - 1)].string[(size_t) std::clamp (family, 0, kFamilies - 1)];
    }

    // The level of the engine against the string machine (the median dry Strings preset), and of
    // the rosin against the tone (some 30 dB under it on a violin at Rosin 50 %): both set by measurement.
    static constexpr float kLevel = 0.33f;
    static constexpr float kRosin = 0.05f;

private:
    enum class Shift { one, old, next };       // how a hand gets to its next note: see slides
    struct Player
    {
        AnalogDrift drift;
        float phase = 0.0f, beta = 1.0f / 12.0f, lp1 = 0.0f, lp2 = 0.0f, a = 0.0f, amp = 0.0f, onset = 0.0f, present = 0.0f;
        float vibPhase = 0.0f, starting = 1.0f, panL = 1.0f, panR = 1.0f;
        float inc = 0.0f, drifted = 0.0f;      // how far the wave goes in a sample now, and where the slow drift of this player stands
        float wanderPitch[3] = { 0.0f, 0.0f, 0.0f }, wanderLevel[3] = { 0.0f, 0.0f, 0.0f };
        // what the instrument sends from another part of its box (Alive): how far behind the string it is, in cycles, and what moves that
        std::array<float, kOwnBands> ownSlow {}, ownFast {}, ownSin {}, ownCos {}, ownGain {}, ownStep {}, ownG {}, ownA {}, ownK {};      // (alive: see kOwnDb)
        std::array<float, 2 * kOwnBands> ownRing {};
        float ownBy = 1.0f, setsAt = 0.0f;
        // (alive: the player's string, see BowedString.h and kStringTurns)
        bool  strung = false;
        float halfPeriod = 100.0f, bowRuns = 0.0f, bowGains = 0.001f, bowWeight = 0.0f, placeMiddle = 0.1f, pullWas = 0.0f, thick1 = 0.0f, thick2 = 0.0f, airy = 0.0f;
        Shift shift = Shift::one; float slideLate = 0.0f, slideTakes = 0.1f, slideFar = 0.5f, slideDip = 0.0f;     // see slides
        float aliveSlow[2] = { 0.0f, 0.0f }, aliveFine[2] = { 0.0f, 0.0f }, aliveWay[2] = { 0.0f, 0.0f }, edge = 0.0f, edgeLp = 0.0f, tilts = 0.0f, fell1 = 0.0f, fell2 = 0.0f, fineBy = 1.0f, bites = 1.0f, turnsIn = 0.01f, tiltGain = 0.0f, tiltLp = 0.0f;
        float tuning = 0.0f, vibRate = 0.0f, vibDepth = 0.0f, vibDelay = 0.0f, entry = 0.0f, levelDb = 0.0f, bowOff = 0.0f, posOff = 0.0f, startCents = 0.0f;
        // the person (readAnew): how far the bow is tilted onto the edge of its hair (0 flat .. 1), how crooked it is drawn
        // (-1 .. 1: the bow then wanders along the string as it travels), how much the instrument moves where it rests on
        // the player (0 .. 1) and where it is in that swaying, and how this player's own box differs (-1 .. 1)
        float tilt = 0.0f, skew = 0.0f, hold = 0.0f, sway = 0.0f, swayHz = 0.3f, box = 0.0f;
        // the bow: where it stands on the hair (0 frog .. 1 tip), which way it goes (+1 down-bow,
        // toward the tip), where this stroke ends, and how quick this player's bow is (-1 .. 1)
        float bowAt = 0.1f, bowDir = 1.0f, bowEnd = 0.9f, pace = 0.0f;
        float turnAge = -1.0f, changeLen = 0.05f, changeDip = 0.37f, leadHeld = 0.0f;      // the turn: seconds into it (-1: none), how long, how deep
        float tremble = 0.0f, tremPhase = 0.0f, tremHz = 13.0f;                            // the bounce of stick and hair after a start or turn
        float surface = 0.0f, surfNow = 0.0f, surfHold = 0.0f, surfFall = 0.01f;           // a start too light for its speed: how much, how long it stands (s), how fast it then goes (s)
        float cycle = 1.0f, biteDepth = 0.0f, biteCents = 0.0f;                            // a start too heavy for it
        float jitter[3] = { 0.0f, 0.0f, 0.0f }, grain[2] = { 0.0f, 0.0f };
        // the string the note lies on in each of the instruments (settled when the note starts), and
        // what it does to the note: the colour of its tone, how thick it is, whether it is one of the
        // plain upper strings, how high up a thick string the note is stopped, whether it is the
        // open bottom string, and how long it rings (see render)
        int   string[kFamilies] = { 0, 0, 0, 0 };
        float tone = 1.0f, thick = 0.5f, plain = 0.0f, high = 0.0f, open = 0.0f, rings = 1.0f;
        // a soloist's habits: how long the bloom of this note takes and how deep it is, the drift of
        // the vibrato's speed, seconds since the stroke began, the depth of the next turn's dip in dB
        float bloomIn = 0.75f, bloomDb = 1.75f, vibLife[2] = { 0.0f, 0.0f }, sinceStroke = 0.0f, easeHeld = 0.0f, dipDb = 4.0f;
        int   biteLeft = 0, biteTotal = 1;
        bool  flipped = false, struck = false, firstStroke = true;
        // a short stroke: how long the bow stays on the string (seconds), and what the stroke does to the
        // level now (see render)
        float contact = 0.1f, shape = 1.0f;
        // The string of the short strokes and the hand that plays it (AcousticStrokes.h). A finger: how late it
        // comes, its place on the string and where its flesh rounds the pluck off (Hz). How long the string
        // rings against the book, and the pitch that was last worked out for. How loud it is now (loudness),
        // and what that was multiplied by on its way out. sounds: there is something to hear, or still to come
        // (yetToCome); stopped: the bow has come to rest on it.
        StrokeString wire;
        ShortStroke  hand;
        float lateBy = 0.0f, place = 0.27f, flesh = 2000.0f, longer = 1.0f, ringAt = 0.0f, strokeAmp = 0.0f, loudness = 0.0f, wentOutBy = 0.0f;
        bool  sounds = false, yetToCome = false, stopped = false;
        // The player beside, at the same desk: the same stroke once more, some thousandths of a second later
        // (now, and in the end: two bows drift apart), from the next chair.
        float* beside = nullptr;
        float  besideBy = 0.0f, besideTo = 0.0f, besideL = 1.0f, besideR = 1.0f;
        // where this player's finger is (see fingerAt), and how far off that the ornament has it now; this
        // player's own way with an ornament: how much slower than the book, how much further; a trill: where in
        // its round it is, and where the finger is on its way
        float at = 60.0f, off = 0.0f, slower = 1.0f, further = 1.0f, trillAt = 0.0f, trill = 0.0f;
        // a tremolo: this player's strokes per second, those of this stroke, where in a stroke the note sets in (0 and 1 are the turns), and how long this stroke lasts
        float shakeOwn = 11.0f, shakeHz = 11.0f, shakeAt = 0.0f, strokeSeconds = 0.09f;
    };

    /** A stroke that starts itself. contact and contactRange: how long the bow stays on the string
        (low instruments take the longer end); of a marcato, how long its start lasts. quick: how fast
        the held note under a marcato catches, against another one. force: how much harder it starts than
        its velocity says. speed: of the bow, against a sustained one. home: where on the hair it is
        played. most: how much of the time from stroke to stroke the bow may stay on the string. (What
        the strokes are made of besides stands in planFor.) */
    struct Gesture { float contact, contactRange, quick, force, speed, home, most; };
    static constexpr Gesture kSustained { 0.0f,   0.0f,  1.0f,  0.0f, 1.0f, 0.5f,  1.0f };
    static constexpr Gesture kStaccato  { 0.105f, 0.05f, 1.0f,  0.0f, 1.6f, 0.55f, 0.65f };
    static constexpr Gesture kSpiccato  { 0.08f,  0.08f, 1.0f,  0.0f, 1.4f, 0.38f, 0.55f };
    static constexpr Gesture kMarcato   { 0.13f,  0.08f, 0.45f, 0.3f, 1.2f, 0.5f,  1.0f };
    static constexpr Gesture kPlucked   { 0.0f,   0.0f,  1.0f,  0.0f, 1.0f, 0.5f,  1.0f };

    // Seconds between the first player's start and the last one's, at Human 50 %: plucks, bows, the wood of the bow.
    static constexpr float kPluckApart = 0.018f, kStrokeApart = 0.012f, kStickApart = 0.03f;
    // How far a string has faded (against the swing it had) when it is let go, and when half of the players are.
    static constexpr float kIsOver = 4.0e-4f, kThinsAt = 6.0e-3f;
    // How soon a staccato stops the string (the bow comes to rest on it; seconds to 60 dB down).
    static constexpr float kStopsWithin = 0.055f;
    // And a finger that leaves it once its key is let go (a bounced note rings for as long as the key is down).
    static constexpr float kLiftsWithin = 0.35f;
    // From which part of a marcato's start on the held note opens under it.
    static constexpr float kOpensFrom = 0.25f;

    /** Where the two of them meet. The stroke is heard through the boxes of the strokes, the held note
        through its own, and each box holds a wave back by an amount of its own: on some notes the one came
        out upside down against the other, and halfway from stroke to note there was a hole. So the stroke's
        wave runs ahead of the held one by the part of a wave that brings the two together again at the
        listener. Worked out once for every note of every instrument (prepare asks for it). */
    struct Meeting
    {
        static constexpr int kSize = AcousticBodies::NoteLevels::kHighNote - AcousticBodies::NoteLevels::kLowNote + 1;
        float ahead[AcousticBodies::NoteLevels::kBoth][kSize];         // (every family's first box, then every family's second)
        float at (int box, float pitch) const noexcept { return ahead[box][std::clamp ((int) std::lround (pitch) - AcousticBodies::NoteLevels::kLowNote, 0, kSize - 1)]; }
    };
    static const Meeting& meeting() noexcept { static const auto made = makeMeeting(); return made; }
    static Meeting makeMeeting() noexcept
    {
        constexpr int kOvertones = 6, kSteps = 48;
        Meeting t {};
        for (int box = 0; box < AcousticBodies::NoteLevels::kBoth; ++box)
            for (int i = 0; i < Meeting::kSize; ++i)
            {
                const int   f  = box % kFamilies;
                const float f0 = midiNoteToHz ((float) (AcousticBodies::NoteLevels::kLowNote + i));
                std::complex<float> alike[kOvertones] = {};
                for (int k = 1; k <= kOvertones; ++k)
                    for (int side = 0; side < 2; ++side)
                        alike[k - 1] += AcousticBodies::boxGain (f, side, f0 * (float) k, (float) k, box >= kFamilies) * std::conj (StrokeBodies::boxGain (f, side, f0 * (float) k)) / (float) (k * k);
                float best = -1.0e9f;
                for (int step = 0; step < kSteps; ++step)
                {
                    const float ahead = (float) step / (float) kSteps;
                    float sum = 0.0f;
                    for (int k = 1; k <= kOvertones; ++k) sum += (alike[k - 1] * std::polar (1.0f, -kTwoPi * (float) k * ahead)).real();
                    if (sum > best) { best = sum; t.ahead[box][i] = ahead; }
                }
            }
        return t;
    }
    // A harmonic's level, and the air around it.
    static constexpr float kTouchedLevel = 1.08f, kTouchedAir = 2.8f;
    // How far behind the first player the others are when a note slides, at Human 50 % (seconds).
    static constexpr float kBehind[kMaxPlayers] = { 0.0f, 0.009f, 0.017f, 0.005f, 0.013f, 0.003f };

    /** What an instrument's players do differently from the next one's. bowSeconds and bowRange:
        the shortest full bow of a note and how much longer it can be (with the players' own 15 %
        either way that is 2 to 3 s, and 1.3 to 2.2 s on basses, whose bows are shorter).
        biteSeconds: how long the scratch of a hard start may last. lowestNote and perString: the
        open bottom string, and one over the semitones from there to the open top string. */
    struct Traits { float vibratoHz, vibratoSpread, vibratoDepth, catchSeconds, rosinHz, rosinGain, bowSeconds, bowRange, biteSeconds, lowestNote, perString; };
    static constexpr Traits kTraits[kFamilies] = {
        { 5.4f,  0.4f,  0.5f, 0.09f, 1600.0f, 3.0f, 1.53f, 0.38f, 0.07f, 28.0f, 1.0f / 15.0f },    // basses: a slow, narrow vibrato
        { 5.5f,  0.5f,  0.9f, 0.09f, 2200.0f, 2.5f, 2.35f, 0.26f, 0.07f, 36.0f, 1.0f / 21.0f },    // cellos
        { 6.1f,  0.7f,  1.0f, 0.06f, 2800.0f, 1.9f, 2.35f, 0.26f, 0.05f, 48.0f, 1.0f / 21.0f },    // violas
        { 6.25f, 0.75f, 1.0f, 0.05f, 3200.0f, 1.9f, 2.35f, 0.26f, 0.04f, 55.0f, 1.0f / 21.0f },    // violins: 5.5 to 7 Hz
    };
    // The chairs for one to six players, left to right: the player who is on time sits near the middle.
    static constexpr int kSeats[kMaxPlayers][kMaxPlayers] = {
        { 0, 0, 0, 0, 0, 0 }, { 0, 1, 0, 0, 0, 0 }, { 1, 2, 0, 0, 0, 0 }, { 1, 2, 0, 3, 0, 0 }, { 2, 1, 3, 0, 4, 0 }, { 2, 3, 1, 4, 0, 5 },
    };

    // What the four strings of an instrument do to the tone, the thickest first: their colour (the
    // corner of the wave against a string of no colour: 15 % and 5 % darker, 5 % and 20 % brighter),
    // and how thick they are (for the tone's grain, and for how far a hard bow flattens a note
    // stopped high up). The violin's top string is plain steel on synthetic and steel sets.
    static constexpr float kStringTone[AcousticStrings::kStrings]  = { 0.85f, 0.95f, 1.05f, 1.2f };
    static constexpr float kStringThick[AcousticStrings::kStrings] = { 1.0f, 0.8f, 0.3f, 0.0f };
    static constexpr float kPlainSteel = 1.3f;
    // How many semitones later than the book each chair goes over to the next string (at Human 50 % and above).
    static constexpr float kLate[kMaxPlayers] = { 0.0f, 1.2f, 2.0f, 0.6f, 1.6f, 0.3f };

    static float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }

    /** What depends only on the length of a control block (and, for the tone's grain, on the
        note's pitch): worked out when one of them changes, not block after block. */
    struct Rates
    {
        int   n = 0, jitterN = 0;
        float presentA = 1.0f, wanderA = 1.0f, wanderUnit = 1.0f, grainA = 1.0f, grainUnit = 1.0f, loudA = 1.0f, contactA = 1.0f;
        float trembleFall = 0.0f, surfaceA = 1.0f, jitterA = 1.0f, jitterUnit = 1.0f, jitterF0 = 0.0f;
        float aloneA = 1.0f, lifeA = 1.0f, lifeUnit = 1.0f, aliveA = 1.0f, aliveUnit = 1.0f, ownA = 1.0f, ownUnit = 1.0f, fineA = 1.0f, fineUnit = 1.0f, wayA = 1.0f, wayUnit = 1.0f;

        void set (int samples, float dt) noexcept
        {
            n = samples;
            presentA    = 1.0f - std::exp (-dt / 0.006f);
            wanderA     = 1.0f - std::exp (-kTwoPi * 6.0f * dt);
            wanderUnit  = unitOfThree (wanderA);
            grainA      = 1.0f - std::exp (-kTwoPi * 8.0f * dt);
            grainUnit   = unitOfTwo (grainA);
            loudA       = 1.0f - std::exp (-dt / 0.012f);
            contactA    = 1.0f - std::exp (-dt / 0.25f);
            trembleFall = std::exp (-dt / 0.06f);
            surfaceA    = 1.0f - std::exp (-dt / 0.004f);
            aloneA      = 1.0f - std::exp (-dt / 0.03f);
            lifeA       = 1.0f - std::exp (-kTwoPi * 0.3f * dt);
            lifeUnit    = unitOfTwo (lifeA);
            aliveA      = 1.0f - std::exp (-kTwoPi * kAliveHz * dt);
            aliveUnit   = unitOfTwo (aliveA);
            ownA        = 1.0f - std::exp (-kTwoPi * kOwnHz * dt * (float) kOwnTurns);
            ownUnit     = unitOfTwo (ownA);
            fineA       = 1.0f - std::exp (-kTwoPi * 18.0f * dt);
            fineUnit    = unitOfTwo (fineA);
            wayA        = 1.0f - std::exp (-kTwoPi * 1.2f * dt);
            wayUnit     = unitOfTwo (wayA);
        }

        void setJitter (int samples, float dt, float f0) noexcept
        {
            jitterN = samples; jitterF0 = f0;
            jitterA    = 1.0f - std::exp (-kTwoPi * std::min (6.0f, f0 * (1.0f / 16.0f)) * dt);
            jitterUnit = unitOfThree (jitterA);
        }

        // One over the spread of evenly spread noise (variance 1/3) after two or three smoothings
        // with the coefficient a: what brings the smoothed noise to a spread of one.
        static float unitOfTwo (float a) noexcept
        {
            const float p = (1.0f - a) * (1.0f - a), leak = 1.0f - p;
            return 1.0f / std::sqrt ((1.0f / 3.0f) * a * a * a * a * (1.0f + p) / (leak * leak * leak));
        }
        static float unitOfThree (float a) noexcept
        {
            const float p = (1.0f - a) * (1.0f - a), leak = 1.0f - p, a3 = a * a * a;
            return 1.0f / std::sqrt ((1.0f / 3.0f) * a3 * a3 * (1.0f + 4.0f * p + p * p) / (leak * leak * leak * leak * leak));
        }
    };

    /** The first block of a note: what kind of stroke it is, and what it takes over from a note that
        still sounds on this voice (the same key, played again). before: how that one was played. */
    void startAnew (const AcousticParams& p, int before, float place, float level, float velocity01, float apart) noexcept
    {
        const bool plucked = isPlucked (how), byItself = startsItself (how);
        gesture = how == (int) AcousticArticulation::staccato ? kStaccato : how == (int) AcousticArticulation::spiccato ? kSpiccato
                : how == (int) AcousticArticulation::marcato  ? kMarcato  : plucked ? kPlucked : kSustained;
        upBow = false;
        strokeLate = strokePress = strokeHurry = 0.0f;
        strokeGain = 1.0f;
        strokesLeft = false;
        scatter = how == (int) AcousticArticulation::colLegno ? kStickApart : kPluckApart;
        if (frill != 0 || how == (int) AcousticArticulation::tremolo)
            for (auto& s : players)
            {
                s.slower   = 1.0f + 0.25f * rng6.nextBipolar() * apart;
                s.further  = 1.0f + 0.2f  * rng6.nextBipolar() * apart;
                s.trillAt  = -0.25f - 0.1f * rng6.nextBipolar() * apart;          // (the note itself first, and for a little longer than later)
                s.trill    = 0.0f;
                s.shakeOwn = 9.5f + 0.5f * place + 2.5f * rng6.nextUnipolar();    // (the smaller the bow the faster)
                s.shakeHz  = s.shakeOwn;
                s.shakeAt  = 0.3f + 0.4f * rng6.nextUnipolar();
                s.changeDip = 1.0f - dbToGain (-7.5f);                            // (the first turn of a note with an ornament goes deep)
            }

        // The same string again. A bow on a string that a held note was bowed on goes on from where that
        // one is; and a short stroke has the string that the last one left (see renderStrokes). From
        // the one kind to the other what was there fades within a thousandth of a second or two.
        fade[0] = fade[1] = 0.0f;
        if (isAgain && (hasItsString (how) || hasItsString (before)))
        {
            fade[0] = lastOut[0]; fade[1] = lastOut[1];
            fadeFall = std::exp (-1.0f / (0.0015f * sr));
            for (int d = 0; d < SectionBus::kDesks; ++d) { deskFade[d] = deskLast[d]; deskLast[d] = 0.0f; }
            section.reset();
            for (auto& s : players) { s.amp = s.onset = 0.0f; s.lp1 = s.lp2 = 0.0f; }
        }
        else if (isAgain && (byItself || startsItself (before)))
            for (auto& s : players) s.onset = clampf (s.onset * s.shape * lastLevel / std::max (0.01f, level), 0.0f, 1.0f);
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            auto& s = players[(size_t) i];
            s.shape  = 1.0f;
            s.lateBy = i == 0 ? 0.0f : scatter * s.entry * apart;
        }
        if (! byItself) return;
        lastLevel = level;

        // No two strokes are alike: up to 10 ms late, up to 1 dB louder or softer, a little more or
        // less of the bow on the string (at Human 50 %).
        const float late = rng5.nextUnipolar(), louder = rng5.nextBipolar(), firmer = rng5.nextBipolar(), longer = rng5.nextUnipolar();
        strokeLate  = (plucked ? 0.005f : 0.01f) * late * apart;
        strokePress = 0.04f * firmer * apart + (velocity01 - 0.7f) * 0.2f;         // (force is brightness: more so in a short stroke than in a held one)
        if (plucked) { strokeGain = dbToGain (louder * apart); return; }

        const int   family  = std::clamp ((int) std::lround (place), 0, kFamilies - 1);
        const float low     = 1.0f - place * (1.0f / 3.0f);                        // 1 on basses .. 0 on violins
        float length = gesture.contact + gesture.contactRange * clampf (0.15f + 0.5f * low + 0.35f * longer, 0.0f, 1.0f);
        // Down and up in turn. An up-bow has less weight: 1.5 dB softer.
        if (p.bowing != nullptr)
        {
            const auto& stroke = p.bowing->begin (family, gesture.home, gesture.speed * length / kTraits[(size_t) family].bowSeconds);
            upBow = stroke.up;
            // (in a fast run the bow leaves the string sooner, and is lighter)
            strokeHurry = clampf ((0.3f - stroke.gap) * 5.0f, 0.0f, 1.0f);
            length      = std::min (length, std::max (0.035f, gesture.most * stroke.gap));
            for (int i = 0; i < kMaxPlayers; ++i)
            {
                auto& s = players[(size_t) i];
                const float dir = upBow ? -1.0f : 1.0f;
                if (isShortStroke (how))
                {
                    s.bowAt  = clampf (stroke.from[i] + 0.06f * s.posOff * apart, 0.02f, 0.98f);
                    s.bowEnd = upBow ? 0.0f : 1.0f;
                }
                else if (dir != s.bowDir) { s.bowAt = 1.0f - s.bowAt; s.bowEnd = 1.0f - s.bowEnd; }
                s.bowDir = dir;
            }
        }
        if (how == (int) AcousticArticulation::staccato) length *= std::exp2 ((clampf (p.length, 0.0f, 1.0f) - 0.5f) * 3.0f);
        if (how == (int) AcousticArticulation::marcato)  length *= std::exp2 ((clampf (p.length, 0.0f, 1.0f) - 0.5f) * 1.5f);
        strokeLength = length;
        strokeGain = dbToGain ((louder - (upBow ? 1.5f : 0.0f)) * apart - 1.5f * strokeHurry);
        for (auto& s : players) s.contact = length * (1.0f + 0.08f * s.pace * apart);
    }

    /** How the waves of the players meet in a note that starts by itself. On a held note they drift
        through each other and it evens out. A tenth of a second is one moment of that: by luck the
        players of one note add up to twice their level and those of the next cancel out, and a run of
        short notes came out up to 9 dB uneven. A section in a hall does not do that, as every player
        stands somewhere else and is heard by many ways. So the waves are dealt out like this: with the
        places of a perfect difference set (kDeal: every distance between two places on the circle
        comes once) every overtone of the note adds up to the same power, whichever overtone it is.
        Who gets which place, and which of the many turns of the set it is, is drawn for every note:
        no two are alike, and all are equally strong.
        Returns what the note's level has to be multiplied by, so that it comes out as loud as the
        next: before and after its middle the players still stand differently, and on high notes that
        goes fast. (It is worked out from where every player's wave will be.) */
    float deal (int count, float hz, float human, float wanders, float length) noexcept
    {
        const float middle = 0.01f + 0.5f * length;                                    // (length: the seconds of the note that count)
        const float start  = rng5.nextUnipolar();
        Waves w;
        w.count = count;
        dealPlaces (w, rng5);
        for (int i = 0; i < count; ++i)
        {
            auto& s = players[(size_t) i];
            // They are to stand like that in the middle of the note, so what moves a player's wave until
            // then is taken off: their own tuning.
            const float off = (s.tuning * 10.0f + s.drift.current() * 3.0f * wanders) * human * 5.7762265e-4f;      // (this player's pitch against the note's)
            const float at  = w.stands[i] - hz * off * middle;
            w.drifts[i] = hz * off;
            w.starts[i] = i == 0 ? 0.0f : kStrokeApart * s.entry * human;
            w.levels[i] = 1.0f + 0.115f * players[(size_t) i].levelDb * human;
            s.phase = start + at - std::floor (start + at);
        }
        return evened (w, (float) (count - 1), middle, length);
    }

    /** The waves of a note that is over soon: where each stands on the circle in the middle of the note
        (0..1), how many rounds a second it drifts against the note's own pitch, when it begins (seconds)
        and how loud it is. */
    struct Waves
    {
        static constexpr int kMost = 2 * kMaxPlayers;
        int   count = 1;
        float stands[kMost] = {}, drifts[kMost] = {}, starts[kMost] = {}, levels[kMost] = {};
    };

    static void dealPlaces (Waves& w, Random& dice) noexcept
    {
        const int v = w.count * (w.count - 1) + 1, *places = kDeal[w.count <= kMaxPlayers ? w.count - 2 : kMaxPlayers - 1 + (w.count - 8) / 2];      // (v: 3, 7, 13, 21 or 31; 57, 91 or 133)
        int turn = 1 + std::min (v - 2, (int) (dice.nextUnipolar() * (float) (v - 1)));
        if (v == 21) turn += turn % 3 == 0 ? -1 : turn % 7 == 0 ? 1 : 0;               // (it must have no factor in common with v)
        while (std::gcd (turn, v) != 1) --turn;
        int seat[Waves::kMost];
        for (int i = 0; i < w.count; ++i) seat[i] = i;
        for (int i = w.count - 1; i > 0; --i) std::swap (seat[i], seat[std::min (i, (int) (dice.nextUnipolar() * (float) (i + 1)))]);
        for (int i = 0; i < w.count; ++i) w.stands[i] = (float) ((places[seat[i]] * turn) % v) / (float) v;
    }
    static constexpr int kDeal[kMaxPlayers + 2][Waves::kMost] = {
        { 0, 1 }, { 0, 1, 3 }, { 0, 1, 3, 9 }, { 0, 1, 4, 14, 16 }, { 0, 1, 3, 8, 12, 18 },
        { 0, 1, 3, 13, 32, 36, 43, 52 }, { 0, 1, 3, 9, 27, 49, 56, 61, 77, 81 }, { 0, 1, 3, 12, 20, 34, 38, 81, 88, 94, 104, 109 } };

    /** How loud that is against `usual` (the power of all waves together): the first three overtones at a
        few moments of the note. */
    static float evened (const Waves& w, float usual, float middle, float length) noexcept
    {
        float heard = 0.0f, whole = 0.0f;
        for (int moment = 0; moment < 5; ++moment)
        {
            const float t = 0.01f + (0.2f * (float) moment + 0.1f) * length;
            float x[3] = {}, y[3] = {};
            for (int i = 0; i < w.count; ++i)
            {
                const float level = w.levels[i] * clampf ((t - w.starts[i]) * 80.0f, 0.0f, 1.0f);
                const float phase = w.stands[i] + w.drifts[i] * (t - middle), re = std::cos (kTwoPi * phase), im = std::sin (kTwoPi * phase);
                x[0] += level * re;                                 y[0] += level * im;
                x[1] += level * (re * re - im * im);                y[1] += level * 2.0f * re * im;
                x[2] += level * re * (4.0f * re * re - 3.0f);       y[2] += level * im * (3.0f - 4.0f * im * im);
            }
            heard += x[0] * x[0] + y[0] * y[0] + 0.25f * (x[1] * x[1] + y[1] * y[1]) + 0.111f * (x[2] * x[2] + y[2] * y[2]);
            whole += usual * 1.361f;
        }
        return clampf (std::sqrt (whole / std::max (1.0e-6f, heard)), 0.6f, 1.7f);
    }

    //==============================================================================
    // THE SHORT STROKES. Every player does something to a string of their own (AcousticStrokes.h), and is
    // heard through the boxes and on the stage of the strokes.

    /** What render has worked out for this control block, for the short strokes. */
    struct Moment
    {
        bool  first, released;
        float dt, level, human, apart, tex, place, between;
        int   lower, count;
        float pitchIn, f0Now, fretted, core, strung, coreTone, startNoise, wanders;
        float vibHz, vibWidth, vibCents, velocity01, bowBase, posMid, brightHz, gainL, gainR;
    };

    void quietStrings() noexcept
    {
        for (auto& s : players)
        {
            s.wire.clear();
            s.hand.reset();
            if (s.beside != nullptr) std::fill (s.beside, s.beside + besideMask + 1, 0.0f);
            s.loudness = s.wentOutBy = s.strokeAmp = 0.0f;
            s.sounds = s.yetToCome = s.stopped = false;
        }
        for (auto& v : strokeTone) v = 0.0f;
        besideAt = 0;
        figuresAt = -1.0f;
        thinning = 0.0f;
        strokesLeft = false;
    }

    /** From four players on every desk has two: each player has another one beside them. */
    static bool hasDesks (const Moment& m) noexcept { return m.count >= 4; }

    /** How the players' waves meet in a short stroke, those beside them among them (see deal: eight, ten or
        twelve waves then). A bow's wave can start anywhere on the circle. A pluck starts when the finger lets
        go, so there it is the moments that are dealt out: a part of one wave apart, and as many whole
        waves more as fit into the time that Human leaves. And so it is with the players beside: they do
        what their neighbour did, a moment later.
        On the lowest notes one wave is longer than that time, and there the moments are drawn by chance.
        A section speaks at once and is blurred at its end: most of them are early and one or two are late
        (early), and of a few such draws the one is taken that is there soonest and comes out nearest
        to the usual loudness. */
    float dealStrokes (const Moment& m, bool plucks, float length) noexcept
    {
        const auto* shares = StrokeBodies::noteLevels().shares (m.between < 0.5f ? m.lower : m.lower + 1, pitchSlow);
        const bool  desks  = hasDesks (m), low = m.f0Now < 110.0f;
        const float soonest = 0.003f * m.apart, latest = 0.007f * (1.0f + m.apart) * m.apart * (low ? 0.75f : 1.0f);      // (the players beside: 3 to 14 ms later)
        float best = 1.0e9f, gain = 1.0f;
        for (int draw = low ? 12 : 6; draw > 0; --draw)
        {
            Waves w;
            float lateBy[kMaxPlayers], phases[kMaxPlayers], besideBy[kMaxPlayers] = {}, besideTo[kMaxPlayers] = {};
            const float now = dealOnce (m, plucks, desks, low, soonest, latest, length, shares, w, lateBy, phases, besideBy, besideTo);
            float score = std::abs (std::log (now));
            for (int i = 0; i < w.count; ++i) score += w.starts[i] * 20.0f / (float) w.count;       // (5 ms count as 1 dB)
            if (score >= best) continue;
            best = score;
            gain = now;
            for (int i = 0; i < m.count; ++i)
            {
                auto& s = players[(size_t) i];
                s.lateBy = lateBy[i];
                s.besideBy = besideBy[i];
                s.besideTo = besideTo[i];
                if (! plucks) s.phase = phases[i];
            }
        }
        return clampf (gain, 0.6f, 1.7f);
    }

    float dealOnce (const Moment& m, bool plucks, bool desks, bool low, float soonest, float latest, float length, const float* shares,
                    Waves& w, float* lateBy, float* phases, float* besideBy, float* besideTo) noexcept
    {
        const float middle = 0.01f + 0.5f * length;                    // (they are to stand like that in the middle of what counts of the note)
        float round = rng7.nextUnipolar(), hz[kMaxPlayers], usual = 0.0f;
        auto part  = [] (float x) noexcept { return x - std::floor (x); };
        auto early = [this] () noexcept { const float x = rng7.nextUnipolar(); return x * x; };
        w.count = desks ? 2 * m.count : m.count;
        dealPlaces (w, rng7);
        if (plucks && ! low)
        {
            // (the places that come round first are the players', the later ones those of the players beside)
            std::sort (w.stands + 1, w.stands + w.count, [&] (float a, float b) { return part (w.stands[0] - a) < part (w.stands[0] - b); });
            for (int i = m.count - 1; i > 1; --i)
            {
                const int other = 1 + std::min (i - 1, (int) (rng7.nextUnipolar() * (float) i));
                std::swap (w.stands[i], w.stands[other]);
                if (desks) std::swap (w.stands[m.count + i], w.stands[m.count + other]);
            }
        }
        for (int i = 0; i < m.count; ++i)
        {
            const auto& s = players[(size_t) i];
            w.drifts[i] = m.f0Now * (s.tuning * 10.0f + s.drift.current() * 3.0f * m.wanders) * m.human * 5.7762265e-4f;
            w.levels[i] = 1.0f + 0.115f * s.levelDb * m.human;
            usual += w.levels[i] * w.levels[i];
            hz[i]     = m.f0Now + w.drifts[i];
            lateBy[i] = s.lateBy;
            phases[i] = 0.0f;
            if (plucks)
            {
                // (a plucked wave is at its height in the middle of its short side; soft flesh makes it late)
                const float own = hz[i] * middle - 1.0f + 0.5f * s.place - std::atan (hz[i] / std::max (1.0f, s.flesh)) * (1.0f / kPi);
                if (i == 0) { round = own - w.stands[0]; lateBy[0] = 0.0f; }                 // (the first player need not wait)
                else if (low)
                {
                    lateBy[i]   = 0.7f * scatter * m.human * early();
                    w.stands[i] = part (own - round - lateBy[i] * hz[i]);
                }
                else
                {
                    const float waits = part (own - w.stands[i] - round);
                    lateBy[i] = (waits + std::floor (std::max (0.0f, scatter * m.human * hz[i] - waits) * early())) / hz[i];
                }
            }
            else phases[i] = part (round + w.stands[i] - hz[i] * (middle - lateBy[i]));
            w.starts[i] = lateBy[i];
        }
        for (int i = 0; desks && i < m.count; ++i)
        {
            // (they drift a little nearer or farther while the note sounds)
            const int   b      = m.count + i;
            const float drifts = 0.002f * rng7.nextBipolar(), later = drifts * (1.0f - std::exp (-middle * (1.0f / kBesideDrifts)));
            float by;
            if (low)
            {
                by = soonest + (latest - soonest) * early();
                w.stands[b] = part (w.stands[i] - (by + later) * hz[i]);
            }
            else
            {
                by = part (w.stands[i] - w.stands[b]) / hz[i] - later;
                if (by < soonest) by += std::ceil ((soonest - by) * hz[i]) / hz[i];
                by += std::floor (std::max (0.0f, latest - by) * hz[i] * early()) / hz[i];
            }
            besideBy[i] = by;
            besideTo[i] = by + drifts;
            w.drifts[b] = w.drifts[i] - hz[i] * drifts * (1.0f / kBesideDrifts);
            w.starts[b] = w.starts[i] + by;
            w.levels[b] = w.levels[i] * kBeside;
            usual += w.levels[b] * w.levels[b];
        }

        // How loud that is: every overtone with its share of the loudness (what the box makes of it), at a few
        // moments of the note. (Plucks set in at once, and are softer from moment to moment.)
        constexpr int kShares = StrokeBodies::NoteLevels::kShares;
        float heard = 0.0f, whole = 0.0f;
        for (int moment = 0; moment < 5; ++moment)
        {
            const float t = 0.01f + (0.2f * (float) moment + 0.1f) * length, weighs = plucks ? 1.0f - 0.18f * (float) moment : 1.0f;
            float x[kShares] = {}, y[kShares] = {};
            for (int i = 0; i < w.count; ++i)
            {
                const float level = w.levels[i] * (plucks ? (t >= w.starts[i] ? 1.0f : 0.0f) : clampf ((t - w.starts[i]) * 80.0f, 0.0f, 1.0f));
                const float phase = kTwoPi * (w.stands[i] + w.drifts[i] * (t - middle)), c = std::cos (phase), s = std::sin (phase);
                float re = level * c, im = level * s;
                for (int k = 0; k < kShares; ++k)
                {
                    x[k] += re; y[k] += im;
                    const float next = re * c - im * s;
                    im = re * s + im * c;
                    re = next;
                }
            }
            for (int k = 0; k < kShares; ++k) heard += weighs * shares[k] * (x[k] * x[k] + y[k] * y[k]);
            whole += weighs * usual * (low ? 1.0f : 1.0f - 1.0f / (float) w.count);
        }
        return std::sqrt (whole / std::max (1.0e-6f, heard));
    }

    /** How many semitones up its string a player has the note. (On an Even set all notes are alike: some
        three semitones up, but for those over the top string.) */
    static float upTheString (const Player& s, const Moment& m) noexcept
    {
        const int a = m.lower, b = m.lower + 1;
        const float even = std::max (3.0f, m.fretted - mix (AcousticStrings::kOpen[a][3], AcousticStrings::kOpen[b][3], m.between));
        if (m.strung <= 0.0f) return even;
        const float own = mix (m.fretted - AcousticStrings::kOpen[a][s.string[a]], m.fretted - AcousticStrings::kOpen[b][s.string[b]], m.between);
        return even + m.strung * (std::max (0.0f, own) - even);
    }

    /** How a player's string rings from now on. within: something lies on it that lets it be 60 dB down
        after so many seconds (0: nothing does). */
    void setRing (Player& s, const Moment& m, float hz, float within) noexcept
    {
        StrokeBook::ring (s.wire, figures, hz, upTheString (s, m), s.longer, AcousticStrings::byCore (m.core, 0.6f, 1.0f, 1.3f),
                          within > 0.0f ? 60.0f / (hz * within) : 0.0f, sr);
        s.ringAt = pitchSlow;
    }

    /** What this player is about to do (AcousticStrokes.h says what the figures mean). wait: in how many
        seconds. goesOn: the bow of a tremolo has only turned. */
    ShortStroke::Plan planFor (const AcousticParams& p, const Moment& m, const Player& s, float wait, bool goesOn) const noexcept
    {
        const auto& f = figures;
        const float hard  = clampf ((m.velocity01 - 0.5f) * 2.0f + p.bow - 0.55f, 0.0f, 1.0f);
        const float low   = f[StrokeBook::lands], rosin = 2.0f * clampf (p.rosin, 0.0f, 1.0f), knocks = 2.0f * clampf (p.knock, 0.0f, 1.0f);
        // (a knock belongs to the box, and the higher the note the more it stands beside it: recorded plucks have as
        // much knock as note up there. To the ear that is noise, so high notes get a third of it.)
        const float x = StrokeBook::height (f, pitchSlow), less = 1.0f - 0.65f * x;
        ShortStroke::Plan plan;
        plan.wait = wait;
        if (how == (int) AcousticArticulation::colLegno)
        {
            plan.by      = ShortStroke::By::wood;
            plan.place   = s.place;
            plan.softHz  = f[StrokeBook::stickHz] * std::exp2 ((m.velocity01 - 0.7f) * 1.5f);
            plan.rubs    = 0.2f * rosin * less;
            plan.rubTime = 0.0015f;
            plan.hairHz  = 1300.0f;
            plan.knock   = f[StrokeBook::stickKnock] * knocks * less;
            return plan;
        }
        if (isPlucked (how))
        {
            plan.by      = ShortStroke::By::finger;
            plan.place   = s.place;
            plan.softHz  = s.flesh;
            plan.rubs    = f[StrokeBook::skin] * (0.4f + 0.8f * m.velocity01) * rosin * less;
            plan.rubTime = 0.002f;
            plan.hairHz  = 1800.0f;
            plan.knock   = f[StrokeBook::fingerKnock] * knocks * less;
            plan.slap    = how == (int) AcousticArticulation::snapPizzicato ? less * clampf (3.0f * m.velocity01, 0.4f, 3.0f) : 0.0f;
            plan.rubs   *= p.begins.rubs;
            plan.knock  *= p.begins.knock;
            return plan;
        }
        // The bow. How high on the instrument the note is decides how soon the string settles; an up-bow has
        // less weight, and so has a bow that hurries from string to string. (Recorded short bows scratch
        // half as much again: here the note is to stand in front of it.)
        const float light = 1.0f - (upBow ? 0.2f * m.apart : 0.0f) - 0.35f * strokeHurry;
        const float bass  = clampf (3.0f * low - 2.0f, 0.0f, 1.0f);      // (1 on basses, nothing from the cellos up)
        plan.by         = ShortStroke::By::bow;
        plan.settle     = f[StrokeBook::settles] * std::exp2 (-2.6f * clampf ((x - 0.35f) * 2.0f, 0.0f, 1.0f));
        plan.scratch    = clampf ((0.17f + 0.2f * hard) * (1.0f - 0.55f * clampf ((x - 0.5f) * 2.5f, 0.0f, 1.0f)) * (1.0f - 0.4f * bass) * (0.5f + 0.5f * m.tex), 0.0f, 1.0f);
        plan.grip       = 0.7f * (0.005f + 0.008f * low) * (1.3f - 0.5f * hard);
        // (a large box takes its time to get going, so on low instruments the bow bites sooner and harder: their
        // strokes are to be there with everybody else's)
        plan.rise       = 0.6f * (0.0035f + 0.0025f * low) * (1.4f - 0.8f * hard);
        plan.accent     = (1.1f + 0.5f * hard) * (1.0f + 0.9f * low) * light;
        plan.accentTime = 0.0084f * (1.0f + 0.5f * low);
        plan.hair       = 0.049f * rosin;
        plan.edge       = 10.0f * bass;
        plan.rubs       = (0.14f + 0.19f * hard) * (1.0f - 0.5f * bass) * rosin * m.startNoise * light * (1.0f + kAliveShortRubs * p.alive);
        plan.rubTime    = 0.018f + 0.02f * low;
        plan.hairHz     = f[StrokeBook::hairFromHz];
        plan.knock      = (0.35f + 0.35f * hard) * knocks * light;
        plan.contact    = s.contact;
        plan.fade       = 0.25f;
        plan.up         = s.bowDir < 0.0f;
        if (how == (int) AcousticArticulation::spiccato)
        {
            plan.fade     = 0.4f;
            plan.fadeFrom = 0.5f;
        }
        else if (how == (int) AcousticArticulation::marcato)
        {
            // (the bow stays on the string, and what it started goes over into the held note)
            plan.fade     = 1.0f;
            plan.fadeFrom = kOpensFrom;
            plan.stays    = true;
        }
        else if (how == (int) AcousticArticulation::tremolo)
        {
            // (a few centimetres to and fro: the hair stays on the string, and dies away into every turn)
            plan.contact  = s.strokeSeconds;
            plan.fade     = std::min (1.0f, 0.6f * p.begins.shake * p.shakes);
            plan.fadeFrom = 0.45f;
            plan.accent  *= 0.5f;
            plan.scratch *= 0.7f;
            plan.rubs    *= 0.5f;
            plan.knock   *= goesOn ? 0.25f : 0.6f;
        }
        plan.rise    *= p.begins.rise;
        plan.accent  *= p.begins.accent;
        plan.scratch  = std::min (1.0f, plan.scratch * p.begins.scratch);
        plan.rubs    *= p.begins.rubs;
        plan.knock   *= p.begins.knock;
        plan.crisp    = p.begins.bright;
        return plan;
    }

    /** This player's pitch in a short stroke: tuning, drift, vibrato and ornament as on a held note (on a pluck
        the vibrato comes sooner: there is less time for it). A string that is pulled aside is stretched, and
        starts sharp. since: seconds since the player came in. */
    float strokePitch (Player& s, int i, const AcousticParams& p, const Moment& m, float since) noexcept
    {
        const bool  trembles = how == (int) AcousticArticulation::tremolo, brief = isShortStroke (how), finger = isPlucked (how) && how != (int) AcousticArticulation::colLegno;
        const float drift = s.drift.next();
        Ornament frilled;
        if (frill != 0) frilled = ornament (s, since, m.dt, m.released && ! brief, brief ? 0.45f * s.contact : 1.0f);
        if (i == 0) led = frilled;
        s.off   = frilled.semis;
        s.shape = frilled.level;
        s.vibPhase += (m.vibHz + m.vibWidth * s.vibRate * m.human) * p.vibratoRate * (1.0f + 0.05f * drift * m.apart) * m.dt;
        if (s.vibPhase >= 1.0f) s.vibPhase -= 1.0f;
        float cents = (m.count > 1 ? s.tuning * m.human * 10.0f : 0.0f) + drift * m.human * 3.0f * m.wanders;
        const float shaken = trembles ? clampf ((since - 0.3f) * 3.3f, 0.0f, 1.0f) : clampf ((since - 0.12f) * 5.0f, 0.0f, 1.0f) * 0.7746f;
        if (shaken > 0.0f) cents += std::sin (kTwoPi * s.vibPhase) * shaken * shaken * m.vibCents * std::max (0.0f, 1.0f + 0.4667f * s.vibDepth * m.human) * (1.0f - 0.6667f * s.open);
        // (a note that is read: every pluck begins 10 to 25 cents sharp, by how hard it is, and has fallen to the note within a tenth of a second)
        if (p.settles > 0.0f) { if (finger && since > 0.0f && since < 0.3f) cents += p.settles * (10.0f + 15.0f * m.velocity01) * std::exp (-since * (1.0f / 0.03f)); }
        else if (finger && since > 0.0f && since < 0.2f) cents += 15.0f * clampf ((m.velocity01 - 0.5f) * 2.0f, 0.0f, 1.0f) * std::exp (-since * (1.0f / 0.02f));
        const float bent = cents * 5.7762265e-4f;
        return fingerAt (s, i, m.first, m.pitchIn, m.f0Now, frilled.semis, m.human, m.dt) * (1.0f + bent + 0.5f * bent * bent);
    }

    /** The wave of a player's bow now: its place on the string, and the corner of the wave (as on a held note,
        more open). */
    ShortStroke::Bowed bowNow (const Player& s, const Moment& m, float hz, float since) const noexcept
    {
        ShortStroke::Bowed b;
        const float pos = clampf (m.posMid + s.posOff * 0.1f * m.human, 0.0f, 1.0f);
        b.beta = (1.0f / 12.0f) * std::exp2 (pos < 0.5f ? 1.2630344f * (1.0f - 2.0f * pos) : -1.0588936f * (2.0f * pos - 1.0f));
        b.comb = 0.5f - 0.2f * pos;
        const float force = (m.velocity01 - 0.7f) * (m.velocity01 < 0.7f ? 1.1f : 0.55f);      // (a soft stroke is a dark one)
        const float open = (6.6f + 4.0f * figures[StrokeBook::lands]) * std::exp2 (clampf (m.bowBase + strokePress + force, -0.2f, 1.0f) * 3.737f + 0.025f * std::max (0.0f, 57.0f - pitchSlow));
        float corner = open * hz * std::exp2 ((pos - 0.5f) * 1.6f + s.bowOff * 0.3f * m.human + 0.12f * s.box - 0.15f * s.tilt) * (1.0f - 0.5f * std::exp (-std::max (0.0f, since) * (1.0f / 0.012f))) * s.tone * m.coreTone;
        corner = corner * m.brightHz / std::sqrt (corner * corner + m.brightHz * m.brightHz);
        b.corner = 1.0f - std::exp (-kTwoPi * std::min ({ corner, 12000.0f, sr * 0.45f }) / sr);
        return b;
    }

    /** The short strokes, for one control block: a pluck, a bounced or a stopped bow, a tremolo, the wood of
        the bow; and the start of a marcato (heldInc: the pitch the held note under it plays at, for every
        player, in waves per sample; the stroke goes with it, wave for wave, until the held note has taken over). */
    void renderStrokes (const AcousticParams& p, const Moment& m, const float* heldInc, AcousticBus& held, StrokeBus& bus, int n) noexcept
    {
        const bool  stick = how == (int) AcousticArticulation::colLegno, plucks = isPlucked (how), trembles = how == (int) AcousticArticulation::tremolo;
        const bool  stops = how == (int) AcousticArticulation::staccato, startsHeld = heldInc != nullptr, desks = hasDesks (m);
        const float lengthBy  = std::exp2 ((clampf (p.length, 0.0f, 1.0f) - 0.5f) * 3.0f);
        if (m.first || std::abs (m.place - figuresAt) > 0.02f) { figures = StrokeBook::at (m.place); figuresAt = m.place; }
        const float stickRing = stick ? figures[StrokeBook::stickStills] * lengthBy : 0.0f;

        if (m.first)
        {
            // Who strikes when and where, and how well the players' waves meet.
            const bool snaps = how == (int) AcousticArticulation::snapPizzicato;
            const float ringBy = AcousticStrings::byCore (m.core, 0.65f, 1.0f, 1.6f) * (1.0f - 0.4f * clampf (p.mute, 0.0f, 1.0f))
                               * (snaps ? 0.85f : 1.0f) * (plucks || how == (int) AcousticArticulation::spiccato ? lengthBy : 1.0f)
                               // (Recorded violins hardly ring when they are plucked, and up high not at all: a tick, over after 13 ms.
                               // The wood of a real bow leaves little but a tick on any string. Here all of these are to be notes.)
                               * (plucks ? 1.0f + 1.4f * clampf ((pitchSlow - 72.0f) * (1.0f / 24.0f), 0.0f, 1.0f) : 1.0f)
                               * (stick ? figures[StrokeBook::stickRings] : snaps ? figures[StrokeBook::snapRings] : plucks ? figures[StrokeBook::fingerRings] : 1.0f);
            for (int i = 0; i < m.count; ++i)
            {
                auto& s = players[(size_t) i];
                const float pos  = clampf (m.posMid + s.posOff * 0.1f * m.human, 0.0f, 1.0f), lucky = rng7.nextBipolar();
                const float firm = clampf ((m.velocity01 - 0.7f) * 1.5f + (p.bow - 0.55f) + strokePress * 0.5f + s.bowOff * 0.08f * m.human, -1.0f, 1.0f);
                s.place  = stick ? 0.21f + 0.05f * lucky : clampf (0.27f * std::exp2 (pos < 0.5f ? 0.786f * (1.0f - 2.0f * pos) : -1.536f * (2.0f * pos - 1.0f)) * (1.0f + 0.15f * lucky), 0.06f, 0.5f);
                s.flesh  = std::min (figures[StrokeBook::fingerHz] * std::exp2 (firm * 2.5f) * s.tone * m.coreTone, 0.42f * sr);
                s.longer = ringBy * (1.0f + 0.12f * s.pace * m.apart);
                if (! plucks) s.lateBy = i == 0 ? 0.0f : (trembles ? 0.03f : kStrokeApart) * s.entry * s.entry * m.human;
                s.present = 1.0f;
                // (the next chair)
                const float seat = clampf (0.5f + 0.25f * (s.panR * s.panR - s.panL * s.panL), 0.0f, 1.0f), next = clampf (seat + ((i & 1) != 0 ? -0.18f : 0.18f) * std::min (1.0f, p.spread * 3.0f), 0.0f, 1.0f);
                s.besideL = kBeside * std::cos (next * kPi * 0.5f) * 1.41421356f;
                s.besideR = kBeside * std::sin (next * kPi * 0.5f) * 1.41421356f;
            }
            const float dealt = m.count > 1 && ! (startsHeld && desks) ? dealStrokes (m, plucks, plucks ? 0.08f : strokeLength) : 1.0f;
            const float was   = strokeNow.norm * strokeNow.note;
            strokeNow.norm = kLevel * (0.75f + 0.5f * m.bowBase) * strokeGain * dealt * kStrokeLevel[how] / std::sqrt ((float) m.count * (desks ? 1.0f + kBeside * kBeside : 1.0f));
            if (startsHeld && desks) strokeNow.norm *= 0.7f;      // (in the held note under it there is nobody beside anybody)
            strokeNow.note = m.level;
            // (what still rings on these strings goes on as loud as it was)
            const float isNow = strokeNow.norm * strokeNow.note, goesOn = isNow > 0.0f ? std::min (8.0f, was / isNow) : 1.0f;
            if (isAgain) for (auto& v : strokeTone) v *= goesOn;
        }

        float left[kControlBlock] = {}, right[kControlBlock] = {}, airL[kControlBlock] = {}, airR[kControlBlock] = {};
        bool  anyLeft = false, hisses = false;
        float loudest = 0.0f;
        if (m.first) thinning = 0.0f;
        const float thinBy = std::sqrt ((float) m.count / (float) ((m.count + 1) / 2)) - 1.0f;
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            auto& s = players[(size_t) i];
            if (m.first) s.yetToCome = i < m.count;
            const bool begins = s.yetToCome && (! startsHeld || s.struck);
            if (! begins && ! s.sounds) { anyLeft |= s.yetToCome; continue; }
            const float waits = startsHeld ? 0.0f : 0.3f * strokeLate + s.lateBy, since = startsHeld ? s.hand.seconds() : seconds - waits;
            const float hz = startsHeld ? std::max (1.0e-4f, heldInc[i]) * sr : strokePitch (s, i, p, m, since);
            const bool  goes   = i % 2 == 1;      // (once the note has faded far enough every other player goes, and the rest play for both)
            const float target = (m.count > 1 ? 1.0f + 0.115f * s.levelDb * m.human : 1.0f) * (startsHeld ? 1.0f : s.shape) * (goes ? 1.0f - thinning : 1.0f + thinning * thinBy);
            if (begins)
            {
                const bool emptied = s.wire.makeRoom (sr / hz);
                if (s.sounds && ! emptied)
                {
                    const float by = clampf (s.wentOutBy / std::max (1.0e-9f, strokeNow.norm * strokeNow.note * target), 0.0f, 8.0f);
                    s.wire.scale (by);
                    for (size_t j = 0; j <= besideMask; ++j) s.beside[j] *= by;
                }
                s.yetToCome = s.stopped = false;
                s.sounds    = true;
                s.loudness  = 1.0f;
                s.strokeAmp = target;
                if (trembles) s.strokeSeconds = (1.0f - 0.6f * s.shakeAt) / s.shakeHz;      // (the first stroke of a tremolo is a part of one: nobody is in step)
                setRing (s, m, hz, stickRing);
                s.wire.setPeriod (sr / hz, kWaysApart, 0);
                float phase = s.phase;
                if (startsHeld)
                {
                    const int family = m.between < 0.5f ? m.lower : m.lower + 1;
                    phase += meeting().at (family < AcousticBodies::kViolins && p.low >= 0.5f ? family + kFamilies : family, pitchSlow);
                    phase -= std::floor (phase);
                }
                s.hand.begin (planFor (p, m, s, waits, false), hz, phase);
                if (stick && rng7.nextUnipolar() < 0.35f)
                {
                    const float later = 0.03f + 0.03f * rng7.nextUnipolar();
                    s.hand.again (later, 0.12f + 0.16f * rng7.nextUnipolar());
                }
            }
            else
            {
                if (trembles && ! m.released && s.hand.hasLeft())
                {
                    // the bow turns: the other way, no stroke as long as the last, and the string has to find its hold anew
                    s.shakeHz = s.shakeOwn * (1.0f + 0.12f * rng6.nextBipolar());
                    s.strokeSeconds = 1.0f / s.shakeHz;
                    s.bowDir  = -s.bowDir;
                    s.phase   = rng6.nextUnipolar();
                    if (p.begins.shake != 1.0f) s.strokeSeconds *= 1.0f + 0.14f * rng8.nextBipolar();       // (an arm that is read is no motor: no stroke as long as the last)
                    auto plan = planFor (p, m, s, 0.0f, true);
                    if (p.begins.shake != 1.0f)
                    {
                        // (an arm that is read: no stroke dies away as far as the last, or is leant on as much)
                        plan.fade    = std::min (0.9f, plan.fade * (1.0f + 0.6f * rng8.nextBipolar()));
                        plan.accent *= 1.0f + 0.45f * rng8.nextBipolar();
                    }
                    s.hand.begin (plan, hz, s.phase);
                }
                if (trembles && m.released && ! s.stopped)
                {
                    s.stopped = true;                                          // (the key is up: the bow leaves the string to itself)
                    s.longer *= lengthBy;
                    s.hand.lift();
                    setRing (s, m, hz, 0.0f);
                }
                else if (stops && ! s.stopped && s.hand.hasLeft())
                {
                    s.stopped = true;                                          // (the bow comes to rest on the string)
                    setRing (s, m, hz, kStopsWithin * std::sqrt (lengthBy));
                }
                else if (how == (int) AcousticArticulation::spiccato && letGo && ! s.stopped && s.hand.hasLeft())
                {
                    s.stopped = true;                                          // (the finger leaves the string, and stops it doing so; an open string rings on)
                    setRing (s, m, hz, kLiftsWithin * lengthBy * (1.0f + 5.0f * s.open));
                }
                else if (std::abs (pitchSlow - s.ringAt) > 0.25f && ! s.stopped) setRing (s, m, hz, stickRing);
                s.wire.setPeriod (sr / hz, kWaysApart, n);
            }

            if (s.hand.isBowing() && ! startsHeld)
                s.bowAt = trembles ? 0.7f + s.bowDir * 0.03f : clampf (s.bowAt + s.bowDir * gesture.speed * m.dt * (1.0f / 2.4f), 0.0f, 1.0f);
            float out[kControlBlock], air[kControlBlock];
            const bool noisy = s.hand.render (s.wire, s.hand.wantsBow() ? bowNow (s, m, hz, since) : ShortStroke::Bowed(), std::min (0.45f, hz / sr), rng7, out, air, n);
            if (std::abs (target - s.strokeAmp) > 1.0e-5f)
            {
                const float step = (target - s.strokeAmp) / (float) n, from = s.strokeAmp + step;
                for (int j = 0; j < n; ++j) out[j] *= from + step * (float) j;
            }
            else for (int j = 0; j < n; ++j) out[j] *= target;
            for (int j = 0; j < n; ++j) left[j]  += out[j] * s.panL;
            for (int j = 0; j < n; ++j) right[j] += out[j] * s.panR;
            s.strokeAmp = target;
            if (desks)
            {
                // the player beside
                const float most = (float) (besideMask - 2 * kControlBlock), by = std::min (s.besideBy * sr, most);
                s.besideBy += (s.besideTo - s.besideBy) * (m.dt * (1.0f / kBesideDrifts));
                const float slip = (std::min (s.besideBy * sr, most) - by) / (float) n;
                const int   whole = (int) by;
                const float part  = by - (float) whole;
                float then[kControlBlock + kMore], next[kControlBlock];
                intoRing (s.beside, besideMask, besideAt, out, n);
                outOfRing (s.beside, besideMask, besideAt - (size_t) whole - 1, then, n + 1);
                for (int j = 0; j < n; ++j) next[j] = then[j + 1] + (then[j] - then[j + 1]) * (part + slip * (float) j);
                for (int j = 0; j < n; ++j) left[j]  += next[j] * s.besideL;
                for (int j = 0; j < n; ++j) right[j] += next[j] * s.besideR;
            }
            if (noisy)
            {
                hisses = true;
                for (int j = 0; j < n; ++j) { airL[j] += air[j] * target * s.panL; airR[j] += air[j] * target * s.panR; }
            }
            s.loudness  = std::max (s.hand.loudness() * s.strokeAmp, s.loudness * loudFall);
            s.wentOutBy = m.level * strokeNow.norm * s.strokeAmp;
            // (what is left of it is nothing, and the player beside has had it too)
            if (s.hand.hasBegun() && since > 0.06f && (s.loudness < kIsOver || (goes && thinning >= 1.0f)) && ! (trembles && ! m.released)) s.sounds = false;
            anyLeft |= s.sounds;
            if (s.sounds) loudest = std::max (loudest, s.loudness);
        }
        const bool thins = m.count > 1 && ! startsHeld && loudest < kThinsAt && ! (trembles && ! m.released);
        thinning = thins ? std::min (1.0f, thinning + m.dt * (1.0f / 0.02f)) : 0.0f;
        besideAt = (besideAt + (size_t) n) & besideMask;
        strokesLeft = anyLeft;
        if (! startsHeld)
        {
            live = m.count;
            if (! anyLeft) done = true;
        }

        // ---- Cutoff and the FILTER envelope (a hand that damps the top of what rings), the levels, and the boxes
        const float toneA = 1.0f - std::exp (-kTwoPi * std::min ({ m.brightHz, 14000.0f, sr * 0.45f }) / sr);
        const auto& levels = StrokeBodies::noteLevels();
        const float seenAs = pitchSlow + clampf (p.size, -1.0f, 1.0f) * 3.156f;      // (a larger box: as if the note were higher)
        const int   kind   = stick ? 2 : plucks ? 1 : 0;
        const float meet   = 2.0f / (1.0f + std::sqrt (m.between * m.between + (1.0f - m.between) * (1.0f - m.between)));      // (as in render)
        const Levels to { (1.0f - m.between) * levels.gainFor (m.lower, seenAs, kind) * meet, m.between * levels.gainFor (m.lower + 1, seenAs, kind) * meet,
                          m.gainL, m.gainR, m.level, strokeNow.norm };
        if (m.first) strokeNow = to;
        const float over = 1.0f / (float) n;
        auto now = strokeNow;
        const Levels step { (to.a - now.a) * over, (to.b - now.b) * over, (to.l - now.l) * over, (to.r - now.r) * over, (to.note - now.note) * over, 0.0f };
        const bool toA = to.a > 1.0e-4f || now.a > 1.0e-4f, toB = to.b > 1.0e-4f || now.b > 1.0e-4f;
        if (toA) bus.open (m.lower);
        if (toB) bus.open (m.lower + 1);
        if (p.alive > 0.0f && ! plucks)
        {
            // (no two short strokes have the same tone either, and the treble is there first: see kAliveTone and kAliveEdge)
            if (m.first)
            {
                const float a1 = rng9.nextBipolar(), a2 = rng9.nextBipolar(), a3 = rng9.nextBipolar();
                strokeTilt = clampf (a1 + a2 + a3, -2.0f, 2.0f) * kAliveShortTone - kAliveDark * std::max (0.0f, 2.0f - m.place);
                strokeBite = dbToGain (kAliveBites * rng9.nextBipolar() + kAliveLower * (3.0f - m.place));
                for (auto& v : strokeSplit) v = 0.0f;
            }
            const float hzNow = midiNoteToHz (pitchSlow), after = std::max (0.0f, seconds - kAliveEdgeStays);
            const float lift = dbToGain (strokeTilt * p.alive) - 1.0f, bite = kAliveShortEdge * strokeBite * p.alive * std::exp (-after * (1.0f / kAliveEdgeLasts));
            const float liftA = 1.0f - std::exp (-kTwoPi * std::min (0.4f, 4.5f * hzNow / sr)), biteA = 1.0f - std::exp (-kTwoPi * kAliveEdgeHz / sr);
            auto& t = strokeSplit;
            const float fellHz = std::max (2.0f * hzNow, 14000.0f * std::exp2 (-kAliveFallHalves * fellBy * p.alive));
            const float fellA = 1.0f - std::exp (-kTwoPi * std::min (0.45f, fellHz / sr)), fellMix = clampf (fellBy * 0.5f, 0.0f, 1.0f);
            for (int j = 0; j < n; ++j)
            {
                t[0] += liftA * (left[j]  - t[0]);  left[j]  += lift * (left[j]  - t[0]);
                t[1] += liftA * (right[j] - t[1]);  right[j] += lift * (right[j] - t[1]);
                t[2] += biteA * (left[j]  - t[2]);  left[j]  += bite * (left[j]  - t[2]);
                t[3] += biteA * (right[j] - t[3]);  right[j] += bite * (right[j] - t[3]);
                t[4] += fellA * (left[j]  - t[4]);  t[5] += fellA * (t[4] - t[5]);  left[j]  += fellMix * (t[5] - left[j]);
                t[6] += fellA * (right[j] - t[6]);  t[7] += fellA * (t[6] - t[7]);  right[j] += fellMix * (t[7] - right[j]);
            }
        }
        auto& z = strokeTone;
        for (int j = 0; j < n; ++j)
        {
            z[0] += toneA * (left[j]  - z[0]);  z[1] += toneA * (z[0] - z[1]);
            z[2] += toneA * (right[j] - z[2]);  z[3] += toneA * (z[2] - z[3]);
            now.a += step.a; now.b += step.b; now.l += step.l; now.r += step.r; now.note += step.note;
            const float g = now.note * now.norm;
            left[j]  = z[1] * g * now.l;
            right[j] = z[3] * g * now.r;
            if (toA) { bus.l[m.lower][j]     += left[j] * now.a; bus.r[m.lower][j]     += right[j] * now.a; }
            if (toB) { bus.l[m.lower + 1][j] += left[j] * now.b; bus.r[m.lower + 1][j] += right[j] * now.b; }
        }
        if (hisses)
        {
            now = strokeNow;
            for (int j = 0; j < n; ++j)
            {
                z[4] += toneA * (airL[j] - z[4]);
                z[5] += toneA * (airR[j] - z[5]);
                now.a += step.a; now.b += step.b; now.l += step.l; now.r += step.r; now.note += step.note;
                const float g = now.note * now.norm, outL = z[4] * g * now.l, outR = z[5] * g * now.r;
                if (toA) { bus.airL[m.lower][j]     += outL * now.a; bus.airR[m.lower][j]     += outR * now.a; }
                if (toB) { bus.airL[m.lower + 1][j] += outL * now.b; bus.airR[m.lower + 1][j] += outR * now.b; }
            }
        }
        for (auto& v : z) if (std::abs (v) < 1.0e-15f) v = 0.0f;
        strokeNow = to;
        if (startsHeld) return;

        lastLevel  = m.level;
        lastOut[0] = left[n - 1];
        lastOut[1] = right[n - 1];
        // (a held note that was here before on the same key: what is left of it fades in a thousandth of a second or two)
        if (fade[0] != 0.0f || fade[1] != 0.0f)
        {
            held.open (m.lower);
            for (int j = 0; j < n; ++j)
            {
                fade[0] *= fadeFall; fade[1] *= fadeFall;
                held.l[m.lower][j] += fade[0] * to.a;
                held.r[m.lower][j] += fade[1] * to.a;
            }
            for (auto& f : fade) if (std::abs (f) < 1.0e-7f) f = 0.0f;
        }
    }

    /** A slide that a section means, as players make it. Measured on a violinist alone, note by note (129 slides in 384
        leaps of a third and more, tools/bench/scores/players/shifts.py): a slide that is heard is seldom one line. The
        hand moves with the finger that is down, faster and faster, and somewhere between a tenth and over half of the way the next
        finger falls onto its note, within a hundredth of a second (old, two of three). Or one finger goes all the way,
        hurrying to the end (one), or the next finger falls short and slides in (next). Nothing slows down before
        it arrives. The bow gives way as the hand moves, by 4 to 12 dB where the finger lands, and is back at once.
        A section shares its fingering more often than not, but nobody leaves or lands with the others. */
    void slides (Player& s, int i, bool begins, float at, const AcousticParams& p, Ornament& o) noexcept
    {
        if (begins)
        {
            const float a = rng10.nextUnipolar(), b = rng10.nextUnipolar(), c = rng10.nextUnipolar(), d = rng10.nextUnipolar(), e = rng10.nextUnipolar(), l = rng10.nextUnipolar();
            const Shift own = a < 0.5f ? Shift::old : a < 0.82f ? Shift::one : Shift::next;
            s.shift      = i == 0 || l > kSlideAgreed ? own : players[0].shift;
            s.slideLate  = i == 0 ? 0.0f : kSlideLate * b;
            s.slideTakes = p.slideTakes * (0.65f + 0.8f * c);
            s.slideFar   = s.shift == Shift::old ? 0.1f + 0.45f * d * std::sqrt (d) : 0.52f + 0.26f * d;
            s.slideDip   = 1.0f - dbToGain (-5.0f - 9.0f * e);
        }
        const float t = at - s.slideLate, x = clampf (t / s.slideTakes, 0.0f, 1.0f);
        const auto  falls = [] (float since) noexcept { const float v = clampf (since * (1.0f / kFingerLands), 0.0f, 1.0f); return v * v * (3.0f - 2.0f * v); };
        float way = 0.0f, landed = s.slideTakes;
        if (s.shift == Shift::one)      { const float v = x * std::sqrt (std::sqrt (x)); way = v * v * (3.0f - 2.0f * v); landed *= 0.85f; }
        else if (s.shift == Shift::old) { const float down = falls (t - s.slideTakes); way = s.slideFar * x * std::sqrt (x) * (1.0f - down) + down; }
        else                            { const float left = 1.0f - x; landed = 0.0f; way = falls (t) * (1.0f - (1.0f - s.slideFar) * left * std::sqrt (left)); }
        o.semis += p.slideFrom * (1.0f - way);
        // (where the hand moves the bow lets go little by little, and takes the string again when the finger is down)
        const float before = landed > 0.0f ? clampf (t / landed, 0.0f, 1.0f) : falls (t);
        o.level *= 1.0f - s.slideDip * (t < landed ? before * before : std::exp ((landed - t) * (1.0f / kSlideLightFor)));
    }

    /** Where this player's finger stops the string, as a frequency. The note's pitch may be moved from outside
        (a bend of this note alone, a slide from one key to the next, the mod matrix): that is a slide of
        the finger under the same stroke of the bow. The first player goes with it, the others get
        there up to 20 ms later, each in their own time. semis: what an ornament adds. */
    float fingerAt (Player& s, int i, bool first, float pitchIn, float f0Now, float semis, float human, float dt) const noexcept
    {
        if (first || i == 0) s.at = pitchIn;
        else if (s.at != pitchIn)
        {
            s.at += (pitchIn - s.at) * (1.0f - std::exp (-dt / (0.0003f + kBehind[i] * human)));
            if (std::abs (s.at - pitchIn) < 1.0e-4f) s.at = pitchIn;
        }
        return s.at == pitchIn && semis == 0.0f ? f0Now : midiNoteToHz (s.at + semis);
    }

    /** What the note's ornament makes of one player now. since: seconds since this player came in.
        released: the key is up (a fall begins there, and has a clock of its own). most: the longest an
        ornament may take on this note, in seconds. How far each goes is the Frill Amount's (frillFar);
        every player is up to a quarter slower or faster and a fifth further or less far than that. */
    Ornament ornament (Player& s, float since, float dt, bool released, float most) const noexcept
    {
        auto eased = [] (float x) noexcept { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); };
        switch ((AcousticFrill) frill)
        {
            case AcousticFrill::scoop:
            {
                // the finger lands 30 to 80 cents flat and rolls up into the note: 60 to 120 ms
                const float lasts = std::min (most, (0.06f + 0.06f * frillFar) * s.slower * frillTakes);
                return { (0.3f + 0.5f * frillFar) * s.further * (eased (since / lasts) - 1.0f), 1.0f };
            }
            case AcousticFrill::slideUp:
            {
                // it starts two to five semitones below and slides up the string, lightly: 150 to 300 ms
                const float lasts = std::min (most, (0.15f + 0.15f * frillFar) * s.slower * frillTakes);
                const float x = eased ((since / lasts - 0.15f) * (1.0f / 0.85f));
                return { std::round (2.0f + 3.0f * frillFar) * (x - 1.0f), 1.0f - 0.8f * x * (1.0f - x) };
            }
            case AcousticFrill::graceBelow:
            case AcousticFrill::graceAbove:
            {
                // a whole step under or over the note for 60 to 90 ms, then the next finger falls (or this one lifts)
                const float lasts = std::min (most, (0.06f + 0.03f * frillFar) * (0.4f + 0.6f * s.slower) * frillTakes);
                return { (frill == (int) AcousticFrill::graceBelow ? -2.0f : 2.0f) * (1.0f - eased ((since - lasts) * (1.0f / 0.008f))), 1.0f };
            }
            case AcousticFrill::trillHalf:
            case AcousticFrill::trillWhole:
            {
                // to the neighbour and back, six to eight times a second once it has got going (half a second
                // in), every player at their own speed; when the key is let go the finger stays off
                const float step = frill == (int) AcousticFrill::trillHalf ? 1.0f : 2.0f;
                if (! released && since >= 0.0f)
                {
                    s.trillAt += (6.0f + 2.0f * frillFar) * (1.28f - 0.28f * s.slower) * (0.65f + 0.35f * eased (since * 2.0f)) * dt * frillQuick;
                    if (s.trillAt >= 1.0f) s.trillAt -= 1.0f;
                }
                const float to = ! released && s.trillAt >= 0.52f ? step : 0.0f, toGo = std::abs (to - s.trill);
                s.trill = toGo < 1.0e-3f ? to : s.trill + (to - s.trill) * (1.0f - std::exp (-dt / 0.0025f));
                return { s.trill, 1.0f - 0.2f * toGo / step };                 // (each time the string is caught anew: 2 dB for some milliseconds)
            }
            case AcousticFrill::fall:
            {
                // the key is up: two to seven semitones down in 0.2 to 0.4 s, slowly at first, fading on the way. Before that
                // the note may stay where it is for a while (fallWaits), so that a hand that leaves the keys has time
                const float since = sinceUp - fallWaits;
                if (sinceUp < 0.0f || since < 0.0f) return {};
                const float lasts = (0.2f + 0.2f * frillFar) * s.slower * frillTakes, x = std::min (1.0f, since / lasts), gone = x * std::sqrt (x);
                return { -(2.0f + 5.0f * frillFar) * s.further * gone, (1.0f - 0.9f * gone) * (x < 1.0f ? 1.0f : std::exp ((lasts - since) * (1.0f / 0.008f))) };
            }
            case AcousticFrill::swell: case AcousticFrill::fortepiano:                               // (see growth)
            case AcousticFrill::none: case AcousticFrill::count: default: break;
        }
        return {};
    }

    /** How far under its full level a note is that grows, in dB, t seconds after its start. A swell comes
        from 18 dB down in 0.8 to 3 s. A fortepiano is loud for 120 ms, drops by 6 to 14 dB at once, rests
        there for a moment and grows back in the same time. */
    float growth (float t) const noexcept
    {
        const bool  drops = frill == (int) AcousticFrill::fortepiano;
        const float lasts = (0.8f + 2.2f * frillFar) * frillTakes, under = drops ? 6.0f + 8.0f * frillFar : 18.0f;
        if (drops)
        {
            constexpr float kLoud = 0.12f, kDrop = 0.06f, kRest = 0.12f;       // seconds
            if (t < kLoud + kDrop)
            {
                const float x = clampf ((t - kLoud) / kDrop, 0.0f, 1.0f);
                return -under * x * x * (3.0f - 2.0f * x);
            }
            t -= kLoud + kDrop + kRest;
        }
        const float left = 1.0f - clampf (t / lasts, 0.0f, 1.0f);
        return left <= 0.0f ? 0.0f : -under * std::pow (left, 1.25f);
    }

    /** Where a stroke in this direction ends: a player uses 70 to 90 % of the hair, and keeps the
        last few centimetres for when somebody else is turning. */
    float strokeEnd (float direction) noexcept
    {
        const float margin = 0.05f + 0.1f * rng2.nextUnipolar();
        return direction > 0.0f ? 1.0f - margin : margin;
    }

    /** The next turn of the bow: a dip of 3 to 5 dB for 40 to 70 ms. */
    void nextTurn (Player& s) noexcept
    {
        s.changeLen = 0.04f + 0.03f * rng2.nextUnipolar();
        s.dipDb     = 3.0f + 2.0f * rng2.nextUnipolar();
        s.changeDip = 1.0f - dbToGain (-s.dipDb);
    }

    /** A note that is read turns its bow as it has been told (turnTime, turnDeep): the turn that was just drawn is made that much
        shorter and shallower. As the two stand in AcousticParams nothing happens here. */
    static void turnsAs (Player& s, const AcousticParams& p) noexcept
    {
        if (p.turnTime == 1.0f && p.turnDeep == 1.0f) return;
        s.changeLen *= p.turnTime;
        s.dipDb     *= p.turnDeep;
        s.changeDip  = 1.0f - dbToGain (-s.dipDb);
    }

    /** The first block of a note that is read (AcousticReading.h): what was drawn for its players when it started is brought to
        where the reading wants it.
        The desk tunes as far apart as it was told (6 to 12 cents at 1, where a note that is not read has 4 to 10); players who
        go on from another note keep the tuning they had. Every bowed note begins under the pitch, 10 to 25 cents at the most,
        and comes up to it while the string catches (50 ms on violins .. 90 ms on basses). The bow begins the way it was
        told, and its turns are as long and as deep. */
    /** The players of a note that is read become persons. What was drawn for this note is brought most of the way to
        what the player on that chair always does: how heavy the bow is, where on the string it sits, how loud this
        player is, how fast, wide and late the vibrato, how quick the bow, how late the start. And what only a person
        has: the tilt of the bow, how straight it is drawn, how the instrument rests and sways, the player's own box. */
    void asPersons (const AcousticParams& p) noexcept
    {
        const float w = clampf (p.persons, 0.0f, 1.0f);
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            auto& s = players[(size_t) i];
            const int who = p.person * 7 + i;
            const auto own = [&] (float& x, int which, float scale) { x = x * (1.0f - 0.55f * w) + 0.85f * w * scale * personTrait (who, which); };
            own (s.bowOff, 0, 1.0f); own (s.posOff, 1, 1.0f); own (s.levelDb, 2, 1.5f); own (s.vibRate, 3, 1.0f);
            own (s.vibDepth, 4, 1.0f); own (s.vibDelay, 5, 1.0f); own (s.pace, 6, 1.0f);
            s.entry  = clampf (s.entry * (1.0f - 0.5f * w) + 0.5f * w * (0.5f + 0.5f * personTrait (who, 7)), 0.0f, 1.0f);
            s.tilt   = w * (0.5f + 0.5f * personTrait (who, 8));
            s.skew   = w * personTrait (who, 9);
            s.hold   = w * (0.5f + 0.5f * personTrait (who, 10));
            s.swayHz = 0.2f + 0.15f * (0.5f + 0.5f * personTrait (who, 12));
            s.box    = w * personTrait (who, 11);
        }
    }

    void readAnew (const AcousticParams& p) noexcept
    {
        if (p.persons > 0.0f && joined == Joined::no) asPersons (p);
        for (auto& s : players)
        {
            if (joined == Joined::no) s.tuning = (s.tuning < 0.0f ? -1.0f : 1.0f) * (0.2f + std::abs (s.tuning)) * p.tuned;
            s.startCents = (2.5f + 1.5f * std::abs (s.startCents)) * p.settles;
            turnsAs (s, p);
            if (p.bowGoes != 0 && joined == Joined::no && (p.bowGoes > 0) != (s.bowDir > 0.0f))
            {
                s.bowAt  = 1.0f - s.bowAt;
                s.bowEnd = 1.0f - s.bowEnd;
                s.bowDir = -s.bowDir;
            }
        }
    }

    /** A stroke sets in: at the start of the note (noteStart) or after a turn. What kind of start
        it gets depends on how hard the note is played and where the bow stands, and on luck.

        Too heavy for its speed (a hard start near the frog): the string sticks too long. The first
        3 to 6 cycles run long, 10 to 30 cents flat, and every second one comes out 10 to 15 %
        weaker: the bite, gone within 40 ms on a violin and 70 ms on a cello or bass.
        Too light for its speed (a soft start, or the tip): the string slips twice in a cycle. The
        note loses 6 dB of its fundamental to its octave and the hair is heard, for 30 to 80 ms.
        At a medium velocity a start is clean, and so are most turns: a turn at the frog is firm
        and one in three may bite, a turn at the tip is light and airy. */
    void strike (Player& s, bool noteStart, float velocity01, float bowKnob, float f0, float biteSeconds,
                 float apart, float moved, bool trembles, bool bites) noexcept
    {
        // (Drawn whatever is switched on: the bows then turn at the same moments at any Movement.)
        const float luck = rng2.nextUnipolar(), cycles = rng2.nextUnipolar(), weaker = rng2.nextUnipolar();
        const float flat = rng2.nextUnipolar(), lasts = 0.03f + 0.05f * rng2.nextUnipolar();
        // (the bounce: 6 Hz at the frog, 13 Hz in the middle of the bow, 30 Hz at the tip)
        if (trembles) { s.tremble = noteStart ? 1.0f : apart; s.tremPhase = 0.0f; s.tremHz = 6.0f * std::exp2 (2.3219281f * s.bowAt); }
        if (! bites) return;

        const float hardness = (velocity01 - 0.8f) * 5.0f + (bowKnob - 0.55f) * 2.0f;
        const float softness = (0.45f - velocity01) * 4.0f + (0.55f - bowKnob) * 2.0f;
        float hard, soft;
        if (noteStart)
        {
            hard = clampf (hardness, 0.0f, 1.0f) * (1.0f - 0.7f * s.bowAt) * (1.0f - 0.8f * apart * luck);
            soft = clampf (softness, 0.0f, 1.0f) * (0.7f + 0.3f * s.bowAt) * (1.0f - 0.8f * apart * luck);
        }
        else
        {
            hard = clampf (0.6f + hardness, 0.0f, 1.0f) * clampf (1.0f - 2.5f * s.bowAt, 0.0f, 1.0f) * std::max (0.0f, 3.0f * luck - 2.0f) * apart;
            soft = clampf (0.4f + softness, 0.0f, 1.0f) * clampf (2.5f * s.bowAt - 1.5f, 0.0f, 1.0f) * (0.5f + 0.5f * luck) * apart;
        }
        hard *= moved;
        soft *= moved;
        if (hard > 0.02f)
        {
            s.biteTotal = s.biteLeft = std::min (3 + (int) (3.99f * cycles), std::max (2, (int) (biteSeconds * f0)));
            s.biteDepth = (0.10f + 0.05f * weaker) * hard;
            s.biteCents = (10.0f + 20.0f * flat) * hard;
        }
        if (soft > 0.02f)
        {
            s.surface  = std::max (s.surface, soft);
            s.surfHold = 0.5f * lasts;
            s.surfFall = 0.2f * lasts;
        }
    }

    float sr = 48000.0f, rateTrim = 1.0f, seconds = 0.0f, lastLevel = 0.0f, pitchSlow = 60.0f, normNow = 0.0f;
    float bowContact = 1.0f, releaseLevel = 1.0f, waNow = 0.0f, wbNow = 0.0f, glNow = 0.0f, grNow = 0.0f;
    float seatWidth = -1.0f, noiseHz = 0.0f, placeNow = 3.0f;
    float notePace = 0.5f, sinceTurn = 10.0f, loud = 0.0f, contact = 0.0f;      // the note's bow speed in its range; seconds since anybody turned; see render
    float overZ[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, overA1 = 1.0f, overA2 = 0.0f, overA3 = 0.0f, overPitch = -1000.0f;   // the high-pass on the note's way to the small resonances
    // the strings: what they were last worked out for, how long the note rings and how many of its
    // players are on a plain string (both over all its players); and how much of a soloist plays
    float strungPitch = -1000.0f, strungCore = -1.0f, strungBy = -1.0f, ringNote = 1.0f, plainNote = 0.0f, ringNow = 1.0f, alone = 0.0f;
    int   strungInstrument = -1, strungCount = 0;
    bool  wasReleased = false;
    int   block = 0, live = 0, seatCount = 0;
    // how the note is played, and what makes this stroke or pluck another than the last (see startAnew)
    int     how = 0;
    Gesture gesture = kSustained;
    bool    upBow = false, isAgain = false, done = false;
    float   strokeLate = 0.0f, strokeGain = 1.0f, strokePress = 0.0f, strokeLength = 0.1f, strokeHurry = 0.0f;       // hurry: 1 in a fast run
    bool    letGo = false;                          // the key is up (a short stroke goes on; what it left ringing is stopped)
    float   scatter = kPluckApart;     // seconds between the first and the last pluck (or tick) of the players
    // the ornament: which, how far it goes, how far a note that grows is under its full level (dB), the seconds
    // since the key of a note that falls was let go (-1: it is down), the level it had and how long it waits on its
    // pitch before it falls, how many times as fast as usual the ornament goes (and as long as usual it takes), and what
    // the first player does
    int      frill = 0;
    float    frillFar = 0.5f, grown = 0.0f, sinceUp = -1.0f, fallsFrom = 0.0f, fallWaits = 0.0f, frillQuick = 1.0f, frillTakes = 1.0f;
    Ornament led;
    float   lastOut[2] = { 0.0f, 0.0f }, fade[2] = { 0.0f, 0.0f }, fadeFall = 0.98f;       // what was heard last, and what is left of it when the string is played again
    // The short strokes: the memory of their strings and of the players beside; the figures of the instrument, and
    // the place among the instruments they were looked up for; the hand that damps the top (Cutoff); the levels
    // the last block ended with; whether something of a stroke is still to be heard.
    std::vector<float> strings, beside;
    size_t besideMask = 0, besideAt = 0;
    StrokeBook::Row figures {};
    struct Levels { float a = 0.0f, b = 0.0f, l = 0.0f, r = 0.0f, note = 0.0f, norm = 0.0f; };
    Levels strokeNow;
    float  figuresAt = -1.0f, strokeTone[6] = {}, strokeSplit[8] = {}, strokeTilt = 0.0f, fellTop = 0.0f, fellBy = 0.0f, strokeBite = 1.0f, loudFall = 0.98f, thinning = 0.0f;
    bool   strokesLeft = false;
    // How loud the player beside is, how far apart the two directions of swing are in pitch, and the level of
    // every way of playing, so that it is as loud as a held note (its loudest 50 ms).
    static constexpr float kBeside = 0.8f, kWaysApart = -0.0004f;
    // How long it takes the player beside to drift to where they are going (seconds).
    static constexpr float kBesideDrifts = 0.4f;
    static constexpr float kStrokeLevel[(int) AcousticArticulation::count] = { 1.0f, 1.17f, 1.15f, 2.0f, 1.46f, 1.59f, 1.28f, 1.0f, 1.39f };
    // rng2: everything the travelling bows draw; rng3: the grain of noise and tone; rng4: a soloist's habits;
    // rng5: what differs from stroke to stroke; rng6: tremolo and ornaments; rng7: what a hand does to a string
    // rng8: the strokes of a tremolo that is read; rng9: what moves by itself (Alive); rng10: how a section slides;
    // rng11: the string of Alive, and where a finger lands on it
    Random rng, rng2, rng3, rng4, rng5, rng6, rng7, rng8, rng9, rng10, rng11;
    // ALIVE. On a recorded player every overtone of a held note moves by itself: slowly by 2 dB and more, and by 1 to 2 dB
    // with the vibrato, the low ones too, neighbors hardly alike. So sixteen narrow bands beside each other (kOwnAt, in
    // overtones, and kOwnWide) get louder and softer each on their own: by kOwnDb (one spread) about kOwnHz times a second,
    // and by kOwnHandDb with the vibrato, every band in a direction of its own, the upper ones less (kOwnTopHand); never by
    // more than kOwnMost dB, and on some notes far more than on others (kOwnApart, in octaves). Two copies of the wave a
    // wandering time apart do much the same far more cheaply, and sound like a phaser: their dips lie at
    // equal distances and travel together (tools/bench/scores/players/sweep.py hears that). More of the note goes round the
    // small resonances, too (kAliveUnder: how far their high-pass comes down). The left hand
    // is never quite still either: a fine unrest (kAliveFine) and a slow way (kAliveWay), both in cents, and a vibrato
    // a little quicker (kAliveRate) and uneven in speed and depth (kAliveUneven). Fitted to four recorded players, each
    // alone in a room without any echo (tools/bench/scores/players/tell.py): change it by measurement only.
    // Where the bow sets in anew the treble overshoots (above kAliveEdgeHz, by kAliveEdge times itself, for kAliveEdgeStays and
    // then fading over kAliveEdgeLasts), and where it turns between two notes the sound all but stops for a moment (kAliveTurn,
    // kAliveTurnLasts) and catches at once (kAliveCatch: how much of the usual time that takes). And no two strokes have
    // the same tone: the upper overtones are kAliveTone dB (one spread) stronger or weaker, related to the stroke before.
    // How bright a start is and how long a turn takes differ too (kAliveBites, in dB, more on the low instruments:
    // kAliveLower; kAliveTurnApart, in octaves), and so does the unrest of the pitch (kAliveFineApart, in octaves). A bow
    // that eases off or leaves the string takes the top of the note first: for every dB the note has fallen from where it
    // was (forgotten within kAliveFallKept seconds) the top closes by kAliveFallHalves octaves. The short strokes have all
    // of it too, with figures of their own (kAliveShortTone, kAliveShortEdge). kAliveDark: dB less top on cellos and basses.
    // And hair on a string that has not caught yet is heard: the hiss of the bow is stronger by kAliveRubs times itself where a
    // stroke begins and fades over kAliveRubsLast seconds (kAliveShortRubs for the short ones). A bow that hisses as much all
    // along the note is further from the players, not nearer.
    static constexpr float kOwnDb = 3.6f, kOwnHandDb = 1.5f, kOwnHz = 0.3f, kOwnMost = 10.0f, kOwnApart = 1.5f, kOwnTopHand = 0.5f;
    static constexpr float kAliveHz = 0.1f, kAliveUnder = 0.8f;
    static constexpr float kAliveFine = 0.525f, kAliveWay = 2.8f, kAliveRate = 0.14f, kAliveUneven = 0.35f;
    static constexpr float kAliveEdge = 0.6f, kAliveEdgeHz = 4000.0f, kAliveEdgeStays = 0.03f, kAliveEdgeLasts = 0.1f;
    static constexpr float kAliveTurn = 0.63f, kAliveTurnBehind = 0.9f, kAliveTurnLasts = 0.03f, kAliveCatch = 0.1f, kAliveTone = 7.0f;
    static constexpr float kAliveBites = 9.0f, kAliveLower = 3.0f, kAliveShortEdge = 2.0f, kAliveShortTone = 6.0f, kAliveDark = 5.0f;
    static constexpr float kAliveFallHalves = 1.0f, kAliveFallKept = 0.8f, kAliveFallFrom = 1.0f, kAliveTurnApart = 0.8f, kAliveFineApart = 1.0f;
    static constexpr float kAliveRubs = 1.5f, kAliveRubsLast = 0.1f, kAliveShortRubs = 2.0f;
    // The string of a player (BowedString.h). The bow takes about kStringTurns seconds from standing still to its full
    // speed, a stroke more or less by kStringGains octaves; its weight differs by kStringWeights octaves from stroke to stroke, and
    // while it stands kStringRests of it are left. The finger moves the string's length in kStringMoves seconds, and the bow's
    // place strays by kStringStrays of what the player says (all of it, and the overtones there come and go too much).
    // Fingers do not land where they landed before: from note to note the pitch of recorded players strays by 12 cents (one
    // spread), and ours did by 5; kAliveSets, in cents, makes up the rest. Players who share a note are already apart: with all of
    // it on top their upper overtones were 6 dB less of a tone and a held chord stood 15 cents from its tune, so they get kAliveSetsMany of it. 
    // A player alone gets kAliveSetsAlone of it and at most kAliveSetsMost spreads: in a group of soloists two parts on one note stood
    // 10 to 19 cents apart, which is heard as a wrong note.
    static constexpr float kStringTurns = 0.014f, kStringGains = 1.4f, kStringWeights = 0.3f, kStringRests = 0.32f, kStringMoves = 0.0015f, kStringStrays = 0.6f;
    static constexpr float kStringHeavy = 2.0f, kStringHeavyHz = 1500.0f, kStringAir = 0.7f, kStringAirHz = 4500.0f, kAliveSets = 9.0f, kAliveSetsMany = 0.35f, kAliveSetsMost = 1.2f, kAliveSetsAlone = 0.4f, kAliveGrows = 0.5f;
    Rates rates, chance;            // chance: the pace of what is drawn once per control block, where several are played at once
    Ahead store;
    bool  sits = false;             // one player alone has a chair on the stage (see SectionChairs)
    int   upFor = 0;                // for how many samples the key has been up
    std::array<Player, kMaxPlayers> players;
    std::array<BowedStrings, (size_t) (kMaxPlayers + 3) / 4> bowed;
    SvfBandpass noiseBand[2];
    float noiseNow[2] = { 0.0f, 0.0f };
    // The section behind the players, and the stage: how much of the players is heard from there, the chair of one
    // player alone (-1: a soloist's), what the families of the desks get of the note, and what was sent there last
    // (and what is left of that when a short stroke takes the string over).
    SectionPlayers section;
    Joined joined = Joined::no;                     // whether the note went on from another one, and how
    int   chair = -1;
    float stageNow = 0.0f, daNow = 0.0f, dbNow = 0.0f, deskLast[SectionBus::kDesks] = {}, deskFade[SectionBus::kDesks] = {};
};

} // namespace jousimies::dsp
