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

    A note can also be a short chant (Chants.h). Then every singer goes through
    its sounds on a clock of their own, and the group meets on the vowels.

    No samples, no wavetables: pulses, noise and resonators only.
  ==============================================================================
*/
#pragma once

#include "ChantLife.h"
#include "ChantMouth.h"
#include "ChantSingers.h"
#include "Chants.h"
#include "ChantTrims.h"
#include "Four.h"
#include "StagePlaces.h"
#include "Voices.h"
#include <array>
#include <iterator>
#include <utility>
#include <vector>

namespace jousimies::dsp
{

/** What singers send to the stage in one block of so many samples. */
template <int kLong>
struct ChoirBusOf
{
    static constexpr int kParts = 4, kRisers = 2, kPlaces = 4;      // 0 basses, 1 tenors, 2 altos, 3 sopranos; the row in front, the row behind

    void begin() noexcept { for (auto& part : used) for (auto& u : part) u = false; }

    /** One row of a part: kPlaces numbers for every sample. Empty the first time a note asks for it in a block. */
    float* open (int part, int riser) noexcept
    {
        float* row = x[part][riser];
        if (! used[part][riser]) std::fill (row, row + kLong * kPlaces, 0.0f);
        used[part][riser] = true;
        return row;
    }

    float x[kParts][kRisers][kLong * kPlaces];
    bool  used[kParts][kRisers] = {};
};
/** The singers of all notes in one control block. */
using ChoirBus = ChoirBusOf<kControlBlock>;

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
/** The floor in front of somebody who chants, and the wall beside them: a little of the voice comes back from there a few milliseconds later. Nobody
    who sings stands quite still, and so the way there and back is never the same for long: every overtone gets a little louder and softer by
    itself, and with a vibrato it does so all the time. That is how all recorded voices sound, and one that stands nowhere at all sounds made. */
class ChantFloor
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        size_t size = 256;
        while ((float) size < sr * 0.022f) size <<= 1;
        ring.assign (size, 0.0f);
        mask = size - 1;
        high = 1.0f - std::exp (-kTwoPi * kHigh / sr);
        low  = 1.0f - std::exp (-kTwoPi * kLow / sr);
        clear();
    }
    void clear() noexcept
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        dull = deep = way[0] = way[1] = 0.0f;
    }
    void goOnFrom (const ChantFloor& before) noexcept
    {
        std::copy (before.ring.begin(), before.ring.end(), ring.begin());
        at = before.at;
        dull = before.dull;     deep = before.deep;
        way[0] = before.way[0]; way[1] = before.way[1];
    }
    /** n samples from here. person: where they stand, sways: how they lean at the moment (either way -1 .. 1), woman: 0 .. 1. Adds what comes back to both sides. */
    void process (const float* l, const float* r, float person, float sways, float woman, float* outL, float* outR, int n) noexcept
    {
        const float to[2] = { sr * kFirst * (1.0f + kStands * person + kLeans * sways), sr * kSecond * (1.0f - kStands * person - 0.7f * kLeans * sways) };
        if (way[0] <= 0.0f) std::copy (to, to + 2, way);
        const float less = 1.0f - kWomenLess * woman, gain[2] = { kFirstBack * less, kSecondBack * less };
        const float step[2] = { (to[0] - way[0]) / (float) n, (to[1] - way[1]) / (float) n };
        for (int j = 0; j < n; ++j)
        {
            dull += high * (0.5f * (l[j] + r[j]) - dull);
            deep += low * (dull - deep);
            ring[at & mask] = dull - deep;
            float back = 0.0f;
            for (int k = 0; k < 2; ++k)
            {
                way[k] += step[k];
                const size_t whole = (size_t) way[k];
                const float  part = way[k] - (float) whole, a = ring[(at - whole) & mask], b = ring[(at - whole - 1) & mask];
                back += gain[k] * (a + part * (b - a));
            }
            ++at;
            outL[j] += back;
            outR[j] += back;
        }
        if (std::abs (dull) + std::abs (deep) < 1.0e-15f) dull = deep = 0.0f;
    }

private:
    // Fitted to how far every overtone of 20 recorded singers wanders by itself, with a vibrato and without one (tools/bench/README.md).
    static constexpr float kFirst = 0.0061f, kSecond = 0.0143f;            // how much later it comes back from the floor and from the wall (seconds)
    static constexpr float kFirstBack = 0.34f, kSecondBack = 0.32f, kWomenLess = 0.38f;      // and how much of it (a woman's overtones lie further apart: less is enough)
    static constexpr float kStands = 0.16f, kLeans = 0.025f;               // how unlike two places are, and how far somebody leans (as a part of the way)
    static constexpr float kHigh = 2500.0f, kLow = 200.0f;                 // a floor swallows the highest, and the lowest goes around whoever stands there (Hz)
    std::vector<float> ring;
    size_t mask = 0, at = 0;
    float  sr = 48000.0f, high = 1.0f, low = 0.1f, dull = 0.0f, deep = 0.0f, way[2] = {};
};

//==============================================================================
/** The singers of one note, in rows of four. */
class ChoirNote
{
public:
    static constexpr int kFour = Four::kSize, kMaxFront = VoicesNote::kMaxSingers, kMaxBehind = 16;
    static constexpr int kRows = 6, kFormants = 5;
    static constexpr int kWordBlock = 2 * kControlBlock;      // see render
    static_assert (kFour == ChoirBus::kPlaces && kRows * kFour >= kMaxFront + kMaxBehind);

    void prepare (float sampleRate, int index) noexcept
    {
        sr = sampleRate;
        dice.setSeed (0x9B05688Cu ^ (0x1F83D9ABu * (uint32_t) (index + 1)));
        (void) whiteNoise();
        floor.prepare (sr);
        life.prepare (sr, 0x510E527Fu ^ (0x9E3779B9u * (uint32_t) (index + 1)));
        for (int r = 0; r < kRows; ++r) shades[(size_t) r].prepare (sr, 0x9B05688Cu ^ (0x9E3779B9u * (uint32_t) (index * kRows + r + 1)));
        loudness = std::sqrt (sr / 48000.0f);       // (white noise is spread over everything up to half the sample rate: this keeps the breath the same at any rate)
        learn ((float) kControlBlock / sr);
        ownGroup = index;
        seat (ownGroup);
        hardReset();
    }

    /** Who sits here. No two throats have the same shape, and every group has other people in it. */
    void seat (int group) noexcept
    {
        seated = group;
        for (int r = 0; r < kRows; ++r)
            for (int i = 0; i < kFour; ++i)
            {
                auto& q = rows[(size_t) r];
                Random person ((0x9E3779B9u * (uint32_t) (group * kRows * kFour + r * kFour + i + 1) ^ 0xB5297A4Du) | 1u);
                q.throat[i] = person.nextBipolar();
                q.kind[i]   = person.nextBipolar();
                for (int f = 0; f < kFormants; ++f)
                {
                    q.formantOff[f][i] = person.nextBipolar();
                    q.widthOff[f][i]   = person.nextBipolar();
                }
                // (what only a chant asks for comes last: so everybody stays who they were)
                q.tint[i] = person.nextBipolar();
                for (auto& vowel : q.vowelOff) for (auto& f : vowel) f[i] = person.nextBipolar();
            }
    }

    void hardReset() noexcept
    {
        for (auto& q : rows) q.clear();
        for (auto& s : shades) s.rest();
        life.rest();
        block = live = turn = ahead.due = 0;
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
        // (a melody is chanted by the same people from its first note to the last, whichever voice of the engine plays them)
        const int group = call.chant > 0 ? call.place : ownGroup;
        if (group != seated) seat (group);
        if (call.chant > 0 && fresh) floor.clear();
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
                if (call.chant > 0) { q.slowLeft[i] /= 2; q.quickLeft[i] /= 2; }      // (their blocks are twice as long)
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
        joined = carries = false;
        gone = false;
        swellsOn = swellsNow = 0.0f;
        glide = 0.0f;
        releasedAt = 0.0f;
        talking = false;
        chanting = call.chant > 0;
        if (chanting) learnBy (call, fresh);
    }

    /** Another key has just gone down, and the people who sing `before` go on to it on the same breath. They have one throat each: their voices
        and all that is under way in their mouths come along, sample by sample, and that note is over. (carryOnWith follows, in the first block.) */
    void takeOver (ChoirNote& before) noexcept
    {
        rows = before.rows;
        for (int r = 0; r < kRows && r * kFour < before.live; ++r) mouths[(size_t) r] = before.mouths[(size_t) r];
        floor.goOnFrom (before.floor);
        life = before.life;         lives = before.lives;     shades = before.shades;     swellsOn = before.swellsNow;
        ahead = before.ahead;
        seated = before.seated;     live = before.live;         crowd = before.crowd;           left = before.left;         right = before.right;
        pitchSlow = before.pitchSlow;   letGo = before.letGo;   bright = before.bright;         manner = before.manner;     colourNow = before.colourNow;
        spoken = before.spoken;     leaning = before.leaning;   yields = before.yields;         tuned = before.tuned;       tunedTo = before.tunedTo;
        sungAt = before.sungAt;     underWay = before.underWay;     swingsOn = before.swingsOn; effortNow = before.effortNow;   levelOff = before.wasLevel;     byNote = before.byNote;
        before.gone = before.spent = true;
        before.ahead.due = 0;
    }
    /** What they go on with. (Its carries is set, and it has what is left of the syllable before.) */
    void carryOnWith (const ChantCall& call) noexcept
    {
        seconds = releasedAt = glide = 0.0f;
        block = 0;
        joined = gone = talking = false;
        chanting = carries = true;
        for (int r = 0; r < kRows; ++r)
        {
            auto& q = rows[(size_t) r];
            auto& b = q.body;
            if (r * kFour < live) mouths[(size_t) r].remember (between (-1.0f, of (b.tongue.at), 1.0f), of (b.comes.at));
            of (q.even).to (q.evenWas);
            for (int i = 0; i < kFour; ++i)
            {
                b.comes.half[i] = b.comes.at[i] = b.comes.to[i] = 1.0f;
                b.tongue.half[i] = b.tongue.at[i] = b.tongue.to[i] = 0.0f;
            }
        }
        learnBy (call, false);
    }
    /** This note may be handed over to one of that word: it is on its last vowel, or was a moment ago. held: its key is still down. */
    bool canHandOver (const ChantCall& next, bool held) noexcept
    {
        if (! chanting || gone || spent) return false;
        if (next.free) return ! held && plan.canGoOn (clock);      // (nothing is settled by asking: if its part has a rest now, it ends by itself)
        if (comesNext.chant <= 0 || comesNext.chord != next.chord) return false;
        if (! wentOver && ((held && plan.waits (clock)) || ! goInto (comesNext))) return false;      // (its key may have gone up in the same moment)
        return clock < cameAt + kHandsOver;
    }
    /** It is known that the key of this note stays down for a while yet. */
    bool holdsOn() const noexcept { return chanting && lasts > clock + kStillJoins; }
    /** What stands behind the vowel it is on. */
    int leaves (Sound (&sounds)[ChantCall::kMostLeft]) const noexcept { return plan.behindIt (sounds); }
    /** These people can sing that note too. (Whoever was asked for by name can: there is always somebody next to them. By note it is a man or a woman.) */
    bool reaches (int note) const noexcept { return ! byNote || (rows[0].woman[0] > 0.5f ? note >= kWomanDownTo : note <= kManUpTo); }

    /** A chant that is over sings no more, whatever the key does. */
    bool isOver() const noexcept      { return chanting && (spent || clock > plan.over() + kLateChant); }
    /** The key is up: a last syllable that lasted as long as it did may end now. */
    void keyIsUp() noexcept
    {
        if (! chanting) return;
        if (plan.waits (clock) && comesNext.chant > 0 && clock < cameAt + kStillJoins && goInto (comesNext)) return;      // (a line on a keyboard: the next key was down a moment before this one was up)
        if (plan.waits (clock) && overtaken) { life.letGo(); closeNow(); return; }
        if (plan.letGo (clock)) { life.letGo(); lookAgain(); }
    }
    /** The next word is about to be sung. If this one is on its last vowel it goes over into that. Otherwise it is sung to its end, a
        little quicker and softer, but without a breath for the next one. If it is only the next syllable, they are the same mouths:
        this one ends, or does so as soon as its key is up (held: it is still down). True if this note has sung all it had to, and
        may fall silent. */
    bool nextWordComes (bool held, const ChantCall& next) noexcept
    {
        if (! chanting) return false;
        if (clock >= plan.wordOver()) return true;
        if (comesNext.chant == 0 || next.free) { comesNext = next; cameAt = clock; }      // (a note that is held under a melody is not what the melody goes on from)
        const bool stays = held && plan.waits (clock);
        if (! stays && goInto (next)) return false;
        plan.noBreath();
        lookAgain();
        overtaken = plan.isAlone();
        hurries = ! overtaken && ! plan.holds() && ! stays;
        if (overtaken && ! stays) closeNow();
        return false;
    }
    /** This note sings the last vowel of the word before the one that comes now: whoever sings that goes on from here. */
    bool isBefore (const ChantCall& next) const noexcept { return chanting && comesNext.chant > 0 && comesNext.chord == next.chord && (wentOver || plan.waits (clock)); }
    /** Told right after start: the same people have just sung another note, so many semitones away, and it is still in their throats.
        Nothing starts anew: their vibrato swings on, and the pitch gets here while the mouth is shut. */
    void carryOn (const ChoirNote& before, float semitonesAway) noexcept
    {
        for (int r = 0; r < kRows; ++r)
        {
            auto& q = rows[(size_t) r];
            const auto& was = before.rows[(size_t) r];
            for (auto x : { &Row::phase, &Row::vib, &Row::slowTo, &Row::slow1, &Row::slow2, &Row::quickTo, &Row::quick1, &Row::quick2, &Row::loudTo, &Row::loud1, &Row::loud2, &Row::rate, &Row::depth, &Row::own, &Row::open })
                std::copy (was.*x, was.*x + kFour, q.*x);
        }
        carried = clampf (semitonesAway, -kFarthest, kFarthest);
        swellsOn = before.swellsNow;
        life = before.life;
        lives = before.lives;
        if (&before != this) life.rest();      // (this mouth starts from silence: what still rings in the filters is the other one's, and dies away there)
    }
    /** Somebody comes in who goes on from this note while its key is still down (keys that overlap): one who sings alone gives way for a
        moment, so that it is one voice that goes there and not two. If the key stays down it was a second singer after all. */
    void stepsBack() noexcept { life.stepBack(); }
    /** It is singing a word that is not out yet. (A single syllable is never waited for.) */
    bool isInAWord() const noexcept { return chanting && ! spent && ! plan.isAlone() && clock < plan.wordOver(); }
    /** How far this note goes to meet the others of its chord, in cents (see ChantChord). */
    void tuneTo (float cents) noexcept { tunedTo = cents; }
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
        swellsOn = before.swellsNow;
        life = before.life;                    // (the voice sounds on in the middle of a wave: what colors it has to go on with it, filters and all)
        lives = before.lives;
        shades = before.shades;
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
        if (! chanting)
        {
            goOn (p, pitchIn, level, velocity01, vowelEnv, brighter, released, gainL, gainR, outL, outR, bus, n);
            return;
        }
        // Lungs, folds, tongue and lips take their time. So a chant goes on in blocks of its own, twice as long as the others, and
        // that is half the work. What is not due yet waits (see Ahead).
        for (int j = 0; j < n;)
        {
            if (ahead.due == 0)
            {
                std::fill (ahead.left, ahead.left + kWordBlock, 0.0f);
                std::fill (ahead.right, ahead.right + kWordBlock, 0.0f);
                ahead.bus.begin();
                goOn (p, pitchIn, level, velocity01, vowelEnv, brighter, released, gainL, gainR, ahead.left, ahead.right, ahead.bus, kWordBlock);
                ahead.due = kWordBlock;
            }
            const int from = kWordBlock - ahead.due, now = std::min (n - j, ahead.due);
            for (int i = 0; i < now; ++i) { outL[j + i] += ahead.left[from + i]; outR[j + i] += ahead.right[from + i]; }
            for (int part = 0; part < ChoirBus::kParts; ++part)
                for (int riser = 0; riser < ChoirBus::kRisers; ++riser)
                {
                    if (! ahead.bus.used[part][riser]) continue;
                    const float* x = ahead.bus.x[part][riser] + from * kFour;
                    float* to = bus.open (part, riser) + j * kFour;
                    for (int i = 0; i < now * kFour; ++i) to[i] += x[i];
                }
            ahead.due -= now;
            j += now;
        }
    }

