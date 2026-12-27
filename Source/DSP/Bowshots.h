/*
  ==============================================================================
    Jousimies - Bowshots.h

    BOWSHOTS - slow, expressive phrases (swells, chord / string progressions,
    harmonic sequences and lines) in the key you hold, in any key and scale,
    in time with the song.

    Bowshots works like Axechops in TapparSAW, and its pass builder and
    player are ported from TapparSAW 1.10.1 (engine/Chops.h, engine/Synth.h;
    MIT licence, Copyright (c) 2026 the TapparSAW author - full text in
    FxSuite.h and LICENSE.txt):

      - Root from the lowest held key (or a fixed Key); a held minor or major
        third turns a phrase minor or major (minor over major -> Mixolydian,
        major over minor -> Dorian, so the chords keep their place).
      - Scale: as written, or any of 8 scales.
      - In time with the song: while the host plays, the phrase follows the
        song position (resyncing when it drifts by more than a quarter beat);
        without a song it starts at its first note.
      - Speed (half / normal / double), Swing, Loose (human timing), Octave.
      - Hold keeps the chord after you let go; a new chord replaces it.
      - Flair varies every pass a little - Fills, Variations, Re-bows and
        Breaths on the bars you choose - from a seed, so the same song plays
        the same way every time.
      - On: a key you hold plays the phrase in that key's chord, and letting go
        stops it (Hold keeps it going). Off: keys play the synth as usual.
      - Play / Pause / Stop try a phrase out without a key, whether Bowshots is
        on or off: it plays in the last chord the keys chose (A at first), or
        the fixed Key. Pause keeps the place, Stop goes back to the start.
      - Save as MIDI (BowshotsMidi.h).
      - Every generated note follows the leading key's per-note expression
        (MPE / FL slides and pitch, pressure, timbre, pan, volume).
      - Automation: up to four lanes move the cutoff, the pan, the bow and so on
        over every note, a bar or the whole phrase. A few phrases have some
        written into them; the player can switch it off or draw their own.
      - A phrase for players or singers (the last two roles) is in parts: its
        notes carry their colour and their length, as if they were drawn in a
        piano roll, so strings that read their notes choose the stroke and a
        choir with words by colour chooses the word.

    What is Bowshots' own: the roles (Swell, Progression, Sequence, Line),
    slower fills and re-strikes, joining a sustained chord already under way
    when the song is playing, Length (note length scale) and SWELL - every
    note blooms in through its own per-note volume, the same per-note path
    MPE and FL Studio use, so chords rise instead of just starting.

    Host-independent: no JUCE in here.
  ==============================================================================
*/
#pragma once

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "BowshotsLibrary.h"

#if defined(__clang__)
 #pragma clang diagnostic push
 #pragma clang diagnostic ignored "-Wfloat-equal"
 #pragma clang diagnostic ignored "-Wconversion"
 #pragma clang diagnostic ignored "-Wsign-conversion"
 #pragma clang diagnostic ignored "-Wimplicit-int-float-conversion"
 #pragma clang diagnostic ignored "-Wshorten-64-to-32"
 #pragma clang diagnostic ignored "-Wold-style-cast"
 #pragma clang diagnostic ignored "-Wshadow"
#elif defined(__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wfloat-equal"
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
 #pragma GCC diagnostic ignored "-Wfloat-conversion"
 #pragma GCC diagnostic ignored "-Wold-style-cast"
 #pragma GCC diagnostic ignored "-Wshadow"
 #pragma GCC diagnostic ignored "-Wuseless-cast"
 #pragma GCC diagnostic ignored "-Wdouble-promotion"
#elif defined(_MSC_VER)
 #pragma warning(push)
 #pragma warning(disable: 4244 4267 4305)
#endif

