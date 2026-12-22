/*
  ==============================================================================
    Jousimies - Voices.h

    THE VOICES ENGINE: sung voices by source-filter synthesis, per note.

    The classic choir (Formant.h) is what a string machine does: the saws of
    all notes through one vowel filter. This engine is built like singers:

      every note = a small group of SINGERS, each with
          a glottal pulse (the flow of air through the vocal folds; Effort
          goes from breathy and soft to pressed and bright),
          their own tuning, slow drift, cycle-to-cycle jitter, vibrato speed,
          a slightly early or late entry and a small scoop up into the note,
      + BREATH: noise that pulses with the folds, more at the start of a note,
      -> a THROAT per singer: five formant resonators in series (Klatt's
          cascade). In series the formants get their levels and the body under
          the first formant by themselves, which a parallel bank does not give.
          No two throats have the same shape, and none holds still.

    The throat follows the keyboard: tenor shapes at the bottom, alto shapes
    higher up, smaller still at the top, and a first formant that never sits
    under the note itself (singers open the vowel on a high note). Because the
    throats are per note, the vowel envelope works on every note separately.

    No samples, no wavetables: pulses, noise and resonators only.
  ==============================================================================
*/
#pragma once

#include "AnalogDrift.h"
#include "Formant.h"
#include <array>

namespace jousimies::dsp
{

/** What every note of the Voices engine is told, once per control block. */
struct VoicesParams
{
    int   singers      = 4;       // 1..6 per note
    float breath       = 0.3f;    // 0..1
    float human        = 0.5f;    // 0..1: how loose the group is (tuning, timing, scoop)
    int   quality      = 1;       // 0 eco (three singers at most), 1 normal (four), 2 high (six)
    float vibVariation = 0.5f;    // 0..1: how unlike each other the singers' vibratos are (speed, depth, when it starts)
    float size         = 0.0f;    // -1 large throats (dark, male) .. +1 small (bright, young)
    float effort       = 0.5f;    // 0 soft and breathy .. 1 pressed and bright
    Vowel vowelA       = Vowel::A;
    Vowel vowelB       = Vowel::O;
    float morph        = 0.5f;    // where between A and B, before the note's own vowel envelope
    float vibratoCents = 8.0f;    // the Choir Vibrato knob
    float vibratoRateHz = 4.5f;
    float vibratoDelay = 0.3f;
    int   consonant    = 0;       // Consonant: what a note starts with (0 = nothing)
    int   gender       = 0;       // VoiceGender: who sings
    float mouth        = 0.5f;    // 0 nearly closed, lips rounded .. 0.5 as the vowel has it .. 1 wide open
    float consonantStrength = 0.7f;

    // The choir (VoicesChoir.h). At nothing the singers of this file sing alone, as they did before there was one.
    bool  asChoir      = false;   // the singers of the choir take the notes
    int   section      = 0;       // 0..16 more singers behind those of every note
    float stage        = 0.0f;    // 0 close by .. 1 at their places on the stage
    float nose         = 0.0f;    // 0..1: how much of the voice goes through the nose
    int   notes        = 1;       // how many notes sound now: a choir has only so many people to share out

    // A short Latin chant (Chants.h) in place of a vowel. The choir sings it.
    int   chant        = 0;       // 0 none, or which one
    float chantLength  = 0.35f;   // 0..1: how long a syllable lasts. At the top the last one lasts as long as the key
    float chantBeat    = 0.0f;    // seconds from the key to the second vowel, 0: as it is spoken

    /** One or two singers breathe like one: notes that follow one another are one line. */
    bool sharesOneBreath() const noexcept { return singers <= 2 && section <= 0 && consonant == 0 && chant == 0; }
};

/** Who sings. byKey: men at the bottom of the keyboard, women higher up (as up to now). mixed: half
    of a note's singers are men and half women. New entries only ever go at the end. */
enum class VoiceGender : int { byKey = 0, male, female, mixed, count };
inline constexpr const char* kVoiceGenderNames[] = { "By key", "Male", "Female", "Mixed" };

/** What a note can start with. New ones only ever go at the end: presets and automation store the index. */
enum class Consonant : int { none = 0, D, B, G, T, K, P, H, S, Sh, M, N, L, W, Y, count };
inline constexpr const char* kConsonantNames[] = { "None", "D", "B", "G", "T", "K", "P", "H", "S", "Sh", "M", "N", "L", "W", "Y" };
constexpr int kNumConsonants = (int) Consonant::count;

/** A consonant as the engine plays it: the mouth is held shut or narrow for a moment (hold), opens
    (a burst of noise for the stops), and the formants travel from where the consonant has them
    (the locus) to the vowel. */
struct ConsonantShape
{
    float hold;            // seconds before the mouth opens
    float voiceInHold;     // 0..1: the voice during the hold (the hum of B D G, the murmur of M N, all of L W Y)
    float holdGain;        // how much of the throat's sound gets out during the hold
    float burst;           // level of the noise burst when the mouth opens
    float noiseHz, noiseQ; // colour of that burst, and of the hiss of S and Sh
    float hiss;            // level of hiss during the hold (S, Sh)
    float breathInHold;    // breath through the throat during the hold (H)
    float aspiration;      // seconds of breath after the mouth opens, before the voice (T K P)
    float locus[3];        // where the first three formants start (0 = at the vowel)
    float pull;            // 0..1: how far towards the locus the formants start
    float travel;          // seconds (time constant) from the locus to the vowel
};

inline constexpr ConsonantShape kConsonants[kNumConsonants] = {
    { 0.0f,   0.0f, 1.0f, 0.0f, 1000.0f, 1.0f, 0.0f, 0.0f, 0.0f,   { 0, 0, 0 },          0.0f, 0.03f  },   // none
    { 0.03f, 0.35f, 0.12f, 0.035f, 2600.0f, 0.9f, 0.0f, 0.0f, 0.0f,   { 190, 1750, 2700 },  0.75f, 0.022f },  // D
    { 0.03f, 0.35f, 0.12f, 0.03f,  900.0f, 0.8f, 0.0f, 0.0f, 0.0f,   { 190,  850, 2200 },  0.8f, 0.02f  },   // B
    { 0.032f, 0.35f, 0.12f, 0.035f, 2000.0f, 1.4f, 0.0f, 0.0f, 0.0f,   { 190, 2100, 2350 },  0.7f, 0.028f },   // G
    { 0.006f, 0.0f, 0.0f, 0.7f, 4000.0f, 1.0f, 0.0f, 0.0f, 0.05f,  { 250, 1750, 2700 },  0.6f, 0.022f },   // T
    { 0.006f, 0.0f, 0.0f, 0.7f, 2100.0f, 1.8f, 0.0f, 0.0f, 0.06f,  { 250, 2100, 2350 },  0.6f, 0.028f },   // K
    { 0.006f, 0.0f, 0.0f, 0.5f,  900.0f, 0.8f, 0.0f, 0.0f, 0.045f, { 250,  850, 2200 },  0.6f, 0.02f  },   // P
    { 0.07f,  0.0f, 1.0f, 0.0f, 1000.0f, 1.0f, 0.0f, 1.0f, 0.03f,  { 0, 0, 0 },          0.0f, 0.03f  },   // H
    { 0.1f,   0.0f, 0.0f, 0.0f, 6500.0f, 1.6f, 1.0f, 0.0f, 0.015f, { 250, 1750, 2700 },  0.5f, 0.025f },   // S
    { 0.1f,   0.0f, 0.0f, 0.0f, 3000.0f, 1.8f, 1.1f, 0.0f, 0.015f, { 250, 1900, 2500 },  0.5f, 0.03f  },   // Sh
    { 0.065f, 1.0f, 0.3f, 0.0f, 1000.0f, 1.0f, 0.0f, 0.0f, 0.0f,   { 230,  950, 2200 },  0.9f, 0.018f },   // M
    { 0.065f, 1.0f, 0.3f, 0.0f, 1000.0f, 1.0f, 0.0f, 0.0f, 0.0f,   { 230, 1650, 2600 },  0.9f, 0.018f },   // N
    { 0.055f, 1.0f, 0.6f, 0.0f, 1000.0f, 1.0f, 0.0f, 0.0f, 0.0f,   { 330, 1100, 2800 },  1.0f, 0.03f  },   // L
    { 0.05f,  1.0f, 0.7f, 0.0f, 1000.0f, 1.0f, 0.0f, 0.0f, 0.0f,   { 290,  650, 2300 },  1.0f, 0.045f },   // W
    { 0.05f,  1.0f, 0.7f, 0.0f, 1000.0f, 1.0f, 0.0f, 0.0f, 0.0f,   { 270, 2250, 3050 },  1.0f, 0.045f },   // Y
};

/** Klatt's formant resonator: two poles, unity gain at 0 Hz. */
class FormantResonator
{
public:
    void reset() noexcept { y1 = y2 = 0.0f; }

