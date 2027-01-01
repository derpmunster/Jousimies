/*
  ==============================================================================
    Jousimies - JousimiesEngine.h

    Top-level, host-independent synth engine.

      16 x PerNoteVoice (Engine A)
         |-- string body bus --> BBD Ensemble (Engine B) --+--> Layer A: strings
         |                                                 +--> Layer B: granular pad send
         |                                                       (-12 st, 4 kHz LP, 0-40 %)
         '-- bright choir bus --> BBD Ensemble (Engine B) --> Formant filter
                                     (Engine C)            --> + "air" grains --> Layer C: choir
      The Acoustic engine (Acoustic.h), when a preset chooses it for the strings: every note's
      players --> the instruments' bodies --> the stage --> into Layer A after the ensemble
      (the string machine then plays under them only as far as the Machine knob says).
      Layers A + B + C --> Trance gate --> FX suite (7 effects, user order)
                       --> Tape saturation --> Output --> Soft limiter (-0.1 dBFS)

    Bowshots (optional) sits in front of the voices: held keys drive a phrase
    player that generates the notes (see Bowshots.h).

    XY pad: X = Ensemble <-> Granular, Y = Strings <-> Choir (when Choir is on).

    Voice allocation
      - 16 voices, newest note always gets a voice (last-note priority).
      - Stealing order: the quietest releasing voice first, otherwise the oldest
        held voice. Stolen voices fade out in ~3 ms before the new note starts.

    Threading: call everything from the audio thread. No allocation after prepare().
  ==============================================================================
*/
#pragma once

#include "Bowshots.h"
#include "ChantDirections.h"
#include "Ensemble.h"
#include "Formant.h"
#include "FxSuite.h"
#include "FxExtras.h"
#include "Granular.h"
#include "Hits.h"
#include "MasterBus.h"
#include "PerNoteVoice.h"
#include "StringBody.h"
#include "TranceGate.h"
#include <array>
#include <atomic>
#include <cmath>
#include <limits>

namespace jousimies::dsp
{

struct LayerParams
{
    // Granular pad send
    float granularMix      = 0.15f;   // 0 .. 0.4 send level
    float grainSeconds     = 0.35f;   // 0.2 .. 0.5
    float granularPitch    = -12.0f;  // semitones
    float granularDensity  = 6.0f;    // overlap 2 .. 8
    float granularSpread   = 0.6f;    // position range in seconds

    // Formant choir
    bool  choirOn          = false;
    Vowel vowelA           = Vowel::A;
    Vowel vowelB           = Vowel::O;
    float vowelMorph       = 0.5f;    // 0..1 between vowel A and vowel B
    float vowelLfoRateHz   = 0.1f;    // 0.05 .. 0.2
    float vowelLfoDepth    = 0.5f;    // 0..1
    float choirAir         = 0.35f;   // 0..1 air-grain amount
    float choirToneHz      = 6000.0f; // lowpass on the choir layer
    // An envelope opens the vowel (towards vowel B, or back with a negative amount). The choir's
    // filter is one for all notes, as in a string machine, so it follows the envelope of the
    // notes that sound: the highest one at any moment.
    int   vowelEnvSource   = 0;       // 0 off, 1 filter envelope, 2 volume envelope, 3 mod envelope
    float vowelEnvAmount   = 0.5f;    // -1..1

    // The Voices engine (Voices.h): takes the classic choir's place when it is chosen
    int   choirEngine      = 0;       // 0 classic (saws through one vowel filter), 1 voices (singers per note)
    int   voiceSingers     = 4;       // 1..6 per note
    float voiceBreath      = 0.3f;    // 0..1
    float voiceHuman       = 0.5f;    // 0..1
    float voiceSize        = 0.0f;    // -1..1
    float voiceEffort      = 0.5f;    // 0..1
    int   voiceConsonant   = 0;       // see Consonant in Voices.h
    float voiceConsonantStrength = 0.7f;
    int   voiceGender      = 0;       // see VoiceGender in Voices.h
    float voiceMouth       = 0.5f;    // 0 closed .. 1 wide open
    float voiceVibVariation = 0.5f;   // 0 one vibrato for all .. 1 every singer very much their own
    int   voiceQuality     = 1;       // 0 eco, 1 normal, 2 high: how many singers a note may have, and the air grains
    int   voiceSection     = 0;       // 0..16: how many more singers stand behind those of a note (VoicesChoir.h)
    float voiceStage       = 0.0f;    // 0 the singers are close .. 1 they are heard from their places on the stage
    float voiceNose        = 0.0f;    // 0..1: how much of the voice goes through the nose
    int   voiceModel       = 0;       // 0 the singers of Voices.h unless one of these three asks for the choir, 1 the choir
    int   voiceChant       = 0;       // 0 none, or which short chant a note sings (kChants in Chants.h, from 1): the first of the verse
    int   voiceVerse[ChantVerse::kMost - 1] = {};      // the chants in the places after it (0: nothing stands there)
    int   voiceWordsBy     = 0;       // which of them a key sings, see WordsBy: the next one, the one its colour says, or the one a low key has called for
    int   voiceChantPace   = 0;       // when the second syllable comes, see kChantPaceNames
    float voiceChantLength = 0.75f;   // 0..1: how long a syllable lasts. At the top the last one lasts as long as the key, with several words from 0.6 up
    int   voiceChantKeys   = 0;       // 0 every key sings the whole chant, 1 the next syllable
    bool  voiceRobot       = false;   // the chants are spoken by a machine (ChantRobot.h)
    int   voiceType        = 0;       // who sings the chants: 0 by note, or one of kChantVoices (ChantSingers.h) ..
    int   voiceRegister    = 0;       // .. and in which ChantRegister
    float voiceVibSpeed    = 1.0f;    // the vibrato of the singers: times as quick as it usually is
    float voiceVibBuild    = 0.0f;    // and the seconds until it is all there (0: as they do it by themselves)
    float voiceDetail      = 0.0f;    // 0..1, with Alive: how plainly somebody who sings alone says a word (ChantCall::diction), and how much every band of a choir's voices moves by itself (ChantShades)
    float voiceAlive       = 0.0f;    // 0..1: how much every note of somebody who sings alone is one of its own (ChantLife.h)
    bool  chants() const noexcept       { return choirEngine == 1 && voiceChant > 0 && voiceCry == 0; }
    // People who belt, scream, growl, shriek or gasp (Cries.h), in place of whoever sings
    int   voiceCry         = 0;       // CryKind
    int   voiceCrySays     = 0;       // CrySays
    int   voiceCryPeople   = 1;       // 1..24
    int   voiceCrySinger   = 1;       // which people they are
    float voiceCryWomen = 0.0f, voiceCryGrit = 0.0f, voiceCryScoop = 0.15f, voiceCryFall = 0.15f, voiceCryFierce = 0.0f, voiceCrySteady = 0.0f, voiceCryDiction = 0.0f;      // 0..1 each
    bool  cries() const noexcept        { return choirEngine == 1 && voiceCry > 0; }
    ChantVerse verse() const noexcept
    {
        ChantVerse v;
        v.add (voiceChant, 0);
        for (int i = 0; i + 1 < ChantVerse::kMost; ++i) v.add (voiceVerse[i], i + 1);
        return v;
    }
    bool  singsAsChoir() const noexcept { return voiceModel == 1 || voiceCry > 0 || voiceSection > 0 || voiceStage > 0.0f || voiceNose > 0.0f || voiceChant > 0; }

    // The Acoustic engine (Acoustic.h): takes the string machine's place when it is chosen
    int   stringEngine     = 0;       // 0 classic (the string machine), 1 acoustic (players on wooden instruments)
    int   acPlayers        = 4;       // 1..6 per note
    float acBow            = 0.55f;   // 0 airy .. 1 hard
    float acPosition       = 0.5f;    // 0 over the fingerboard .. 0.5 natural .. 1 at the bridge
    float acVibrato        = 0.5f;    // 0 none .. 0.5 as a section plays .. 1 wide
    float acHuman          = 0.5f;    // 0 all as one .. 1 a loose section
    float acSize           = 0.0f;    // -1 smaller instruments .. +1 larger
    float acMute           = 0.0f;    // 0..1: the mute on the bridge
    float acRosin          = 0.5f;    // 0..1: the bow's noise
    float acMachine        = 0.0f;    // 0..1: how much of the string machine plays under the players
    int   acArticulation   = 0;       // see AcousticArticulation in Acoustic.h
    int   acFrill          = 0;       // see AcousticFrill in Acoustic.h
    float acFrillAmount    = 0.5f;    // 0..1: how far the frill goes
    int   acInstrument     = 0;       // see AcousticInstrument in Acoustic.h
    int   acQuality        = 1;       // 0 eco, 1 normal, 2 high: how many players a note may have
    float acMovement       = 0.5f;    // 0..1: how much of the bow's travel is heard (0.5 as players bow)
    float acTexture        = 0.5f;    // 0..1: what the bow's noise is made of (0 a steady hiss, 0.5 the grain of hair and rosin)
    int   acStrings        = 0;       // see AcousticStringSet in Acoustic.h: 0 even, then gut, synthetic, steel
    int   acViolin         = 0;       // see AcousticViolin in Acoustic.h: 0 full, 1 smooth, 2 bright
    int   acLowStrings     = 0;       // see AcousticLowStrings in Acoustic.h: the boxes of violas, cellos and basses, 0 smooth, 1 full
    float acSolo           = 0.0f;    // 0..1: the habits of one player alone
    bool  acLegato         = false;   // held notes that follow one another are joined under one bow, however many play (see noteBefore)
    /** One to three players with the habits of a soloist: they join their notes by themselves, the first one's bow for all. */
    bool  soloists() const noexcept { return acSolo > 0.0f && acPlayers <= 3; }
    /** A desk that plays legato leans into every note under the same bow, the more the more of the bow's travel is heard
        (Movement): the level a joined note sets out from, 3/4 as players bow. Below nothing where no desk plays legato. */
    float deskLeans() const noexcept { return acLegato && ! soloists() ? 1.0f - 0.5f * std::clamp (acMovement, 0.0f, 1.0f) : -1.0f; }
    float acSoftStarts     = 0.0f;    // 0..1: how much of a quiet note's slow start a soft key has (see acousticSwellsIn in Acoustic.h)
    float acLength         = 0.5f;    // 0..1: how long a short stroke sounds (0.5 as players play it)
    float acKnock          = 0.5f;    // 0..1: how much of the wooden box is heard in it (0.5 as measured)
    int   acSection        = 0;       // 0..16: how many more players sit behind those of a held note (AcousticSection.h)
    float acStage          = 0.0f;    // 0 the players are close .. 1 they are heard from their desks on the stage
    // Intelligent strings (AcousticReading.h): every note is read, and played as its colour, its length, its velocity
    // and the notes around it say. Off, nothing of it is heard.
    bool  acIntelligent    = false;
    int   acLanes[ReadingParams::kColours] = { kLaneOfColour[0],  kLaneOfColour[1],  kLaneOfColour[2],  kLaneOfColour[3],      // StrokeLane of every note colour
                                               kLaneOfColour[4],  kLaneOfColour[5],  kLaneOfColour[6],  kLaneOfColour[7],
                                               kLaneOfColour[8],  kLaneOfColour[9],  kLaneOfColour[10], kLaneOfColour[11],
                                               kLaneOfColour[12], kLaneOfColour[13], kLaneOfColour[14], kLaneOfColour[15] };
    float acStrokeSense    = 0.5f;    // 0..1: the velocity under which a very short note is plucked and over which the bow is bounced (0.5: velocity 64)
    float acGlide          = 0.5f;    // 0..1: how long the finger takes from note to note under a slur (0 it falls, 0.5: 40 to 180 ms, 1 twice that)
    float acVibratoDelay   = 0.4f;    // seconds before the vibrato of a held note begins at mp (0.15 to 0.6)
    float acIntonation     = 0.5f;    // 0 as the keyboard is tuned .. 0.5 as players tune .. 1 expressive
    int   acAutoShort      = 0;       // ShortPlays: what Auto plays for a very short note
    float acAutoLengths    = 0.5f;    // 0..1: the limits between very short, short and long notes (0 half, 0.5 as written, 1 three times)
    bool  acAutoTremolo    = true;    // Auto turns one pitch more than six times a second into a tremolo
    float acPlainAt        = ReadingParams::kPlainKey;   // the velocity (of 1) that is played plainly
    float acBody           = 0.0f;    // 0..1: how much more of the wooden box is heard (AcousticBodies::kBody); at nothing the boxes are as they were
    float acAlive          = 0.0f;    // 0..1: how much every overtone of a held note moves by itself
    float acFrillSpeed     = 0.5f;    // 0..1: how fast a frill goes, half as fast .. as players do it .. twice as fast
    float acFallAfter      = 0.0f;    // seconds a note that falls stays on its pitch after its key is let go (0 to 0.8)
    float acTremoloDepth   = 0.5f;    // 0..1: how hard a tremolo shakes, 0 a shimmer .. 0.5 as built .. 1 every stroke apart
    int   acParts          = AcousticPart::all;   // for the test bench only: which parts of the bow run
    float acRinging        = 1.0f;    // for the test bench only: the open strings that ring along (1 as built, 0 none)
    float acStringColours  = 1.0f;    // for the test bench only: how far the four strings differ in colour (1 as built)

    // XY pad
    float xyX = 0.5f;   // 0 = ensemble, 1 = granular
    float xyY = 0.5f;   // 0 = strings,  1 = choir
};

/** Whose turn it is. Every key sings the next word of the verse, or the next syllable of it; the keys of a chord sing the same
    one. After a rest the verse begins again. And when a choir can breathe: whoever has heard a rhythm once knows when the next
    key is due.
    Or whoever writes the notes says which word they sing. By colour: every colour of note is a part of its own, with its own
    word, and where a key sings one syllable, with its own place in it; four colours in a chord sing four words at once. By low
    keys: a key below all voices calls for a word, and whatever is played after it sings that one. */
class ChantTurns
{
public:
    static constexpr int   kColours = ChantVerse::kMost;            // 0..15, as in FL Studio, or as there are MIDI channels
    static constexpr float kChord = 0.05f, kChordMost = 0.15f;      // keys that follow each other as quickly as this are one chord, a strummed one too, up to so long after its first
    static constexpr float kRest = 1.0f, kVerseRest = 4.0f;         // after so long a rest nobody goes on in the middle of a word; after so long a one the verse begins again
    static constexpr float kVerseBeats = 9.0f;                      // (in a song that runs a rest of two bars does not end it, however slow that is)
    static constexpr float kNobodyKnows = 6.0f;                     // two chords so far apart say nothing about the next one
    static constexpr float kRuns = 0.48f;                           // joined notes shorter than this run on one vowel
    static constexpr float kRunsSpelled = 0.19f;                    // the same where every key is to sing its syllable: recorded singers still sing one in a fifth of a second
    static constexpr int   kFirstHeld = 97;                         // the first of the five held vowels in the list of chants: A, E, I, O, U
    static constexpr float kWordTakes = 0.62f;                      // a word needs so many seconds to be sung
    static constexpr float kNoGap = 0.03f;                          // a key that goes down no later than this after the last one went up belongs to the same line
    static constexpr float kBreathLasts = 7.0f, kBreathes = 0.45f;  // so many seconds can be sung on one breath, and so long a silence is enough for the next

