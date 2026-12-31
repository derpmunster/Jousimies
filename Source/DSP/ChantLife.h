/*
  ==============================================================================
    Jousimies - ChantLife.h

    WHAT A SINGER NEVER DOES TWICE. A voice that sings alone was set against fifteen
    recorded singers on the same notes (tools/bench/singers), and a program told the two
    apart by three things: the color of a held note hardly moved, its treble was there at
    once, and one note was too much like the next. So here every note is given a course of
    its own (how it swells and gives way, how late its treble comes, from where its pitch
    begins and where it goes, how long the way from the last note takes), and sixteen narrow
    bands of the voice drift, each by itself, and swing with the vibrato, each in its own way.

    It is one voice all the way through: nothing here is delayed or doubled.
    One of these belongs to the singer. Somebody who goes on to another note takes it along.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include "Four.h"
#include <algorithm>
#include <cmath>

namespace jousimies::dsp
{

class ChantLife
{
public:
    static constexpr int kRows = 4, kBands = kRows * Four::kSize;

    void prepare (float sampleRate, uint32_t seed) noexcept
    {
        sr = sampleRate;
        dice.setSeed (seed);
        for (int i = 0; i < 8; ++i) (void) dice.nextU32();
        for (int b = 0; b < kBands; ++b)
        {
            hz[b] = kFirstHz * std::exp2 (kApart * (float) b);
            const float g = std::tan (kPi * std::min (0.45f, hz[b] / sr)), k = 1.0f / kSharp, a = 1.0f / (1.0f + g * (g + k));
            g1[b / 4][b % 4] = g;   a1[b / 4][b % 4] = a;   k1[b / 4][b % 4] = k;
            high[b] = clampf (std::log2 (hz[b] / 800.0f) * 0.5f, 0.0f, 1.0f);                  // 0 at 800 Hz .. 1 from 3200 Hz up
            buzzes[b] = clampf (std::log2 (hz[b] / 2200.0f), 0.0f, 1.0f);                             // (none at 2200 Hz .. all of it from 4400 Hz up)
            treble[b] = clampf (std::log2 (hz[b] / 800.0f), 0.0f, 1.0f);                       // 0 at 800 Hz .. 1 from 1600 Hz up
        }
        entersBy = 1.0f / (kEntersFor * sr);
        clear();
    }
    void clear() noexcept
    {
        entry = back = 1.0f;
        for (int r = 0; r < kRows; ++r) for (int i = 0; i < Four::kSize; ++i) s1[r][i] = s2[r][i] = gain[r][i] = goal[r][i] = 0.0f;
        for (int b = 0; b < kBands; ++b) { slow[b] = normal(); quick[b] = soft1[b] = soft2[b] = 0.0f; tint[b] = tintTo[b] = 0.0f; along[b] = normal(); }
        pitchQuick = pitchQuick2 = 0.0f;
        went = came = wentIn = cameOut = evensBy = 0.0f;
        evens = 1.0f;
        rests = 0;
        ground1 = ground2 = groundIs = wholeIs = groundBy = groundStep = 0.0f;
        released = -1.0f;
    }

    /** A note begins, out of silence or (goesOn) from the one before. soundsAfter: the seconds until its vowel is there. */
    void begin (bool goesOn, bool woman, float soundsAfter, float semitones, float lasts = 0.0f) noexcept
    {
        at = -std::max (0.0f, soundsAfter);
        // (whoever had begun to let go when the next note came is back in a few milliseconds, and not from one sample to the next)
        back = goesOn ? back * falling() : 1.0f;
        aside = -1.0f;
        onset = clampf ((woman ? kOnset[1] : kOnset[0]) + (woman ? kOnsetBy[1] : kOnsetBy[0]) * normal(), -4.0f, 1.0f);
        climbs = goesOn ? clampf (0.9f * climbs + (woman ? kClimbs[1] : kClimbs[0]) * semitones, -5.0f, 5.0f) : 0.0f;
        swing = std::exp2 ((woman ? kSwing[1] : kSwing[0]) + kSwingBy * normal());
        released = -1.0f;
        const float middle = kTints[0] * normal(), top = kTints[1] * normal();
        for (int b = 0; b < kBands; ++b)
        {
            tintTo[b] = (middle * (1.0f - high[b]) + top * high[b]) * std::min (1.0f, 2.0f * high[b]) + kTintEach * normal();
            along[b] = 0.6f * along[b] + 0.8f * normal();
            if (! goesOn) tint[b] = tintTo[b];
        }
        restless = std::exp2 (clampf (kRestless * normal(), -2.0f, 1.3f));
        hurried  = std::exp2 (clampf (kHurried * normal(), -4.0f, 1.3f));
        buzzing  = std::exp2 (clampf (kBuzzBy * normal(), -4.0f, 1.3f));
        levelWas = goesOn ? level : 0.0f;
        const float often = normal();
        swells   = goesOn ? kSwellsJoined * std::abs (often) : std::min (12.0f, kSwells * often * often);      // (most notes are there at once, a few grow for long)
        bridges  = goesOn ? kBridges[0] + kBridges[1] * normal() : 0.0f;
        swellsBy = 0.25f + 0.5f * dice.nextUnipolar();
        givesWay = kGivesWay * std::abs (normal());
        givesFrom = 0.3f + 0.8f * dice.nextUnipolar();
        late     = goesOn ? kLateJoined * normal() : std::max (0.0f, kLate + kLateBy * normal());
        lateFor  = (goesOn ? 0.12f : kLateFor) * std::exp2 (0.8f * normal());
        begins   = goesOn ? kSettles[0] + kSettles[1] * normal() : 0.0f;
        scoops   = goesOn ? 0.0f : (woman ? kScoops[2] + kScoops[3] * normal() : kScoops[0] + kScoops[1] * normal());
        leansTo  = kLeans[0] + kLeans[1] * normal();
        wayTakes = clampf (kWay * std::exp2 (kWayBy * normal()), 0.07f, 0.34f);
        if (lasts > 0.0f) wayTakes = std::min (wayTakes, std::max (0.05f, kWayOfNote * lasts));       // (a quick note is reached quickly, or it is never there)
        passes   = std::max (0.0f, 0.5f + 0.4f * normal());
        rings    = woman ? kRings[1] : kRings[0];
        lets     = clampf ((woman ? kLets[1] : kLets[0]) * std::exp2 (1.2f * normal()), 0.012f, 0.2f);
    }
    /** Nothing sounds: what the filters still hold of the last note is not let out into the next one (a tick at its beginning). */
    void rest() noexcept
    {
        for (int r = 0; r < kRows; ++r) for (int i = 0; i < Four::kSize; ++i) s1[r][i] = s2[r][i] = 0.0f;
        ground1 = ground2 = 0.0f;
    }
    /** A voice that comes in out of silence: whatever was pressing already, it is there within a few milliseconds and not from one sample to the next. */
    void comesIn() noexcept { entry = 0.0f; }
    void stepBack() noexcept { aside = 0.0f; }
    void letGo() noexcept { if (released < 0.0f) released = 0.0f; }

    /** The ground of a woman's voice: the lowest overtone, which carries a trained one. Where the mouth leaves it far behind the next (an open
        vowel in the middle of her range), the voice sounds as if it came through the nose. hz: the note as it sounds; 0: a man, who has none of this. */
    void standsOn (float noteHz, float amount, int samples) noexcept
    {
        const float g = std::tan (kPi * std::min (0.45f, std::max (20.0f, noteHz) / sr));
        groundA = 1.0f / (1.0f + g * (g + 1.0f / kGroundSharp));
        groundG = g;
        const float by = 1.0f - std::exp (-(float) samples / (sr * kGroundFor)), weight = 1.0f / (float) std::max (1, samples);
        groundIs += (groundWas * weight - groundIs) * by;
        wholeIs  += (wholeWas * weight - wholeIs) * by;
        groundWas = wholeWas = 0.0f;
        const float has = std::sqrt (groundIs / std::max (1.0e-12f, wholeIs));
        const float wants = noteHz > 0.0f && wholeIs > 1.0e-10f ? clampf (kGround / std::max (0.02f, has) - 1.0f, 0.0f, kGroundMost) * amount : 0.0f;
        groundStep = ((wants - groundBy) * by) / (float) std::max (1, samples);
    }

    /** One block further. wave: where the vibrato is, 1 = half a semitone. */
    void go (float dt, float amount, float wave, int samples) noexcept
    {
        at += dt;
        if (released >= 0.0f) released += dt;
        const float x = clampf (at / swellsBy, 0.0f, 1.0f);
        const float over = (at - 0.55f * wayTakes) / (0.7f * wayTakes), was = clampf (at * (1.0f / 0.16f), 0.0f, 1.0f);
        const float course = climbs - swells * (1.0f - x) * (1.0f - x) - givesWay * std::max (0.0f, at - givesFrom);
        level = levelWas + (course - levelWas) * was * was * (3.0f - 2.0f * was);
        lifts = bridges * std::exp (-over * over) * clampf (at * (1.0f / 0.03f), 0.0f, 1.0f);
        back += (1.0f - back) * (1.0f - std::exp (-dt / kBackIn));
        const float since = std::max (0.0f, at);
        // (where the bands go is looked at every 128 samples or so; on the way there they never go past it, however long a block is)
        if (rests <= 0) { rests = kRests; drift (dt * (float) kRests / (float) samples, amount, wave, since); }
        const Four share = 1.0f / (float) std::max (rests, samples);
        for (int r = 0; r < kRows; ++r) ((Four::from (goal[r]) - Four::from (gain[r])) * share).to (step[r]);
        rests -= samples;
        // (a high voice stands on one or two overtones: where the bands take one of them along, the color may change but not, for long, how loud the voice is)
        const float byLevel = 1.0f - std::exp (-dt / kEvensFor);
        wentIn  += (went - wentIn) * byLevel;
        cameOut += (came - cameOut) * byLevel;
        went = came = 0.0f;
        evensBy = ((cameOut > 1.0e-12f ? clampf (std::sqrt (wentIn / cameOut), 0.35f, 2.0f) : 1.0f) - evens) / (float) samples;
        const float byPitch = 1.0f - std::exp (-dt * 90.0f);
        pitchQuick  += (3.2f * normal() * std::sqrt (std::min (1.0f, dt * 180.0f)) - pitchQuick) * byPitch;
        pitchQuick2 += (pitchQuick - pitchQuick2) * byPitch;
        cents = amount * (kQuickCents * hurried * pitchQuick2 + begins * std::exp (-since / 0.22f) + scoops * std::exp (-since / kScoopFor) + leansTo * std::min (2.0f, since));
        if (aside >= 0.0f)
        {
            aside += dt;
            const float comesBack = clampf ((aside - kAsideFor) * (1.0f / kAsideFor), 0.0f, 1.0f), goes = clampf (aside * (1.0f / 0.03f), 0.0f, 1.0f);
            lifts -= kAside * goes * goes * (3.0f - 2.0f * goes) * (1.0f - comesBack * comesBack * (3.0f - 2.0f * comesBack));
            if (comesBack >= 1.0f) aside = -1.0f;
        }
        gainNow = std::exp2 (amount * (level + lifts) * (1.0f / 6.0206f)) * (1.0f + amount * (back - 1.0f)) * std::pow (falling(), amount);
    }
    float falling() const noexcept { return released < 0.0f ? 1.0f : std::exp (-released / lets); }
    float levelNow() const noexcept { return gainNow; }
    /** How softly the folds meet at first, against the usual (1). */
    float softness() const noexcept { return onset < -2.0f ? 0.0f : std::exp2 (onset) * std::min (1.0f, onset + 2.0f); }
    /** How far the lungs are pressing already (0 .. 1). */
    float readiness() const noexcept { return clampf (-0.5f * (onset + 0.5f), 0.0f, 1.0f); }
    /** And how much sooner they swing, against the usual (1). */
    float quickness() const noexcept { return std::exp2 (std::max (0.0f, -1.0f - onset)); }
    /** How wide the vibrato of this note is, against the usual (1). */
    float swingNow (float amount) const noexcept { return 1.0f + amount * (swing - 1.0f); }
    float centsNow() const noexcept { return cents; }
    /** The way from the note before: what is left of it (1 .. 0), and a little past the new one. */
    float wayLeft (float semitones) const noexcept
    {
        const float x = clampf (at / wayTakes, 0.0f, 1.0f), y = std::pow (x, kSetsOutSlowly), left = 1.0f - y * y * (3.0f - 2.0f * y);
        const float after = std::max (0.0f, at - 0.8f * wayTakes) * (1.0f / 0.09f);
        return left - passes * std::min (0.12f, 0.25f / std::max (0.5f, std::abs (semitones))) * after * std::exp (1.0f - after) * 0.8f;
    }
    bool isThere() const noexcept { return at > wayTakes + 0.7f; }

    /** The sixteen bands of one sample. */
    inline float process (float in) noexcept
    {
        const float lowest = groundA * (ground1 + groundG * (in - ground2)), under = ground2 + groundG * lowest, ground = lowest * (1.0f / kGroundSharp);
        ground1 = 2.0f * lowest - ground1;
        ground2 = 2.0f * under - ground2;
        groundWas += ground * ground;
        wholeWas  += in * in;
        groundBy  += groundStep;
        Four sum = 0.0f;
        for (int r = 0; r < kRows; ++r)
        {
            const Four x = in, z1 = Four::from (s1[r]), z2 = Four::from (s2[r]), g = Four::from (g1[r]), a = Four::from (a1[r]), k = Four::from (k1[r]);
            const Four band = a * (z1 + g * (x - z2)), low = z2 + g * band, by = Four::from (gain[r]) + Four::from (step[r]);
            (2.0f * band - z1).to (s1[r]);
            (2.0f * low - z2).to (s2[r]);
            by.to (gain[r]);
            sum = sum + by * (k * band);
        }
        const float out = in + sum.sum() + groundBy * ground;
        went += in * in;
        came += out * out;
        evens += evensBy;
        if (entry >= 1.0f) return out * evens;
        entry += entersBy;
        return out * evens * entry * entry * (3.0f - 2.0f * std::min (1.0f, entry));
    }