namespace jousimies::dsp
{

constexpr int kBowTicks = 12;           // per beat, as written
constexpr int kBowScales = 8;
inline const char* const kBowScaleNames[kBowScales] = { "Minor", "Major", "Dorian", "Phrygian", "Mixolydian", "Lydian", "Harmonic minor", "Melodic minor" };
inline const int8_t kBowSteps[kBowScales][7] = { {0, 2, 3, 5, 7, 8, 10}, {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10},
                                                {0, 2, 4, 5, 7, 9, 10}, {0, 2, 4, 6, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 11}, {0, 2, 3, 5, 7, 9, 11} };
inline const char* const kBowKeyNames[13] = { "Held key", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
inline const char* const kBowSpeedNames[3] = { "Half", "Normal", "Double" };
inline const char* const kFlairParts[4] = { "Fills", "Variations", "Re-bows", "Breaths" };
inline const char* const kFlairPositions[3] = { "Start", "Middle", "End" };

inline bool bowMinor (int scale) { return kBowSteps[std::clamp (scale, 0, kBowScales - 1)][2] == 3; }
// Semitones above the root for a scale degree (0 = root, 7 = the octave, negative below) and a chromatic alteration.
inline int bowSemis (int deg, int scale, int alt) { const int q = deg >= 0 ? deg / 7 : -((6 - deg) / 7), r = deg - 7 * q; return kBowSteps[std::clamp (scale, 0, kBowScales - 1)][r] + 12 * q + alt; }
inline bool bowLine (int role) { return role == kRoleLine; }   // one note at a time

struct BowNote                  // in ticks while written, in beats once a pass is built
{
    float at, len; int8_t deg, alt; float vel;
    uint8_t colour = 0;         // as it is written (see BowWritten)
    bool    slurs  = false;     // it lasts into the next note of its part
    BowTouch touch {};          // how it is played (phrases in parts)
    int16_t turn   = 0;         // whose turn it is in the pass: notes that start together share one (Automation: Step and Random)
};
/** How long a note is held, with Length at `scale`: a slur stays one. */
inline double bowHeld (const BowNote& n, float scale) { return n.slurs ? n.len : (double) n.len * scale; }
/** Its colour, 0..15, or -1 where it has none. */
inline int bowColour (const BowNote& n) { return (int) (n.colour & kBowColour) - 1; }
constexpr int kBowMost = 512;   // notes in one pass, Flair included

// The phrase as written, in ticks. Returns the count.
inline int decodeBow (int index, BowNote* out, int most)
{
    if (index < 0 || index >= kNumBowPhrases) return 0;
    const BowInfo& info = kBowPhrases[index];
    int n = 0;
    for (int i = 0; i < info.numNotes && n < most; ++i)
    {
        const BowWritten& w = bowdata::kNotes[info.first + i];
        out[n++] = { (float) w.at, (float) std::max<int16_t> (1, w.len), (int8_t) std::clamp<int> (w.deg, -24, 39),
                     (int8_t) std::clamp<int> (w.alt, -1, 2), bowInParts (info.role) ? std::clamp (w.vel, (uint8_t) 1, (uint8_t) 127) / 127.0f : std::clamp (w.vel, (uint8_t) 1, (uint8_t) 16) / 16.0f, w.colour };
        out[n - 1].touch = bowTouchOf (info.first + i);
    }
    return n;
}

/** What the player chose (from the plug-in parameters). */
struct BowSettings
{
    struct Part { int32_t every, len, pos, amount; };   // every: bars between (0 = never); len: sixteenths; pos: 0 start, 1 middle, 2 end of the bar; amount: 0..100
    int32_t on = 0, phrase = 0;
    int32_t key = -1;      // -1: the key you hold sets it; 0..11: C to B
    int32_t scale = 0;     // 0: as written (a held chord picks major or minor); 1..8: kBowScaleNames
    int32_t octave = 0;    // -2..2
    int32_t speed = 1;     // 0 half, 1 as written, 2 double
    int32_t swing = -1;    // -1 as written, else 0..100
    int32_t loose = 0;     // a little human timing and loudness
    int32_t hold = 0;      // keeps the chord after you let go
    int32_t flair = 0, seed = 1;
    Part part[4] = { {4, 8, 2, 50}, {2, 16, 0, 50}, {1, 16, 0, 25}, {0, 4, 2, 100} };   // Fills, Variations, Re-bows, Breaths
    // Bowshots' own (do not change the notes, only how they sound):
    float swell = 0.6f;    // 0 = notes start at full level, 1 = slow bloom from silence
    float length = 1.0f;   // note length scale (0.25 .. 1.25)
    int32_t automation = 0;          // 0: as the phrase is written (most have none), 1: off, 2: the four lanes here
    BowLane lane[kBowLanes];
    /** The lanes that play. */
    const BowLane* lanes() const noexcept
    {
        static const BowLane kNone[kBowLanes] {};
        if (automation == 2) return lane;
        const auto* written = automation == 0 ? bowAutomationOf (phrase) : nullptr;
        return written != nullptr ? written : kNone;
    }
    /** The notes of this phrase swell and fade as they are played, and its parts have their places. */
    bool isPlayed() const noexcept { return automation != 1 && bowInParts (kBowPhrases[std::clamp ((int) phrase, 0, kNumBowPhrases - 1)].role); }
    bool anyLane() const noexcept { const auto* l = lanes(); for (int i = 0; i < kBowLanes; ++i) if (l[i].moves()) return true; return false; }

    /** True if anything that changes the notes differs. */
    bool sameNotes (const BowSettings& o) const noexcept
    {
        if (on != o.on || phrase != o.phrase || key != o.key || scale != o.scale || octave != o.octave || speed != o.speed
            || swing != o.swing || loose != o.loose || hold != o.hold || flair != o.flair || seed != o.seed)
            return false;
        for (int i = 0; i < 4; ++i)
            if (part[i].every != o.part[i].every || part[i].len != o.part[i].len || part[i].pos != o.part[i].pos || part[i].amount != o.part[i].amount)
                return false;
        return true;
    }
};

// Lowest note of a phrase's root by pitch class: lines from E3, everything else from A2 - string-section registers.
// (Phrases in parts from E2, so that a key is never more than a tritone from the A they are thought in: every part stays
// where its players or singers are at home.)
inline int bowRootNote (int role, int pc)
{
    const int r = ((pc % 12) + 12) % 12;
    return bowInParts (role) ? 40 + (r - 4 + 12) % 12 : role == kRoleLine ? 52 + (r - 4 + 12) % 12 : 45 + (r - 9 + 12) % 12;
}
// The scale a phrase plays in: as written, or the player's, or as written turned major or minor to fit a held chord.
// A minor phrase over a major chord becomes Mixolydian and a major one over a minor chord Dorian: the chords keep their place.
inline int bowScaleFor (const BowSettings& s, int written, int chordMinor /* -1 none, 0 major, 1 minor */)
{
    if (s.scale > 0) return s.scale - 1;
    if (chordMinor < 0 || bowMinor (written) == (chordMinor == 1)) return written;
    return chordMinor == 1 ? 2 : 4;
}

inline uint32_t bowHash (uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    uint32_t h = 2166136261u; for (uint32_t x : { a, b, c, d }) { h ^= x; h *= 16777619u; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; }
    return h | 1;
}
struct BowDice { uint32_t s; float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 8) / 16777216.f; } int below (int n) { return std::min (n - 1, (int) (next() * n)); } };