private:
    template <typename Bus>
    void goOn (const VoicesParams& p, float pitchIn, float level, float velocity01, float vowelEnv, float brighter, bool released,
               float gainL, float gainR, float* outL, float* outR, Bus& bus, int n) noexcept
    {
        const float dt = (float) n / sr;
        if (dt != controlDt) learn (dt);
        const bool first = block == 0 && ! carries, turns = block == 0 && carries;      // (turns: the same people go on to another note)
        seconds += dt;
        clock += hurries ? kHurries * dt : dt;

        // ---- Who sings -------------------------------------------------------------------
        const int front  = std::clamp (std::min (p.singers, p.quality <= 0 ? 3 : p.quality == 1 ? 4 : kMaxFront), 1, kMaxFront);
        const int most   = p.quality <= 0 ? kMaxBehind / 2 : kMaxBehind;
        int behind = std::clamp (std::min ({ p.section, most, kChoir / std::max (1, p.notes) }), 0, kMaxBehind);
        if (chanting && behind > 0) behind = std::min (kInAChant, (front + behind + kFour - 1) / kFour * kFour) - front;      // (four cost as much as one: no row stays half empty)
        const int count  = front + behind, rowsNow = (std::max (live, count) + kFour - 1) / kFour;
        const float loose  = clampf (p.human, 0.0f, 1.0f) * 2.0f;                 // 1 at the usual 50 %
        bright = first && ! joined ? brighter : bright + (brighter - bright) * gains;
        singsNow = pitchIn;
        if (chanting) byNote = p.voiceType <= 0;
        if (block == 0 && chanting)
        {
            if (first && anew) { beginEvenly (count); tuned = tunedTo; }
            spokenTo = asLoudAsAll (pitchIn);
            if (first) { spoken = spokenTo; colourNow = colour; }
            // (from another note: the pitch sets out with the key, swings a little past the new one and settles on it, as a body on a spring does)
            if (turns) carried = clampf (sungAt - pitchIn, -kFarthest, kFarthest);
            underWay = underWay || carried != 0.0f;
            if (carried != 0.0f) setsOut = carried;
            const float passes = -std::log (std::min (kPasses, kPassesMost / std::max (0.01f, std::abs (carried))));
            comesToRest = passes / std::sqrt (kPi * kPi + passes * passes);
        }
        tuned += (tunedTo - tuned) * listens;
        const float presses = clampf (p.effort + (velocity01 - 0.7f) * 0.35f + kBrighter * bright, 0.0f, 1.0f);
        effortNow = carries ? effortNow + (presses - effortNow) * comes : presses;
        const float effort = effortNow;
        if (carries)
        {
            spoken += (spokenTo - spoken) * comes;
            colourNow += (colour - colourNow) * comes;
            levelOff = turns ? levelOff - level : levelOff - levelOff * comes;
            level += levelOff;
        }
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
        if (chanting)
        {
            const bool second = clock > plan.secondVowelAt() - 0.02f;
            leaning += (lean[second ? 1 : 0] - leaning) * gains;
            yields += ((hurries ? kYields : 1.0f) - yields) * yieldsBy;
            m.norm *= spoken * leaning * yields;
            const auto& to = kManner[count == 1 ? 0 : 1][plan.secondVowelAt() <= plan.firstVowelAt() ? 2 : second ? 1 : 0];
            const float by = first ? 1.0f : letsGo;
            for (auto [now, goal] : { std::pair<float&, float> { manner.strays, to.strays }, { manner.swells, to.swells }, { manner.leaks, to.leaks }, { manner.quick[0], to.quick[0] }, { manner.quick[1], to.quick[1] },
                                                                  { manner.bright[0], to.bright[0] }, { manner.bright[1], to.bright[1] } })
                now += (goal - now) * by;
        }
        const float pace = first && ! joined ? 1.0f : gains;
        left  += (gainL - left) * pace;
        right += (gainR - right) * pace;

        const float stage = clampf (p.stage, 0.0f, 1.0f), here = std::cos (stage * kPi * 0.5f), there = std::sin (stage * kPi * 0.5f);
        const float vary = chanting ? 1.0f : clampf (p.vibVariation, 0.0f, 1.0f) * 2.0f, together = std::min (1.0f, vary);
        // (up to the middle of the knob a voice with some air in it, from there on more and more of a whisper)
        const float whisper = std::max (0.0f, 2.0f * breath - 1.0f);
        const float breathBase = breath * (0.3f + 0.5f * (1.0f - effort)) * (1.0f + kWhisper * whisper * whisper);
        m.leak = manner.leaks * breathBase;
        m.draws = std::min (breathBase, breath) * std::sqrt (std::max (1.0f, crowd / (float) front));      // (whoever stands behind is not heard breathing: those in front do it for all)
        m.alone = count == 1;
        m.choir = clampf ((float) (count - 1) * (1.0f / 3.0f), 0.0f, 1.0f);
        const float unrest = chanting ? 1.0f - kCalmAlone * (1.0f - m.choir) : 1.0f;
        // (whoever sings alone has the vibrato of this kind of voice where the setting starts, a straight tone at nothing and the widest one at its end. It is wider in a loud voice)
        const float ownSwing = 0.75f + 0.5f * effort, turnedUp = clampf (p.vibratoCents * (1.0f / kUsualSwing), 0.0f, 1.0f), beyond = std::max (0.0f, p.vibratoCents - kUsualSwing) * (1.0f / (kMostSwing - kUsualSwing));
        const auto  who = (VoiceGender) std::clamp (p.gender, 0, (int) VoiceGender::count - 1);
        const float late = chanting ? 0.0f : (strength > 0.0f ? kLateTalking : kLate) * loose;      // (in a chant everybody has a clock of their own)

        Four nearL[kWordBlock], nearR[kWordBlock];
        for (int j = 0; j < n; ++j) nearL[j] = nearR[j] = 0.0f;
        bool near = false, stillTalking = false, silent = true;
        float swungNow = 0.0f, mostAway = 0.0f;
        int  last = 0;

        for (int r = 0; r < rowsNow; ++r)
        {
            auto& q = rows[(size_t) r];
            if (chanting && ! first && q.quiet > kRingsOut)
            {
                const float next = *std::min_element (q.next, q.next + kFour);      // (nothing of them is to be heard: they cost nothing until they go on)
                silent = silent && next >= ChantPlan::kNever;
                if (clock < next) continue;
                q.quiet = 0.0f;
            }
            silent = false;
            float wanted[kFour], hereTo[kFour], thereTo[kFour], further[kFour];
            for (int i = 0; i < kFour; ++i)
            {
                const int who1 = r * kFour + i;
                further[i] = who1 < front ? 0.0f : 1.0f;
                wanted[i]  = who1 < count ? 1.0f : 0.0f;
                hereTo[i]  = who1 < front ? here : 0.0f;
                thereTo[i] = who1 < front ? there : kBehind;
            }
            const bool joins = first || q.idle, goesOver = turns && ! q.idle;                  // (somebody who was not there a moment ago; somebody who was)
            q.idle = false;
            if (joins && ! first) for (int i = 0; i < kFour; ++i) q.present[i] = q.puffed[i] = 0.0f;      // (Section turned up under a held note: they come in from nothing)
            if (joins || goesOver || (! chanting && ((block + r) & 15) == 0)) cast (q, r, who, joins && ! joined, m);      // (whoever begins a word sings it to its end)
            if (joins) for (int i = 0; i < kFour; ++i) { q.away[i] = first ? carried : 0.0f; q.hurry[i] = 0.0f; }
            else if (goesOver) for (float& a : q.away) a += carried;
            if (goesOver)
            {
                Moment there = m;                                // (the mouth is made for the note they go to)
                there.f0 = f0Now;
                giveMouths (q, mouths[(size_t) r], there, false, false, true);
            }
            else if (joins && chanting) giveMouths (q, mouths[(size_t) r], m, first && anew);
            else if (chanting && ! q.gapes && ! q.sounds && plan.breathFrom() < plan.size() && *std::min_element (q.gesture, q.gesture + kFour) + 1 >= plan.breathFrom())
            {
                giveMouths (q, mouths[(size_t) r], m, false, true);
                q.gapes = q.idleMouth = true;
            }
            wander (q);

            // ---- Unrest: nobody holds a pitch, a level or a vowel still -----------------------
            const Four slow1 = of (q.slow1) + slowBy * (of (q.slowTo) - of (q.slow1)),    slow = of (q.slow2) + slowBy * (slow1 - of (q.slow2));
            const Four quick1 = of (q.quick1) + quickBy * (of (q.quickTo) - of (q.quick1)), quick = of (q.quick2) + quickBy * (quick1 - of (q.quick2));
            const Four loud1 = of (q.loud1) + loudBy * (of (q.loudTo) - of (q.loud1)),    loud2 = of (q.loud2) + loudBy * (loud1 - of (q.loud2));
            slow1.to (q.slow1); slow.to (q.slow2); quick1.to (q.quick1); quick.to (q.quick2); loud1.to (q.loud1); loud2.to (q.loud2);
            // (a word is begun the way it was meant. Only where it is held does the voice go its own way, and that of a trained singer hardly even then)
            const float steady = chanting ? kSteady + kLessSteady * m.choir * clampf ((clock - std::max (plan.firstVowelAt(), plan.secondVowelAt())) * (1.0f / kSteadyFor), 0.0f, 1.0f) : 1.0f;
            const Four loud = loud2 * std::min (1.0f, loose) * steady;

            // ---- Vibrato: everybody's own (the figures are those of VoicesNote) ------------------
            const Four since = seconds - late * of (q.entry), here1 = whereUnder (0.0f, since, 1.0f);
            if (chanting) for (int k = 0; k < 2; ++k) (of (q.swingsAs[k]) + changesBy * (of (q.swingsTo[k]) - of (q.swingsAs[k]))).to (q.swingsAs[k]);
            const Four turned = chanting ? dt * p.vibSpeed * of (q.speed) * of (q.swingsAs[1]) : dt * p.vibSpeed * p.vibratoRateHz * (1.0f + vary * (-0.067f + 0.356f * of (q.rate)));
            Four v = of (q.vib) + turned * (1.0f + 0.12f * together * slow);
            if (chanting) v = v + turned * ((kUnevenPace + kMenUneven * (1.0f - of (q.woman))) * quick);
            v = v - whole (v);
            v.to (q.vib);
            if (vary <= 0.0f) v = rows[0].vib[0];                // no variation: one vibrato for all
            const Four t = 2.0f * v - 1.0f, bow = 4.0f * t * (1.0f - abs (t)), sine = bow * (0.775f + 0.225f * abs (bow));
            const Four deep = (1.0f + vary * 1.25f * of (q.depth)) * (chanting ? m.choir : 1.0f);
            const Four woman = of (q.woman), begins = kSwingsFirst[0] + (kSwingsFirst[1] - kSwingsFirst[0]) * woman;
            const Four after = chanting ? begins + (1.0f - begins) * between (0.0f, (clock - std::max (plan.firstVowelAt(), plan.secondVowelAt()) - loose * of (q.apart[ChantPlan::secondVowel])) / (kSwingsBy[0] + (kSwingsBy[1] - kSwingsBy[0]) * woman), 1.0f)
                             : joined ? Four (1.0f) : between (0.0f, (since - p.vibratoDelay * (1.0f + vary * (-0.17f + 1.17f * of (q.delay)))) * (1.0f / 0.4f), 1.0f);
            Four wave = sine * after * after * (1.0f + 0.3f * together * loud);
            if (chanting)
            {
                // (no two swings are alike, and nobody's is a sine. Whoever goes on from another note still swings as they did there, and calms down to this one)
                const Four swung = carries ? greater (after, swingsOn) : after;
                if (r == 0) swungNow = 0.25f * swung.sum();
                wave = (sine + kLeansOver * of (q.widthOff[1]) * (sine * sine - 0.5f)) * swung * swung * (1.0f + kUnevenDepth * loud2);
            }
            if (p.vibBuilds > 0.0f)
            {
                // (the note comes first and the vibrato after it: a straight tone for a third of that time, then it grows. On the way from note to note some of it is left)
                const float vowelAt = chanting ? std::max (plan.firstVowelAt(), 0.0f) : 0.0f, stays = swellsOn * std::exp (-seconds * (1.0f / kSwingFades));
                const Four x = between (0.0f, ((chanting ? clock : seconds) - vowelAt - p.vibBuilds * (0.33f + 0.12f * (of (q.delay) - 0.5f))) * (1.0f / (0.67f * p.vibBuilds)), 1.0f), grown = greater (x * x * (3.0f - 2.0f * x), stays);
                if (r == 0) swellsNow = first1 (grown);
                wave = wave * grown;
            }
            const Four usual = 1.0f - (1.0f - kWomenCalmer) * woman, swing = chanting ? of (q.swings) * ((1.0f - m.choir) * ownSwing * of (q.swingsAs[0])) * (usual * turnedUp + (kWidestSwing - usual) * beyond) : Four (0.0f);      // (that of somebody who sings alone: in a choir they keep it to themselves, and all have what the setting says)
            Four moved = wave * lesser (1.5f, p.vibratoCents * (1.0f / 20.0f) * deep + swing * (1.0f / 20.0f));
            // (a trained voice swings in pitch. What that does to its level is up to where the overtones lie, and little else goes along: with some a bit with the pitch, with others against it)
            if (chanting) moved = moved * (kGoesAlong * (0.35f + 0.65f * of (q.widthOff[0])));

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
                if (joins || goesOver || std::abs (pitchSlow - q.swungAt) > 0.01f) findRegister (q, (ChantRegister) std::clamp (p.chantRegister, 0, kNumChantRegisters - 1));
                chant (q, m, further, (first && anew) || (joins && ! first));
                word = utter (q, m, mouths[(size_t) r], r, clampf (p.mouth, 0.0f, 1.0f) * 2.0f - 1.0f - 0.5f * letGo, slow * kRoams, loud2 * (kRoams * std::min (1.0f, loose)), moved);
            }

            // ---- What this note has of its own, if somebody sings alone (see ChantLife) --------------
            const bool alive = r == 0 && count == 1 && p.alive > 0.0f, onIt = chanting ? joinsOn : joined;
            if (alive)
            {
                if (! lives) life.clear();
                if (first || turns || ! lives) life.begin (onIt && lives, q.woman[0] > 0.5f, onIt || ! chanting ? 0.0f : plan.firstVowelAt() - clock, onIt ? -setsOut : 0.0f, chanting ? lasts : 0.0f);
                if (first && ! onIt) life.comesIn();
                if (chanting && first && ! joinsOn && plan.firstVowelAt() < 0.02f)
                {
                    auto& lungs = q.body.push;
                    lungs.at[0] += life.readiness() * p.alive * std::max (0.0f, lungs.to[0] - lungs.at[0]);
                    lungs.half[0] = lungs.at[0];
                }
                life.go (dt, p.alive, (first1 (wave) * p.vibratoCents * first1 (deep) + first1 (wave * swing)) * (1.0f / 50.0f), n);
                life.standsOn (q.woman[0] > 0.5f ? f0Now : 0.0f, p.alive, n);
            }
            if (r == 0) lives = alive;
            const bool shaded = count > 1 && p.alive > 0.0f;
            if (shaded) shades[(size_t) r].go (dt, p.alive, n, p.shades, r == 0);

            // ---- Pitch ----------------------------------------------------------------------------
            const Four restless = chanting ? kQuickChant * (manner.quick[0] + (manner.quick[1] - manner.quick[0]) * woman) : Four (kQuickCents);
            // (whoever only holds a vowel stands as near to the others as people do already)
            Four cents = shaded && chanting ? of (q.tune) * (kApartInChant * loose * ChantShades::apart (p.alive)) + loose * (unrest * (kSlowChant * ChantShades::drifts (p.alive) * slow + ChantShades::trembles (p.alive) * restless * quick))
                                              + leaving + wave * p.vibratoCents * deep + wave * swing
                       : (count > 1 ? of (q.tune) * ((chanting ? kApartInChant : kApart) * loose) : Four (0.0f)) + loose * (unrest * ((chanting ? kSlowChant : kSlowCents) * slow + restless * quick))
                       + leaving + wave * p.vibratoCents * deep + wave * swing - (joined || chanting ? Four (0.0f) : of (q.scoop) * settle * (kScoop * loose * ChantShades::scoops (p.alive)));
            if (chanting)
            {
                cents = cents + word.cents + std::min (1.0f, loose) * tuned;
                // (all of them together begin a little below the note, where the director wants it)
                const float risen = clampf ((clock - plan.firstVowelAt() + 0.03f) * (1.0f / kRises), 0.0f, 1.0f), left = (1.0f - risen) * (1.0f - risen) * (1.0f + 2.0f * risen);
                if (left > 0.0f && ! joinsOn && ! alive) cents = cents - (std::min (1.0f, loose) * below * left * (shaded ? ChantShades::scoops (p.alive) : 1.0f)) * mix (kBelow[0], kBelow[1], woman);
                // (or from the note they have just sung)
                if (underWay)
                {
                    const Four goes = between (0.0f, (clock - loose * of (q.apart[ChantPlan::firstVowel])) * 1.0e4f, dt), away = of (q.away), hurry = of (q.hurry);
                    const Four faster = hurry - (kLeaps * kLeaps * away + 2.0f * comesToRest * kLeaps * hurry) * goes, now = away + faster * goes;
                    faster.to (q.hurry);
                    now.to (q.away);
                    for (int i = 0; i < kFour; ++i) mostAway = std::max (mostAway, std::abs (q.away[i]) + 0.02f * std::abs (q.hurry[i]));
                    if (alive) mostAway = life.isThere() ? 0.0f : 1.0f, cents = cents + 100.0f * setsOut * life.wayLeft (setsOut);
                    else cents = cents + 100.0f * now;
                }
                if (alive) cents = cents + life.centsNow() + (wave * p.vibratoCents * deep + wave * swing) * (life.swingNow (p.alive) - 1.0f);
            }
            const Four inc = lesser (0.45f, f0Now / sr * exp2Of (cents * (1.0f / 1200.0f)));

            // ---- The consonant, each in their own time ----------------------------------------------
            if (talking && speak (q, m, since, first)) stillTalking = true;

            // ---- The mouth ----------------------------------------------------------------------------
            const Four mouthOpen = between (-1.0f, (clampf (p.mouth, 0.0f, 1.0f) - 0.5f) * 2.0f - 0.55f * opening - 0.5f * letGo, 1.0f);
            if (! chanting)
            {
                const Four pull = m.vowel, speed0 = of (q.vowelSpeed), at0 = first && ! joined ? pull : of (q.vowel);
                const Four stiff = VoicesNote::kVowelPull * (1.0f + 0.3f * std::min (1.0f, loose) * of (q.swing));
                const Four speed = (first && ! joined ? Four (0.0f) : speed0) + (stiff * stiff * (pull - at0) - 2.0f * VoicesNote::kVowelDamp * stiff * (first && ! joined ? Four (0.0f) : speed0)) * dt;
                speed.to (q.vowelSpeed);
                (at0 + speed * dt).to (q.vowel);
                if (joins || talking || ((block + r) & 3) == 0) tune (q, m, mouthOpen, slow, loud, moved);
            }
            if (joins || goesOver || ((block + r) & 7) == 0) even (q, m, mouths[(size_t) r], joins && ! joined, carries ? f0Now : f0);
            Four evenly = of (q.even) + (of (q.evenTo) - of (q.even)) * evens;
            evenly.to (q.even);
            if (talking) evenly = evenly + (of (q.evenShut) - evenly) * (of (q.closed) * of (q.closed));      // (an M or an N is as loud as a hum)
            if (chanting) evenly = evenly + (of (q.evenShut) - evenly) * word.hums;

            // ---- What this row of folds and lungs does in this block ------------------------------------
            Folds g;
            g.inc  = inc;
            g.inv  = 1.0f / inc;
            g.open = between (0.4f, 0.8f - 0.26f * effort + 0.07f * woman + 0.04f * of (q.open) + 0.14f * gather + 0.12f * letGo + 0.2f * lowNote, 0.94f);
            g.tilt = between (0.001f, m.tilt * (1.0f + 0.25f * woman) * (1.0f + 0.18f * moved + 0.5f * loud) * (1.0f - 0.45f * gather) * (1.0f - 0.4f * letGo) * (1.0f - 0.3f * of (q.shut)), 0.99f);
            g.shelf = (m.shelf + kWomanShelf * woman) * (1.0f - 0.6f * of (q.shut)) * (1.0f + 0.35f * loud);
            if (chanting)
            {
                // (what makes one voice brighter than another, or one word than the next, is how much there is above a thousand Hertz)
                const Swing w = swingsNow (q, m);
                const Four  tells = colourNow + manner.bright[0] + (manner.bright[1] - manner.bright[0]) * woman + (kTint * std::min (1.0f, loose) * q.unlike) * of (q.tint), far = 1.0f - kDullerThere * of (further);
                g.open  = between (0.4f, w.open + 0.04f * of (q.open) + kLoose * word.loose, 0.96f);
                g.tilt  = 1.0f - exp2Of (w.hz * word.touch * far * exp2Of (0.5f * tells) * roundsOff);
                g.shelf = w.top * word.touch * far * exp2Of (tells) * (1.0f + 0.35f * loud);
                g.shaky = kShaky * (1.0f - lowNote) * word.shaky;
                // (heard swing by swing is who sings alone, less so with a second and a third, and not with more)
                const float alone = 1.0f - m.choir, less = std::min (1.0f, kBlowsUpTo / m.f0);
                g.blows = (kBlows[0] + (kBlows[1] - kBlows[0]) * woman) * (0.5f * alone * std::min (1.0f, breath * (1.0f / kBlowsBreath)) * (kBlowsSoft + 2.0f * (1.0f - kBlowsSoft) * effort) * (less * less) * (less * less) * less);
                g.blowsFrom = 1.0f - std::exp (-blowsStep * m.f0);
                g.pulsed = word.pulsed;
                g.give  = ChantMouth::kFoldsGive - kApartSwallows * word.apart;
                g.swallows = kOpenSwallows * word.pulsed;
                g.creak  = word.creak;
                g.beats  = 1.0f + (std::min (m.f0, kCreaksUnder) * (1.0f / kCreakHz) - 1.0f) * word.creak;
            }

            g.over = 1.0f / g.open;

            const Four present = of (q.present) + (Four::from (wanted) - of (q.present)) * (first && ! joined ? 1.0f : comes);
            present.to (q.present);
            // (one after the other: some let go a little sooner, some later)
            const Four levelNow = falls < 0.0f ? releasedAt * exp2Of (falls * (1.0f + 0.35f * std::min (1.5f, loose) * of (q.lets))) : Four (level);
            const Four base = (alive ? levelNow * life.levelNow() : levelNow) * lighter * present * evenly * m.norm * exp2Of ((chanting ? kOwnChant : 0.5f) * of (q.own)) * (1.0f + 0.12f * mouthOpen);
            const Four voiced = chanting ? base * word.voice * (1.0f + 0.07f * moved) * (1.0f + unrest * (manner.swells * loud + kFlutters * quick))
                                         : base * onset * of (q.voice) * of (q.mouth) * (1.0f + 0.07f * moved) * (1.0f + 0.42f * loud);
            const Four air  = (0.75f + 0.6f * woman) * (1.0f + 1.5f * gather + (strength > 0.0f ? 0.3f : 1.2f) * letGo) * (1.0f + 0.35f * moved);
            Four held = breathBase * (VoicesNote::kBreathHeld + (strength > 0.0f || joined ? Four (0.0f) : VoicesNote::kBreathStart * puffed)) * greater (0.1f, of (q.covered));
            Four through = base * here1 * air * of (q.mouth) * (kBreath * held + 0.4f * of (q.boost)) * loudness;
            Four above   = base * here1 * air * of (q.mouth) * held * (kAir * loudness);
            // (in a chant the breath of a voice comes and goes with it; what flows while the folds are apart is a breath of its own)
            if (chanting) { through = base * loudness * (air * kBreath * held * word.voice + kFlows * word.breath); above = 0.0f; }
            const float step = 1.0f / (float) n;
            // (whoever goes on from another note is there already; nobody starts with a step)
            const Four toVoice = joined && seconds < 0.08f ? of (q.amp) + (voiced - of (q.amp)) * gains : voiced;
            g.ampStep  = (toVoice - of (q.amp)) * step;
            g.airStep  = (through - of (q.air)) * step;
            g.bandStep = (above - of (q.band)) * step;
            g.shine    = m.shine * (1.0f - 0.6f * of (q.shut));

            Four x[kWordBlock];
            if (chanting)
            {
                for (int l = 0; l < ChantMouth::numLimbs; ++l) g.hiss[l] = base * word.rush[l];
                singWords (q, mouths[(size_t) r], m, g, x);
            }
            else
            {
                sing (q, m, g, x, n);
                if (q.nasal) goThroughNose (q, x, n);
                if (q.bursting) speakNoise (q, m, base, x, n);
            }

            // ---- Where they stand ------------------------------------------------------------------------
            const Four hereNow  = of (q.here)  + (Four::from (hereTo)  - of (q.here))  * (joins && ! joined ? 1.0f : comes);
            const Four thereNow = of (q.there) + (Four::from (thereTo) - of (q.there)) * (joins && ! joined ? 1.0f : comes);
            hereNow.to (q.here);
            thereNow.to (q.there);
            // (what is alive in the color of a voice: of one alone band by band, of a choir in three broad ones for everybody)
            if (shaded) for (int j = 0; j < n; ++j) x[j] = shades[(size_t) r].process (x[j]);
            if (alive) for (int j = 0; j < n; ++j) x[j] = Four::of (life.process (first1 (x[j])), 0.0f, 0.0f, 0.0f);      // (the voice is one of the four, and nobody stands in the other places)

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
        {
            float l[kWordBlock], rr[kWordBlock];
            for (int j = 0; j < n; ++j) { l[j] = nearL[j].sum(); rr[j] = nearR[j].sum(); outL[j] += l[j]; outR[j] += rr[j]; }
            if (chanting) floor.process (l, rr, rows[0].throat[0], 0.5f * (rows[0].slow2[0] + rows[0].loud2[0]), rows[0].woman[0], outL, outR, n);
        }
        live = last;
        sungAt = pitchIn;
        carried = 0.0f;
        if (underWay && mostAway < 1.0e-3f && clock > 0.1f)
        {
            underWay = false;
            for (auto& q : rows) for (int i = 0; i < kFour; ++i) q.away[i] = q.hurry[i] = 0.0f;
        }
        swingsOn = carries ? std::max (swungNow, swingsOn * (1.0f - yieldsBy)) : swungNow;
        talking = stillTalking;
        spent = chanting && silent;
        ++block;
    }