private:
    /** The bands, every now and then: where each of them goes meanwhile. */
    void drift (float dt, float amount, float wave, float since) noexcept
    {
        const float toSlow = 1.0f - std::exp (-dt / kSlowFor), toQuick = 1.0f - std::exp (-dt / kQuickFor), toTint = 1.0f - std::exp (-dt / 0.09f), softly = 1.0f - std::exp (-dt / 0.008f), toBuzz = 1.0f - std::exp (-dt / kBuzzFor);
        const float bySlow = std::sqrt (toSlow * (2.0f - toSlow)), byQuick = std::sqrt (toQuick * (2.0f - toQuick)), byBuzz = std::sqrt (toBuzz * (2.0f - toBuzz));
        const float comes = late * std::exp (-since / lateFor), lags = released < 0.0f ? 0.0f : std::min (24.0f, rings * 8.7f * released / lets);
        for (int b = 0; b < kBands; ++b)
        {
            slow[b]  += -toSlow * slow[b] + bySlow * normal();
            quick[b] += -toQuick * quick[b] + byQuick * normal();
            tint[b]  += (tintTo[b] - tint[b]) * toTint;
            const float d = restless * mix (kSlow, high[b]) * slow[b] + hurried * mix (kQuick, high[b]) * quick[b] + tint[b] + mix (kAlong, high[b]) * along[b] * clampf (wave, -1.5f, 1.5f)
                          + high[b] * (kBrightens * (level - climbs) + lags) - treble[b] * comes;
            soft1[b] += (d - soft1[b]) * softly;
            soft2[b] += (soft1[b] - soft2[b]) * softly;                                        // (what moves is a mouth: it has no corners, and none of it is heard as a noise)
            buzz[b] += -toBuzz * buzz[b] + byBuzz * normal();
            goal[b / 4][b % 4] = std::exp2 (amount * clampf (soft2[b] + kBuzz * buzzing * buzzes[b] * buzz[b], -24.0f, 9.0f + lags) * (1.0f / 6.0206f)) - 1.0f;
        }
    }
    static float mix (const float (&v)[2], float t) noexcept { return v[0] + (v[1] - v[0]) * t; }
    float normal() noexcept { return (dice.nextBipolar() + dice.nextBipolar() + dice.nextBipolar()); }      // (standard deviation 1)

    static constexpr float kAside = 30.0f, kAsideFor = 0.15f;                                   // dB: how far one steps back who is overtaken, and for how many seconds
    static constexpr float kFirstHz = 560.0f, kApart = 0.25f, kSharp = 8.0f; // where the bands are: 560 Hz to 7.5 kHz
    static constexpr float kSlow[2] = { 1.8f, 4.2f };                        // dB: how far a band drifts, at 800 Hz and from 3200 up
    static constexpr float kSlowFor = 0.45f;                                 // and the seconds it takes
    static constexpr float kQuick[2] = { 1.0f, 2.6f };                       // dB: the same, quicker
    static constexpr float kQuickFor = 0.04f;                                // seconds
    static constexpr float kAlong[2] = { 0.9f, 2.5f };                       // dB: with the vibrato, some one way and some the other
    static constexpr float kTints[2] = { 2.0f, 3.0f };                       // dB: how unlike two notes are in color
    static constexpr float kTintEach = 0.6f;                                 // and band by band
    static constexpr float kBrightens = 0.6f;                                // dB more treble for a dB more level
    static constexpr float kSwells = 1.2f;                                   // dB
    static constexpr float kSwellsJoined = 0.7f;                             // dB: in a line
    static constexpr float kGivesWay = 1.0f;                                 // dB a second
    static constexpr float kBridges[2] = { 0.8f, 0.5f };                     // dB: how much louder the way from note to note is than it would be
    static constexpr float kLate = 9.0f;                                    // dB: how far the treble is behind at first
    static constexpr float kLateBy = 4.0f;                                   // dB
    static constexpr float kLateFor = 0.12f;                                 // seconds
    static constexpr float kLateJoined = 2.5f;                               // dB
    static constexpr float kSettles[2] = { -5.0f, 9.0f };                  // cents
    static constexpr float kLeans[2] = { 2.0f, 8.0f };                     // cents a second
    static constexpr float kQuickCents = 5.0f;                              // cents
    static constexpr float kScoops[4] = { -18.0f, 22.0f, -4.0f, 14.0f };     // cents: from where a man and a woman begin
    static constexpr float kScoopFor = 0.13f;                                // seconds
    static constexpr float kWay = 0.125f;                                    // seconds from note to note
    static constexpr float kWayOfNote = 0.4f;
    static constexpr float kWayBy = 0.35f;                                   // octaves
    static constexpr float kSetsOutSlowly = 1.25f;                           // and how much more slowly it sets out than it arrives
    static constexpr float kLets[2] = { 0.03f, 0.018f };                     // seconds
    static constexpr float kOnset[2] = { -0.6f, -3.5f };                     // octaves: how much firmer the folds of a man and a woman meet at first
    static constexpr float kOnsetBy[2] = { 1.2f, 1.8f };                     // octaves
    static constexpr float kClimbs[2] = { 0.25f, 0.3f };                     // dB louder for every semitone a line goes up
    static constexpr float kSwing[2] = { 0.0f, 0.0f };                       // octaves: how much wider than usual the vibrato is
    static constexpr float kSwingBy = 0.2f;                                  // and how much that differs from note to note
    static constexpr float kBuzz = 0.8f;                                     // dB: the highest bands are never still
    static constexpr float kBuzzBy = 1.5f;                                   // octaves: from note to note
    static constexpr float kHurried = 0.8f;                                  // octaves: how much more restless one note is than another, quickly
    static constexpr float kRestless = 0.4f;                                 // and slowly
    static constexpr float kBuzzFor = 0.006f;                                // seconds
    static constexpr float kRings[2] = { 0.5f, 0.0f };                       // of the way the voice falls: the treble falls so much less (a man, a woman)
    static constexpr float kGround = 0.85f, kGroundMost = 6.0f;              // how much of a woman's voice its lowest overtone is at least, and how much is added to it at most
    static constexpr float kGroundSharp = 4.0f, kGroundFor = 0.06f;          // seconds
    float sr = 48000.0f;
    Random dice;
    float hz[kBands] {}, high[kBands] {}, treble[kBands] {};
    alignas (16) float g1[kRows][4] {}, a1[kRows][4] {}, k1[kRows][4] {}, s1[kRows][4] {}, s2[kRows][4] {}, gain[kRows][4] {}, step[kRows][4] {}, goal[kRows][4] {};
    float slow[kBands] {}, soft1[kBands] {}, soft2[kBands] {}, quick[kBands] {}, buzz[kBands] {}, buzzes[kBands] {}, tint[kBands] {}, tintTo[kBands] {}, along[kBands] {};
    static constexpr int kRests = 128;
    static constexpr float kEntersFor = 0.012f;           // seconds
    static constexpr float kEvensFor = 0.12f;             // seconds
    float went = 0.0f, came = 0.0f, wentIn = 0.0f, cameOut = 0.0f, evens = 1.0f, evensBy = 0.0f;
    int rests = 0;
    float entry = 1.0f, entersBy = 0.002f;                // how far it has come in (see comesIn)
    float back = 1.0f;                                    // how much of the voice is there again after it had begun to let go
    static constexpr float kBackIn = 0.012f;              // seconds
    float aside = -1.0f;                                  // the seconds since it stepped back (see stepBack)
    float restless = 1.0f, hurried = 1.0f, buzzing = 1.0f, climbs = 0.0f, swing = 1.0f;
    float groundA = 0.0f, groundG = 0.0f, ground1 = 0.0f, ground2 = 0.0f, groundWas = 0.0f, wholeWas = 0.0f, groundIs = 0.0f, wholeIs = 0.0f, groundBy = 0.0f, groundStep = 0.0f, rings = 0.5f;
    float at = 0.0f, released = -1.0f, level = 0.0f, cents = 0.0f, gainNow = 1.0f, levelWas = 0.0f, lifts = 0.0f, bridges = 0.0f, onset = 1.0f, pitchQuick = 0.0f, pitchQuick2 = 0.0f;
    float swells = 0.0f, swellsBy = 0.4f, givesWay = 0.0f, givesFrom = 0.5f, late = 0.0f, lateFor = 0.1f, begins = 0.0f, scoops = 0.0f, leansTo = 0.0f, wayTakes = 0.12f, passes = 1.0f, lets = 0.05f;
};

