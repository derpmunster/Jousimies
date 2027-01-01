/*
  ==============================================================================
    Jousimies - PerNoteVoice.h

    One playing note: Engine A DSP + all per-note expression state.

    Every voice is addressed by a host-independent 32-bit NOTE KEY:
      - MPE MIDI        : juce::MPENote::noteID
      - VST3            : Steinberg note id (Note Expression events)
      - FL Studio native: the voice handle FL passes to TriggerVoice()
    Per-note pitch, pressure, timbre, pan and volume are stored HERE, per
    voice, and are never mixed into a global value. There is no global pitch
    bend path in the engine at all: a host that bends one note can only ever
    reach that note's voice.
  ==============================================================================
*/
#pragma once

#include "Acoustic.h"
#include "AcousticReading.h"
#include "EngineA.h"
#include "Modulation.h"
#include "Voices.h"
#include "VoicesChoir.h"
#include "ChantRobot.h"

namespace jousimies::dsp
{

using NoteKey = int32_t;
constexpr NoteKey kInvalidNoteKey = -1;

/** Raw per-note expression values as delivered by the host. */
struct NoteExpression
{
    float pitchBendSemis = 0.0f;   // per-note bend, already in semitones (+/-48 range)
    float pressure       = 0.0f;   // 0..1 (MPE channel pressure, poly AT, VST3 NE pressure)
    float timbre         = 0.5f;   // 0..1, 0.5 = neutral (MPE CC74 "slide", VST3 NE brightness)
    float pan            = 0.0f;   // -1..1 (FL per-note pan, VST3 NE pan)
    float volume         = 1.0f;   // linear gain, 1 = unity (FL per-note volume, VST3 NE volume)
    int   colour         = -1;     // 0..15: the note's colour in FL Studio, or its MIDI channel (-1: nobody has said). It chooses the word where the words go by colour
    float lasts          = 0.0f;   // seconds the note will be held, where the host knows it when the note starts (0: it does not)
    bool  straight       = false;  // a fiddle that reads its notes does not slide into this one or fall off it (a phrase of Bowshots says so)
};

/** Global parameters that shape how per-note expression is applied. */
struct ExpressionParams
{
    float pressureToCutoffOct     = 2.0f;   // aftertouch -> filter cutoff (per-note)
    float pressureToVibratoCents  = 20.0f;  // aftertouch -> vibrato depth (per-note)
    float timbreToCutoffOct       = 1.5f;   // MPE Y / brightness -> cutoff (+/- this at extremes)
    float vibratoRateHz           = 5.0f;
    float baseVibratoCents        = 0.0f;
    float voiceSpread             = 0.3f;   // static stereo offset per voice (0..1)
    float masterTuneSemis         = 0.0f;   // fixed tuning offset (not a pitch bend)

    // Choir mode: delayed vibrato (starts after 300 ms, fades in), scaled by choir level.
    float choirVibratoCents       = 8.0f;
    float choirVibratoDelay       = 0.3f;
    float choirVibratoRateHz      = 4.5f;

    // The Strings panel's Vibrato: every player starts it a moment after the note, at their own
    // speed and depth, as a section does (the speed is the Vib Rate knob).
    float stringVibratoCents      = 0.0f;   // 0..40
};

/** Mod envelope + mod matrix routing. */
struct ModulationParams
{
    float modEnvAttack = 0.5f, modEnvDecay = 1.0f, modEnvSustain = 0.0f, modEnvRelease = 1.0f;
    float modEnvCurveA = 0.0f, modEnvCurveD = 0.0f, modEnvCurveR = 0.0f;
    ModMatrix matrix {};
};

/** Values shared by all voices for one control block. */
struct GlobalModState
{
    float lfo1 = 0.0f, lfo2 = 0.0f, modWheel = 0.0f;
    float choirAmount = 0.0f;   // 0..1 effective choir layer level (drives choir vibrato)
    // Intelligent strings: the mod wheel and the expression of every part (StringReader::kParts of each; a note that
    // is read has those of its colour, see NoteReading::part)
    const float* partWheel = nullptr;
    const float* partLevel = nullptr;
};

class PerNoteVoice
{
public:
    void prepare (float sampleRate, int index) noexcept
    {
        sr = sampleRate;
        voiceIndex = index;
        engine.prepare (sr, index);
        singers.prepare (sr, index);
        choir.prepare (sr, index);
        singersTone.prepare (sr);
        playersTone.prepare (sr);
        robot.prepare (sr);
        crying.prepare (sr, index);
        byCry = false;
        choirSings = byRobot = false;
        players.prepare (sr, index);
        playersEnv.prepare (sr);
        playersEnv.reset();
        playersOut = false;
        chantEnv.prepare (sr);
        chantEnv.reset();
        chantOut = false;
        settled = true;

        const float controlRate = sr / (float) kControlBlock;
        bendSmoother    .prepare (controlRate, 5.0f);
        pressureSmoother.prepare (controlRate, 15.0f);
        timbreSmoother  .prepare (controlRate, 15.0f);
        panSmoother     .prepare (controlRate, 20.0f);
        volumeSmoother  .prepare (controlRate, 10.0f);
        bowPressSmoother.prepare (controlRate, 8.0f);
        bowPlaceSmoother.prepare (controlRate, 15.0f);

        modEnv.prepare (controlRate);
        modEnv.reset();

        Random r (0x51A7u * (uint32_t) (index + 7));
        randomSeed.setSeed (0xC0FFEEu ^ (uint32_t) (index * 7919 + 1));
        choirVibRateJitter = 1.0f + r.nextBipolar() * 0.06f;
        vibratoRateJitter = 1.0f + r.nextBipolar() * 0.04f;
        spreadSide = ((index & 1) ? 1.0f : -1.0f) * (0.5f + 0.5f * r.nextUnipolar());
        vibratoPhase = r.nextUnipolar();
        stringVibDepth = 1.0f + r.nextBipolar() * 0.3f;
        stringVibDelay = 0.18f + 0.16f * r.nextUnipolar();
        stringVibRate  = 1.0f + r.nextBipolar() * 0.07f;
        key = kInvalidNoteKey;
        hasPending = false;
    }

    //==============================================================================
    /** Starts a note on this (idle or retriggered) voice. */
    void start (NoteKey newKey, int midiNote, float velocity01, const NoteExpression& expr, uint64_t age) noexcept
    {
        key        = newKey;
        note       = midiNote;
        velocity   = clampf (velocity01, 0.0f, 1.0f);
        expression = expr;
        startAge   = age;
        held       = true;
        hasPending = false;
        strikes    = -1.0f;
        share      = 1.0f;
        few        = false;
        leads = onlyPlays = false;
        handedOn   = false;
        bowTurned  = false;
        sungOn     = false;
        joining    = 1.0f;
        sinceUp    = 0.0f;
        besideNext = -1.0f;

        singers.start (! engine.isActive());
        choirFresh  = (! engine.isActive() && ! chantOut) || ! choirSings;
        choirStarts = true;                          // (who sings is settled in the first block)
        players.start (! engine.isActive() && ! playersOut);
        if (! engine.isActive() && ! playersOut && ! chantOut) { singersTone.rest(); playersTone.rest(); }
        if (! engine.isActive())
        {
            // Fresh voice: jump smoothers to the initial values so the note
            // begins exactly where the host asked (important for slide notes
            // that start already bent).
            bendSmoother.reset (expr.pitchBendSemis);
            pressureSmoother.reset (expr.pressure);
            timbreSmoother.reset (expr.timbre);
            panSmoother.reset (expr.pan);
            volumeSmoother.reset (expr.volume);
            vibratoPhase = 0.0f;
            choirVibPhase = randomSeed.nextUnipolar();
            stringVibPhase = choirVibPhase;
            bendAt = expr.pitchBendSemis;
            bendSpeed = 0.0f;
            moved = false;
        }
        moveTo = {};         // (a voice that goes straight on to its next note gets there smoothly)

        endsWithin  = -1.0f;
        bowFresh    = ! engine.isActive();
        settled     = false;
        noteSeconds = 0.0f;
        carriedOn = false;
        randomValue = randomSeed.nextBipolar();
        modEnv.noteOn();
        engine.startNote (velocity);
    }