    /** The next key sings the first word, or the first syllable of its own: a song starts, or another sound has been chosen. */
    void beginVerse() noexcept
    {
        word = -1;
        for (auto& p : parts) { p.chord = -1; p.lasted = p.before = 0.0f; }
    }

    /** A low key has called for the word in that place. Whatever is played from now on sings it, from its first syllable; and so does the
        chord that has begun in the same moment (hasBegun), whichever of them came first. */
    void callFor (int place, const ChantVerse& verse, bool hasBegun) noexcept
    {
        called = std::clamp (place, 0, ChantVerse::kMost - 1);
        syllable = hasBegun ? 0 : -1;
        if (! hasBegun) return;
        word = verse.in (called);
        how = director.next (verse.word[word], {}, false);
    }

    /** Time goes on. held: the colours of the keys that are down, a bit for each. sings: somebody sings a word. */
    void advance (float dt, uint32_t held, bool sings) noexcept
    {
        sinceKey += dt;
        sinceChord += dt;
        for (int c = 0; c < kColours; ++c)
        {
            auto& p = parts[c];
            if (((held >> c) & 1u) != 0) { p.rest = 0.0f; p.down += dt; }
            else { p.keyUp(); p.rest += dt; }
        }
        rest = held != 0 ? 0.0f : rest + dt;
        silence = sings ? 0.0f : silence + dt;
        if (sings) used = std::min (1.0f, used + dt * (1.0f / kBreathLasts));
        else if (silence > kBreathes) used = 0.0f;
    }

    /** A key goes down: the first one of a chord has the next turn. True if it is that one. oneSyllable: a key sings no more than
        that. beat: seconds, or 0 where no song runs. isCalled: a low key says which word it is (see callFor). */
    bool keyDown (const ChantVerse& verse, bool oneSyllable, float beat, bool isCalled = false) noexcept
    {
        const bool begins = sinceKey > kChord || sinceChord > kChordMost, standsAlone = rest > kRest;
        if (begins && runVowel > 0)
        {
            ++chord;                                                                                // (the word stays where it was)
            inLine = true;
            apart = rest;
            learn (sinceChord);
            sinceChord = 0.0f;
        }
        else if (begins)
        {
            ++chord;
            inLine = rest <= kNoGap;
            apart = rest;
            if (standsAlone) sung = 0;
            if (isCalled)
            {
                word = verse.in (called);
                if (! oneSyllable || rest > kRest || ++syllable >= verse.syllables (word)) syllable = 0;
            }
            else if (word < 0 || rest > std::max (kVerseRest, kVerseBeats * beat)) word = syllable = 0;
            else
            {
                word %= std::max (1, verse.count);                                                  // (it may be shorter now)
                if (! oneSyllable || ++syllable >= verse.syllables (word)) { word = (word + 1) % std::max (1, verse.count); syllable = 0; }
                else if (rest > kRest) syllable = 0;
            }
            if (! oneSyllable || syllable == 0 || sung == 0) ++sung;
            learn (sinceChord);
            sinceChord = 0.0f;
            if (syllable == 0 || ! oneSyllable || standsAlone)
            {
                // (whoever sings a word after a rest may be about to sing no other)
                const int  many = isCalled ? 1 : std::max (1, verse.count);
                const auto p = inPhrase (isCalled ? 0 : word, many);
                int words[kPhrase] = {};
                for (int i = 0; i < p.words; ++i) words[i] = verse.word[isCalled ? word : (((word - p.which + i) % many) + many) % many];
                auto stands = standsAlone && many < 2 ? ChantPlace {} : ChantDirector::placeOf (words, p.which, p.words);
                if (standsAlone) stands.level *= 0.5f;
                how = director.next (verse.word[std::min (word, std::max (1, verse.count) - 1)], stands, ! isCalled && verse.count > 1 && word == verse.count - 1);
            }
        }
        place = begins ? 0 : place + 1;
        sinceKey = rest = 0.0f;
        return begins;
    }

    /** Told before keyDown (and before sharesWord): does the next note go on with the vowel that is being sung, because it is one of a quick run
        of joined notes? The held vowel it sings (a number in the list of chants), or 0. */
    int runsOn (const ChantVerse& verse, bool oneSyllable, float lasts) noexcept
    {
        if (sinceKey <= kChord && sinceChord <= kChordMost) return runVowel;                      // (a chord says what its first key does)
        runVowel = 0;
        const float held = lasts > 0.0f ? lasts : std::min (due > 0.0f ? due - apart : 1.0f, chord > 0 ? sinceChord : 1.0f);      // (played live: one quick key is followed by another)
        if (word < 0 || rest > kNoGap || held >= (oneSyllable ? kRunsSpelled : kRuns)) return 0;
        const auto& w   = kChantWords[(size_t) verse.word[word % std::max (1, verse.count)] - 1];
        const int   s   = oneSyllable || halfWord ? std::clamp (syllable, 0, w.syllables - 1) : w.syllables - 1, to = w.begins[s + 1];
        const Sound end = w.sound[to - 1];                                                        // (behind an N or an X nobody goes on with a vowel; and there are five that can be held)
        if (end <= Sound::U) runVowel = kFirstHeld + (int) end;
        return runVowel;
    }

    /** Told before keyDown: is the next note to sing one syllable, because it is too short for a word, or because the one before had only the
        beginning of one? lasts: how long it will be held (seconds, 0: nobody knows, and it goes by the last ones). */
    bool sharesWord (const ChantVerse& verse, float lasts) noexcept
    {
        if (sinceKey <= kChord && sinceChord <= kChordMost) return shared;                       // (a chord says what its first key does)
        const bool begun = halfWord && word >= 0 && rest <= kRest, known = lasts > 0.0f || due > 0.0f;
        const int  many  = std::max (1, verse.count);
        shared = begun || (known && (lasts > 0.0f ? lasts : due - apart) < kWordTakes);
        if (begun) halfWord = syllable + 2 < verse.syllables (word % many);
        else
        {
            if (word >= 0) syllable = verse.syllables (word % many) - 1;                          // (the word before was all sung)
            halfWord = shared && verse.syllables (word < 0 ? 0 : (word + 1) % many) > 1;
        }
        return shared;
    }

    /** The same where the colour of a note says what it sings. The parts of a chord swell and ease together, but where the phrases of
        an arrangement begin and end nobody can know: they do so by half of what a verse does. */
    bool colourDown (const ChantVerse& verse, bool oneSyllable, int colour) noexcept
    {
        const bool begins = sinceKey > kChord || sinceChord > kChordMost;
        if (begins)
        {
            ++chord;
            inLine = rest <= kNoGap;
            apart = rest;
            sung = rest > kRest ? 1 : sung + 1;
            learn (sinceChord);
            sinceChord = 0.0f;
        }
        auto& p = parts[colour];
        if (p.chord != chord)
        {
            const int  w = verse.in (colour);
            p.syllable = ! oneSyllable || p.chord < 0 || p.rest > kRest || p.syllable + 1 >= verse.syllables (w) ? 0 : p.syllable + 1;
            p.keys = 0;
            p.keyUp();
            if (p.syllable == 0)
            {
                const auto in = inPhrase (0, 1);
                int words[kPhrase] = {};
                std::fill (words, words + kPhrase, verse.word[w]);
                auto stands = sung == 1 ? ChantPlace {} : ChantDirector::placeOf (words, in.which, in.words);
                stands.level *= 0.5f;
                p.how = director.next (verse.word[w], stands, false);
            }
            p.chord = chord;
        }
        else ++p.keys;
        sinceKey = rest = p.rest = 0.0f;
        return begins;
    }

    /** What a note of that colour is to sing. */
    ChantCall callOf (const ChantVerse& verse, bool oneSyllable, int colour) const noexcept
    {
        const int   w = verse.in (colour);
        const auto& p = parts[colour];
        ChantCall c;
        c.chant = verse.word[w];
        c.turn = verse.turn[w];
        c.colour = colour;
        c.syllable = oneSyllable ? p.syllable : -1;
        c.inVerse = c.free = true;
        c.chord = chord;
        c.sung = sung;
        c.phraseEnds = used > kBreathesIn;
        c.likely = std::min (p.lasted, p.before);
        c.how = p.how;
        c.ahead = sinceChord;
        c.spent = used;
        c.place = colour + kColours * p.keys;      // (every colour has people of its own: see settleParts)
        return c;
    }

    /** The place of the word that a low key has called for. */
    int getCalled() const noexcept { return called; }

    /** One word by itself, whatever the verse and the colours are about to sing: they go on where they were. */
    ChantCall alone (const ChantVerse& verse, int at) noexcept
    {
        const int w = verse.in (at);
        ChantCall c;
        c.chant = verse.word[w];
        c.turn = verse.turn[w];
        c.colour = kColours;                        // (that of nobody else)
        c.inVerse = c.free = true;
        c.chord = ++chord;
        c.how = director.next (verse.word[w], {}, false);
        return c;
    }

    /** What a note of this chord is to sing. */
    ChantCall call (const ChantVerse& verse, bool oneSyllable, bool isCalled = false) const noexcept
    {
        const int w = std::clamp (word, 0, std::max (0, verse.count - 1));
        ChantCall c;
        c.chant = verse.word[w];
        c.turn = verse.turn[w];
        c.syllable = oneSyllable ? syllable : -1;
        c.inVerse = verse.count > 1;
        c.closes = verse.count > 1 && ! isCalled && w == verse.count - 1 && (! oneSyllable || syllable + 1 >= verse.syllables (w));
        c.chord = chord;
        c.sung = sung;
        const auto p = inPhrase (isCalled ? 0 : w, isCalled ? 1 : verse.count);
        c.phraseEnds = p.which + 1 == p.words && (! oneSyllable || syllable + 1 >= verse.syllables (w));
        c.how = how;
        c.goesOn = inLine && due > 0.0f;
        c.ahead = sinceChord;
        c.next = due;
        c.likely = std::max (0.0f, due - apart);
        c.spent = used;
        c.place = place;
        return c;
    }

private:
    int  runVowel = 0;                                              // see runsOn
    bool halfWord = false, shared = false;                          // a word has begun that the next note goes on with; the last chord sang one syllable (see sharesWord)
    static constexpr int   kKnown = 16, kLongest = 8, kPhrase = 4;
    static constexpr float kBreathesIn = 0.5f;                      // parts with words of their own: once so much of the breath is used, they breathe in the next rest

    /** Two to four words make a phrase. A verse falls into such parts, the longer ones first; one word or two that are sung again and
        again do so by fours and threes. */
    struct Place { int which, words; };                             // which word it is, of how many
    Place inPhrase (int which, int words) const noexcept
    {
        if (words < 3) { const int k = (sung + 6) % 7; return k < 4 ? Place { k, 4 } : Place { k - 4, 3 }; }
        const int phrases = (words + kPhrase - 1) / kPhrase, more = words % phrases;
        for (int i = 0; i + 1 < phrases; ++i)
        {
            const int here = words / phrases + (i < more ? 1 : 0);
            if (which < here) return { which, here };
            which -= here;
        }
        return { which, words / phrases };
    }

    /** What one colour sings: which syllable of its word, in which chord it did so last (-1: not yet), how many more keys of that chord have
        its colour; how long none has been down, how long one has, and how long the last two were (seconds, 0: there was none). */
    struct Part
    {
        int   syllable = 0, chord = -1, keys = 0;
        float rest = 1.0e6f, down = 0.0f, lasted = 0.0f, before = 0.0f;
        ChantGesture how;
        void keyUp() noexcept { if (down > 0.0f) { before = lasted; lasted = down; down = 0.0f; } }
    };

    /** Another chord has come, so long after the last one. The next is due after as long as the last time through, if this is a rhythm
        that has been heard before (of up to eight notes); otherwise nobody knows. */
    void learn (float gap) noexcept
    {
        due = 0.0f;
        if (gap > kNobodyKnows) { known = 0; return; }
        for (int i = kKnown - 1; i > 0; --i) gaps[i] = gaps[i - 1];
        gaps[0] = gap;
        known = std::min (known + 1, kKnown);
        if (known == 1) { due = gap; return; }                      // (nothing speaks against it yet)
        for (int after = 1; after <= kLongest && due <= 0.0f; ++after)
        {
            const int like = std::max (after == 1 ? 1 : 2, after - 1);
            if (known < after + like) break;
            bool same = true;
            for (int i = 0; i < like; ++i) same = same && std::abs (gaps[i] - gaps[i + after]) < 0.02f + 0.08f * gaps[i + after];
            if (same) due = gaps[after - 1];
        }
    }

    int   word = -1, syllable = 0, place = 0, sung = 0, known = 0, chord = 0, called = 0;      // chord: how many there have been; called: the word a low key has called for
    Part  parts[kColours];
    float gaps[kKnown] = {}, due = 0.0f;                            // the last times from chord to chord, the newest first; and when the next one may be expected (0: nobody knows)
    float sinceKey = 1.0e6f, sinceChord = 1.0e6f, rest = 1.0e6f, silence = 1.0e6f, used = 0.0f;
    float apart = 0.0f;                                             // how long no key was down before this chord
    bool  inLine = false;                                           // this chord came without a gap
    ChantDirector director;
    ChantGesture  how;                                              // the hand of the director, for this chord
};

/** Singers without an instrument do not keep to the keys of a piano: a third that is a little lower, or a sixth that is a little
    higher, rings where the overtones of its two notes meet. Every note of a chord goes some of the way to where all its
    intervals are as pure as they can be together, and the chord as a whole stays where it was. */
class ChantChord
{
public:
    static constexpr int   kMost = 32;
    static constexpr float kGoes = 0.5f;       // so much of the way: recorded choirs do not go all of it either

