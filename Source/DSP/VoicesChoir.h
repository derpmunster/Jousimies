/*
  ==============================================================================
    Jousimies - VoicesChoir.h

    THE CHOIR of the Voices engine: people who stand next to each other.

    The singers of Voices.h are close to one microphone. All notes share the same
    four places, whatever is breath or shine sits in the middle, and a note has six
    singers at the most. That is a small group in one spot. A choir is not:

      - it has four kinds of voices, each with a throat and folds of its own, and
        a chord is sung by all four of them,
      - no two people agree, and nobody agrees with themselves for long: a sung
        pitch is never at rest, not even between two swings of its vibrato,
      - everybody stands somewhere. The two ears get next to nothing in common
        from a row of people in a hall, least of all the breath and the shine.

    So there are three things here:

      ChoirNote: the singers of one note, those in front (Singers) and up to
          sixteen more behind them (Section). All of them are whole people: folds,
          breath, a throat of five formants, a nose, a mouth that opens on its own,
          a consonant spoken in their own time. Four sing in one go, one to every
          lane of the processor, which is why there can be so many.
      ChoirBus: what they send to the stage: four kinds of voices, two rows of
          each, four places in a row.
      ChoirStage: the places. Two microphones in front of the choir, and what the
          walls and the ceiling send back. Stage takes the singers in front from
          close by to their places. Whoever stands behind them is always heard
          from there.

    The nose is a second way out for the voice. With the lips shut (M, humming) or
    the tongue up (N) it is the only one: then the mouth is a dead end that takes a
    gap out of the voice, near 1,000 Hz for the lips and higher for the tongue. As
    the mouth opens the gap wanders down and closes, and the vowel is there without
    a seam.

    A note can also be a short Latin chant (Chants.h). Then every singer goes through
    its sounds on a clock of their own, and the group meets on the vowels.

    No samples, no wavetables: pulses, noise and resonators only.
  ==============================================================================
*/
#pragma once

#include "Chants.h"
#include "ChantTrims.h"
#include "Four.h"
#include "StagePlaces.h"
#include "Voices.h"
#include <array>
#include <vector>

namespace jousimies::dsp
{

/** What the singers of all notes send to the stage in one control block. */
struct ChoirBus
{
    static constexpr int kParts = 4, kRisers = 2, kPlaces = 4;      // 0 basses, 1 tenors, 2 altos, 3 sopranos; the row in front, the row behind

    void begin() noexcept { for (auto& part : used) for (auto& u : part) u = false; }

    /** One row of a part: kPlaces numbers for every sample. Empty the first time a note asks for it in a block. */
    float* open (int part, int riser) noexcept
    {
        float* row = x[part][riser];
        if (! used[part][riser]) std::fill (row, row + kControlBlock * kPlaces, 0.0f);
        used[part][riser] = true;
        return row;
    }

    float x[kParts][kRisers][kControlBlock * kPlaces];
    bool  used[kParts][kRisers] = {};
};

/** The five formants of a vowel, and how wide they are. */
struct ChoirThroat { float hz[5], bw[5]; };

/** Four kinds of voices, ten vowels each. A, E, I, O and U are where recorded singers have them: the middle of twenty
    soloists and of the sixteen singers of a choir, found by fitting this very voice to the level of every overtone of
    some two thousand sung notes (the recordings themselves are nowhere in here). The other vowels lie between those
    five as they do in speech. */
inline constexpr ChoirThroat kChoirThroats[ChoirBus::kParts][kNumVowels] = {
    {   // basses
        { {  550, 1040, 2575, 3050, 3465 }, { 215, 345, 150, 180, 150 } },    // A
        { {  395, 1815, 2635, 3215, 3635 }, { 130, 235, 220, 260, 195 } },    // E
        { {  270, 1895, 2670, 3215, 3625 }, { 115, 245, 175, 195, 180 } },    // I
        { {  380,  790, 2520, 2935, 3310 }, { 195, 310, 150, 180, 150 } },    // O
        { {  315,  685, 2400, 2825, 3185 }, { 225, 345, 150, 165, 155 } },    // U
        { {  540, 1470, 2480, 3055, 3480 }, { 170, 190, 200, 220, 210 } },    // AE
        { {  355, 1350, 2155, 2980, 3450 }, { 130, 175, 190, 220, 210 } },    // OE
        { {  245, 1580, 2060, 2930, 3425 }, { 105, 205, 180, 210, 210 } },    // Y
        { {  415, 1180, 1625, 2950, 3425 }, { 140, 155, 180, 220, 210 } },    // ER
        { {  250, 1050, 2400, 2900, 3300 }, {  90, 200, 220, 230, 230 } },    // MM: the mouth behind shut lips
    },
    {   // tenors
        { {  650, 1090, 2815, 3230, 3645 }, { 225, 235, 150, 170, 170 } },
        { {  430, 1895, 2785, 3370, 4020 }, { 155, 245, 230, 255, 195 } },
        { {  265, 2050, 2805, 3320, 3795 }, { 105, 265, 205, 185, 190 } },
        { {  405,  875, 2705, 3190, 3595 }, { 265, 250, 165, 190, 155 } },
        { {  340,  700, 2625, 3070, 3465 }, { 280, 340, 150, 170, 175 } },
        { {  610, 1555, 2625, 3240, 3690 }, { 170, 200, 200, 220, 210 } },
        { {  400, 1430, 2285, 3160, 3660 }, { 130, 185, 190, 220, 210 } },
        { {  275, 1675, 2185, 3110, 3630 }, { 105, 220, 180, 210, 210 } },
        { {  470, 1250, 1725, 3130, 3630 }, { 140, 165, 180, 220, 210 } },
        { {  260, 1100, 2550, 3100, 3500 }, {  90, 200, 220, 230, 230 } },
    },
    {   // altos
        { {  670, 1150, 3055, 3580, 4040 }, { 240, 195, 155, 180, 175 } },
        { {  395, 1880, 2960, 3650, 4185 }, { 115, 245, 230, 215, 190 } },
        { {  270, 2200, 3070, 3795, 4280 }, { 190, 285, 215, 190, 245 } },
        { {  385,  835, 3075, 3665, 4130 }, { 110, 135, 180, 165, 195 } },
        { {  330,  720, 2920, 3635, 4100 }, {  90, 135, 195, 170, 180 } },
        { {  600, 1620, 2875, 3545, 4040 }, { 170, 210, 200, 220, 210 } },
        { {  390, 1485, 2505, 3460, 4005 }, { 130, 195, 190, 220, 210 } },
        { {  270, 1740, 2395, 3405, 3975 }, { 105, 225, 180, 210, 210 } },
        { {  460, 1300, 1890, 3425, 3975 }, { 140, 170, 180, 220, 210 } },
        { {  280, 1200, 2800, 3500, 4000 }, {  90, 200, 220, 230, 230 } },
    },
    {   // sopranos
        { {  735, 1295, 3190, 3970, 4480 }, { 245, 170, 180, 165, 175 } },
        { {  405, 2030, 3005, 3825, 4340 }, { 115, 265, 235, 190, 195 } },
        { {  295, 2375, 3295, 4090, 4615 }, { 115, 310, 260, 170, 245 } },
        { {  480, 1000, 3230, 3830, 4320 }, { 210, 130, 185, 160, 180 } },
        { {  360,  790, 3195, 3980, 4490 }, { 100, 135, 195, 170, 180 } },
        { {  640, 1770, 3065, 3780, 4305 }, { 180, 230, 200, 220, 210 } },
        { {  420, 1625, 2670, 3685, 4270 }, { 130, 210, 190, 220, 210 } },
        { {  290, 1905, 2550, 3630, 4235 }, { 105, 250, 180, 210, 210 } },
        { {  490, 1425, 2015, 3650, 4235 }, { 140, 185, 180, 220, 210 } },
        { {  290, 1250, 2950, 3700, 4300 }, {  90, 200, 220, 230, 230 } },
    },
};

//==============================================================================
/** The singers of one note, in rows of four. */
class ChoirNote
{
public:
    static constexpr int kFour = Four::kSize, kMaxFront = VoicesNote::kMaxSingers, kMaxBehind = 16;
    static constexpr int kRows = 6, kFormants = 5;
    static_assert (kFour == ChoirBus::kPlaces && kRows * kFour >= kMaxFront + kMaxBehind);

    void prepare (float sampleRate, int index) noexcept
    {
        sr = sampleRate;
        dice.setSeed (0x9B05688Cu ^ (0x1F83D9ABu * (uint32_t) (index + 1)));
        (void) whiteNoise();
        loudness = std::sqrt (sr / 48000.0f);       // (white noise is spread over everything up to half the sample rate: this keeps the breath the same at any rate)
        learn ((float) kControlBlock / sr);
        for (int r = 0; r < kRows; ++r)
            for (int i = 0; i < kFour; ++i)
            {
                // The person in this place: no two throats have the same shape.
                auto& q = rows[(size_t) r];
                Random person ((0x9E3779B9u * (uint32_t) (index * kRows * kFour + r * kFour + i + 1) ^ 0xB5297A4Du) | 1u);
                q.throat[i] = person.nextBipolar();
                q.kind[i]   = person.nextBipolar();
                for (int f = 0; f < kFormants; ++f)
                {
                    q.formantOff[f][i] = person.nextBipolar();
                    q.widthOff[f][i]   = person.nextBipolar();
                }
            }
        hardReset();
    }

    void hardReset() noexcept
    {
        for (auto& q : rows) q.clear();
        block = live = turn = 0;
        crowd = 0.0f;
        wasLevel = 0.0f;
        joined = false;
        gone = false;
        chanting = false;
    }

    /** A note starts. fresh = nothing of the last one is still to be heard. call: what it is to chant, if anything. */
    void start (bool fresh, const ChantCall& call = {}) noexcept
    {
        if (fresh) hardReset();
        for (int r = 0; r < kRows; ++r)
        {
            auto& q = rows[(size_t) r];
            // Four people who are never on the same pitch: they stand apart by steps, and who has which is drawn.
            constexpr float kSteps[kFour] = { -1.2f, 0.4f, 1.2f, -0.4f };
            const int from = (int) (dice.nextU32() >> 30);
            float mean = 0.0f;
            for (int i = 0; i < kFour; ++i)
            {
                if (fresh)
                {
                    q.phase[i] = dice.nextUnipolar();
                    q.vib[i]   = dice.nextUnipolar();
                    q.slowTo[i]  = dice.nextBipolar();
                    q.quickTo[i] = dice.nextBipolar();
                    q.loudTo[i]  = dice.nextBipolar();
                    q.slow1[i] = q.slow2[i] = 0.5f * q.slowTo[i];
                    q.quick1[i] = q.quick2[i] = 0.5f * q.quickTo[i];
                    q.loud1[i] = q.loud2[i] = 0.5f * q.loudTo[i];
                }
                q.slowLeft[i]  = 40 + (int) (900.0f * dice.nextUnipolar());
                q.quickLeft[i] = 4 + (int) (120.0f * dice.nextUnipolar());
                q.tune[i]  = kSteps[(from + i) & 3] + 0.35f * dice.nextBipolar();
                q.rate[i]  = dice.nextUnipolar();
                q.depth[i] = dice.nextUnipolar();
                q.delay[i] = dice.nextUnipolar();
                q.entry[i] = r == 0 && i == 0 ? 0.0f : dice.nextUnipolar();      // (somebody is always on time)
                q.scoop[i] = 0.25f + 0.75f * dice.nextBipolar();              // (more often from below)
                q.own[i]   = dice.nextBipolar();
                q.open[i]  = dice.nextBipolar();
                q.swing[i] = dice.nextBipolar();
                q.lets[i]  = dice.nextBipolar();
                mean += 0.25f * q.tune[i];
            }
            for (auto& t : q.tune) t -= mean;            // (every four are in tune as a whole)
            for (int i = 0; i < kFour; ++i) q.gather[i] = q.settle[i] = q.puffed[i] = 1.0f;
            for (int i = 0; i < kFour; ++i) q.burst[i] = q.burstTo[i] = q.hissing[i] = 0.0f;
        }
        seconds = 0.0f;
        block = 0;
        joined = false;
        gone = false;
        glide = 0.0f;
        releasedAt = 0.0f;
        talking = false;
        chanting = call.chant > 0;
        if (chanting) learnBy (call, fresh);
    }