// One pass of a phrase: the notes in beats from the start of the pass, sorted by start. `pass` counts passes from the start
// of the song (or from the key press), so Flair falls on the same bars every time. Returns the count.
inline int buildBowPass(const BowSettings& s, long pass, BowNote* out, int most) {
    const int index = std::clamp((int)s.phrase, 0, kNumBowPhrases - 1); const BowInfo& info = kBowPhrases[index];
    const int bars = std::max(1, (int)info.bars), end = bars * 4 * kBowTicks, role = info.role; const bool parts = bowInParts(role), line = bowLine(role) || parts;
    int n = decodeBow(index, out, most); if (!n) return 0;
    // A phrase in parts: only the part that leads is varied, as a line; the others are put aside and come back below.
    BowNote others[kBowMost]; int numOthers = 0;
    if (parts) { int k = 0; for (int i = 0; i < n; ++i) if (out[i].colour & kBowLeads) out[k++] = out[i]; else others[numOthers++] = out[i]; n = k; }
    const float least = role == kRoleSingers ? 12.f : 0.f; // (a word is not sung quicker than a quarter by Flair)
    uint8_t colour = 0; // of the notes that Flair adds
    int lo = 99, hi = -99; for (int i = 0; i < n; ++i) { lo = std::min(lo, (int)out[i].deg); hi = std::max(hi, (int)out[i].deg); }
    auto remove = [&](int i) { out[i] = out[--n]; };
    auto add = [&](float at, float len, int deg, int alt, float vel) { if (n < most && len > 0 && at < end) out[n++] = {at, std::min(len, end - at), (int8_t)std::clamp(deg, -24, 39), (int8_t)std::clamp(alt, -1, 2), std::clamp(vel, 1 / 16.f, 1.f), colour}; };
    auto sounding = [&](float t, int* got, int max) { int k = 0; for (int i = 0; i < n && k < max; ++i) if (out[i].at <= t && out[i].at + out[i].len > t) got[k++] = i; return k; };
    auto keep = [&](int i) { return out[i].at < .5f; }; // the first note (or chord) of the phrase never changes

    if (s.flair) for (int b = 0; b < bars; ++b) for (int p = 0; p < 4; ++p) {
        const BowSettings::Part& f = s.part[p]; if (f.every <= 0 || f.amount <= 0) continue;
        const long bar = pass * bars + b; if ((bar + 1) % f.every) continue; // the last bar of each group
        BowDice dice{bowHash((uint32_t)s.seed, (uint32_t)index, (uint32_t)bar, (uint32_t)p)}; const float amt = f.amount / 100.f;
        const float w = std::clamp((int)f.len, 1, 16) * 3.f, b0 = b * 48.f, from = b0 + (f.pos == 0 ? 0 : f.pos == 1 ? 24 - w / 2 : 48 - w), to = from + w;
        auto inside = [&](int i) { return out[i].at >= from - .01f && out[i].at < to - .01f && !keep(i); };
        if (p == 0) { // Fills: a run into what comes next, or chords struck again
            int before = -1, after = -1; for (int i = 0; i < n; ++i) { if (out[i].at < from - .01f && (before < 0 || out[i].at > out[before].at)) before = i; if (out[i].at >= to - .01f && (after < 0 || out[i].at < out[after].at)) after = i; }
            if (line || role == kRoleSequence) {
                bool any = false; for (int i = 0; i < n; ++i) any |= inside(i); if (!any && before < 0) continue;
                const int start = before >= 0 ? out[before].deg : out[0].deg, goal = after >= 0 ? out[after].deg : out[0].deg;
                if (before >= 0 && out[before].at + out[before].len > from) out[before].len = std::max(1.f, from - out[before].at);
                for (int i = n - 1; i >= 0; --i) if (inside(i)) remove(i); // indices move from here on
                colour = before >= 0 ? out[before].colour : out[0].colour;
                const float stepT = std::max(least, amt < .5f ? 12.f : 6.f); /* Bowshots: runs in quarters or eighths */ const int count = std::max(1, (int)(w / stepT)); const float vel = before >= 0 ? out[before].vel : .7f;
                const int dir = goal > start ? 1 : goal < start ? -1 : (dice.next() < .5f ? 1 : -1); int deg = goal - dir * count; if (std::abs(deg - start) > 7) deg = start; // walk in from below or above
                for (int k = 0; k < count; ++k) {
                    if (k > 0 && dice.next() > .45f + .55f * amt) { deg += dir; continue; } // a rest keeps the run from being a scale exercise
                    const bool last = k == count - 1; int d = deg, alt = 0;
                    if (last && amt > .7f && after >= 0 && line) { d = goal; alt = dir > 0 ? -1 : 1; if (bowSemis(goal, info.scale, alt) == bowSemis(goal - dir, info.scale, 0)) alt = 0, d = goal - dir; } // a chromatic step into the target
                    if (role == kRoleSequence && dice.next() < .3f * amt) d += dice.next() < .5f ? 7 : -7;
                    add(from + k * stepT, stepT * .9f, d, alt, vel * (k == 0 ? 1.f : .85f + .15f * dice.next())); deg += dir;
                }
            } else {
                int ch[12]; const int c = sounding(from, ch, 12); int degs[12], m = 0; float vel = .7f;
                if (c) for (int k = 0; k < c; ++k) { degs[m++] = out[ch[k]].deg; vel = out[ch[k]].vel; } else if (before >= 0) for (int i = 0; i < n && m < 12; ++i) if (out[i].at == out[before].at) { degs[m++] = out[i].deg; vel = out[i].vel; }
                if (!m) continue;
                for (int k = 0; k < c; ++k) if (out[ch[k]].at < from) out[ch[k]].len = std::max(1.f, from - out[ch[k]].at);
                for (int i = n - 1; i >= 0; --i) if (inside(i)) remove(i); // indices move from here on
                const float stepT = amt < .4f ? 12.f : 6.f; // Bowshots: re-struck in quarters or eighths
                for (float t = from; t < to - .01f; t += stepT) if (t == from || dice.next() < .35f + .5f * amt) for (int k = 0; k < m; ++k) add(t, stepT * .7f, degs[k], 0, vel * (t == from ? 1.f : .8f));
            }
        } else if (p == 1) { // Variations: the same idea said another way
            if (line || role == kRoleSequence) {
                for (int i = n - 1; i >= 0; --i) {
                    if (!inside(i) || dice.next() > amt) continue;
                    BowNote& x = out[i]; const int move = dice.below(4); colour = x.colour;
                    if (move == 0 && x.len >= std::max(6.f, 2 * least)) { const float h = x.len / 2; x.len = h; add(x.at + h, h, x.deg + (dice.next() < .5f ? 1 : -1), 0, x.vel * .85f); } // a neighbour note
                    else if (move == 1 && x.len >= std::max(9.f, 3 * least)) { const float t = x.len / 3, a = x.at; const int d = x.deg; const float v = x.vel; x.len = t; add(a + t, t, d + 1, 0, v * .85f); add(a + 2 * t, t, d, 0, v * .9f); } // a turn
                    else if (move == 2) x.deg = (int8_t)(x.deg + (dice.next() < .5f ? 2 : -2)); // another note of the chord
                    else x.deg = (int8_t)(x.deg + (x.deg + 7 <= hi + 3 ? 7 : -7)); // up or down the octave
                }
            } else {
                for (int i = 0; i < n; ++i) {
                    if (!inside(i)) { continue; } bool first = true; for (int j = 0; j < i; ++j) first &= !(out[j].at == out[i].at && inside(j)); if (!first || dice.next() > amt) continue;
                    int grp[12], g = 0; for (int j = 0; j < n && g < 12; ++j) if (out[j].at == out[i].at) grp[g++] = j; if (g < 2) continue;
                    int low = grp[0], top = grp[0]; for (int k = 1; k < g; ++k) { if (out[grp[k]].deg < out[low].deg) low = grp[k]; if (out[grp[k]].deg > out[top].deg) top = grp[k]; }
                    const int move = dice.below(3);
                    if (move == 0) out[low].deg = (int8_t)(out[low].deg + 7); // inversion up
                    else if (move == 1) out[top].deg = (int8_t)(out[top].deg - 7); // inversion down
                    else { const int d = out[top].deg + 2; bool have = false; for (int k = 0; k < g; ++k) have |= (out[grp[k]].deg - d) % 7 == 0; if (!have) add(out[i].at, out[i].len, d, 0, out[i].vel * .8f); } // an added seventh or ninth
                }
            }
        } else if (p == 2) { // Hits: accents and quick repeats
            const int count = n;
            for (int i = 0; i < count; ++i) {
                if (!inside(i)) { continue; } BowNote& x = out[i]; const float roll = dice.next(); colour = x.colour;
                if (roll < amt) x.vel = std::min(1.f, x.vel + .2f);
                if (roll < amt * .6f && x.len >= std::max(6.f, 3 * least)) { const int k = x.len >= 12 && dice.next() < .5f ? 3 : 2; const float t = x.len / k; x.len = t * .8f; for (int r = 1; r < k; ++r) add(x.at + r * t, t * .8f, x.deg, x.alt, x.vel * (1 - .12f * r)); }
            }
        } else { // Pauses: room to breathe, sometimes a held note instead
            const bool tie = dice.next() < .4f;
            for (int i = n - 1; i >= 0; --i) if (inside(i) && dice.next() < amt) remove(i);
            if (tie) for (int i = 0; i < n; ++i) if (out[i].at < from && out[i].at + out[i].len > from - 3 && out[i].at + out[i].len < to) out[i].len = to - out[i].at;
        }
    }

    std::sort(out, out + n, [](const BowNote& a, const BowNote& b) { return a.at != b.at ? a.at < b.at : a.deg < b.deg; });
    if (line) { // one at a time: a note ends where the next begins (a written overlap of a tick is a slide and stays)
        int k = 0; for (int i = 0; i < n; ++i) { if (k && out[k - 1].at == out[i].at) { out[k - 1] = out[i]; continue; } out[k++] = out[i]; } n = k;
        for (int i = 0; i + 1 < n; ++i) if (out[i].at + out[i].len > out[i + 1].at + 1.01f) out[i].len = std::max(.5f, out[i + 1].at - out[i].at);
        for (int i = 0; i < n; ++i) { while (out[i].deg > hi + 3) out[i].deg = (int8_t)(out[i].deg - 7); while (out[i].deg < lo - 3) out[i].deg = (int8_t)(out[i].deg + 7); }
        if (parts) { // the others come back, and with them the octave below the part that leads
            const int lead = n;
            for (int i = 0; i < lead && n < most; ++i) if (out[i].colour & kBowDoubled) { out[n] = out[i]; out[n].deg = (int8_t)std::max(-24, out[i].deg - 7); out[n++].vel *= .94f; }
            for (int i = 0; i < numOthers && n < most; ++i) out[n++] = others[i];
            std::sort(out, out + n, [](const BowNote& a, const BowNote& b) { return a.at != b.at ? a.at < b.at : a.deg < b.deg; });
            for (int i = 0; i < n; ++i) for (int j = i + 1; j < n && out[j].at < out[i].at + out[i].len - .5f; ++j) // (up to a tick and a bit over the start of the next one)
                if (out[j].at > out[i].at + .5f && ((out[j].colour ^ out[i].colour) & kBowColour) == 0 && out[i].at + out[i].len < out[j].at + 1.6f) { out[i].slurs = true; break; }
        }
    } else { // the same note twice at once is one note
        int k = 0; for (int i = 0; i < n; ++i) { bool twice = false; for (int j = k - 1; j >= 0 && out[j].at == out[i].at; --j) twice |= out[j].deg == out[i].deg && out[j].alt == out[i].alt; if (!twice) out[k++] = out[i]; } n = k;
    }

    // swing: every second eighth (or sixteenth, if the phrase has any) comes late; at 100 it is a triplet
    const int sw = s.swing >= 0 ? s.swing : info.swing;
    if (sw > 0) {
        bool six = false; for (int i = 0; i < n; ++i) six |= std::fmod(out[i].at, 6.f) > 2.5f && std::fmod(out[i].at, 6.f) < 3.5f;
        const float grid = six ? 3.f : 6.f, late = sw / 100.f * grid / 3;
        auto shift = [&](float t) { const float q = t / grid, r = std::round(q); return std::fabs(q - r) < .02f && ((long)r & 1) ? t + late : t; };
        for (int i = 0; i < n; ++i) { const float a = shift(out[i].at), e = out[i].slurs ? shift(out[i].at + out[i].len - 1) + 1 : shift(out[i].at + out[i].len); out[i].at = a; out[i].len = std::max(.5f, e - a); }
    }
    if (s.loose) { BowDice d{bowHash((uint32_t)s.seed, (uint32_t)index, (uint32_t)pass, 99)}; for (int i = 0; i < n; ++i) { const float j = (d.next() - .5f) * .5f, v = (d.next() - .5f) * .16f; if (out[i].at > .5f) out[i].at += j; out[i].vel = std::clamp(out[i].vel + v, 1 / 16.f, 1.f); } }
    if (parts) { // as it is played: every start and end a little off the grid (a new note of Flair's is on it)
        std::stable_sort(out, out + n, [](const BowNote& a, const BowNote& b) { return a.at < b.at; });
        for (int i = 1; i < n; ++i) out[i].turn = (int16_t)(out[i - 1].turn + (out[i].at - out[i - 1].at > .5f ? 1 : 0));
        for (int i = 0; i < n; ++i) {
            const float by = kBowTicks / kBowTouchBeat, a = std::max(0.f, out[i].at + out[i].touch.late * by), e = std::min((float)end, out[i].at + out[i].len + out[i].touch.tail * by);
            out[i].at = a; out[i].len = std::max(.5f, e - a);
        }
    }
    const float beat = (s.speed == 0 ? 2.f : s.speed == 2 ? .5f : 1.f) / kBowTicks; // ticks to beats
    for (int i = 0; i < n; ++i) { out[i].at = std::max(0.f, out[i].at) * beat; out[i].len *= beat; }
    std::sort(out, out + n, [](const BowNote& a, const BowNote& b) { return a.at < b.at; });
    if (! parts) for (int i = 1; i < n; ++i) out[i].turn = (int16_t)(out[i - 1].turn + (out[i].at - out[i - 1].at > .04f ? 1 : 0));
    return n;
}
inline double bowPassBeats (const BowSettings& s) { const int i = std::clamp ((int) s.phrase, 0, kNumBowPhrases - 1); return kBowPhrases[i].bars * 4.0 * (s.speed == 0 ? 2 : s.speed == 2 ? .5 : 1); }