    /** note: the keys that sound, many of them. cents: how far each of them goes. */
    static void tune (const int* note, int many, float* cents) noexcept
    {
        // How far a pure interval is from that of the keys (cents), and how much it matters to the ear.
        constexpr float pure[12] = { 0.0f, 11.7f, 3.9f, 15.6f, -13.7f, -2.0f, 0.0f, 2.0f, 13.7f, -15.6f, -3.9f, -11.7f };
        constexpr float pull[12] = { 1.0f, 0.05f, 0.15f, 0.8f, 0.8f, 1.0f, 0.0f, 1.0f, 0.6f, 0.6f, 0.15f, 0.05f };
        for (int i = 0; i < many; ++i) cents[i] = 0.0f;
        for (int round = 0; round < 12; ++round)
        {
            float mean = 0.0f;
            for (int i = 0; i < many; ++i)
            {
                float wants = 0.0f, all = 0.02f;
                for (int j = 0; j < many; ++j)
                {
                    if (j == i) continue;
                    const int   up = note[i] - note[j], step = (up % 12 + 12) % 12;
                    const float w  = pull[step];
                    wants += w * (cents[j] + pure[step]);
                    all   += w;
                }
                cents[i] = wants / all;
                mean += cents[i];
            }
            mean /= (float) std::max (1, many);
            for (int i = 0; i < many; ++i) cents[i] -= mean;
        }
        for (int i = 0; i < many; ++i) cents[i] *= kGoes;
    }
};

/** Raw (unsmoothed) parameter targets, written by the host wrapper once per block. */
struct EngineParameters
{
    EngineAParams    engineA;
    ExpressionParams expression;
    ModulationParams modulation;
    std::array<LfoParams, 2> lfo;
    EnsembleParams   ensemble;
    StringBodyParams strings;
    LayerParams      layers;
    TranceGateParams gate;
    BowSettings      bowshots;
    fx::FxParameters fx;
    MasterParams     master;
    HitParams        hits;
};

/** One envelope of the newest note, for the playhead in the window (written by the audio thread). */
struct EnvelopeView
{
    std::atomic<int>   stage { 0 };            // AdsrEnvelope::Stage as an int
    std::atomic<float> level { 0.0f }, releaseStart { 0.0f };
};

/** The players of the newest note of the Acoustic engine, for the picture in the window (written by the audio thread). */
struct PlayersView
{
    std::atomic<int>   players { 0 };         // how many play it (0: no such note sounds)
    std::atomic<float> instrument { 3.0f };   // which instrument they play: 0 basses .. 3 violins
    std::array<std::atomic<float>, (size_t) AcousticNote::kMaxPlayers> bow {};   // where each bow stands: 0 at the frog .. 1 at the tip
};

/** What modulation adds to the knobs at this moment, for the arcs in the window (written by the audio thread). */
struct ModView
{
    /** One for every ModDest, in the units of modDestScale: those of a note are the newest note's. For the cutoff it
        is the whole way from the knob, with the filter envelope, key follow, velocity, pressure and slide. */
    std::array<std::atomic<float>, (size_t) kNumModDests> added {};
    std::atomic<float> limiter { 1.0f };      // how far the limiter holds the output back: 1 is not at all
};

/** How often any engine in this process had to start itself clean (see JousimiesEngine::recover).
    0 in a healthy run: the tests read it after long runs. */
inline std::atomic<int>& engineRecoveryTotal() noexcept { static std::atomic<int> total { 0 }; return total; }

class JousimiesEngine
{
public:
    static constexpr int kNumVoices = 32;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const float controlRate = sr / (float) kControlBlock;

        for (int i = 0; i < kNumVoices; ++i)
            voices[(size_t) i].prepare (sr, i);

        ensemble.prepare (sr);
        choirEnsemble.prepare (sr);
        granular.prepare (sr, 0x6A0001u);
        airGrains.prepare (sr, 0x6A0002u);
        formant.prepare (sr);
        voicesRoom.prepare (sr);
        choirStage.prepare (sr);
        acousticBodies.prepare (sr);
        acousticStage.prepare (sr);
        strokeBodies.prepare (sr);
        strokeStage.prepare (sr);
        sectionStage.prepare (sr);
        sectionChairs.reset();
        strokeTail = 0;
        strokeTailBlocks = (int) (1.2f * controlRate);     // (their boxes and their stage are silent long before that)
        acousticTail = 0;
        acousticTailBlocks = (int) (4.5f * controlRate);   // bodies and stage are run on after the last player, for as long as an open string may ring
        stringBody.prepare (sr);
        saturation.prepare (sr);
        limiter.prepare (sr);
        effects.prepare (sr);
        fxExtras.prepare (sr);
        effects.hooks = &fxExtras;
        gate.prepare (sr);
        hall.prepare (sr);
        sTail.prepare (controlRate, 0.05f);
        sTail.reset (targets.hits.tail);
        bowshots.reset();
        bowMoveOfAll = {};
        bowMoves = false;
        lfos[0].prepare (0x1F01u);
        lfos[1].prepare (0x1F02u);

        for (auto* s : { &sCutoff, &sHome, &sRes, &sSaw, &sSub, &sDetune, &sDrift, &sFenv, &sOutGain,
                         &sStrings, &sChoir, &sGranSend, &sAir, &sMorph, &sChoirTone,
                         &sSection, &sBow, &sBody, &sSize, &sBright, &sStringVib,
                         &sVoiceBreath, &sVoiceSize, &sVoiceEffort, &sVoiceMouth, &sVoiceStage, &sVoiceNose,
                         &sAcBow, &sAcPosition, &sAcVibrato, &sAcHuman, &sAcSize, &sAcMute, &sAcRosin, &sAcMachine,
                         &sAcMovement, &sAcTexture, &sAcSolo, &sAcBright, &sAcWood, &sAcLow, &sAcBody, &sAcLength, &sAcKnock, &sAcStage })
            s->prepare (controlRate, 0.03f);
        for (auto* s : { &sAcoustic, &sAcStrung, &sAcCore }) s->prepare (controlRate, 0.02f);   // one string engine hands over to the other in 20 ms, and so does one set of strings to the next

        choirTone[0] = choirTone[1] = 0.0f;
        newestVoice = nullptr;
        applyTargets (true);
    }

    void reset()
    {
        for (auto& v : voices) v.hardReset();
        chantTurns = {};
        ensemble.reset();
        choirEnsemble.reset();
        granular.reset();
        airGrains.reset();
        formant.reset();
        acousticBodies.reset();
        acousticStage.reset();
        acousticBowing.reset();
        reader.reset();
        for (auto& b : partBowing) b.reset();
        strokeBodies.reset();
        strokeStage.reset();
        sectionStage.reset();
        sectionChairs.reset();
        choirStage.reset();
        for (auto& side : lastChoir) std::fill (side, side + kControlBlock, 0.0f);
        saturation.reset();
        limiter.reset();
        fxExtras.reset();
        effects.flush();
        hall.reset();
        choirTone[0] = choirTone[1] = 0.0f;
    }

    int getLatencySamples() const noexcept { return limiter.getLatencySamples(); }

    /** Sets new parameter targets; continuous values are smoothed internally.
        snap = true jumps straight to the new values (after prepare / while silent). */
    void setParameters (const EngineParameters& p, bool snap = false) noexcept
    {
        targets = p;
        applyTargets (snap);
    }

    /** Host tempo / position, once per host block, before render(). */
    void setTransport (double bpmIn, double ppqAtBlockStart, bool isPlaying) noexcept
    {
        bpm = (float) std::min (999.0, std::max (20.0, bpmIn));          // (a tempo that is no number is 20 here)
        ppq = std::isfinite (ppqAtBlockStart) ? ppqAtBlockStart : 0.0;   // (and a place in the song that is none is its beginning)
        if (isPlaying && ! playing) chantTurns.beginVerse();
        if (playing && ! isPlaying) songStopped();
        if (isPlaying) stopTrying();
        playing = isPlaying;
    }
    /** The song has stopped, and so does the player of Bowshots, whatever plays it: Play, a chord kept by Hold, or a key that is
        still down (its release may come after this). It does not start again by itself, only with a key or with Play. A host that
        says so itself calls this at once; setTransport notices it too. */
    void songStopped() noexcept
    {
        playing = false;
        stopTrying();
        stopPhrase();
    }
    /** Holds up to four keys for a while, for whoever looks through presets in the window. They are the engine's own: a
        host neither sees nor records them. They end by themselves, on Stop and on Panic, and as soon as a song plays. */
    void tryKeys (const int* notes, int count, float seconds) noexcept
    {
        stopTrying();
        if (playing || count <= 0 || ! (seconds > 0.0f)) return;
        if (getNumActiveVoices() == 0) freeBeats = 0.0;
        tried = std::min (seconds, 60.0f);
        triedCount = std::min (count, kMostTried);
        for (int i = 0; i < triedCount; ++i)
        {
            if (targets.bowshots.on) bowshots.keyDown (kTryKey - i, notes[i], 0.8f, false);
            else                     strikeKey (kTryKey - i, notes[i], 0.8f, {});
        }
    }
    void stopTrying() noexcept
    {
        for (int i = 0; i < triedCount; ++i)                                    // (the phrase may have been switched on or off meanwhile)
            if (! bowshots.keyUp (kTryKey - i, false)) releaseVoice (kTryKey - i, 0.5f);
        triedCount = 0;
        tried = 0.0f;
    }
    bool isTrying() const noexcept { return triedCount > 0; }

    void stopPhrase() noexcept
    {
        int count = 0;
        bowshots.stopAll (bowEvents, count);
        performBowEvents (count);
    }
    /** Another sound has been chosen: its verse begins with the first word. */
    void beginVerse() noexcept { chantTurns.beginVerse(); }

    void setModWheel (float value01) noexcept { modWheel = clampf (value01, 0.0f, 1.0f); }
    /** Intelligent strings: the mod wheel and the expression of one colour of notes, 0..15; below nothing: of them all,
        and of the notes without a colour. A note that is read hears those of its colour; every other note hears
        setModWheel alone, and no expression. (Expression as a controller sends it, 0..1: the level follows its square,
        so half way is 12 dB under all of it. A value that is no number changes nothing.) */
    void setPartWheel (int colour, float value01) noexcept
    {
        if (std::isfinite (value01)) forPart (colour, [this, v = clampf (value01, 0.0f, 1.0f)] (int part) { partWheelTo[part] = v; });
    }
    void setPartExpression (int colour, float value01) noexcept
    {
        if (std::isfinite (value01)) forPart (colour, [this, v = clampf (value01, 0.0f, 1.0f)] (int part) { partLevelTo[part] = v * v; });
    }

    //==============================================================================
    // Note & per-note expression API. NoteKey is host-defined (see PerNoteVoice.h).

    void noteOn (NoteKey key, int midiNote, float velocity01, const NoteExpression& expr = {}) noexcept
    {
        if (! playing && getNumActiveVoices() == 0)
            freeBeats = 0.0;   // gate starts from step 1 when playing into silence

        if (callsForWord (midiNote)) return;
        lastNote = midiNote;
        if (targets.bowshots.on)
        {
            if (expr.colour >= 0) phraseColour = expr.colour;       // (a phrase sings the word of the key that was played last)
            bowshots.keyDown (key, midiNote, velocity01, targets.bowshots.hold != 0);
            return;
        }
        bowshots.hintKey (midiNote);

        strikeKey (key, midiNote, velocity01, expr);
    }

    void noteOff (NoteKey key, float releaseVelocity01 = 0.5f) noexcept
    {
        if (bowshots.keyUp (key, targets.bowshots.hold != 0))
            return;
        releaseVoice (key, releaseVelocity01);
    }

    /** Lets the word in one of the sixteen places be heard, as if a key was held for a moment: for whoever chooses it in the window. It is
        sung on the note that was played last. */
    void hearWord (int place) noexcept
    {
        const auto& L = targets.layers;
        if (! L.chants()) return;
        if (! playing && getNumActiveVoices() == 0) freeBeats = 0.0;
        releaseVoice (kHearKey, 0.5f);                                          // (the word before may go over into this one)
        const auto call = chantTurns.alone (L.verse(), place);
        // Nobody has played yet: a note in the middle of the voice that has been asked for
        const auto* voice = L.voiceType > 0 ? &kChantVoices[L.voiceType - 1] : nullptr;
        const int note = lastNote > 0 ? lastNote : voice != nullptr ? (int) (0.55f * voice->from + 0.45f * voice->to) : 62;
        NoteExpression e;
        e.lasts = heard = kHears;
        startVoice (kHearKey, note, 0.8f, e, &call);
    }

    // Per-note expression. The key that leads Bowshots (the lowest held key)
    // passes its expression on to every note the phrase is currently playing.
    void setNotePitchBend (NoteKey key, float semitones) noexcept { forKey (key, [=] (PerNoteVoice& v) { v.setPitchBend (semitones); }); }
    void setNotePressure  (NoteKey key, float value01) noexcept   { forKey (key, [=] (PerNoteVoice& v) { v.setPressure (value01); }); }
    void setNoteTimbre    (NoteKey key, float value01) noexcept   { forKey (key, [=] (PerNoteVoice& v) { v.setTimbre (value01); }); }
    void setNotePan       (NoteKey key, float panBipolar) noexcept { forKey (key, [=] (PerNoteVoice& v) { v.setPan (panBipolar); }); }
    void setNoteVolume    (NoteKey key, float gain) noexcept      { forKey (key, [=] (PerNoteVoice& v) { v.setVolume (gain); }); }
    /** How a held note is bowed at this moment, as in a phrase in parts (moveBowNotes): dB under its level, and how much of the vibrato it has. */
    void setNoteBowed     (NoteKey key, float dB, float vibrato) noexcept
    {
        PerNoteVoice::Moves to; to.levelDb = dB; to.vibrato = vibrato; to.mod[(size_t) ModDest::cutoff] = 0.04f * dB;
        to.mod[(size_t) ModDest::bowPressure] = to.mod[(size_t) ModDest::bowPosition] = 0.012f * dB;
        forKey (key, [&] (PerNoteVoice& v) { v.setMoves (to); });
    }

private:
    template <typename Fn> void forKey (NoteKey key, Fn&& fn) noexcept
    {
        if (bowshots.isHeldKey (key))
        {
            if (bowshots.isLeaderKey (key))
                bowshots.forEachSoundingKey ([&] (int32_t k) { forStruck (k, fn); });
            return;
        }
        forStruck (key, fn);
    }
    /** The note of a key, and with it whatever else that key has struck. */
    template <typename Fn> void forStruck (NoteKey key, Fn&& fn) noexcept
    {
        if (auto* v = findVoice (key)) fn (*v);
        if (struckKeys > 0) if (auto* s = struckBy (key)) for (int i = 0; i < s->many; ++i) if (auto* v = findVoice (s->first - i)) fn (*v);
    }

    /** The other notes of a chord that one key plays (Hits.h). They have keys of their own that no host knows. */
    struct Struck { NoteKey key = kInvalidNoteKey, first = 0; int many = 0; };
    static constexpr int     kStruckMost = 48;
    static constexpr NoteKey kStruckKeys = -1000;
    std::array<Struck, (size_t) kStruckMost> struck {};
    int struckKeys = 0, struckNext = 0;
    static constexpr float kBlow = 0.06f; float blowAge = 1.0e9f;      // seconds since the first key of a blow (strikeKey)
    Struck* struckBy (NoteKey key) noexcept { for (auto& s : struck) if (s.many > 0 && s.key == key) return &s; return nullptr; }