    /** A chant that is over sings no more, whatever the key does. */
    bool isOver() const noexcept      { return chanting && (spent || clock > plan.over() + kLateChant); }
    /** The key is up: a last syllable that lasted as long as it did may end now. */
    void keyIsUp() noexcept
    {
        if (! chanting || ! plan.holds()) return;
        plan.letGo (clock);
        for (auto& q : rows) for (auto& next : q.next) next = 0.0f;       // (they look again when to go on)
    }
    /** The syllable that is spoken now, or -1. */
    int syllableNow() const noexcept  { return chanting ? plan.syllableAt (clock) : -1; }

    /** One singer, or two: the note that follows another one is the next one on the same breath. The same people go
        on to it: nothing starts anew but the pitch. */
    void goOnFrom (ChoirNote& before, float semitonesAway) noexcept
    {
        rows = before.rows;
        live = before.live;
        crowd = before.crowd;
        left = before.left;
        right = before.right;
        pitchSlow = before.pitchSlow;
        letGo = before.letGo;
        wasLevel = before.wasLevel;
        bright = before.bright;
        for (auto& q : rows) for (int i = 0; i < kFour; ++i) q.burst[i] = q.burstTo[i] = q.hissing[i] = 0.0f;
        glide = semitonesAway;
        seconds = releasedAt = 0.0f;
        block = 0;
        joined = true;
        gone = talking = chanting = false;
        before.gone = true;
    }

    /** Adds n (<= kControlBlock) samples: whoever is close by to outL / outR, everybody else to their place on the bus.
        pitchIn: fractional MIDI note with bend but without choir vibrato (each singer has their own).
        level: the note's volume envelope now (the ramp from the last call is made here); released: its key is up.
        vowelEnv: how far the note's own vowel envelope moves the vowel (already times its amount).
        brighter: what the matrix, the pressure and the brightness of the note add to its cutoff, in octaves: whoever is
        to sound brighter sings louder. */
    void render (const VoicesParams& p, float pitchIn, float level, float velocity01, float vowelEnv, float brighter, bool released,
                 float gainL, float gainR, float* outL, float* outR, ChoirBus& bus, int n) noexcept
    {
        if (gone) return;
        const float dt = (float) n / sr;
        if (dt != controlDt) learn (dt);
        const bool first = block == 0;
        seconds += dt;
        clock += dt;

        // ---- Who sings -------------------------------------------------------------------
        const int front  = std::clamp (std::min (p.singers, p.quality <= 0 ? 3 : p.quality == 1 ? 4 : kMaxFront), 1, kMaxFront);
        const int most   = p.quality <= 0 ? kMaxBehind / 2 : kMaxBehind;
        const int behind = std::clamp (std::min ({ p.section, most, kChoir / std::max (1, p.notes) }), 0, kMaxBehind);
        const int count  = front + behind, rowsNow = (std::max (live, count) + kFour - 1) / kFour;
        const float loose  = clampf (p.human, 0.0f, 1.0f) * 2.0f;                 // 1 at the usual 50 %
        bright = first && ! joined ? brighter : bright + (brighter - bright) * gains;
        if (first && chanting)
        {
            if (anew) beginEvenly (count);
            spoken = asLoudAsAll (pitchIn);
        }
        // (the first syllable of a chant is struck a little harder than what follows)
        const float struck = chanting ? kStruck * std::exp (-std::max (0.0f, clock - plan.firstVowelAt()) * (1.0f / 0.09f)) : 0.0f;
        const float effort = clampf (p.effort + (velocity01 - 0.7f) * 0.35f + kBrighter * bright + struck, 0.0f, 1.0f);
        const float breath = clampf (p.breath, 0.0f, 1.0f);

        // The folds follow the pitch at once; whatever is shaped from the pitch follows it slowly (see VoicesNote).
        if (first && ! joined) pitchSlow = pitchIn;
        pitchSlow += (pitchIn - pitchSlow) * slowly;
        if (joined && seconds > kGlideSeconds + 2.0f * kApartInLine) glide = 0.0f;
        const float f0 = midiNoteToHz (pitchSlow), f0Now = midiNoteToHz (pitchIn);

        // ---- The consonant ---------------------------------------------------------------
        const auto& con      = kConsonants[(size_t) std::clamp (chanting ? 0 : p.consonant, 0, kNumConsonants - 1)];
        const float strength = chanting ? 1.0f : p.consonant > 0 && ! joined ? clampf (p.consonantStrength, 0.0f, 1.0f) : 0.0f;
        if (first) talking = strength > 0.0f && ! chanting;
        const bool tongue = p.consonant == (int) Consonant::N;

        // ---- Letting go --------------------------------------------------------------------
        if (released && releasedAt <= 0.0f) releasedAt = std::max (1.0e-4f, level);
        if (! released) releasedAt = 0.0f;
        const float falls = released && level < 0.999f * releasedAt ? std::log2 (std::max (1.0e-7f, level / releasedAt)) : 0.0f;
        const float opens = released || (level < wasLevel - 1.0e-5f && level < 0.6f) ? 1.0f : 0.0f;
        letGo += (opens - letGo) * letsGo;
        if (first && ! joined) letGo = 0.0f;
        wasLevel = level;

        // ---- The folds (see VoicesNote for what each of these is) ------------------------------
        const float lowNote = clampf ((60.0f - pitchSlow) * 0.02f, 0.0f, 0.6f);
        const float tiltHz  = std::max (1.6f * f0, kSoftHz * std::exp2 (effort * kLouder) * (1.0f - 0.7f * lowNote));
        const float roundHz = tiltHz * 3.0f;
        const float shelf   = 1.0f + 3.0f * effort;
        Moment m;
        m.p = &p;            m.con = &con;       m.strength = strength;  m.tongue = tongue;
        m.dt = dt;           m.f0 = f0;          m.effort = effort;      m.loose = loose;
        m.tiltHz = tiltHz;   m.roundHz = roundHz; m.shelf = shelf;       m.lowNote = lowNote;
        m.tilt  = 1.0f - std::exp (-kTwoPi * std::min (tiltHz, sr * 0.45f) / sr);
        m.round = 1.0f - std::exp (-kTwoPi * std::min (roundHz, sr * 0.45f) / sr);
        m.shelfA = shelfA;
        m.vowel = clampf (p.morph + vowelEnv, 0.0f, 1.0f);
        m.nose  = clampf (p.nose, 0.0f, 1.0f);
        m.jitter  = (0.0008f + 0.0012f * (1.0f - effort) + 0.0003f * loose) * (1.0f - lowNote);
        m.shimmer = 10.0f * (1.0f - lowNote);
        m.shine   = kShine * (0.35f + 0.65f * effort);
        m.gatherBy = 1.0f - std::exp (-dt / (0.02f + 0.05f * (1.0f - effort)));
        m.openBy   = 1.0f - std::exp (-dt / (0.035f + 0.06f * (1.0f - effort)));
        m.onsetBy  = 1.0f - std::exp (-dt / (strength > 0.0f ? 0.008f : 0.012f + 0.03f * (1.0f - effort)));

        // ---- How loud everybody is: more people do not make the note louder ---------------------
        const float wantedCrowd = (float) front + kBehind * kBehind * (float) behind;
        crowd = first && crowd <= 0.0f ? wantedCrowd : crowd + (wantedCrowd - crowd) * comes;
        m.norm = kLevel / std::sqrt (std::max (1.0f, crowd)) * std::pow (std::max (40.0f, f0) * (1.0f / 220.0f), -0.45f);
        if (chanting) m.norm *= spoken;
        const float pace = first && ! joined ? 1.0f : gains;
        left  += (gainL - left) * pace;
        right += (gainR - right) * pace;

        const float stage = clampf (p.stage, 0.0f, 1.0f), here = std::cos (stage * kPi * 0.5f), there = std::sin (stage * kPi * 0.5f);
        const float vary = clampf (p.vibVariation, 0.0f, 1.0f) * 2.0f, together = std::min (1.0f, vary);
        // (up to the middle of the knob a voice with some air in it, from there on more and more of a whisper)
        const float whisper = std::max (0.0f, 2.0f * breath - 1.0f);
        const float breathBase = breath * (0.3f + 0.5f * (1.0f - effort)) * (1.0f + kWhisper * whisper * whisper);
        const auto  who = (VoiceGender) std::clamp (p.gender, 0, (int) VoiceGender::count - 1);
        const float late = chanting ? 0.0f : (strength > 0.0f ? kLateTalking : kLate) * loose;      // (in a chant everybody has a clock of their own)

        Four nearL[kControlBlock], nearR[kControlBlock];
        for (int j = 0; j < n; ++j) nearL[j] = nearR[j] = 0.0f;
        bool near = false, stillTalking = false, silent = true;
        int  last = 0;

        for (int r = 0; r < rowsNow; ++r)
        {
            auto& q = rows[(size_t) r];
            if (chanting && ! first && q.quiet > kRingsOut) continue;
            silent = false;
            float wanted[kFour], hereTo[kFour], thereTo[kFour];
            for (int i = 0; i < kFour; ++i)
            {
                const int who1 = r * kFour + i;
                wanted[i]  = who1 < count ? 1.0f : 0.0f;
                hereTo[i]  = who1 < front ? here : 0.0f;
                thereTo[i] = who1 < front ? there : kBehind;
            }
            const bool joins = first || q.idle;                  // (somebody who was not there a moment ago)
            q.idle = false;
            if (joins && ! first) for (int i = 0; i < kFour; ++i) q.present[i] = q.puffed[i] = 0.0f;      // (Section turned up under a held note: they come in from nothing)
            if (joins || ((block + r) & 15) == 0) cast (q, r, who, joins && ! joined, m);
            wander (q);

            // ---- Unrest: nobody holds a pitch, a level or a vowel still -----------------------
            const Four slow1 = of (q.slow1) + slowBy * (of (q.slowTo) - of (q.slow1)),    slow = of (q.slow2) + slowBy * (slow1 - of (q.slow2));
            const Four quick1 = of (q.quick1) + quickBy * (of (q.quickTo) - of (q.quick1)), quick = of (q.quick2) + quickBy * (quick1 - of (q.quick2));
            const Four loud1 = of (q.loud1) + loudBy * (of (q.loudTo) - of (q.loud1)),    loud2 = of (q.loud2) + loudBy * (loud1 - of (q.loud2));
            slow1.to (q.slow1); slow.to (q.slow2); quick1.to (q.quick1); quick.to (q.quick2); loud1.to (q.loud1); loud2.to (q.loud2);
            const Four loud = loud2 * std::min (1.0f, loose);

            // ---- Vibrato: everybody's own (the figures are those of VoicesNote) ------------------
            const Four since = seconds - late * of (q.entry), here1 = whereUnder (0.0f, since, 1.0f);
            Four v = of (q.vib) + dt * p.vibratoRateHz * (1.0f + vary * (-0.067f + 0.356f * of (q.rate))) * (1.0f + 0.12f * together * slow);
            v = v - whole (v);
            v.to (q.vib);
            if (vary <= 0.0f) v = rows[0].vib[0];                // no variation: one vibrato for all
            const Four t = 2.0f * v - 1.0f, bow = 4.0f * t * (1.0f - abs (t)), sine = bow * (0.775f + 0.225f * abs (bow));
            const Four deep = 1.0f + vary * 1.25f * of (q.depth), after = joined ? Four (1.0f) : between (0.0f, (since - p.vibratoDelay * (1.0f + vary * (-0.17f + 1.17f * of (q.delay)))) * (1.0f / 0.4f), 1.0f);
            const Four wave = sine * after * after * (1.0f + 0.3f * together * loud);
            const Four moved = wave * lesser (1.5f, p.vibratoCents * (1.0f / 20.0f) * deep);

            // ---- The moments after the start, for each of them -----------------------------------
            Four gather = of (q.gather), settle = of (q.settle), puffed = of (q.puffed), opening = of (q.opening), onset = of (q.onset);
            if (first && ! joined) { opening = strength > 0.0f ? 0.0f : 1.0f; }
            gather  = gather  - gather  * here1 * m.gatherBy;
            settle  = settle  - settle  * here1 * settles;
            puffed  = puffed  - puffed  * here1 * puffs;
            opening = opening - opening * here1 * m.openBy;
            onset   = joined ? Four (1.0f) : onset + (here1 - onset) * m.onsetBy;
            gather.to (q.gather); settle.to (q.settle); puffed.to (q.puffed); opening.to (q.opening); onset.to (q.onset);
            if (strength > 0.0f || joined) gather = 0.0f;

            // ---- From the last note to this one, on one breath ------------------------------------
            Four leaving = 0.0f, lighter = 1.0f;
            if (glide != 0.0f)
            {
                const Four x = between (0.0f, (seconds - std::min (2.0f, loose) * kApartInLine * of (q.entry)) * (1.0f / kGlideSeconds), 1.0f);
                leaving = (-100.0f * glide) * (1.0f - x * x * (3.0f - 2.0f * x));
                lighter = 1.0f - x * (1.0f - x) * std::min (1.2f, 0.4f * std::abs (glide));
            }

            // ---- A chant: what lungs, folds, tongue and lips of these four are doing now ------------
            Spoken word;
            if (chanting)
            {
                chant (q, m, (first && anew) || (joins && ! first));
                word = utter (q, m);
            }

            // ---- Pitch ----------------------------------------------------------------------------
            Four cents = (count > 1 ? of (q.tune) * (kApart * loose) : Four (0.0f)) + loose * (kSlowCents * slow + kQuickCents * quick)
                       + leaving + wave * p.vibratoCents * deep - (joined || chanting ? Four (0.0f) : of (q.scoop) * settle * (kScoop * loose));
            if (chanting) cents = cents + word.cents;
            const Four inc = lesser (0.45f, f0Now / sr * exp2Of (cents * (1.0f / 1200.0f)));

            // ---- The consonant, each in their own time ----------------------------------------------
            if (talking && speak (q, m, since, first)) stillTalking = true;

            // ---- The mouth ----------------------------------------------------------------------------
            if (chanting) opening = kJaw * (1.0f - of (q.body.jaw.at));
            const Four mouthOpen = between (-1.0f, (clampf (p.mouth, 0.0f, 1.0f) - 0.5f) * 2.0f - 0.55f * opening - 0.5f * letGo, 1.0f);
            const Four pull = chanting ? of (q.aim) : Four (m.vowel), speed0 = of (q.vowelSpeed), at0 = first && ! joined ? pull : of (q.vowel);
            const Four stiff = (chanting ? kChantPull : VoicesNote::kVowelPull) * (1.0f + 0.3f * std::min (1.0f, loose) * of (q.swing));
            const Four speed = (first && ! joined ? Four (0.0f) : speed0) + (stiff * stiff * (pull - at0) - 2.0f * VoicesNote::kVowelDamp * stiff * (first && ! joined ? Four (0.0f) : speed0)) * dt;
            speed.to (q.vowelSpeed);
            (at0 + speed * dt).to (q.vowel);
            if (joins || talking || ((block + r) & (chanting && q.moving ? 1 : 3)) == 0) tune (q, r, m, mouthOpen, slow, loud, moved);
            if (joins || ((block + r) & 7) == 0) even (q, m, joins && ! joined);
            Four evenly = of (q.even) + (of (q.evenTo) - of (q.even)) * evens;
            evenly.to (q.even);
            if (talking || chanting) evenly = evenly + (of (q.evenShut) - evenly) * (of (q.closed) * of (q.closed));      // (an M or an N is as loud as a hum)

            // ---- What this row of folds and lungs does in this block ------------------------------------
            const Four woman = of (q.woman);
            Folds g;
            g.inc  = inc;
            g.inv  = 1.0f / inc;
            g.open = between (0.4f, 0.8f - 0.26f * effort + 0.07f * woman + 0.04f * of (q.open) + 0.14f * gather + 0.12f * letGo + 0.2f * lowNote, 0.94f);
            if (chanting) g.open = between (0.4f, 0.8f - 0.26f * effort + 0.07f * woman + 0.04f * of (q.open) + 0.2f * lowNote + kLoose * word.loose, 0.96f);
            g.over = 1.0f / g.open;
            g.tilt = between (0.001f, m.tilt * (1.0f + 0.25f * woman) * (1.0f + 0.18f * moved + 0.5f * loud) * (1.0f - 0.45f * gather) * (1.0f - 0.4f * letGo) * (1.0f - 0.3f * of (q.shut)), 0.99f);
            g.shelf = (m.shelf + kWomanShelf * woman) * (1.0f - 0.6f * of (q.shut)) * (1.0f + 0.35f * loud);
            if (chanting) { g.tilt = greater (0.001f, g.tilt * word.touch); g.shelf = g.shelf * (0.3f + 0.7f * word.touch); }

            const Four present = of (q.present) + (Four::from (wanted) - of (q.present)) * (first && ! joined ? 1.0f : comes);
            present.to (q.present);
            // (one after the other: some let go a little sooner, some later)
            const Four levelNow = falls < 0.0f ? releasedAt * exp2Of (falls * (1.0f + 0.35f * std::min (1.5f, loose) * of (q.lets))) : Four (level);
            const Four base = levelNow * lighter * present * evenly * m.norm * exp2Of ((chanting ? kOwnChant : 0.5f) * of (q.own)) * (1.0f + 0.12f * mouthOpen);
            const Four voiced = chanting ? base * word.voice * (1.0f + 0.07f * moved) * (1.0f + 0.21f * loud)
                                         : base * onset * of (q.voice) * of (q.mouth) * (1.0f + 0.07f * moved) * (1.0f + 0.42f * loud);
            const Four air  = (0.75f + 0.6f * woman) * (1.0f + 1.5f * gather + (strength > 0.0f ? 0.3f : 1.2f) * letGo) * (1.0f + 0.35f * moved);
            Four held = breathBase * (VoicesNote::kBreathHeld + (strength > 0.0f || joined ? Four (0.0f) : VoicesNote::kBreathStart * puffed)) * greater (0.1f, of (q.covered));
            Four through = base * here1 * air * of (q.mouth) * (kBreath * held + 0.4f * of (q.boost)) * loudness;
            Four above   = base * here1 * air * of (q.mouth) * held * (kAir * loudness);
            if (chanting)
            {
                // (the breath of a voice comes and goes with it; what flows while the folds are apart is a breath of its own)
                through = base * loudness * (air * kBreath * held * word.voice + kFlows * word.breath);
                above   = base * loudness * (air * kAir * held * word.voice + kFlowsAbove * kFlows * word.breath);
            }
            const float step = 1.0f / (float) n;
            // (whoever goes on from another note is there already; nobody starts with a step)
            const Four toVoice = joined && seconds < 0.08f ? of (q.amp) + (voiced - of (q.amp)) * gains : voiced;
            g.ampStep  = (toVoice - of (q.amp)) * step;
            g.airStep  = (through - of (q.air)) * step;
            g.bandStep = (above - of (q.band)) * step;
            g.shine    = m.shine * (1.0f - 0.6f * of (q.shut));

            Four x[kControlBlock];
            if (chanting) { g.shine = kTop * g.shine * word.touch; g.shaky = kShaky * (1.0f - lowNote) * word.shaky; sing<true> (q, m, g, x, n); }
            else          sing<false> (q, m, g, x, n);
            if (q.nasal) goThroughNose (q, x, n);
            if (chanting)        rushOut (q, base * word.rush, x, n);
            else if (q.bursting) speakNoise (q, m, base, x, n);

            // ---- Where they stand ------------------------------------------------------------------------
            const Four hereNow  = of (q.here)  + (Four::from (hereTo)  - of (q.here))  * (joins && ! joined ? 1.0f : comes);
            const Four thereNow = of (q.there) + (Four::from (thereTo) - of (q.there)) * (joins && ! joined ? 1.0f : comes);
            hereNow.to (q.here);
            thereNow.to (q.there);
            if (hereNow.sum() > 1.0e-5f)
            {
                float toL[kFour], toR[kFour];
                for (int i = 0; i < kFour; ++i)
                {
                    const float where = front > 1 ? 0.5f + 0.5f * ((float) (2 * (r * kFour + i) + 1) / (float) front - 1.0f) * kNearWidth : 0.5f;
                    const float angle = clampf (where, 0.0f, 1.0f) * kPi * 0.5f;
                    toL[i] = std::cos (angle) * 1.2f * left;
                    toR[i] = std::sin (angle) * 1.2f * right;
                }
                const Four l = hereNow * Four::from (toL), rr = hereNow * Four::from (toR);
                for (int j = 0; j < n; ++j) { nearL[j] = nearL[j] + x[j] * l; nearR[j] = nearR[j] + x[j] * rr; }
                near = true;
            }
            if (thereNow.sum() > 1.0e-5f)
                for (int part = 0; part < ChoirBus::kParts; ++part)
                {
                    if (! q.sings[part]) continue;
                    // (a note that is panned is louder from the places on its side)
                    const Four side = Four::from (kSide[part][r & 1]), gain = thereNow * of (q.partOf[part]) * (kThere * (left * (0.5f - 0.35f * side) + right * (0.5f + 0.35f * side)));
                    float* to = bus.open (part, r & 1);
                    for (int j = 0; j < n; ++j) (Four::from (to + j * kFour) + x[j] * gain).to (to + j * kFour);
                }

            for (int i = 0; i < kFour; ++i)
            {
                if (wanted[i] == 0.0f && q.present[i] < 1.0e-3f) q.present[i] = q.amp[i] = q.air[i] = q.band[i] = 0.0f;
                if (q.present[i] > 0.0f) last = r * kFour + i + 1;
            }
        }
        for (int r = rowsNow; r < kRows; ++r) rows[(size_t) r].idle = true;
        if (near)
            for (int j = 0; j < n; ++j) { outL[j] += nearL[j].sum(); outR[j] += nearR[j].sum(); }
        live = last;
        talking = stillTalking;
        spent = chanting && silent;
        ++block;
    }

