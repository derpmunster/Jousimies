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
          The same string can also be struck or PLUCKED: short bows have a
          stroke of their own length (the bow stops the string, or leaves it
          and lets it ring), a pluck sets a real string going, a line one
          wave long that loses its overtones as it goes round, and the box
          answers the finger with a thump. However long the key is held, the
          note is over when the stroke or the string is. Velocity is force,
          no stroke is quite like the last, and the players' waves are dealt
          out so that no note of a fast run falls into a hole.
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

    It is a model of the signal, not of the friction between bow and string:
    cheaper, easier to control, and in a section the difference is small.

    No samples, no recorded impulse responses: waves, noise and resonators.
  ==============================================================================
*/
#pragma once

#include "AnalogDrift.h"
#include "Formant.h"
#include <array>
#include <complex>
#include <vector>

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

/** What every note of the Acoustic engine is told, once per control block. */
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
    float spread      = 0.3f;   // the Stereo Spread knob: how far apart the players sit
    float size        = 0.0f;   // the size of the boxes (AcousticBodies), -1 smaller .. +1 larger: the players know their instruments
    float movement    = 0.5f;   // how much of the bow's travel is heard: 0 a bow that only turns .. 0.5 as players bow .. 1 twice that, a restless bow
    float texture     = 0.5f;   // what the bow's noise is made of: 0 a steady hiss .. 0.5 the grain of hair and rosin .. 1 a close, gritty bow
    float sustain     = 1.0f;   // the sustain level of the note's volume envelope: the loudness this note calls normal
    float strung      = 0.0f;   // 0 one ideal string for every note .. 1 the four strings of the instrument (in between only while one hands over to the other)
    float core        = 1.0f;   // what the four strings are made of: 0 gut, 1 synthetic, 2 steel (in between as above)
    float solo        = 0.0f;   // the habits of one player alone: 0 none .. 1 a soloist
    float bright      = 0.0f;   // the violins' box: 0 the full one .. 1 the bright one
    float wood        = 1.0f;   // how much of the violins' small resonances is heard (both: the players know their instruments)
    float tune        = 0.0f;   // how far the instruments are tuned off the usual pitch, in semitones (-0.5 .. 0.5)
    float mute        = 0.0f;   // the mute on the bridge (AcousticBodies): under it a plucked string rings shorter
    int   frill       = 0;      // AcousticFrill: the ornament of the note (settled when it starts)
    float frillAmount = 0.5f;   // how far it goes: 0 a hint of it .. 1 all of it (how deep, how long or how fast: see AcousticNote::ornament and growth)
    bool  crowded     = false;  // very many notes sound: one that has all but faded makes do with two players
    AcousticBowing* bowing = nullptr;        // what one short stroke hands on to the next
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

    /** How an instrument answers a finger that plucks it. ringLow and ringHigh: seconds to 60 dB
        down on its lowest and on its highest note (lowest and highest: those notes). fingerHz:
        where the flesh of the finger rounds the pluck off, at a medium force. topShorter: how many
        times faster the eighth overtone dies than the fundamental. thump: how much of the pull the
        box hears as it is let go; airHz and woodHz: the two resonances it answers with, and
        thumpSeconds: how long they take to 20 dB down. snap: the string that hits the fingerboard,
        against the string that rings. */
    struct Plucking { float lowest, highest, ringLow, ringHigh, fingerHz, topShorter, thump, airHz, woodHz, thumpSeconds, snap; };
    static constexpr Plucking kPlucking[kFamilies] = {
        { 28.0f,  60.0f, 3.0f, 1.5f,  650.0f, 5.0f, 0.32f,  61.0f, 113.0f, 0.040f, 2.25f },    // basses
        { 36.0f,  76.0f, 1.8f, 0.8f, 1000.0f, 6.0f, 0.24f, 100.0f, 183.0f, 0.035f, 1.6f },    // cellos
        { 48.0f,  84.0f, 0.8f, 0.4f, 1700.0f, 7.0f, 0.21f, 228.0f, 412.0f, 0.028f, 1.2f },    // violas
        { 55.0f, 100.0f, 0.6f, 0.3f, 2300.0f, 8.0f, 0.21f, 278.0f, 503.0f, 0.025f, 1.0f },    // violins
    };
    /** Where the finger plucks: this far from the bridge (a quarter to a third of the string). */
    static constexpr float kPluckPlace = 0.29f;
    /** How bright a harmonic is: the corner of its tone against its pitch, at a natural bow. */
    static constexpr float kTouchedCorner = 1.78f;

    /** Seconds to 60 dB down for a plucked note (synthetic strings, no mute). */
    static float pluckRing (int family, float pitch) noexcept
    {
        const auto& k = kPlucking[(size_t) std::clamp (family, 0, kFamilies - 1)];
        return k.ringLow * std::pow (k.ringHigh / k.ringLow, clampf ((pitch - k.lowest) / (k.highest - k.lowest), -0.2f, 1.2f));
    }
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
    static constexpr int kSections = kPeaks + 7;   // two low cuts, the peaks, dip, hill, the mute, two cuts over the top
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
        float ringing = 0.0f;    // how much of the open strings that ring along is heard
        float core    = 1.0f;    // what the strings are made of: 0 gut, 1 synthetic, 2 steel
        float tune    = 0.0f;    // how far the instruments are tuned off the usual pitch, in semitones
    };

    /** The small resonances of one family's boxes (see the top of the class). */
    struct Wood
    {
        float level;                 // how much of what went round is added (0: these boxes have none)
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
        { 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } } },
        { 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } } },
        { 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } } },
        // (what comes round four lines is 6.3 dB stronger than what went in: 0.321 of it is 1 dB
        // under a direct sound of 0.747, and the two together are as strong as 1)
        { 0.321f, 0.747f, 700.0f, 0.18f, 0.042f, 2000.0f, { { 143.0f, 210.0f, 281.0f, 383.0f }, { 116.0f, 233.0f, 255.0f, 349.0f } } },
    };

    /** The open strings that ring along: how long the thickest one rings at its own pitch on
        synthetic strings (seconds to 60 dB down; every thinner string a tenth less), where a
        ring is a third as long, and how much a string gives back of a held note that sits on it
        (less on cellos and basses, where a note finds two of its strings at once more often). */
    static constexpr float kRingSeconds[kFamilies] = { 1.8f, 1.5f, 1.25f, 1.1f };
    static constexpr float kRingTopHz[kFamilies]   = { 900.0f, 1300.0f, 2000.0f, 2600.0f };
    static constexpr float kRingLevel[kFamilies]   = { 0.08f, 0.08f, 0.11f, 0.11f };

    /** What the small resonances do at one frequency: what is left of the direct sound plus
        what came round the lines (a complex gain; 1 for a box without them).
        overtone: which overtone of its note the frequency is (1 the fundamental, 2 the octave
        above it and so on; it need not be whole). 0: a sound that goes round whole, as a click
        or a noise does. */
    static std::complex<float> woodGain (int family, int side, float hz, float overtone = 0.0f) noexcept
    {
        const auto& w = kWood[(size_t) std::clamp (family, 0, kFamilies - 1)];
        if (w.level <= 0.0f) return { 1.0f, 0.0f };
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
        bright: 0..1, how far the violins' box is turned into the bright one. */
    static std::array<Section, kSections> design (int family, int side, float size, float mute, float bright = 0.0f) noexcept
    {
        Box t = kBoxes[(size_t) std::clamp (family, 0, kFamilies - 1)];
        if (family == kViolins && bright > 0.0f)
        {
            // (the same resonances in the same places: gains and tops go from the one box to the other)
            const float b = std::min (1.0f, bright);
            auto toward = [b] (float& from, float to) noexcept { from += (to - from) * b; };
            for (int i = 0; i < kPeaks; ++i) toward (t.peaks[i].gainDb, kBrightViolin.peaks[i].gainDb);
            toward (t.dip.gainDb,  kBrightViolin.dip.gainDb);
            toward (t.hill.gainDb, kBrightViolin.hill.gainDb);
            toward (t.topHz,       kBrightViolin.topHz);
            toward (t.top2Hz,      kBrightViolin.top2Hz);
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
        return out;
    }

    /** What the big resonances and the cuts of a box do at one frequency, in dB: all of the box
        but its small resonances. */
    static float sectionsDb (int family, int side, float size, float mute, float hz, float bright = 0.0f) noexcept
    {
        float db = 0.0f;
        for (const auto& sec : design (family, side, size, mute, bright))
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
            db += 20.0f * std::log10 (std::max (1.0e-6f, std::abs (h)));
        }
        return db;
    }

    /** What a box does at one frequency, in dB, small resonances and all (for the tests).
        overtone: as for woodGain; left out, it is what the box does to a click. */
    static float responseDb (int family, int side, float size, float mute, float hz, float overtone = 0.0f) noexcept
    {
        return sectionsDb (family, side, size, mute, hz)
             + 20.0f * std::log10 (std::max (1.0e-6f, std::abs (woodGain (family, side, hz, overtone))));
    }

    //==============================================================================
    /** How loud each box makes each note. A box lifts a note that sits on one of its resonances
        by several dB over its neighbours; the players even most of that out (AcousticNote::render). */
    struct NoteLevels
    {
        static constexpr int kPerSemitone = 4, kLowNote = 12, kHighNote = 108;
        static constexpr int kSize = (kHighNote - kLowNote) * kPerSemitone + 1;
        static constexpr int kBright = kFamilies;      // (the violins' bright box comes after the four families)

        /** One way of playing: bowed, what the box does to the level of the note at that pitch (both
            sides together); plucked, how loud the note comes out of the box in its first 50 ms (a
            finger is as soft on a high note as on a low one, and a high one is over sooner); touched,
            how loud a harmonic comes out of it (all but its fundamental, so it goes with the box more
            than any other note). */
        struct Table
        {
            float db[kFamilies + 1][kSize];
            float mean[kFamilies + 1];       // the average over the instrument's own notes
        };
        Table bowed, plucked, touched;
        enum class Played { bowed, plucked, touched };

        static float dbFor (const Table& t, int box, float pitch) noexcept
        {
            const float x = clampf ((pitch - (float) kLowNote) * (float) kPerSemitone, 0.0f, (float) (kSize - 1) - 0.001f);
            const int   i = (int) x;
            return t.db[box][i] + (t.db[box][i + 1] - t.db[box][i]) * (x - (float) i);
        }

        /** The gain that brings a note to the common level: all of what the box does on average,
            and kEvenOut of what it does to this note more or less than to the others.
            bright: how far the violins' box is turned into the bright one. */
        float gainFor (int family, float pitch, float bright = 0.0f, Played how = Played::bowed) const noexcept
        {
            const Table& t = how == Played::plucked ? plucked : how == Played::touched ? touched : bowed;
            if (family != kViolins || bright <= 0.0f) return gainOf (t, family, pitch);
            if (bright >= 1.0f) return gainOf (t, kBright, pitch);
            const float full = gainOf (t, family, pitch);
            return full + (gainOf (t, kBright, pitch) - full) * bright;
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
        lastSize = lastMute = lastBright = 1.0e9f;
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
        goingRound = ringingAlong = false;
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

        // (what is switched off is not worked out, and forgets what it held: switched on again it
        // starts from silence, not from an old note)
        const bool round = set.wood > 0.0f, rings = set.ringing > 0.0f;
        if (goingRound && ! round)   for (auto& family : wood) for (auto& side : family) side.reset();
        if (ringingAlong && ! rings) for (auto& family : open) family.reset();
        goingRound = round; ringingAlong = rings;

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
                if (round) wood[f][side].process (x, side == 0 ? bus.overL[f] : bus.overR[f], n, set.wood);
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

    // the bright violin: the same resonances, the middle held back by a wide dip, the top lifted by
    // a wide hill and let out farther
    static constexpr Box kBrightViolin =
        { 208.0f,
          { { 278.0f, 9.0f, 14.0f }, { 405.0f, 3.0f, 16.0f }, { 458.0f, 9.0f, 18.0f }, { 548.0f, 10.0f, 18.0f }, { 690.0f, 5.0f, 10.0f },
            { 880.0f, 5.0f, 10.0f }, { 1150.0f, 4.0f, 9.0f }, { 1480.0f, 4.0f, 8.0f }, { 1820.0f, 5.0f, 8.0f }, { 2250.0f, 4.0f, 8.0f },
            { 2800.0f, 5.0f, 8.0f }, { 3350.0f, 4.0f, 7.0f }, { 4100.0f, 3.0f, 6.0f } },
          { 1000.0f, -4.0f, 0.9f }, { 2500.0f, 3.5f, 1.2f }, 1800.0f, 5200.0f, 8000.0f };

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
        for (int box = 0; box <= kFamilies; ++box)
        {
            const bool brightOne = box == NoteLevels::kBright;       // (which has no small resonances)
            const int  f = brightOne ? kViolins : box;
            // the big resonances and the cuts on a fine grid first: each side, as power
            for (int side = 0; side < 2; ++side)
                for (int g = 0; g < kGrid; ++g)
                    power[side][(size_t) g] = std::pow (10.0f, 0.1f * sectionsDb (f, side, 0.0f, 0.0f, 16.0f * std::exp2 ((float) g / (float) kPerOctave), brightOne ? 1.0f : 0.0f));
            const bool lines = ! brightOne && kWood[f].level > 0.0f;
            // then every note: its overtones at a natural bow (a sawtooth, rounded off above twelve
            // times its pitch, see AcousticNote), each one through the box, and what the small
            // resonances make of each (they are too narrow for the grid: worked out where the
            // overtone stands)
            for (int i = 0; i < NoteLevels::kSize; ++i)
            {
                const float pitch  = (float) NoteLevels::kLowNote + (float) i / (float) NoteLevels::kPerSemitone;
                const float f0     = midiNoteToHz (pitch);
                const float corner = 12.5f * f0 * std::exp2 (0.025f * std::max (0.0f, 57.0f - pitch));
                // (a plucked note: the overtones of a square wave as long high as the finger's place is far
                // from the bridge, rounded off by its flesh, each as strong as it is on average while the
                // first 50 ms go by; see PluckedString)
                const auto& finger = AcousticStrings::kPlucking[f];
                const float rings  = AcousticStrings::pluckRing (f, pitch);
                double in = 0.0, out = 0.0, pluckedOut = 0.0, touchedOut = 0.0;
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
                    const float flesh = 1.0f / (1.0f + (hz / finger.fingerHz) * (hz / finger.fingerHz));
                    const float swing = 0.45015816f * std::sin (kPi * AcousticStrings::kPluckPlace * (float) k) / (float) k;      // (a square wave of height one: sqrt (2) / pi of it)
                    const float dies  = 13.815511f * 0.05f / rings * (1.0f + (finger.topShorter - 1.0f) * (float) (k * k - 1) / 63.0f);
                    pluckedOut += (double) (swing * swing * flesh * flesh * gain * (1.0f - std::exp (-dies)) / dies);
                    const float flute = 1.0f / (1.0f + (float) (k * k) * (1.0f / (AcousticStrings::kTouchedCorner * AcousticStrings::kTouchedCorner)));
                    touchedOut += (double) (flute * flute * gain / (float) (k * k));
                }
                t.bowed.db[box][i]   = (float) (10.0 * std::log10 (std::max (1.0e-9, out / std::max (1.0e-12, in))));
                t.plucked.db[box][i] = (float) (10.0 * std::log10 (std::max (1.0e-9, pluckedOut)));
                t.touched.db[box][i] = (float) (10.0 * std::log10 (std::max (1.0e-9, touchedOut / std::max (1.0e-12, in))));
            }
            for (auto* table : { &t.bowed, &t.plucked, &t.touched })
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
            const auto sections = design (family, side, lastSize, lastMute, lastBright);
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
            on = w.level > 0.0f;
            if (! on) { for (auto& b : buffer) b.clear(); return; }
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
            if (! on) return;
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
        bool   on = false;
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
    bool  goingRound = false, ringingAlong = false;
    float sr = 48000.0f, lastSize = 1.0e9f, lastMute = 1.0e9f, lastBright = 1.0e9f;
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
/** One plucked string: a line as long as one wave of it. What is on it goes round, and loses a
    little on every pass, the top more than the bottom, so the highs die first.

    THE PLUCK. A finger pulls the string aside at one place, holds it there and lets it go. While
    the string swings, the bridge feels a square wave: high for as long as the finger's place is
    far from the bridge (a quarter to a third of the string). That is what gives the pluck its
    overtones, and why the ones with a still point under the finger are missing. The flesh of the
    finger rounds the corners. (The thump of the box, which had been holding the pull and is rid of
    it all at once, belongs to the note: see AcousticNote::pluckAll.)

    The memory belongs to the note (see AcousticNote::prepare). */
class PluckedString
{
public:
    /** A pluck: the length of the wave in samples, the finger's place on the string (0.5 the middle,
        0.1 close to the bridge), how soft the finger is (the coefficient of two low-passes), and how
        many samples from now it lets go. */
    struct Pluck { float period, place, finger, wait; };

    void attach (float* memory, size_t size) noexcept { line = memory; mask = size - 1; reset(); }      // size: a power of two

    void reset() noexcept
    {
        low = 0.0f;
        soft[0] = soft[1] = 0.0f;
        pulling = sounding = false;
    }

    /** The finger lets go. (What still rang on the string is gone: the note fades it, see AcousticNote.) */
    void pluck (const Pluck& p) noexcept
    {
        std::fill (line, line + mask + 1, 0.0f);
        low = 0.0f;
        soft[0] = soft[1] = 0.0f;
        now = p;
        corner = (1.0f - p.place) * p.period;
        age  = -p.wait;
        area = 0.0f;
        end  = p.period + 16.0f / std::max (0.001f, p.finger);
        pulling = sounding = true;
    }

    /** How the string rings: `seconds` to 60 dB down at its own pitch hz, and its eighth overtone
        `topShorter` times as fast. */
    void setRing (float hz, float seconds, float topShorter, float sr) noexcept
    {
        constexpr float kTop = 8.0f;
        const float rounds = std::max (1.0f, hz * seconds);                                     // how often the wave goes round until then
        const float pass   = std::pow (10.0f, -3.0f / rounds);
        const float more   = std::min (0.6f * kTop * kTop, std::pow (10.0f, 6.0f * (topShorter - 1.0f) / rounds));   // (a pass at the top against one at the bottom, as power)
        const float topHz  = std::min (hz * std::sqrt ((kTop * kTop - more) / std::max (1.0e-6f, more - 1.0f)), 0.45f * sr);
        const float g = std::tan (kPi * topHz / sr), w = kTwoPi * std::min (hz, 0.45f * sr) / sr, t = std::tan (0.5f * w) / g;
        damp = g / (1.0f + g);
        keep = std::min (0.99999f, pass * std::sqrt (1.0f + t * t));
        held = std::atan (t) / w;                                                               // what the low-pass holds the wave back, in samples
    }

    /** The length of one wave in samples: reached n samples from now (n = 0: at once). */
    void setPeriod (float samples, int n) noexcept
    {
        const float to = clampf (samples - held, 2.0f, (float) (mask - 4));
        if (n <= 0) { delay = to; delayStep = 0.0f; }
        else        delayStep = (to - delay) / (float) n;
    }

    float next() noexcept
    {
        // once round the string (read between two samples, third order)
        delay += delayStep;
        const int    whole = (int) delay;
        const float  f = delay - (float) whole, up = f + 1.0f, down = f - 1.0f, down2 = f - 2.0f;
        const size_t from = at - (size_t) whole;
        const float  back = -f * down * down2 * (1.0f / 6.0f) * line[(from + 1) & mask] + up * down * down2 * 0.5f * line[from & mask]
                            - up * f * down2 * 0.5f * line[(from - 1) & mask] + up * f * down * (1.0f / 6.0f) * line[(from - 2) & mask];
        const float  v = (back * keep - low) * damp;
        float y = v + low;
        low = y + v;

        if (pulling)
        {
            // the first wave: low until the corner that ran away from the bridge is back, then high
            // (each sample takes the mean of the square wave over its own time, so that a corner
            // between two samples stays where it is)
            age += 1.0f;
            const float sum = age <= 0.0f ? 0.0f : age < corner ? -now.place * age : age < now.period ? (1.0f - now.place) * (age - now.period) : 0.0f;
            soft[0] += now.finger * (sum - area - soft[0]);
            soft[1] += now.finger * (soft[0] - soft[1]);
            area = sum;
            y += soft[1];
            if (age > end) pulling = false;
        }
        line[at] = y;
        at = (at + 1) & mask;
        return y;
    }

    bool sounding = false;

private:
    float* line = nullptr;
    size_t mask = 0, at = 0;
    float  delay = 100.0f, delayStep = 0.0f, held = 0.0f, keep = 0.99f, damp = 1.0f, low = 0.0f;
    Pluck  now { 100.0f, 0.3f, 0.2f, 0.0f };
    float  age = 0.0f, area = 0.0f, corner = 70.0f, end = 0.0f, soft[2] = { 0.0f, 0.0f };
    bool   pulling = false;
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

    TREMOLO: the bow goes to and fro on a few centimetres of hair, some 10 to 13 times a second, with
    a dip of 6 to 9 dB at every turn. Every player has a speed of their own and no two strokes are
    alike, so the players of a note are never in step: one player shakes, a section shimmers.

    HARMONICS: the finger touches the string where it would divide it, and does not press. What is
    left is a flute of a tone, two or three overtones deep, with the air of the bow around it; it
    takes 80 ms to speak and hardly has a vibrato. It sounds where the key is. As a player finds it
    an octave or more above the open string, a larger instrument takes the note than would stop it there.

    COL LEGNO: the wood of the bow strikes the string. A tick, a short ring of the string under it,
    and a section that never lands together.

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
        // the lines of the plucked strings: each holds one wave of the lowest note there is (16 Hz)
        size_t size = 64;
        while ((float) size < sr / 16.0f + 8.0f) size <<= 1;
        lines.assign (size * (size_t) kMaxPlayers, 0.0f);
        for (int i = 0; i < kMaxPlayers; ++i) players[(size_t) i].wire.attach (lines.data() + size * (size_t) i, size);
        for (int i = 0; i < kMaxPlayers; ++i)
            players[(size_t) i].drift.prepare (controlRate, (0x9E3779B9u * (uint32_t) (index * kMaxPlayers + i + 11)) | 1u, 1.3f + 0.4f * (float) i);
        // (white noise is spread over everything up to half the sample rate: this keeps the hiss the same at any rate)
        rateTrim = std::sqrt (sr / 48000.0f);
        rates = {};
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
            s.shape = 1.0f; s.snapIn = -1.0f; s.click = s.finger = 0.0f; s.wire.reset();
            s.trill = 0.0f; s.shakeNow = 0.0f;
        }
        for (auto& b : noiseBand) b.reset();
        noiseNow[0] = noiseNow[1] = 0.0f;
        for (auto& z : overZ) z = 0.0f;
        lastLevel = 0.0f;
        loud = contact = 0.0f;
        alone = 0.0f;
        ringNow = 1.0f;
        for (auto& t : tone) t = 0.0f;
        lastOut[0] = lastOut[1] = fade[0] = fade[1] = 0.0f;
        for (auto& t : thumps) t.l[0] = t.l[1] = t.r[0] = t.r[1] = 0.0f;
        thumpLeft = 0;
        how = frill = 0;
        sinceUp = -1.0f;
        grown = 0.0f;
        led = {};
        done = false;
        live = 0;
        block = 0;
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
        sinceTurn = 10.0f;
        seconds = 0.0f;
        bowContact = 1.0f;
        releaseLevel = 1.0f;
        wasReleased = false;
        isAgain = ! isFresh;
        done = false;
        block = 0;
    }

    /** Adds n (<= kControlBlock) samples into the bus of the note's instrument.
        pitchIn: fractional MIDI note with the note's bend, without any vibrato (each player has their own).
        level: the note's volume envelope now (the bow's speed; the ramp from the last call is made here).
        A note that starts itself (startsItself) wants one without an attack.
        brightHz: where the Cutoff knob, the filter envelope, velocity and the note's own modulation
        have the filter: here it is how bright the bow may get.
        released: the key is up, so the bow has left the string and the note rings out. */
    void render (const AcousticParams& p, float pitchIn, float level, float brightHz, float velocity01,
                 float pressure, float timbre, bool released, float gainL, float gainR, AcousticBus& bus, int n) noexcept
    {
        const float dt = (float) n / sr;
        seconds += dt;
        const bool first = block == 0;
        ++block;
        if (n != rates.n) rates.set (n, dt);

        // How the note is played is settled when it starts, and so is its ornament.
        const int before = how;
        if (first)
        {
            how      = p.articulation;
            frill    = frillFor (how, p.frill);
            frillFar = clampf (p.frillAmount, 0.0f, 1.0f);
            sinceUp  = -1.0f;
            grown    = 0.0f;
            led      = {};
        }
        const bool brief    = isShortStroke (how), plucked = isPlucked (how);
        const bool byItself = startsItself (how, frill);
        const bool marcato  = byItself && ! brief && ! plucked;                   // (or a fortepiano: that starts like one)
        const bool trembles = how == (int) AcousticArticulation::tremolo, touched = how == (int) AcousticArticulation::harmonics;
        if (done) return;                              // (a short note is over, though its key may still be down)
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
        const float aloneTarget = clampf (p.solo, 0.0f, 1.0f) * (p.players <= 1 ? 1.0f : p.players == 2 ? 0.5f : p.players == 3 ? 0.25f : 0.0f);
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
            const float now = std::log2 (clampf (levelIn / std::max (0.25f, p.sustain), 0.5f, 2.0f));
            loud = first ? now : loud + (now - loud) * rates.loudA;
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
        if (first) contact = dynamic ? clampf (played * move * (1.0f / 6.0f), -1.0f / 3.0f, 1.0f / 3.0f) : 0.0f;
        else       contact += (nearer - contact) * rates.contactA;
        const float posMid = clampf (p.position + (timbre - 0.5f) * 0.8f + contact, 0.0f, 1.0f);

        // The start of a stroke: it takes the string a few hundredths of a second to settle into
        // its even stick-and-slip (about 50 ms on a violin, 90 ms on a cello or bass; longer than
        // that is heard as a scratch). A firmer bow catches sooner.
        // The plain upper strings catch a fifth sooner than the wound lower ones, and so does steel.
        float catchT           = catchSecs * (1.0f / 3.0f) * (1.3f - 0.6f * bowBase)
                               * (1.0f - 0.2f * plainNote) * AcousticStrings::byCore (core, 1.0f, 1.0f, 0.8f);
        // (a short stroke and a marcato press before they move, and catch at once; an up-bow has less
        // weight at its start and takes longer)
        if (byItself) catchT *= gesture.quick * (upBow ? 1.4f : 1.0f);
        if (touched)  catchT = 0.045f;                                 // (a harmonic has to be coaxed: 80 ms until it is all there)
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

        // The tone's own grain: hair and rosin never grip twice alike, so the pitch is never quite
        // still. Small on purpose (measured on a violin's G string: 2.3 cents, far less on thin
        // strings, and a listener hears 5): up to 2 cents on the thickest strings and 0.5 on the
        // thinnest, slow and smoothed three times over like the wander below. Never from cycle to
        // cycle: that is a rattle. Slower still on low notes, whose overtones stand close together.
        if (jittery && (rates.jitterN != n || std::abs (f0 - rates.jitterF0) > 0.03f * rates.jitterF0)) rates.setJitter (n, dt, f0);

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

        float inc[kMaxPlayers], ampStep[kMaxPlayers], aStep[kMaxPlayers], betaStep[kMaxPlayers], comb[kMaxPlayers];
        float surfStep[kMaxPlayers];
        bool  soft[kMaxPlayers];
        float noiseTarget[2] = { 0.0f, 0.0f }, crowd = 0.0f;
        // (Very many notes at once, a chord whose predecessors still ring under it: a note that has faded by
        // 12 dB makes do with two players, who then carry it alone.)
        const bool thinned = p.crowded && released && ! plucked && ! first && level < 0.25f * releaseLevel;
        const int  playing = thinned ? std::min (count, 2) : count;
        const int  run     = first ? count : std::max (playing, live);   // (players who leave fade out, see present)
        int   stillHere = playing;
        const float perSecond = hurry / bowTime;                       // hair lengths per second at this note's pace
        // (near the bridge a hard bow's noise grows: 6 dB at Texture 50 %, 10 dB at the top)
        const float nearDb = tex <= 1.0f ? 6.0f * tex : 2.0f + 4.0f * tex;
        sinceTurn = std::min (10.0f, sinceTurn + dt);

        if (first && byItself && ! plucked && ! isAgain && count > 1) strokeGain *= deal (count, false, f0Now, human, wanders, brief ? strokeLength : 0.15f);
        if (plucked) stillHere = pluckAll (p, first, run, count, n, dt, human, apart, lower, between, pitchIn, f0Now, core, vibHz, vibWidth, vibCents, wanders, coreTone,
                                           velocity01, bowBase, posMid, inc, ampStep, noiseTarget, crowd);

        float loudest = 0.0f;                                          // (of the short strokes: when nothing is left of any of them the note is over)
        for (int i = plucked ? run : 0; i < run; ++i)
        {
            auto& s = players[(size_t) i];
            const float drift = s.drift.next();
            // Life: nobody holds a bow dead still. Pitch and level wander a little, slower than 12 Hz.
            // Slow on purpose, and smoothed three times over: whatever of this movement is faster than
            // a few tens of Hz is no longer life, it is a noise beside every overtone of the note
            // (measured: one smoothing left it only 29 dB under the tone, three leave nothing to find).
            s.wanderPitch[0] += rates.wanderA * (rng.nextBipolar() - s.wanderPitch[0]);
            s.wanderPitch[1] += rates.wanderA * (s.wanderPitch[0] - s.wanderPitch[1]);
            s.wanderPitch[2] += rates.wanderA * (s.wanderPitch[1] - s.wanderPitch[2]);
            s.wanderLevel[0] += rates.wanderA * (rng.nextBipolar() - s.wanderLevel[0]);
            s.wanderLevel[1] += rates.wanderA * (s.wanderLevel[0] - s.wanderLevel[1]);
            s.wanderLevel[2] += rates.wanderA * (s.wanderLevel[1] - s.wanderLevel[2]);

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
            // (On a short stroke and a marcato 12 ms are enough to blur the start, and the whole desk is
            // never twice equally early.)
            const float entryAt = byItself ? strokeLate + (i == 0 ? 0.0f : kStrokeApart * s.entry * human) : i == 0 ? 0.0f : 0.03f * s.entry * human;
            const float since   = seconds - entryAt;
            if (since >= 0.0f) { s.starting *= startDecay; if (s.starting < 1.0e-4f) s.starting = 0.0f; }

            // Vibrato: every player's own, never the same speed, depth or start twice. One
            // vibrato shared by all is one instrument through a chorus, however many strings
            // there are. It starts a moment into the note and grows.
            // (A soloist's vibrato never keeps its speed for long: it drifts by a quarter of a Hz
            // either way, over a second or two.)
            float life = 0.0f;
            if (habit > 0.0f)
            {
                s.vibLife[0] += rates.lifeA * (rng4.nextBipolar() - s.vibLife[0]);
                s.vibLife[1] += rates.lifeA * (s.vibLife[0] - s.vibLife[1]);
                life = 0.25f * s.vibLife[1] * rates.lifeUnit * habits;
            }
            const float rate = (vibHz + vibWidth * s.vibRate * human + life) * p.vibratoRate * (1.0f + 0.05f * drift * apart);
            s.vibPhase += rate * dt;
            if (s.vibPhase >= 1.0f) s.vibPhase -= 1.0f;
            const float delay  = std::max (0.05f, 0.3f + 0.15f * s.vibDelay * human);
            const float fadeIn = clampf ((since - delay) / 0.3f, 0.0f, 1.0f);
            const float vibrato = vibCents > 0.0f ? std::sin (kTwoPi * s.vibPhase) * fadeIn * fadeIn * vibCents * std::max (0.0f, 1.0f + 0.4667f * s.vibDepth * human) : 0.0f;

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

            // ---- A short stroke, a marcato ----------------------------------------------
            // Staccato: the bow pulls for a tenth of a second, losing speed, and stops on the string,
            // which stops with it. Spiccato: it bounces off after half of that, and the string rings
            // free. Marcato: a bitten start, 4 dB over the note it then holds.
            float stroke = 1.0f, darker = ringDark, onString = 1.0f, accent = 0.0f, biteNoise = 0.0f;
            const float after = since - s.contact;                  // seconds since the bow has left (short strokes)
            if (byItself && since >= 0.0f)
            {
                if (marcato) accent = since < 0.05f ? 1.0f : std::exp ((0.05f - since) * (1.0f / 0.035f));
                else if (after <= 0.0f) stroke = 1.0f - gesture.fade * since / s.contact;
                else
                {
                    const float fall = std::exp (-6.9078f * after / s.rest);
                    stroke   = (1.0f - gesture.fade) * fall;
                    darker   = 0.3f + 0.7f * std::sqrt (fall);
                    onString = std::exp (-after * (1.0f / 0.008f));
                }
                biteNoise = gesture.noise * (0.4f + 0.6f * velocity01) * (since < gesture.noiseSeconds ? 1.0f : std::exp ((gesture.noiseSeconds - since) * (1.0f / 0.012f)));
                if (brief) loudest = std::max (loudest, stroke);
            }
            else if (brief) loudest = 1.0f;                         // (still to come)
            float turn = 0.0f, lead = 0.0f, fresh = 0.0f, toTurn = 10.0f;     // toTurn: seconds until this player's next turn begins
            s.sinceStroke += dt;
            if (trembles)
            {
                // Tremolo: nothing of all that. A few centimetres of the upper half of the bow, to and
                // fro, as fast as the wrist goes: a dip at every turn, and no stroke quite as long or its
                // turn quite as deep as the last. (Key up: the string rings on from where the bow left it.)
                if (! released && since >= 0.0f)
                {
                    const float was = s.shakeAt;
                    s.shakeAt += s.shakeHz * (1.0f + 0.05f * drift * apart) * dt;
                    if (was < 0.5f && s.shakeAt >= 0.5f) s.changeDip = 1.0f - dbToGain (-(6.0f + 3.0f * rng6.nextUnipolar()) * (0.7f + 0.3f * move));
                    if (s.shakeAt >= 1.0f)
                    {
                        // (the bow pulls the other way now, and the string has to find its stick and slip anew: the
                        // wave does not go on where it was. So no player holds a wave for longer than one
                        // stroke, and that is the sound of a tremolo in a section: without it the players'
                        // dips hide each other, and a chord came out nearly as still as a held one)
                        s.shakeAt = std::min (0.4f, s.shakeAt - 1.0f);
                        s.bowDir  = -s.bowDir;
                        s.shakeHz = s.shakeOwn * (1.0f + 0.12f * rng6.nextBipolar());
                        s.phase  += 0.25f + 0.5f * rng6.nextUnipolar();
                        if (s.phase >= 1.0f) s.phase -= 1.0f;
                    }
                    // (a stroke catches at once, loses a little on its way, and dies into the turn)
                    const float x = s.shakeAt, in = clampf (1.0f - x * 5.0f, 0.0f, 1.0f), out = clampf (x * (1.0f / 0.3f) - (0.7f / 0.3f), 0.0f, 1.0f);
                    s.shakeNow = std::max (in * in * (3.0f - 2.0f * in), 0.25f * clampf ((x - 0.2f) * 2.0f, 0.0f, 1.0f) + 0.75f * out * out * (3.0f - 2.0f * out));
                    s.bowAt    = 0.7f + s.bowDir * 0.06f * (s.shakeAt - 0.5f);
                    // (each stroke bites a little as it sets off: that is what makes it a stroke)
                    fresh = std::max (0.0f, 1.0f - s.shakeAt * 2.5f);
                }
                turn = s.shakeNow;
            }
            else if (! released && s.struck && ! (brief && after > 0.0f))
            {
                float speed = perSecond * (1.0f + 0.1f * drift * apart) * (1.0f - 0.15f * s.pace * apart);
                // (a soloist saves the first bow of a note: it lasts a fifth longer)
                if (s.firstStroke) speed *= 1.0f - habit * (1.0f / 6.0f);
                if (brief) speed *= gesture.speed;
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
                if (x >= 1.0f) { s.turnAge = -1.0f; nextTurn (s); }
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
                const float r    = clampf ((since - 0.15f) / s.bloomIn, 0.0f, 1.0f);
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
            float bowOwn = clampf (bow + s.bowOff * 0.1f * human - 0.046f * lean, 0.0f, 1.0f);
            if (byItself) bowOwn = clampf (bowOwn + strokePress + 0.15f * accent, 0.0f, 1.0f);
            if (trembles) bowOwn = clampf (bowOwn + kShakeBite * fresh, 0.0f, 1.0f);
            const float light = 1.5f - bowOwn;
            bowOwn = clampf (bowOwn + 0.011f * trem * light, 0.0f, 1.0f);

            // Tuning: a fixed place for the whole note, 4 to 10 cents out at Human 50 %, with a
            // slow wander on top. The fixed part makes the steady slow beating of a real section.
            // A firm bow holds the string back and flattens the note: up to 4 cents at the hardest
            // bow, nothing at a natural one. A hard start runs long for its first few cycles (strike).
            float cents = (count > 1 ? s.tuning * human * 10.0f : 0.0f)
                        + drift * human * 3.0f * wanders
                        + s.wanderPitch[2] * rates.wanderUnit * wanders
                        + vibrato * vibShape
                        - s.startCents * s.starting
                        - 2.0f * turn;
            if (jittery)
            {
                s.jitter[0] += rates.jitterA * (rng3.nextBipolar() - s.jitter[0]);
                s.jitter[1] += rates.jitterA * (s.jitter[0] - s.jitter[1]);
                s.jitter[2] += rates.jitterA * (s.jitter[1] - s.jitter[2]);
                cents += s.jitter[2] * (rates.jitterUnit * (0.5f + 1.5f * s.thick) * texed);
            }
            // (stopped high on a thick string a note gives twice as much: see s.high)
            if (flattened)      cents -= flatCents * move * clampf ((bowOwn - 0.6f) * 2.5f, 0.0f, 1.0f) * (1.0f + s.high);
            if (s.biteLeft > 0) cents -= s.biteCents * (float) s.biteLeft / (float) s.biteTotal;
            // (a marcato presses so hard that it pulls the string sharp, and settles)
            if (marcato && since >= 0.0f) cents += s.startCents * s.starting + 10.0f * std::exp (-since * (1.0f / 0.03f)) * moved;
            const float bent = cents * 5.7762265e-4f;                               // 2^(cents/1200), near enough for a semitone
            Ornament frilled;
            if (frill != 0) frilled = ornament (s, since, dt, released, brief ? 0.45f * s.contact : 1.0f);
            if (i == 0) led = frilled;
            s.off = frilled.semis;
            inc[i] = std::min (0.45f, fingerAt (s, i, first, pitchIn, f0Now, frilled.semis, human, dt) * (1.0f + bent + 0.5f * bent * bent) / sr);

            // The bow's place on the string. Where the bow sits, the string cannot swing freely:
            // the overtones that would have a still point there are held back. A second copy of the
            // wave, shifted by the bow's place and taken away, does exactly that; near the bridge it
            // also thins the low overtones and lifts the high ones, as a real bow there does.
            // (A twelfth of the string at the natural place, a fifth over the fingerboard, a twenty-fifth at the bridge.)
            const float posOwn = clampf (posMid + s.posOff * 0.1f * human, 0.0f, 1.0f);
            const float pos    = clampf (posOwn - 0.06f * lean, 0.0f, 1.0f);
            const float beta = (1.0f / 12.0f) * std::exp2 (pos < 0.5f ? 1.2630344f * (1.0f - 2.0f * pos) : -1.0588936f * (2.0f * pos - 1.0f));
            comb[i] = 0.5f - 0.2f * pos;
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
                         * darker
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
                                  * (byItself && count == 1 ? 1.0f : 1.0f + 0.115f * s.levelDb * human)      // (a short note has a level of its own, see startAnew)
                                  * (1.0f + 0.029f * s.wanderLevel[2] * rates.wanderUnit)
                                  * (1.0f - 0.08f * drift * apart)
                                  * (1.0f - 0.115f * lean + 0.122f * lead * move * follow * apart * (1.0f - habit) + 0.059f * trem * light)
                                  * (1.0f + 0.1151f * bloomDb + 0.00663f * bloomDb * bloomDb)                  // (dB as a gain, near enough for 3 dB)
                                  * ((p.parts & AcousticPart::noiseOnly) != 0 ? 0.0f : 1.0f);
            if (byItself)
            {
                s.shape = stroke * strokeGain * (1.0f + 0.585f * accent);
                ampTarget *= s.shape;
            }
            if (frill != 0) ampTarget *= frilled.level;
            if (trembles)   ampTarget *= kShakeLevel;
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
                s.grain[0] += rates.grainA * (rng3.nextBipolar() - s.grain[0]);
                s.grain[1] += rates.grainA * (s.grain[0] - s.grain[1]);
                colour += 0.16609640f * (s.grain[1] * rates.grainUnit * tex - 0.115f * tex * tex            // (dB as a power of two; the second term keeps the average where it was)
                                         + nearDb * clampf ((bowOwn - 0.55f) * 2.2f, 0.0f, 1.0f) * clampf ((posOwn - 0.5f) * 2.0f, 0.0f, 1.0f));
                fast = 1.0f + (hurry - 1.0f) * texed;
            }
            // (the turns of a tremolo come so thick that they are a flutter: half the noise each)
            const float turnNoise = trembles ? 0.7f : 1.5f;
            float hiss = s.onset * s.present * (1.0f + 2.2f * startNoise * s.starting + turnNoise * (1.0f + tipSide) * turn) * (1.0f + s.surfNow) * fast * std::exp2 (colour);
            if (byItself) hiss = s.onset * s.present * strokeGain * onString * (1.0f + startNoise * biteNoise + turnNoise * (1.0f + tipSide) * turn) * (1.0f + s.surfNow) * fast * std::exp2 (colour);
            if (frill != 0) hiss *= frilled.level;
            if (touched)    hiss *= kTouchedAir;
            noiseTarget[0] += hiss * s.panL;
            noiseTarget[1] += hiss * s.panR;
        }
        live = stillHere;
        if (brief && loudest < 1.0e-4f) done = true;

        // More players do not make the note louder; a firmer bow does, a little.
        const float crowdTrim  = 1.0f / std::sqrt (std::max (1.0f, crowd));
        float normTarget = kLevel * (0.75f + 0.5f * bowBase) * swell * crowdTrim;
        if (byItself) normTarget *= gesture.level;
        if (first) normNow = normTarget;
        const float normStep = (normTarget - normNow) / (float) n;
        float lev = lastLevel;
        const float levStep = (level - lastLevel) / (float) n;
        lastLevel = level;

        // The rosin's hiss sits where the instrument sings (around 3 kHz on a violin), some 30 dB
        // under the tone at a natural bow (at Rosin 50 %; on a violin 27 to 33 dB, by the note),
        // 6 dB less on low notes, where there is nothing up there to cover it.
        float hissLevel = kRosin * rosinTrim * rateTrim * clampf (p.rosin, 0.0f, 1.0f) * 2.0f * dbToGain (-6.0f * lowNote) * bowContact * crowdTrim;
        // (a plucked string has no hair on it: what is heard is the skin of the finger, and the string
        // that hits the fingerboard, see pluckAll)
        if (plucked)
        {
            hissLevel = noiseTarget[0] != 0.0f || noiseTarget[1] != 0.0f ? rateTrim * crowdTrim : 0.0f;
            if (hissLevel == 0.0f) for (auto& v : noiseNow) if (std::abs (v) < 1.0e-6f) v = 0.0f;
        }
        float noiseStep[2];
        // (on the plain upper strings it sits a quarter higher than on the wound lower ones)
        // (and the wood of the bow ticks lower than a string snaps)
        const float hissHz = how == (int) AcousticArticulation::colLegno ? std::max (1300.0f, 0.65f * rosinHz) : plucked ? std::max (2000.0f, 1.1f * rosinHz) : rosinHz * (1.0f + 0.25f * plainNote);
        if (std::abs (hissHz - noiseHz) > 1.0f) { noiseHz = hissHz; for (auto& b : noiseBand) b.set (sr, hissHz, 0.7f); }
        for (int c = 0; c < 2; ++c) noiseStep[c] = (noiseTarget[c] * hissLevel - noiseNow[c]) / (float) n;
        const bool hissing = hissLevel > 0.0f || noiseNow[0] != 0.0f || noiseNow[1] != 0.0f;

        // ---- The instrument's bus (two of them where one instrument hands over to the next) ----
        // Every box makes some notes much louder than others (a note that sits on one of its
        // resonances). A player evens most of that out with the bow, and so does this: the note's
        // colour keeps what the box does to it, its loudness only a part.
        const auto& levels = AcousticBodies::noteLevels();
        const float seenAs = pitchSlow + clampf (p.size, -1.0f, 1.0f) * 3.156f;    // (a larger box: as if the note were higher)
        // (Where two instruments share a note, their boxes get the same players and mostly agree:
        // the two add up as one sound, so the shares add up to one. Measured: with shares of equal
        // power the notes at each hand-over came out 3 dB louder than their neighbours.)
        // (A short stroke or a pluck is over before the two have found together, and came out up to 3 dB
        // softer there: it gets half of that back.)
        const float meet = byItself ? 2.0f / (1.0f + std::sqrt (between * between + (1.0f - between) * (1.0f - between))) : 1.0f;
        using Played = AcousticBodies::NoteLevels::Played;
        const auto manner = plucked ? Played::plucked : touched ? Played::touched : Played::bowed;
        const float waTarget = (1.0f - between) * levels.gainFor (lower, seenAs, p.bright, manner) * meet;
        const float wbTarget = between * levels.gainFor (lower + 1, seenAs, p.bright, manner) * meet;
        if (first) { waNow = waTarget; wbNow = wbTarget; glNow = gainL; grNow = gainR; }
        const float waStep = (waTarget - waNow) / (float) n, wbStep = (wbTarget - wbNow) / (float) n;
        const float glStep = (gainL - glNow) / (float) n,    grStep = (gainR - grNow) / (float) n;
        const bool  toA = waTarget > 1.0e-4f || waNow > 1.0e-4f, toB = wbTarget > 1.0e-4f || wbNow > 1.0e-4f;
        if (toA) bus.open (lower);
        if (toB) bus.open (lower + 1);
        float* al = bus.l[lower];     float* ar = bus.r[lower];
        float* bl = bus.l[lower + 1]; float* br = bus.r[lower + 1];

        // What of the note goes round the small resonances of its box: its overtones. A note's
        // fundamental is its loudness and its place on the stage, and both would sway with every
        // wave of a vibrato if it went round too (measured on high notes: by up to 9 dB, and from
        // one side to the other). So the note passes a high-pass at twice its pitch on its way there.
        const bool overA = toA && p.wood > 0.0f && AcousticBodies::kWood[lower].level > 0.0f;
        const bool overB = toB && p.wood > 0.0f && AcousticBodies::kWood[lower + 1].level > 0.0f;
        const bool over  = overA || overB;
        if (over && (first || pitchSlow != overPitch))
        {
            overPitch = pitchSlow;
            const float g = std::tan (kPi * std::min (AcousticBodies::kOverFrom * f0, 0.4f * sr) / sr), k = 1.0f / AcousticBodies::kOverQ;
            overA1 = 1.0f / (1.0f + g * (g + k));
            overA2 = g * overA1;
            overA3 = g * overA2;
        }
        if (! over) for (auto& z : overZ) z = 0.0f;
        float* aol = bus.overL[lower];     float* aor = bus.overR[lower];
        float* bol = bus.overL[lower + 1]; float* bor = bus.overR[lower + 1];

        // (a plucked note is as bright as its finger made it; Cutoff and the FILTER envelope are heard as
        // a hand that damps the top of what rings)
        const float toneA = plucked ? 1.0f - std::exp (-kTwoPi * std::min ({ brightCap * ringDark, 14000.0f, sr * 0.45f }) / sr) : 1.0f;
        const bool  fading = fade[0] != 0.0f || fade[1] != 0.0f;

        for (int k = 0; k < n; ++k)
        {
            float left = 0.0f, right = 0.0f;
            for (int i = 0; plucked && i < run; ++i)
            {
                auto& s = players[(size_t) i];
                s.amp += ampStep[i];
                if (! s.wire.sounding) continue;
                const float v = s.wire.next() * s.amp;
                left  += v * s.panL;
                right += v * s.panR;
            }
            if (thumpLeft > 0)
            {
                --thumpLeft;
                for (auto& t : thumps)
                {
                    const float xl = t.l[0] * t.cosine - t.l[1] * t.sine, xr = t.r[0] * t.cosine - t.r[1] * t.sine;
                    t.l[1] = t.l[0] * t.sine + t.l[1] * t.cosine;  t.l[0] = xl;  left  += t.l[1];
                    t.r[1] = t.r[0] * t.sine + t.r[1] * t.cosine;  t.r[0] = xr;  right += t.r[1];
                }
            }
            for (int i = plucked ? run : 0; i < run; ++i)
            {
                auto& s = players[(size_t) i];
                const float d = inc[i];
                // The string's pull on the bridge is a sawtooth: it follows the bow, then snaps
                // back. Minus its shifted copy (see the bow's place above); both band-limited.
                float y = 2.0f * s.phase - 1.0f - polyBlep (s.phase, d);
                s.beta += betaStep[i];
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
                const float v = s.lp2 * s.amp;
                left  += v * s.panL;
                right += v * s.panR;
            }

            if (hissing)
            {
                noiseNow[0] += noiseStep[0];
                noiseNow[1] += noiseStep[1];
                const float nl = noiseBand[0].process (rng.nextBipolar());
                const float nr = noiseBand[1].process (rng.nextBipolar());
                left  += nl * noiseNow[0];
                right += nr * noiseNow[1];
            }

            if (plucked)
            {
                tone[0] += toneA * (left  - tone[0]);  tone[1] += toneA * (tone[0] - tone[1]);  left  = tone[1];
                tone[2] += toneA * (right - tone[2]);  tone[3] += toneA * (tone[2] - tone[3]);  right = tone[3];
            }

            lev += levStep;  normNow += normStep;  glNow += glStep;  grNow += grStep;  waNow += waStep;  wbNow += wbStep;
            const float g = lev * normNow;
            float outL = left * g * glNow + 1.0e-18f, outR = right * g * grNow + 1.0e-18f;
            if (fading) { fade[0] *= fadeFall; fade[1] *= fadeFall; outL += fade[0]; outR += fade[1]; }
            if (k == n - 1) { lastOut[0] = outL; lastOut[1] = outR; }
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
        if (fading) for (auto& f : fade) if (std::abs (f) < 1.0e-7f) f = 0.0f;
        for (auto& t : tone) if (std::abs (t) < 1.0e-15f) t = 0.0f;
        for (auto& z : overZ) if (std::abs (z) < 1.0e-15f) z = 0.0f;      // (a note that fades must end at nothing)
    }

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
    float fallTime() const noexcept               { return frill == (int) AcousticFrill::fall ? (0.2f + 0.2f * frillFar) * 1.25f + 0.06f : 0.0f; }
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
    struct Player
    {
        AnalogDrift drift;
        float phase = 0.0f, beta = 1.0f / 12.0f, lp1 = 0.0f, lp2 = 0.0f, a = 0.0f, amp = 0.0f, onset = 0.0f, present = 0.0f;
        float vibPhase = 0.0f, starting = 1.0f, panL = 1.0f, panR = 1.0f;
        float wanderPitch[3] = { 0.0f, 0.0f, 0.0f }, wanderLevel[3] = { 0.0f, 0.0f, 0.0f };
        float tuning = 0.0f, vibRate = 0.0f, vibDepth = 0.0f, vibDelay = 0.0f, entry = 0.0f, levelDb = 0.0f, bowOff = 0.0f, posOff = 0.0f, startCents = 0.0f;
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
        // a short stroke: how long the bow stays on the string and how long the string then takes to
        // 60 dB down (seconds), and what the stroke does to the level now (see render)
        float contact = 0.1f, rest = 0.04f, shape = 1.0f;
        // a plucked string, the seconds until it hits the fingerboard (-1: it does not), two short
        // noises: that click, and the skin of the finger, how long it rings, how late the pluck comes, and
        // the finger: its place on the string and where its flesh rounds the pluck off (Hz; see pluckAll)
        PluckedString wire;
        float snapIn = -1.0f, click = 0.0f, finger = 0.0f, ringSeconds = 1.0f, lateBy = 0.0f, place = 0.29f, flesh = 2000.0f;
        // where this player's finger is (see fingerAt), and how far off that the ornament has it now; this
        // player's own way with an ornament: how much slower than the book, how much further; a trill: where in
        // its round it is, and where the finger is on its way
        float at = 60.0f, off = 0.0f, slower = 1.0f, further = 1.0f, trillAt = 0.0f, trill = 0.0f;
        // a tremolo: this player's strokes per second, those of this stroke, where in the stroke the bow is
        // (0 and 1 are the turns), and how much of a turn there is now
        float shakeOwn = 11.0f, shakeHz = 11.0f, shakeAt = 0.0f, shakeNow = 0.0f;
    };

    /** A stroke that starts itself. contact and contactRange: how long the bow stays on the string
        (low instruments take the longer end). fade: how much of its level a stroke loses on its way.
        quick: how fast it catches, against a sustained note. force: how much harder it starts than its
        velocity says. noise and noiseSeconds: the hair at the start, against the hair of a held note.
        speed: of the bow, against a sustained one. home: where on the hair it is played. level: against
        a held note. */
    struct Gesture { float contact, contactRange, fade, quick, force, noise, noiseSeconds, speed, home, level; };
    static constexpr Gesture kSustained { 0.0f,  0.0f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f,   1.0f, 0.5f,  1.0f };
    static constexpr Gesture kStaccato  { 0.09f, 0.04f, 0.3f,  0.5f,  0.2f,  3.5f, 0.012f, 1.6f, 0.55f, 1.2f };
    static constexpr Gesture kSpiccato  { 0.05f, 0.02f, 0.1f,  0.6f,  0.05f, 2.2f, 0.006f, 1.4f, 0.38f, 1.13f };
    static constexpr Gesture kMarcato   { 0.0f,  0.0f,  0.0f,  0.45f, 0.3f,  5.0f, 0.04f,  1.2f, 0.5f,  1.0f };
    static constexpr Gesture kPlucked   { 0.0f,  0.0f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f,   1.0f, 0.5f,  1.0f };

    // The level of a pluck (its loudest 50 ms as loud as a held note), of the snap and of the finger's skin.
    static constexpr float kPluckApart = 0.018f, kStrokeApart = 0.012f;      // seconds between the first player's start and the last one's, at Human 50 %
    static constexpr float kPluckLevel = 0.54f, kSnapLevel = 5.2f, kFingerLevel = 0.04f;
    // Col legno: how far apart its players strike, how long the string then rings (seconds to 60 dB down), and its level
    // and the tick's against a pluck.
    static constexpr float kStickApart = 0.03f, kStickRing = 0.14f, kStickString = 0.55f, kStickLevel = 6.0f;
    // A tremolo's dips take 1.7 dB off a note, which it gets back; each of its strokes starts a little firmer. A harmonic's level, and the air around it.
    static constexpr float kShakeLevel = 1.22f, kShakeBite = 0.12f, kTouchedLevel = 1.08f, kTouchedAir = 2.8f;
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
        float aloneA = 1.0f, lifeA = 1.0f, lifeUnit = 1.0f;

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
        strokeLate = strokePress = 0.0f;
        strokeGain = 1.0f;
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
                s.shakeNow = 0.0f;
                s.changeDip = 1.0f - dbToGain (-7.5f);
            }

        // The same string again. A finger or another way of bowing ends what was there: it fades within
        // a thousandth of a second or two under the start of the new note. A bow on a string that was
        // bowed goes on from where that one is.
        fade[0] = fade[1] = 0.0f;
        if (isAgain && (plucked || isPlucked (before)))
        {
            fade[0] = lastOut[0]; fade[1] = lastOut[1];
            fadeFall = std::exp (-1.0f / (0.0015f * sr));
            for (auto& s : players) { s.amp = s.onset = 0.0f; s.lp1 = s.lp2 = 0.0f; }
            for (auto& t : tone) t = 0.0f;
        }
        else if (isAgain && (byItself || startsItself (before)))
            for (auto& s : players) s.onset = clampf (s.onset * s.shape * lastLevel / std::max (0.01f, level), 0.0f, 1.0f);
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            auto& s = players[(size_t) i];
            s.shape  = 1.0f; s.snapIn = -1.0f; s.click = s.finger = 0.0f;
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
        const float length  = gesture.contact + gesture.contactRange * clampf (0.15f + 0.5f * low + 0.35f * longer, 0.0f, 1.0f);
        strokeLength = length;
        const auto& t       = kTraits[(size_t) family];
        const auto& range   = AcousticStrings::kPlucking[(size_t) family];
        const float x       = clampf ((pitchSlow - range.lowest) / (range.highest - range.lowest), 0.0f, 1.0f);
        // Down and up in turn. An up-bow has less weight: 1.5 dB softer.
        if (p.bowing != nullptr)
        {
            const auto& stroke = p.bowing->begin (family, gesture.home, gesture.speed * length / t.bowSeconds);
            upBow = stroke.up;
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
        strokeGain = dbToGain ((louder - (upBow ? 1.5f : 0.0f)) * apart);
        for (auto& s : players)
        {
            s.contact = length * (1.0f + 0.08f * s.pace * apart);
            // (staccato: the bow stops the string within 40 ms. Spiccato: it rings free for 0.15 to 0.3 s,
            // the low notes of an instrument longest; what its strings are made of comes on top, see render)
            s.rest    = how == (int) AcousticArticulation::staccato ? 0.04f : 0.3f * std::exp2 (-x);
        }
    }

    /** How the waves of the players meet in a short note. On a held note they drift through each
        other and it evens out. A tenth of a second is one moment of that: by luck the players of one
        note add up to twice their level and those of the next cancel out, and a run of short notes
        came out up to 9 dB uneven. A section in a hall does not do that, as every player stands
        somewhere else and is heard by many ways. So the waves are dealt out like this: with the
        places of a perfect difference set (kDeal: every distance between two places on the circle
        comes once) every overtone of the note adds up to the same power, whichever overtone it is.
        Who gets which place, and which of the many turns of the set it is, is drawn for every note:
        no two are alike, and all are equally strong.
        A bowed player's wave can start anywhere. A plucked one starts with the pluck, so there it is
        the moments of the plucks that are dealt out: a part of one wave apart, and as many whole
        waves more as fit into the time that Human leaves them.
        Returns what the note's level has to be multiplied by, so that it comes out as loud as the
        next: before and after its middle the players still stand differently, and on high notes that
        goes fast. (It is worked out from where every player's wave will be.) */
    float deal (int count, bool plucked, float hz, float human, float wanders, float length) noexcept
    {
        const float middle = 0.01f + 0.5f * length;                                    // (length: the seconds of the note that count)
        const int   v     = count * (count - 1) + 1, *places = kDeal[count - 2];       // (v: 3, 7, 13, 21 or 31)
        const float start = rng5.nextUnipolar();
        int turn = 1 + std::min (v - 2, (int) (rng5.nextUnipolar() * (float) (v - 1)));
        if (v == 21) turn += turn % 3 == 0 ? -1 : turn % 7 == 0 ? 1 : 0;               // (it must have no factor in common with v)
        int seat[kMaxPlayers];
        for (int i = 0; i < count; ++i) seat[i] = i;
        for (int i = count - 1; i > 0; --i) std::swap (seat[i], seat[std::min (i, (int) (rng5.nextUnipolar() * (float) (i + 1)))]);

        float first = 0.0f, stands[kMaxPlayers], drifts[kMaxPlayers], starts[kMaxPlayers];
        for (int i = 0; i < count; ++i)
        {
            auto& s = players[(size_t) i];
            // They are to stand like that in the middle of the note, so what moves a player's wave until
            // then is taken off: their own tuning, and of a pluck the finger's place and its flesh.
            const float off = (s.tuning * 10.0f + s.drift.current() * 3.0f * wanders) * human * 5.7762265e-4f;      // (this player's pitch against the note's)
            float own = hz * off * middle;
            if (plucked) own -= 0.5f * (1.0f - s.place) + std::atan (hz / std::max (1.0f, s.flesh)) * (1.0f / kPi);
            stands[i] = (float) ((places[seat[i]] * turn) % v) / (float) v;
            drifts[i] = hz * off;
            starts[i] = i == 0 ? 0.0f : kStrokeApart * s.entry * human;
            const float at = stands[i] - own;
            if (! plucked) { s.phase = start + at - std::floor (start + at); continue; }
            if (i == 0) { first = at; s.lateBy = 0.0f; continue; }
            const float part  = first - at - std::floor (first - at);
            const float waves = std::floor (std::max (0.0f, scatter * human * hz - part) * rng5.nextUnipolar() + 0.5f);
            s.lateBy = starts[i] = (part + waves) / (hz * (1.0f + off));
        }

        // How loud that is: the first three overtones at a few moments of the note.
        float heard = 0.0f, whole = 0.0f;
        for (int moment = 0; moment < 5; ++moment)
        {
            const float t = 0.01f + (0.2f * (float) moment + 0.1f) * length;
            const float weighs = plucked ? 1.0f - 0.18f * (float) moment : 1.0f;
            float x[3] = {}, y[3] = {};
            for (int i = 0; i < count; ++i)
            {
                const float level = (1.0f + 0.115f * players[(size_t) i].levelDb * human) * (plucked ? (t >= starts[i] ? 1.0f : 0.0f) : clampf ((t - starts[i]) * 80.0f, 0.0f, 1.0f));
                const float phase = stands[i] + drifts[i] * (t - middle), re = std::cos (kTwoPi * phase), im = std::sin (kTwoPi * phase);
                x[0] += level * re;                                 y[0] += level * im;
                x[1] += level * (re * re - im * im);                y[1] += level * 2.0f * re * im;
                x[2] += level * re * (4.0f * re * re - 3.0f);       y[2] += level * im * (3.0f - 4.0f * im * im);
            }
            heard += weighs * (x[0] * x[0] + y[0] * y[0] + 0.25f * (x[1] * x[1] + y[1] * y[1]) + 0.111f * (x[2] * x[2] + y[2] * y[2]));
            whole += weighs * (float) (count - 1) * 1.361f;
        }
        return clampf (std::sqrt (whole / std::max (1.0e-6f, heard)), 0.6f, 1.7f);
    }
    static constexpr int kDeal[kMaxPlayers - 1][kMaxPlayers] = { { 0, 1, 0, 0, 0, 0 }, { 0, 1, 3, 0, 0, 0 }, { 0, 1, 3, 9, 0, 0 }, { 0, 1, 4, 14, 16, 0 }, { 0, 1, 3, 8, 12, 18 } };

    /** The players of a plucked note, for one control block: their pitch, their level, their finger's
        noise. Fills inc (the pitch, for the picture) and ampStep, adds to noise and crowd, and returns
        how many of them still have something to do. */
    int pluckAll (const AcousticParams& p, bool first, int run, int count, int n, float dt, float human, float apart, int lower, float between,
                  float pitchIn, float f0Now, float core, float vibHz, float vibWidth, float vibCents, float wanders, float coreTone, float velocity01, float force, float posMid,
                  float* inc, float* ampStep, float* noise, float& crowd) noexcept
    {
        const auto& pa = AcousticStrings::kPlucking[(size_t) lower];
        const auto& pb = AcousticStrings::kPlucking[(size_t) lower + 1];
        const bool  snap = how == (int) AcousticArticulation::snapPizzicato, stick = how == (int) AcousticArticulation::colLegno;
        int  stillHere = count;
        bool anyLeft = false;

        // How long the note rings: the lowest notes of an instrument longest. (On an Even set of strings
        // that is all; with a core chosen the string it lies on and what that is made of come on top.)
        const float ringBase = mix (AcousticStrings::pluckRing (lower, pitchSlow), AcousticStrings::pluckRing (lower + 1, pitchSlow), between)
                             * AcousticStrings::byCore (core, 0.6f, 1.0f, 1.8f) * (1.0f - 0.4f * clampf (p.mute, 0.0f, 1.0f)) * (snap ? 0.85f : 1.0f);
        const float longest    = stick ? kStickRing : 8.0f;            // (the wood lies on the string for a moment and stops it)
        const float topShorter = mix (pa.topShorter, pb.topShorter, between);
        const float thumpSecs  = mix (pa.thumpSeconds, pb.thumpSeconds, between);
        // (the thump is the same knock on every note. The highest notes are quiet and are brought up, and it
        // would come up with them: so over the middle of the instrument it goes down by 3 dB per octave)
        const float thump      = mix (pa.thump, pb.thump, between) * std::exp2 (-0.0415f * std::max (0.0f, pitchSlow - mix (0.5f * (pa.lowest + pa.highest), 0.5f * (pb.lowest + pb.highest), between)));
        if (first)
        {
            // THE THUMP. The box had been holding the pull of the finger and is rid of it all at once: it
            // answers with its two lowest resonances, the air in it and the wood of it, the same for every
            // note and over in a few hundredths of a second. It is most of what tells the ear "wood" in a
            // short high note.
            const float fall  = std::exp (-2.3025851f / (thumpSecs * sr));
            const float scale = std::exp2 (-clampf (p.size, -1.0f, 1.0f) * 0.263f) * kTwoPi / sr;              // (a larger box has lower resonances, see AcousticBodies)
            const float turns[2] = { mix (pa.airHz, pb.airHz, between) * scale, mix (pa.woodHz, pb.woodHz, between) * scale };
            for (int m = 0; m < 2; ++m)
                thumps[m] = { { 0.0f, 0.0f }, { 0.0f, 0.0f }, fall * std::cos (turns[m]), fall * std::sin (turns[m]) };
            thumpLeft = 0;
        }
        const float slap       = (stick ? kStickLevel * std::sqrt (mix (pa.snap, pb.snap, between)) : kSnapLevel * mix (pa.snap, pb.snap, between)) * clampf (1.25f * velocity01, 0.2f, 1.0f);
        const float fingerHz   = mix (pa.fingerHz, pb.fingerHz, between) * (snap ? 1.8f : stick ? 4.0f : 1.0f);      // (nothing on a finger is as hard as wood)
        const float hard       = clampf ((velocity01 - 0.5f) * 2.0f, 0.0f, 1.0f);
        const float clickFall  = std::exp (-dt * (1.0f / (stick ? 0.0022f : 0.0014f))), skinFall = std::exp (-dt * (1.0f / 0.004f));

        // The finger: a quarter to a third of the string from the bridge (Position moves it: the middle
        // of the string over the fingerboard, a tenth at the bridge), its flesh harder the harder it
        // pulls (and the more Bow asks for).
        if (first)
        {
            for (auto& s : players)
            {
                const float pos  = clampf (posMid + s.posOff * 0.1f * human, 0.0f, 1.0f);
                const float firm = clampf (force + strokePress + s.bowOff * 0.08f * human, 0.0f, 1.0f);
                s.place = clampf (AcousticStrings::kPluckPlace * std::exp2 (pos < 0.5f ? 0.786f * (1.0f - 2.0f * pos) : -1.536f * (2.0f * pos - 1.0f)) * (1.0f + 0.08f * s.bowOff * apart), 0.06f, 0.5f);
                s.flesh = std::min (fingerHz * std::exp2 ((firm - 0.55f) * 3.0f) * s.tone * coreTone, 0.4f * sr);
            }
            if (count > 1) strokeGain *= deal (count, true, f0Now, human, wanders, 0.08f);
        }

        for (int i = 0; i < run; ++i)
        {
            auto& s = players[(size_t) i];
            const float drift = s.drift.next();
            const bool  plays = i < count;
            if (first) s.present = plays ? 1.0f : 0.0f;
            else       s.present += ((plays ? 1.0f : 0.0f) - s.present) * rates.presentA;
            if (! plays && s.present < 1.0e-3f) s.present = 0.0f;
            if (s.present > 0.0f) stillHere = std::max (stillHere, i + 1);
            crowd += s.present;

            // Nobody plucks together: up to 18 ms apart (at Human 50 %, see deal).
            const float since  = seconds - (strokeLate + s.lateBy);
            Ornament frilled;
            if (frill != 0) frilled = ornament (s, since, dt, false, 1.0f);
            if (i == 0) led = frilled;
            s.off = frilled.semis;
            const float target = s.present * strokeGain * (count > 1 ? 1.0f + 0.115f * s.levelDb * human : 1.0f) * kPluckLevel * frilled.level;

            // Tuning, drift and vibrato as on a bowed note (the vibrato sooner: there is less time for it).
            // A string that is pulled hard is stretched: it starts sharp and settles.
            s.vibPhase += (vibHz + vibWidth * s.vibRate * human) * p.vibratoRate * (1.0f + 0.05f * drift * apart) * dt;
            if (s.vibPhase >= 1.0f) s.vibPhase -= 1.0f;
            const float shaken = clampf ((since - 0.12f) * 5.0f, 0.0f, 1.0f);
            const float cents = (count > 1 ? s.tuning * human * 10.0f : 0.0f) + drift * human * 3.0f * wanders
                              + std::sin (kTwoPi * s.vibPhase) * shaken * shaken * 0.6f * vibCents * std::max (0.0f, 1.0f + 0.4667f * s.vibDepth * human) * (1.0f - 0.6667f * s.open)
                              + (since > 0.0f ? 15.0f * hard * std::exp (-since * (1.0f / 0.02f)) : 0.0f);
            const float bent = cents * 5.7762265e-4f;
            const float hz   = fingerAt (s, i, first, pitchIn, f0Now, frilled.semis, human, dt) * (1.0f + bent + 0.5f * bent * bent);
            inc[i] = std::min (0.45f, hz / sr);

            if (since >= 0.0f && ! s.struck)
            {
                s.struck = true;
                s.ringSeconds = std::min (ringBase * s.rings * (1.0f + 0.12f * s.pace * apart), longest);
                s.wire.setRing (hz, s.ringSeconds, topShorter, sr);
                s.wire.pluck ({ sr / hz, s.place, 1.0f - std::exp (-kTwoPi * s.flesh / sr), std::max (0.0f, (dt - since) * sr) });      // (to the sample: how the players' waves add up depends on it)
                s.wire.setPeriod (sr / hz, 0);
                for (auto& t : thumps)
                {
                    t.l[0] -= (1.0f - s.place) * thump * target * s.panL;
                    t.r[0] -= (1.0f - s.place) * thump * target * s.panR;
                }
                thumpLeft = (int) (4.0f * thumpSecs * sr);                    // (80 dB down)
                s.amp    = 0.0f;
                s.finger = stick ? 0.0f : 1.0f;
                if (stick) s.click = 1.0f;                                    // (the wood ticks as it lands)
                s.snapIn = snap ? std::min (0.5f / hz, 0.009f) : -1.0f;       // half a swing later the string is back, and hits the fingerboard
            }
            else if (s.wire.sounding) s.wire.setPeriod (sr / hz, n);

            // (a slide moves the finger: the string is shorter now, and rings shorter)
            if (s.struck && ! first && std::abs (pitchSlow - ringPitch[i]) > 0.25f)
            {
                s.ringSeconds = std::min (ringBase * s.rings * (1.0f + 0.12f * s.pace * apart), longest);
                s.wire.setRing (hz, s.ringSeconds, topShorter, sr);
                ringPitch[i] = pitchSlow;
            }
            if (first) ringPitch[i] = pitchSlow;

            if (s.wire.sounding && since > 1.4f * s.ringSeconds) s.wire.sounding = false;     // (84 dB down)
            anyLeft |= ! s.struck || s.wire.sounding;

            const float strung = stick ? kStickString * target : target;       // (what of it is the string)
            if (s.struck && s.amp == 0.0f) s.amp = strung;
            ampStep[i] = (strung - s.amp) / (float) n;

            // The skin of the finger on the string, for a few thousandths of a second (as much of it as
            // Rosin says), and the snap.
            if (s.snapIn >= 0.0f && s.struck) { s.snapIn -= dt; if (s.snapIn < 0.0f) s.click = 1.0f; }
            const float hiss = target * (s.finger * kFingerLevel * 2.0f * clampf (p.rosin, 0.0f, 1.0f) + s.click * slap);
            s.finger *= skinFall; s.click *= clickFall;
            if (s.finger < 1.0e-4f) s.finger = 0.0f;
            if (s.click  < 1.0e-4f) s.click  = 0.0f;
            noise[0] += hiss * s.panL;
            noise[1] += hiss * s.panR;
        }
        if (! anyLeft) done = true;
        return stillHere;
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
                const float lasts = std::min (most, (0.06f + 0.06f * frillFar) * s.slower);
                return { (0.3f + 0.5f * frillFar) * s.further * (eased (since / lasts) - 1.0f), 1.0f };
            }
            case AcousticFrill::slideUp:
            {
                // it starts two to five semitones below and slides up the string, lightly: 150 to 300 ms
                const float lasts = std::min (most, (0.15f + 0.15f * frillFar) * s.slower);
                const float x = eased ((since / lasts - 0.15f) * (1.0f / 0.85f));
                return { std::round (2.0f + 3.0f * frillFar) * (x - 1.0f), 1.0f - 0.8f * x * (1.0f - x) };
            }
            case AcousticFrill::graceBelow:
            case AcousticFrill::graceAbove:
            {
                // a whole step under or over the note for 60 to 90 ms, then the next finger falls (or this one lifts)
                const float lasts = std::min (most, (0.06f + 0.03f * frillFar) * (0.4f + 0.6f * s.slower));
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
                    s.trillAt += (6.0f + 2.0f * frillFar) * (1.28f - 0.28f * s.slower) * (0.65f + 0.35f * eased (since * 2.0f)) * dt;
                    if (s.trillAt >= 1.0f) s.trillAt -= 1.0f;
                }
                const float to = ! released && s.trillAt >= 0.52f ? step : 0.0f, toGo = std::abs (to - s.trill);
                s.trill = toGo < 1.0e-3f ? to : s.trill + (to - s.trill) * (1.0f - std::exp (-dt / 0.0025f));
                return { s.trill, 1.0f - 0.2f * toGo / step };                 // (each time the string is caught anew: 2 dB for some milliseconds)
            }
            case AcousticFrill::fall:
            {
                // the key is up: two to seven semitones down in 0.2 to 0.4 s, slowly at first, fading on the way
                if (sinceUp < 0.0f) return {};
                const float lasts = (0.2f + 0.2f * frillFar) * s.slower, x = std::min (1.0f, sinceUp / lasts), gone = x * std::sqrt (x);
                return { -(2.0f + 5.0f * frillFar) * s.further * gone, (1.0f - 0.9f * gone) * (x < 1.0f ? 1.0f : std::exp ((lasts - sinceUp) * (1.0f / 0.008f))) };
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
        const float lasts = 0.8f + 2.2f * frillFar, under = drops ? 6.0f + 8.0f * frillFar : 18.0f;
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
    float   strokeLate = 0.0f, strokeGain = 1.0f, strokePress = 0.0f, strokeLength = 0.1f;
    float   scatter = kPluckApart;     // seconds between the first and the last pluck (or tick) of the players
    // the ornament: which, how far it goes, how far a note that grows is under its full level (dB), the seconds
    // since the key of a note that falls was let go (-1: it is down) and the level it had, and what the first player does
    int      frill = 0;
    float    frillFar = 0.5f, grown = 0.0f, sinceUp = -1.0f, fallsFrom = 0.0f;
    Ornament led;
    float   tone[4] = { 0.0f, 0.0f, 0.0f, 0.0f }, ringPitch[kMaxPlayers] = {};
    float   lastOut[2] = { 0.0f, 0.0f }, fade[2] = { 0.0f, 0.0f }, fadeFall = 0.98f;       // what was heard last, and what is left of it when the string is played again
    std::vector<float> lines;          // the memory of the plucked strings
    // the thump of the box under a pluck: two points that turn and fall in, left and right; their height is what is heard
    struct Thump { float l[2] = { 0.0f, 0.0f }, r[2] = { 0.0f, 0.0f }, cosine = 0.0f, sine = 0.0f; };
    Thump thumps[2];
    int   thumpLeft = 0;               // samples until it is over
    // rng2: everything the travelling bows draw; rng3: the grain of noise and tone; rng4: a soloist's habits;
    // rng5: what differs from stroke to stroke; rng6: tremolo and ornaments
    Random rng, rng2, rng3, rng4, rng5, rng6;
    Rates rates;
    std::array<Player, kMaxPlayers> players;
    SvfBandpass noiseBand[2];
    float noiseNow[2] = { 0.0f, 0.0f };
};

} // namespace jousimies::dsp