    /** Voice stealing: fade this voice out over ~3 ms, then start the new note.
        The new key takes ownership immediately so expression updates for the
        new note are not lost during the fade. */
    void steal (NoteKey newKey, int midiNote, float velocity01, const NoteExpression& expr, uint64_t age) noexcept
    {
        engine.kill();
        playersEnv.kill();
        chantEnv.kill();
        key        = newKey;
        held       = true;
        startAge   = age;
        hasPending = true;
        pendingNote = midiNote;
        pendingVelocity = velocity01;
        expression = expr;
    }

    void release (float releaseVelocity01 = 0.5f) noexcept
    {
        held = false;
        if (hasPending)
        {
            // Released before the stolen voice finished fading: just drop it.
            hasPending = false;
            return;
        }
        // Note-off velocity / FL per-note release: 0.5 = as set, 0 = 1.4x longer, 1 = 0.7x.
        const float scale = std::exp2 ((0.5f - clampf (releaseVelocity01, 0.0f, 1.0f)) * 1.0f);
        releaseScale = scale;
        // (a bowed note that is read: for how long its key was down says what kind of note it was, see NoteReading::endsAfter)
        endsWithin = reading.reads && settled ? reading.endsAfter (noteSeconds, velocity, players.instrumentNow()) : -1.0f;
        engine.releaseNote (scale);
        modEnv.noteOff (scale);
    }

    void kill() noexcept     { held = false; hasPending = false; engine.kill(); playersEnv.kill(); chantEnv.kill(); }
    void hardReset() noexcept
    {
        held = false; hasPending = false;
        engine.hardReset(); singers.hardReset(); choir.hardReset(); robot.hardReset(); crying.stop(); players.hardReset();
        playersEnv.reset(); playersOut = false;
        chantEnv.reset(); chantOut = false;
        key = kInvalidNoteKey;
    }

    /** The players of this note can go on to another one now: they bow a held note, and have had a moment for it, and
        have not left it for longer than a slur takes (and have not gone on to a third one yet). */
    bool canHandOn() const noexcept
    {
        return engine.isActive() && ! hasPending && ! handedOn && settled && frill == 0
            && articulation == (int) AcousticArticulation::sustain && noteSeconds > 0.08f && (held || sinceUp < 0.06f);
    }

    /** This note has just started, and the players of another one go on to it (see AcousticNote::goOnFrom). That one
        is over: if its key is up it ends at once, otherwise as soon as it is let go.
        legato: they play legato (Legato), so the players behind go on with them.
        turns: the bow turns with the note, whatever else is the case (a note that is read, and only touches the one before).
        leans: below nothing for soloists. A desk leans into every note under the same bow, as its players do with
        their bows: this is the level the note sets out from, against that of the note before (1: no leaning at all).
        And a note of a desk that is held on beside the next one is a part of its own (kOwnPart). */
    void goOnFrom (PerNoteVoice& before, bool legato = false, float leans = -1.0f, bool turns = false) noexcept
    {
        const bool desk = leans >= 0.0f;
        const bool newBow = turns || before.note == note || velocity > before.velocity + 0.15f;
        const auto how = players.goOnFrom (before.players, newBow, legato);
        carriedOn = true;
        playersTone = before.playersTone;
        engine.goOnFrom (before.engine, how == AcousticNote::Joined::slurred ? (desk ? leans : 1.0f) : desk ? std::min (leans, 0.6f) : 0.6f);
        joining = 0.0f;
        before.handedOn = true;
        before.bowTurned = how == AcousticNote::Joined::turned;
        before.besideNext = desk ? 0.0f : -1.0f;
    }

    /** The one or two singers of this note can go on to another one now (see canHandOn). */
    bool canSingOn() const noexcept
    {
        return engine.isActive() && ! hasPending && ! sungOn && ! chantOut && choirSings && ! choirStarts && noteSeconds > 0.08f && (held || sinceUp < 0.06f);
    }

    /** This note has just started, and the singers of another one go on to it, on the same breath (see ChoirNote::goOnFrom). */
    void singOnFrom (PerNoteVoice& before) noexcept
    {
        choirStarts = false;
        choirSings  = true;
        choir.goOnFrom (before.choir, (float) (note - before.note));
        engine.goOnFrom (before.engine, 1.0f);
        singersTone = before.singersTone;
        joining = 0.0f;
        before.sungOn = true;
    }

    /** The same pitch is plucked, or struck with a short bow, again: a string cannot ring on from
        before while it is played anew. (Notes that began together stay together.) */
    void playedAgain (int midiNote) noexcept
    {
        if (playersOut && midiNote == note && noteSeconds > 0.025f && (isPlucked (articulation) || isShortStroke (articulation)))
            playersEnv.stopWithin (0.03f);
    }

    /** Intelligent strings (AcousticReading.h): what this note has been read as, told right after it was started. A note
        that is not read is told so too. */
    void read (const NoteReading& r) noexcept
    {
        if (r.reads && ! reading.reads) { bendAt = bendSmoother.get(); bendSpeed = 0.0f; }
        reading = r;
        arm.setSeed (r.seed);
        for (int k = 0; k < 4; ++k) armAt[k] = armTo[k] = 0.0f;
        armStays = 0.0f;
    }
    bool  isRead() const noexcept    { return reading.reads; }
    int   getPart() const noexcept   { return reading.part; }
    const NoteReading& getReading() const noexcept { return reading; }
    float heldFor() const noexcept   { return noteSeconds; }
    /** For how long its key stays down yet, where the host has said how long the note is (below nothing: nobody knows). */
    float staysFor() const noexcept  { return expression.lasts > 0.0f ? expression.lasts - noteSeconds : -1.0f; }
    /** Where its finger is now, as a key of the keyboard: with its bend and its slide, without any vibrato. */
    float soundsAt() const noexcept  { return playedAt; }
    /** The players of this note, which is read, can go on to another one of its colour now (see canHandOn; a slide into
        the note has long been finished by then). atOnce: however young it is (a grace note). */
    bool canLeadOn (bool atOnce = false) const noexcept
    {
        return reading.reads && engine.isActive() && ! hasPending && ! handedOn && settled
            && (frill == 0 || (frill == (int) AcousticFrill::scoop && noteSeconds > 0.3f))
            && articulation == (int) AcousticArticulation::sustain && (atOnce || noteSeconds > 0.08f) && (held || sinceUp < 0.06f);
    }
    /** The same pitch is played again in this note's colour (see playedAgain: other colours are other players, and
        their strings ring on). */
    void playedAgain (int midiNote, int part) noexcept { if (reading.reads && reading.part == part) playedAgain (midiNote); }
    /** A note that was plucked or bounced turns out to be the grace note of the next one, which takes its string over. */
    void stopsWithin (float seconds) noexcept { if (playersOut) playersEnv.stopWithin (seconds); }
    /** It sounds this pitch in that colour (a tremolo that is played note by note looks for the string it is on) .. */
    bool canBeBowedOn (int midiNote, int part) const noexcept
    {
        return reading.reads && reading.part == part && ! hasPending && note == midiNote && (engine.isActive() || playersOut);
    }
    /** .. and it does so on a string that was plucked, struck or shaken, and still rings: the next stroke can be played
        on it. (A bowed note that rings out is another matter: that one makes way.) */
    bool ringsOnItsString() const noexcept { return settled && hasItsString (articulation); }
    /** Its string is wanted by another note of its colour: it is gone within so many seconds, key or no key. */
    void makeWay (float seconds) noexcept
    {
        if (hasPending) return;
        if (held) release();
        endsWithin = seconds;
        if (playersOut) playersEnv.stopWithin (seconds);
    }

