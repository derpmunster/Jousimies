/*
  ==============================================================================
    Jousimies - BowshotsMidi.h

    Bowshots phrases as notes and as Standard MIDI Files, for "Save as MIDI"
    and for dragging a phrase into the host. Ported from TapparSAW 1.10.1
    engine/ChopMidi.h (MIT, Copyright (c) 2026 the TapparSAW author).
  ==============================================================================
*/
#pragma once

#include <string>
#include <vector>
#include "Bowshots.h"

#if defined(__clang__)
 #pragma clang diagnostic push
 #pragma clang diagnostic ignored "-Wconversion"
 #pragma clang diagnostic ignored "-Wsign-conversion"
 #pragma clang diagnostic ignored "-Wshorten-64-to-32"
 #pragma clang diagnostic ignored "-Wold-style-cast"
#elif defined(__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
 #pragma GCC diagnostic ignored "-Wold-style-cast"
 #pragma GCC diagnostic ignored "-Wuseless-cast"
#elif defined(_MSC_VER)
 #pragma warning(push)
 #pragma warning(disable: 4244 4267)
#endif

namespace jousimies::dsp
{

struct BowMidiEvent
{
    double at, len; int note; float vel; int colour = 0;    // beats, MIDI note, 0..1, the note's colour in FL Studio or its MIDI channel (0..15)
    float pan = 0.0f, modX = 0.0f, modY = 0.0f;             // Automation, as one value for the note: -1..1, -1..1 (nothing in the middle), 0..1
};
/** Automation as controllers of a channel: brightness (74, from 0 to 1 with 0.5 in the middle) and channel pressure (0..1). */
struct BowMidiMove { double at; int channel; bool pressure; float value; bool expression = false; };   // (expression: controller 11, the swells of a phrase in parts)

/** What the lanes make of brightness and pressure at `beat`. Cutoff becomes brightness where the sound lets brightness move
    its cutoff (modXOctaves, "Slide to cutoff"): the same movement on the same notes, without Bowshots. */
inline void bowNoteLevels (const BowSettings& s, double beat, const BowSpan& span, float modXOctaves, float& pan, float& modX, float& modY)
{
    pan = modX = modY = 0.0f;
    for (int i = 0; i < kBowLanes; ++i)
    {
        const float v = bowLaneAt (s, i, beat, span);
        if (s.lanes()[i].target == (int) BowMove::pan)  pan  += v;
        if (s.lanes()[i].target == (int) BowMove::modX) modX += 2.0f * v;
        if (s.lanes()[i].target == (int) BowMove::modY) modY += v;
        if (s.lanes()[i].target == (int) BowMove::cutoff && modXOctaves > 0.05f) modX += v / modXOctaves;
    }
    pan = std::clamp (pan, -1.0f, 1.0f); modX = std::clamp (modX, -1.0f, 1.0f); modY = std::clamp (modY, 0.0f, 1.0f);
}

// `passes` passes of the chosen phrase from the start of the song, as Bowshots would play them from a key of pitch class
// rootPc (with a held chord of the other kind if chordMinor is 0 or 1). Flair, swing, speed, octave and Length included.
// A note in a piano roll has one pan, one Mod X and one Mod Y: the middle of what Automation does while it sounds.
inline std::vector<BowMidiEvent> bowNotes (const BowSettings& s, int rootPc, int chordMinor = -1, int passes = 1, float modXOctaves = 0.0f)
{
    std::vector<BowMidiEvent> out; std::vector<BowNote> buf ((size_t) kBowMost);
    const int index = std::clamp ((int) s.phrase, 0, kNumBowPhrases - 1); const BowInfo& info = kBowPhrases[index];
    const double len = bowPassBeats (s), end = len * passes; const int scale = bowScaleFor (s, info.scale, chordMinor);
    const int root = bowRootNote (info.role, s.key >= 0 ? s.key : rootPc) + 12 * s.octave;
    for (int p = 0; p < passes; ++p)
    {
        const int n = buildBowPass (s, p, buf.data(), kBowMost);
        for (int i = 0; i < n; ++i)
        {
            const double at = p * len + buf[(size_t) i].at;
            out.push_back ({ at, std::max (1 / 96., std::min (bowHeld (buf[(size_t) i], s.length), end - at)),
                             std::clamp (root + bowSemis (buf[(size_t) i].deg, scale, buf[(size_t) i].alt), 0, 127), buf[(size_t) i].vel, std::max (0, bowColour (buf[(size_t) i])) });
            auto& e = out.back();
            if (s.isPlayed()) e.pan = 0.01f * (float) buf[(size_t) i].touch.pan;
            if (! s.anyLane()) continue;
            const BowSpan span { at, at + e.len, buf[(size_t) i].turn, p };
            for (int k = 0; k < 8; ++k)
            {
                float pan, x, y; bowNoteLevels (s, at + (k + 0.5) / 8.0 * e.len, span, modXOctaves, pan, x, y);
                e.pan += pan / 8.0f; e.modX += x / 8.0f; e.modY += y / 8.0f;
            }
        }
    }
    return out;
}

// The curves of brightness and pressure under those notes, for a MIDI file: twelve places a beat, on every channel the notes use
// (over each note: as the note of the channel that began last says). Empty where no lane moves either.
inline std::vector<BowMidiMove> bowCurves (const BowSettings& s, int passes, float modXOctaves)
{
    std::vector<BowMidiMove> out;
    bool x = false, y = false;
    for (int i = 0; i < kBowLanes; ++i) if (const auto& l = s.lanes()[i]; l.moves()) { x |= l.target == (int) BowMove::modX || (l.target == (int) BowMove::cutoff && modXOctaves > 0.05f); y |= l.target == (int) BowMove::modY; }
    const bool played = s.isPlayed();
    if (! x && ! y && ! played) return out;
    std::vector<BowNote> buf ((size_t) kBowMost);
    const double len = bowPassBeats (s);
    int lastX[16], lastY[16], lastE[16]; std::fill (lastE, lastE + 16, -1); std::fill (lastX, lastX + 16, -1); std::fill (lastY, lastY + 16, -1);
    for (int p = 0; p < passes; ++p)
    {
        const int n = buildBowPass (s, p, buf.data(), kBowMost);
        for (int step = 0; step < (int) std::lround (len * 12); ++step)
        {
            const double in = step / 12.0; int newest[16]; std::fill (newest, newest + 16, -1);
            for (int i = 0; i < n && buf[(size_t) i].at <= in + 1.0 / 24.0; ++i) newest[std::max (0, bowColour (buf[(size_t) i]))] = i;
            for (int c = 0; c < 16; ++c)
            {
                if (newest[c] < 0) continue;
                const auto& note = buf[(size_t) newest[c]];
                float pan, vx, vy; bowNoteLevels (s, p * len + in, { p * len + note.at, p * len + note.at + bowHeld (note, s.length), note.turn, p }, modXOctaves, pan, vx, vy);
                const int ix = std::clamp ((int) std::lround (64.0f + 63.0f * vx), 0, 127), iy = std::clamp ((int) std::lround (127.0f * vy), 0, 127);
                if (x && ix != lastX[c]) { out.push_back ({ p * len + in, c, false, ix / 127.0f }); lastX[c] = ix; }
                // (the level follows the square of expression)
                const int ie = (int) std::lround (127.0f * std::pow (10.0f, bowArmAt (note.touch.arm, (float) std::clamp ((in - note.at) / std::max (1e-3, bowHeld (note, s.length)), 0.0, 1.0)) / 40.0f));
                if (played && ie != lastE[c]) { out.push_back ({ p * len + in, c, false, ie / 127.0f, true }); lastE[c] = ie; }
                if (y && iy != lastY[c]) { out.push_back ({ p * len + in, c, true,  iy / 127.0f }); lastY[c] = iy; }
            }
        }
    }
    for (int c = 0; c < 16; ++c)     // and back to rest behind the last note
    {
        if (lastX[c] >= 0) out.push_back ({ passes * len, c, false, 64.0f / 127.0f });
        if (lastY[c] >= 0) out.push_back ({ passes * len, c, true, 0.0f });
        if (lastE[c] >= 0) out.push_back ({ passes * len, c, false, 1.0f, true });
    }
    return out;
}

// One pass (number `pass`) as notes, in beats from the start of that pass - for drawing the phrase.
inline std::vector<BowMidiEvent> bowPassNotes (const BowSettings& s, int rootPc, int chordMinor, long pass)
{
    std::vector<BowMidiEvent> out; std::vector<BowNote> buf ((size_t) kBowMost);
    const int index = std::clamp ((int) s.phrase, 0, kNumBowPhrases - 1); const BowInfo& info = kBowPhrases[index];
    const int scale = bowScaleFor (s, info.scale, chordMinor), root = bowRootNote (info.role, s.key >= 0 ? s.key : rootPc) + 12 * s.octave;
    const int n = buildBowPass (s, std::max (0L, pass), buf.data(), kBowMost);
    for (int i = 0; i < n; ++i)
        out.push_back ({ buf[(size_t) i].at, bowHeld (buf[(size_t) i], s.length), std::clamp (root + bowSemis (buf[(size_t) i].deg, scale, buf[(size_t) i].alt), 0, 127), buf[(size_t) i].vel, std::max (0, bowColour (buf[(size_t) i])) });
    return out;
}

// A type 0 file at 96 ticks a beat, with the tempo and the phrase's name. A phrase is on channel 1, one in parts on the channels of its colours.
inline std::vector<uint8_t> bowMidiFile (const std::vector<BowMidiEvent>& ev, double bpm, const std::string& name, const std::vector<BowMidiMove>& moves = {})
{
    struct E { long t; int order; uint8_t a, b, c; }; std::vector<E> es; const int q = 96;
    for (const auto& e : ev)
    {
        const long on = std::lround (e.at * q), off = std::max (on + 1, std::lround ((e.at + e.len) * q));
        const uint8_t v = (uint8_t) std::clamp ((int) std::lround (e.vel * 127), 1, 127);
        const uint8_t channel = (uint8_t) std::clamp (e.colour, 0, 15);
        es.push_back ({ on, 1, (uint8_t) (0x90 | channel), (uint8_t) e.note, v }); es.push_back ({ off, 0, (uint8_t) (0x80 | channel), (uint8_t) e.note, 0 });
    }
    for (const auto& m : moves)      // (with the notes that end there, before those that start)
    {
        const uint8_t v = (uint8_t) std::clamp ((int) std::lround (m.value * 127.0f), 0, 127), c = (uint8_t) std::clamp (m.channel, 0, 15);
        if (m.pressure) es.push_back ({ std::lround (m.at * q), 0, (uint8_t) (0xD0 | c), v, 0 }); else es.push_back ({ std::lround (m.at * q), 0, (uint8_t) (0xB0 | c), (uint8_t) (m.expression ? 11 : 74), v });
    }
    std::stable_sort (es.begin(), es.end(), [] (const E& x, const E& y) { return x.t != y.t ? x.t < y.t : x.order < y.order; });   // a note ends before the same note starts again
    std::vector<uint8_t> trk;
    auto var = [&] (unsigned long v) { uint8_t b[5]; int n = 0; do { b[n++] = (uint8_t) (v & 127); v >>= 7; } while (v); while (n--) trk.push_back ((uint8_t) (b[n] | (n ? 128 : 0))); };
    const std::string nm = name.substr (0, 120); var (0); trk.insert (trk.end(), { 0xFF, 0x03, (uint8_t) nm.size() }); trk.insert (trk.end(), nm.begin(), nm.end());
    const unsigned long us = (unsigned long) std::lround (60000000.0 / std::clamp (bpm, 20.0, 999.0));
    var (0); trk.insert (trk.end(), { 0xFF, 0x51, 0x03, (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us });
    var (0); trk.insert (trk.end(), { 0xFF, 0x58, 0x04, 4, 2, 24, 8 });
    long now = 0; for (const E& e : es) { var ((unsigned long) (e.t - now)); now = e.t; trk.push_back (e.a); trk.push_back (e.b); if ((e.a & 0xF0) != 0xD0) trk.push_back (e.c); }
    var (0); trk.insert (trk.end(), { 0xFF, 0x2F, 0x00 });
    std::vector<uint8_t> f { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, (uint8_t) q, 'M', 'T', 'r', 'k' }; const uint32_t n = (uint32_t) trk.size();
    f.insert (f.end(), { (uint8_t) (n >> 24), (uint8_t) (n >> 16), (uint8_t) (n >> 8), (uint8_t) n }); f.insert (f.end(), trk.begin(), trk.end());
    return f;
}

} // namespace jousimies::dsp

#if defined(__clang__)
 #pragma clang diagnostic pop
#elif defined(__GNUC__)
 #pragma GCC diagnostic pop
#elif defined(_MSC_VER)
 #pragma warning(pop)
#endif