    // Where the four places of every row are, -1 left .. +1 right (basses, tenors, altos, sopranos; the row in front, the
    // row behind), in the order in which they fill up: a soloist stands in the middle. Chosen so that one, two or four
    // people have a little in common between left and right everywhere, and are nowhere each other's opposite: nothing
    // goes missing on one speaker.
    static constexpr float kSide[ChoirBus::kParts][ChoirBus::kRisers][ChoirBus::kPlaces] = {
        { {  0.02f,  0.52f, -0.18f,  0.72f }, {  0.02f,  0.60f, -0.10f,  0.72f } },
        { { -0.02f, -0.52f,  0.16f, -0.78f }, { -0.02f, -0.60f,  0.14f, -0.72f } },
        { {  0.02f,  0.54f,  0.98f,  0.32f }, {  0.02f,  0.50f,  0.90f,  0.28f } },
        { { -0.02f, -0.54f, -0.88f, -0.32f }, { -0.02f, -0.46f, -0.86f, -0.28f } },
    };

    static constexpr float kBehind = 0.85f;              // how loud each of those behind is, against one in front
    static constexpr float kLevel  = 1.06f;              // (as loud as the singers of VoicesNote)
    static constexpr float kNearWidth = 0.8f;            // how far apart those stand who are close by: 0 in one spot .. 1 from speaker to speaker
    static constexpr float kThere  = 0.85f;              // (as loud from the stage as from close by)
    static constexpr int   kChoir  = 128;                // so many stand behind all notes together: more notes share them
    static constexpr float kApart = 11.0f;               // how far they stand from the pitch, in cents, at Human 50 %
    static constexpr float kSlowCents = 14.0f, kQuickCents = 22.0f;    // the unrest of a held pitch: about 5 cents below 1 Hz, 8 up to 3.5 Hz, 6 up to 8 Hz and 3 above (standard deviations, as recorded choristers have them)
    static constexpr float kScoop = 32.0f;                             // how far from the note a voice may begin, in cents: less than recorded singers do
    static constexpr float kLate = 0.15f, kLateTalking = 0.05f;        // the last one comes in at most this much after the first, in seconds: 45 ms apart (standard deviation), as four choristers are
    // A chant is spoken together. How long after the first the last one may begin and how far apart they are later on
    // (either way), in seconds; how much harder its first syllable is struck; how quickly the tongue gets from vowel to vowel.
    static constexpr float kLateChant = 0.034f, kApartChant = 0.026f, kStruck = 0.08f, kChantPull = 75.0f;
    // How far a voice is from its note as it comes in, between two syllables and as it lets go, in cents: where the middle
    // of a choir is, and how far they are from each other (standard deviations of sixteen choristers).
    static constexpr float kComesIn = 62.0f, kStrays = 28.0f, kEnds = 45.0f, kComesInAt = -38.0f, kStraysAt = -5.0f, kEndsAt = -35.0f;
    static constexpr float kOwnChant = 0.2f;               // how much louder one of them is than another, in octaves of level either way: less than in a held note, or a word that is said again would limp
    // Folds and lungs
    static constexpr float kStill = 0.01f;                 // folds are never quite still while air goes by: from here their swing grows
    static constexpr float kGapMan = 0.05f, kGapWoman = 0.1f;      // folds that meet leave a small gap, those of women a larger one
    static constexpr float kLoose = 0.16f;                 // folds that do not meet are open for longer
    static constexpr float kShaky = 0.014f;                // how unlike the last one a cycle of the folds is: 0.25 % (standard deviation)
    static constexpr float kSwingsAlready = 0.3f;          // behind a D, an M or an L the voice is there at once
    static constexpr float kReady = 0.6f, kApartAtFirst = 0.1f;    // when the key comes the lungs press so hard already, and the folds are still so far apart
    static constexpr float kNarrow = 0.006f;               // from here on tongue or lips are so close that little of the voice's top gets by
    static constexpr float kHandsOver = 0.5f;              // while a voice moves from the mouth to the nose neither lets much of it out
    static constexpr float kFlows = 1.0f, kFlowsAbove = 0.15f;     // the breath that goes through open folds
    static constexpr float kUnheard = 0.002f, kRingsOut = 0.02f;   // less breath than that is none, and so long after their last sound four throats are silent: then they are done, and cost nothing more
    static constexpr float kDull = 0.6f, kRough = 2.4f;    // the breath of a voice: how much of it is even, how much is rougher between 2 and 7 kHz
    // The throat: nobody's is ever still. How far the first formant strays, the second, the others (standard deviations), and how quickly.
    static constexpr float kStray[3] = { 0.035f, 0.035f, 0.03f }, kStraySeconds = 0.026f;
    static constexpr int   kStrayTicks = 4;                // (so many control blocks from one step of that to the next)
    static constexpr float kJaw = 0.2f, kJawSeconds = 0.015f;      // how much of a mouth is still shut as a consonant lets go, and how long the jaw takes
    static constexpr float kOpenDamps = 1.2f, kShutRings = 0.6f;   // the first resonance: what open folds add to its width, and its width while they are shut
    static constexpr float kWomanDull[2] = { 0.5f, 2.5f };         // women's fourth and fifth formant are wider in a word than in a held note
    static constexpr float kTopHz = 6900.0f, kTopQ = 3.0f, kTop = 1.9f;    // the resonance above the throat
    static constexpr float kGlideSeconds = 0.11f, kApartInLine = 0.04f;    // a line on one breath: from note to note, and how much later the second singer may go
    static constexpr float kShine = 0.18f, kWomanShelf = 1.2f;          // the top of the voice: how much of it goes past the throat; women have more above 1 kHz
    static constexpr float kBreath = 0.9f, kAir = 1.3f;                // breath through the throat, and the band of it that nothing holds back
    static constexpr float kWhisper = 3.0f;                            // how much more of both there is when Breath is all the way up
    static constexpr float kBrighter = 0.2f;                           // how much effort an octave of brightness is
    static constexpr float kSoftHz = 1500.0f, kLouder = 3.0f;          // where the folds begin to round off, sung as softly as can be, and by how many octaves that rises to the loudest (choristers: 3,000 to 6,000 Hz)

private:
    static Four of (const float* row) noexcept { return Four::from (row); }
    static float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }
    static Four  mix (Four a, Four b, Four t) noexcept { return a + (b - a) * t; }
    static Four  between (Four low, Four x, Four high) noexcept { return greater (low, lesser (x, high)); }