    /** What this note is to sing of a chant (Chants.h), told right after it was started: which word of the verse, all of it or one
        syllable; for how long the first note of its chord has been singing already, so that a chord speaks together; when the next
        word may be expected, and how much of their breath the singers have used (see ChantCall). */
    void callChant (const ChantCall& call) noexcept { chantCall = call; sungFrom = nullptr; }
    /** Its key has gone down, and who sings it is not settled yet (see JousimiesEngine::settleLines). */
    bool waitsForSingers() const noexcept { return choirStarts && ! hasPending && chantCall.chant > 0; }
    /** The people who sing this note can go on to another one, of that word. */
    bool canHandOver (const ChantCall& next) noexcept { return chantOut && ! hasPending && ! byRobot && ! byCry && choir.canHandOver (next, held); }
    bool reaches (int midiNote) const noexcept { return choir.reaches (midiNote); }
    /** It is known that its key stays down for a while yet. */
    bool holdsOn() const noexcept { return held && chantOut && ! byRobot && ! byCry && choir.holdsOn(); }
    /** The people of that note go on to this one, on the same breath and with the same mouths. That one is over. */
    void takeOver (PerNoteVoice& before) noexcept
    {
        chantCall.joins = chantCall.carries = true;
        chantCall.lefts = before.choir.leaves (chantCall.left);
        chantCall.place = before.chantCall.place;
        choir.takeOver (before.choir);
        singersTone = before.singersTone;
        before.chantOut = false;
        sungFrom = nullptr;
    }
    /** The word before goes over into this one, but its people sing another note, or are still busy with theirs: others come in, without a new start. */
    void joinIn (PerNoteVoice& before, int place) noexcept
    {
        before.choir.stepsBack();
        chantCall.joins = true;
        chantCall.place = place;
        sungFrom = &before;
    }
    int getPlace() const noexcept { return chantCall.place; }
    void takePlace (int place) noexcept { chantCall.place = place; }
    const ChantCall& getChantCall() const noexcept { return chantCall; }

    /** Another word begins: this note goes over into it, or sings its own to the end, but does not breathe in for the next one any more. */
    void nextWordComes (const ChantCall& next) noexcept
    {
        if (chantOut && ! hasPending && ! byCry && (byRobot ? robot.nextWordComes (held) : choir.nextWordComes (held, next))) chantEnv.stopWithin (0.03f);
    }
    /** This note is one that goes over into that word. */
    bool isBefore (const ChantCall& next) const noexcept { return chantOut && ! hasPending && ! byRobot && ! byCry && choir.isBefore (next); }

    /** A key that strikes (Hits.h): it goes on by itself for so many seconds, whatever the key does. And how loud it is among the notes of its chord. */
    void strike (float seconds, float level) noexcept { strikes = seconds; share = level; }
    /** A note of a hit that was struck together with another key: fewer play and sing it, as loud as all of them. */
    void shareChairs() noexcept { few = true; }
    /** Somebody cries out alone over a chord of the strings: the voice is on the note of the key, and the chord belongs to the strings. */
    void leadChord() noexcept   { leads = true; }
    void onlyPlay() noexcept    { onlyPlays = true; }
    bool playsByItself() const noexcept { return strikes > 0.0f && held && ! hasPending; }
    bool isCrying() const noexcept    { return chantOut && byCry && ! hasPending; }
    /** The key that struck it may strike again: this one goes on without a key. */
    void loseKey() noexcept { key = kInvalidNoteKey; }

    /** It is in the middle of a word, and no word is cut off. */
    bool isInAWord() const noexcept { return chantOut && ! hasPending && ! byCry && (byRobot ? robot.isInAWord() : choir.isInAWord()); }
    /** Its key belongs to another voice from now on: this one is let go, and goes on to the end of its word. */
    void leaveKey() noexcept
    {
        if (held) release();
        key = kInvalidNoteKey;
    }
    /** It is chanting, or about to; and how far it goes to meet the others of its chord (cents, see ChantChord). */
    bool isChanting() const noexcept        { return chantOut ? getSyllable() >= 0 : choirStarts && engine.isActive(); }
    void tuneTo (float cents) noexcept      { choir.tuneTo (cents); }
    /** The syllable of its chant that this note speaks now, or -1; and which word of the verse that is. */
    int getSyllable() const noexcept { return ! chantOut || byCry ? -1 : byRobot ? robot.syllableNow() : choir.syllableNow(); }
    int getTurn() const noexcept     { return chantCall.turn; }

    //==============================================================================
    // Per-note expression setters (called from MPE / VST3 / FL adapters).
    void setPitchBend (float semis) noexcept { expression.pitchBendSemis = semis; }
    void setPressure (float v) noexcept      { expression.pressure = clampf (v, 0.0f, 1.0f); }
    void setTimbre (float v) noexcept        { expression.timbre = clampf (v, 0.0f, 1.0f); }
    void setPan (float v) noexcept           { expression.pan = clampf (v, -1.0f, 1.0f); }
    void setVolume (float v) noexcept        { expression.volume = clampf (v, 0.0f, 4.0f); }

    /** Automation of a Bowshots phrase: what it adds to this note, beside anything the player, the host or the mod matrix does.
        All of it is handed over anew in every control block; a note that never gets any is worked out as if there were none. */
    struct Moves { ModDestValues mod {}; float timbre = 0.0f, pressure = 0.0f, levelDb = 0.0f, vibrato = 1.0f; };
    void setMoves (const Moves& to) noexcept { moveTo = to; if (! moved) { moveNow = to; moved = true; } }

    //==============================================================================
    bool     isActive() const noexcept    { return engine.isActive() || hasPending || playersOut || chantOut; }
    bool     isHeld() const noexcept      { return held; }
    bool     isReleasing() const noexcept { return ! held; }
    NoteKey  getKey() const noexcept      { return key; }
    int      getNote() const noexcept     { return hasPending ? pendingNote : note; }
    uint64_t getAge() const noexcept      { return startAge; }
    int      getColour() const noexcept   { return expression.colour; }
    float    getLevel() const noexcept    { return std::max (engine.getLevel(), std::max (playersOut ? playersEnv.getLevel() : 0.0f, chantOut ? chantEnv.getLevel() : 0.0f)); }
    const AdsrEnvelope& getAmpEnv() const noexcept    { return engine.getAmpEnv(); }
    const AdsrEnvelope& getFilterEnv() const noexcept { return engine.getFilterEnv(); }
    const AdsrEnvelope& getModEnv() const noexcept    { return modEnv; }

    /** Current pitch in fractional MIDI notes, without drift/detune (tests). */
    float getCurrentPitch() const noexcept { return (float) note + bendSmoother.get(); }
    float getDebugFrequency() const noexcept { return engine.getDebugFrequency(); }
    /** The note's players in the Acoustic engine (where their bows stand: for the window's picture and the tests). */
    const AcousticNote& getPlayers() const noexcept { return players; }