/** A note as a lane sees it, in beats of the song. */
struct BowSpan { double start = 0, end = 1; int turn = 0; long pass = 0; };

/** Where lane `index` stands at `beat`, in the unit of its target. A shape over a time runs with the song, so it falls on the
    same bars every time; over each note it runs from the note's start to its end. */
inline float bowLaneAt (const BowSettings& s, int index, double beat, const BowSpan& note) noexcept
{
    const auto& lane = s.lanes()[index];
    if (! lane.moves()) return 0.0f;
    static constexpr double kBeats[] = { 0.0, 1.0, 4.0, 8.0, 16.0, 0.0 };
    double t; uint32_t turn, group = 0;
    if (lane.over == (int) BowOver::note)
    {
        t = std::clamp ((beat - note.start) / std::max (1e-3, note.end - note.start), 0.0, 1.0);
        turn = (uint32_t) note.turn; group = (uint32_t) note.pass + 1u;
    }
    else
    {
        const double span = lane.over == (int) BowOver::phrase ? bowPassBeats (s) : kBeats[std::clamp ((int) lane.over, 1, 4)], at = (beat + 1e-6) / span;
        t = at - std::floor (at); turn = (uint32_t) (int64_t) std::floor (at);
    }
    float v = 0.0f;
    switch ((BowShape) lane.shape)
    {
        case BowShape::rise:   v = (float) t; break;
        case BowShape::fall:   v = (float) (1.0 - t); break;
        case BowShape::swell:  v = (float) (0.5 - 0.5 * std::cos (6.283185307 * t)); break;
        case BowShape::wave:   v = (float) std::sin (6.283185307 * t); break;
        case BowShape::step:   v = (turn & 1u) != 0 ? 1.0f : -1.0f; break;
        case BowShape::random: { BowDice d { bowHash ((uint32_t) s.seed, 0x4d6f7665u + (uint32_t) index, turn, group) }; d.next(); v = 2.0f * d.next() - 1.0f; break; }
        case BowShape::count:  break;
    }
    return v * lane.amount * bowMoveScale (lane.target);
}