/**
    THE SAME FOR FOUR OF A CHOIR. Set against the sections of a recorded one (tools/bench/singers/choir.py) our treble hardly moved: in a real
    choir everybody's voice gets a little brighter and duller all the time, each at their own moment. And ours were too far from one another in
    pitch and too restless, so that they beat against each other quicker than people do.
    But a voice that gets brighter as a whole does it like a tone knob: in the recorded sections the bands of the treble hardly go together (.3), ours did
    (.8). ownBands, 0..1: how much of that every band does by itself. Only the four in front do it: it costs, and many more together even it out.
*/
class ChantShades
{
public:
    void prepare (float sampleRate, uint32_t seed) noexcept
    {
        dice.setSeed (seed);
        for (int i = 0; i < 8; ++i) (void) dice.nextU32();
        for (int s = 0; s < kSplits; ++s) by[s] = 1.0f - std::exp (-kTwoPi * kSplitHz[s] / sampleRate);
        own.setSeed (seed ^ 0x5BE0CD19u);
        for (int i = 0; i < 8; ++i) (void) own.nextU32();
        for (int b = 0; b < kBands; ++b)
        {
            // (a band pass with a gain of 1 at its middle)
            const float w = kTwoPi * std::min (0.45f, kLowest * std::pow (kStep, (float) b) / sampleRate), alpha = std::sin (w) / (2.0f * kSharp), a0 = 1.0f / (1.0f + alpha);
            b0[b] = alpha * a0;   a1[b] = 2.0f * std::cos (w) * a0;   a2[b] = (alpha - 1.0f) * a0;
        }
        clear();
    }
    void clear() noexcept { for (int s = 0; s < kSplits; ++s) for (int i = 0; i < Four::kSize; ++i) { low[s][i] = 0.0f; now[s][i] = to[s][i] = 0.0f; at[s][i] = at2[s][i] = kShades[s] * normal(); }   moves = false; }
    /** Nothing sounds: what the filters still hold of the last note is not let out into the next one (a tick at its beginning). */
    void rest() noexcept { for (auto& split : low) for (float& l : split) l = 0.0f; moves = false; }
    void go (float dt, float amount, int samples, float ownBands = 0.0f, bool front = true) noexcept
    {
        if (front && ownBands > 0.0f) goBands (dt / (float) samples, amount * ownBands, samples); else moves = false;
        amount *= 1.0f - kLessTogether * ownBands;
        const float far = 1.0f - std::exp (-dt / kShadesFor), wide = std::sqrt (far * (2.0f - far)), soft = 1.0f - std::exp (-dt / 0.05f);
        for (int s = 0; s < kSplits; ++s)
            for (int i = 0; i < Four::kSize; ++i)
            {
                at[s][i]  += -far * at[s][i] + wide * kShades[s] * normal();
                at2[s][i] += soft * (at[s][i] - at2[s][i]);
                to[s][i] = (std::exp2 (amount * clampf (at2[s][i] - kEvens, -18.0f, 9.0f) * (1.0f / 6.0206f)) - 1.0f - now[s][i]) / (float) samples;
            }
    }
    inline Four process (Four x) noexcept
    {
        Four out = x;
        for (int s = 0; s < kSplits; ++s)
        {
            const Four l = Four::from (low[s]) + by[s] * (x - Four::from (low[s])), g = Four::from (now[s]) + Four::from (to[s]);
            l.to (low[s]);   g.to (now[s]);
            out = out + g * (x - l);
        }
        if (! moves) return out;
        const Four in = out, over = in - Four::from (in2);
        Four::from (in1).to (in2);   in.to (in1);
        for (int b = 0; b < kBands; ++b)
        {
            const Four y1 = Four::from (was1[b]), band = b0[b] * over + a1[b] * y1 + a2[b] * Four::from (was2[b]), g = Four::from (is[b]) + Four::from (goes[b]);
            y1.to (was2[b]);   band.to (was1[b]);   g.to (is[b]);
            out = out + g * band;
        }
        return out;
    }
    /** How far apart they are in pitch, how much it drifts and how much it trembles, against the usual. */
    static float apart (float amount) noexcept  { return 1.0f + amount * (kApartBy - 1.0f); }
    static float drifts (float amount) noexcept { return 1.0f + amount * (kDriftsBy - 1.0f); }
    /** From how far below they come in, against the usual: whoever has heard the note in their head is on it at once. */
    static float scoops (float amount) noexcept { return 1.0f + amount * (kScoopsBy - 1.0f); }
    static float trembles (float amount) noexcept { return 1.0f + amount * (kTremblesBy - 1.0f); }

private:
    static constexpr int kSplits = 2;
    static constexpr float kSplitHz[2] = { 600.0f, 2400.0f };               // Hz: a voice gets brighter and duller above these
    static constexpr float kShades[2] = { 6.0f, 6.0f };                     // dB: by so much
    static constexpr float kEvens = 3.0f;                                    // dB: what comes and goes by so much is louder on the whole; without it a choir would be 2 to 3 dB louder with this than before
    static constexpr float kShadesFor = 0.35f;                              // seconds
    static constexpr float kApartBy = 0.4f, kDriftsBy = 0.5f, kTremblesBy = 0.6f, kScoopsBy = 0.25f;      // of the usual (recorded sections of four: 9 cents apart, where ours stood 21)
    static constexpr int   kBands = 7;                                       // from kLowest up, each so many times higher than the one before
    static constexpr float kLowest = 1000.0f, kStep = 1.36f, kSharp = 5.0f;
    static constexpr float kLessTogether = 0.6f, kMoves = 4.5f, kMovesFor = 0.16f;      // so much less of the shades that are common to all; dB: so far a band goes by itself; seconds
    void goBands (float perSample, float amount, int samples) noexcept
    {
        if (! moves) for (int b = 0; b < kBands; ++b) for (int i = 0; i < Four::kSize; ++i) { was1[b][i] = was2[b][i] = is[b][i] = in1[i] = in2[i] = 0.0f; wants[b][i] = kMoves * bell(); }
        else if ((left -= samples) > 0) return;                  // (they are slow: a new goal every kNewGoal samples is enough)
        moves = true;
        left = kNewGoal;
        const float far = 1.0f - std::exp (-perSample * kNewGoal / kMovesFor), wide = std::sqrt (far * (2.0f - far));
        for (int b = 0; b < kBands; ++b)
            for (int i = 0; i < Four::kSize; ++i)
            {
                wants[b][i] += -far * wants[b][i] + wide * kMoves * bell();
                goes[b][i] = ((std::exp2 (amount * clampf (wants[b][i] - kEvensBand, -18.0f, 9.0f) * (1.0f / 6.0206f)) - 1.0f) - is[b][i]) / (float) kNewGoal;
            }
    }
    float bell() noexcept { return own.nextBipolar() + own.nextBipolar() + own.nextBipolar(); }
    static constexpr float kEvensBand = 1.5f;
    float normal() noexcept { return dice.nextBipolar() + dice.nextBipolar() + dice.nextBipolar(); }
    Random dice, own;
    bool  moves = false;
    int   left = 0;
    static constexpr int kNewGoal = 128;
    float b0[kBands] {}, a1[kBands] {}, a2[kBands] {};
    alignas (16) float was1[kBands][4] {}, was2[kBands][4] {}, in1[4] {}, in2[4] {}, is[kBands][4] {}, goes[kBands][4] {}, wants[kBands][4] {};
    float by[kSplits] {};
    alignas (16) float low[kSplits][4] {}, now[kSplits][4] {}, to[kSplits][4] {}, at[kSplits][4] {}, at2[kSplits][4] {};
};

} // namespace jousimies::dsp