    //==============================================================================
    /** Renders n (<= kControlBlock) samples, adding the string body into
        outL / outR and (if not null) the bright choir source into choirL / choirR.
        With vp (the Voices engine) the note's singers go to choirL / choirR instead: vowelEnvSource
        and vowelEnvAmount are the note's own vowel envelope (see LayerParams).
        With ap (the Acoustic engine) the note's players go to their instrument's bus in ab, at
        acousticGain, and the string machine plays under them at classicGain (the Machine knob;
        both move during the 20 ms in which one engine hands over to the other).
        With vp alone, classicGain 0 says that nobody hears the string machine: it rests. */
    void render (const EngineAParams& p, const ExpressionParams& ep, const ModulationParams& mp,
                 const GlobalModState& g, float* outL, float* outR, float* choirL, float* choirR, int n,
                 const VoicesParams* vp = nullptr, int vowelEnvSource = 0, float vowelEnvAmount = 0.0f,
                 const AcousticParams* ap = nullptr, AcousticBus* ab = nullptr, StrokeBus* sb = nullptr, SectionBus* db = nullptr, float acousticGain = 0.0f, float classicGain = 1.0f,
                 ChoirBus* cb = nullptr) noexcept
    {
        if (ap == nullptr) playersOut = false;           // (the players have been sent home)
        if (vp == nullptr || choirL == nullptr) chantOut = false;      // (and so have the singers)
        if (hasPending && ! engine.isActive() && ! playersOut && ! chantOut)
        {
            hasPending = false;
            const NoteExpression e = expression;
            start (key, pendingNote, pendingVelocity, e, startAge);
        }

        if (! engine.isActive() && ! playersOut && ! chantOut)
            return;

        const float dt = (float) n / sr;
        noteSeconds += dt;
        if (strikes > 0.0f && held && noteSeconds >= strikes) release();
        if (! held) sinceUp += dt;
        else if (besideNext >= 0.0f) besideNext += dt;

        // ---- Per-note expression (control rate, smoothed) -----------------------
        float bend           = bendSmoother.process (expression.pitchBendSemis);
        float slides = 0.0f;                 // (a note that is read: how fast its bend moves, in semitones a second)
        if (reading.reads)
        {
            // A note that is read: its bend is a finger that slides along the string. A finger has weight, so it takes
            // a few hundredths of a second to get somewhere, and where it is thrown far it lands a shade past the place
            // and settles (a hundredth and a half of the way: 18 cents after an octave, nothing to speak of after a step).
            constexpr float kTurns = kTwoPi * 12.0f, kDamped = 0.8f;
            bendSpeed += (kTurns * kTurns * (expression.pitchBendSemis - bendAt) - 2.0f * kDamped * kTurns * bendSpeed) * dt;
            bendAt    += bendSpeed * dt;
            if (std::abs (bendAt - expression.pitchBendSemis) < 1.0e-4f && std::abs (bendSpeed) < 1.0e-3f) { bendAt = expression.pitchBendSemis; bendSpeed = 0.0f; }
            bend   = bendAt;
            slides = std::abs (bendSpeed);
        }
        float pressure = pressureSmoother.process (expression.pressure);
        float timbre   = timbreSmoother.process (expression.timbre);
        if (moved)   // (a step takes a hundredth of a second, so that it does not click)
        {
            const float go = 1.0f - std::exp (-dt / 0.01f);
            for (size_t i = 0; i < moveNow.mod.size(); ++i) moveNow.mod[i] += go * (moveTo.mod[i] - moveNow.mod[i]);
            moveNow.timbre   += go * (moveTo.timbre - moveNow.timbre);
            moveNow.pressure += go * (moveTo.pressure - moveNow.pressure);
            moveNow.levelDb  += go * (moveTo.levelDb - moveNow.levelDb);
            moveNow.vibrato  += go * (moveTo.vibrato - moveNow.vibrato);
            pressure = clampf (pressure + moveNow.pressure, 0.0f, 1.0f);
            timbre   = clampf (timbre + moveNow.timbre, 0.0f, 1.0f);
        }
        const float pan      = panSmoother.process (expression.pan);
        const float volume   = volumeSmoother.process (expression.volume);

        // ---- Mod sources for this voice -----------------------------------------
        modEnv.setParameters (mp.modEnvAttack, mp.modEnvDecay, mp.modEnvSustain, mp.modEnvRelease,
                              mp.modEnvCurveA, mp.modEnvCurveD, mp.modEnvCurveR);
        sources[(size_t) ModSource::none]     = 0.0f;
        sources[(size_t) ModSource::lfo1]     = g.lfo1;
        sources[(size_t) ModSource::lfo2]     = g.lfo2;
        sources[(size_t) ModSource::modEnv]   = modEnv.process();
        sources[(size_t) ModSource::velocity] = velocity;
        sources[(size_t) ModSource::pressure] = pressure;
        sources[(size_t) ModSource::timbre]   = (timbre - 0.5f) * 2.0f;
        sources[(size_t) ModSource::modWheel] = reading.reads && g.partWheel != nullptr ? g.partWheel[reading.part] : g.modWheel;
        sources[(size_t) ModSource::keyTrack] = clampf (((float) note - 60.0f) / 48.0f, -1.0f, 1.0f);
        sources[(size_t) ModSource::random]   = randomValue;
        sources[(size_t) ModSource::filterEnv] = engine.getFilterEnvLevel();
        sources[(size_t) ModSource::ampEnv]    = engine.getLevel();

        ModDestValues mod {};
        for (const auto& slot : mp.matrix)
            if (slot.source != ModSource::none && isPerVoiceDest (slot.dest))
                mod[(size_t) slot.dest] += sources[(size_t) slot.source] * slot.amount * modDestScale (slot.dest);
        if (moved)
            for (size_t i = 0; i < mod.size(); ++i) mod[i] += moveNow.mod[i];

        // ---- Vibrato: pressure-driven (per note) + delayed choir vibrato ----------
        vibratoPhase += ep.vibratoRateHz * vibratoRateJitter * dt;
        if (vibratoPhase >= 1.0f) vibratoPhase -= 1.0f;
        const float vibCents = ep.baseVibratoCents + pressure * ep.pressureToVibratoCents;
        float vibrato = std::sin (kTwoPi * vibratoPhase) * vibCents * 0.01f;

        if (ep.stringVibratoCents > 0.0f)
        {
            stringVibPhase += ep.vibratoRateHz * stringVibRate * dt;
            if (stringVibPhase >= 1.0f) stringVibPhase -= 1.0f;
            const float fadeIn = clampf ((noteSeconds - stringVibDelay) / 0.45f, 0.0f, 1.0f);
            vibrato += std::sin (kTwoPi * stringVibPhase) * ep.stringVibratoCents * stringVibDepth * fadeIn * fadeIn * 0.01f;
        }

        const bool sung = vp != nullptr && choirL != nullptr;
        float choirVibrato = 0.0f;   // the classic choir's: all of a note's saws together
        if (g.choirAmount > 0.0f && ! sung)
        {
            choirVibPhase += ep.choirVibratoRateHz * choirVibRateJitter * dt;
            if (choirVibPhase >= 1.0f) choirVibPhase -= 1.0f;
            const float fadeIn = clampf ((noteSeconds - ep.choirVibratoDelay) / 0.4f, 0.0f, 1.0f);
            choirVibrato = std::sin (kTwoPi * choirVibPhase) * ep.choirVibratoCents * g.choirAmount * fadeIn * 0.01f;
        }

        VoiceModulation m;
        m.pitchNote     = (float) note + ep.masterTuneSemis + bend + (vibrato + choirVibrato) + mod[(size_t) ModDest::pitch];
        exactPitch      = (float) note + ep.masterTuneSemis + bend + mod[(size_t) ModDest::pitch];
        // A note that is read, on the Acoustic engine: where its finger is put (its intonation), and the slide from the
        // note before it. While a finger slides the bow lets up; an up-bow has less weight; and the expression of its
        // colour is how loud the whole part plays.
        float readTo = 0.0f, readLevel = 1.0f;
        if (reading.reads && ap != nullptr)
        {
            const float slide = reading.glideAt (noteSeconds);
            float alive = reading.landsAt (noteSeconds);         // dB (a bow that lands is over the note's level at first)
            armIs[0] = armIs[1] = 0.0f;
            if (reading.moves > 0.0f)
            {
                const auto& moves = StringReader::kMoves;
                armStays -= dt;
                if (armStays <= 0.0f)
                {
                    armStays = moves.least + (moves.most - moves.least) * arm.nextUnipolar();
                    for (auto& to : armTo) to = arm.nextBipolar();
                }
                const float nearer = 1.0f - std::exp (-dt / moves.takes);
                for (int k = 0; k < 4; ++k) armAt[k] += nearer * (armTo[k] - armAt[k]);
                armIs[0] = moves.bow * reading.moves * armAt[0];
                armIs[1] = moves.position * reading.moves * armAt[1];
                alive   += moves.levelDb * reading.moves * armAt[2] + StringReader::kLeanDb * (reading.lean / StringReader::kLean) * reading.leanAt (noteSeconds);
            }
            alive    -= NoteReading::kFlickDipDb * reading.flickIn (noteSeconds);
            readTo    = slide + reading.cents * 0.01f + reading.flicksAt (noteSeconds);
            readLevel = reading.level * reading.evens * dbToGain (alive) * reading.glideLevel (noteSeconds) * (1.0f - 0.3f * clampf ((slides - 2.0f) * (1.0f / 20.0f), 0.0f, 1.0f))
                      * (g.partLevel != nullptr ? g.partLevel[reading.part] : 1.0f);
            if (ap->alive > 0.0f && ! carriedOn)
            {
                const float takes = std::min ({ kAliveLandsBy * p.ampAttack, kAliveLandsMost, reading.lasts > 0.0f ? 0.4f * reading.lasts : 1.0f });
                if (noteSeconds < takes) readLevel *= dbToGain (kAliveLandsFrom * ap->alive * (1.0f - noteSeconds / takes));
            }
            m.pitchNote += readTo;
            exactPitch  += readTo;
            playedAt = (float) note + bend + slide;
        }
        else playedAt = (float) note + bend;
        m.cutoffOctaves = pressure * ep.pressureToCutoffOct
                        + (timbre - 0.5f) * 2.0f * ep.timbreToCutoffOct
                        + mod[(size_t) ModDest::cutoff];
        added = mod;
        addedOctaves = m.cutoffOctaves;

        const float velGain = dbToGain (-24.0f * p.velocitySens * (1.0f - velocity - (reading.reads ? reading.louder : 0.0f)));
        const float modVol  = clampf (1.0f + mod[(size_t) ModDest::volume], 0.0f, 2.0f) * (moved && moveNow.levelDb != 0.0f ? dbToGain (moveNow.levelDb) : 1.0f);
        float gl, gr;
        // (Every voice has a place of its own between left and right. When the Acoustic engine holds a note, its desks on
        // the stage are that, and a soloist stands in one place, whichever note they play.)
        const int   asked = ap == nullptr ? articulation : reading.reads ? reading.stroke : ap->articulation;      // (how the note is to be played: as the panel says, or as it was read)
        const int   how   = settled || ap == nullptr ? articulation : asked;
        float aside = ap != nullptr && ! hasItsString (how) ? (1.0f - ap->stage) * (1.0f - ap->alone()) : 1.0f;
        if (vp != nullptr && vp->asChoir) aside *= vp->cries() || vp->sharesOneBreath() || (vp->chants && vp->robot) ? 0.0f : 1.0f - vp->stage;      // (the same for singers; the robot stands in the middle)
        // (The same people sing every word of a verse: the first note of a chord, and whoever sings a line alone, stands in the
        // middle, and the others stand at their sides, always in the same places.)
        constexpr float places[] = { 0.0f, -0.7f, 0.7f, -1.0f, 1.0f, -0.35f, 0.35f, -0.85f, 0.85f };
        const float side  = vp != nullptr && vp->chants && chantCall.chant > 0 ? places[(size_t) chantCall.place % std::size (places)] : spreadSide;
        equalPowerPan (pan + side * ep.voiceSpread * 0.35f * aside + mod[(size_t) ModDest::pan], gl, gr);
        m.gainL = gl * velGain * volume * modVol;
        m.gainR = gr * velGain * volume * modVol;
        if (share != 1.0f) { m.gainL *= share; m.gainR *= share; }
        if (readLevel != 1.0f) { m.gainL *= readLevel; m.gainR *= readLevel; }

        EngineAParams a = p;
        a.resonance   = clampf (p.resonance + mod[(size_t) ModDest::resonance], 0.0f, 0.95f);
        a.driftAmount = clampf (p.driftAmount + mod[(size_t) ModDest::drift], 0.0f, 1.0f);

        if (ap != nullptr && ab != nullptr && sb != nullptr && db != nullptr)
        {
            // The Acoustic engine: the note's players take the string machine's place. The string
            // voice keeps the note's envelopes, and sounds only as far as Machine lets it (or where
            // the classic choir needs its saws). Every player has their own vibrato, so the note's
            // pitch goes to them without any; Cutoff, the filter envelope, velocity and whatever is
            // routed to the cutoff say how bright the bow may get.
            float plainPitch = (float) note + ep.masterTuneSemis + bend + mod[(size_t) ModDest::pitch];
            if (reading.reads) plainPitch += readTo;
            const float cutoffNow  = a.cutoffHz * std::exp2 (a.keyTrack * (plainPitch - 60.0f) * (1.0f / 12.0f)
                                                             + engine.getFilterEnvLevel() * a.filterEnvOctaves
                                                             + velocity * a.velocityToCutoff * a.velocitySens
                                                             + m.cutoffOctaves);
            // (A low-pass is the bow itself. The other kinds of filter stand behind a bow that is as bright as it gets.)
            float brightHz = isLowpass (a.filterType) ? cutoffNow : 16000.0f;
            // With the string machine under them the players have to stay in the sound when Cutoff closes. The machine's filter
            // never closes below the note and comes up as it gets darker (see EngineA.h), while a bow that may not be bright at
            // all is hardly heard. So below its home Cutoff leaves them their lowest overtones, and they come up as well.
            // At home, and where players play alone, nothing of this happens.
            const float beside = sung ? 1.0f : clampf (classicGain * 8.0f, 0.0f, 1.0f);
            if (beside > 0.001f && a.cutoffHomeHz > 0.0f && isLowpass (a.filterType))
            {
                const float under = std::log2 (a.cutoffHomeHz / std::max (10.0f, a.cutoffHz)) - NoteFilter::kStill;
                const float in = clampf (under, 0.0f, 1.0f) * beside;
                if (in > 0.0f)
                {
                    const float least = kStaysHeard * in * midiNoteToHz (plainPitch);
                    brightHz = std::sqrt (brightHz * brightHz + least * least);
                    acousticGain *= dbToGain (in * kStaysLifted * clampf (under, 0.0f, 3.0f));
                }
            }
            // How long the note rings when the bow has left is its string's doing: Release is the
            // ring of an even string, and the players say how this note's compares (with a core
            // chosen a note high up its string rings shorter, the open bottom string and steel
            // longer, though never past four seconds unless Release itself is longer). Whatever
            // else sounds with the note ends with it.
            const float rings = players.ringTime();
            a.ampRelease = rings <= 1.0f ? a.ampRelease * rings : std::max (a.ampRelease, std::min (a.ampRelease * rings, 4.0f));
            a.ampRelease = std::max (a.ampRelease, players.fallTime());      // (a note that falls off takes the time it takes)
            if (handedOn && ! held && besideNext < kOwnPart) a.ampRelease = std::min (a.ampRelease, bowTurned && ap->alive > 0.0f ? kBowTurned : kHandedOn);      // (its players have gone on to the next)
            else if (endsWithin > 0.0f && ! held) a.ampRelease = endsWithin;                                          // (a note that is read, and was short: see release)
            // Soft starts: a soft key swells in, as a quiet note is bowed (acousticSwellsIn). The longer that takes
            // against the note's own Attack, the straighter the swell. Whatever sounds with the note swells with it.
            // Not for a note that starts itself: a short stroke, a pluck, a marcato and a fortepiano are their own start.
            float swellsIn = 0.0f;         // (how much of the note's start is a soft key's swell)
            const int frillAsked = reading.reads ? reading.frill : ap->frill;
            if (ap->softStarts > 0.0f && ! startsItself (how, settled ? frill : frillFor (how, frillAsked)))
            {
                const float longer = clampf (ap->softStarts, 0.0f, 1.0f) * acousticSwellsIn (velocity);
                if (longer > 0.0f)
                {
                    const float whole = a.ampAttack + longer;
                    swellsIn     = longer / whole;
                    a.ampCurveA += (AdsrEnvelope::kStraightAttack - a.ampCurveA) * swellsIn;
                    a.ampAttack  = whole;
                }
            }
            // A note that is read: its velocity says how long the bow takes to bring it in (Dynamics in AcousticReading.h),
            // on top of all that. A slow one comes in as a soft key does: in a straight line, the bow at its weight.
            if (reading.reads && reading.attack > 0.0f && ! startsItself (how, settled ? frill : frillFor (how, frillAsked)))
            {
                const float whole = a.ampAttack + reading.attack, share = reading.attack / whole;
                const float slow  = clampf (reading.attack * 10.0f, 0.0f, 1.0f);          // (all of that from a tenth of a second on)
                swellsIn     = std::max (swellsIn, share * slow);
                a.ampCurveA += (AdsrEnvelope::kStraightAttack - a.ampCurveA) * share * slow;
                // (and it begins low and grows into itself, as a string does that the bow has only just caught)
                a.ampCurveA += (AdsrEnvelope::kStraightAttack - 0.3f - a.ampCurveA) * reading.late;
                a.ampAttack  = whole;
            }
            const bool machinePlays = classicGain > 1.0e-4f || (choirL != nullptr && ! sung);
            if (machinePlays && engine.isActive())
            {
                // (the string machine under the players goes along with their ornament)
                const auto frilled = players.ornamentNow();
                VoiceModulation under = m;
                under.pitchNote += frilled.semis;
                under.gainL *= frilled.level;
                under.gainR *= frilled.level;
                float sl[kControlBlock] = {}, sr2[kControlBlock] = {};
                engine.render (a, under, sl, sr2, sung ? nullptr : choirL, sung ? nullptr : choirR, n);
                // (a note that goes on from another one starts at its full level: the machine under it fades in)
                for (int i = 0; i < n && joining < 1.0f; ++i) { joining = std::min (1.0f, joining + 1.0f / (0.01f * sr)); sl[i] *= joining; sr2[i] *= joining; }
                for (int i = 0; i < n; ++i) { outL[i] += sl[i] * classicGain; outR[i] += sr2[i] * classicGain; }
            }
            else engine.idle (a, n);

            if (sung && (engine.isActive() || chantOut))
            {
                const float envNow = vowelEnvSource == 1 ? engine.getFilterEnvLevel() : vowelEnvSource == 2 ? engine.getLevel()
                                   : vowelEnvSource == 3 ? sources[(size_t) ModSource::modEnv] : 0.0f;
                if (few) { VoicesParams less = *vp; less.singers = std::min (less.singers, 2); less.section = std::min (less.section, 2); less.cry.people = std::min (less.cry.people, CryNote::kFour); sing (less, a, m, vowelEnvAmount * envNow, choirL, choirR, cb, n); }
                else sing (*vp, a, m, vowelEnvAmount * envNow, choirL, choirR, cb, n);
            }
            // Bow Pressure and Bow Position of the mod matrix move this note's own bow (an arm has
            // weight: a step in the matrix takes it a hundredth of a second).
            const float pressBy = mod[(size_t) ModDest::bowPressure], placeBy = mod[(size_t) ModDest::bowPosition];
            if (bowFresh) { bowPressSmoother.reset (pressBy); bowPlaceSmoother.reset (placeBy); bowFresh = false; }
            AcousticParams own = *ap;
            if (few)                                         // (and none of them is more of a soloist for it)
            {
                const float alone = own.alone();
                own.players = std::min (own.players, 2); own.section = std::min (own.section, 4);
                if (own.players == 2) own.solo = 2.0f * alone;
            }
            own.swellsIn = engine.isSwellingIn() ? swellsIn : 0.0f;
            own.bow      = clampf (own.bow      + bowPressSmoother.process (pressBy), 0.0f, 1.0f);
            own.position = clampf (own.position + bowPlaceSmoother.process (placeBy), 0.0f, 1.0f);
            if (reading.reads)
            {
                // What the reading says of the bow and of the left hand (AcousticReading.h). A bend that is small and slow
                // is not a slide: the hand leans into the note, and its vibrato widens by up to a half (all of that at a
                // quarter tone, nothing of it from a tone and a half on, or when the bend moves faster than four semitones
                // a second).
                const float leant = std::abs (bendAt), leans = clampf (std::min (leant * 2.0f, 1.5f - leant), 0.0f, 1.0f) * clampf (1.0f - slides * 0.25f, 0.0f, 1.0f);
                // A held note is not held still: the arm finds another weight and another place on the string every third
                // of a second or so and walks there, and the bow leans from one of its ends to the other.
                // (while a finger slides the bow is light, and so is the tone; and no two catches of the string are alike)
                const float catches = reading.biteAt (noteSeconds);
                const float light   = 0.5f * (1.0f - reading.glideLevel (noteSeconds)) + 0.1f * clampf ((slides - 2.0f) * (1.0f / 20.0f), 0.0f, 1.0f);
                own.bow         = clampf (own.bow + reading.bow + reading.arc * reading.arcAt (noteSeconds) + reading.lean * reading.leanAt (noteSeconds) + armIs[0]
                                          + reading.biteBow * catches - light - NoteReading::kFlickLight * reading.flickIn (noteSeconds), 0.0f, 1.0f);
                own.position    = clampf (own.position + reading.position + armIs[1], 0.0f, 1.0f);
                own.rosin       = clampf (own.rosin * reading.rosin * (1.0f + reading.bite * catches + NoteReading::kFlickCatch * reading.flickCatch (noteSeconds)), 0.0f, 1.0f);
                own.frillAmount = reading.frillAmount;
                if (reading.length >= 0.0f) own.length = reading.length;
                own.vibAfter    = reading.vibDelay;
                own.vibGrows    = reading.vibGrows;
                // (and a finger that slides does not shake: the vibrato is back when it has arrived)
                own.vibDeep     = reading.vibDeep * (1.0f + 0.5f * leans) * clampf (1.25f - slides * 0.25f, 0.0f, 1.0f) * (1.0f - 0.7f * clampf (std::abs (reading.glideAt (noteSeconds)) * 2.0f, 0.0f, 1.0f));
                own.vibDeep    *= 1.0f + StringReader::kMoves.vibrato * reading.moves * armAt[3];
                if (moved) own.vibDeep *= moveNow.vibrato;
                own.vibratoRate *= reading.vibRate * (1.0f + 0.04f * reading.moves * armAt[3]);
                own.slideFrom   = reading.glideOwn ? reading.glideFrom : 0.0f;
                own.slideTakes  = reading.glideSeconds;
                own.begins      = reading.begins;
                own.vibUnder    = reading.vibUnder;
                own.tuned       = reading.tuned;
                own.persons     = reading.persons;
                own.person      = reading.person;
                own.settles     = reading.settles;
                own.turnTime    = reading.turnTime;
                own.turnDeep    = reading.turnDeep;
                own.bowLasts    = reading.bowLasts;
                own.apart       = reading.apart;
                own.bowGoes     = reading.bowGoes;
                if (ap->bowings != nullptr) own.bowing = ap->bowings + reading.part;      // (every colour turns its own bows)
            }

            // How the note is played is settled when it starts. A note that starts itself (a short
            // stroke, a marcato, a fortepiano, a pluck) has a volume envelope of its own, the same one without its
            // attack: the bow or the finger is the attack. Decay, sustain and release shape it as they
            // shape the string machine beneath it, but for a short stroke, which is finished once it
            // has begun: letting go of the key does not cut it, and a pluck, which rings for a moment
            // before a key can stop it (ringsAtLeast). The players may so be heard after the
            // string voice has ended, or be done while the key is still down.
            const bool isNew = ! settled;
            if (isNew) { articulation = asked; frill = frillFor (articulation, frillAsked); settled = true; }
            own.articulation = articulation;
            own.frill        = frill;
            float level = engine.getLevel();
            const bool byItself = startsItself (articulation, frill);
            if (byItself)
            {
                playersEnv.setParameters (a.ampAttack, a.ampDecay, a.ampSustain, a.ampRelease, a.ampCurveA, a.ampCurveD, a.ampCurveR);
                if (isNew) playersEnv.startAtPeak();
                // (A pluck that was read from a very short note has no key to stop it with: its string rings as long as it does.)
                const bool ringsOut = reading.reads && reading.rings && isPlucked (articulation);
                if (! held && ! ringsOut && ! playersEnv.isReleasing() && ! isShortStroke (articulation) && noteSeconds >= players.ringsAtLeast()) playersEnv.noteOff (releaseScale);
                for (int i = 0; i < n; ++i) playersEnv.process();
                level = playersEnv.getLevel();
            }
            // (home at the cutoff: a low-pass rests, and what plays goes straight to its bus)
            if (playersTone.setBlock (askOf (a, m, plainPitch, false), n))
            {
                AcousticBus boxes;
                StrokeBus strokes;
                SectionBus desks;
                players.render (own, plainPitch, level, brightHz, velocity, pressure, timbre, ! held,
                                m.gainL * acousticGain, m.gainR * acousticGain, boxes, strokes, desks, n);
                filterPlayers (boxes, strokes, desks, *ab, *sb, *db, n);
            }
            else players.render (own, plainPitch, level, brightHz, velocity, pressure, timbre, ! held,
                                 m.gainL * acousticGain, m.gainR * acousticGain, *ab, *sb, *db, n);
            playersOut = byItself && playersEnv.isActive() && ! players.isOver();
            // (nothing else plays in this note, and the players are done: it is over, key or no key)
            if ((byItself ? ! playersOut : players.isOver()) && ! machinePlays && ! sung) engine.hardReset();
            return;
        }

        if (! sung)
        {
            engine.render (a, m, outL, outR, choirL, choirR, n);
            return;
        }

        // The Voices engine: the string voice plays as ever (and keeps the envelopes), the note's
        // singers take the choir's place. Every singer has their own vibrato, so the note's pitch
        // goes to them without the choir's.
        if (sungOn && ! held) a.ampRelease = std::min (a.ampRelease, kHandedOn);        // (its singers have gone on to the next)
        if (! engine.isActive()) {}                                                      // (a chant goes on to its end when the key is up)
        else if (classicGain <= 0.0f) engine.idle (a, n);                                // (nobody would hear the strings: they rest)
        else if (joining < 1.0f)
        {
            // (a note that goes on from another one starts at its full level: the strings that play along fade in)
            float sl[kControlBlock] = {}, sr2[kControlBlock] = {};
            engine.render (a, m, sl, sr2, nullptr, nullptr, n);
            for (int i = 0; i < n; ++i) { joining = std::min (1.0f, joining + 1.0f / (0.01f * sr)); outL[i] += sl[i] * joining; outR[i] += sr2[i] * joining; }
        }
        else engine.render (a, m, outL, outR, nullptr, nullptr, n);
        const float envNow = vowelEnvSource == 1 ? engine.getFilterEnvLevel() : vowelEnvSource == 2 ? engine.getLevel()
                           : vowelEnvSource == 3 ? sources[(size_t) ModSource::modEnv] : 0.0f;
        sing (*vp, a, m, vowelEnvAmount * envNow, choirL, choirR, cb, n);
    }