    /** A key goes down: one note, or the chord it is asked for; and where a key only strikes, each of them plays to its end by itself. */
    void strikeKey (NoteKey key, int midiNote, float velocity01, const NoteExpression& expr) noexcept
    {
        const auto& H = targets.hits;
        if (H.chord == 0 && ! H.oneShot && struckKeys == 0) { startVoice (key, midiNote, velocity01, expr); return; }
        // Keys struck together are one blow of one orchestra: the first has all of its players, the others share the rest of them.
        const auto& L = targets.layers;
        const bool shares = H.chord != 0 && blowAge < kBlow && (L.stringEngine == 1 || L.cries());
        if (! shares) blowAge = 0.0f;
        // (what the same key struck before goes on to its end beside this)
        forStruck (key, [] (PerNoteVoice& v) { if (v.playsByItself()) v.loseKey(); });
        if (auto* s = struckBy (key)) letChordGo (*s, 0.5f);
        const auto  chord = HitVoicing::of (H.chord);
        const auto& a = targets.engineA;
        const float lasts = H.oneShot ? std::max (0.05f, a.ampAttack + a.ampDecay) : -1.0f;
        // (Up to four people, the takes of one voice, cry out on the note of the key alone where strings are there to play its chord under them.)
        const bool solo = chord.many > 1 && L.cries() && L.voiceCryPeople <= CryNote::kTakes && L.stringEngine == 1 && L.xyY < 1.0f;
        startVoice (key, midiNote, velocity01, expr);
        const float level = shares ? 1.135f * chord.level() : chord.level();              // (many bows that strike as one are a little louder than their number)
        if (auto* v = findVoice (key)) { v->strike (lasts, level); if (shares) v->shareChairs(); if (solo) v->leadChord(); }
        if (chord.many <= 1) return;
        auto& s = struck[(size_t) struckNext];
        if (s.many > 0) letChordGo (s, 0.5f);
        s = { key, kStruckKeys - struckNext * HitVoicing::kMost, chord.many - 1 };
        struckNext = (struckNext + 1) % kStruckMost;
        ++struckKeys;
        for (int i = 1; i < chord.many; ++i)
        {
            const NoteKey own = s.first - (i - 1);
            if (auto* v = findVoice (own)) v->loseKey();
            startVoice (own, std::clamp (midiNote + chord.semis[i], 0, 127), velocity01, expr);
            if (auto* v = findVoice (own)) { v->strike (lasts, level); if (shares) v->shareChairs(); if (solo) v->onlyPlay(); }
        }
    }
    void letChordGo (Struck& s, float releaseVelocity01) noexcept
    {
        for (int i = 0; i < s.many; ++i) letVoiceGo (s.first - i, releaseVelocity01);
        s.many = 0;
        --struckKeys;
    }

    /** Is it one of the low keys that call for a word? It sounds nothing itself. */
    bool callsForWord (int midiNote) noexcept
    {
        const int place = midiNote - ChantVerse::kLowKeys;
        const auto& L = targets.layers;
        if (! L.chants() || L.voiceWordsBy != (int) WordsBy::lowKeys || place < 0 || place >= ChantVerse::kMost) return false;
        const auto verse = L.verse();
        bool begins = false;
        for (const auto& v : voices) begins = begins || v.waitsForSingers();
        chantTurns.callFor (place, verse, begins);
        for (auto& v : voices)
        {
            if (! v.waitsForSingers()) continue;
            auto call = chantTurns.call (verse, L.voiceChantKeys == 1 || phraseSplitsWords(), true);
            call.place = v.getPlace();
            call.lasts = v.getChantCall().lasts;
            v.callChant (call);
        }
        return true;
    }

    static constexpr NoteKey kHearKey = -2;             // (the key of a word that is only to be heard: no host has such a one)
    static constexpr int     kMostTried = 4;
    static constexpr NoteKey kTryKey  = -3;             // (and those of tryKeys, downwards from here)
    static constexpr float   kHears   = 1.2f;           // and how long it is held

    /** own: what it sings, where that is settled already. */
    void startVoice (NoteKey key, int midiNote, float velocity01, const NoteExpression& expr, const ChantCall* own = nullptr) noexcept
    {
        ++ageCounter;

        // Intelligent strings: the note is read first (AcousticReading.h), and then the notes of its colour that
        // sound are looked at (joinLine). Otherwise:
        // A plucked string, or one that is struck with a short bow, does not ring on from before when
        // the same note is played again.
        NoteReading rd;
        Joins line;
        if (targets.layers.stringEngine == 1 && targets.layers.acIntelligent && own == nullptr)
        {
            const ReadingParams rp = readingParams();
            const float struck = clampf (velocity01, 0.0f, 1.0f);
            velocity01 = ReadingParams::readAs (velocity01, rp.plain);      // (from here on the key is as hard as it is read)
            rd   = reader.down (rp, midiNote, velocity01, expr.colour, expr.lasts, isSlurredTo (midiNote, expr.colour));
            if (expr.straight) rd.slideFor = rd.fallFor = 0.0f;
            rd.louder = struck - velocity01;                                // (but as loud as it was struck)
            line = joinLine (midiNote, expr, rd);
            partStroke[(size_t) std::clamp (rd.part, 0, StringReader::kParts - 1)].store ((uint8_t) rd.stroke, std::memory_order_relaxed);
        }
        else
        {
            if (targets.layers.stringEngine == 1 && (isPlucked (targets.layers.acArticulation) || isShortStroke (targets.layers.acArticulation)))
                for (auto& v : voices) v.playedAgain (midiNote);
            line.before = noteBefore (midiNote, expr.colour);
        }
        PerNoteVoice* const before = line.before;

        // A chant: the keys of a chord speak together, and one after the other they sing the words of the verse, or its syllables.
        // (The notes of a Bowshots phrase sing one syllable each, whatever Each key says: a phrase is quicker than a word.
        // One that is written in parts leaves its notes the time.)
        ChantCall call;
        if (targets.layers.chants())
        {
            const auto verse = targets.layers.verse();
            const auto by = (WordsBy) targets.layers.voiceWordsBy;
            bool one = targets.layers.voiceChantKeys == 1 || phraseSplitsWords();
            // (Somebody who sings alone has one mouth: a note too short for a word has a syllable of it, and the next note goes on from there.)
            const auto& L = targets.layers;
            const bool oneMouth = L.voiceAlive > 0.0f && L.voiceSingers <= 1 && L.voiceSection <= 0;
            // (And notes that are quicker still run on its vowel, as singers do: nobody says a consonant on every note of a run.)
            const int runs = oneMouth && own == nullptr && by == WordsBy::turn ? chantTurns.runsOn (verse, one, expr.lasts) : 0;
            if (runs == 0 && oneMouth && ! one && own == nullptr && by == WordsBy::turn) one = chantTurns.sharesWord (verse, expr.lasts);
            if (own != nullptr) call = *own;
            else if (by == WordsBy::colour)
            {
                const int colour = std::clamp (expr.colour, 0, ChantTurns::kColours - 1);
                chantTurns.colourDown (verse, one, colour);
                call = chantTurns.callOf (verse, one, colour);                                           // (what that means for whoever sings already: see settleParts)
            }
            else
            {
                const bool isCalled = by == WordsBy::lowKeys;
                const bool begins = chantTurns.keyDown (verse, one, playing ? 60.0f / bpm : 0.0f, isCalled);
                call = chantTurns.call (verse, one, isCalled);
                if (begins) for (auto& v : voices) v.nextWordComes (call);
            }
            if (runs > 0) { call.chant = runs; call.syllable = -1; call.runs = true; call.closes = false; }
            if (oneMouth) { call.firm = L.voiceAlive; call.diction = L.voiceDetail; }
            call.lasts = expr.lasts;
            linesOpen = true;                                                                           // (who goes on to it is settled when the whole chord is there)
            if (auto* v = findVoice (key); v != nullptr && (v->isInAWord() || v->isBefore (call))) v->leaveKey();      // (it sings its word to the end; the key has another voice now)
        }

        if (auto* v = findVoice (key))   // same key re-used: retrigger in place
        {
            // (A note that is read is played where its line is. The voice its key had may be neither the string that
            // rings nor the note it goes on from: then that one rings out by itself, and has no key any more.)
            const bool elsewhere = rd.reads && (line.again != nullptr ? v != line.again : rd.again || (before != nullptr && v != before));
            if (! elsewhere)
            {
                v->start (key, midiNote, velocity01, expr, ageCounter);
                v->callChant (call);
                v->read (rd);
                newestVoice = v;
                return;
            }
            v->leaveKey();
        }
        if (line.again != nullptr)       // the string that still rings is played on: its voice has this key now
        {
            line.again->start (key, midiNote, velocity01, expr, ageCounter);
            line.again->callChant (call);
            line.again->read (rd);
            newestVoice = line.again;
            return;
        }

        for (auto& v : voices)
        {
            if (! v.isActive())
            {
                v.start (key, midiNote, velocity01, expr, ageCounter);
                v.callChant (call);
                v.read (rd);
                if (before == nullptr) {}
                else if (rd.reads)
                {
                    const auto& L = targets.layers;
                    v.goOnFrom (*before, true, L.soloists() ? -1.0f : 1.0f - 0.5f * std::clamp (L.acMovement, 0.0f, 1.0f), line.turns);
                    if (line.ends && before->isHeld()) before->release();      // (its players have gone: it is over, though its key is down for a moment yet)
                }
                else if (targets.layers.choirEngine == 1) v.singOnFrom (*before);
                else v.goOnFrom (*before, targets.layers.acLegato, targets.layers.deskLeans());
                newestVoice = &v;
                return;
            }
        }

        // All voices busy: steal (last-note priority - the new note always wins).
        PerNoteVoice* victim = nullptr;

        for (auto& v : voices)   // 1) quietest releasing voice
            if (v.isReleasing() && (victim == nullptr || v.getLevel() < victim->getLevel()))
                victim = &v;

        if (victim == nullptr)   // 2) oldest held voice
            for (auto& v : voices)
                if (victim == nullptr || v.getAge() < victim->getAge())
                    victim = &v;

        victim->steal (key, midiNote, velocity01, expr, ageCounter);
        victim->callChant (call);
        victim->read (rd);
        newestVoice = victim;
    }

    //==============================================================================
    // Intelligent strings (AcousticReading.h)

    /** What the controls say to the reader. */
    ReadingParams readingParams() const noexcept
    {
        const auto& L = targets.layers;
        ReadingParams rp;
        for (int i = 0; i < ReadingParams::kColours; ++i) rp.lanes[i] = L.acLanes[i];
        rp.sense  = L.acStrokeSense;     rp.glide      = L.acGlide;         rp.vibrato = L.acVibrato;     rp.vibDelay = L.acVibratoDelay;
        rp.frills = L.acFrillAmount;     rp.intonation = L.acIntonation;    rp.frill   = L.acFrill;       rp.length   = L.acLength;
        rp.alone  = L.acPlayers <= 1 && L.acSection <= 0;
        rp.human  = L.acHuman;           rp.players    = L.acPlayers + std::max (0, L.acSection);
        rp.shortPlays = L.acAutoShort;   rp.lengths    = L.acAutoLengths;   rp.tremolo = L.acAutoTremolo; rp.plain    = L.acPlainAt;
        rp.shakes = 2.0f * L.acTremoloDepth;
        rp.sixteenth = playing ? 15.0f / bpm : 0.0f;
        return rp;
    }

    /** What the notes of its colour that still sound mean to a note that has just been read. */
    struct Joins
    {
        PerNoteVoice* before = nullptr;     // the note it goes on from: the same players play it
        PerNoteVoice* again  = nullptr;     // the voice whose string still rings, and is played on
        bool turns = false;                 // the bow turns with the note (detache); otherwise the note is slurred
        bool ends  = false;                 // the note before is over at once, though its key may be down for a moment yet
    };

    static constexpr float kOwnNote    = 0.3f;      // a note that is known to stay this long beside the next one is somebody else's
    static constexpr float kTouches    = 0.02f;     // two notes that share less than this do not overlap: they touch
    static constexpr float kBowMakesWay = 0.09f;    // a bowed note under which its own pitch is shaken or plucked lets the bow leave the string over this long
    static constexpr float kBowTakesUp = 0.03f;     // a slur from a short stroke: the bow has the next note within this
    static constexpr float kMakesWay   = 0.03f;     // a string that another note wants is silent within this
    static constexpr int   kLineReach  = 19;        // semitones: a line does not leap further than a twelfth

    /** A note begins while another one of its colour, within a line's reach, is known to stay for a moment yet and
        no longer, and has been held for longer than that already: that is how a slur is drawn. (The notes of a chord
        begin together, and a played key tells nothing of the kind.) */
    bool isSlurredTo (int midiNote, int colour) const noexcept
    {
        const int part = colour < 0 ? 0 : 1 + std::min (colour, StringReader::kColours - 1);
        for (const auto& v : voices)
        {
            if (! v.isRead() || ! v.isHeld() || v.getPart() != part || v.getNote() == midiNote) continue;
            const float stays = v.staysFor();
            if (stays > kTouches && stays <= kOwnNote && stays < v.heldFor() && std::abs (v.getNote() - midiNote) <= kLineReach) return true;
        }
        return false;
    }