    /** 2 to the x, for x up to 2 or so and as far down as anybody can hear: the sixteenth part of it as a series, then squared four times. */
    static Four exp2Of (Four x) noexcept
    {
        const Four u = x * 0.043321699f;
        Four y = 1.0f + u * (1.0f + u * (0.5f + u * (0.16666667f + u * (0.041666667f + u * (0.0083333333f + u * 0.0013888889f)))));
        y = y * y; y = y * y; y = y * y;
        return y * y;
    }

    /** White noise, the same for everybody: each row of singers starts to read somewhere else in every block. */
    static constexpr int kNoise = 1 << 14;
    static const std::vector<float>& whiteNoise() noexcept
    {
        static const std::vector<float> made = []
        {
            std::vector<float> x ((size_t) kNoise + (size_t) (kControlBlock * kFour));
            Random r (0x243185BEu);
            for (auto& v : x) v = r.nextBipolar();
            return x;
        }();
        return made;
    }

    /** What all rows of a note have in common in one control block. */
    struct Moment
    {
        const VoicesParams*   p = nullptr;
        const ConsonantShape* con = nullptr;
        float strength = 0.0f, dt = 0.0f, f0 = 220.0f, effort = 0.5f, loose = 1.0f, lowNote = 0.0f;
        float tiltHz = 2000.0f, roundHz = 4000.0f, shelf = 2.0f, tilt = 0.2f, round = 0.4f, shelfA = 0.1f;
        float vowel = 0.5f, nose = 0.0f, jitter = 0.0f, shimmer = 0.0f, shine = 0.0f, norm = 1.0f;
        float gatherBy = 1.0f, openBy = 1.0f, onsetBy = 1.0f;
        bool  tongue = false;
    };
    /** What moves within a block, for the folds and the lungs of four singers. */
    struct Folds { Four inc, inv, open, over, tilt, shelf, ampStep, airStep, bandStep, shine, shaky; };

    /** Something in a body that goes for a place. It has weight: it gets there in two steps, and neither starts nor stops at once. */
    struct Limb { float to[kFour] = {}, half[kFour] = {}, at[kFour] = {}; };
    static Four move (Limb& x, Four by) noexcept
    {
        const Four half = of (x.half) + (of (x.to) - of (x.half)) * by, at = of (x.at) + (half - of (x.at)) * by;
        half.to (x.half);
        at.to (x.at);
        return at;
    }
    /** Four bodies that speak a chant. */
    struct Body
    {
        Limb  push, folds, way, mouth, nose, velum, dip, aside, jaw, pull[3];         // see Gesture. The jaw is the slowest of them
        float wayBy[kFour] = {}, pullBy[kFour] = {}, foldsBy[kFour] = {}, pushBy[kFour] = {}, bite[kFour] = {};
        float rest[kFour] = {}, press[kFour] = { 1, 1, 1, 1 }, firm[kFour] = {};      // how far apart these folds are at rest, how hard these lungs press, how firmly the folds meet as the voice sets in
        float pressed[kFour] = {}, swing[kFour] = {}, rush[kFour] = {};         // the air behind tongue or lips, the square of how far the folds swing, the hiss of the last block
    };
    /** What they sound like in one block. */
    struct Spoken { Four voice, touch, loose, breath, rush, cents, shaky; };

    /** Four singers. */
    struct Row
    {
        // the people: how large their throat is, which kind of voice they lean to, where their formants are (-1..1)
        float throat[kFour] = {}, kind[kFour] = {}, formantOff[kFormants][kFour] = {}, widthOff[kFormants][kFour] = {};
        // who they are on this note
        float tune[kFour] = {}, rate[kFour] = {}, depth[kFour] = {}, delay[kFour] = {}, entry[kFour] = {}, scoop[kFour] = {}, own[kFour] = {}, open[kFour] = {}, swing[kFour] = {}, lets[kFour] = {};
        float partOf[ChoirBus::kParts][kFour] = {}, woman[kFour] = {};
        bool  sings[ChoirBus::kParts] = {}, idle = true, nasal = false, bursting = false;
        // what the unrest goes for, where it is, and how long until there is somewhere new to go
        float slowTo[kFour] = {}, slow1[kFour] = {}, slow2[kFour] = {}, quickTo[kFour] = {}, quick1[kFour] = {}, quick2[kFour] = {}, loudTo[kFour] = {}, loud1[kFour] = {}, loud2[kFour] = {};
        int   slowLeft[kFour] = {}, quickLeft[kFour] = {};
        // the moments after the start
        float gather[kFour] = {}, settle[kFour] = {}, puffed[kFour] = {}, opening[kFour] = {}, onset[kFour] = {}, present[kFour] = {}, here[kFour] = {}, there[kFour] = {};
        // the wave
        float phase[kFour] = {}, vib[kFour] = {}, jit[kFour] = {}, lp1[kFour] = {}, lp2[kFour] = {}, low[kFour] = {}, high[kFour] = {}, air1[kFour] = {}, air2[kFour] = {};
        float amp[kFour] = {}, air[kFour] = {}, band[kFour] = {};
        // the throat: the two vowels as these four sing them, where the mouth is between them, the resonators
        float hz[2][kFormants][kFour] = {}, bw[2][kFormants][kFour] = {}, hum[2][kFour] = {}, vowel[kFour] = {}, vowelSpeed[kFour] = {};
        float a[kFormants][kFour] = {}, b[kFormants][kFour] = {}, c[kFormants][kFour] = {}, y1[kFormants][kFour] = {}, y2[kFormants][kFour] = {};
        float nose[kFour] = { 1, 1, 1, 1 }, even[kFour] = {}, evenTo[kFour] = {}, evenShut[kFour] = {}, covered[kFour] = {}, nowHz[3][kFour] = {}, nowBw[3][kFour] = {};
        // the nose
        float g[kFour] = {}, z1[kFour] = {}, z2[kFour] = {}, p1[kFour] = {}, p2[kFour] = {}, nx1[kFour] = {}, nx2[kFour] = {}, ny1[kFour] = {}, ny2[kFour] = {};
        // the consonant: how much voice, breath, how far the lips are open, shut and through the nose, how far the formants are pulled
        float voice[kFour] = { 1, 1, 1, 1 }, boost[kFour] = {}, mouth[kFour] = { 1, 1, 1, 1 }, closed[kFour] = {}, velum[kFour] = {}, pull[kFour] = {}, shut[kFour] = {};
        float burst[kFour] = {}, burstTo[kFour] = {}, hissing[kFour] = {}, hissTo[kFour] = {}, s1[kFour] = {}, s2[kFour] = {};
        bool  parted[kFour] = {};                  // the mouth has opened
        // a chant: where in it each of them is, when they go on, how far their clocks are apart and their voices beside the note, and their bodies
        int   gesture[kFour] = { -1, -1, -1, -1 };
        float next[kFour] = {}, apart[ChantPlan::numApart][kFour] = {}, aside[ChantPlan::numAside][kFour] = {}, force[kFour] = {}, aim[kFour] = {};
        float locus[3][kFour] = {}, locusTo[3][kFour] = {}, gap[kFour] = { 910, 910, 910, 910 };
        float noiseG[kFour] = { 1, 1, 1, 1 }, noiseK[kFour] = { 1, 1, 1, 1 };      // the colour of their S and their puffs
        float damp[kFour] = {}, topA[kFour] = {}, topB[kFour] = {}, topC[kFour] = {}, t1[kFour] = {}, t2[kFour] = {}, u1[kFour] = {}, u2[kFour] = {};      // what open folds take from the first resonance, and the one above the five formants
        float stray[kFormants][kFour] = {};        // where its formants are straying
        Body  body;
        bool  moving = false;                      // tongue, lips or nose are on their way
        float quiet = 0.0f;                        // how long nothing has come out of any of them after their last sound

        /** Nothing sounds, nothing moves. The people stay who they are. */
        void clear() noexcept
        {
            Row r;
            std::copy (throat, throat + kFour, r.throat);
            std::copy (kind, kind + kFour, r.kind);
            std::copy (&formantOff[0][0], &formantOff[0][0] + kFormants * kFour, &r.formantOff[0][0]);
            std::copy (&widthOff[0][0], &widthOff[0][0] + kFormants * kFour, &r.widthOff[0][0]);
            *this = r;
        }
    };