    void set (float sampleRate, float hz, float bandwidthHz) noexcept
    {
        hz = std::min (hz, sampleRate * 0.45f);
        const float r = std::exp (-kPi * bandwidthHz / sampleRate);
        c = -r * r;
        b = 2.0f * r * std::cos (kTwoPi * hz / sampleRate);
        a = 1.0f - b - c;
    }

    float process (float x) noexcept
    {
        const float y = a * x + b * y1 + c * y2;
        y2 = y1;
        y1 = y;
        return y;
    }

private:
    float a = 1.0f, b = 0.0f, c = 0.0f, y1 = 0.0f, y2 = 0.0f;
};

/** For the window's picture: what a throat does to the voice at one frequency, in dB (the five
    formants in series, as the engine tunes them for a note in the given register). */
inline float throatResponseDb (Vowel vowelA, Vowel vowelB, float morph, float registerNow, float scale, float hz) noexcept
{
    const int a = std::clamp ((int) vowelA, 0, kNumVowels - 1), b = std::clamp ((int) vowelB, 0, kNumVowels - 1);
    const float t = clampf (morph, 0.0f, 1.0f), r = clampf (registerNow, 0.0f, 1.0f);
    auto mixed = [&] (const float* ta, const float* tb, const float* aa, const float* ab, int f)
    { return (ta[f] + (tb[f] - ta[f]) * t) * (1.0f - r) + (aa[f] + (ab[f] - aa[f]) * t) * r; };
    float db = 0.0f;
    for (int f = 0; f < 5; ++f)
    {
        const float fc = scale * mixed (FormantTables::tenor[a].freq, FormantTables::tenor[b].freq, FormantTables::alto[a].freq, FormantTables::alto[b].freq, f);
        const float bw = (f == 0 ? 1.6f : 1.15f) * mixed (FormantTables::tenor[a].bw, FormantTables::tenor[b].bw, FormantTables::alto[a].bw, FormantTables::alto[b].bw, f);
        const float x = hz / fc, q = fc / bw;
        db -= 10.0f * std::log10 ((1.0f - x * x) * (1.0f - x * x) + (x / q) * (x / q));
    }
    return db;
}

/** The floor and the walls nearest the singers: three single echoes within 41 ms, far too
    quiet and too early to be heard as echoes or as reverb. They are why a dry recording of
    people still sounds like people standing somewhere. One for the whole choir. */
class VoicesRoom
{
public:
    void prepare (float sampleRate)
    {
        size_t size = 1;
        while ((float) size < sampleRate * 0.05f) size <<= 1;
        for (auto& b : buffer) b.assign (size, 0.0f);
        mask = size - 1;
        lowCut = 1.0f - std::exp (-kTwoPi * 90.0f / sampleRate);
        tap[0] = (size_t) (sampleRate * 0.015f); tap[1] = (size_t) (sampleRate * 0.027f); tap[2] = (size_t) (sampleRate * 0.041f);
        at = 0;
    }

    void reset() noexcept { for (auto& b : buffer) std::fill (b.begin(), b.end(), 0.0f); for (auto& v : low) v = 0.0f; }