    /** Every colour of notes is a line of its own, played by the same hands (and another colour is somebody else:
        nothing here looks across colours).
        - The same pitch again, plucked or with a short bow: the string does not ring on from before, as ever. In a
          tremolo that is played note by note, the string that still rings is played on (again); a bowed note that
          rings out there makes way within 30 ms, and the tremolo begins beside it.
        - A held note that begins while another one is still held goes on under its bow, and the finger slides
          there: a slur. One that begins as the other one ends, or up to 60 ms after it, has the same players and a
          turned bow: detache. Where it is known that the other one stays for more than 0.3 s yet, that is another
          player's note: a chord, or a held note under a tune. And where nobody knows, a note that is held on beside
          the next one is not cut off: it ends when its key goes up.
        - A grace note before it is taken up: its string is stopped, and the finger falls from it onto the note.
        A choir that sings along starts every note anew, and so do the players then. */
    Joins joinLine (int midiNote, const NoteExpression& expr, NoteReading& rd) noexcept
    {
        const auto& L = targets.layers;
        Joins line;
        if (hasItsString (rd.stroke))
        {
            if (! rd.again) { for (auto& v : voices) v.playedAgain (midiNote, rd.part); return line; }
            for (auto& v : voices)
                if (v.canBeBowedOn (midiNote, rd.part) && (line.again == nullptr || v.getAge() > line.again->getAge())) line.again = &v;
            for (auto& v : voices)
                if (v.canBeBowedOn (midiNote, rd.part) && (&v != line.again || ! v.ringsOnItsString())) v.makeWay (v.ringsOnItsString() ? kMakesWay : kBowMakesWay);
            if (line.again != nullptr && ! line.again->ringsOnItsString()) line.again = nullptr;
            return line;
        }
        if (rd.stroke != (int) AcousticArticulation::sustain || rd.frill != (int) AcousticFrill::none || L.choirOn || L.choirEngine == 1) return line;

        const float to = (float) midiNote + expr.pitchBendSemis;      // where the note's own finger is put
        if (rd.graceOf >= 0)
        {
            PerNoteVoice* grace = nullptr;
            for (auto& v : voices)
                if (v.canBeBowedOn (rd.graceOf, rd.part) && (grace == nullptr || v.getAge() > grace->getAge())) grace = &v;
            if (grace != nullptr)
            {
                rd.glideFrom    = grace->soundsAt() - to;
                rd.glideSeconds = std::isfinite (rd.glideFrom) ? StringReader::kGraceFalls : 0.0f;
                if (! std::isfinite (rd.glideFrom)) rd.glideFrom = 0.0f;
                if (grace->canLeadOn (true))
                {
                    // (a bowed one: the same bow goes on into the note)
                    reader.slurs (rd, grace->getReading().level);
                    line.before = grace;
                    line.ends   = true;
                    return line;
                }
                grace->makeWay (kMakesWay);
            }
        }

        for (auto& v : voices)
        {
            const int away = std::abs (v.getNote() - midiNote);
            if (! v.canLeadOn() || v.getPart() != rd.part || away > kLineReach) continue;
            if (v.isHeld() && v.staysFor() > kOwnNote) continue;                        // (somebody else's note)
            const int least = line.before != nullptr ? std::abs (line.before->getNote() - midiNote) : 100;
            if (away < least || (away == least && v.getAge() > line.before->getAge())) line.before = &v;
        }
        if (line.before == nullptr)
        {
            // A slur that begins on a short stroke: that one cannot be bowed on, so the bow takes the note up
            // where the stroke was, without a start of its own, and the stroke is over.
            PerNoteVoice* stroke = nullptr;
            for (auto& v : voices)
            {
                if (! v.isRead() || ! v.isHeld() || v.getPart() != rd.part || v.getNote() == midiNote || ! hasItsString (v.getReading().stroke)) continue;
                const float stays = v.staysFor();
                if (stays > kTouches && stays <= kOwnNote && stays < v.heldFor() && std::abs (v.getNote() - midiNote) <= kLineReach
                    && (stroke == nullptr || v.getAge() > stroke->getAge())) stroke = &v;
            }
            if (stroke != nullptr)
            {
                reader.slurs (rd, 1.0f);
                rd.attack = std::min (rd.attack, kBowTakesUp);
                rd.bite   = 0.0f;
                stroke->makeWay (kBowTakesUp);
            }
            return line;
        }

        const float stays = line.before->staysFor();
        if (line.before->isHeld() && (stays < 0.0f || stays > kTouches))
        {
            // A slur: no new bow, and the finger slides from where that note's finger is now.
            float from = line.before->soundsAt() - to;
            if (! std::isfinite (from)) from = 0.0f;                                     // (a bend that is no number is no slide)
            reader.slurs (rd, line.before->getReading().level);
            reader.glides (rd, from, readingParams());
            line.ends       = stays > 0.0f;
        }
        else line.turns = true;
        return line;
    }

    /** A key of a note that is read has gone up. A bowed note that was let go at once, while the next note of its
        colour, a step away, is already held: that was a grace note. It does not ring on under the note it led to. */
    void graceLetGo (PerNoteVoice& v) noexcept
    {
        const auto& r = v.getReading();
        if (! r.watched || r.stroke != (int) AcousticArticulation::sustain || v.heldFor() >= r.veryShort) return;
        for (const auto& o : voices)
        {
            const int away = std::abs (o.getNote() - v.getNote());
            if (&o != &v && o.isHeld() && o.isRead() && o.getPart() == r.part && o.getAge() > v.getAge() && (away == 1 || away == 2))
            {
                v.makeWay (2.0f * kMakesWay);
                return;
            }
        }
    }

    /** The notes of colour 0..15 (below nothing: all of them, and the notes without a colour). */
    template <typename Fn> void forPart (int colour, Fn&& fn) noexcept
    {
        if (colour < 0) { for (int i = 0; i < StringReader::kParts; ++i) fn (i); return; }
        fn (1 + std::min (colour, ReadingParams::kColours - 1));
    }

    /** A soloist (Solo) has one bow: a note that follows another one, or overlaps with it, is the next note of the
        same line, not a second player's. Which note it goes on from: the nearest in pitch, up to an octave away.
        A desk does the same when it plays legato (Legato), however many sit at it, and so do the players behind.
        There every colour of note is a part of its own, as where the words of a chant go by colour: a tune keeps
        to itself over the chords of another colour.
        (Notes that begin together are a chord, see PerNoteVoice::canHandOn. A choir that sings along starts
        every note anew, and so do they all.) */
    PerNoteVoice* noteBefore (int midiNote, int colour) noexcept
    {
        const auto& L = targets.layers;
        // One or two singers of the choir breathe like one: so do theirs, unless they speak a consonant or a chant.
        const bool singers = L.choirEngine == 1 && L.singsAsChoir() && L.voiceSingers <= 2 && L.voiceSection <= 0 && L.voiceConsonant == 0 && L.voiceChant == 0 && (L.stringEngine != 1 || L.xyY >= 0.999f);
        const bool oneBow  = L.acLegato || L.soloists();
        const bool players = L.stringEngine == 1 && oneBow && L.acFrill == 0 && L.acArticulation == (int) AcousticArticulation::sustain && ! L.choirOn && L.choirEngine != 1;
        if (! singers && ! players) return nullptr;
        const bool parts = players && L.acLegato && ! L.soloists() && colour >= 0;
        PerNoteVoice* found = nullptr;
        for (auto& v : voices)
        {
            const int away = std::abs (v.getNote() - midiNote);
            if (! (singers ? v.canSingOn() : v.canHandOn()) || away > 12) continue;
            if (parts && v.getColour() >= 0 && v.getColour() != colour) continue;
            const int least = found != nullptr ? std::abs (found->getNote() - midiNote) : 100;
            if (away < least || (away == least && v.getAge() > found->getAge())) found = &v;
        }
        return found;
    }

    /** From chord to chord every part goes on from its own last note: the lowest to the lowest, the highest to the highest, and nobody crosses
        over. The people of a note that is on its last vowel sing the next one with the same breath and the same mouths. Where the next chord
        has more notes than there are parts, others come in beside them; where it has fewer, somebody has sung their last. */
    void settleLines() noexcept
    {
        if (! linesOpen) return;
        linesOpen = false;
        PerNoteVoice *to[kNumVoices], *from[kNumVoices];
        int many = 0, had = 0;
        const ChantCall* call = nullptr;
        for (auto& v : voices) if (v.waitsForSingers()) { to[many++] = &v; call = &v.getChantCall(); }
        if (many == 0) return;
        for (auto& v : voices) if (v.canHandOver (*call)) from[had++] = &v;
        const auto lower = [] (const PerNoteVoice* a, const PerNoteVoice* b) { return a->getNote() < b->getNote(); };
        std::sort (to, to + many, lower);
        std::sort (from, from + had, lower);

        // The way they all have to go, as short as it can be: cost[i][j] for the first i notes and the first j parts.
        bool used[kNumVoices] = {}, settled[kNumVoices] = {};
        PerNoteVoice* const* parts = from;
        const bool free = call->free;
        const auto sameColour = [] (const PerNoteVoice& a, const PerNoteVoice& b) { return a.getChantCall().colour == b.getChantCall().colour; };
        if (had > 0)
        {
            constexpr float kNever = 1.0e9f, kAlone = 24.0f;                 // (nobody goes on to it: worse than any step, but better than a leap that no line has)
            auto& cost = lineCost;
            const auto step = [&] (int i, int j)
            {
                const int  away  = std::abs (to[i]->getNote() - from[j]->getNote());
                const bool other = free && ! sameColour (*to[i], *from[j]);              // (another word may be the next one of this line, or another part)
                return away <= (other ? kFarthestOther : kFarthest) && from[j]->reaches (to[i]->getNote()) ? (float) away + (other ? kOther : 0.0f) : kNever;
            };
            for (int i = 0; i <= many; ++i)
                for (int j = 0; j <= had; ++j)
                    cost[i][j] = i == 0 ? 0.0f : j == 0 ? kAlone * (float) i : std::min ({ cost[i][j - 1], cost[i - 1][j] + kAlone, cost[i - 1][j - 1] + step (i - 1, j - 1) });
            for (int i = many, j = had; i > 0 && j > 0;)
            {
                if (cost[i][j] == cost[i][j - 1]) { --j; continue; }
                if (cost[i][j] != cost[i - 1][j] + kAlone) { to[i - 1]->takeOver (*from[j - 1]); settled[i - 1] = used[to[i - 1]->getPlace() % kNumVoices] = true; --j; }
                --i;
            }
        }
        // Where every colour is a part of its own, the others sing on, whatever comes. Only the next note of its own colour tells one of them that its
        // next word is there. (And it keeps its people for itself.)
        if (free)
            for (auto& v : voices)
            {
                if (! v.isChanting() || v.waitsForSingers()) continue;
                used[v.getPlace() % kNumVoices] = true;
                if (v.getChantCall().chord == call->chord || v.holdsOn()) continue;
                const PerNoteVoice* next = nullptr;
                for (int i = 0; i < many; ++i)
                    if (sameColour (*to[i], v) && (next == nullptr || std::abs (to[i]->getNote() - v.getNote()) < std::abs (next->getNote() - v.getNote()))) next = to[i];
                if (next != nullptr) v.nextWordComes (next->getChantCall());
            }
        // The others: next to somebody who goes on they come in without a new start
        for (int i = 0; i < many; ++i)
        {
            if (settled[i]) continue;
            PerNoteVoice* near = nullptr;
            const auto nearer = [&] (const PerNoteVoice& v) { return (! free || sameColour (v, *to[i])) && (near == nullptr || std::abs (v.getNote() - to[i]->getNote()) < std::abs (near->getNote() - to[i]->getNote())); };
            for (int j = 0; j < had; ++j) if (nearer (*parts[j])) near = parts[j];
            if (near == nullptr)
                for (auto& v : voices)                                       // (a line that is played on a keyboard: the key before is still down for a moment)
                    if (v.isBefore (*call) && nearer (v)) near = &v;
            int place = to[i]->getPlace();
            for (int p = 0; used[place % kNumVoices] && p < kNumVoices; ++p) place = p;
            used[place % kNumVoices] = true;
            if (free) to[i]->takePlace (place);
            if (near != nullptr) to[i]->joinIn (*near, place);
        }
    }
    static constexpr int   kFarthest = 12, kFarthestOther = 7;      // no line leaps further than an octave, and further than a fifth it is more likely another part that comes in with another word
    static constexpr float kOther = 2.0f;                           // so many semitones nearer a note of the same colour seems

    /** The notes that chant now listen to each other (see ChantChord). Only when another one has come or gone is there anything to do. */
    void tuneChord() noexcept
    {
        int      note[kNumVoices] = {}, many = 0;
        uint64_t these = 1469598103934665603ull;
        for (auto& v : voices)
        {
            if (! v.isChanting()) continue;
            note[many++] = v.getNote();
            these = (these ^ ((uint64_t) (&v - voices.data()) << 8 | (uint64_t) v.getNote())) * 1099511628211ull;
        }
        if (these == chordOf) return;
        chordOf = these;
        float cents[kNumVoices] = {};
        ChantChord::tune (note, many, cents);
        many = 0;
        for (auto& v : voices) if (v.isChanting()) v.tuneTo (cents[many++]);
    }

    void releaseVoice (NoteKey key, float releaseVelocity01) noexcept
    {
        letVoiceGo (key, releaseVelocity01);
        if (struckKeys > 0) if (auto* s = struckBy (key)) letChordGo (*s, releaseVelocity01);
    }
    void letVoiceGo (NoteKey key, float releaseVelocity01) noexcept
    {
        if (auto* v = findVoice (key, true))
        {
            if (v->playsByItself()) return;
            v->release (releaseVelocity01);
            if (v->isRead()) graceLetGo (*v);
        }
    }

public:
    void allNotesOff() noexcept
    {
        stopPhrase();
        for (auto& v : voices) if (v.isHeld()) v.release();
    }

    /** Bowshots Play / Pause / Stop (0 stop, 1 play, 2 pause). Audio thread. */
    void setBowshotsDeck (int deck) noexcept { bowshots.requestDeck (deck); }

    /** Panic: fast-fade every voice and clear all delay / grain buffers. */
    void panic() noexcept
    {
        bowshots.reset();
        triedCount = 0;
        blowAge = 1.0e9f;
        tried = 0.0f;
        effects.flush();
        fxExtras.reset();
        for (auto& v : voices) v.kill();
        ensemble.reset();
        choirEnsemble.reset();
        granular.reset();
        airGrains.reset();
        formant.reset();
        acousticBodies.reset();
        acousticStage.reset();
        acousticBowing.reset();
        reader.reset();
        for (auto& b : partBowing) b.reset();
        strokeBodies.reset();
        strokeStage.reset();
        sectionStage.reset();
        sectionChairs.reset();
        choirStage.reset();
        for (auto& side : lastChoir) std::fill (side, side + kControlBlock, 0.0f);
        stringBody.reset();
        gate.reset();
        hall.reset();
    }

    /** Everything that keeps sound starts clean. Notes that sound stop; the settings stay. */
    void recover() noexcept
    {
        ++recoveries;
        engineRecoveryTotal().fetch_add (1, std::memory_order_relaxed);
        for (auto& v : voices) v.hardReset();
        effects.flush();
        fxExtras.reset();
        ensemble.reset();
        choirEnsemble.reset();
        granular.reset();
        airGrains.reset();
        formant.reset();
        acousticBodies.reset();
        acousticStage.reset();
        acousticBowing.reset();
        reader.reset();
        for (auto& b : partBowing) b.reset();
        strokeBodies.reset();
        strokeStage.reset();
        sectionStage.reset();
        sectionChairs.reset();
        choirStage.reset();
        for (auto& side : lastChoir) std::fill (side, side + kControlBlock, 0.0f);
        stringBody.reset();
        gate.reset();
        hall.reset();
        saturation.reset();
        limiter.reset();
        choirTone[0] = choirTone[1] = 0.0f;
        vowelEnv = 0.0f;
        applyTargets (true);
    }