    /** How far things get in one control block. */
    void learn (float dt) noexcept
    {
        controlDt = dt;
        slowly  = 1.0f - std::exp (-dt / 0.08f);
        slowBy  = 1.0f - std::exp (-dt / 0.25f);
        quickBy = 1.0f - std::exp (-dt / 0.010f);
        loudBy  = 1.0f - std::exp (-dt / 0.12f);
        comes   = 1.0f - std::exp (-dt / 0.02f);
        gains   = 1.0f - std::exp (-dt / 0.008f);
        letsGo  = 1.0f - std::exp (-dt / 0.03f);
        settles = 1.0f - std::exp (-dt / 0.07f);
        puffs   = 1.0f - std::exp (-dt / VoicesNote::kBreathSeconds);
        evens   = 1.0f - std::exp (-dt / 0.02f);
        speaks  = 1.0f - std::exp (-dt / 0.011f);
        parts   = 1.0f - std::exp (-dt / 0.008f);
        shutsBy = 1.0f - std::exp (-dt / 0.005f);
        velumBy = 1.0f - std::exp (-dt / 0.016f);
        lungsBy = 1.0f - std::exp (-dt / 0.016f);
        foldsBy = 1.0f - std::exp (-dt / 0.0085f);
        noseBy  = 1.0f - std::exp (-dt / 0.012f);
        dipsBy  = 1.0f - std::exp (-dt / 0.011f);
        asideBy = 1.0f - std::exp (-dt / 0.030f);
        strayBy = 1.0f - std::exp (-kStrayTicks * dt / kStraySeconds);
        strayUp = std::sqrt (3.0f * (2.0f - strayBy) / strayBy);
        jawBy   = 1.0f - std::exp (-dt / kJawSeconds);
        givesWay = 1.0f - std::exp (-dt / 0.006f);
        closesBy = 1.0f - std::exp (-dt / 0.0025f);
        shelfA  = 1.0f - std::exp (-kTwoPi * 1000.0f / sr);
        shineA  = 1.0f - std::exp (-kTwoPi * 4500.0f / sr);
        airHigh = 1.0f - std::exp (-kTwoPi * 7000.0f / sr);
        airLow  = 1.0f - std::exp (-kTwoPi * 3000.0f / sr);
        burstFalls = std::exp (-1.0f / (0.011f * sr));
        noiseRises = 1.0f - std::exp (-1.0f / (0.003f * sr));
    }

    /** One after the other they get somewhere new to drift to. */
    void wander (Row& q) noexcept
    {
        const int i = turn++ & 3;
        const int ticks = kFour;                        // (each of them is asked every fourth time)
        q.slowLeft[i] -= ticks;
        q.quickLeft[i] -= ticks;
        if (q.slowLeft[i] <= 0)
        {
            q.slowTo[i]   = dice.nextBipolar();
            q.loudTo[i]   = dice.nextBipolar();
            q.slowLeft[i] = (int) ((0.25f + 0.5f * dice.nextUnipolar()) / controlDt);
        }
        if (q.quickLeft[i] <= 0)
        {
            q.quickTo[i]   = dice.nextBipolar();
            q.quickLeft[i] = (int) ((0.04f + 0.08f * dice.nextUnipolar()) / controlDt);
        }
    }

    /** Which of the four voices sings a pitch: 0 basses, 1 tenors, 2 altos, 3 sopranos, and all that lies between. */
    static float voiceAt (float pitch, VoiceGender who, bool woman) noexcept
    {
        if (who == VoiceGender::byKey)
            return pitch < 57.0f ? clampf ((pitch - 45.0f) * (1.0f / 12.0f), 0.0f, 1.0f)
                 : pitch < 63.0f ? 1.0f + (pitch - 57.0f) * (1.0f / 6.0f)
                                 : 2.0f + clampf ((pitch - 63.0f) * (1.0f / 9.0f), 0.0f, 1.0f);
        return woman ? 2.0f + clampf ((pitch - 60.0f) * (1.0f / 12.0f), 0.0f, 1.0f) : clampf ((pitch - 45.0f) * (1.0f / 12.0f), 0.0f, 1.0f);
    }

    /** Who these four are on this note: their kind of voice, and the two vowels in their throats. Where they stand is settled when the note begins. */
    void cast (Row& q, int r, VoiceGender who, bool begins, const Moment& m) noexcept
    {
        const auto& p = *m.p;
        const int   vowels[2] = { std::clamp (chanting ? plan.vowel (0) : (int) p.vowelA, 0, kNumVowels - 1), std::clamp (chanting ? plan.vowel (1) : (int) p.vowelB, 0, kNumVowels - 1) };
        const float size = clampf (p.size, -1.0f, 1.0f), person = std::min (1.0f, m.loose);
        const float high = clampf ((pitchSlow - 79.0f) / 24.0f, 0.0f, 1.0f), low = clampf ((43.0f - pitchSlow) / 14.0f, 0.0f, 1.0f);
        const float follow = 1.0f + (clampf (pitchSlow, 45.0f, 79.0f) - 60.0f) * 0.002f;
        const float scale = std::exp2 (size * 0.2f + high * 0.16f - low * 0.1f) * follow;
        constexpr float kLean[kFour] = { -0.3f, 0.1f, 0.3f, -0.1f };
        if (begins) for (int part = 0; part < ChoirBus::kParts; ++part) { q.sings[part] = false; for (auto& g : q.partOf[part]) g = 0.0f; }
        for (int i = 0; i < kFour; ++i)
        {
            const bool  woman = who == VoiceGender::female || (who == VoiceGender::mixed && (i & 1) == 1);
            const float voice = voiceAt (pitchSlow, who, woman);
            if (begins)
            {
                const int part = std::clamp ((int) std::lround (voice + kLean[(i + r) & 3]), 0, ChoirBus::kParts - 1);
                q.partOf[part][i] = 1.0f;
                q.sings[part] = true;
            }
            const float v = clampf (voice + 0.7f * size + 0.15f * person * q.kind[i], 0.0f, 2.999f), own = scale * (1.0f + 0.05f * person * q.throat[i]);
            const int   k = (int) v;
            const float t = v - (float) k;
            q.woman[i] = clampf (v - 1.0f, 0.0f, 1.0f);
            q.nose[i]  = scale * mix (kNoseSize[k], kNoseSize[k + 1], t) * (1.0f + 0.035f * person * q.throat[i]);
            for (int ab = 0; ab < 2; ++ab)
            {
                const auto& x = kChoirThroats[k][vowels[ab]];
                const auto& y = kChoirThroats[k + 1][vowels[ab]];
                for (int f = 0; f < kFormants; ++f)
                {
                    q.hz[ab][f][i] = mix (x.hz[f], y.hz[f], t) * own * (1.0f + (f == 0 ? 0.06f : 0.05f) * person * q.formantOff[f][i]);
                    q.bw[ab][f][i] = mix (x.bw[f], y.bw[f], t) * (1.0f + 0.25f * person * q.widthOff[f][i]);
                }
                q.hum[ab][i] = vowels[ab] == (int) Vowel::MM ? 1.0f : 0.0f;
            }
        }
    }

    /** What the consonant asks of these four now. False once all of them are done with it. */
    bool speak (Row& q, const Moment& m, Four sinceAll, bool begins) noexcept
    {
        const auto& con = *m.con;
        const float s = m.strength, hold = con.hold * (0.5f + 0.5f * s), asp = con.aspiration * s;
        const bool  nasal = m.p->consonant == (int) Consonant::M || m.p->consonant == (int) Consonant::N;
        float since[kFour];
        sinceAll.to (since);
        bool busy = false;
        for (int i = 0; i < kFour; ++i)
        {
            const float opened = since[i] - hold;          // < 0: the mouth is still shut
            float voice = 1.0f, boost = 0.0f, mouth = 1.0f, hiss = 0.0f, closed = 0.0f, velum = 0.0f;
            q.pull[i] = con.pull * std::min (1.0f, s * 1.6f) * (opened < 0.0f ? 1.0f : std::exp (-opened / con.travel));
            if (s <= 0.0f) q.pull[i] = 0.0f;
            else if (opened < 0.0f)
            {
                voice = mix (1.0f, con.voiceInHold, s);
                mouth = mix (1.0f, nasal ? kThroughNose : con.holdGain, s);
                boost = con.breathInHold * s;
                hiss  = con.hiss * s;
                closed = velum = nasal ? s : 0.0f;
            }
            else
            {
                if (opened < asp) { voice = clampf (opened / asp - 0.5f, 0.0f, 1.0f) * 2.0f; boost = (1.0f - opened / asp) * s; }
                else if (con.burst > 0.0f && opened < 0.15f) boost = 0.04f * s * std::exp (-opened / 0.02f);
                if (nasal) { closed = s * std::exp (-opened / 0.012f); velum = s * std::exp (-opened / 0.05f); }
                if (! q.parted[i]) q.burstTo[i] = con.burst * s;
                q.parted[i] = true;
            }
            if (begins || since[i] <= 0.0f) { q.voice[i] = voice; q.mouth[i] = mouth; q.parted[i] = false; }
            q.voice[i] += (voice - q.voice[i]) * speaks;
            q.mouth[i] += (mouth - q.mouth[i]) * parts;
            q.boost[i]  = since[i] > 0.0f ? boost : 0.0f;
            q.hissTo[i] = since[i] > 0.0f ? hiss : 0.0f;
            q.closed[i] = closed;
            q.velum[i]  = velum;
            busy = busy || opened < std::max (0.25f, 8.0f * con.travel);
        }
        q.bursting = busy && (con.burst > 0.0f || con.hiss > 0.0f);
        if (! busy)
            for (int i = 0; i < kFour; ++i) { q.voice[i] = q.mouth[i] = 1.0f; q.boost[i] = q.hissTo[i] = q.closed[i] = q.velum[i] = q.pull[i] = 0.0f; }
        return busy;
    }

    /** What this note chants, how far the clocks of its singers are apart and their voices from the note, and what bodies they have. */
    void learnBy (const ChantCall& call, bool fresh) noexcept
    {
        plan.make (call, [this] { return dice.nextBipolar(); });
        spent = false;
        const int which = std::clamp (call.chant, 1, kNumChants) - 1;
        trimDb = ChantTrims::kDb[which][call.syllable < 0 ? 0 : 1 + call.syllable % kChantWords[(size_t) which].syllables];
        clock = call.ahead;
        anew = fresh;
        const auto bell = [this] { return 1.225f * (dice.nextBipolar() + dice.nextBipolar()); };      // (standard deviation 1, never beyond 2.5)
        for (int r = 0; r < kRows; ++r)
        {
            auto& q = rows[(size_t) r];
            auto& b = q.body;
            q.quiet = 0.0f;
            for (int i = 0; i < kFour; ++i)
            {
                const bool  leads = r == 0 && i == 0;                                    // (somebody is always on time)
                const float late = leads ? 0.0f : dice.nextUnipolar(), own = 0.95f * dice.nextBipolar();       // (own: who is late with a consonant is late with its vowel too, or there would be nothing left of an S at times)
                q.gesture[i] = -1;
                q.next[i]    = 0.0f;
                q.apart[ChantPlan::opening][i]     = kLateChant * (leads ? 0.0f : dice.nextUnipolar());
                q.apart[ChantPlan::firstVowel][i]  = kLateChant * 0.6f * late;
                q.apart[ChantPlan::middle][i]      = kApartChant * (own + 0.3f * dice.nextBipolar());
                q.apart[ChantPlan::secondVowel][i] = kApartChant * (own + 0.3f * dice.nextBipolar());
                q.apart[ChantPlan::ending][i]      = kApartChant * 1.6f * dice.nextBipolar();
                q.aside[ChantPlan::onNote][i]      = 0.0f;
                q.aside[ChantPlan::comingIn][i]    = kComesInAt + kComesIn * bell();
                q.aside[ChantPlan::onTheWay][i]    = kStraysAt + kStrays * bell();
                q.aside[ChantPlan::lettingGo][i]   = kEndsAt + kEnds * bell();
                q.force[i] = 1.0f + 0.3f * dice.nextBipolar();
                b.press[i] = 1.0f + 0.05f * dice.nextBipolar();
                b.rest[i]  = dice.nextUnipolar();
                b.firm[i]  = 0.012f + 0.05f * late * late;
                if (! fresh) continue;                               // (a note that is struck again goes on from where they are)
                // Nobody has made a sound yet: the lungs are full, the folds apart, the mouth is open.
                for (auto* x : { &b.push, &b.folds, &b.way, &b.mouth, &b.nose, &b.velum, &b.dip, &b.aside, &b.jaw, &b.pull[0], &b.pull[1], &b.pull[2] }) x->to[i] = x->half[i] = x->at[i] = 0.0f;
                b.folds.to[i] = b.folds.half[i] = b.folds.at[i] = 0.6f;
                b.way.to[i] = b.way.half[i] = b.way.at[i] = b.mouth.to[i] = b.mouth.half[i] = b.mouth.at[i] = 1.0f;
                b.pressed[i] = b.rush[i] = b.bite[i] = 0.0f;
                b.swing[i] = kStill;
                for (auto& s : q.stray) s[i] = bell() / strayUp;
                b.wayBy[i] = b.pullBy[i] = shutsBy;
                b.foldsBy[i] = foldsBy;
                b.pushBy[i] = lungsBy;
                q.closed[i] = q.velum[i] = q.pull[i] = q.aim[i] = 0.0f;
                q.voice[i] = q.mouth[i] = 1.0f;
                q.boost[i] = q.hissTo[i] = 0.0f;
            }
        }
    }