    /** This voice's mod source values from its last render (for global destinations). */
    const ModSourceValues& getSourceValues() const noexcept { return sources; }

    /** What the mod matrix added to this voice in its last render, and how many octaves its cutoff stands from the
        knob (matrix, pressure, slide, envelope, key follow and velocity). For the window. */
    const ModDestValues& getAddedModulation() const noexcept { return added; }
    float getCutoffOctaves (const EngineAParams& p) const noexcept
    {
        return addedOctaves + p.keyTrack * ((float) note - 60.0f) * (1.0f / 12.0f)
             + engine.getFilterEnvLevel() * p.filterEnvOctaves + velocity * p.velocityToCutoff * p.velocitySens;
    }

private:
    /** The Voices engine: the note's singers, or the choir's. Who takes a note is settled when it starts. */
    void sing (const VoicesParams& vp, const EngineAParams& p, const VoiceModulation& m, float vowelEnv, float* outL, float* outR, ChoirBus* bus, int n) noexcept
    {
        if (! singersTone.setBlock (askOf (p, m, m.pitchNote, true), n)) { singDry (vp, p, m, vowelEnv, outL, outR, bus, n); return; }
        // Cutoff has left the place where the preset has it, or Type is not a low-pass: every note goes through a filter of its own.
        float l[kControlBlock] = {}, r[kControlBlock] = {};
        ChoirBus stage;
        singDry (vp, p, m, vowelEnv, l, r, bus != nullptr ? &stage : nullptr, n);
        singersTone.process (0, l, r, nullptr, nullptr, n);
        for (int i = 0; i < n; ++i) { outL[i] += l[i]; outR[i] += r[i]; }
        if (bus == nullptr) return;
        static_assert (ChoirBus::kPlaces == NoteFilter::kLanes && 1 + ChoirBus::kParts * ChoirBus::kRisers <= NoteFilter::kRowsMost);
        for (int part = 0; part < ChoirBus::kParts; ++part)
            for (int riser = 0; riser < ChoirBus::kRisers; ++riser)
            {
                if (! stage.used[part][riser]) continue;
                float* x = stage.x[part][riser];
                singersTone.process (1 + part * ChoirBus::kRisers + riser, x, n);
                float* to = bus->open (part, riser);
                for (int i = 0; i < n * ChoirBus::kPlaces; ++i) to[i] += x[i];
            }
    }