    void process (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            // Nothing a choir sings lies under 90 Hz; what a synthesis leaves there is rumble (12 dB an octave).
            low[0] += lowCut * (l[i] - low[0]);   l[i] -= low[0];
            low[1] += lowCut * (l[i] - low[1]);   l[i] -= low[1];
            low[2] += lowCut * (r[i] - low[2]);   r[i] -= low[2];
            low[3] += lowCut * (r[i] - low[3]);   r[i] -= low[3];
            buffer[0][at] = l[i];
            buffer[1][at] = r[i];
            // 15 ms from the left, 27 ms from the right, 41 ms from the far side, crossed over
            l[i] += 0.13f * buffer[0][(at - tap[0]) & mask] + 0.07f * buffer[1][(at - tap[2]) & mask];
            r[i] += 0.11f * buffer[1][(at - tap[1]) & mask] + 0.07f * buffer[0][(at - tap[2]) & mask];
            at = (at + 1) & mask;
        }
    }

private:
    std::vector<float> buffer[2];
    size_t mask = 0, at = 0, tap[3] = { 0, 0, 0 };
    float lowCut = 0.0f, low[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
};

class VoicesNote
{
public:
    static constexpr int kMaxSingers = 6;

    void prepare (float sampleRate, int index) noexcept
    {
        sr = sampleRate;
        const float controlRate = sr / (float) kControlBlock;
        rng.setSeed (0x70C4A1u * (uint32_t) (index + 3) ^ 0x51ED270Bu);
        for (int i = 0; i < kMaxSingers; ++i)
        {
            auto& s = singers[(size_t) i];
            const uint32_t seed = 0x9E3779B9u * (uint32_t) (index * kMaxSingers + i + 1);
            s.drift.prepare (controlRate, seed | 1u, 1.1f + 0.35f * (float) i);
            s.mouth.prepare (controlRate, (seed ^ 0x5F3759DFu) | 1u, 0.7f + 0.2f * (float) i);
            // The person in this seat: no two mouths have the same shape.
            Random person ((seed ^ 0xB5297A4Du) | 1u);
            s.throatSize = 1.0f + person.nextBipolar() * 0.035f;
            for (int f = 0; f < 5; ++f)
            {
                s.formantOff[f] = 1.0f + person.nextBipolar() * (f == 0 ? 0.06f : 0.05f);   // (the first formants well apart: together they would ring as one)
                s.widthOff[f]   = 1.0f + person.nextBipolar() * 0.25f;
            }
            s.place = person.nextBipolar();
        }
        hardReset();
    }

    void hardReset() noexcept
    {
        for (auto& s : singers)
        {
            for (auto& f : s.throat) f.reset();
            s.tilt = s.tilt2 = 0.0f; s.onset = 0.0f; s.ampNow = 0.0f;
        }
        presenceLow[0] = presenceLow[1] = humLow[0] = humLow[1] = firstLow[0] = firstLow[1] = 0.0f;
        mouthNoise.reset(); breathBand.reset(); ringBand.reset();
        topA.reset(); topB.reset();
        mouthGain = 1.0f;
        burstLevel = burstTarget = hissLevel = 0.0f;
        lastLevel = 0.0f;
        letGo = 0.0f;
        block = 0;
    }

    /** A note starts. fresh = the voice was silent (not a retrigger of a sounding one). */
    void start (bool isFresh) noexcept
    {
        if (isFresh) hardReset();
        for (auto& s : singers)
        {
            if (isFresh)
            {
                s.phase    = rng.nextUnipolar();
                s.vibPhase = rng.nextUnipolar();
                s.drift.randomiseStart();
                s.mouth.randomiseStart();
            }
            // Where this singer sits against the note, fixed for the whole note. Never dead on it:
            // half to all of the way out, so that a held note always beats slowly instead of
            // sometimes locking into one voice. Neighbours go opposite ways (set below).
            s.tuning   = 0.67f + 0.33f * rng.nextUnipolar();
            // This note's vibrato: its own speed, depth and the moment it sets in (0..1 each; what
            // they mean is worked out in render, where Vibrato Variation is known).
            s.vibRate  = rng.nextUnipolar();
            s.vibDepth = rng.nextUnipolar();
            s.vibDelay = rng.nextUnipolar();
            s.entry    = rng.nextUnipolar();                   // 0 = first in, 1 = last in
            s.scoop    = 0.3f + 0.7f * rng.nextUnipolar();
            s.level    = dbToGain (rng.nextBipolar() * 2.0f);
            s.open     = rng.nextBipolar();                    // each singer's folds a little different
            s.cycleInc = s.cycleAmp = 1.0f; s.jitter = s.shimmer = 0.0f;
        }
        // Sharp and flat take turns along the row, and which comes first changes from note to note:
        // the group stays centred on the pitch however few sing.
        const float first = rng.nextBipolar() < 0.0f ? -1.0f : 1.0f;
        for (int i = 0; i < kMaxSingers; ++i) singers[(size_t) i].tuning *= (i & 1) ? -first : first;
        seconds = 0.0f;
        burstTarget = 0.0f;
        block = 0;
    }