//==============================================================================
/** Events the player asks the engine to perform. */
struct BowEvent
{
    enum class Type { noteOn, noteOff, volume } type;
    int32_t key;
    int note;
    float value;   // velocity for noteOn, gain for volume, release velocity for noteOff
    int   colour = -1;     // of a note that starts: its colour, where the phrase is in parts ..
    float beats  = 0.0f;   // .. and how long it will be held
    bool  straight = false;    // .. and that no finger slides into it (BowTouch)
};

/**
    Plays Bowshots phrases at control rate. Nothing here touches voices: the
    engine performs the BowEvents it returns, in its normal 16-voice pool.
    While Bowshots is on, held keys play the phrase instead of their own note
    (as with an arpeggiator).
*/
class BowshotsPlayer
{
public:
    static constexpr int kMaxEvents = 128;
    static constexpr int kMaxSounding = 16;
    static constexpr int kMaxHeld = 16;
    static constexpr int32_t kKeyBase = 0x40000000;   // generated keys never collide with host keys
    enum Deck { kDeckStop = 0, kDeckPlay = 1, kDeckPause = 2 };
    using Events = std::array<BowEvent, kMaxEvents>;

    void reset() noexcept
    {
        heldCount = 0; sounding = 0; line = -1; run = Run{}; deckAsk = -1; position = -1.0f; was = false;
    }