    /** What the filter of a note is asked for. ofSingers: with the place where the preset has Cutoff (the players of the Acoustic
        engine follow Cutoff with their bows). */
    NoteFilter::Ask askOf (const EngineAParams& p, const VoiceModulation& m, float pitch, bool ofSingers) const noexcept
    {
        NoteFilter::Ask ask;
        ask.type      = p.filterType;
        ask.cutoffHz  = p.cutoffHz;
        ask.homeHz    = ofSingers ? p.cutoffHomeHz : 0.0f;
        ask.resonance = p.resonance;
        ask.octaves   = m.cutoffOctaves + p.keyTrack * (pitch - 60.0f) * (1.0f / 12.0f);
        ask.envelope  = engine.getFilterEnvLevel();
        ask.envelopeOctaves = p.filterEnvOctaves;
        ask.velocity  = velocity;
        ask.velocityOctaves = p.velocityToCutoff * p.velocitySens;
        ask.noteHz    = midiNoteToHz (pitch);
        return ask;
    }

    /** The players of one note, through its filter, to where everybody plays. */
    void filterPlayers (AcousticBus& a, StrokeBus& s, SectionBus& d, AcousticBus& toA, StrokeBus& toS, SectionBus& toD, int n) noexcept
    {
        const auto add = [n] (const float* from, float* to) { for (int i = 0; i < n; ++i) to[i] += from[i]; };
        for (int f = 0; f < AcousticBus::kFamilies; ++f)
        {
            if (a.used[f])
            {
                playersTone.process (f, a.l[f], a.r[f], a.overL[f], a.overR[f], n);
                toA.open (f);
                add (a.l[f], toA.l[f]);  add (a.r[f], toA.r[f]);  add (a.overL[f], toA.overL[f]);  add (a.overR[f], toA.overR[f]);
            }
            if (s.used[f])
            {
                playersTone.process (4 + f, s.l[f], s.r[f], s.airL[f], s.airR[f], n);
                toS.open (f);
                add (s.l[f], toS.l[f]);  add (s.r[f], toS.r[f]);  add (s.airL[f], toS.airL[f]);  add (s.airR[f], toS.airR[f]);
            }
            if (d.used[f])
            {
                playersTone.process (8 + f, d.x[f][0], n);
                toD.open (f);
                for (int i = 0; i < n; ++i) for (int k = 0; k < SectionBus::kDesks; ++k) toD.x[f][i][k] += d.x[f][i][k];
            }
        }
    }