    //==============================================================================
    void render (float* left, float* right, int numSamples) noexcept
    {
        std::fill (left, left + numSamples, 0.0f);
        std::fill (right, right + numSamples, 0.0f);

        const auto& L = targets.layers;
        ModDestValues addedToAll {};

        for (int pos = 0; pos < numSamples; pos += kControlBlock)
        {
            const int n = std::min (kControlBlock, numSamples - pos);
            float* l = left + pos;
            float* r = right + pos;
            const float dt = (float) n / sr;

            // Safety net: a sample that is not a number would stay in the delays and filters for
            // good. The limiter turns it into silence, so nothing would show at the output: the
            // synth would just be quiet until it is reloaded. So the buses are checked along the
            // way, and a bad one starts everything clean (this block is silent, the next one plays).
            auto clean = [] (const float* a, const float* b, int count) noexcept
            {
                float sum = 0.0f;
                for (int i = 0; i < count; ++i) sum += a[i] * 0.0f + b[i] * 0.0f;   // 0 for numbers, not-a-number otherwise
                return std::isfinite (sum);
            };
            auto startClean = [&] { recover(); std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); };

            if (heard > 0.0f && (heard -= dt) <= 0.0f) releaseVoice (kHearKey, 0.5f);
            blowAge += dt;
            if (tried > 0.0f && (tried -= dt) <= 0.0f) stopTrying();

            // ---- Global modulation -----------------------------------------------
            GlobalModState g;
            for (size_t i = 0; i < 2; ++i)
            {
                const auto& lp = targets.lfo[i];
                const float v = (lp.sync && playing) ? lfos[i].locked (lp, ppq) : lfos[i].advance (lp, dt, bpm);
                (i == 0 ? g.lfo1 : g.lfo2) = v;
            }
            g.modWheel = modWheel;
            // Intelligent strings: time goes by for the reader, and the wheel and the expression of every colour get
            // where they were sent (an arm has weight: a step takes a hundredth of a second).
            if (targets.layers.stringEngine == 1 && targets.layers.acIntelligent)
            {
                uint32_t heldParts = 0, sounding = 0;
                for (const auto& v : voices)
                {
                    if (! v.isRead()) continue;
                    if (v.isHeld())   heldParts |= 1u << v.getPart();
                    if (v.isActive()) sounding  |= 1u << v.getPart();
                }
                reader.advance (dt, heldParts);
                if (sounding != partsShown) partsNow.store (partsShown = sounding, std::memory_order_relaxed);
                const float nearer = 1.0f - std::exp (-dt * 100.0f);
                for (int i = 0; i < StringReader::kParts; ++i)
                {
                    partWheel[i] += (partWheelTo[i] - partWheel[i]) * nearer;
                    partLevel[i] += (partLevelTo[i] - partLevel[i]) * nearer;
                    partBowing[(size_t) i].advance (dt);
                }
                g.partWheel = partWheel;
                g.partLevel = partLevel;
            }
            else
            {
                reader.advance (dt, 0);
                if (partsShown != 0) partsNow.store (partsShown = 0, std::memory_order_relaxed);
            }
            const double blockBeats = (double) dt * (double) bpm / 60.0;
            const double gateBeatPos = playing ? ppq : freeBeats;
            ppq += blockBeats;
            freeBeats += blockBeats;

            // ---- Bowshots phrase player --------------------------------------------
            {
                const bool bowOn = targets.bowshots.on != 0;
                if (bowOn != bowWasOn)
                {
                    if (bowOn)   // keys already down join in as Bowshots keys
                    {
                        for (auto& v : voices)
                            if (v.isActive() && v.isHeld() && v.getKey() >= 0 && v.getKey() < BowshotsPlayer::kKeyBase)
                            {
                                bowshots.keyDown (v.getKey(), v.getNote(), 0.8f, false);
                                if (struckKeys > 0) if (auto* s = struckBy (v.getKey())) letChordGo (*s, 0.5f);
                                v.release();
                            }
                    }
                    else         // keys still down play as plain notes again
                    {
                        bowshots.forEachDownKey ([this] (int32_t k, int note, float vel) { strikeKey (k, note, vel, ofPhrase()); });
                        int count = 0;
                        bowshots.keysOff (bowEvents, count);
                        performBowEvents (count);
                    }
                    bowWasOn = bowOn;
                }
                performBowEvents (bowshots.advance (targets.bowshots, playing, gateBeatPos, blockBeats, bowEvents));
                if (const bool moves = targets.bowshots.anyLane() || targets.bowshots.isPlayed(); moves || bowMoves) { moveBowNotes(); bowMoves = moves; }
            }

            ModDestValues globalMod {};
            bool padIsMoved = false;                 // (something of the matrix moves the pad between strings and choir)
            {
                const ModSourceValues* voiceSrc = (newestVoice != nullptr && newestVoice->isActive())
                                                    ? &newestVoice->getSourceValues() : nullptr;
                for (const auto& slot : targets.modulation.matrix)
                {
                    if (slot.source == ModSource::none || slot.dest == ModDest::none || isPerVoiceDest (slot.dest))
                        continue;
                    float src = 0.0f;
                    if (slot.source == ModSource::lfo1)          src = g.lfo1;
                    else if (slot.source == ModSource::lfo2)     src = g.lfo2;
                    else if (slot.source == ModSource::modWheel) src = g.modWheel;
                    else if (voiceSrc != nullptr)                src = (*voiceSrc)[(size_t) slot.source];
                    globalMod[(size_t) slot.dest] += src * slot.amount * modDestScale (slot.dest);
                    if (slot.dest == ModDest::xyY && slot.amount != 0.0f) padIsMoved = true;
                }
            }

            // Automation of a phrase, in what is one for the whole sound (a step takes a hundredth of a second)
            {
                static constexpr std::pair<BowMove, ModDest> kForAll[] = { { BowMove::vowel, ModDest::vowelMorph }, { BowMove::granular, ModDest::granularMix }, { BowMove::ensemble, ModDest::ensembleMix } };
                for (size_t i = 0; i < 3; ++i)
                {
                    const float to = targets.bowshots.anyLane() ? bowshots.getMoveOfAll (kForAll[i].first) : 0.0f;
                    auto& now = bowMoveOfAll[i];
                    if (to == 0.0f && now == 0.0f) continue;
                    now += (1.0f - std::exp (-dt / 0.01f)) * (to - now);
                    if (to == 0.0f && std::abs (now) < 1.0e-5f) now = 0.0f;
                    globalMod[(size_t) kForAll[i].second] += now;
                }
            }

            addedToAll = globalMod;

            // ---- Layer levels from the XY pad -------------------------------------
            const float x = clampf (L.xyX + globalMod[(size_t) ModDest::xyX], 0.0f, 1.0f);
            const float y = clampf (L.xyY + globalMod[(size_t) ModDest::xyY], 0.0f, 1.0f);
            const bool  choirLayer    = L.choirOn || L.choirEngine == 1;   // the Voices engine needs no Choir On
            const float choirTarget   = choirLayer ? std::sin (y * kPi * 0.5f) : 0.0f;
            const float stringsTarget = choirLayer ? std::cos (y * kPi * 0.5f) : 1.0f;   // 0.4.1: all the way up is the choir alone (0.4.0 kept 15 % strings)
            const float granTarget    = clampf (L.granularMix * std::min (1.0f, 2.0f * x)
                                                + globalMod[(size_t) ModDest::granularMix], 0.0f, 0.4f);
            sStrings.setTarget (stringsTarget);
            sChoir.setTarget (choirTarget);
            sGranSend.setTarget (granTarget);

            const float stringsGain = sStrings.next();
            const float choirGain   = sChoir.next();
            const float granSend    = sGranSend.next();
            const bool  choirActive = choirGain > 1.0e-4f || choirTarget > 0.0f;
            g.choirAmount = choirGain;

            // ---- Engine A: voices --------------------------------------------------
            EngineAParams a = targets.engineA;
            a.cutoffHz         = std::exp2 (sCutoff.next());   // smoothed in log domain
            a.cutoffHomeHz     = std::exp2 (sHome.next());
            a.resonance        = sRes.next();
            a.sawLevel         = sSaw.next();
            a.subLevel         = sSub.next();
            a.detuneCents      = sDetune.next();
            a.driftAmount      = sDrift.next();
            a.filterEnvOctaves = sFenv.next();
            a.section          = sSection.next();
            a.bow              = sBow.next();
            ExpressionParams expr = targets.expression;
            expr.stringVibratoCents = sStringVib.next();

            // ---- The vowel: knob, vowel LFO and mod matrix (the envelope comes per engine) --------
            const float morph = sMorph.next();
            float morphNow = morph;
            if (choirActive)
            {
                vowelLfoPhase += L.vowelLfoRateHz * dt;
                vowelLfoPhase -= std::floor (vowelLfoPhase);
                morphNow = morph + 0.5f * L.vowelLfoDepth * std::sin (kTwoPi * vowelLfoPhase) + globalMod[(size_t) ModDest::vowelMorph];
            }

            const bool sung = L.choirEngine == 1;
            VoicesParams vp;
            vp.singers = L.voiceSingers;          vp.human = L.voiceHuman;
            vp.breath  = sVoiceBreath.next();     vp.size  = sVoiceSize.next();     vp.effort = sVoiceEffort.next();
            vp.consonant = L.voiceConsonant;      vp.consonantStrength = L.voiceConsonantStrength;   vp.gender = L.voiceGender;   vp.mouth = sVoiceMouth.next();   vp.vibVariation = L.voiceVibVariation;   vp.quality = L.voiceQuality;
            vp.vowelA  = L.vowelA;                vp.vowelB = L.vowelB;             vp.morph  = morphNow;
            vp.section = L.voiceSection;          vp.stage = sVoiceStage.next();    vp.nose   = sVoiceNose.next();
            vp.asChoir = sung && L.singsAsChoir();
            if (vp.asChoir) { vp.notes = getNumActiveVoices(); vp.alive = L.voiceAlive; vp.shades = L.voiceDetail; vp.vibSpeed = L.voiceVibSpeed; vp.vibBuilds = L.voiceVibBuild; }
            if (L.cries() && sung)
            {
                auto& s = vp.cry;
                s.kind   = L.voiceCry;            s.says   = L.voiceCrySays;        s.people = L.voiceCryPeople;      s.singer = L.voiceCrySinger;
                s.woman  = L.voiceCryWomen;       s.grit   = L.voiceCryGrit;        s.scoop  = L.voiceCryScoop;       s.fall   = L.voiceCryFall;        s.bite = L.voiceCryFierce;   s.steady = L.voiceCrySteady;   s.diction = L.voiceCryDiction;
                s.force  = vp.effort;             s.air    = vp.breath;             s.size   = -vp.size;              s.width  = expr.voiceSpread;
                s.vibrato = 3.5f * expr.choirVibratoCents;   s.vibratoHz = expr.choirVibratoRateHz * L.voiceVibSpeed;   s.vibratoAfter = expr.choirVibratoDelay + L.voiceVibBuild;
            }
            if (L.chants())
            {
                vp.chants = true;                 vp.chantLength = L.voiceChantLength;
                vp.chantBeat = chantBeats (L.voiceChantPace) * 60.0f / bpm;
                vp.robot     = L.voiceRobot;      vp.voiceType = L.voiceType;     vp.chantRegister = L.voiceRegister;
                if (vp.robot && vp.chantBeat <= 0.0f)
                {
                    // (a machine always counts: the note value of the song's tempo that is nearest to how people speak)
                    vp.chantBeat = 60.0f / bpm;
                    while (vp.chantBeat > 0.354f) vp.chantBeat *= 0.5f;
                    while (vp.chantBeat < 0.177f) vp.chantBeat *= 2.0f;
                }
                uint32_t held = 0;
                bool sings = false;
                for (const auto& v : voices) { if (v.isHeld()) held |= 1u << (v.getChantCall().colour & 31); sings = sings || v.isChanting(); }
                chantTurns.advance (dt, held, sings);
                settleLines();
                tuneChord();
            }
            vp.vibratoCents = expr.choirVibratoCents;   vp.vibratoRateHz = expr.choirVibratoRateHz;   vp.vibratoDelay = expr.choirVibratoDelay;

            // ---- The Acoustic engine: who plays the strings ---------------------------------
            // 0 = the string machine alone (nothing below is any different then), 1 = the players,
            // with as much of the string machine under them as Machine says.
            const float acoustic = sAcoustic.next();
            AcousticParams acp;
            acp.players  = L.acPlayers;           acp.quality  = L.acQuality;       acp.instrument = L.acInstrument;
            acp.bow      = sAcBow.next();         acp.position = sAcPosition.next();
            acp.vibrato  = sAcVibrato.next();     acp.human    = sAcHuman.next();
            acp.rosin    = sAcRosin.next();       acp.size     = sAcSize.next();
            acp.movement = sAcMovement.next();    acp.texture  = sAcTexture.next();
            acp.sustain  = a.ampSustain;          acp.parts    = L.acParts;
            acp.strung   = sAcStrung.next();      acp.core     = sAcCore.next();    acp.solo       = sAcSolo.next();
            acp.bright   = sAcBright.next();      acp.wood     = sAcWood.next();    acp.low        = sAcLow.next();   acp.body = sAcBody.next();   acp.shakes = 2.0f * L.acTremoloDepth;   acp.alive = L.acAlive;
            acp.colours  = L.acStringColours;
            acp.tune     = expr.masterTuneSemis - std::round (expr.masterTuneSemis);   // (the whole semitones of Master Tune move the notes, the rest tunes the instruments)
            acp.vibratoRate = expr.vibratoRateHz * (1.0f / 5.0f);
            acp.spread      = expr.voiceSpread;
            const float acousticMute = sAcMute.next();
            acp.articulation = L.acArticulation;  acp.mute = acousticMute;          acp.bowing = &acousticBowing;
            acp.frill        = L.acFrill;         acp.frillAmount = L.acFrillAmount;   acp.fallAfter = L.acFallAfter;   acp.frillSpeed = L.acFrillSpeed;
            acp.length       = sAcLength.next();  acp.knock    = sAcKnock.next();
            acp.section      = L.acSection;       acp.stage    = sAcStage.next();   acp.chairs = &sectionChairs;
            acp.softStarts   = L.acSoftStarts;
            acp.bowings      = partBowing.data();
            if (acoustic > 0.0f) acp.crowded = getNumActiveVoices() > kCrowd;
            acousticBowing.advance (dt);
            sectionChairs.advance();
            // With the pad all the way up at the choir of VoicesChoir.h nobody hears the string machine (its share is nothing
            // but a rounding, and the grains are cut from the singers): it rests, and starts clean when the pad comes down.
            const bool  stringsRest  = vp.asChoir && acoustic <= 0.0f && ! padIsMoved && ofSingers > 0.99999f
                                       && std::max (stringsGain, stringsTarget) < 1.0e-6f;
            const float machine      = 1.0f - clampf (sAcMachine.next(), 0.0f, 1.0f);
            const float classicGain  = stringsRest ? 0.0f : 1.0f - acoustic * machine;
            const bool  bowed        = acoustic > 0.0f;
            acousticBus.begin();
            strokeBus.begin();
            sectionBus.begin();
            choirBus.begin();

            float cl[kControlBlock] = {}, cr[kControlBlock] = {};
            for (auto& v : voices)
                v.render (a, expr, targets.modulation, g, l, r,
                          choirActive ? cl : nullptr, choirActive ? cr : nullptr, n,
                          sung ? &vp : nullptr, L.vowelEnvSource, L.vowelEnvAmount,
                          bowed ? &acp : nullptr, &acousticBus, &strokeBus, &sectionBus, acoustic, classicGain, &choirBus);

            for (int i = 0; i < n; ++i) { l[i] *= kVoiceMixGain; r[i] *= kVoiceMixGain; }
            if (faultForTest) { l[0] = r[0] = std::numeric_limits<float>::quiet_NaN(); faultForTest = false; }
            if (! clean (l, r, n) || ! clean (cl, cr, n)) { startClean(); continue; }     // the voices

            // ---- The Strings panel: the instrument's body, before the ensemble --------
            StringBodyParams body;
            body.body       = sBody.next();
            body.size       = sSize.next();
            body.brightness = sBright.next();
            if (stringsRested && ! stringsRest) { stringBody.reset(); ensemble.reset(); }    // (nothing of before is left in them)
            stringsRested = stringsRest;
            if (! stringsRest) stringBody.process (body, l, r, n);

            // ---- Engine B: ensemble on the string body ---------------------------
            EnsembleParams ens = targets.ensemble;
            ens.mix = clampf (ens.mix * std::min (1.0f, 2.0f * (1.0f - x)) + globalMod[(size_t) ModDest::ensembleMix], 0.0f, 1.0f);
            ensemble.setParameters (ens);
            if (! stringsRest) ensemble.process (l, r, n);

            // ---- The Acoustic engine: the instruments' bodies and the stage -------------
            // The players of all notes, each family through its own boxes, then the few early
            // reflections of the stage. They join the string layer here, after the ensemble: a
            // section needs no chorus, it is one.
            if (bowed) acousticTail = acousticTailBlocks;
            if (acousticTail > 0)
            {
                float bl[kControlBlock] = {}, br[kControlBlock] = {};
                AcousticBodies::Setting boxes;
                boxes.size    = acp.size;                    boxes.mute = acousticMute;
                boxes.bright  = acp.bright;                  boxes.wood = acp.wood;       boxes.low = acp.low;   boxes.body = acp.body;
                boxes.ringing = acp.strung * L.acRinging;    boxes.core = acp.core;     boxes.tune = acp.tune;
                acousticBodies.process (acousticBus, boxes, bl, br, n);
                acousticStage.process (bl, br, n);
                for (int i = 0; i < n; ++i) { l[i] += bl[i] * kVoiceMixGain; r[i] += br[i] * kVoiceMixGain; }
                if (--acousticTail == 0) { acousticBodies.reset(); acousticStage.reset(); }
            }
            // The short strokes have boxes that can be knocked, and a stage of their own (AcousticStrokes.h).
            for (const bool used : strokeBus.used) if (used) strokeTail = strokeTailBlocks;
            if (strokeTail > 0)
            {
                float bl[kControlBlock] = {}, br[kControlBlock] = {};
                strokeBodies.process (strokeBus, { acp.size, acousticMute, acp.bright }, bl, br, n);
                strokeStage.process (bl, br, n);
                for (int i = 0; i < n; ++i) { l[i] += bl[i] * kVoiceMixGain; r[i] += br[i] * kVoiceMixGain; }
                if (--strokeTail == 0) { strokeBodies.reset(); strokeStage.reset(); }
            }
            // The players who sit at their desks on the stage: a section, or whoever Stage sends there.
            if (sectionStage.sounds (sectionBus))
            {
                float bl[kControlBlock] = {}, br[kControlBlock] = {};
                sectionStage.process (sectionBus, { acp.size, acousticMute, std::min (1.0f, acp.spread * 1.5f) }, bl, br, n);
                for (int i = 0; i < n; ++i) { l[i] += bl[i] * kVoiceMixGain; r[i] += br[i] * kVoiceMixGain; }
            }

            // ---- Layer B: granular pad send (always records, plays when > 0) ------
            float gl[kControlBlock] = {}, gr[kControlBlock] = {};
            GranularParams gp;
            gp.grainSeconds    = L.grainSeconds;
            gp.pitchSemis      = L.granularPitch;
            gp.overlap         = L.granularDensity;
            gp.positionSeconds = L.granularSpread;
            gp.positionMod     = globalMod[(size_t) ModDest::granularPosition];
            gp.lowpassHz       = 4000.0f;
            // With the choir of VoicesChoir.h the grains are cut from what is heard, singers and all (as they were one
            // control block ago); otherwise from the strings alone.
            const float ofSingersNow = choirActive && sung && L.singsAsChoir() ? 1.0f : 0.0f;
            if (ofSingers > 0.0f || ofSingersNow > 0.0f)
            {
                ofSingers += (ofSingersNow - ofSingers) * (1.0f - std::exp (-dt / 0.02f));
                if (ofSingers < 1.0e-4f) ofSingers = 0.0f;
                gp.lowpassHz   *= 1.0f + ofSingers;
                gp.stereoWidth += (1.0f - gp.stereoWidth) * ofSingers;
                float hl[kControlBlock], hr[kControlBlock];
                for (int i = 0; i < n; ++i)
                {
                    const float strings = 1.0f + (stringsGain - 1.0f) * ofSingers;
                    hl[i] = l[i] * strings + lastChoir[0][i] * ofSingers;
                    hr[i] = r[i] * strings + lastChoir[1][i] * ofSingers;
                }
                granular.setParameters (gp);
                granular.process (hl, hr, gl, gr, n, granSend > 1.0e-4f);
            }
            else
            {
                granular.setParameters (gp);
                granular.process (l, r, gl, gr, n, granSend > 1.0e-4f);
            }

            // ---- Layer C: formant choir ------------------------------------------
            const float airAmount = sAir.next() * (sung && L.voiceQuality == 0 ? 0.0f : 1.0f);   // eco: no air grains
            const float toneHz    = sChoirTone.next();
            if (! (choirActive && sung) && choirStage.rings()) choirStage.reset();           // (what rang when the choir fell silent is not there when it comes back)
            if (choirActive)
            {
                for (int i = 0; i < n; ++i) { cl[i] *= kVoiceMixGain; cr[i] *= kVoiceMixGain; }

                if (sung)
                {
                    // The singers come with their vowels and their own chorus: no ensemble, no shared filter.
                    currentVowelMorph = clampf (morphNow, 0.0f, 1.0f);
                    if (! sungBefore) { choirEnsemble.reset(); formant.reset(); voicesRoom.reset(); }
                    voicesRoom.process (cl, cr, n);
                    if (choirStage.sounds (choirBus))
                    {
                        float sl[kControlBlock] = {}, sr2[kControlBlock] = {};
                        choirStage.process (choirBus, std::min (1.0f, expr.voiceSpread * 1.5f), sl, sr2, n);
                        for (int i = 0; i < n; ++i) { cl[i] += sl[i] * kVoiceMixGain; cr[i] += sr2[i] * kVoiceMixGain; }
                    }
                }
                else
                {
                choirEnsemble.setParameters (ens);
                choirEnsemble.process (cl, cr, n);

                FormantParams fp;
                fp.vowelA = L.vowelA;
                fp.vowelB = L.vowelB;
                // The vowel envelope: the highest envelope among the notes that sound.
                float envNow = 0.0f;
                if (L.vowelEnvSource > 0)
                {
                    const auto src = L.vowelEnvSource == 1 ? ModSource::filterEnv : L.vowelEnvSource == 2 ? ModSource::ampEnv : ModSource::modEnv;
                    for (auto& v : voices)
                        if (v.isActive()) envNow = std::max (envNow, v.getSourceValues()[(size_t) src]);
                }
                vowelEnv += (envNow - vowelEnv) * (1.0f - std::exp (-dt / 0.012f));
                // The highest note that still sounds opens the choir's body (see Formant.h).
                float topPitch = -1.0f;
                for (auto& v : voices)
                    if (v.isActive() && v.getSourceValues()[(size_t) ModSource::ampEnv] > 0.05f) topPitch = std::max (topPitch, v.getCurrentPitch());
                fp.topNoteHz = topPitch >= 0.0f ? 440.0f * std::exp2 ((topPitch - 69.0f) / 12.0f) : 0.0f;
                fp.seconds   = dt;
                fp.morph  = clampf (morphNow + (L.vowelEnvSource > 0 ? L.vowelEnvAmount * vowelEnv : 0.0f), 0.0f, 1.0f);
                currentVowelMorph = fp.morph;
                formant.setParameters (fp);
                formant.process (cl, cr, n);
                }
                sungBefore = sung;

                // Air: short grains of the choir itself, scattered in pitch and time.
                float al[kControlBlock] = {}, ar[kControlBlock] = {};
                GranularParams ap;
                ap.grainSeconds = 0.17f;  ap.sizeJitter = 0.45f;   // ~100 - 250 ms
                ap.pitchSemis = 0.0f;     ap.scatterCents = 14.0f;
                ap.overlap = sung && L.voiceQuality == 2 ? 8.0f : 5.0f;   ap.positionSeconds = 0.25f;
                ap.stereoWidth = 1.0f;    ap.lowpassHz = 9000.0f;
                airGrains.setParameters (ap);
                airGrains.process (cl, cr, al, ar, n, airAmount > 1.0e-3f);

                const float aTone = 1.0f - std::exp (-kTwoPi * toneHz / sr);
                for (int i = 0; i < n; ++i)
                {
                    const float vl = cl[i] + al[i] * airAmount;
                    const float vr = cr[i] + ar[i] * airAmount;
                    choirTone[0] += aTone * (vl - choirTone[0]);
                    choirTone[1] += aTone * (vr - choirTone[1]);
                    cl[i] = choirTone[0];
                    cr[i] = choirTone[1];
                }
            }
            else
            {
                currentVowelMorph = clampf (morph, 0.0f, 1.0f);
            }

            // ---- Layer mix ---------------------------------------------------------
            for (int i = 0; i < n; ++i)
            {
                lastChoir[0][i] = cl[i] * choirGain;
                lastChoir[1][i] = cr[i] * choirGain;
                l[i] = l[i] * stringsGain + gl[i] * granSend * kGranularGain + cl[i] * choirGain;
                r[i] = r[i] * stringsGain + gr[i] * granSend * kGranularGain + cr[i] * choirGain;
            }

            if (! clean (l, r, n)) { startClean(); continue; }                             // ensemble, grains, choir

            // ---- Trance gate -------------------------------------------------------
            gate.process (targets.gate, l, r, n, gateBeatPos, bpm);

            // ---- The hall behind a hit ---------------------------------------------
            sTail.setTarget (targets.hits.tail);
            hall.process (sTail.next(), l, r, n);

            // ---- FX suite (order chosen by the user) -------------------------------
            effects.order.store (targets.fx.order, std::memory_order_relaxed);
            effects.process (l, r, n, targets.fx.v.data(), (double) bpm);

            if (! clean (l, r, n)) { startClean(); continue; }                             // gate, effects

            // ---- Master bus --------------------------------------------------------
            saturation.process (l, r, n);

            const float out = sOutGain.next();
            for (int i = 0; i < n; ++i) { l[i] *= out; r[i] *= out; }

            limiter.process (l, r, n, targets.master.ceilingDb);

            if (! clean (l, r, n)) startClean();                                           // saturation, limiter
        }