public:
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
    static constexpr int   kInAChant = 20;               // so many chant one note, at most
    static constexpr float kApart = 11.0f;               // how far they stand from the pitch, in cents, at Human 50 %
    static constexpr float kSlowCents = 14.0f, kQuickCents = 22.0f;    // the unrest of a held pitch: about 5 cents below 1 Hz, 8 up to 3.5 Hz, 6 up to 8 Hz and 3 above (standard deviations, as recorded choristers have them)
    static constexpr float kScoop = 32.0f;                             // how far from the note a voice may begin, in cents: less than recorded singers do
    static constexpr float kLate = 0.15f, kLateTalking = 0.05f;        // the last one comes in at most this much after the first, in seconds: 45 ms apart (standard deviation), as four choristers are
    // Nobody in a choir speaks at the same instant as the next one: a consonant begins up to 40 ms apart (standard deviation) in
    // recorded choristers, the vowel behind it 33. That is what makes it a choir: while one mouth is shut another one still sings.
    // How far apart they are in a chant, and how much longer than over() it may take until the last of them is through, in seconds.
    // A choir that has rehearsed is closer together than that. What one performance has over another is up to the hand they all follow.
    static constexpr float kApartChant = 0.017f, kLateChant = 0.06f;
    static constexpr float kSteady = 0.25f, kLessSteady = 0.15f, kSteadyFor = 0.8f, kRoams = 0.5f;      // how much of the slow drift of the level there is in a word, how much more in a choir, how long the last vowel has to last until that is there; and how much of the drift of the mouth
    static constexpr float kHandsOver = 0.06f;             // so long after the first key of the next chord the others may still find somebody who goes on to them (seconds)
    static constexpr float kStillJoins = 0.12f;            // so long after the next key a key may go up and still belong to one line (seconds)
    /** From note to note a voice leaves the old one with the key and is on the new one by the time the consonant between them is spoken: how quickly
        it goes (as a body on a spring, radians a second), what part of the way it swings past the note, and how far at most (semitones). */
    static constexpr float kLeaps = 30.0f, kPasses = 0.13f, kPassesMost = 0.35f, kFarthest = 12.0f;
    static constexpr float kCalmAlone = 0.55f;             // somebody who sings alone has so much less unrest than one of a choir
    static constexpr float kLightAlone = 1.5f;            // a syllable that does not lead is so much softer when a key sings nothing else (dB)
    // The vibrato of professionals: how unevenly it goes on, how far one swing is from the next, how far it leans to one side, and how much of what a held
    // vowel does with it there is in a chant. And the slow drift of their pitch in cents.
    static constexpr float kUnevenPace = 0.15f, kMenUneven = 0.12f, kUnevenDepth = 0.8f, kLeansOver = 0.15f, kGoesAlong = 0.2f, kSlowChant = 26.0f;
    // (from note to note one and the same singer has a vibrato that is wider or narrower by a fifth, and by 7 % quicker or slower: octaves, standard deviation)
    static constexpr float kSwingFades = 0.12f;            // where the vibrato builds: what is left of it from the note before is gone so soon (seconds)
    static constexpr float kNoTwoWide = 0.29f, kNoTwoQuick = 0.10f;
    static constexpr float kOwnPush = 0.018f;              // and nobody presses harder than the others by more than this (1 dB)
    static constexpr float kRises = 0.15f, kBelow[2] = { 60.0f, 35.0f };      // a note that is begun from below is reached after so long, from so far (cents; men, women)
    static constexpr float kAtTheBack = 0.008f, kDullerThere = 0.18f;      // whoever stands behind hears the front row first and is further away: so much later (seconds), and so much duller
    // How far a voice is from its note as it comes in, between two syllables and as it lets go, in cents: a third of what
    // sixteen recorded choristers do, or a word of a quarter of a second has no pitch.
    static constexpr float kComesIn = 11.0f, kStrays = 7.0f, kEnds = 11.0f, kComesInAt = 0.0f, kStraysAt = 4.0f, kEndsAt = -14.0f;
    // The first resonance follows a note that lies so many times higher (A, E, I, O, U, AE, OE, Y, OO). Whoever sings an E or an I opens the mouth later than for an O.
    static constexpr float kOpensAt[ChantShapes::kVowels] = { 0.97f, 1.5f, 1.5f, 0.97f, 0.97f, 0.97f, 1.3f, 1.5f, 0.97f };
    static constexpr int   kOpensMore = 4;                 // so many times a mouth opens a little further for a high note
    // How a key is struck is up to the lungs: they press by so much less for a soft one, and by so much more for a hard one. All the
    // rest follows from that (the folds swing less wide and close softly, the voice gets dark, a T is a small puff), as it does with
    // people. Twenty singers who held a vowel softly and loudly: 10 dB between them, and 7 (women) to 18 (men) more above 2 kHz.
    static constexpr float kSofter = 0.45f, kLouder1 = 0.4f;
    static constexpr float kEvensOut = 0.6f;               // so much of the difference between the two vowels of a word they even out
    static constexpr float kHeardFrom = 450.0f;            // the ear hears half of what there is at this frequency, and less and less under it (Hz)
    static constexpr float kOwnChant = 0.08f;               // how much louder one of them is than another, in octaves of level either way: less than in a held note, or a word that is said again would limp
    static constexpr float kApartInChant = 15.0f;          // how far they stand from the pitch, in cents (see kApart): with their unrest 20 cents, as four recorded singers of a part do
    static constexpr float kQuickChant = 31.0f;            // the quicker part of the unrest of their pitch, in cents (see kQuickCents)
    // A word is not two held notes. Its first vowel is on its way to something: nothing in it is at rest. The second one has arrived:
    // it is calmer and darker, with more air in it. One that stands alone is between the two. How far the resonances of a throat stray
    // there, how much a voice swells and shrinks, how much breath gets by, how much of that quicker unrest there is and how much
    // brighter it is (men, women: octaves of the slope of the folds). As recorded choristers sing the words of a motet. (That unrest is
    // most of what tells a high voice from a machine: with half of it a soprano is one, with all of it her pitch is still clear.)
    // Those who sing in a choir (the second three) move their mouths more than a soloist does: with less, women in chords are an organ.
    struct Manner { float strays, swells, leaks, quick[2], bright[2]; };
    static constexpr Manner kManner[2][3] = { { { 1.6f, 0.75f, 2.6f, { 2.2f, 1.4f }, { 0.0f, 0.48f } }, { 0.85f, 0.45f, 2.3f, { 1.1f, 1.0f }, { -0.6f, -0.12f } }, { 0.9f, 0.6f, 2.5f, { 1.9f, 1.4f }, { -0.3f, 0.18f } } },
                                              { { 2.0f, 0.75f, 2.6f, { 2.1f, 1.85f }, { 0.0f, 0.48f } }, { 1.1f, 0.45f, 2.3f, { 1.05f, 1.05f }, { -0.6f, -0.12f } }, { 1.2f, 0.6f, 2.5f, { 1.8f, 1.7f }, { -0.3f, 0.18f } } } };
    // Between a man and a woman there is nothing: by key men chant below this note and women above it (in a choir they meet there, so many
    // semitones apart for every step of who leans where).
    static constexpr float kWomenFrom = 59.5f, kWomenApart = 7.5f;
    static constexpr int   kManUpTo = 67, kWomanDownTo = 53;      // (so far he goes on up, and she down, on a line that begins with them)
    // The vibrato of a chant: the root of how much of it is there from the first moment, and all of it so long after the last vowel has begun
    // (seconds), for men and for women. Professionals begin a note with most of it; on the wide vibrato of a woman that is easily too much, so hers comes later.
    static constexpr float kSwingsFirst[2] = { 0.66f, 0.5f }, kSwingsBy[2] = { 0.42f, 0.6f };
    // The setting (Choir Vibrato, cents) at which somebody who sings alone has the vibrato of this kind of voice, and the one at its end, with so many times
    // that. A woman's is calmer than the one she would have in an opera, by so much, and still as wide as that at the end.
    static constexpr float kUsualSwing = 8.0f, kMostSwing = 20.0f, kWidestSwing = 1.6f, kWomenCalmer = 0.70f;
    static constexpr float kFirmly = 0.9f;                 // so much less breath gets by in a head voice: there is less of a voice to hide it
    // Nobody is like the next one, and nobody stays the same. How far the resonances of a throat are from the rule, in all vowels
    // and in each of them (either way), and by how many octaves its voice is brighter or duller; how much louder a voice gets and
    // softer again by itself, slowly and as quickly as a vibrato; how far jaw and tongue drift along with that.
    // (whoever was asked for by name is above all that: a tenor. Then there is only so much of the rest)
    static constexpr float kOfOneKind = 0.6f;
    // Whoever sings hears the ground tone ring: on a note near the first resonance of the mouth, where a little more or less of it would be heard
    // most, they hold it still. So much of the drift is left there.
    static constexpr float kListens = 0.2f;
    static constexpr float kOwnThroat = 0.06f, kOwnVowel = 0.03f, kTint = 0.5f, kFlutters = 0.07f, kDriftsWide = 0.21f, kDriftsFar = 0.105f;
    // Folds and lungs
    static constexpr float kStill = 0.01f;                 // folds are never quite still while air goes by: from here their swing grows
    static constexpr float kGapMan = 0.05f, kGapWoman = 0.1f;      // folds that meet leave a small gap, those of women a larger one
    static constexpr float kLoose = 0.16f;                 // folds that do not meet are open for longer
    static constexpr float kShaky = 0.0015f;               // how unlike the last one a cycle of the folds is: 0.03 % (standard deviation). More makes a voice rough below 1 kHz
    // Whoever sings alone is heard swing by swing, and no swing of a singer is the last one over again: air rushes through the folds while they swing, and
    // it lies between the overtones of every band, the more the higher up. Without it a voice repeats itself more exactly than any singer can, and
    // that is heard as a machine that drones. How much of it there is was measured on recorded soloists, overtone by overtone
    // (docs/V08_CHANT_NOTES.md): none at the ground tone, wherever that is, and next to none on the highest notes. Four or more on a note hide all this
    // in each other: for them not a sample of it is there.
    static constexpr float kBlows[2] = { 0.04f, 0.03f };   // how much air goes with the voice of a man and of a woman who sing alone (against the voice as it leaves the folds),
    static constexpr float kBlowsAbove = 1.8f;             // from so many times the ground tone up,
    static constexpr float kBlowsSoft = 0.6f;              // of a soft voice so much of that, of the loudest as much more,
    static constexpr float kBlowsUpTo = 520.0f;            // far less of it above this note (the highest notes are next to pure tone),
    static constexpr float kBlowsBreath = 0.2f;            // and with Breath below this it goes with the rest of the breath
    static constexpr float kSwingsOn = 0.85f, kSwingsAlready = 0.3f;      // a voice that goes on from another word has never stopped; and one that begins with vocal fry is there at once
    // Nothing that is alive is there at once, a murmur behind an M, an L or a D neither. First there is air: the lungs press so hard when the key comes, the
    // folds stand a little apart and next to still, and the voice grows out of that, more slowly by so much than it could.
    static constexpr float kHumsAtOnce = 0.8f;                         // (whoever says a real D has the voice there before the tongue lets go)
    static constexpr float kMurmurs = 0.45f, kMurmursFrom = 0.04f, kMurmursSoftly = 0.5f;
    static constexpr float kWomenMurmur = 0.15f;           // (the folds of a woman need more air to begin: her lungs press that much harder at first, or her L and her M would stay silent and then leap)
    static constexpr float kRolls = 0.6f, kRollsFrom = 0.06f, kRollsSoftly = 0.4f;     // the same before a rolled R: the breath that makes the tongue flutter is there at once, and the voice with it
    static constexpr float kWomenRest = 0.5f, kChoirRest = 0.05f;      // (how much less the lungs of a woman rest between two syllables, and those of a choir: so much that her M, N and L sink as far as a man's, by some 10 dB. With lungs that rest as his do they sank by 16, and by 24 on a high note, for next to nothing of a high voice gets through the nose)
    static constexpr float kBuildsUp = 0.65f;               // and behind a T or a K so much of the push is there as the tongue is about to let go: the rest builds up meanwhile
    static constexpr float kReady = 0.6f, kApartAtFirst = 0.1f;    // when the key comes the lungs press so hard already, and the folds are still so far apart
    // A word that begins with a vowel begins softly: the voice grows out of the breath, there is no blow of the folds. The lungs press less hard at first,
    // and for so long (seconds) the swing of the folds grows more slowly, by so much.
    static constexpr float kReadySoftly = 0.3f, kGrowsSoftly = 0.94f, kSoftFor = 0.3f;
    static constexpr float kMeetsSoftly = 0.4f, kMeetsFirst = 0.2f;     // (and so much of that there is behind a T or an S in the middle of a word, and behind a T that begins one: there the vowel must not be late)
    static constexpr float kNeverTwice = 0.35f;            // how much more or less room a tongue leaves from one time to the next
    static constexpr float kWayOpen = 1.3f;                // a mouth that is open so far is no hindrance (cm2)
    static constexpr float kHumsUnder = 0.5f, kHumsBelow = 0.55f;      // with less room than that and an open nose it hums (cm2); a hum is so loud beside a vowel
    static constexpr float kOpenSwallows = 0.32f, kApartSwallows = 0.45f;  // how much less of a wave folds give back while they are open in a cycle, and when they are apart
    static constexpr float kFlows = 0.85f;                  // the breath that goes through open folds (Manner has what finds its way through the small gap of folds that meet)
    // Where breath whirls behind the folds it is a hiss: next to nothing below a thousand Hertz, most of it between two and four thousand.
    static constexpr float kWhirlsFrom = 2100.0f, kWhirlsTo = 2800.0f, kWhirls = 3.0f;
    static constexpr float kBrightens = 0.8f;              // the harder the lungs press the harder the folds slam shut: a voice that grows gets brighter sooner than louder
    // How the folds of a trained singer swing: wide, and they close gently. That gives a strong ground tone, and the ring of the voice is
    // left to the throat. (Pressed together they buzz: a voice from the back of the throat.) For the chest voice and the head voice:
    // how much of a cycle they are open, where the voice begins to round off (Hz), and how much more there is above a thousand Hertz;
    // sung softly, as usual and with all of it. Fitted to twenty professionals, overtone by overtone, together with their throats (tools/bench/chant_shapes.py).
    static constexpr float kFoldsOpen[2][3] = { { 0.68f, 0.63f, 0.56f }, { 0.71f, 0.67f, 0.60f } }, kFirmer = 0.011f, kFirmerFrom = 53.0f;      // (men press them together a little longer the higher they go: by so much for every key)
    static constexpr float kFoldsHz[2][3]   = { { 12500.0f, 12500.0f, 12500.0f }, { 2150.0f, 3050.0f, 4150.0f } };
    static constexpr float kFoldsTop[2][3]  = { { 0.27f, 1.2f, 2.9f }, { 0.34f, 1.45f, 3.4f } };
    static constexpr float kSoftly = 0.2f, kLoudly = 0.8f;       // at which effort that is (the middle one half way between)
    static constexpr float kApartOpen = 0.13f, kApartHz = 0.5f, kApartTop = 0.6f, kApartLeaks = 3.5f;      // folds that do not quite meet: longer open, rounder, and more breath gets by
    static constexpr float kWeighs = 0.06f;                 // a chest voice that was asked for: the folds are shut for about half of every cycle
    static constexpr float kTipOpen = 0.88f, kTipAt = 1.0f;     // the whistle voice: it rounds off from its own note on
    // Vocal fry: for so long (seconds) a voice lets go one pulse at a time, so many a second, before the ones in between come in too, and it is a
    // voice within so long. A high voice creaks no higher than this (Hz), and goes up to its note from there.
    static constexpr float kCreaks = 0.115f, kCreaksOut = 0.05f, kCreakHz = 42.0f, kCreaksUnder = 170.0f;
    static constexpr float kPulsesAre = 7.0f;              // (so that a chant is about as loud as a held note)
    static constexpr float kHisses = 1.0f;                 // what is pressed through a narrow place
    // The stream has to pass the folds as well. Once tongue or lips are that many times further off than the folds are apart, the folds are the
    // narrowest place, and what goes on through the mouth is too slow to hiss: the burst of a T or a K is over. Folds that swing let more through.
    static constexpr float kFoldsNarrow = 2.0f, kSwingsOpen = 0.5f;
    // The breath for the next word: how loud (men, women), how far apart they draw it (seconds, standard deviation); and how much less
    // the lungs press at the end of a long breath. A trained breath is low and silent: it is there, and hardly anybody notices it.
    static constexpr float kDraws[2] = { 0.5f, 0.65f }, kDrawsApart = 0.05f, kRunsLow = 0.03f;
    // A word that is not out when the next one begins: so much quicker it goes on to its end, and so much softer.
    static constexpr float kHurries = 1.35f, kYields = 0.75f;
    static constexpr float kClosesVerse = 0.98f;           // the lungs press less for the last word of a verse
    static constexpr float kUnheard = 0.002f, kRingsOut = 0.03f;   // less breath than that is none, and so long after their last sound four throats are silent: then they are done, and cost nothing more
    static constexpr int   kDriftTicks = 4;                // (so many blocks from one step of a slow drift to the next, 5 ms)
    static constexpr int   kNoseRings = 30;                // (so many blocks after the way to it is shut there is nothing left in a nose: 20 ms, 170 dB)
    static constexpr float kGlideSeconds = 0.11f, kApartInLine = 0.04f;    // a line on one breath: from note to note, and how much later the second singer may go
    static constexpr float kShine = 0.18f, kWomanShelf = 1.2f;          // the top of the voice: how much of it goes past the throat; women have more above 1 kHz
    static constexpr float kBreath = 0.9f, kAir = 1.3f;                // breath through the throat, and the band of it that nothing holds back
    static constexpr float kWhisper = 3.0f;                            // how much more of both there is when Breath is all the way up
    static constexpr float kBrighter = 0.2f;                           // how much effort an octave of brightness is
    static constexpr float kSoftHz = 1500.0f, kLouder = 3.0f;          // where the folds begin to round off, sung as softly as can be, and by how many octaves that rises to the loudest (choristers: 3,000 to 6,000 Hz)