    /** What this chant has to be sung louder on this note to be as loud as all the others (tools/bench/chant_trims.py). */
    float asLoudAsAll (float pitch) const noexcept
    {
        const float at = clampf ((pitch - (float) ChantTrims::kFrom) * (1.0f / (float) ChantTrims::kStep), 0.0f, (float) (ChantTrims::kNotes - 1));
        const int   from = std::min ((int) at, ChantTrims::kNotes - 2);
        return dbToGain (trimDb + ChantTrims::kOverNotes[from] + (at - (float) from) * (ChantTrims::kOverNotes[from + 1] - ChantTrims::kOverNotes[from]));
    }

    /** Where in their cycle the folds of a group begin is chance, and in a long note it does not matter: they drift past each
        other all the time. In a word of a quarter of a second it would decide how loud the word is. So the dice are thrown a
        few times, and the throw counts in which the lowest overtones come nearest to the level they have on average. */
    void beginEvenly (int count) noexcept
    {
        if (count < 2) return;
        constexpr int throws = 6, overtones = 3;
        float best = 1.0e9f, phase[kRows * kFour] = {};
        for (int t = 0; t < throws; ++t)
        {
            float to[kRows * kFour], off = 0.0f;
            for (int i = 0; i < count; ++i) to[i] = dice.nextUnipolar();
            for (int h = 1; h <= overtones; ++h)
            {
                float x = 0.0f, y = 0.0f;
                for (int i = 0; i < count; ++i) { x += std::cos (kTwoPi * (float) h * to[i]); y += std::sin (kTwoPi * (float) h * to[i]); }
                const float level = std::log2 ((x * x + y * y) / (float) count + 0.02f);
                off += level * level / (float) h;
            }
            if (off >= best) continue;
            best = off;
            std::copy (to, to + count, phase);
        }
        for (int i = 0; i < count; ++i) rows[(size_t) (i / kFour)].phase[i % kFour] = phase[i];
    }

    /** Four singers go on through the chant, each on their own clock. begins: they have done nothing yet. */
    void chant (Row& q, const Moment& m, bool begins) noexcept
    {
        const float loose = std::min (1.5f, m.loose);
        for (int i = 0; i < kFour; ++i)
        {
            if (clock < q.next[i]) continue;
            const bool ready = begins || (anew && q.gesture[i] < 0);
            bool went = false;
            for (;;)
            {
                const int g = q.gesture[i] + 1;
                q.next[i] = g < plan.size() ? plan.moment (g) + loose * q.apart[plan[g].apart][i] : ChantPlan::kNever;
                if (clock < q.next[i]) break;
                q.gesture[i] = g;
                take (q, i, plan[g], m.dt);
                went = true;
            }
            if (ready && went) stand (q, i);
        }
    }

    /** One of them does the next thing. */
    void take (Row& q, int i, const Gesture& g, float dt) const noexcept
    {
        const auto by = [dt] (float time) { return 1.0f - std::exp (-dt / time); };
        auto& b = q.body;
        const bool ends = g.aside == ChantPlan::lettingGo;
        b.push.to[i]  = g.push * b.press[i];
        b.folds.to[i] = g.folds;
        b.way.to[i]   = g.way;
        b.mouth.to[i] = g.mouth;
        b.velum.to[i] = g.velum;
        b.dip.to[i]   = g.dip * q.force[i];
        b.aside.to[i] = q.aside[g.aside][i];
        b.jaw.to[i]   = ends ? 0.4f : 1.0f - g.pull[0];
        b.wayBy[i]    = by (g.shuts);
        b.pullBy[i]   = by (g.moves);
        b.pushBy[i]   = g.fades > 0.0f ? by (g.fades) : lungsBy;
        b.foldsBy[i]  = g.fades > 0.0f ? by (g.fades) : foldsBy;
        b.nose.to[i]  = g.nose;
        if (g.velum > 0.0f) q.gap[i] = g.gap;
        if (g.bite > 0.0f)
        {
            // (no two of them have the same teeth)
            b.bite[i]   = g.bite * q.force[i];
            q.noiseG[i] = std::tan (kPi * std::min (g.hz * (1.0f + 0.12f * q.widthOff[4][i]), sr * 0.45f) / sr);
            q.noiseK[i] = 1.0f / g.q;
        }
        for (int f = 0; f < 3; ++f)
        {
            b.pull[f].to[i] = std::min (0.98f, g.pull[f]);
            if (g.pull[f] <= 0.0f) continue;
            q.locusTo[f][i] = g.locus[f];
            if (b.pull[f].at[i] < 0.05f) q.locus[f][i] = g.locus[f];
        }
        q.aim[i] = (float) g.vowel;
    }

    /** Before the first sound a singer is ready for it: tongue, lips and nose are in their places and the lungs begin to press.
        Whoever comes into the middle of a chant does not slide into it either. */
    void stand (Row& q, int i) const noexcept
    {
        auto& b = q.body;
        const auto at = [i] (Limb& x, float now) { x.half[i] = x.at[i] = now; };
        const bool hisses = b.folds.to[i] > 0.3f, bursts = hisses && b.way.to[i] <= 0.0f;
        at (b.push, (bursts ? 1.0f : kReady) * b.push.to[i]);
        at (b.folds, hisses ? (bursts ? b.folds.to[i] : 0.4f) : kApartAtFirst);
        at (b.way, hisses && ! bursts ? 0.3f : b.way.to[i]);
        at (b.mouth, b.mouth.to[i]);
        at (b.velum, b.velum.to[i]);
        at (b.dip, b.dip.to[i]);
        at (b.aside, q.aside[ChantPlan::comingIn][i]);
        at (b.jaw, b.jaw.to[i]);
        for (int f = 0; f < 3; ++f) { at (b.pull[f], b.pull[f].to[i]); q.locus[f][i] = q.locusTo[f][i]; }
        b.pressed[i] = bursts ? 0.9f * b.push.to[i] : 0.0f;
        b.swing[i]   = ! hisses && b.mouth.to[i] < 1.0f ? kSwingsAlready : b.firm[i];      // (behind a D, an M or an L the voice is there at once)
        at (b.nose, b.nose.to[i]);
        q.closed[i]  = b.nose.to[i];
        q.velum[i]   = b.velum.to[i];
    }

    /** Four bodies speak for one block.

        The lungs press. While the way out is open all of that pressure stands across the folds. Where the tongue or the lips leave
        little or no way, air gathers behind them: it presses back, the folds get less, and the voice sinks in pitch and dies away.
        What has gathered rushes out through the narrow place, as a hiss for as long as it is narrow, or as a puff when it opens.

        The folds swing by themselves once there is more pressure across them than they need, which is the more the further they
        are apart. The swing grows from next to nothing, by so much in every cycle, until it holds the balance. Folds that swing
        wide slam shut: the voice is bright. Folds that hardly swing, or do not meet, close softly: it is dull, and breath goes
        along with it. So a voice does not come in or go like a fader: it changes its colour as it does. */
    Spoken utter (Row& q, const Moment& m) noexcept
    {
        auto& b = q.body;
        const Four push = move (b.push, of (b.pushBy)), folds = move (b.folds, of (b.foldsBy)), way = move (b.way, of (b.wayBy)), mouth = move (b.mouth, of (b.wayBy)),
                   velum = move (b.velum, noseBy), dip = move (b.dip, dipsBy);
        move (b.jaw, jawBy);
        for (int f = 0; f < 3; ++f)
        {
            move (b.pull[f], of (b.pullBy));
            (of (q.locus[f]) + (of (q.locusTo[f]) - of (q.locus[f])) * shutsBy).to (q.locus[f]);
        }
        const Four closed = move (b.nose, closesBy);
        closed.to (q.closed);
        velum.to (q.velum);

        // ---- Air -------------------------------------------------------------------------------
        const Four in = 0.05f + 0.3f * folds, in2 = in * in, out = way + 0.5f * velum, narrow = kNarrow / (kNarrow + way * way);
        const Four wants = push * in2 / (in2 + out * out), before = of (b.pressed), fills = lesser (1.0f, m.dt * (10.0f + 180.0f * folds));
        const Four pressed = before + (wants - before) * (fills + whereUnder (wants, before, givesWay - fills));
        pressed.to (b.pressed);
        const Four across = greater (0.0f, push - pressed);

        // ---- Folds -----------------------------------------------------------------------------
        const Four gap = folds + kGapMan * of (b.rest) + of (q.woman) * (kGapWoman + 0.6f * kGapWoman * of (b.rest)), drive = (across - 0.12f - 1.3f * gap) * (1.0f / 0.88f);
        Four s = of (b.swing);
        s = between (kStill, s + s * (drive - s) * std::min (0.5f, m.dt * (130.0f + 0.55f * m.f0)), 1.6f);
        s.to (b.swing);
        const Four a = (root (s) - 0.1f) * (1.0f / 0.9f), loosely = lesser (1.0f, gap / (a + 0.05f));      // (0.1: the root of kStill)

        Spoken w;
        w.voice  = a * root (across) * (1.0f - 0.3f * loosely) * mouth * (1.0f - kHandsOver * closed * (1.0f - closed));      // (between mouth and nose neither lets much of it out)
        w.touch  = (1.15f + 0.17f * of (q.woman)) * (0.08f + a * (0.5f + 0.42f * a)) * (1.0f - 0.55f * loosely) * (1.0f - 0.8f * narrow * (1.0f - velum));
        w.loose  = loosely;
        w.breath = greater (0.0f, across * gap * (1.0f - narrow) - kUnheard);
        w.rush   = greater (0.0f, of (b.bite) * pressed * root (pressed * way) - kUnheard);
        w.shaky  = 1.0f + 2.0f * greater (0.0f, 0.8f - a);
        // (a singer hears that the note is not right only while there is a voice to hear)
        const Four aside = move (b.aside, asideBy * lesser (1.0f, 3.0f * a));
        w.cents  = m.loose * aside - dip - 150.0f * pressed + 40.0f * (push - 1.0f) + 120.0f * folds;

        // (while tongue and lips are on their way their throats are looked at twice as often as in a held vowel)
        Four far = abs (of (q.aim) - of (q.vowel)) + abs (of (b.nose.to) - closed) + abs (of (b.velum.to) - velum) + abs (of (b.jaw.to) - of (b.jaw.at));
        for (int f = 0; f < 3; ++f) far = far + abs (of (b.pull[f].to) - of (b.pull[f].at));
        q.moving = far.sum() > 0.05f;

        const bool done = *std::min_element (q.gesture, q.gesture + kFour) + 1 >= plan.size() && (w.voice + w.breath + w.rush).sum() <= 0.0f;
        q.quiet = done ? q.quiet + m.dt : 0.0f;
        return w;
    }