    /** Adds n (<= kControlBlock) samples into outL / outR.
        pitchNote: fractional MIDI note with bend but without choir vibrato (each singer has their own).
        level: the note's volume envelope now (the ramp from the last call is made here).
        vowelEnv: how far the note's own vowel envelope moves the vowel (already times its amount). */
    void render (const VoicesParams& p, float pitchIn, float level, float velocity01, float vowelEnv,
                 float gainL, float gainR, float* outL, float* outR, int n) noexcept
    {
        const float dt = (float) n / sr;
        seconds += dt;

        // The quality mode only ever takes singers away, never what makes each one a person.
        const int   count  = std::clamp (std::min (p.singers, p.quality <= 0 ? 3 : p.quality == 1 ? 4 : kMaxSingers), 1, kMaxSingers);
        const float human  = clampf (p.human, 0.0f, 1.0f);
        const float effort = clampf (p.effort + (velocity01 - 0.7f) * 0.35f, 0.0f, 1.0f);
        const float breath = clampf (p.breath, 0.0f, 1.0f);
        // The folds follow the pitch at once. Everything that is shaped from the pitch (the throat,
        // the brightness, how loud the note comes out) follows it slowly: a note's pitch never
        // stands still (drift, bends), and re-shaping the voice from it in steps, block after
        // block, is heard as a thin noise under the voice.
        if (block == 0) pitchSlow = pitchIn;
        pitchSlow += (pitchIn - pitchSlow) * (1.0f - std::exp (-dt / 0.08f));
        const float pitchNote = pitchSlow;
        const float f0Now  = midiNoteToHz (pitchIn);
        const float f0     = midiNoteToHz (pitchNote);

        // ---- The consonant the note starts with ---------------------------------------
        const auto& con      = kConsonants[(size_t) std::clamp (p.consonant, 0, kNumConsonants - 1)];
        const float strength = p.consonant > 0 ? clampf (p.consonantStrength, 0.0f, 1.0f) : 0.0f;
        const float hold     = con.hold * (0.5f + 0.5f * strength);
        const float before   = seconds - dt, opened = seconds - hold;   // opened < 0: the mouth is still shut
        const bool  inHold   = strength > 0.0f && opened < 0.0f;
        const float pull     = strength > 0.0f ? con.pull * std::min (1.0f, strength * 1.6f) * (inHold ? 1.0f : std::exp (-opened / con.travel)) : 0.0f;
        // The voice: held back while the mouth is shut, and after T K P until the breath has passed.
        float voiceTarget = 1.0f, breathBoost = 0.0f, mouthTarget = 1.0f, hissTarget = 0.0f;
        if (strength > 0.0f)
        {
            const float asp = con.aspiration * strength;
            if (inHold)                { voiceTarget = mix (1.0f, con.voiceInHold, strength); mouthTarget = mix (1.0f, con.holdGain, strength);
                                         breathBoost = con.breathInHold * strength; hissTarget = con.hiss * strength; }
            else if (opened < asp)     { voiceTarget = clampf (opened / asp - 0.5f, 0.0f, 1.0f) * 2.0f; breathBoost = (1.0f - opened / asp) * strength; }
            // B D G: as the mouth opens, a puff of breath comes out with the voice
            else if (con.burst > 0.0f && opened < 0.15f) breathBoost = 0.04f * strength * std::exp (-opened / 0.02f);
            // the burst: at the moment the mouth opens
            if (opened >= 0.0f && before - hold < 0.0f) burstTarget = con.burst * strength;
            mouthNoise.set (sr, con.noiseHz, con.noiseQ);
        }
        if (before <= 0.0f) { voiceGain = voiceTarget; mouthGain = mouthTarget; }   // a note starts where its consonant has it
        voiceGain += (voiceTarget - voiceGain) * (1.0f - std::exp (-dt / 0.011f));
        const float mouthStep  = ((mouthTarget - mouthGain) * (1.0f - std::exp (-dt / 0.008f))) / (float) n;
        // Burst and hiss fade in over a millisecond or two: nothing in a mouth starts at full level.
        const float burstDecay = std::exp (-1.0f / (0.011f * sr)), noiseRise = 1.0f - std::exp (-1.0f / (0.003f * sr));

        // ---- Letting go: as a note dies away the folds open and some breath escapes -----
        const float falling = level < lastLevel - 1.0e-5f && level < 0.6f ? 1.0f : 0.0f;
        letGo += (falling - letGo) * (1.0f - std::exp (-dt / 0.03f));

        // ---- The mouth ---------------------------------------------------------------
        // How far the jaw is open. A wider mouth raises the first formant, lets more of the top
        // out and is louder; a nearly closed one with rounded lips lowers the formants and covers
        // the voice. It also moves on its own: it opens over the first moments of a note and
        // closes again as the note is let go.
        const float opening = strength > 0.0f ? 0.0f : std::exp (-seconds / (0.035f + 0.06f * (1.0f - effort)));
        const float mouthOpen = clampf ((clampf (p.mouth, 0.0f, 1.0f) - 0.5f) * 2.0f - 0.55f * opening - 0.5f * letGo, -1.0f, 1.0f);
        const float mouthLoud = 1.0f + 0.12f * mouthOpen;

        // ---- The folds ---------------------------------------------------------------
        // Effort: soft singing keeps the folds open for most of the cycle and closes them gently
        // (few overtones); pressed singing closes them fast and for longer.
        // A throat is not a sawtooth: above a corner its overtones fall away twice as fast, and the
        // corner is low (1 to 2 kHz) unless the singer presses. Lower notes are darker still, a
        // fiftieth per semitone below middle C: a low note has a dozen overtones inside the vowel's
        // first peaks, 65 Hz apart, and at full strength they are heard as a buzzing drone under
        // the voice instead of as the voice.
        const float lowNote = clampf ((60.0f - pitchNote) * 0.02f, 0.0f, 0.6f);
        const float tiltHz  = std::max (1.6f * f0, 600.0f * std::exp2 (effort * 3.4f) * (1.0f - 1.35f * lowNote));
        const float tiltA  = 1.0f - std::exp (-kTwoPi * std::min (tiltHz, sr * 0.45f) / sr);
        // The closing is rounded off a second time, less so the harder they sing: without it the
        // pulse keeps an edge that no throat makes.
        const float roundHz = tiltHz * (1.6f + 3.0f * effort * effort);
        const float roundA  = 1.0f - std::exp (-kTwoPi * std::min (roundHz, sr * 0.45f) / sr);
        // A trained voice carries: more of what lies above 1 kHz than speech has, and more with effort.
        const float presence  = (0.8f + 3.2f * effort) * (1.0f + 0.3f * mouthOpen);
        const float presenceA = 1.0f - std::exp (-kTwoPi * 1000.0f / sr);
        const float humA      = 1.0f - std::exp (-kTwoPi * 240.0f / sr);
        float firstCut = 0.0f, firstA = 0.0f, firstMakeUp = 1.0f;   // (set once the vowel is known)

        // ---- Who sings ------------------------------------------------------------------
        // A man's throat is longer than a woman's (all formants lower), and his folds close for
        // longer and leak less air. By key, the voices change along the keyboard.
        // The vowel is where a jaw and a tongue are, and those have weight: asked to go from Ooh to
        // Aah they take a quarter of a second, and swing a little past the mark before they settle.
        // That swing is what tells a mouth from a filter being turned.
        const float vowelTarget = clampf (p.morph + vowelEnv, 0.0f, 1.0f);
        if (block == 0) { vowelAt = vowelTarget; vowelSpeed = 0.0f; }
        else
        {
            vowelSpeed += (kVowelPull * kVowelPull * (vowelTarget - vowelAt) - 2.0f * kVowelDamp * kVowelPull * vowelSpeed) * dt;
            vowelAt    += vowelSpeed * dt;
        }
        const float t    = clampf (vowelAt, -0.12f, 1.12f);
        const float size = clampf (p.size, -1.0f, 1.0f);
        const float high = clampf ((pitchNote - 74.0f) / 24.0f, 0.0f, 1.0f);
        const float low  = clampf ((50.0f - pitchNote) / 14.0f, 0.0f, 1.0f);
        // A singer's throat is not the same on every note: the larynx rises with the pitch and all
        // the formants go up with it, a fifth of a per cent a semitone around middle C. Without it
        // a melody sounds like one fixed filter with notes fed through.
        const float follow = 1.0f + (clampf (pitchNote, 48.0f, 74.0f) - 60.0f) * 0.002f;
        const float scale = std::exp2 (size * 0.2f + high * 0.16f - low * 0.1f) * follow;
        const auto  gender = (VoiceGender) std::clamp (p.gender, 0, (int) VoiceGender::count - 1);
        const bool  fixedGender = gender != VoiceGender::byKey;
        const float byKey = clampf ((pitchNote - 52.0f) / 16.0f, 0.0f, 1.0f);
        auto womanlyOf = [&] (int i) noexcept
        {
            if (gender == VoiceGender::male)   return 0.0f;
            if (gender == VoiceGender::female) return 1.0f;
            if (gender == VoiceGender::mixed)  return (float) (i & 1);
            return clampf (byKey + 0.12f * singers[(size_t) i].place, 0.0f, 1.0f);
        };
        float womanlyMean = 0.0f;
        for (int i = 0; i < count; ++i) womanlyMean += womanlyOf (i);
        womanlyMean /= (float) count;

        // ---- The vowel, and how loud this note will come out of it --------------------------
        Shape mean;
        shape (mean, p, t, clampf (womanlyMean + size * 0.5f, 0.0f, 1.0f),
               scale * (fixedGender ? std::exp2 ((womanlyMean - 0.5f) * 0.16f) : 1.0f), f0, effort, con, pull, mouthOpen);
        const float evenOut = evenGain (mean, f0, tiltHz, roundHz)
                            * dbToGain (mix (kVowelTrimDb[std::clamp ((int) p.vowelA, 0, kNumVowels - 1)], kVowelTrimDb[std::clamp ((int) p.vowelB, 0, kNumVowels - 1)], t));

        firstCut    = 0.38f * mean.lowFirst;
        firstA      = 1.0f - std::exp (-kTwoPi * std::min (1.7f * mean.hz[0], 800.0f) / sr);
        firstMakeUp = 1.0f / (1.0f - 0.5f * firstCut);

        float pan[kMaxSingers][2];
        float inc[kMaxSingers], openQ[kMaxSingers], invOpen[kMaxSingers], ampStep[kMaxSingers], tiltOf[kMaxSingers], breathOf[kMaxSingers];
        const float vibFade = 0.4f;
        const float vary     = clampf (p.vibVariation, 0.0f, 1.0f) * 2.0f;   // 1 at the usual 50 %
        const float together = std::min (1.0f, vary);
        const float person   = std::min (1.0f, human * 2.0f);                // how much of each singer's own throat shows
        for (int i = 0; i < count; ++i)
        {
            auto& s = singers[(size_t) i];
            const float drift = s.drift.next(), mouth = s.mouth.next();
            const float woman = womanlyOf (i);

            // Vibrato: each singer's own, never the same speed, depth or start twice. This is what
            // tells the ear "several people" more than anything else: one shared vibrato is one
            // voice through a chorus, however many pulses there are. A sine, as a throat makes it.
            // At Variation 50 % and the usual settings (4.5 Hz, 0.3 s, 8 cents) the singers spread
            // over 4.2 to 5.8 Hz, set in after 0.25 to 0.6 s and move 8 to 18 cents.
            const float vibRate  = 1.0f + vary * (-0.067f + 0.356f * s.vibRate);
            const float vibDepth = 1.0f + vary * 1.25f * s.vibDepth;
            const float vibDelay = 1.0f + vary * (-0.17f + 1.17f * s.vibDelay);
            s.vibPhase += p.vibratoRateHz * vibRate * (1.0f + 0.1f * drift * together) * dt;
            if (s.vibPhase >= 1.0f) s.vibPhase -= 1.0f;
            if (vary <= 0.0f) s.vibPhase = singers[0].vibPhase;       // no variation: one vibrato for all
            const float fadeIn = clampf ((seconds - p.vibratoDelay * vibDelay) / vibFade, 0.0f, 1.0f);
            const float wave   = std::sin (kTwoPi * s.vibPhase) * fadeIn * fadeIn * (1.0f + 0.3f * mouth * together);
            const float vibrato = wave * p.vibratoCents * vibDepth;
            const float moved   = clampf (p.vibratoCents * vibDepth * (1.0f / 20.0f), 0.0f, 1.5f) * wave;   // -1.5..1.5: how far the vibrato is out now

            // Nobody comes in together: one singer is on time, the others 10 to 30 ms late (at
            // Human 50 %). Too short to hear as an echo, long enough that the start is a group's.
            const float entryAt = i == 0 ? 0.0f : (0.01f + 0.02f * s.entry) * human * 2.0f;
            const float since   = seconds - entryAt;
            // Tuning: a fixed place for the whole note, 8 to 12 cents out at Human 50 %, with a slow
            // wander on top. The fixed part makes the steady slow beating of a real section.
            const float cents   = (count > 1 ? s.tuning * human * 24.0f : 0.0f)
                                + drift * human * 22.0f
                                + vibrato
                                - s.scoop * human * 45.0f * std::exp (-std::max (0.0f, since) / 0.06f);
            inc[i] = std::min (0.45f, f0Now * std::exp2 (cents * (1.0f / 1200.0f)) / sr);

            // The folds come together over the first moments of a note, and part again as it is let go.
            const float gathering = strength > 0.0f ? 0.0f : std::exp (-std::max (0.0f, since) / (0.02f + 0.05f * (1.0f - effort)));
            // (low notes with the folds open for longer: a rounder pulse, the hum of a bass and not a buzz)
            openQ[i]   = clampf (0.78f - 0.36f * effort + 0.1f * woman + 0.04f * s.open + 0.14f * gathering + 0.12f * letGo + 0.4f * lowNote, 0.4f, 0.94f);
            invOpen[i] = 1.0f / openQ[i];
            tiltOf[i]  = clampf (tiltA * (1.0f + 0.18f * moved + 0.1f * mouth) * (1.0f - 0.45f * gathering) * (1.0f - 0.4f * letGo), 0.001f, 0.99f);
            // More air where the folds are open: at the start, at the end, and a little with every
            // swing of the vibrato (the breath pushes it), which ties the air to the voice.
            breathOf[i] = (0.75f + 0.6f * woman) * (1.0f + 1.5f * gathering + (strength > 0.0f ? 0.3f : 1.2f) * letGo) * (1.0f + 0.35f * moved);

            const float onsetTarget = since >= 0.0f ? 1.0f : 0.0f;
            s.onset += (onsetTarget - s.onset) * (1.0f - std::exp (-dt / (strength > 0.0f ? 0.008f : 0.012f + 0.03f * (1.0f - effort))));
            // Nobody holds a note at one loudness: every singer swells and fades a little, all the time.
            const float ampTarget = s.level * s.onset * voiceGain * (1.0f + 0.07f * moved) * (1.0f + 0.3f * mouth) * (1.0f - 0.2f * drift);
            ampStep[i] = (ampTarget - s.ampNow) / (float) n;

            // Where the singer stands.
            // A fixed place for each: four stand at 30 and 10 left, 10 and 30 right. The width comes
            // from people in different places, not from an effect.
            const float where = count > 1 ? 0.5f + 0.5f * ((float) (2 * i + 1) / (float) count - 1.0f) * 0.4f : 0.5f;
            const float angle = where * kPi * 0.5f;
            pan[i][0] = std::cos (angle) * 1.2f;
            pan[i][1] = std::sin (angle) * 1.2f;

            // This singer's throat: retuned every few blocks, the singers in turn (a mouth moves
            // slowly; a consonant needs it faster).
            if (block < 2 || strength > 0.0f || opening > 0.02f || letGo > 0.02f || ((block + i) & 3) == 0)
            {
                Shape own;
                shape (own, p, t, clampf (woman + size * 0.5f, 0.0f, 1.0f),
                       scale * (1.0f + (s.throatSize - 1.0f) * person) * (fixedGender ? std::exp2 ((woman - 0.5f) * 0.16f) : 1.0f), f0, effort, con, pull, mouthOpen);
                for (int f = 0; f < 5; ++f)
                {
                    // Nobody holds a vowel still: the jaw and tongue drift, and move a little with the vibrato.
                    const float wander = f == 0 ? 1.0f + 0.022f * mouth + 0.006f * moved
                                       : f == 1 ? 1.0f - 0.018f * mouth + 0.012f * drift + 0.004f * moved
                                                : 1.0f + 0.012f * drift;
                    // The person: every formant a few per cent off the book value, and never the same
                    // for two singers, so their overtones do not pile up on the same peaks.
                    float hz = own.hz[f] * (pull > 0.3f ? 1.0f : 1.0f + (s.formantOff[f] - 1.0f) * person) * wander;
                    if (f == 0 && pull < 0.5f) hz = std::max (hz, f0 * 1.02f);
                    s.throat[(size_t) f].set (sr, hz, own.bw[f] * (1.0f + (s.widthOff[f] - 1.0f) * person));
                }
            }
        }
        ++block;

        // More voices do not make the note louder, and neither does a higher note (more pulses a second).
        const float normTarget = kLevel * mouthLoud * evenOut / std::sqrt ((float) count) * std::pow (std::max (40.0f, f0) * (1.0f / 220.0f), -0.45f);
        // Breath is mostly a thing of the start of a note: the air comes first and thins out to a
        // trace once the folds have settled (held at full, a voice turns into a flute).
        // It is felt, not heard: a short puff about 30 dB under the voice at the start (at Breath
        // 50 %), a third of that while the note is held. Most of it is a band of air from 3 to 6 kHz,
        // where the ear takes it for breath and not for a second, noisy voice; one noise source
        // serves all the singers of the note. A little still goes through each throat, and so does
        // the breath of a consonant, which has to sound like the mouth it comes from.
        const float breathBase = breath * (0.3f + 0.5f * (1.0f - effort)) * (kBreathHeld + (strength > 0.0f ? 0.0f : kBreathStart) * std::exp (-seconds / kBreathSeconds));
        // Air is heard against what the voice itself has up there. A low, dark Ooh has nothing above
        // 1 kHz to cover it, and the same air that is felt on a bright Aah stands out as a hiss, so
        // dark vowels and low notes get far less of it.
        const float covered    = (1.0f - 0.65f * mean.lowFirst) * (1.0f - 1.2f * lowNote);
        const float breathNow  = 0.3f * breathBase * std::max (0.1f, covered) + 0.4f * breathBoost;
        breathBand.set (sr, 4243.0f * std::min (scale, 1.3f), 1.4f);
        const float bandLevel  = breathBase * kBreathBand * std::max (0.1f, covered) / std::sqrt ((float) count);
        ringBand.set (sr, clampf (3000.0f * scale, 2500.0f, 3500.0f), 1.6f);
        // The chest: a body hums along under the voice. One quiet sine an octave under the note,
        // where a chest resonates (80 to 160 Hz), about 24 dB under the voice, less for women: more
        // than that is heard as a hum of its own.
        // (Low notes have their fundamental there already and get nothing; from about E4 up it
        // fades out, since no chest hums two octaves under a soprano.)
        const float chestInc   = 0.5f * f0Now / sr;
        const float chestLevel = f0 < 160.0f ? 0.0f : kChest * kLevel * (1.0f - 0.5f * womanlyMean) * clampf ((360.0f - f0) / 80.0f, 0.0f, 1.0f);
        const float ringLevel  = kRing * (0.5f + effort);
        // (Small: a healthy voice varies by a few parts in a thousand. More, and on low notes it growls.)
        const float jitterNow  = (0.0008f + 0.0012f * (1.0f - effort) + 0.0006f * human) * (1.0f - lowNote);   // of a cycle's length
        const float shimmerNow = (0.012f + 0.016f * (1.0f - effort)) * (1.0f - lowNote);
        // The top of the voice: what a throat lets through above its fifth formant, and the air up there.
        topA.set (sr, 5200.0f * scale, 1.1f);
        topB.set (sr, 8300.0f * scale, 1.3f);
        const float topLevel = kTop * (0.35f + 0.65f * effort);

        // (the level too is led from block to block, never stepped)
        if (block <= 1) normNow = normTarget;
        const float normStep = (normTarget - normNow) / (float) n;
        float lev = lastLevel;
        const float levStep = (level - lastLevel) / (float) n;
        lastLevel = level;

        for (int k = 0; k < n; ++k)
        {
            lev += levStep;
            normNow += normStep;
            const float norm = normNow;
            float left = 0.0f, right = 0.0f, top = 0.0f, gate = 0.0f;
            const float hiss = rng.nextBipolar();
            for (int i = 0; i < count; ++i)
            {
                auto& s = singers[(size_t) i];
                const float oq = openQ[i], d = inc[i] * s.cycleInc;
                // The flow through the folds over one cycle is x^2 - x^3 while they are open; what
                // leaves the mouth is its slope: it rises, falls, and snaps shut. The snap is the
                // one step in the wave, and it is band-limited like a saw's.
                float y = 0.0f, flow = 0.0f;
                if (s.phase < oq)
                {
                    const float x = s.phase * invOpen[i];
                    y = x * (2.0f - 3.0f * x);
                    flow = 6.75f * x * x * (1.0f - x);
                }
                float after = s.phase - oq;
                if (after < 0.0f) after += 1.0f;
                y += 0.5f * polyBlep (after, d);
                s.phase += d;
                if (s.phase >= 1.0f)
                {
                    s.phase -= 1.0f;
                    // No two cycles of a voice are alike: each is a little longer or shorter, louder or softer.
                    // The variation drifts: each cycle is close to the one before. Drawn afresh every
                    // cycle it is white noise sampled at the note's pitch, and on a low note that is
                    // heard as exactly that, a thin rattling noise under the voice.
                    s.jitter  += 0.1f * (rng.nextBipolar() * jitterNow  - s.jitter);
                    s.shimmer += 0.1f * (rng.nextBipolar() * shimmerNow - s.shimmer);
                    s.cycleInc = 1.0f + s.jitter;
                    s.cycleAmp = 1.0f + s.shimmer;
                }

                s.tilt  += tiltOf[i] * (y * s.cycleAmp - s.tilt);
                s.tilt2 += roundA * (s.tilt - s.tilt2);
                s.ampNow += ampStep[i];
                // Breath: through the same throat, in step with the folds.
                // (the air only leans on the folds' cycle: switched on and off by it, on a low note it
                // turns into a rattle at the note's pitch)
                const float open = (0.8f + 0.2f * flow) * breathOf[i];
                gate += open;
                float v = (s.tilt2 * s.ampNow + hiss * open * breathNow) * lev * norm + 1.0e-18f;
                top += v;
                for (auto& f : s.throat) v = f.process (v);
                left  += v * pan[i][0];
                right += v * pan[i][1];
            }

            presenceLow[0] += presenceA * (left - presenceLow[0]);
            presenceLow[1] += presenceA * (right - presenceLow[1]);
            left  += presence * (left - presenceLow[0]);
            right += presence * (right - presenceLow[1]);
            // Less of the steady hum under the first formant, which a room never carries like this.
            const float air = breathBand.process (hiss * gate) * bandLevel * lev * norm;
            // The singer's formant: a weak, wide lift near 3 kHz that trained voices share. It is
            // what lets a choir be heard over strings without being louder.
            const float ring = ringBand.process (left + right) * ringLevel;
            left += air + ring; right += air + ring;
            // Ooh and Uuh: the first formant 4 dB down against the second and all above it (half of it
            // given back in level), or the vowel is one low band, a hum in the throat with the voice on top.
            firstLow[0] += firstA * (left - firstLow[0]);
            firstLow[1] += firstA * (right - firstLow[1]);
            left  = (left  - firstCut * firstLow[0]) * firstMakeUp;
            right = (right - firstCut * firstLow[1]) * firstMakeUp;
            humLow[0] += humA * (left - humLow[0]);
            humLow[1] += humA * (right - humLow[1]);
            left  -= kHumCut * humLow[0];
            right -= kHumCut * humLow[1];
            chestPhase += chestInc;
            if (chestPhase >= 1.0f) chestPhase -= 1.0f;
            const float chest = std::sin (kTwoPi * chestPhase) * chestLevel * singers[0].ampNow * lev;
            left += chest; right += chest;

            // The mouth: nearly shut during a consonant's hold; its burst and hiss do not pass the throat.
            mouthGain += mouthStep;
            burstTarget *= burstDecay;
            burstLevel += noiseRise * (burstTarget - burstLevel);
            hissLevel  += noiseRise * (hissTarget - hissLevel);
            const float outside = mouthNoise.process (rng.nextBipolar()) * (burstLevel + hissLevel * 0.25f) * lev * kLevel * 1.5f;
            const float above   = (topA.process (top) + 0.6f * topB.process (top)) * topLevel * (1.0f + presence);
            outL[k] += (left  * mouthGain + above * mouthGain + outside) * gainL;
            outR[k] += (right * mouthGain + above * mouthGain + outside) * gainR;
        }
    }