        // The newest note's envelopes, for the playhead in the envelope editor.
        const bool sounding = newestVoice != nullptr && newestVoice->isActive();
        const AdsrEnvelope* envs[3] = { sounding ? &newestVoice->getAmpEnv() : nullptr, sounding ? &newestVoice->getFilterEnv() : nullptr,
                                        sounding ? &newestVoice->getModEnv() : nullptr };
        for (size_t i = 0; i < 3; ++i)
        {
            envelopeViews[i].stage.store (envs[i] != nullptr ? (int) envs[i]->getStage() : 0, std::memory_order_relaxed);
            envelopeViews[i].level.store (envs[i] != nullptr ? envs[i]->getLevel() : 0.0f, std::memory_order_relaxed);
            envelopeViews[i].releaseStart.store (envs[i] != nullptr ? envs[i]->getReleaseStart() : 0.0f, std::memory_order_relaxed);
        }

        // Its players and their bows, for the picture of the Acoustic engine.
        const AcousticNote* desk = sounding && targets.layers.stringEngine == 1 ? &newestVoice->getPlayers() : nullptr;
        playersView.players.store (desk != nullptr ? desk->playersNow() : 0, std::memory_order_relaxed);
        if (desk != nullptr)
        {
            playersView.instrument.store (desk->instrumentNow(), std::memory_order_relaxed);
            for (int i = 0; i < AcousticNote::kMaxPlayers; ++i)
                playersView.bow[(size_t) i].store (desk->bowPlace (i), std::memory_order_relaxed);
        }

        // The words that are being sung, for the window.
        uint32_t words = 0;
        if (targets.layers.chants())
            for (const auto& v : voices)
                if (const int syllable = v.getSyllable(); syllable >= 0) words |= (1u + (uint32_t) (syllable & 1)) << (2 * (v.getTurn() & 15));
        wordsNow.store (words, std::memory_order_relaxed);
        wordCalled.store (chantTurns.getCalled(), std::memory_order_relaxed);

        // What modulation adds to the knobs, for the arcs around them.
        ModDestValues added = addedToAll;
        if (sounding)
        {
            const auto& own = newestVoice->getAddedModulation();
            for (size_t d = 0; d < added.size(); ++d) added[d] += own[d];      // (a destination is either a note's or everyone's)
            added[(size_t) ModDest::cutoff] = newestVoice->getCutoffOctaves (targets.engineA);
        }
        for (size_t d = 0; d < added.size(); ++d) modView.added[d].store (added[d], std::memory_order_relaxed);
        modView.limiter.store (limiter.getGain(), std::memory_order_relaxed);
    }

    /** 0 amp, 1 filter, 2 mod envelope of the newest note (any thread may read it). */
    const EnvelopeView& getEnvelopeView (int which) const noexcept { return envelopeViews[(size_t) std::min (2, std::max (0, which))]; }

    /** The newest note's players and their bows (any thread may read it). */
    const PlayersView& getPlayersView() const noexcept { return playersView; }

    /** What is being sung now of the word in one of the sixteen places: 0 nothing, 1 its first syllable, 2 its second one, 3 both (by
        different notes). And the place of the word that a low key has called for last. (Any thread may read them.) */
    int getSungNow (int place) const noexcept { return (int) (wordsNow.load (std::memory_order_relaxed) >> (2 * (place & 15))) & 3; }

    /** For the window, while Intelligent strings read the notes: the stroke that sounds now in a note colour (0..15; notes
        without a colour count as the first), as an AcousticArticulation, or -1 while none of its notes sounds. */
    int getStrokeNow (int colour) const noexcept
    {
        const uint32_t now = partsNow.load (std::memory_order_relaxed);
        const int part = (colour & 15) + 1;
        if ((now >> part) & 1u)              return (int) partStroke[(size_t) part].load (std::memory_order_relaxed);
        if (colour == 0 && (now & 1u) != 0)  return (int) partStroke[0].load (std::memory_order_relaxed);
        return -1;
    }
    int getWordCalled() const noexcept        { return wordCalled.load (std::memory_order_relaxed); }

    /** What modulation adds to the knobs now (any thread may read it). */
    const ModView& getModView() const noexcept { return modView; }

    /** How often the safety net had to start the engine clean (0 in a healthy run; tests check it). */
    int getRecoveryCount() const noexcept { return recoveries; }
    /** For the tests only: puts one not-a-number into the voice bus of the next block. */
    void injectFaultForTest() noexcept { faultForTest = true; }

    //==============================================================================
    // Introspection (UI, tests).
    int getNumActiveVoices() const noexcept
    {
        int count = 0;
        for (auto& v : voices) count += v.isActive() ? 1 : 0;
        return count;
    }
    /** How many players of the Acoustic engine sit at the notes that sound (without the ones behind them). */
    int countPlayers() const noexcept { int count = 0; for (auto& v : voices) if (v.isActive()) count += v.getPlayers().playersNow(); return count; }

    const PerNoteVoice* getVoiceForKey (NoteKey key) const noexcept
    {
        for (auto& v : voices)
            if (v.isActive() && v.getKey() == key)
                return &v;
        return nullptr;
    }

    /** True while a key still has a use: a voice is playing it (held or releasing), or Bowshots
        holds it as a key. Wrappers that own their voices (FL Studio) hand a note back once false. */
    bool isKeyAlive (NoteKey key) const noexcept
    {
        return getVoiceForKey (key) != nullptr || bowshots.isDownKey (key);
    }

    const std::array<PerNoteVoice, kNumVoices>& getVoices() const noexcept { return voices; }
    float getCurrentVowelMorph() const noexcept { return currentVowelMorph; }
    int   getGateStep() const noexcept            { return gate.getCurrentStep(); }
    /** Beats into the Bowshots pass that plays now, or -1. */
    float getBowshotsPosition() const noexcept    { return bowshots.getPosition(); }
    int   getBowshotsDeck() const noexcept        { return bowshots.getDeck(); }
    long  getBowshotsPass() const noexcept        { return bowshots.getPassIndex(); }
    int   getBowshotsRootPc() const noexcept      { return bowshots.getRootPc(); }
    int   getBowshotsChordMinor() const noexcept  { return bowshots.getChordMinor(); }
    /** Compressor meters (UI): per band input level and gain change in dB. */
    const fx::Compressor& getCompressor() const noexcept { return effects.comp; }
    /** Hear one compressor band by itself (-1 = all). Safe from any thread. */
    void setCompressorSolo (int band) noexcept { effects.comp.solo.store (band); }