    /** Four throats: where the formants are now, and the numbers of their resonators. */
    void tune (Row& q, int r, Moment& m, Four mouthOpen, Four slow, Four loud, Four moved) noexcept
    {
        const Four at = between (-0.12f, of (q.vowel), 1.12f);
        const Four hum = between (0.0f, mix (of (q.hum[0]), of (q.hum[1]), at), 1.0f);
        const Four closed = greater (hum, of (q.closed)), velum = greater (greater (hum, of (q.velum)), m.nose);
        closed.to (q.shut);
        const float person = std::min (1.0f, m.loose);
        const float f0 = m.f0, perHz = kTwoPi / sr, perWidth = kPi / sr;
        const Four opens = between (0.0f, (0.7f - of (chanting ? q.body.pull[0].at : q.pull)) * 5.0f, 1.0f);              // (a consonant keeps the mouth small; as soon as it lets go the mouth opens)
        const bool strays = ((block + r) & (kStrayTicks - 1)) == 0;
        Four below = 0.0f, belowIt = 0.0f;
        for (int f = 0; f < kFormants; ++f)
        {
            Four hz = mix (of (q.hz[0][f]), of (q.hz[1][f]), at), bw = mix (of (q.bw[0][f]), of (q.bw[1][f]), between (0.0f, at, 1.0f));
            // The mouth: opening it raises the first formant most, closing it and rounding the lips lowers them all.
            hz = hz * exp2Of (greater (0.0f, mouthOpen) * VoicesNote::kMouthUp[f] + lesser (0.0f, mouthOpen) * VoicesNote::kMouthDown[f]);
            bw = bw * (1.0f + 0.25f * mouthOpen) * (f == 0 ? 1.0f : 1.2f - 0.4f * m.effort);
            // (Ooh and Uuh: breath would ring in a first formant that low)
            if (chanting) hz = hz * (1.0f + m.loose * kStray[std::min (f, 2)] * stray (q, f, strays));
            if (chanting && f >= 3) bw = bw * (1.0f + kWomanDull[f - 3] * of (q.woman));
            if (f == 0) ((1.0f - 0.65f * between (0.0f, (460.0f - hz) * (1.0f / 150.0f), 1.0f)) * (1.0f - 1.2f * m.lowNote)).to (q.covered);
            // Nobody holds a vowel still: jaw and tongue drift, and move a little with the vibrato.
            hz = hz * (f == 0 ? 1.0f + person * (0.08f * loud + 0.006f * moved) : f == 1 ? 1.0f + person * (0.045f * slow - 0.055f * loud + 0.004f * moved) : 1.0f + person * 0.03f * slow);
            // The vowel opens on a high note, and a first formant that has to follow the note pushes the others up.
            const float apart = f == 1 ? 1.25f : f == 2 ? 1.15f : 1.06f, noseBw = std::max (kNoseBw[f], f0 * 0.25f);
            const Four  noseHz = kNoseHz[f] * of (q.nose);
            Four vowel = greater (hz, f == 0 ? Four (f0 * 1.02f) : below * apart);
            below = vowel;
            bw = greater (bw, f0 * (f == 0 ? 0.3f : 0.2f));
            // (how loud a note is follows the vowel alone: a consonant that is on its way to it must not be made up for, see even)
            if (f < 3) { mix (vowel, noseHz, hum).to (q.nowHz[f]); mix (bw, Four (noseBw), hum).to (q.nowBw[f]); }
            if (talking)
            {
                if (f < 3 && m.con->locus[f] > 0.0f)
                {
                    float now[kFour];
                    hz.to (now);
                    for (int i = 0; i < kFour; ++i) if (q.pull[i] > 1.0e-3f) now[i] *= std::pow (m.con->locus[f] * (1.0f + 0.035f * person * q.throat[i]) / now[i], q.pull[i]);
                    hz = of (now);
                }
                vowel = greater (hz, f == 0 ? f0 * 1.02f * opens : belowIt * apart);
                belowIt = vowel;
            }
            else if (chanting)
            {
                if (f < 3) hz = hz + (of (q.locus[f]) * of (q.nose) - hz) * of (q.body.pull[f].at);     // (a smaller head has them all higher up)
                vowel = greater (hz, f == 0 ? f0 * 1.02f * opens : belowIt * apart);
                belowIt = vowel;
            }
            // Lips shut: the voice stays in the nose, whose resonances are few, low and dull.
            hz = mix (vowel, noseHz, closed);
            bw = mix (bw, Four (noseBw), closed);
            if (f == 0 && chanting)
            {
                // (the first resonance rings while the folds are shut and is damped while they are open: together as wide as before)
                (bw * (perWidth * kOpenDamps)).to (q.damp);
                bw = bw * kShutRings;
            }

            // Klatt's resonator, unity at 0 Hz, from numbers that stay exact for low formants at high sample rates
            const Four w = lesser (hz * perHz, 2.7f), w2 = w * w, x = bw * perWidth;
            const Four rise = w2 * (0.5f - w2 * (0.041666667f - w2 * (0.0013888889f - w2 * (2.4801587e-5f - w2 * (2.7557319e-7f - w2 * 2.0876757e-9f)))));      // 1 - cos w
            const Four e = x * (1.0f - x * (0.5f - x * (0.16666667f - x * 0.041666667f))), rr = 1.0f - e;                                                      // 1 - exp (-x)
            (e * e + 2.0f * rr * rise).to (q.a[f]);
            (2.0f * rr * (1.0f - rise)).to (q.b[f]);
            (-1.0f * rr * rr).to (q.c[f]);
        }
        nose (q, m, closed, velum, person);
        if (chanting) aboveTheThroat (q);
    }

    /** Something that wanders about for ever, one for every formant of every singer: up to some six times a second, standard deviation 1. */
    Four stray (Row& q, int f, bool goesOn) noexcept
    {
        Four now = of (q.stray[f]);
        if (goesOn)
        {
            now = now + strayBy * (Four::from (whiteNoise().data() + (dice.nextU32() >> 18)) - now);
            now.to (q.stray[f]);
        }
        return strayUp * now;
    }

    /** Above the five formants a throat has a gap, and then one more broad resonance: what is left of the voice up there goes through that. */
    void aboveTheThroat (Row& q) noexcept
    {
        const Four hz = lesser (kTopHz * of (q.nose) * (1.0f + 0.08f * of (q.formantOff[4])), sr * 0.42f);
        const Four w = hz * (kTwoPi / sr), w2 = w * w, half = 0.5f * w * (1.0f / kTopQ);
        const Four cosine = 1.0f - w2 * (0.5f - w2 * (0.041666667f - w2 * (0.0013888889f - w2 * 2.4801587e-5f))), rr = (1.0f - half) / (1.0f + half);
        (0.5f * (1.0f - rr)).to (q.topA);
        ((1.0f + rr) * cosine).to (q.topB);
        (-1.0f * rr).to (q.topC);
    }

    /** The nose: a pole and a zero that lie on each other while it is shut off. */
    void nose (Row& q, Moment& m, Four closed, Four velum, float person) noexcept
    {
        const bool wants = velum.sum() > 1.0e-4f || closed.sum() > 1.0e-4f;
        if (! wants && ! q.nasal) return;
        if (! q.nasal)                                     // (it opens: its past is that of the voice, since nothing has been taken out yet)
            for (int i = 0; i < kFour; ++i) { q.nx1[i] = q.ny1[i] = q.y1[kFormants - 1][i]; q.nx2[i] = q.ny2[i] = q.y2[kFormants - 1][i]; }
        q.nasal = wants;
        const Four own = of (q.nose) * (1.0f + 0.03f * person * of (q.kind));
        const Four poleHz = mix (270.0f, kShutPole, closed) * own, poleBw = mix (100.0f, 350.0f, closed);
        const Four zeroHz = mix (mix (270.0f, 450.0f, velum), chanting ? of (q.gap) : Four (m.tongue ? kGapTongue : kGapLips), closed) * own, zeroBw = mix (100.0f, 150.0f, closed);
        auto section = [this] (Four hz, Four bw, Four& one, Four& two) noexcept
        {
            const Four w = hz * (kTwoPi / sr), w2 = w * w, x = bw * (kPi / sr);
            const Four rise = w2 * (0.5f - w2 * (0.041666667f - w2 * (0.0013888889f - w2 * 2.4801587e-5f))), e = x * (1.0f - x * (0.5f - x * 0.16666667f)), rr = 1.0f - e;
            one = 2.0f * rr * (1.0f - rise);
            two = -1.0f * rr * rr;
            return e * e + 2.0f * rr * rise;               // what is left at 0 Hz
        };
        Four p1, p2, z1, z2;
        const Four atPole = section (poleHz, poleBw, p1, p2), atZero = section (zeroHz, zeroBw, z1, z2);
        (atPole / atZero).to (q.g);
        p1.to (q.p1); p2.to (q.p2); z1.to (q.z1); z2.to (q.z2);
    }

    /** How loud will these notes be through these throats? Singers even that out without thinking (see VoicesNote::evenGain). */
    Four evenGain (const Row& q, const Moment& m, const Four* formants, const Four* widths) const noexcept
    {
        Four power = 0.0f, inv[3], broad[3];
        for (int f = 0; f < 3; ++f)
        {
            inv[f] = 1.0f / formants[f];
            const Four x = widths[f] * inv[f];
            broad[f] = x * x;
        }
        const Four top = 1.0f + m.shelf + kWomanShelf * of (q.woman), lifted = top * top;
        for (int h = 1; h <= 12; ++h)
        {
            const float hz = m.f0 * (float) h, t1 = hz / m.tiltHz, t2 = hz / m.roundHz, t3 = hz * 0.001f;
            if (hz > 5000.0f) break;
            Four through = (h == 1 ? 0.45f : 1.0f) * (1.0f + lifted * (t3 * t3)) / ((float) (h * h) * (1.0f + t1 * t1) * (1.0f + t2 * t2) * (1.0f + t3 * t3));
            for (int f = 0; f < 3; ++f)
            {
                const Four x = hz * inv[f], x2 = x * x, d = 1.0f - x2;
                through = through / (d * d + x2 * broad[f]);
            }
            power = power + through;
        }
        float is[kFour];
        power.to (is);
        for (auto& x : is) x = clampf (std::pow (std::max (x, 1.0e-6f), -0.5f * VoicesNote::kEvenOut), 0.05f, 5.0f);
        return of (is);
    }
    void even (Row& q, const Moment& m, bool begins) noexcept
    {
        const Four hz[3] = { of (q.nowHz[0]), of (q.nowHz[1]), of (q.nowHz[2]) }, bw[3] = { of (q.nowBw[0]), of (q.nowBw[1]), of (q.nowBw[2]) };
        evenGain (q, m, hz, bw).to (q.evenTo);
        if (! begins) return;
        of (q.evenTo).to (q.even);
        if (! talking && ! chanting) return;
        const Four nose = of (q.nose), shut[3] = { kNoseHz[0] * nose, kNoseHz[1] * nose, kNoseHz[2] * nose }, dull[3] = { std::max (kNoseBw[0], m.f0 * 0.25f), std::max (kNoseBw[1], m.f0 * 0.25f), std::max (kNoseBw[2], m.f0 * 0.25f) };
        evenGain (q, m, shut, dull).to (q.evenShut);
    }