    //==============================================================================
    // Keys (only while Bowshots is on).
    void keyDown (int32_t key, int note, float velocity, bool holdOn) noexcept
    {
        if (run.deck == kDeckPause) { run.deck = kDeckStop; run.kept = -1; }   // a key always plays: never left paused and silent
        if (holdOn)   // a new chord replaces the held one
        {
            bool anyDown = false;
            for (int i = 0; i < heldCount; ++i) anyDown |= held[(size_t) i].down;
            if (! anyDown) heldCount = 0;
        }
        for (int i = 0; i < heldCount; ++i)
            if (held[(size_t) i].key == key) { held[(size_t) i] = { key, note, velocity, true }; return; }
        if (heldCount < kMaxHeld) held[(size_t) heldCount++] = { key, note, velocity, true };
    }

    /** Returns true if the key belonged to Bowshots. With Hold on it stays in the chord. */
    bool keyUp (int32_t key, bool holdOn) noexcept
    {
        for (int i = 0; i < heldCount; ++i)
        {
            if (held[(size_t) i].key != key) continue;
            if (holdOn) held[(size_t) i].down = false;
            else        forget (i);
            return true;
        }
        return false;
    }

    bool isHeldKey (int32_t key) const noexcept { for (int i = 0; i < heldCount; ++i) if (held[(size_t) i].key == key) return true; return false; }
    /** A key that is physically down (a chord kept by Hold after its keys went up does not count). */
    bool isDownKey (int32_t key) const noexcept { for (int i = 0; i < heldCount; ++i) if (held[(size_t) i].key == key && held[(size_t) i].down) return true; return false; }
    /** While Bowshots is off the keys play the synth; the last one still sets the chord Play tries the phrase in. */
    void hintKey (int note) noexcept { run.keyRoot = ((note % 12) + 12) % 12; run.keyMinor = -1; }
    /** Bowshots was switched off: its keys go back to the synth. A phrase started with Play goes on. */
    void keysOff (Events& ev, int& count) noexcept { heldCount = 0; if (run.deck != kDeckPlay) { release (ev, count); run.running = false; run.kept = -1; } }
    /** The key that leads: its per-note expression is passed to every note Bowshots plays. */
    bool isLeaderKey (int32_t key) const noexcept { return leader >= 0 && leader < heldCount && held[(size_t) leader].key == key; }

    template <typename Fn> void forEachSoundingKey (Fn&& fn) const { for (int j = 0; j < sounding; ++j) fn (notes[(size_t) j].key); }
    template <typename Fn> void forEachDownKey (Fn&& fn) const { for (int i = 0; i < heldCount; ++i) if (held[(size_t) i].down) fn (held[(size_t) i].key, held[(size_t) i].note, held[(size_t) i].velocity); }

    /** Play / Pause / Stop (any thread hands it to the audio thread through the engine). */
    void requestDeck (int d) noexcept { deckAsk = std::clamp (d, 0, 2); }
    int  getDeck() const noexcept     { return run.deck; }

    /** Forget all keys and end every note (all-notes-off, Bowshots switched off). */
    void stopAll (Events& ev, int& count) noexcept { release (ev, count); heldCount = 0; run.running = false; run.deck = kDeckStop; run.kept = -1; }

    //==============================================================================
    /** Called once per control block, BEFORE the block is rendered. Fills `ev`; returns the count. */
    int advance (const BowSettings& s, bool transportPlaying, double songBeat, double blockBeats, Events& ev) noexcept
    {
        int count = 0;

        // ---- take the settings ------------------------------------------------------
        if (! s.sameNotes (live))   // anything that changes the notes: the pass is built again where it is
        {
            const bool restartPhrase = s.phrase != live.phrase || s.speed != live.speed;
            live = s;
            run.loop = LONG_MIN;
            if (restartPhrase && was) { if (run.synced) release (ev, count); else restart (ev, count); run.kept = -1; }
        }
        live.swell = s.swell; live.length = s.length;
        live.automation = s.automation;
        for (int i = 0; i < kBowLanes; ++i) live.lane[i] = s.lane[i];

        if (deckAsk >= 0)
        {
            const int ask = deckAsk; deckAsk = -1;
            if (ask == kDeckPlay) run.deck = kDeckPlay;
            else if (ask == kDeckPause) { if (run.running) run.deck = kDeckPause; }
            else
            {
                run.deck = kDeckStop; run.kept = -1;
                for (int i = heldCount - 1; i >= 0; --i) if (! held[(size_t) i].down) forget (i);   // Stop lets go of a chord kept by Hold too
            }
        }

        // ---- follow the song ------------------------------------------------------------
        if (! transportPlaying) run.synced = false;
        else
        {
            if (! run.synced || std::fabs (songBeat - run.beat) > .25) { release (ev, count); run.beat = songBeat; run.loop = LONG_MIN; }
            else run.beat = songBeat;
            run.synced = true;
        }

        due (ev, count);
        lanesAt = run.beat;
        run.beat += blockBeats;
        return count;
    }