    void singDry (const VoicesParams& vp, const EngineAParams& p, const VoiceModulation& m, float vowelEnv, float* outL, float* outR, ChoirBus* bus, int n) noexcept
    {
        if (choirStarts)
        {
            choirStarts = false;
            const bool wasRobot = byRobot;
            choirSings  = bus != nullptr && vp.asChoir;
            chantOut    = choirSings && vp.chants && chantCall.chant > 0;
            chants      = chantOut;
            byRobot     = chants && vp.robot;
            byCry     = vp.cries() && bus != nullptr;
            if (byCry)
            {
                choirSings = chants = true;
                chantOut = ! onlyPlays;
                if (chantOut) crying.start (vp.cry, exactPitch, velocity);
                cryOn = exactPitch;
            }
            if (choirSings && ! byCry)
            {
                ChantCall call = chantCall;
                if (! chants) call.chant = 0;
                call.length = isHeldVowel (call.chant) ? 1.0f : vp.chantLength;
                call.beat = vp.chantBeat;
                call.force = velocity;
                call.singer = vp.voiceType;
                if (byRobot) robot.start (choirFresh || ! wasRobot, call);
                else if (call.carries) choir.carryOnWith (call);
                else         choir.start (choirFresh || wasRobot, call);
                if (chants && ! byRobot && sungFrom != nullptr) choir.carryOn (sungFrom->choir, (float) (sungFrom->note - note));
                sungFrom = nullptr;
            }
            if (chants) { chantEnv.setParameters (p.ampAttack, p.ampDecay, p.ampSustain, p.ampRelease, p.ampCurveA, p.ampCurveD, p.ampCurveR); chantEnv.startAtPeak(); }
        }
        if (chants)
        {
            // A chant has a volume envelope of its own, the same one without its attack: the consonant is the attack.
            // Decay and sustain shape it. The key does not cut it, and does not hold it either: it is over when its last
            // sound has been spoken. (Only with Length at its top does the last vowel wait for the key.)
            if (! chantOut || bus == nullptr) return;
            chantEnv.setParameters (p.ampAttack, p.ampDecay, p.ampSustain, p.ampRelease, p.ampCurveA, p.ampCurveD, p.ampCurveR);
            if (byCry)
            {
                // (they hold the note as long as the key is down)
                if (! held) crying.letGo();
                for (int i = 0; i < n; ++i) chantEnv.process();
                const float loud = chantEnv.getLevel() * (leads ? 1.0f / share : 1.0f);
                crying.render (exactPitch - cryOn, loud * m.gainL, loud * m.gainR, outL, outR, n);
                chantOut = chantEnv.isActive() && ! crying.finished();
                return;
            }
            if (! held) { if (byRobot) robot.keyIsUp(); else choir.keyIsUp(); }
            for (int i = 0; i < n; ++i) chantEnv.process();
            if (byRobot) robot.render (vp, exactPitch, chantEnv.getLevel(), velocity, m.cutoffOctaves, m.gainL, m.gainR, outL, outR, *bus, n);
            else         choir.render (vp, m.pitchNote, chantEnv.getLevel(), velocity, 0.0f, m.cutoffOctaves, false, m.gainL, m.gainR, outL, outR, *bus, n);
            chantOut = chantEnv.isActive() && ! (byRobot ? robot.isOver() : choir.isOver());
        }
        else if (choirSings && bus != nullptr) choir.render (vp, m.pitchNote, engine.getLevel(), velocity, vowelEnv, m.cutoffOctaves, ! held, m.gainL, m.gainR, outL, outR, *bus, n);
        else                              singers.render (vp, m.pitchNote, engine.getLevel(), velocity, vowelEnv, m.gainL, m.gainR, outL, outR, n);
    }