    // The level of the engine against the string engine (set by measurement, RenderTests).
    static constexpr float kLevel = 0.5f;
    // The first formant is wider than a single throat's: it evens the level from note to note,
    // as a group of singers with different throats does.
    static constexpr float kFirstWidth = 1.6f;
    static constexpr float kEvenOut = 0.9f;
    static constexpr float kTop = 0.05f;
    static constexpr float kHumCut = 0.4f;
    static constexpr float kMouthUp[5]   = { 0.24f, 0.07f, 0.03f, 0.02f, 0.02f };   // octaves at wide open
    static constexpr float kMouthDown[5] = { 0.2f, 0.26f, 0.1f, 0.06f, 0.05f };    // octaves at nearly closed
    static constexpr float kBreathHeld = 0.15f, kBreathStart = 0.3f, kBreathSeconds = 0.12f, kBreathBand = 0.55f;
    static constexpr float kRing = 0.2f;
    static constexpr float kChest = 0.15f;
    static constexpr float kVowelPull = 25.0f, kVowelDamp = 0.6f;   // settles in a quarter of a second, 10 % past the mark on the way
    // What is left between the vowels after that, measured with chords in four registers: every
    // vowel sits about 1.5 dB above the string engine, like the classic choir.
    static constexpr float kVowelTrimDb[kNumVowels] = { 1.4f, 4.3f, 5.1f, 3.8f, 4.3f, 1.4f, 4.1f, 4.9f, 2.4f, 5.0f };

private:
    struct Singer
    {
        AnalogDrift drift, mouth;
        std::array<FormantResonator, 5> throat;
        float phase = 0.0f, tilt = 0.0f, tilt2 = 0.0f, vibPhase = 0.0f, onset = 0.0f, ampNow = 0.0f, cycleInc = 1.0f, cycleAmp = 1.0f, jitter = 0.0f, shimmer = 0.0f;
        float tuning = 0.0f, vibRate = 1.0f, vibDepth = 1.0f, vibDelay = 1.0f, entry = 0.0f, scoop = 0.0f, level = 1.0f, open = 0.0f;
        float throatSize = 1.0f, formantOff[5] = { 1, 1, 1, 1, 1 }, widthOff[5] = { 1, 1, 1, 1, 1 }, place = 0.0f;   // the person
    };