    /** fn (key, lane number, value) for every lane that moves something of a note's own, for every note that sounds. */
    template <typename Fn> void forEachMove (Fn&& fn) const
    {
        for (int i = 0; i < kBowLanes; ++i)
            if (live.lanes()[i].moves() && ! live.lanes()[i].isForAll())
                for (int j = 0; j < sounding; ++j) fn (notes[(size_t) j].key, i, bowLaneAt (live, i, lanesAt, spanOf (notes[(size_t) j])));
    }
    /** fn (key, touch, how far through it 0..1, how many beats it lasts) for every note that sounds of a phrase that is played. */
    template <typename Fn> void forEachTouch (Fn&& fn) const
    {
        for (int j = 0; j < sounding; ++j)
        {
            const auto& x = notes[(size_t) j]; const double lasts = std::max (1e-3, x.end - x.start);
            fn (x.key, x.touch, (float) std::clamp ((lanesAt - x.start) / lasts, 0.0, 1.0), (float) lasts);
        }
    }
    /** What the lanes add to something that is one for the whole sound (over each note: as the note that began last says). */
    float getMoveOfAll (BowMove target) const noexcept
    {
        float sum = 0.0f;
        for (int i = 0; run.running && i < kBowLanes; ++i)
        {
            if (live.lanes()[i].target != (int) target) continue;
            int newest = -1;
            for (int j = 0; j < sounding; ++j) if (newest < 0 || notes[(size_t) j].start >= notes[(size_t) newest].start) newest = j;
            sum += bowLaneAt (live, i, lanesAt, newest >= 0 ? spanOf (notes[(size_t) newest]) : lastSpan);
        }
        return sum;
    }

    /** Beats into the pass that plays now, or -1 (for the UI). */
    float getPosition() const noexcept { return position; }
    int   getRootPc() const noexcept   { return run.rootPc; }
    int   getChordMinor() const noexcept { return run.minor; }
    bool  isRunning() const noexcept   { return run.running; }
    /** Which pass plays now, counted from the start of the song (or the key press); -1 when stopped. */
    long  getPassIndex() const noexcept { return run.running && run.loop != LONG_MIN ? run.loop : -1; }

private:
    struct Held  { int32_t key = 0; int note = 60; float velocity = 0.8f; bool down = false; };
    struct Sound { int32_t key = 0; double start = 0, end = 0; int turn = 0; long pass = 0; BowTouch touch {}; };
    static BowSpan spanOf (const Sound& x) noexcept { return { x.start, x.end, x.turn, x.pass }; }
    struct Run
    {
        double beat = 0; long loop = LONG_MIN; int next = 0, count = 0; bool synced = false, running = false;
        int deck = kDeckStop; double kept = -1; int rootPc = 9, minor = -1; float keyVelocity = 0.8f;
        int keyRoot = 9, keyMinor = -1;   // the last chord the keys chose (A until a key is pressed)
    };

    void forget (int i) noexcept { for (int j = i; j < heldCount - 1; ++j) held[(size_t) j] = held[(size_t) j + 1]; --heldCount; }

    void endNote (int j, Events& ev, int& count) noexcept
    {
        emit (ev, count, { BowEvent::Type::noteOff, notes[(size_t) j].key, 0, 0.5f });
        if (line == j) line = -1; else if (line == sounding - 1) line = j;
        notes[(size_t) j] = notes[(size_t) --sounding];
    }
    void release (Events& ev, int& count) noexcept { while (sounding > 0) endNote (sounding - 1, ev, count); line = -1; }
    void off (Events& ev, int& count) noexcept
    {
        release (ev, count);
        const int root = run.keyRoot, minor = run.keyMinor;
        run = Run{}; run.keyRoot = root; run.keyMinor = minor;   // the last chord is remembered for Play
        position = -1.0f; was = false;
    }

    // Without a song to follow, a phrase starts at its first note, so a key sounds at once even when the phrase opens with a rest.
    double first() noexcept { run.count = buildBowPass (live, 0, pass.data(), kBowMost); run.loop = 0; run.next = 0; return run.count ? pass[0].at : 0; }
    void restart (Events& ev, int& count) noexcept { release (ev, count); run.beat = first(); run.kept = -1; }