    /** Folds, lungs and throats of four singers. words: they chant (a held note does not need all of that). */
    template <bool words> void sing (Row& q, const Moment& m, const Folds& g, Four* out, int n) noexcept
    {
        const float* hissing = whiteNoise().data() + (dice.nextU32() >> 18);      // (one of 2^14 places)
        Four phase = of (q.phase), jit = of (q.jit), lp1 = of (q.lp1), lp2 = of (q.lp2), low = of (q.low), high = of (q.high), air1 = of (q.air1), air2 = of (q.air2);
        Four amp = of (q.amp), air = of (q.air), band = of (q.band);
        Four y1[kFormants], y2[kFormants], a[kFormants], b[kFormants], c[kFormants];
        for (int f = 0; f < kFormants; ++f) { y1[f] = of (q.y1[f]); y2[f] = of (q.y2[f]); a[f] = of (q.a[f]); b[f] = of (q.b[f]); c[f] = of (q.c[f]); }
        const Four round = m.round, shelfBy = m.shelfA, shelf = g.shelf, shaky = words ? g.shaky : Four (m.jitter), shimmer = m.shimmer, shineBy = shineA, up = airHigh, down = airLow;
        const Four damp = of (q.damp), topA = of (q.topA), topB = of (q.topB), topC = of (q.topC);
        Four t1 = of (q.t1), t2 = of (q.t2), u1 = of (q.u1), u2 = of (q.u2);

        for (int j = 0; j < n; ++j)
        {
            // The flow through the folds over one cycle is x^2 - x^3 while they are open; what leaves the mouth is its
            // slope. It snaps shut, and that one step is band-limited like a saw's.
            const Four hiss = Four::from (hissing + j * kFour), x = phase * g.over;
            const Four flow = whereUnder (x, 1.0f, 6.75f * x * x * (1.0f - x));
            Four y = whereUnder (x, 1.0f, x * (2.0f - 3.0f * x)), after = phase - g.open;
            after = after + whereUnder (after, 0.0f, 1.0f);
            const Four b1 = greater (0.0f, 1.0f - after * g.inv), b2 = greater (0.0f, 1.0f - (1.0f - after) * g.inv);
            y = y + 0.5f * (b2 * b2 - b1 * b1);
            // (no two cycles are alike, but each is close to the one before)
            const Four next = phase + g.inc * (1.0f + jit), round1 = whole (next);
            phase = next - round1;
            jit = jit + round1 * (words ? 0.45f : 0.1f) * (hiss * shaky - jit);

            lp1 = lp1 + g.tilt * (y * (1.0f + jit * shimmer) - lp1);
            lp2 = lp2 + round * (lp1 - lp2);
            low = low + shelfBy * (lp2 - low);
            amp = amp + g.ampStep;
            air = air + g.airStep;
            band = band + g.bandStep;
            Four voice = (lp2 + shelf * (lp2 - low)) * amp;
            if constexpr (words) voice = voice + hiss * 1.0e-18f;      // (behind an S or a T there is no voice at all: numbers that die away to nothing are slow)
            high = high + shineBy * (voice - high);
            // Breath: through the same throat, leaning on the cycle of the folds; and the band of it that nothing holds back
            air1 = air1 + up * (hiss - air1);
            air2 = air2 + down * (air1 - air2);
            Four v = words ? voice + (kDull * hiss + kRough * (air1 - air2)) * (0.35f + 1.1f * flow) * air + 1.0e-18f
                           : voice + hiss * (0.8f + 0.2f * flow) * air + 1.0e-18f;
            Four over;
            if constexpr (words)
            {
                const Four x0 = voice - high, u = topA * (x0 - t2) + (topB * u1 + topC * u2);
                t2 = t1; t1 = x0;
                u2 = u1; u1 = u;
                over = u * g.shine + (air1 - air2) * band;
                const Four rings = 1.0f - damp * flow;
                y1[0] = y1[0] * rings;
                y2[0] = y2[0] * rings;
            }
            else over = (voice - high) * g.shine + (air1 - air2) * band;
            for (int f = 0; f < kFormants; ++f)
            {
                const Four w = a[f] * v + (b[f] * y1[f] + c[f] * y2[f]);
                y2[f] = y1[f];
                y1[f] = w;
                v = w;
            }
            out[j] = v + over;
        }

        phase.to (q.phase); jit.to (q.jit); lp1.to (q.lp1); lp2.to (q.lp2); low.to (q.low); high.to (q.high); air1.to (q.air1); air2.to (q.air2);
        amp.to (q.amp); air.to (q.air); band.to (q.band);
        if (words) { t1.to (q.t1); t2.to (q.t2); u1.to (q.u1); u2.to (q.u2); }
        for (int f = 0; f < kFormants; ++f) { y1[f].to (q.y1[f]); y2[f].to (q.y2[f]); }
    }

    /** What rushes through the narrow place between tongue or lips and the teeth, in a chant. It does not pass the throat. */
    void rushOut (Row& q, Four rush, Four* out, int n) noexcept
    {
        Four loud = of (q.body.rush);
        rush.to (q.body.rush);
        if ((loud + rush).sum() < 1.0e-6f) return;
        const float* hissing = whiteNoise().data() + (dice.nextU32() >> 18);
        const Four g = of (q.noiseG), k = of (q.noiseK), a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, in = 1.5f * loudness * k, step = (rush - loud) * (1.0f / (float) n);
        Four s1 = of (q.s1), s2 = of (q.s2);
        for (int j = 0; j < n; ++j)
        {
            loud = loud + step;
            const Four v3 = Four::from (hissing + j * kFour) * loud - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + g * v1;
            s1 = 2.0f * v1 - s1;
            s2 = 2.0f * v2 - s2;
            out[j] = out[j] + v1 * in;
        }
        s1.to (q.s1); s2.to (q.s2);
    }

    void goThroughNose (Row& q, Four* x, int n) noexcept
    {
        const Four g = of (q.g), p1 = of (q.p1), p2 = of (q.p2), z1 = of (q.z1), z2 = of (q.z2);
        Four x1 = of (q.nx1), x2 = of (q.nx2), y1 = of (q.ny1), y2 = of (q.ny2);
        for (int j = 0; j < n; ++j)
        {
            const Four y = g * (x[j] - z1 * x1 - z2 * x2) + (p1 * y1 + p2 * y2);
            x2 = x1; x1 = x[j];
            y2 = y1; y1 = y;
            x[j] = y;
        }
        x1.to (q.nx1); x2.to (q.nx2); y1.to (q.ny1); y2.to (q.ny2);
    }

    /** The burst of a consonant and the hiss of S and Sh: noise that does not pass the throat. */
    void speakNoise (Row& q, const Moment& m, Four base, Four* out, int n) noexcept
    {
        const float* hissing = whiteNoise().data() + (dice.nextU32() >> 18);
        const Four g = std::tan (kPi * std::min (m.con->noiseHz, sr * 0.45f) / sr), k = 1.0f / std::max (0.3f, m.con->noiseQ);
        const Four a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, loud = base * (1.5f * k * loudness), hiss = 0.25f * of (q.hissTo);
        Four s1 = of (q.s1), s2 = of (q.s2), burst = of (q.burst), burstTo = of (q.burstTo), hissing1 = of (q.hissing);
        for (int j = 0; j < n; ++j)
        {
            burstTo = burstTo * burstFalls;
            burst = burst + noiseRises * (burstTo - burst);
            hissing1 = hissing1 + noiseRises * (hiss - hissing1);
            const Four v3 = Four::from (hissing + j * kFour) - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + g * v1;
            s1 = 2.0f * v1 - s1;
            s2 = 2.0f * v2 - s2;
            out[j] = out[j] + v1 * loud * (burst + hissing1);
        }
        s1.to (q.s1); s2.to (q.s2); burst.to (q.burst); burstTo.to (q.burstTo); hissing1.to (q.hissing);
    }

    // The voice in the nose with the lips shut, as four people hummed it: where its resonances are, how wide, and where the
    // mouth, shut off, takes its gap out of it (lips, tongue). kNoseSize: basses, tenors, altos, sopranos.
    static constexpr float kNoseHz[kFormants] = { 275.0f, 1750.0f, 3050.0f, 3600.0f, 4050.0f }, kNoseBw[kFormants] = { 175.0f, 650.0f, 470.0f, 380.0f, 250.0f };
    static constexpr float kNoseSize[ChoirBus::kParts] = { 0.96f, 1.0f, 1.07f, 1.11f };
    static constexpr float kShutPole = 980.0f, kGapLips = 910.0f, kGapTongue = 1650.0f, kThroughNose = 0.45f;

    float sr = 48000.0f, controlDt = 0.0f, loudness = 1.0f;
    float lungsBy = 1.0f, foldsBy = 1.0f, noseBy = 1.0f, dipsBy = 1.0f, asideBy = 1.0f, strayBy = 1.0f, strayUp = 1.0f, jawBy = 1.0f, givesWay = 1.0f, closesBy = 1.0f;
    float slowly = 1.0f, slowBy = 1.0f, quickBy = 1.0f, loudBy = 1.0f, comes = 1.0f, gains = 1.0f, letsGo = 1.0f, settles = 1.0f, puffs = 1.0f, evens = 1.0f, speaks = 1.0f, parts = 1.0f, shutsBy = 1.0f, velumBy = 1.0f;
    float shelfA = 0.1f, shineA = 0.5f, airHigh = 0.5f, airLow = 0.3f, burstFalls = 0.99f, noiseRises = 0.01f;
    std::array<Row, (size_t) kRows> rows;
    float seconds = 0.0f, pitchSlow = 60.0f, crowd = 0.0f, left = 1.0f, right = 1.0f, letGo = 0.0f, wasLevel = 0.0f, releasedAt = 0.0f, glide = 0.0f, bright = 0.0f;
    int   block = 0, live = 0, turn = 0;
    bool  joined = false, gone = false, talking = false;
    ChantPlan plan;                    // what this note chants, if it does
    bool  chanting = false, anew = true, spent = false;      // spent: everybody has sung their last
    float clock = 0.0f;                // seconds since its key, or since the first key of its chord
    float trimDb = 0.0f, spoken = 1.0f;
    Random dice;
};

//==============================================================================
/** The places of the choir and the room around them. One for all notes. */
class ChoirStage
{
public:
    static constexpr int kParts = ChoirBus::kParts, kRisers = ChoirBus::kRisers, kPlaces = ChoirBus::kPlaces;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        size_t size = 64;
        while ((float) size < sr * 0.1f + (float) kControlBlock) size <<= 1;
        mask = size - 1;
        for (auto& part : place) for (auto& row : part) for (auto& p : row) p.prepare (size);
        tailBlocks = (int) (0.12f * sr / (float) kControlBlock);
        duller = 1.0f - std::exp (-kTwoPi * 4200.0f / sr);
        width.prepare (sr);
        build();
        reset();
    }

    void reset() noexcept
    {
        for (int part = 0; part < kParts; ++part)
            for (int row = 0; row < kRisers; ++row) { clearRow (part, row); tail[part][row] = 0; }
        at = 0;
        width.reset();
    }

    /** True while something of the choir is still to be heard. */
    bool rings() const noexcept
    {
        for (auto& part : tail) for (int t : part) if (t > 0) return true;
        return false;
    }

    /** True while there is somebody on the stage, or something of them still to be heard. */
    bool sounds (const ChoirBus& bus) const noexcept
    {
        for (auto& part : bus.used) for (bool u : part) if (u) return true;
        return rings();
    }

    /** Adds what left and right hear of the choir into outL / outR. wide: 0 everybody in the middle .. 1 as they stand. */
    void process (const ChoirBus& bus, float wide, float* outL, float* outR, int n) noexcept
    {
        float l[kControlBlock] = {}, r[kControlBlock] = {};
        for (int part = 0; part < kParts; ++part)
            for (int row = 0; row < kRisers; ++row)
            {
                if (bus.used[part][row]) tail[part][row] = tailBlocks;
                else if (tail[part][row] == 0) continue;
                else if (--tail[part][row] == 0) { clearRow (part, row); continue; }
                for (int d = 0; d < kPlaces; ++d)
                {
                    float x[kControlBlock];
                    for (int j = 0; j < n; ++j) x[j] = bus.used[part][row] ? bus.x[part][row][j * kPlaces + d] : 0.0f;
                    place[part][row][d].process (x, duller, mask, at, l, r, n);
                }
            }
        at += (size_t) n;
        width.add (l, r, wide, outL, outR, n);
    }

private:
    // How far to either side a part stands, how far in front of the row its first riser is, how far apart the two microphones are (metres)
    static constexpr float kFar[kParts] = { 2.2f, 2.2f, 3.0f, 3.0f }, kDeep[kParts] = { 1.7f, 1.6f, 0.0f, 0.1f }, kMics[kParts] = { 0.45f, 0.45f, 0.6f, 0.6f };

    /** Where everybody stands (see StagePlaces.h for what the two microphones hear of it). */
    void build()
    {
        constexpr StagePlace::Hall kHall { -8.6f, 9.7f, 9.9f, 7.9f, { 1.0f, 0.7f, 0.7f, -0.55f, 0.6f, -0.45f, 0.45f, -0.4f } };
        for (int part = 0; part < kParts; ++part)
            for (int row = 0; row < kRisers; ++row)
            {
                float heard[2] = { 0.0f, 0.0f };
                for (int d = 0; d < kPlaces; ++d)
                    place[part][row][d].stand (ChoirNote::kSide[part][row][d] * kFar[part], 3.3f + kDeep[part] + 0.9f * (float) row + 0.11f * (float) d,
                                               kMics[part], kHall, sr, 1.0f / (float) kPlaces, heard);
                // (sopranos are louder on the left, altos on the right, but not by all that the microphones make of it)
                for (auto& p : place[part][row])
                    for (int side = 0; side < 2; ++side) p.louder (side, std::pow (heard[side], -0.3f));
            }
    }

    void clearRow (int part, int row) noexcept { for (auto& p : place[part][row]) p.clear(); }

    StagePlace place[kParts][kRisers][kPlaces];
    StageWidth width;
    int    tail[kParts][kRisers] = {}, tailBlocks = 360;
    size_t mask = 0, at = 0;
    float  sr = 48000.0f, duller = 1.0f;
};

} // namespace jousimies::dsp