    struct Shape { float hz[5], bw[5], lowFirst = 0.0f; };

    static float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }

    /** A throat's five formants: the vowel between A and B, the voice between tenor and alto, scaled. */
    static void shape (Shape& out, const VoicesParams& p, float t, float registerNow, float scale, float f0,
                       float effort, const ConsonantShape& con, float pull, float mouthOpen) noexcept
    {
        const int a = std::clamp ((int) p.vowelA, 0, kNumVowels - 1), b = std::clamp ((int) p.vowelB, 0, kNumVowels - 1);
        const auto& ta = FormantTables::tenor[a]; const auto& tb = FormantTables::tenor[b];
        const auto& aa = FormantTables::alto [a]; const auto& ab = FormantTables::alto [b];
        float below = 0.0f;
        for (int f = 0; f < 5; ++f)
        {
            // (formants move along a straight line here, not in log frequency: between two close
            // vowels it is the same, and it saves ten logarithms per singer and block)
            float hz = mix (mix (ta.freq[f], tb.freq[f], t), mix (aa.freq[f], ab.freq[f], t), registerNow) * scale;
            float bw = mix (mix (ta.bw[f],   tb.bw[f],   t), mix (aa.bw[f],   ab.bw[f],   t), registerNow);
            // The mouth: opening it raises the first formant most; closing it and rounding the lips
            // lowers them all, the second most of all.
            hz *= mouthOpen >= 0.0f ? std::exp2 (mouthOpen * kMouthUp[f]) : std::exp2 (mouthOpen * kMouthDown[f]);
            bw *= 1.0f + 0.25f * mouthOpen;
            // Ooh and Uuh: a first formant down at 300 Hz, narrow, booms like a throat. Singers lift
            // it (up to a sixth) and it is broad; the peak then stands 3 to 5 dB lower against the second.
            const float lowFirst = f == 0 ? clampf ((520.0f * scale - hz) / (170.0f * scale), 0.0f, 1.0f) : 0.0f;
            hz *= 1.0f + 0.17f * lowFirst;
            if (f == 0) out.lowFirst = lowFirst;
            if (f < 3 && pull > 0.0f && con.locus[f] > 0.0f)   // on the way from the consonant to the vowel
                hz *= std::pow (con.locus[f] * scale / hz, pull);
            if (f == 0)
            {
                if (pull < 0.5f) hz = std::max (hz, f0 * 1.02f);          // the vowel opens on a high note
                // Wide and low: a narrow first formant is one loud band that every note of a chord feeds, a
                // nasal drone that a reverb then holds on to.
                bw = std::max ({ bw * kFirstWidth, hz * (0.26f + 0.12f * lowFirst), f0 * 0.4f });
            }
            else
            {
                hz = std::max (hz, below * 1.25f);       // the formants keep their order
                // (the upper three ring more with effort: the carrying ring of a trained voice)
                // All a third wider than the book has them: book values are one trained voice, measured;
                // narrow peaks on a group ring like a vocoder.
                bw = std::max ({ bw * (f >= 2 ? 1.75f - 0.7f * effort : 1.5f), f0 * 0.25f, f == 1 ? hz * 0.16f : 0.0f });
            }
            below = hz;
            out.hz[f] = hz;
            out.bw[f] = bw;
        }
    }