private:
    void closeNow() noexcept
    {
        plan.endNow (clock);
        anew = false;
        for (auto& q : rows) for (int i = 0; i < kFour; ++i) { q.gesture[i] = -1; q.next[i] = 0.0f; }
    }
    /** The plan has changed: they look again when to go on. */
    void lookAgain() noexcept { for (auto& q : rows) for (auto& next : q.next) next = 0.0f; }
    bool goInto (const ChantCall& next) noexcept
    {
        if (! plan.goesInto (clock, next)) return false;
        wentOver = true;
        overtaken = hurries = false;
        for (auto& q : rows) for (int i = 0; i < kFour; ++i) q.gesture[i] = std::min (q.gesture[i], plan.endFrom() - 1);
        lookAgain();
        return true;
    }

    static Four of (const float* row) noexcept { return Four::from (row); }
    static float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }
    static Four  mix (Four a, Four b, Four t) noexcept { return a + (b - a) * t; }
    static Four  mix (float a, float b, Four t) noexcept { return a + (b - a) * t; }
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
            std::vector<float> x ((size_t) kNoise + (size_t) (kWordBlock * kFour));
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
        float strength = 0.0f, dt = 0.0f, f0 = 220.0f, effort = 0.5f, loose = 1.0f, lowNote = 0.0f, draws = 0.0f;
        float tiltHz = 2000.0f, roundHz = 4000.0f, shelf = 2.0f, tilt = 0.2f, round = 0.4f, shelfA = 0.1f;
        float vowel = 0.5f, nose = 0.0f, jitter = 0.0f, shimmer = 0.0f, shine = 0.0f, norm = 1.0f, leak = 0.25f;
        float gatherBy = 1.0f, openBy = 1.0f, onsetBy = 1.0f;
        bool  tongue = false, alone = false;
        float choir = 0.0f;        // a chant: 0 somebody sings alone .. 1 four or more do
    };
    /** What moves within a block, for the folds and the lungs of four singers. */
    struct Folds { Four inc, inv, open, over, tilt, shelf, ampStep, airStep, bandStep, shine, shaky, blows, blowsFrom, pulsed, give, swallows, creak, beats, hiss[ChantMouth::numLimbs]; };
    /** The same for a chant when nothing else happens: how long they are open, where the voice rounds off, how much more there is above 1 kHz. */
    struct Swing { Four open, hz, top; };

    /** Something in a body that goes for a place. It has weight: it gets there in two steps, and neither starts nor stops at once. */
    struct Limb { float to[kFour] = {}, half[kFour] = {}, at[kFour] = {}, by[kFour] = { 1, 1, 1, 1 }; };
    static Four move (Limb& x, Four by) noexcept
    {
        const Four half = of (x.half) + (of (x.to) - of (x.half)) * by, at = of (x.at) + (half - of (x.at)) * by;
        half.to (x.half);
        at.to (x.at);
        return at;
    }
    static Four move (Limb& x) noexcept { return move (x, of (x.by)); }
    /** Four bodies that speak a chant. */
    struct Body
    {
        Limb  finger[ChantMouth::numLimbs], nose, tongue, folds, push, dip, aside, jaw, comes;    // see Part. comes: 1 the mouth still says what it said before this word (see ChantMouth::was) .. 0 it does not. The fingers are the lips, the tip and the back of the tongue. The jaw goes along with them: 0 open .. 1 shut
        float least[ChantMouth::numLimbs][kFour] = {}, leastTo[ChantMouth::numLimbs][kFour] = {}, where[ChantMouth::numLimbs][kFour] = {}, bite[ChantMouth::numLimbs][kFour] = {};
        float rest[kFour] = {}, press[kFour] = { 1, 1, 1, 1 }, firm[kFour] = {};      // how far apart these folds are at rest, how hard these lungs press, how firmly the folds meet as the voice sets in
        float pressed[kFour] = {}, swing[kFour] = {}, rush[ChantMouth::numLimbs][kFour] = {};      // the air behind tongue or lips, the square of how far the folds swing, the hiss of the last block
        float softly[kFour] = {};                  // 1: this word has just begun, with a vowel
        float meets[kFour] = {};                   // over nothing: the word begins with a T, a K or a P, and so softly the voice sets in behind it
    };
    /** What they sound like in one block. */
    struct Spoken { Four voice, touch, loose, pulsed, apart, breath, rush[ChantMouth::numLimbs], cents, shaky, creak, hums; };

    /** Four singers. */
    struct Row
    {
        // the people: how large their throat is, which kind of voice they lean to, where their formants are, in every vowel and in this or that one, how bright they sing (-1..1)
        float throat[kFour] = {}, kind[kFour] = {}, formantOff[kFormants][kFour] = {}, widthOff[kFormants][kFour] = {}, tint[kFour] = {}, vowelOff[ChantShapes::kVowels][kFormants][kFour] = {};
        // who they are on this note
        float tune[kFour] = {}, rate[kFour] = {}, depth[kFour] = {}, delay[kFour] = {}, entry[kFour] = {}, scoop[kFour] = {}, own[kFour] = {}, open[kFour] = {}, swing[kFour] = {}, lets[kFour] = {};
        float partOf[ChoirBus::kParts][kFour] = {}, woman[kFour] = {}, voiceKind[kFour] = {}, scale[kFour] = { 1, 1, 1, 1 };
        bool  sings[ChoirBus::kParts] = {}, idle = true, nasal = false, bursting = false, draws = false, gapes = false, sounds = false;
        // what the unrest goes for, where it is, and how long until there is somewhere new to go
        float slowTo[kFour] = {}, slow1[kFour] = {}, slow2[kFour] = {}, quickTo[kFour] = {}, quick1[kFour] = {}, quick2[kFour] = {}, loudTo[kFour] = {}, loud1[kFour] = {}, loud2[kFour] = {};
        int   slowLeft[kFour] = {}, quickLeft[kFour] = {};
        // the moments after the start
        float gather[kFour] = {}, settle[kFour] = {}, puffed[kFour] = {}, opening[kFour] = {}, onset[kFour] = {}, present[kFour] = {}, here[kFour] = {}, there[kFour] = {};
        // the wave
        float phase[kFour] = {}, vib[kFour] = {}, jit[kFour] = {}, under1[kFour] = {}, under2[kFour] = {}, blown[kFour] = {}, lp1[kFour] = {}, lp2[kFour] = {}, low[kFour] = {}, high[kFour] = {}, air1[kFour] = {}, air2[kFour] = {}, air3[kFour] = {}, drawn[kFour] = {};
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
        float next[kFour] = {}, apart[ChantPlan::numApart][kFour] = {}, aside[ChantPlan::numAside][kFour] = {}, force[kFour] = {};
        float noiseG[kFour] = { 1, 1, 1, 1 }, noiseK[kFour] = { 1, 1, 1, 1 };      // the colour of their S and their puffs
        float bright[kFour] = {}, swings[kFour] = {}, speed[kFour] = {}, keeps[kFour] = { 1, 1, 1, 1 };      // what kind of voice they are: see ChantVoice
        float swingsAs[2][kFour] = {}, swingsTo[2][kFour] = {};                     // how wide and how quick their vibrato is on this note, against the usual, and what it is on its way to
        float thin[kFour] = {}, apartNow[kFour] = {}, tip[kFour] = {}, slack[kFour] = {}, weight[kFour] = {}, swungAt = -1.0f;      // the register they sing in (see ChantSwing), and the note it was worked out for
        float creaks[kFour] = {}, beat[kFour] = {}, beats[kFour] = {};               // vocal fry: how long they still creak, and which pulse of how many is the one that is heard
        float sinks[3][kFour] = {}, calm[3][kFour] = {};                            // how far the first resonance may sink before it lies below the note; and how much of its drift is left so near to it
        float away[kFour] = {}, hurry[kFour] = {};                                  // how far each of them still is from this note (semitones), and how fast they go
        float evenWas[kFour] = {};                                                  // ... and what did so for what these mouths said before
        float evenFor[3][kFour] = {}, evenAt = 0.0f;                                // what makes this note as loud as others with either vowel, and the note this was worked out for
        Body  body;
        bool  creaking = false;
        float unlike = 1.0f;                       // how much of what makes one person sound unlike the next one there is
        bool  idleMouth = true;                    // nobody has looked at these mouths yet
        int   noseRests = 0;                       // how long the way to the nose has been shut
        float quiet = 0.0f;                        // how long nothing has come out of any of them after their last sound

        /** Nothing sounds, nothing moves. The people stay who they are. */
        void clear() noexcept
        {
            Row r;
            std::copy (throat, throat + kFour, r.throat);
            std::copy (kind, kind + kFour, r.kind);
            std::copy (&formantOff[0][0], &formantOff[0][0] + kFormants * kFour, &r.formantOff[0][0]);
            std::copy (&widthOff[0][0], &widthOff[0][0] + kFormants * kFour, &r.widthOff[0][0]);
            std::copy (tint, tint + kFour, r.tint);
            std::copy (&vowelOff[0][0][0], &vowelOff[0][0][0] + ChantShapes::kVowels * kFormants * kFour, &r.vowelOff[0][0][0]);
            *this = r;
        }
    };

    /** How far things get in one control block. */
    void learn (float dt) noexcept
    {
        controlDt = dt;
        slowly  = 1.0f - std::exp (-dt / 0.08f);
        slowBy  = 1.0f - std::exp (-dt / 0.25f);
        listens = 1.0f - std::exp (-dt / 0.12f);         // (so long it takes to hear that the chord is another one now, and to go along)
        quickBy = 1.0f - std::exp (-dt / 0.010f);
        loudBy  = 1.0f - std::exp (-dt / 0.12f);
        comes   = 1.0f - std::exp (-dt / 0.02f);
        gains   = 1.0f - std::exp (-dt / 0.008f);
        yieldsBy = 1.0f - std::exp (-dt / 0.06f);
        changesBy = 1.0f - std::exp (-dt / 0.10f);
        letsGo  = 1.0f - std::exp (-dt / 0.03f);
        settles = 1.0f - std::exp (-dt / 0.07f);
        puffs   = 1.0f - std::exp (-dt / VoicesNote::kBreathSeconds);
        evens   = 1.0f - std::exp (-dt / 0.02f);
        speaks  = 1.0f - std::exp (-dt / 0.011f);
        parts   = 1.0f - std::exp (-dt / 0.008f);
        shutsBy = 1.0f - std::exp (-dt / 0.005f);
        velumBy = 1.0f - std::exp (-dt / 0.016f);
        lungsBy = 1.0f - std::exp (-dt / 0.014f);
        foldsBy = 1.0f - std::exp (-dt / 0.0085f);
        dipsBy  = 1.0f - std::exp (-dt / 0.011f);
        asideBy = 1.0f - std::exp (-dt / 0.012f);
        groovesBy = 1.0f - std::exp (-dt / 0.004f);
        givesWay = 1.0f - std::exp (-dt / 0.006f);
        shelfA  = 1.0f - std::exp (-kTwoPi * 1000.0f / sr);
        shineA  = 1.0f - std::exp (-kTwoPi * 4500.0f / sr);
        airHigh = 1.0f - std::exp (-kTwoPi * 7000.0f / sr);
        airLow  = 1.0f - std::exp (-kTwoPi * 3000.0f / sr);
        drawsTo = 1.0f - std::exp (-kTwoPi * kWhirlsTo / sr);
        const float steps = sr / (float) ChantMouth::everyFor (sr);      // (folds and mouths of a chant go on in steps of a few samples)
        roundsOff  = -kTwoPi / (0.69314718f * steps);      // (times so many Hertz: the power of two that is left of a step, see exp2Of)
        whirlsTo   = 1.0f - std::exp (-kTwoPi * kWhirlsTo / steps);
        whirlsFrom = 1.0f - std::exp (-kTwoPi * kWhirlsFrom / steps);
        blowsStep  = kTwoPi * kBlowsAbove / steps;
        shelfWords = 1.0f - std::exp (-kTwoPi * 1000.0f / steps);
        burstFalls = std::exp (-1.0f / (0.011f * sr));
        noiseRises = 1.0f - std::exp (-1.0f / (0.003f * sr));
    }

    /** One after the other they get somewhere new to drift to. */
    void wander (Row& q) noexcept
    {
        const int i = (chanting ? block : turn++) & 3;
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

    /** The same for a chant, in the order of ChantVoice: men from the bass to the tenor, women from the contralto to the soprano, and all that lies
        between. type: which one it is to be (under nothing: the one whose notes these are). */
    static float chantsAs (float pitch, bool woman, int type) noexcept
    {
        if (type >= 0) return whoSings (type, pitch);
        if (woman) return (float) kFirstWoman + clampf ((pitch - 60.0f) * (1.0f / 6.0f), 0.0f, 2.0f);
        return clampf ((pitch - 43.0f) * 0.2f, 0.0f, 1.0f) + clampf ((pitch - 48.0f) * (1.0f / 9.0f), 0.0f, 1.0f) + clampf ((pitch - 70.0f) * 0.2f, 0.0f, 1.0f);
    }
    /** What is between two of them. */
    template <typename Of>
    static float ofVoice (float kind, Of of) noexcept
    {
        const int k = std::min ((int) kind, kNumChantVoices - 2);
        return mix (of (kChantVoices[k]), of (kChantVoices[k + 1]), kind - (float) k);
    }

    /** Who these four are on this note: their kind of voice, and the two vowels in their throats. Where they stand is settled when the note begins. */
    void cast (Row& q, int r, VoiceGender who, bool begins, const Moment& m) noexcept
    {
        const auto& p = *m.p;
        const int   vowels[2] = { std::clamp ((int) p.vowelA, 0, kNumVowels - 1), std::clamp ((int) p.vowelB, 0, kNumVowels - 1) };
        const float size = clampf (p.size, -1.0f, 1.0f), person = std::min (1.0f, m.loose);
        const float pitch = carries ? singsNow : pitchSlow;          // (whoever goes on from another note is made for the one they go to)
        const float high = clampf ((pitch - 79.0f) / 24.0f, 0.0f, 1.0f), low = clampf ((43.0f - pitch) / 14.0f, 0.0f, 1.0f);
        const float follow = 1.0f + (clampf (pitch, 45.0f, 79.0f) - 60.0f) * 0.002f;
        const float scale = std::exp2 (size * 0.2f + high * 0.16f - low * 0.1f) * follow;
        constexpr float kLean[kFour] = { -0.3f, 0.1f, 0.3f, -0.1f };
        if (begins) for (int part = 0; part < ChoirBus::kParts; ++part) { q.sings[part] = false; for (auto& g : q.partOf[part]) g = 0.0f; }
        q.unlike = chanting && p.voiceType > 0 ? kOfOneKind : 1.0f;
        for (int i = 0; i < kFour; ++i)
        {
            const bool  woman = who == VoiceGender::female || (who == VoiceGender::mixed && (i & 1) == 1) || (chanting && who == VoiceGender::byKey && (carries ? q.woman[i] > 0.5f : pitch > kWomenFrom + (m.alone ? 0.0f : kWomenApart * kLean[(i + r) & 3])));
            const int   type  = chanting ? p.voiceType - 1 : -1;
            const float voice = chanting ? chantsAs (pitch, woman, type) : voiceAt (pitch, who, woman);
            if (begins)
            {
                const int part = std::clamp ((int) std::lround ((chanting ? ofVoice (voice, [] (const ChantVoice& x) { return x.part; }) : voice) + kLean[(i + r) & 3]), 0, ChoirBus::kParts - 1);
                q.partOf[part][i] = 1.0f;
                q.sings[part] = true;
            }
            const float own = scale * (1.0f + 0.05f * person * q.throat[i]);
            if (chanting)
            {
                // (whoever chants is a man or a woman, and nothing in between. Who was asked for by name stays that; by note there is always somebody who leans to the next kind)
                const bool  her = voice > (float) kFirstWoman - 0.5f, his = voice <= 2.0f;
                const float leans = 1.4f * size + 0.3f * person * q.kind[i];
                const float v = type >= 0 ? voice : her ? clampf (voice + leans, (float) kFirstWoman, (float) kNumChantVoices - 1.001f) : his ? clampf (voice + leans, 0.0f, 2.0f) : voice;
                q.woman[i] = her ? 1.0f : 0.0f;
                q.voiceKind[i] = v;
                q.scale[i]  = own;
                q.bright[i] = ofVoice (v, [] (const ChantVoice& x) { return x.bright; });
                q.swings[i] = ofVoice (v, [] (const ChantVoice& x) { return x.swing; });
                q.speed[i]  = ofVoice (v, [] (const ChantVoice& x) { return x.speed; });
                q.keeps[i]  = dbToGain (-ofVoice (v, [] (const ChantVoice& x) { return x.gives; }));
                continue;
            }
            const float v = clampf (voice + 0.7f * size + 0.15f * person * q.kind[i], 0.0f, 2.999f);
            const int   k = (int) v;
            const float t = v - (float) k;
            q.woman[i] = clampf (v - 1.0f, 0.0f, 1.0f);
            q.voiceKind[i] = v;
            q.scale[i] = own;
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

    static_assert (std::size (ChantTrims::kDb) == (size_t) kNumChants, "a new chant has no row in ChantTrims.h yet: tools/bench/chant_trims.py --new");
    /** What this note chants, how far the clocks of its singers are apart and their voices from the note, and what bodies they have. */
    void learnBy (const ChantCall& call, bool fresh) noexcept
    {
        if (fresh || ! call.carries) carries = underWay = false;
        plan.make (call, call.singer > 0 ? kChantVoices[std::min (call.singer, kNumChantVoices) - 1].takesTime : 1.0f, [this] { return dice.nextBipolar(); });
        spent = overtaken = hurries = wentOver = false;
        comesNext.chant = 0;
        carried = 0.0f;
        joinsOn = call.joins || call.carries;
        if (! carries) yields = 1.0f;
        sung = call.sung;
        lasts = call.lasts;
        place = call.place;
        phraseEnds = call.phraseEnds;
        verseEnds = call.closes;
        colour = call.how.colour;
        below = call.how.below;
        bites = call.how.bites;
        const int which = std::clamp (call.chant, 1, kNumChants) - 1;
        const auto& trims = ChantTrims::kDb[which];
        const int   syllables = kChantWords[(size_t) which].syllables;
        trimDb = trims[call.syllable < 0 ? 0 : 1 + call.syllable % syllables];
        if (call.syllable >= 0 && syllables == 2 && call.syllable % syllables != call.how.leads) trimDb -= kLightAlone;
        // (an U after an E is not as loud as that: singers make up for some of it)
        const float leans = call.syllable < 0 && syllables == 2 ? 0.5f * kEvensOut * (trims[2] - trims[1]) : 0.0f;
        lean[0] = dbToGain (-leans);
        lean[1] = dbToGain (leans);
        if (! carries) leaning = lean[0];
        clock = call.ahead;
        anew = fresh;
        const auto  bell   = [this] { return 1.225f * (dice.nextBipolar() + dice.nextBipolar()); };      // (standard deviation 1, never beyond 2.5)
        const float struck = clampf (call.force, 0.0f, 1.0f) - 0.8f, presses = (1.0f + struck * (struck > 0.0f ? kLouder1 : kSofter)) * (call.closes ? kClosesVerse : 1.0f) * call.how.push;
        const float spread = kApartChant * std::min (1.0f, 0.55f + 2.4f * ChantPlan::vowelSeconds (call.length));       // (short syllables are sung closer together)
        for (int r = 0; r < kRows; ++r)
        {
            auto& q = rows[(size_t) r];
            auto& b = q.body;
            q.quiet = 0.0f;
            q.gapes = q.draws = false;
            q.sounds = true;
            for (int i = 0; i < kFour; ++i)
            {
                // (somebody is always on time. Who is late with a consonant is late with its vowel too, or there would be nothing left of an S at times)
                const bool  leads = r == 0 && i == 0;
                const float strays = (leads ? 0.35f : 1.0f) * spread, habit = strays * bell(), late = dice.nextUnipolar();
                q.gesture[i] = -1;
                q.next[i]    = 0.0f;
                q.swingsTo[0][i] = std::exp2 (kNoTwoWide * bell());
                q.swingsTo[1][i] = std::exp2 (kNoTwoQuick * bell());
                if (! carries) for (auto k : { 0, 1 }) q.swingsAs[k][i] = q.swingsTo[k][i];
                q.apart[ChantPlan::opening][i]     = leads ? 0.0f : std::max (0.0f, 0.7f * (0.8f * spread + habit));
                q.apart[ChantPlan::firstVowel][i]  = std::max (-0.025f, 0.6f * habit);
                q.apart[ChantPlan::middle][i]      = 0.85f * habit + 0.5f * strays * bell();
                q.apart[ChantPlan::secondVowel][i] = 0.72f * habit + 0.42f * strays * bell();
                q.apart[ChantPlan::ending][i]      = 1.1f * strays * bell();
                q.apart[ChantPlan::drawing][i]     = kDrawsApart * bell();
                q.aside[ChantPlan::onNote][i]      = 0.0f;
                q.aside[ChantPlan::comingIn][i]    = kComesInAt + kComesIn * bell();
                q.aside[ChantPlan::onTheWay][i]    = kStraysAt + kStrays * bell();
                q.aside[ChantPlan::lettingGo][i]   = kEndsAt + kEnds * bell();
                q.force[i] = 1.0f + 0.2f * dice.nextBipolar();
                b.press[i] = (1.0f + kOwnPush * dice.nextBipolar()) * (1.0f - kRunsLow * clampf (call.spent, 0.0f, 1.0f)) * presses;
                const float rests = dice.nextUnipolar();
                if (! carries) b.rest[i] = rests;                    // (the same folds, as they were)
                b.firm[i]  = 0.012f + 0.05f * late * late;
                if (! fresh) continue;                               // (a note that is struck again goes on from where they are)
                // Nobody has made a sound yet: the lungs are full, the folds apart, the mouth is open.
                for (auto* x : { &b.finger[0], &b.finger[1], &b.finger[2], &b.nose, &b.tongue, &b.folds, &b.push, &b.dip, &b.aside, &b.jaw, &b.comes }) x->to[i] = x->half[i] = x->at[i] = 0.0f;
                for (auto& x : b.finger) x.to[i] = x.half[i] = x.at[i] = ChantMouth::kOpenWide;
                for (int l = 0; l < ChantMouth::numLimbs; ++l) b.least[l][i] = b.leastTo[l][i] = b.bite[l][i] = b.rush[l][i] = 0.0f;
                for (auto& w : b.where) w[i] = 1.5f;
                b.folds.to[i] = b.folds.half[i] = b.folds.at[i] = 0.6f;
                b.pressed[i] = 0.0f;
                b.swing[i] = kStill;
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
    void chant (Row& q, const Moment& m, const float (&further)[kFour], bool begins) noexcept
    {
        const float loose = std::min (1.5f, m.loose);
        for (int i = 0; i < kFour; ++i)
        {
            if (clock < q.next[i]) continue;
            const bool  ready = begins || (anew && q.gesture[i] < 0);
            bool went = false;
            for (;;)
            {
                const int g = q.gesture[i] + 1;
                const bool more = g < (further[i] > 0.0f || ! breathes (i, m.alone) ? std::min (plan.size(), plan.breathFrom()) : plan.size());
                q.next[i] = more ? plan.moment (g) + kAtTheBack * further[i] + loose * q.apart[plan[g].clock][i] : ChantPlan::kNever;
                if (clock < q.next[i]) break;
                q.gesture[i] = g;
                take (q, i, plan[g], m);
                went = true;
            }
            if (ready && went) stand (q, i);
        }
    }

    /** Who draws breath after this word: whoever sings alone does at the end of a phrase. The singers of a choir take turns, each of
        them after every third word, so that there are always others who sing on; at the end of a verse all of them do. */
    bool breathes (int i, bool alone) const noexcept { return alone ? phraseEnds : verseEnds || (sung + 2 * i + place) % 3 == 0; }

    /** What nobody does twice in the same way: -1 .. 1, another one for every gesture of every singer in every word. */
    float ownWay (int gesture, int i) const noexcept
    {
        auto x = (std::uint32_t) (gesture * 73 + i * 19 + sung * 151 + place * 37) * 2654435761u;
        x ^= x >> 15;
        return (float) ((x * 2246822519u) >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }

    /** One of them does the next thing. */
    void take (Row& q, int i, const Gesture& g, const Moment& m) const noexcept
    {
        auto& b = q.body;
        const auto go = [&] (Limb& x, float to) { x.to[i] = to; x.by[i] = 1.0f - std::exp (-m.dt / std::max (1.0e-4f, g.by)); };
        switch (g.part)
        {
            case Part::lips: case Part::tip: case Part::back:
            {
                const int l = (int) g.part;
                go (b.finger[l], g.to);
                if (g.to >= 1.0f) break;                             // (it lets go: where and how it was stays as it is)
                // (nobody's tongue goes twice to the same place)
                const float least = g.least * (1.0f + kNeverTwice * ownWay (q.gesture[i], i));
                b.leastTo[l][i] = least;
                if (b.finger[l].at[i] > 0.8f * ChantMouth::kOpenWide) { b.least[l][i] = least; b.where[l][i] = g.where; }
                else b.where[l][i] += 0.5f * (g.where - b.where[l][i]);
                b.bite[l][i] = g.bite * q.force[i] * bites;
                if (g.bite <= 0.0f) break;
                // (no two of them have the same teeth)
                q.noiseG[i] = std::tan (kPi * std::min (g.hz * (1.0f + 0.12f * q.widthOff[4][i]), sr * 0.45f) / sr);
                q.noiseK[i] = 1.0f / g.q;
                break;
            }
            case Part::nose:   go (b.nose, g.to); break;
            case Part::tongue: go (b.tongue, g.to); go (b.comes, 0.0f); break;
            case Part::folds:  if (g.to < 0.05f && b.folds.at[i] > kFoldsApart) { b.softly[i] = std::max (b.softly[i], b.meets[i] > 0.0f ? b.meets[i] : kMeetsSoftly); b.meets[i] = 0.0f; } go (b.folds, g.to); break;
            // (the folds of a woman need more air to go on swinging: where the lungs only rest, hers rest less, or she would fall silent where a man hums. And a choir flows on)
            case Part::lungs:  go (b.push, (g.rests ? g.to + (kWomenRest * q.woman[i] + kChoirRest * m.choir) * (1.0f - g.to) : g.to) * b.press[i]); break;
            case Part::note:   go (b.dip, g.to * q.force[i]); b.aside.to[i] = q.aside[g.aside][i]; break;
        }
    }

    /** Before the first sound a singer is ready for it: tongue, lips and nose are in their places and the lungs begin to press.
        Whoever comes into the middle of a chant does not slide into it either. */
    void stand (Row& q, int i) const noexcept
    {
        auto& b = q.body;
        const auto at = [i] (Limb& x, float now) { x.half[i] = x.at[i] = now; };
        bool shut = false, held = false;
        for (int l = 0; l < ChantMouth::numLimbs; ++l)
        {
            at (b.finger[l], b.finger[l].to[i]);
            b.least[l][i] = b.leastTo[l][i];
            const bool down = b.finger[l].to[i] < 1.0f;
            held = held || down;
            shut = shut || (down && b.leastTo[l][i] <= 0.0f);
        }
        const bool hisses = b.folds.to[i] > kFoldsApart, bursts = hisses && shut;
        const bool rolls = held && ! hisses && ! joinsOn && plan.rollsIn(), hums = shut && ! hisses && ! rolls && ! joinsOn && plan.stopsFirmly();
        at (b.push, (joinsOn ? 1.0f : bursts ? kBuildsUp : hisses ? kReady : rolls ? kRolls : hums ? kHumsAtOnce : held ? kMurmurs + kWomenMurmur * q.woman[i] : kReadySoftly) * b.push.to[i]);
        at (b.folds, hisses ? (bursts ? b.folds.to[i] : 0.4f) : joinsOn ? 0.0f : kApartAtFirst);
        at (b.nose, b.nose.to[i]);
        at (b.tongue, b.tongue.to[i]);
        at (b.jaw, held ? 1.0f : 0.0f);
        at (b.dip, b.dip.to[i]);
        at (b.aside, q.aside[ChantPlan::comingIn][i]);
        b.pressed[i] = bursts || joinsOn ? 0.9f * b.push.to[i] : 0.0f;
        b.softly[i]  = hisses || joinsOn ? 0.0f : rolls || hums ? kRollsSoftly : held ? kMurmursSoftly : 1.0f;
        b.meets[i]   = bursts ? kMeetsFirst : 0.0f;
        b.swing[i]   = hisses ? b.firm[i] : joinsOn ? kSwingsOn : rolls || hums ? kRollsFrom : held ? kMurmursFrom : b.firm[i];
        // (vocal fry: these folds let go one pulse at a time, each of them all but as strong as those of the voice that comes after them)
        q.creaks[i]  = joinsOn ? 0.0f : q.slack[i] * kCreaks * (1.0f + 0.25f * q.kind[i]);
        q.beat[i]    = q.beats[i] = 0.0f;
        if (q.creaks[i] > 0.0f) { b.softly[i] = 0.0f; b.swing[i] = std::max (b.swing[i], kSwingsAlready); }
    }

    /** The mouths of four singers who are about to chant. A mouth is as long as it is: two lengths fit into a row, and whatever is
        still missing to the one or the other goes into its shape. forBreath: whatever they sang last, they breathe through a mouth
        that is open as for an E. */
    void giveMouths (Row& q, ChantMouth& mouth, const Moment& m, bool silent, bool forBreath = false, bool goesOn = false) noexcept
    {
        float cm[kFour], low = 1.0e9f, high = 0.0f;
        for (int i = 0; i < kFour; ++i)
        {
            cm[i] = ChantMouth::longFor (q.voiceKind[i]) / q.scale[i];
            low  = std::min (low, cm[i]);
            high = std::max (high, cm[i]);
        }
        const bool  two = ! goesOn && high - low > 1.3f;
        const float middle = 0.5f * (low + high);
        float group[2] = { 0.0f, 0.0f }, many[2] = { 0.0f, 0.0f };
        for (float c : cm) { const int g = two && c < middle ? 1 : 0; group[g] += c; many[g] += 1.0f; }
        for (int g = 0; g < 2; ++g) group[g] = many[g] > 0.0f ? group[g] / many[g] : group[0];
        if (! goesOn) mouth.measure (sr, group[0], group[1]);         // (whoever goes on from another note keeps the throat they have, and there is still sound in it)
        if (silent) mouth.silence();

        q.evenAt = 0.0f;
        ChantMouth::Person whose[kFour];
        const int vowels = ! forBreath && plan.half() >= 0 ? 3 : 2;
        mouth.halves = vowels == 3;
        float above[3][kFour] = {};                                 // 1: the note lies near or above the first resonance of this vowel
        const float person = std::min (1.0f, m.loose);
        for (int i = 0; i < kFour; ++i)
        {
            auto& who = whose[i];
            who.kind   = q.voiceKind[i];
            who.second = goesOn ? mouth.first[i] < 0.5f : two && cm[i] < middle;
            const float has = (float) (who.second ? mouth.pieces - mouth.start : mouth.pieces) * mouth.piece, larger = has / cm[i] - 1.0f;
            who.size   = clampf (cm[i] * (1.0f / 18.0f), 0.6f, 1.2f);
            for (int ab = 0; ab < vowels; ++ab)
            {
                who.vowel[ab] = forBreath ? (int) Sound::E : plan.vowel (ab);
                const auto  rule = [&who] (int vowel, int f) { return ChantMouth::hzFor (who.kind, vowel, f); };
                float hz[5];
                for (int f = 0; f < 5; ++f)
                {
                    const float own = person * q.unlike * (kOwnThroat * q.formantOff[f][i] + kOwnVowel * q.vowelOff[who.vowel[ab]][f][i]);
                    who.off[ab][f] = larger + own + ChantMouth::bendsBy (who.kind, who.vowel[ab], f);
                    hz[f] = rule (who.vowel[ab], f) * q.scale[i] * (1.0f + own);
                }
                // The mouth opens for a note that lies far enough above the first resonance of its vowel: that one follows it.
                const float follows = m.f0 / kOpensAt[who.vowel[ab]], wants = forBreath ? 0.0f : follows / hz[0];
                if (wants > 1.0f)
                {
                    const float a = rule (0, 0) * q.scale[i];
                    who.opens[ab] = a > hz[0] + 1.0f ? clampf ((follows - hz[0]) / (a - hz[0]), 0.0f, 1.0f) : 0.0f;
                    hz[0] = std::max (hz[0], std::min (follows, a));
                    const float more = clampf (follows / hz[0] - 1.0f, 0.0f, 0.3f);
                    who.off[ab][0] += more;
                    hz[0] *= 1.0f + more;
                    // (it takes the second one along. Where it can go no higher that one comes to the note instead: so sopranos sing up there)
                    const float open = rule (0, 1) * q.scale[i], beyond = clampf (8.0f * (m.f0 / (1.26f * a) - 1.0f), 0.0f, 1.0f);
                    who.off[ab][1] += mix (more, clampf (1.03f * m.f0 / open - 1.0f, -0.1f, 0.5f), beyond);
                }
                above[ab][i] = wants > 0.85f && kOpensAt[who.vowel[ab]] < 1.0f ? 1.0f : 0.0f;
                q.sinks[ab][i] = forBreath ? 1.0f : clampf (1.0f - m.f0 / hz[0], 0.02f, 1.0f);
                q.calm[ab][i]  = forBreath ? 1.0f : clampf (1.3f * std::abs (std::log2 (m.f0 / hz[0])), kListens, 1.0f);
            }
            mouth.shapeFor (i, who);
        }

        // Is it really above the note? Whoever hears that it is not opens a little further.
        for (int ab = 0; ab < vowels; ++ab)
            for (int tries = 0; tries < kOpensMore && of (above[ab]).sum() > 0.0f; ++tries)
            {
                whereUnder (mouth.passes (ab, 1.02f * m.f0, sr), mouth.passes (ab, 0.99f * m.f0, sr), of (above[ab])).to (above[ab]);
                for (int i = 0; i < kFour; ++i)
                {
                    if (above[ab][i] <= 0.0f) continue;
                    whose[i].opens[ab] = std::min (1.0f, whose[i].opens[ab] + 0.12f);
                    whose[i].off[ab][0] += 0.03f;
                    mouth.shapeFor (i, whose[i]);
                }
            }
    }

    /** What belongs to the vowels of a mouth, for what its tongue says now (see ChantMouth::says). */
    Four asItSays (const float (&x)[3][kFour], Four tongue) const noexcept
    {
        const Four now = mix (of (x[0]), of (x[1]), between (0.0f, tongue, 1.0f));
        return plan.half() < 0 ? now : now + (of (x[2]) - of (x[0])) * greater (0.0f, 0.0f - tongue);
    }

    /** Four bodies speak for one block.

        The lungs press. While the way out is open all of that pressure stands across the folds. Where the tongue or the lips leave
        little or no way, air gathers behind them: it presses back, the folds get less, and the voice sinks in pitch and dies away.
        What has gathered rushes out through the narrow place, as a hiss for as long as it is narrow, or as a puff when it opens.

        The folds swing by themselves once there is more pressure across them than they need, which is the more the further they
        are apart. The swing grows from next to nothing, by so much in every cycle, until it holds the balance. Folds that swing
        wide slam shut: the voice is bright. Folds that hardly swing, or do not meet, close softly: it is dull, and breath goes
        along with it. So a voice does not come in or go like a fader: it changes its colour as it does. */
    Spoken utter (Row& q, const Moment& m, ChantMouth& mouth, int r, Four wider, Four slow, Four loud, Four moved) noexcept
    {
        auto& b = q.body;
        const Four push = move (b.push), folds = move (b.folds), dip = move (b.dip, dipsBy), tongue = move (b.tongue), nose = move (b.nose), comesFrom = carries ? move (b.comes) : Four (0.0f);
        ChantMouth::Finger finger[ChantMouth::numLimbs];
        Four far = abs (of (b.tongue.to) - tongue) + abs (greater (0.0f, of (b.nose.to)) - greater (0.0f, nose));
        for (int l = 0; l < ChantMouth::numLimbs; ++l)
        {
            const Four least = of (b.least[l]) + groovesBy * (of (b.leastTo[l]) - of (b.least[l]));
            least.to (b.least[l]);
            finger[l].room  = move (b.finger[l]);
            finger[l].least = least;
            finger[l].where = of (b.where[l]);
            far = far + abs (of (b.finger[l].to) - finger[l].room);
        }
        // (the jaw is heavier than a tongue: long after that has let go it is still on its way, and the vowel opens with it)
        for (int i = 0; i < kFour; ++i) b.jaw.to[i] = std::min ({ b.finger[0].to[i], b.finger[1].to[i], b.finger[2].to[i] }) < 1.0f ? 1.0f : 0.0f;
        const Four jaw = move (b.jaw, 1.0f - std::exp (-m.dt / plan.jawOpensBy()));
        far = far + abs (of (b.jaw.to) - jaw) + abs (comesFrom - (carries ? of (b.comes.to) : Four (0.0f)));

        // ---- The mouth ---------------------------------------------------------------------------
        const bool drifts = ((block + r) & (kDriftTicks - 1)) == 0, begins = q.idleMouth;
        q.idleMouth = false;
        const bool moves = far.sum() > 0.02f;
        if (begins || drifts || moves)
        {
            Four sway[ChantMouth::kSways];
            const float person = std::min (1.0f, m.loose);
            // (jaw and tongue drift, and move a little with the vibrato)
            const Four calm = asItSays (q.calm, tongue);
            sway[0] = greater (person * (kDriftsWide * calm * loud * (1.0f - 0.35f * loud * loud) + 0.006f * moved), 0.0f - asItSays (q.sinks, tongue));      // (but the first one never sinks below the note)
            sway[1] = person * (kDriftsFar * calm * (slow - 1.17f * loud) + 0.004f * moved);
            mouth.stand (tongue, comesFrom, finger, nose, 0.7f * wider - (0.8f - 0.4f * of (q.woman)) * jaw, sway, begins);
            if (greater (nose, of (b.nose.to)).sum() > 0.0f && greater (0.0f, greater (nose, of (b.nose.to))).sum() > 0.0f) { if (! mouth.nasal) mouth.quietNose(); mouth.nasal = true; q.noseRests = 0; }
        }
        if (mouth.nasal && greater (nose, 0.0f).sum() <= 0.0f && ++q.noseRests > kNoseRings) mouth.nasal = false;

        // ---- Air -------------------------------------------------------------------------------
        const Four velum = greater (0.0f, nose) * (1.0f / 1.4f), way = of (mouth.least) * (1.0f / kWayOpen);
        const Four in = 0.05f + 0.3f * folds, in2 = in * in, out = way + 0.5f * velum;
        const Four wants = push * in2 / (in2 + out * out), before = of (b.pressed), fills = lesser (1.0f, m.dt * (10.0f + 180.0f * folds));
        const Four pressed = before + (wants - before) * (fills + whereUnder (wants, before, givesWay - fills));
        pressed.to (b.pressed);
        const Four across = greater (0.0f, push - pressed), held = abs (pressed), louder = 1.0f + whereUnder (pressed, 0.0f, m.draws * mix (Four (kDraws[0]), Four (kDraws[1]), of (q.woman)) - 1.0f);      // (lungs that widen: there is less than nothing in the mouth, and air rushes in through it)

        // ---- Folds -----------------------------------------------------------------------------
        const Four gap = folds + kGapMan * of (b.rest) + of (q.woman) * (kGapWoman + 0.6f * kGapWoman * of (b.rest)), drive = (across - 0.12f - 1.3f * gap) * (1.0f / 0.88f);
        Four s = of (b.swing);
        const Four soft = lives && r == 0 ? lesser (1.0f, of (b.softly) * life.softness()) : of (b.softly);
        const Four sooner = lives && r == 0 ? 1.0f + of (b.softly) * (life.quickness() - 1.0f) : Four (1.0f);
        s = between (kStill, s + s * (drive - s) * (lesser (0.5f, m.dt * (220.0f + 0.9f * m.f0) * sooner) * (1.0f - kGrowsSoftly * soft)), 1.6f);
        (of (b.softly) * std::max (0.0f, 1.0f - m.dt * (1.0f / kSoftFor))).to (b.softly);
        s.to (b.swing);
        const Four a = (root (s) - 0.1f) * (1.0f / 0.9f), loosely = lesser (1.0f, gap / (a + 0.05f));      // (0.1: the root of kStill)

        Spoken w;
        w.hums   = 0.0f;
        w.voice  = a * root (across) * (1.0f - 0.3f * loosely);
        const Four full = lesser (1.0f, 1.1f * a);
        w.touch  = (0.08f + 0.92f * full * root (full)) * (1.0f - 0.45f * loosely) * between (0.3f, 1.0f + kBrightens * (across - 1.0f), 1.5f);
        w.loose  = loosely;
        w.apart  = lesser (1.0f, folds);
        w.pulsed = lesser (1.0f, 1.3f * a);
        const Four firm = (1.0f - kFirmly * of (q.thin)) * (1.0f + kApartLeaks * of (q.apartNow));
        w.breath = greater (0.0f, across * (folds + m.leak * firm * (gap - folds)) - kUnheard);      // (what gets by between folds that meet is up to Breath)
        q.draws  = push.sum() < -0.8f;                          // (air that goes in rushes softly: it has none of the hiss of an S)
        const Four narrowest = lesser (way, kFoldsNarrow * (in + kSwingsOpen * a));
        for (int l = 0; l < ChantMouth::numLimbs; ++l)
        {
            // (all of the stream goes through the narrowest place of all: only there it is quick enough to hiss)
            const Four left = (finger[l].least + greater (0.0f, finger[l].room)) * (1.0f / kWayOpen), quick = lesser (1.0f, (narrowest + 1.0e-3f) / (left + 1.0e-3f));
            w.rush[l] = greater (0.0f, of (b.bite[l]) * louder * held * root (held * lesser (1.0f, left)) * (quick * quick) - kUnheard);
            w.hums    = greater (w.hums, 1.0f - left * (kWayOpen / kHumsUnder));
        }
        w.hums = w.hums * lesser (1.0f, 2.0f * velum);
        w.shaky  = 1.0f + 2.0f * greater (0.0f, 0.8f - a);
        // (a singer hears that the note is not right only while there is a voice to hear)
        const Four aside = move (b.aside, asideBy * lesser (1.0f, 3.0f * a));
        w.cents  = m.loose * aside - dip - 90.0f * pressed + 10.0f * (push - 1.0f) + 60.0f * folds;

        // (vocal fry: slack folds let go one pulse at a time, until the lungs have got hold of them)
        q.creaking = of (q.creaks).sum() > 0.0f;
        if (q.creaking)
        {
            const Four left = greater (0.0f, of (q.creaks) - whereUnder (0.15f, a, m.dt)), x = lesser (1.0f, left * (1.0f / kCreaksOut));
            left.to (q.creaks);
            w.creak = x * x * (3.0f - 2.0f * x);
            w.cents = w.cents - w.creak * (1200.0f * std::log2 (std::max (1.0f, m.f0 / kCreaksUnder)));
        }

        q.sounds = (w.voice + w.breath + w.rush[0] + w.rush[1] + w.rush[2]).sum() > 0.0f;
        const bool waits = ! q.sounds && *std::min_element (q.gesture, q.gesture + kFour) + 1 >= std::min (plan.size(), plan.breathFrom())      // (never behind a T: a body that waits stands still)
                        && *std::min_element (q.next, q.next + kFour) > clock + 0.02f && abs (of (b.push.to) - push).sum() < 0.05f;
        q.quiet = waits ? q.quiet + m.dt : 0.0f;
        return w;
    }

    /** Four throats: where the formants are now, and the numbers of their resonators. */
    void tune (Row& q, Moment& m, Four mouthOpen, Four slow, Four loud, Four moved) noexcept
    {
        const Four at = between (-0.12f, of (q.vowel), 1.12f);
        const Four hum = between (0.0f, mix (of (q.hum[0]), of (q.hum[1]), at), 1.0f);
        const Four closed = greater (hum, of (q.closed)), velum = greater (greater (hum, of (q.velum)), m.nose);
        closed.to (q.shut);
        const float person = std::min (1.0f, m.loose);
        const float f0 = m.f0, perHz = kTwoPi / sr, perWidth = kPi / sr;
        const Four opens = between (0.0f, (0.7f - of (q.pull)) * 5.0f, 1.0f);              // (a consonant keeps the mouth small; as soon as it lets go the mouth opens)
        Four below = 0.0f, belowIt = 0.0f;
        for (int f = 0; f < kFormants; ++f)
        {
            Four hz = mix (of (q.hz[0][f]), of (q.hz[1][f]), at), bw = mix (of (q.bw[0][f]), of (q.bw[1][f]), between (0.0f, at, 1.0f));
            // The mouth: opening it raises the first formant most, closing it and rounding the lips lowers them all.
            hz = hz * exp2Of (greater (0.0f, mouthOpen) * VoicesNote::kMouthUp[f] + lesser (0.0f, mouthOpen) * VoicesNote::kMouthDown[f]);
            bw = bw * (1.0f + 0.25f * mouthOpen) * (f == 0 ? 1.0f : 1.2f - 0.4f * m.effort);
            // (Ooh and Uuh: breath would ring in a first formant that low)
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
            // Lips shut: the voice stays in the nose, whose resonances are few, low and dull.
            hz = mix (vowel, noseHz, closed);
            bw = mix (bw, Four (noseBw), closed);

            // Klatt's resonator, unity at 0 Hz, from numbers that stay exact for low formants at high sample rates
            const Four w = lesser (hz * perHz, 2.7f), w2 = w * w, x = bw * perWidth;
            const Four rise = w2 * (0.5f - w2 * (0.041666667f - w2 * (0.0013888889f - w2 * (2.4801587e-5f - w2 * (2.7557319e-7f - w2 * 2.0876757e-9f)))));      // 1 - cos w
            const Four e = x * (1.0f - x * (0.5f - x * (0.16666667f - x * 0.041666667f))), rr = 1.0f - e;                                                      // 1 - exp (-x)
            (e * e + 2.0f * rr * rise).to (q.a[f]);
            (2.0f * rr * (1.0f - rise)).to (q.b[f]);
            (-1.0f * rr * rr).to (q.c[f]);
        }
        nose (q, m, closed, velum, person);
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
        const Four zeroHz = mix (mix (270.0f, 450.0f, velum), Four (m.tongue ? kGapTongue : kGapLips), closed) * own, zeroBw = mix (100.0f, 150.0f, closed);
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
        for (int h = 1; h <= 12; ++h)
        {
            const float hz = m.f0 * (float) h;
            if (hz > 5000.0f) break;
            Four through = sentUp (q, m, h);
            for (int f = 0; f < 3; ++f)
            {
                const Four x = hz * inv[f], x2 = x * x, d = 1.0f - x2;
                through = through / (d * d + x2 * broad[f]);
            }
            power = power + through;
        }
        return evenedOut (power);
    }
    /** The power their folds put into one overtone. */
    static Four sentUp (const Row& q, const Moment& m, int h) noexcept
    {
        const float hz = m.f0 * (float) h, t1 = hz / m.tiltHz, t2 = hz / m.roundHz, t3 = hz * 0.001f;
        const Four  top = 1.0f + m.shelf + kWomanShelf * of (q.woman);
        return (h == 1 ? 0.45f : 1.0f) * (1.0f + top * top * (t3 * t3)) / ((float) (h * h) * (1.0f + t1 * t1) * (1.0f + t2 * t2) * (1.0f + t3 * t3));
    }
    static Four evenedOut (Four power, float least = 0.05f) noexcept
    {
        float is[kFour];
        power.to (is);
        for (auto& x : is) x = clampf (std::pow (std::max (x, 1.0e-6f), -0.5f * VoicesNote::kEvenOut), least, 5.0f);
        return of (is);
    }
    void findRegister (Row& q, ChantRegister wanted) const noexcept
    {
        for (int i = 0; i < kFour; ++i)
        {
            const ChantSwing x = swingOf (q.voiceKind[i], pitchSlow, wanted);
            q.thin[i] = x.thin;
            q.apartNow[i] = x.apart;
            q.tip[i] = x.tip;
            q.slack[i] = x.slack;
            q.weight[i] = x.weight;
        }
        q.swungAt = pitchSlow;
    }
    /** How the folds of these four swing on this note, in their register and with this effort, when nothing else happens. */
    Swing swingsNow (const Row& q, const Moment& m) const noexcept
    {
        const float x = clampf ((m.effort - kSoftly) * (2.0f / (kLoudly - kSoftly)), 0.0f, 2.0f);
        const int   k = std::min (1, (int) x);
        const auto  by = [k, t = x - (float) k] (const float (&of)[3]) { return mix (of[k], of[k + 1], t); };
        const Four thin = of (q.thin), apart = of (q.apartNow), tip = of (q.tip);
        const float chest = std::log2 (by (kFoldsHz[0])), head = std::log2 (by (kFoldsHz[1]));
        Swing w;
        w.open = mix (by (kFoldsOpen[0]) - kFirmer * clampf (pitchSlow - kFirmerFrom, 0.0f, 14.0f) * (1.0f - of (q.woman)), Four (by (kFoldsOpen[1])), thin) + kApartOpen * apart - kWeighs * of (q.weight) + 0.1f * m.lowNote;
        w.open = w.open + (kTipOpen - w.open) * tip;
        w.hz   = 8192.0f * exp2Of (chest - 13.0f + (head - chest) * thin) * (1.0f + (kApartHz - 1.0f) * apart);
        w.hz   = w.hz + (kTipAt * m.f0 - w.hz) * tip;
        w.top  = mix (by (kFoldsTop[0]), by (kFoldsTop[1]), thin) * (1.0f + (kApartTop - 1.0f) * apart) * (1.0f - tip) * exp2Of (of (q.bright));
        return w;
    }
    /** The power such folds put into one overtone: that of the pulse of a cycle (see sayWords), and what is left of it. */
    static Four sentWords (const Swing& w, const Moment& m, int h) noexcept
    {
        float open[kFour], pulse[kFour];
        w.open.to (open);
        for (int i = 0; i < kFour; ++i)
        {
            const float a = kTwoPi * (float) h * open[i], c = std::cos (a), s = std::sin (a), by = 1.0f / a, by2 = by * by, by3 = by2 * by;
            const float re = 2.0f * (c + a * s - 1.0f) * by2 - 3.0f * (s * by + 2.0f * c * by2 - 2.0f * s * by3);
            const float im = 2.0f * (a * c - s) * by2 - 3.0f * (c * by - 2.0f * s * by2 - 2.0f * c * by3 + 2.0f * by3);
            pulse[i] = open[i] * open[i] * (re * re + im * im);
        }
        const float hz = m.f0 * (float) h, t3 = hz * 0.001f;
        const Four  t1 = hz / w.hz, t2 = 0.5f * t1, top = 1.0f + w.top;
        return of (pulse) * (kPulsesAre * (1.0f + top * top * (t3 * t3)) / ((1.0f + t1 * t1) * (1.0f + t2 * t2) * (1.0f + t3 * t3)));
    }

    /** How much of a steady tone gets out through the nose while the mouth is shut (its power). It is next to the same in all of these throats, whatever
        vowel the mouth behind the lips is shaped for: a broad resonance at 330 Hz, and hardly anything above it. */
    static float throughNose (float hz) noexcept
    {
        const float x = hz * (1.0f / 330.0f), a = 1.0f - x * x;
        return 0.5f + 17.8f / (a * a + 0.44f * x * x);
    }

    /** How loud a chant will be, for either vowel. What a mouth really lets through decides it, not where its resonances were meant to be:
        on a high note the first overtone alone is nearly all there is, and it matters a lot how near to it a resonance has come. And
        what counts is the ear, which hears less of a ground tone at 250 Hz than of one at a thousand: a soprano's low U is hardly more. */
    void evenWords (Row& q, const Moment& m, const ChantMouth& mouth) noexcept
    {
        const bool  two = plan.vowel (0) != plan.vowel (1);
        const int   all = mouth.halves ? 3 : 2;
        const Swing w = swingsNow (q, m);
        Four power[3] = { 0.0f, 0.0f, 0.0f }, hummed = 0.0f;
        for (int h = 1; h <= 28 && m.f0 * (float) h < 4500.0f; ++h)
        {
            const float hz = m.f0 * (float) h;
            const Four  sent = sentWords (w, m, h) * (hz * hz / (hz * hz + kHeardFrom * kHeardFrom));
            for (int ab = 0; ab < all; ++ab)
            {
                if (ab == 1 && ! two) continue;
                // (a voice is never still: a ground tone goes up and down over the resonance that carries it, and is not as loud as it would be right on it)
                Four through = mouth.passes (ab, hz, sr);
                if (h == 1) through = 0.7f * through + 0.15f * (mouth.passes (ab, hz * 0.955f, sr) + mouth.passes (ab, hz * 1.047f, sr));
                power[ab] = power[ab] + sent * through;
            }
            hummed = hummed + sent * throughNose (hz);
        }
        // (at the top of a soprano's voice the note stands right on the first resonance: that lifts it by more than 26 dB)
        for (int ab = 0; ab < all; ++ab) (evenedOut (power[ab == 1 && ! two ? 0 : ab], 0.01f) * of (q.keeps)).to (q.evenFor[ab]);
        (evenedOut (hummed, 0.01f) * of (q.keeps) * kHumsBelow).to (q.evenShut);
        q.evenAt = m.f0;
    }
    void even (Row& q, const Moment& m, const ChantMouth& mouth, bool begins, float sungHz) noexcept
    {
        if (chanting)
        {
            if (std::abs (sungHz - q.evenAt) > 0.03f * q.evenAt)
            {
                Moment there = m;
                there.f0 = sungHz;
                evenWords (q, there, mouth);
            }
            const Four now = asItSays (q.evenFor, of (q.body.tongue.at));
            (carries ? mix (now, of (q.evenWas), of (q.body.comes.at)) : now).to (q.evenTo);
            if (begins) of (q.evenTo).to (q.even);
            return;
        }
        const Four hz[3] = { of (q.nowHz[0]), of (q.nowHz[1]), of (q.nowHz[2]) }, bw[3] = { of (q.nowBw[0]), of (q.nowBw[1]), of (q.nowBw[2]) };
        evenGain (q, m, hz, bw).to (q.evenTo);
        if (! begins) return;
        of (q.evenTo).to (q.even);
        if (! talking) return;
        const Four nose = of (q.nose), shut[3] = { kNoseHz[0] * nose, kNoseHz[1] * nose, kNoseHz[2] * nose }, dull[3] = { std::max (kNoseBw[0], m.f0 * 0.25f), std::max (kNoseBw[1], m.f0 * 0.25f), std::max (kNoseBw[2], m.f0 * 0.25f) };
        evenGain (q, m, shut, dull).to (q.evenShut);
    }

    /** Folds, lungs and throats of four singers who hold a note. */
    void sing (Row& q, const Moment& m, const Folds& g, Four* out, int n) noexcept
    {
        const float* hissing = whiteNoise().data() + (dice.nextU32() >> 18);      // (one of 2^14 places)
        Four phase = of (q.phase), jit = of (q.jit), lp1 = of (q.lp1), lp2 = of (q.lp2), low = of (q.low), high = of (q.high), air1 = of (q.air1), air2 = of (q.air2);
        Four amp = of (q.amp), air = of (q.air), band = of (q.band);
        Four y1[kFormants], y2[kFormants], a[kFormants], b[kFormants], c[kFormants];
        for (int f = 0; f < kFormants; ++f) { y1[f] = of (q.y1[f]); y2[f] = of (q.y2[f]); a[f] = of (q.a[f]); b[f] = of (q.b[f]); c[f] = of (q.c[f]); }
        const Four round = m.round, shelfBy = m.shelfA, shelf = g.shelf, shaky = m.jitter, shimmer = m.shimmer, shineBy = shineA, up = airHigh, down = airLow;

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
            jit = jit + round1 * 0.1f * (hiss * shaky - jit);

            lp1 = lp1 + g.tilt * (y * (1.0f + jit * shimmer) - lp1);
            lp2 = lp2 + round * (lp1 - lp2);
            low = low + shelfBy * (lp2 - low);
            amp = amp + g.ampStep;
            air = air + g.airStep;
            band = band + g.bandStep;
            const Four voice = (lp2 + shelf * (lp2 - low)) * amp;
            high = high + shineBy * (voice - high);
            // Breath: through the same throat, leaning on the cycle of the folds; and the band of it that nothing holds back
            air1 = air1 + up * (hiss - air1);
            air2 = air2 + down * (air1 - air2);
            Four v = voice + hiss * (0.8f + 0.2f * flow) * air + 1.0e-18f;
            const Four over = (voice - high) * g.shine + (air1 - air2) * band;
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
        for (int f = 0; f < kFormants; ++f) { y1[f].to (q.y1[f]); y2[f].to (q.y2[f]); }
    }

    /** Folds, lungs and throats of four singers who chant (ChantMouth.h). The folds are those of a held note; whatever they send up
        goes through a mouth that moves. A voice has next to nothing to say above 10 kHz: folds and mouth go on in steps of two samples
        (or four, or eight, see ChantMouth::everyFor). Only what hisses at the teeth is worked out for every one. */
    void singWords (Row& q, ChantMouth& mouth, const Moment& m, const Folds& g, Four* out) noexcept
    {
        if      (mouth.every == 2) sayWordsOf<2> (q, mouth, m, g, out);
        else if (mouth.every == 4) sayWordsOf<4> (q, mouth, m, g, out);
        else                       sayWordsOf<8> (q, mouth, m, g, out);
    }
    template <int every>
    void sayWordsOf (Row& q, ChantMouth& mouth, const Moment& m, const Folds& g, Four* out) noexcept
    {
        // (four or more on a note: nobody is heard swing by swing, and the work for that is left out)
        if (m.choir < 1.0f) { if (q.creaking) sayWords<every, true, true>  (q, mouth, m, g, out); else sayWords<every, false, true>  (q, mouth, m, g, out); }
        else                { if (q.creaking) sayWords<every, true, false> (q, mouth, m, g, out); else sayWords<every, false, false> (q, mouth, m, g, out); }
    }
    template <int every, bool creaks, bool alone>
    void sayWords (Row& q, ChantMouth& mouth, const Moment& m, const Folds& g, Four* out) noexcept
    {
        constexpr int samples = kWordBlock, steps = samples / every;
        const float* hissing = whiteNoise().data() + (dice.nextU32() >> 18);
        Four phase = of (q.phase), jit = of (q.jit), lp1 = of (q.lp1), lp2 = of (q.lp2), low = of (q.low), air1 = of (q.air1), air2 = of (q.air2), air3 = of (q.air3);
        Four amp = of (q.amp), air = of (q.air), under1 = 0.0f, under2 = 0.0f, blown = 0.0f;
        if constexpr (alone) { under1 = of (q.under1); under2 = of (q.under2); blown = of (q.blown); }
        const Four ampStep = g.ampStep * (float) every, airStep = g.airStep * (float) every;
        const Four inc = lesser (0.45f, g.inc * (float) every), inv = 1.0f / inc;
        const Four tilt = g.tilt, round = 1.0f - (1.0f - tilt) * (1.0f - tilt);
        const Four shelfBy = shelfWords, shelf = g.shelf, shimmer = m.shimmer, softly = whirlsTo, from1 = whirlsFrom, whirls = kWhirls / std::sqrt ((float) every);

        // What rushes out in front of tongue or lips
        constexpr int limbs = ChantMouth::numLimbs;
        const bool   draws = q.draws;
        bool hisses[limbs], any = false;
        Four loud[limbs], step[limbs], inside[limbs];
        for (int l = 0; l < limbs; ++l)
        {
            loud[l] = of (q.body.rush[l]);
            step[l] = (g.hiss[l] - loud[l]) * (1.0f / (float) samples);
            hisses[l] = (loud[l] + g.hiss[l]).sum() > 1.0e-6f;
            any = any || hisses[l];
            inside[l] = 0.0f;
            g.hiss[l].to (q.body.rush[l]);
        }
        const float* rushing = any ? whiteNoise().data() + (dice.nextU32() >> 18) : nullptr;
        const Four ng = of (q.noiseG), nk = of (q.noiseK), a1 = 1.0f / (1.0f + ng * (ng + nk)), a2 = ng * a1, in = kHisses * loudness * nk;
        Four s1 = of (q.s1), s2 = of (q.s2), drawn = of (q.drawn), teeth[every];
        for (int e = 0; e < every; ++e) teeth[e] = of (mouth.teeth[e]);
        Four beat = of (q.beat), beats = of (q.beats);

        constexpr int glides = std::max (1, steps / ChantMouth::kGlides), glidesAtOnce = std::max (1, ChantMouth::kGlides / steps);      // (so many steps from one of them to the next; or, at the highest sample rates, so many of them in a step)
        for (int k = 0; k < steps; ++k, out += every)
        {
            if (k % glides == 0) for (int i = 0; i < glidesAtOnce; ++i) mouth.goOn();
            // The flow through the folds over one cycle is x^2 - x^3 while they are open (see sing)
            const Four white = Four::from (hissing + k * kFour), at = phase * g.over;
            const Four flow = whereUnder (at, 1.0f, 6.75f * at * at * (1.0f - at));
            Four y = whereUnder (at, 1.0f, at * (2.0f - 3.0f * at)), after = phase - g.open;
            after = after + whereUnder (after, 0.0f, 1.0f);
            // (they snap shut: that step is smoothed over two points on either side, or its overtones above 12 kHz would come back as tones that are none)
            const auto snap = [] (Four x) { const Four wide = greater (0.0f, 2.0f - x), near = greater (0.0f, 1.0f - x), w2 = wide * wide, n2 = near * near; return w2 * w2 - 4.0f * n2 * n2; };
            y = y + (snap ((1.0f - after) * inv) - snap (after * inv)) * (1.0f / 24.0f);
            const Four next = phase + inc * (1.0f + jit), round1 = whole (next);
            phase = next - round1;
            if constexpr (creaks)
            {
                // (one pulse goes through, the ones behind it do not, or not yet all of them. No two of these pauses are equally long)
                y = y * (1.0f - g.creak * (1.0f - whereUnder (beat, 0.5f, 1.0f)));
                beat = beat + round1;
                const Four goesOn = whereUnder (beat, beats, 1.0f);
                beats = beats + (1.0f - goesOn) * (g.beats * (1.0f + 0.3f * white) - beats);
                beat = beat * goesOn;
            }
            jit = jit + round1 * 0.45f * (white * g.shaky - jit);

            lp1 = lp1 + tilt * (y * (1.0f + jit * shimmer) - lp1);
            lp2 = lp2 + round * (lp1 - lp2);
            low = low + shelfBy * (lp2 - low);
            amp = amp + ampStep;
            air = air + airStep;
            // (numbers that die away to nothing are slow: there is always a trace of breath)
            air1 = air1 + softly * (white - air1);
            air2 = air2 + from1 * (air1 - air2);
            const Four high = air1 - air2;
            air3 = air3 + from1 * (high - air3);
            Four breath = (high - air3) * (whirls * air + 1.0e-18f);
            if constexpr (alone)
            {
                // (the air that goes with the voice: next to none of it at the ground tone, all of it from the third overtone up, and less again towards
                //  the top. It is as loud as the voice lets it be, and it comes and goes with every swing of the folds as the rest of the breath does)
                under1 = under1 + g.blowsFrom * (white - under1);
                const Four over = white - under1;
                under2 = under2 + g.blowsFrom * (over - under2);
                const Four now = over - under2;
                breath = breath + (now + blown) * (g.blows * amp);
                blown = now;
            }
            const Four voice = (lp2 + shelf * (lp2 - low)) * amp, open = 1.0f + g.pulsed * (1.4f * flow - 0.65f);

            // (what began at the teeth waits for one step: so long the rest of it is under way)
            Four before[every];
            for (int e = 0; e < every; ++e) { before[e] = teeth[e]; teeth[e] = 0.0f; }
            if (any)
            {
                for (auto& x : inside) x = 0.0f;
                for (int e = 0; e < every; ++e)
                {
                    const Four rush = Four::from (rushing + (k * every + e) * kFour);
                    if (draws) drawn = drawn + drawsTo * (rush - drawn);
                    const Four v3 = (draws ? drawn : rush) - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + ng * v1;
                    s1 = 2.0f * v1 - s1;
                    s2 = 2.0f * v2 - s2;
                    for (int l = 0; l < limbs; ++l)
                    {
                        loud[l] = loud[l] + step[l];
                        const Four hiss = v1 * in * loud[l];
                        inside[l] = inside[l] + hiss * ((1.0f - ChantMouth::kTeeth[l]) / (float) every);
                        teeth[e]  = teeth[e] + hiss * ChantMouth::kTeeth[l];
                    }
                }
            }
            mouth.spread<every> (mouth.step (voice, breath, open, g.give - g.swallows * flow, inside, any ? hisses : nullptr), out);
            for (int e = 0; e < every; ++e) out[e] = out[e] + before[e];
        }

        for (int e = 0; e < every; ++e) teeth[e].to (mouth.teeth[e]);
        if constexpr (creaks) { beat.to (q.beat); beats.to (q.beats); }
        s1.to (q.s1); s2.to (q.s2); drawn.to (q.drawn);
        phase.to (q.phase); jit.to (q.jit); lp1.to (q.lp1); lp2.to (q.lp2); low.to (q.low); air1.to (q.air1); air2.to (q.air2); air3.to (q.air3);
        amp.to (q.amp); air.to (q.air);
        if constexpr (alone) { under1.to (q.under1); under2.to (q.under2); blown.to (q.blown); }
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
    static float first1 (Four x) noexcept { float v[kFour]; x.to (v); return v[0]; }
    static constexpr float kNoseHz[kFormants] = { 275.0f, 1750.0f, 3050.0f, 3600.0f, 4050.0f }, kNoseBw[kFormants] = { 175.0f, 650.0f, 470.0f, 380.0f, 250.0f };
    static constexpr float kNoseSize[ChoirBus::kParts] = { 0.96f, 1.0f, 1.07f, 1.11f };
    static constexpr float kShutPole = 980.0f, kGapLips = 910.0f, kGapTongue = 1650.0f, kThroughNose = 0.45f;

    float sr = 48000.0f, controlDt = 0.0f, loudness = 1.0f;
    float lungsBy = 1.0f, foldsBy = 1.0f, dipsBy = 1.0f, asideBy = 1.0f, groovesBy = 1.0f, givesWay = 1.0f, roundsOff = -0.0004f;
    float slowly = 1.0f, listens = 1.0f, slowBy = 1.0f, quickBy = 1.0f, loudBy = 1.0f, comes = 1.0f, gains = 1.0f, yieldsBy = 1.0f, changesBy = 1.0f, letsGo = 1.0f, settles = 1.0f, puffs = 1.0f, evens = 1.0f, speaks = 1.0f, parts = 1.0f, shutsBy = 1.0f, velumBy = 1.0f;
    float shelfA = 0.1f, shineA = 0.5f, airHigh = 0.5f, airLow = 0.3f, whirlsTo = 0.4f, whirlsFrom = 0.3f, blowsStep = 0.0005f, shelfWords = 0.2f, drawsTo = 0.4f, burstFalls = 0.99f, noiseRises = 0.01f;
    std::array<Row, (size_t) kRows> rows;
    std::array<ChantMouth, (size_t) kRows> mouths;        // (only a chant needs them)
    ChantLife  life;                                       // (and what no two notes of somebody who sings alone have in common)
    std::array<ChantShades, kRows> shades;                 // (the colors of four in a choir, each moving by itself)
    bool  lives = false;
    float setsOut = 0.0f;                                  // how far away the note before was, in semitones
    ChantFloor floor;                                     // (and that)
    /** What a chant has sung ahead of time: close by, and on its way to the stage. */
    struct Ahead { float left[kWordBlock], right[kWordBlock]; ChoirBusOf<kWordBlock> bus; int due = 0; } ahead;
    float seconds = 0.0f, pitchSlow = 60.0f, crowd = 0.0f, left = 1.0f, right = 1.0f, letGo = 0.0f, wasLevel = 0.0f, releasedAt = 0.0f, glide = 0.0f, bright = 0.0f;
    int   block = 0, live = 0, turn = 0, ownGroup = 0, seated = 0;       // (who sits here now, see seat)
    bool  joined = false, gone = false, talking = false;
    ChantPlan plan;                    // what this note chants, if it does
    bool  chanting = false, anew = true, spent = false, overtaken = false, hurries = false;      // spent: everybody has sung their last; overtaken: the next syllable has begun; hurries: the next word has
    ChantCall comesNext;               // the word that came while this one was sung (chant 0: none), and when that was on this clock
    float cameAt = 0.0f, lasts = 0.0f, carried = 0.0f, comesToRest = 0.7f;      // lasts: when its key will go up, if that is known (0: it is not); carried: how far the note before is away that is still in their throats, in semitones; comesToRest: how soon they come to rest on this one
    bool  underWay = false;                                // they are still on their way from it
    bool  wentOver = false, joinsOn = false;      // this word has gone over into the next one; it has come from the one before
    bool  carries = false, byNote = false;             // .. and it is the same mouths that go on (see takeOver); nobody was asked for by name
    float swellsOn = 0.0f, swellsNow = 0.0f;               // how much of its vibrato had grown on the note before, and has on this one (VoicesParams::vibBuilds)
    float singsNow = 60.0f, sungAt = 60.0f, swingsOn = 0.0f, effortNow = 0.5f, levelOff = 0.0f, spokenTo = 1.0f, colourNow = 0.0f;      // for whoever goes on from here: the note, how much of the vibrato there is, how hard they sing, how loud (and what is still left of the difference), how much this chant has to be sung louder, and its colour
    int   sung = 1, place = 0;         // see ChantCall
    bool  phraseEnds = false, verseEnds = false;
    float clock = 0.0f;                // seconds since its key, or since the first key of its chord
    Manner manner = kManner[0][2];     // how it is sung now
    float colour = 0.0f, below = 0.0f, bites = 1.0f;      // what the hand of the director shows, see ChantGesture
    float trimDb = 0.0f, spoken = 1.0f, lean[2] = { 1.0f, 1.0f }, leaning = 1.0f, yields = 1.0f, tuned = 0.0f, tunedTo = 0.0f;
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