    void due (Events& ev, int& count) noexcept
    {
        if (! live.on) heldCount = 0;                                   // off: the keys belong to the synth
        if (! live.on && run.deck == kDeckStop) { if (was) off (ev, count); return; }
        was = true;

        if (! live.hold) for (int i = heldCount - 1; i >= 0; --i) if (! held[(size_t) i].down) forget (i);   // Hold was switched off

        int low = -1;
        for (int i = 0; i < heldCount; ++i) if (low < 0 || held[(size_t) i].note < held[(size_t) low].note) low = i;
        const int n = heldCount;
        leader = low;

        // The chord the keys choose. Worked out while stopped too, so the page can show it before Play.
        // With no key held it stays on the last chord the keys chose (A before any key), or the chosen key.
        if (n)
        {
            const int lowNote = held[(size_t) low].note;
            run.keyVelocity = held[(size_t) low].velocity;
            run.keyRoot = ((lowNote % 12) + 12) % 12;
            run.keyMinor = -1;
            for (int i = 0; i < n; ++i)
            {
                if (i == low) continue;
                const int d = ((held[(size_t) i].note - lowNote) % 12 + 12) % 12;
                if (d == 3) run.keyMinor = 1; else if (d == 4 && run.keyMinor < 0) run.keyMinor = 0;
            }
        }
        run.rootPc = live.key >= 0 ? live.key : run.keyRoot;
        run.minor = run.keyMinor;

        // On: a held key (or a chord kept by Hold) plays the phrase. Play tries it out without a key, on or off.
        // Pause keeps the place, Stop goes back to the start.
        const double len = bowPassBeats (live);
        const bool keyed = live.on && n > 0 && run.deck != kDeckPause;
        if (run.deck != kDeckPlay && ! keyed)
        {
            if (run.running && run.deck == kDeckPause && ! run.synced) run.kept = run.beat;
            if (run.deck != kDeckPause) run.kept = -1;
            release (ev, count); run.running = false;
            position = run.deck == kDeckPause && run.kept >= 0 ? (float) (run.kept - std::floor (run.kept / len) * len) : -1.0f;
            return;
        }

        bool joining = false;
        if (! run.running)   // starts at the first note, or goes on where Pause left it
        {
            run.running = true; run.loop = LONG_MIN;
            if (run.synced || run.kept >= 0) joining = true;   // a chord still under way sounds at once
            if (! run.synced) run.beat = run.kept >= 0 ? run.kept : first();
            run.kept = -1;
        }

        for (int j = 0; j < sounding;)
            if (notes[(size_t) j].end <= run.beat + 1e-6) endNote (j, ev, count); else ++j;

        for (int guard = 0; guard < 4 * kBowMost; ++guard)
        {
            const long L = (long) std::floor ((run.beat + 1e-6) / len); const double pos = run.beat - L * len;
            if (L != run.loop)
            {
                run.count = buildBowPass (live, L, pass.data(), kBowMost); run.loop = L; run.next = 0;
                while (run.next < run.count && pass[(size_t) run.next].at < pos - 1e-6)
                {
                    // Bowshots' own: joining a song already under way (or going on after Pause), a sustained chord that is still sounding joins in too.
                    const BowNote& x = pass[(size_t) run.next];
                    if (joining && x.at + bowHeld (x, live.length) > pos + 0.05) play (x, L * len);
                    ++run.next;
                }
            }
            if (run.next < run.count && pass[(size_t) run.next].at <= pos + 1e-6) { play (pass[(size_t) run.next], L * len); ++run.next; continue; }
            break;
        }
        position = (float) (run.beat - run.loop * len);

        // Swell: every note rises over ~70 % of its length with an ease-in-out curve.
        for (int j = 0; j < sounding; ++j)
        {
            const Sound& x = notes[(size_t) j];
            emit (ev, count, { BowEvent::Type::volume, x.key, 0, swellGain (x) });
        }
        flushStarts (ev, count);
    }

    float swellGain (const Sound& x) const noexcept
    {
        const double span = std::max (1e-3, (x.end - x.start) * 0.7);
        const float t = (float) std::clamp ((run.beat - x.start) / span, 0.0, 1.0);
        const float shaped = t * t * (3.0f - 2.0f * t);
        return (1.0f - live.swell) + live.swell * shaped;
    }

    // play() collects starts; they are emitted after note-offs so a stolen slot is free first.
    void play (const BowNote& x, double passStart) noexcept
    {
        if (startCount >= (int) starts.size()) return;
        const BowInfo& info = kBowPhrases[std::clamp ((int) live.phrase, 0, kNumBowPhrases - 1)];
        const int note = std::clamp (bowRootNote (info.role, run.rootPc) + 12 * live.octave + bowSemis (x.deg, bowScaleFor (live, info.scale, run.minor), x.alt), 12, 120);
        // (Players read how hard a note is struck: in parts, a key struck plainly, 78 %, plays the phrase as it is written.)
        const float plain = bowInParts (info.role) ? 0.55f + 0.45f * 0.78f : 1.0f;
        const float vel = std::clamp (x.vel * (0.55f + 0.45f * run.keyVelocity) / plain, 0.05f, 1.0f);
        const double start = std::max (run.beat, passStart + x.at), end = passStart + x.at + std::max (0.05, bowHeld (x, live.length));
        starts[(size_t) startCount++] = { note, vel, start, end, bowLine (info.role), bowColour (x), x.turn, run.loop, x.touch };
    }

    void flushStarts (Events& ev, int& count) noexcept
    {
        for (int i = 0; i < startCount; ++i)
        {
            const auto& s = starts[(size_t) i];
            if (s.line && line >= 0) endNote (line, ev, count);       // one line: the note before ends where this one begins
            if (sounding >= kMaxSounding)                              // the oldest note makes room
            {
                int oldest = 0;
                for (int j = 1; j < sounding; ++j) if (notes[(size_t) j].start < notes[(size_t) oldest].start) oldest = j;
                endNote (oldest, ev, count);
            }
            const int32_t key = kKeyBase + (int32_t) (nextKey++ & 0x0FFFFFFF);
            notes[(size_t) sounding] = { key, s.start, s.end, s.turn, s.pass, s.touch };
            emit (ev, count, { BowEvent::Type::noteOn, key, s.note, s.velocity, s.colour, (float) (s.end - s.start), s.touch.straight() });
            emit (ev, count, { BowEvent::Type::volume, key, 0, swellGain (notes[(size_t) sounding]) });
            if (s.line) line = sounding;
            lastSpan = spanOf (notes[(size_t) sounding]);
            ++sounding;
        }
        startCount = 0;
    }

    static void emit (Events& ev, int& count, BowEvent e) noexcept { if (count < kMaxEvents) ev[(size_t) count++] = e; }

    struct Start { int note; float velocity; double start, end; bool line; int colour, turn; long pass; BowTouch touch; };

    BowSettings live;
    double lanesAt = 0;
    BowSpan lastSpan;
    std::array<Held, kMaxHeld> held {};
    int heldCount = 0, leader = -1;
    std::array<Sound, kMaxSounding> notes {};
    int sounding = 0, line = -1;
    std::array<Start, 32> starts {};
    int startCount = 0;
    std::array<BowNote, kBowMost> pass {};
    Run run;
    int deckAsk = -1;
    float position = -1.0f;
    bool was = false;
    uint32_t nextKey = 0;
};

} // namespace jousimies::dsp

#if defined(__clang__)
 #pragma clang diagnostic pop
#elif defined(__GNUC__)
 #pragma GCC diagnostic pop
#elif defined(_MSC_VER)
 #pragma warning(pop)
#endif