private:
    NoteExpression ofPhrase() const noexcept { NoteExpression e; e.colour = phraseColour; return e; }
    bool phraseInParts() const noexcept { return bowInParts (kBowPhrases[std::clamp ((int) targets.bowshots.phrase, 0, kNumBowPhrases - 1)].role); }
    bool phraseSplitsWords() const noexcept { return targets.bowshots.on && ! phraseInParts(); }
    /** What a note of the phrase says beside its pitch: in parts it has a colour of its own, and there, and for players
        who read their notes, how long it will be held. (Any other sound plays the older phrases as it always has.) */
    NoteExpression ofPhrase (const BowEvent& ev) const noexcept
    {
        auto e = ofPhrase();
        if (ev.colour >= 0) e.colour = ev.colour;
        e.straight = ev.straight;
        if (ev.colour >= 0 || (targets.layers.stringEngine == 1 && targets.layers.acIntelligent)) e.lasts = ev.beats * 60.0f / std::max (1.0f, bpm);
        return e;
    }

    /** Hands every note of the phrase what the lanes of its automation make of it now. A note that has been let go keeps the last. */
    void moveBowNotes() noexcept
    {
        std::array<std::pair<NoteKey, PerNoteVoice::Moves>, BowshotsPlayer::kMaxSounding> all {};
        size_t count = 0;
        bowshots.forEachSoundingKey ([&] (int32_t k) { if (count < all.size()) all[count++].first = (NoteKey) k; });
        bowshots.forEachMove ([&] (int32_t k, int lane, float v)
        {
            for (size_t i = 0; i < count; ++i)
            {
                if (all[i].first != (NoteKey) k) continue;
                auto& to = all[i].second;
                switch ((BowMove) targets.bowshots.lanes()[lane].target)
                {
                    case BowMove::cutoff:      to.mod[(size_t) ModDest::cutoff]      += v; break;
                    case BowMove::resonance:   to.mod[(size_t) ModDest::resonance]   += v; break;
                    case BowMove::pan:         to.mod[(size_t) ModDest::pan]         += v; break;
                    case BowMove::volume:      to.mod[(size_t) ModDest::volume]      += v; break;
                    case BowMove::bowPressure: to.mod[(size_t) ModDest::bowPressure] += v; break;
                    case BowMove::bowPosition: to.mod[(size_t) ModDest::bowPosition] += v; break;
                    case BowMove::modX:        to.timbre   += v; break;
                    case BowMove::modY:        to.pressure += v; break;
                    default: break;
                }
            }
        });
        // How a note of a phrase in parts is played: a swell is more than loudness. Where it is quiet the bow is lighter and nearer
        // the fingerboard and the sound duller, and the vibrato grows through the note.
        if (targets.bowshots.isPlayed())
            bowshots.forEachTouch ([&] (int32_t k, const BowTouch& touch, float t, float)
            {
                for (size_t i = 0; i < count; ++i)
                {
                    if (all[i].first != (NoteKey) k) continue;
                    auto& to = all[i].second; const float under = bowArmAt (touch.arm, t);
                    to.levelDb = under;
                    to.mod[(size_t) ModDest::pan]         += touch.seat();
                    to.mod[(size_t) ModDest::cutoff]      += 0.04f * under;
                    to.mod[(size_t) ModDest::bowPressure] += 0.012f * under;
                    to.mod[(size_t) ModDest::bowPosition] += 0.012f * under;
                    if (touch.arm != 0) to.vibrato = 0.45f + 0.85f * std::min (1.0f, 1.25f * t);
                }
            });
        for (size_t i = 0; i < count; ++i) if (auto* v = findVoice (all[i].first)) v->setMoves (all[i].second);
    }

    void performBowEvents (int numEvents) noexcept
    {
        for (int e = 0; e < numEvents; ++e)
        {
            const auto& ev = bowEvents[(size_t) e];
            if (ev.type == BowEvent::Type::noteOn)       strikeKey (ev.key, ev.note, ev.value, ofPhrase (ev));
            else if (ev.type == BowEvent::Type::noteOff) releaseVoice (ev.key, ev.value);
            else forStruck (ev.key, [&] (PerNoteVoice& v) { v.setVolume (ev.value); });
        }
    }

    PerNoteVoice* findVoice (NoteKey key, bool heldOnly = false) noexcept
    {
        for (auto& v : voices)
            if (v.isActive() && v.getKey() == key && (! heldOnly || v.isHeld()))
                return &v;
        return nullptr;
    }

    void applyTargets (bool snap) noexcept
    {
        const auto& a = targets.engineA;
        const auto& L = targets.layers;
        const std::pair<LinearSmoother*, float> pairs[] = {
            { &sCutoff, std::log2 (std::max (20.0f, a.cutoffHz)) }, { &sHome, std::log2 (std::max (20.0f, a.cutoffHomeHz > 0.0f ? a.cutoffHomeHz : a.cutoffHz)) }, { &sRes, a.resonance }, { &sSaw, a.sawLevel },
            { &sSub, a.subLevel }, { &sDetune, a.detuneCents }, { &sDrift, a.driftAmount },
            { &sFenv, a.filterEnvOctaves }, { &sOutGain, dbToGain (targets.master.outputGainDb) },
            { &sAir, L.choirAir }, { &sMorph, L.vowelMorph }, { &sChoirTone, L.choirToneHz },
            { &sSection, a.section }, { &sBow, a.bow }, { &sBody, targets.strings.body }, { &sSize, targets.strings.size },
            { &sBright, targets.strings.brightness }, { &sStringVib, targets.expression.stringVibratoCents },
            { &sVoiceBreath, L.voiceBreath }, { &sVoiceSize, L.voiceSize }, { &sVoiceEffort, L.voiceEffort }, { &sVoiceMouth, L.voiceMouth },
            { &sVoiceStage, L.voiceStage }, { &sVoiceNose, L.voiceNose },
            { &sAcoustic, L.stringEngine == 1 ? 1.0f : 0.0f }, { &sAcBow, L.acBow }, { &sAcPosition, L.acPosition },
            { &sAcVibrato, L.acVibrato }, { &sAcHuman, L.acHuman }, { &sAcSize, L.acSize }, { &sAcMute, L.acMute },
            { &sAcRosin, L.acRosin }, { &sAcMachine, L.acMachine }, { &sAcMovement, L.acMovement }, { &sAcTexture, L.acTexture },
            { &sAcSolo, L.acSolo }, { &sAcLength, L.acLength }, { &sAcKnock, L.acKnock }, { &sAcStage, L.acStage },
            // (Even strings are neither gut nor steel; the bright box and the smooth one have no small resonances)
            { &sAcStrung, L.acStrings > 0 ? 1.0f : 0.0f }, { &sAcCore, L.acStrings > 0 ? (float) (std::min (L.acStrings, 3) - 1) : 1.0f },
            { &sAcBright, L.acViolin == (int) AcousticViolin::bright ? 1.0f : 0.0f }, { &sAcWood, L.acViolin == (int) AcousticViolin::full ? 1.0f : 0.0f },
            { &sAcLow, L.acLowStrings == (int) AcousticLowStrings::full ? 1.0f : 0.0f }, { &sAcBody, L.acBody }
        };

        for (auto& [s, v] : pairs)
        {
            if (snap) s->reset (v);
            else      s->setTarget (v);
        }

        if (snap)
        {
            const float y = clampf (L.xyY, 0.0f, 1.0f), x = clampf (L.xyX, 0.0f, 1.0f);
            const bool choirLayer = L.choirOn || L.choirEngine == 1;
            sChoir.reset (choirLayer ? std::sin (y * kPi * 0.5f) : 0.0f);
            sStrings.reset (choirLayer ? std::cos (y * kPi * 0.5f) : 1.0f);
            sGranSend.reset (clampf (L.granularMix * std::min (1.0f, 2.0f * x), 0.0f, 0.4f));
            ensemble.setParameters (targets.ensemble, true);
            choirEnsemble.setParameters (targets.ensemble, true);
        }

        saturation.setDrive (targets.master.driveDb, snap);
    }

    static constexpr float kVoiceMixGain = 0.3f;
    static constexpr int   kCrowd        = 12;     // with more notes than this, the Acoustic engine's faded ones make do with two players
    static constexpr float kGranularGain = 1.6f;   // grains lose level to windowing and the 4 kHz LP

    float sr = 48000.0f;
    std::array<PerNoteVoice, kNumVoices> voices;
    PerNoteVoice* newestVoice = nullptr;
    Ensemble ensemble, choirEnsemble;
    GranularLayer granular, airGrains;
    FormantFilter formant;
    VoicesRoom voicesRoom;
    ChoirStage choirStage;
    float lastChoir[2][kControlBlock] = {}, ofSingers = 0.0f;       // what the grains are cut from when the choir sings
    bool  stringsRested = false;                                    // the string machine rested in the last block: nobody would have heard it
    ChoirBus choirBus;
    AcousticBodies acousticBodies;
    AcousticStage acousticStage;
    AcousticBus acousticBus;
    AcousticBowing acousticBowing;
    // Intelligent strings: who reads the notes; the bow arm of every colour (and of the notes without one); and where
    // the mod wheel and the expression of every colour are, and where they have been sent.
    StringReader reader;
    std::array<AcousticBowing, StringReader::kParts> partBowing;
    float partWheel[StringReader::kParts] = {}, partWheelTo[StringReader::kParts] = {};
    float partLevel[StringReader::kParts]   = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    float partLevelTo[StringReader::kParts] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    int acousticTail = 0, acousticTailBlocks = 3000;
    StrokeBodies strokeBodies;
    StrokeStage strokeStage;
    StrokeBus strokeBus;
    // The desks on the stage and what they play, and who of a quartet played what last
    SectionStage sectionStage;
    SectionBus sectionBus;
    SectionChairs sectionChairs;
    int strokeTail = 0, strokeTailBlocks = 3000;
    StringBody stringBody;
    std::array<EnvelopeView, 3> envelopeViews;
    PlayersView playersView;
    std::atomic<uint32_t> wordsNow { 0 };                                   // (two bits for each place, see getSungNow)
    std::atomic<uint32_t> partsNow { 0 };                                   // (a bit for each part of the read strings that sounds)
    std::array<std::atomic<uint8_t>, StringReader::kParts> partStroke {};   // (the stroke each part was last given)
    uint32_t partsShown = 0;
    std::atomic<int> wordCalled { 0 };
    ModView modView;
    float choirTone[2] = { 0.0f, 0.0f };
    TapeSaturation saturation;
    SoftLimiter limiter;
    std::array<Lfo, 2> lfos;
    HitHall hall;
    LinearSmoother sTail;
    TranceGate gate;
    BowshotsPlayer bowshots;
    std::array<float, 3> bowMoveOfAll {};
    bool bowMoves = false;
    ChantTurns chantTurns;
    int  phraseColour = -1;                  // the colour of the notes of a Bowshots phrase (see NoteExpression)
    int  lastNote = 0;                       // the key that was played last (0: none yet) ..
    int   triedCount = 0;                    // how many keys tryKeys holds, and for how much longer
    float tried = 0.0f;
    float heard = 0.0f;                      // .. and for how much longer a word is held that sounds on it, only to be heard (see hearWord)
    bool linesOpen = false;                                                  // a chord has been struck, and who sings which note of it is not settled yet
    float lineCost[kNumVoices + 1][kNumVoices + 1] = {};                    // (see settleLines)
    uint64_t chordOf = 0;                  // see tuneChord
    BowshotsPlayer::Events bowEvents {};
    bool bowWasOn = false;
    fx::Effects effects;
    FxExtras fxExtras;
    double freeBeats = 0.0;
    EngineParameters targets;
    uint64_t ageCounter = 0;

    float bpm = 120.0f, modWheel = 0.0f;
    double ppq = 0.0;
    bool playing = false;
    float vowelLfoPhase = 0.0f, currentVowelMorph = 0.5f, vowelEnv = 0.0f;
    int recoveries = 0;
    bool faultForTest = false, sungBefore = false;

    LinearSmoother sCutoff, sHome, sRes, sSaw, sSub, sDetune, sDrift, sFenv, sOutGain,
                   sStrings, sChoir, sGranSend, sAir, sMorph, sChoirTone,
                   sSection, sBow, sBody, sSize, sBright, sStringVib,
                   sVoiceBreath, sVoiceSize, sVoiceEffort, sVoiceMouth, sVoiceStage, sVoiceNose,
                   sAcoustic, sAcBow, sAcPosition, sAcVibrato, sAcHuman, sAcSize, sAcMute, sAcRosin, sAcMachine,
                   sAcMovement, sAcTexture, sAcStrung, sAcCore, sAcSolo, sAcBright, sAcWood, sAcLow, sAcBody, sAcLength, sAcKnock, sAcStage;
};

} // namespace jousimies::dsp