    /** How loud will this note be through this throat? A note is lifted by whichever of its
        harmonics meet the first two formants, so single notes would differ by 15 dB and more
        along the keyboard. Singers even that out without thinking; here it is worked out from
        the harmonics and most of it taken back. */
    static float evenGain (const Shape& s, float f0, float tiltHz, float roundHz) noexcept
    {
        const float q1 = s.hz[0] / s.bw[0], q2 = s.hz[1] / s.bw[1];
        float power = 0.0f;
        for (int h = 1; h <= 10; ++h)
        {
            const float hz = f0 * (float) h;
            if (hz > 5000.0f) break;
            const float x1 = hz / s.hz[0], x2 = hz / s.hz[1], t1 = hz / tiltHz, t2 = hz / roundHz;
            const float d1 = (1.0f - x1 * x1) * (1.0f - x1 * x1) + (x1 / q1) * (x1 / q1);
            const float d2 = (1.0f - x2 * x2) * (1.0f - x2 * x2) + (x2 / q2) * (x2 / q2);
            power += (h == 1 ? 0.45f : 1.0f) / ((float) (h * h) * (1.0f + t1 * t1) * (1.0f + t2 * t2) * d1 * d2);   // (the first harmonic of the pulse is weaker than a saw's)
        }
        return clampf (std::pow (std::max (power, 1.0e-6f), -0.5f * kEvenOut), 0.05f, 3.0f);
    }

    float sr = 48000.0f, seconds = 0.0f, lastLevel = 0.0f, letGo = 0.0f;
    int block = 0;
    Random rng;
    std::array<Singer, kMaxSingers> singers;
    float presenceLow[2] = { 0.0f, 0.0f }, humLow[2] = { 0.0f, 0.0f }, firstLow[2] = { 0.0f, 0.0f };
    SvfBandpass mouthNoise, topA, topB, breathBand, ringBand;
    float vowelAt = 0.0f, vowelSpeed = 0.0f, chestPhase = 0.0f, pitchSlow = 60.0f, normNow = 0.0f;
    float voiceGain = 1.0f, mouthGain = 1.0f, burstLevel = 0.0f, burstTarget = 0.0f, hissLevel = 0.0f;
};

} // namespace jousimies::dsp