    EngineAVoice engine;
    VoicesNote singers;
    ChoirNote choir;
    CryNote crying;                // who cries out in place of the choir (Cries.h)
    bool  byCry = false;
    bool  few = false, leads = false, onlyPlays = false;     // (see shareChairs and leadChord)
    float cryOn = 60.0f, strikes = -1.0f, share = 1.0f;      // the note that began with; and see strike
    RobotNote robot;                   // speaks a chant in place of the choir
    bool  choirSings = false, choirStarts = true, choirFresh = true;     // (see sing)
    AdsrEnvelope chantEnv;             // the volume of a note that chants (Chants.h), see sing
    bool  chants = false, chantOut = false, byRobot = false;             // it is one; it is still to be heard, whatever the key does; a machine speaks it
    float exactPitch = 60.0f;          // the note as it is played, without any vibrato
    ChantCall chantCall;               // see callChant
    const PerNoteVoice* sungFrom = nullptr;
    AcousticNote players;
    NoteFilter singersTone, playersTone;     // Cutoff and Type for whoever has no filter of their own
    AdsrEnvelope playersEnv;           // the volume of a note that starts itself (see render)
    int   articulation = 0, frill = 0; // AcousticArticulation and AcousticFrill of this note
    bool  settled = true;              // false until the first block of a note has settled how it is played
    bool  playersOut = false;          // such a note is still sounding, whatever the string voice does
    // One line of a soloist: how long a note whose players have gone on takes to end (seconds), whether they have,
    // how far the string machine under a note that goes on from another has faded in, and how long the key has been up
    // Players over the string machine, with Cutoff below its home: how many of their overtones they always keep, and how many
    // dB an octave they come up, over three octaves (measured on the factory's eighteen such sounds, docs/V13_FILTER_NOTES.md).
    static constexpr float kStaysHeard = 1.2f, kStaysLifted = 0.5f;
    static constexpr float kHandedOn = 0.045f;
    static constexpr float kBowTurned = 0.01f;      // (alive, and the bow turned: it stops before it turns, see AcousticNote::kAliveTurn)
    bool  bowTurned = false, handedOn = false, sungOn = false;
    float joining = 1.0f, sinceUp = 0.0f;
    // A desk that plays legato: for how long this note has been held beside the one its players went on to (-1: they did not,
    // or they are soloists). Held on for longer than kOwnPart it is a part of its own, a held note under a tune, and ends
    // with its own Release.
    static constexpr float kOwnPart = 0.3f;
    float besideNext = -1.0f;
    float releaseScale = 1.0f;
    // Intelligent strings: what the note was read as; in how many seconds it is to be gone once its key is up (below
    // nothing: as Release says); where the finger that follows its bend is, and how fast it moves (semitones, and
    // semitones a second); and where it plays now (see soundsAt).
    NoteReading reading;
    float endsWithin = -1.0f, bendAt = 0.0f, bendSpeed = 0.0f, playedAt = 60.0f;
    Random arm { 1u };          // a read note: where the arm wanders while it is held (its seed comes with the reading)
    float armAt[4] = {}, armTo[4] = {}, armIs[2] = {}, armStays = 0.0f;
    float sr = 48000.0f;
    int voiceIndex = 0;

    NoteKey key = kInvalidNoteKey;
    int note = 60;
    float velocity = 1.0f;
    bool held = false;
    uint64_t startAge = 0;

    bool hasPending = false;
    int pendingNote = 60;
    float pendingVelocity = 1.0f;

    NoteExpression expression;
    Moves moveTo, moveNow;               // Bowshots automation
    bool  moved = false;
    OnePoleSmoother bendSmoother, pressureSmoother, timbreSmoother, panSmoother, volumeSmoother;
    OnePoleSmoother bowPressSmoother, bowPlaceSmoother;   // what the mod matrix does to this note's bow
    bool bowFresh = true;

    float vibratoPhase = 0.0f, vibratoRateJitter = 1.0f, spreadSide = 0.0f;
    float stringVibDepth = 1.0f, stringVibDelay = 0.25f, stringVibRate = 1.0f, stringVibPhase = 0.0f;
    float choirVibPhase = 0.0f, choirVibRateJitter = 1.0f;
    bool  carriedOn = false;       // the note went on from another one (goOnFrom)
    // Alive: a recorded bow does not jump onto the string, it lands: from kAliveLandsFrom dB down, over so many times the
    // Attack of the sound (kAliveLandsBy) and kAliveLandsMost seconds at most, short strokes too. Fitted to the detached
    // notes of a recorded quartet (tools/bench/scores/players/startsort.py).
    static constexpr float kAliveLandsBy = 3.3f, kAliveLandsMost = 0.12f, kAliveLandsFrom = -10.0f;
    float noteSeconds = 0.0f, randomValue = 0.0f;
    AdsrEnvelope modEnv;
    Random randomSeed;
    ModSourceValues sources {};
    ModDestValues added {};            // see getAddedModulation()
    float addedOctaves = 0.0f;
};

} // namespace jousimies::dsp
