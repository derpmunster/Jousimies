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
      -> two THROATS per note (left and right, a little different in size):
          five formant resonators in series (Klatt's cascade). In series the
          formants get their levels and the body under the first formant by
          themselves, which a parallel bank does not give.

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
    float consonantStrength = 0.7f;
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
    { 0.028f, 0.5f, 0.12f, 0.9f, 3800.0f, 1.2f, 0.0f, 0.0f, 0.0f,   { 190, 1750, 2700 },  0.75f, 0.022f },  // D
    { 0.028f, 0.5f, 0.12f, 0.7f,  900.0f, 0.8f, 0.0f, 0.0f, 0.0f,   { 190,  850, 2200 },  0.8f, 0.02f  },   // B
    { 0.03f,  0.5f, 0.12f, 0.9f, 2000.0f, 2.0f, 0.0f, 0.0f, 0.0f,   { 190, 2100, 2350 },  0.7f, 0.028f },   // G
    { 0.006f, 0.0f, 0.0f, 1.5f, 4200.0f, 1.2f, 0.0f, 0.0f, 0.05f,  { 250, 1750, 2700 },  0.6f, 0.022f },   // T
    { 0.006f, 0.0f, 0.0f, 1.5f, 2100.0f, 2.2f, 0.0f, 0.0f, 0.06f,  { 250, 2100, 2350 },  0.6f, 0.028f },   // K
    { 0.006f, 0.0f, 0.0f, 1.1f,  900.0f, 0.8f, 0.0f, 0.0f, 0.045f, { 250,  850, 2200 },  0.6f, 0.02f  },   // P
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
            singers[(size_t) i].drift.prepare (controlRate, (0x9E3779B9u * (uint32_t) (index * kMaxSingers + i + 1)) | 1u, 1.1f + 0.35f * (float) i);
        hardReset();
    }

    void hardReset() noexcept
    {
        for (auto& t : throat) for (auto& f : t) f.reset();
        for (auto& s : singers) { s.tilt = 0.0f; s.onset = 0.0f; }
        breathLow[0] = breathLow[1] = presenceLow[0] = presenceLow[1] = 0.0f;
        mouthNoise.reset();
        mouthGain = 1.0f;
        lastLevel = 0.0f;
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
            }
            s.tuning   = rng.nextBipolar();                    // where this singer sits against the note
            s.vibRate  = 1.0f + rng.nextBipolar() * 0.14f;
            s.vibDepth = 0.6f + rng.nextUnipolar() * 0.8f;
            s.vibDelay = 0.7f + rng.nextUnipolar() * 0.9f;
            s.entry    = rng.nextUnipolar();                   // 0 = first in, 1 = last in
            s.scoop    = 0.3f + 0.7f * rng.nextUnipolar();
            s.level    = dbToGain (rng.nextBipolar() * 2.0f);
            s.open     = rng.nextBipolar();                    // each singer's folds a little different
            s.jitter   = 0.0f;
        }
        singers[0].entry = 0.0f;                               // someone always starts on time
        seconds = 0.0f;
        burstLevel = 0.0f;
    }

    /** Adds n (<= kControlBlock) samples into outL / outR.
        pitchNote: fractional MIDI note with bend but without choir vibrato (each singer has their own).
        level: the note's volume envelope now (the ramp from the last call is made here).
        vowelEnv: how far the note's own vowel envelope moves the vowel (already times its amount). */
    void render (const VoicesParams& p, float pitchNote, float level, float velocity01, float vowelEnv,
                 float gainL, float gainR, float* outL, float* outR, int n) noexcept
    {
        const float dt = (float) n / sr;
        seconds += dt;

        const int   count  = std::clamp (p.singers, 1, kMaxSingers);
        const float human  = clampf (p.human, 0.0f, 1.0f);
        const float effort = clampf (p.effort + (velocity01 - 0.7f) * 0.35f, 0.0f, 1.0f);
        const float breath = clampf (p.breath, 0.0f, 1.0f);
        const float f0     = midiNoteToHz (pitchNote);

        // ---- The consonant the note starts with ---------------------------------------
        const auto& con      = kConsonants[(size_t) std::clamp (p.consonant, 0, kNumConsonants - 1)];
        const float strength = p.consonant > 0 ? clampf (p.consonantStrength, 0.0f, 1.0f) : 0.0f;
        const float hold     = con.hold * (0.5f + 0.5f * strength);
        const float before   = seconds - dt, opened = seconds - hold;   // opened < 0: the mouth is still shut
        const bool  inHold   = strength > 0.0f && opened < 0.0f;
        const float pull     = strength > 0.0f ? con.pull * std::min (1.0f, strength * 1.6f) * (inHold ? 1.0f : std::exp (-opened / con.travel)) : 0.0f;
        // The voice: held back while the mouth is shut, and after T K P until the breath has passed.
        float voiceTarget = 1.0f, breathBoost = 0.0f, mouthTarget = 1.0f, hissNow = 0.0f;
        if (strength > 0.0f)
        {
            const float asp = con.aspiration * strength;
            if (inHold)                { voiceTarget = mix (1.0f, con.voiceInHold, strength); mouthTarget = mix (1.0f, con.holdGain, strength);
                                         breathBoost = con.breathInHold * strength; hissNow = con.hiss * strength; }
            else if (opened < asp)     { voiceTarget = clampf (opened / asp - 0.5f, 0.0f, 1.0f) * 2.0f; breathBoost = (1.0f - opened / asp) * strength; }
            // the burst: at the moment the mouth opens
            if (opened >= 0.0f && before - hold < 0.0f) burstLevel = con.burst * strength;
            mouthNoise.set (sr, con.noiseHz, con.noiseQ);
        }
        if (before <= 0.0f) { voiceGain = voiceTarget; mouthGain = mouthTarget; }   // a note starts where its consonant has it
        voiceGain += (voiceTarget - voiceGain) * (1.0f - std::exp (-dt / 0.006f));
        const float mouthStep = ((mouthTarget - mouthGain) * (1.0f - std::exp (-dt / 0.004f))) / (float) n;
        const float burstDecay = std::exp (-1.0f / (0.009f * sr));

        // ---- The folds ---------------------------------------------------------------
        // Effort: soft singing keeps the folds open for most of the cycle and closes them gently
        // (few overtones); pressed singing closes them fast and for longer.
        const float tiltHz = std::max (2.2f * f0, 650.0f * std::exp2 (effort * 4.3f));
        const float tiltA  = 1.0f - std::exp (-kTwoPi * std::min (tiltHz, sr * 0.45f) / sr);
        // A trained voice carries: more of what lies above 1 kHz than speech has, and more with effort.
        const float presence  = 0.8f + 3.2f * effort;
        const float presenceA = 1.0f - std::exp (-kTwoPi * 1000.0f / sr);

        // ---- The throats ------------------------------------------------------------
        const float t    = clampf (p.morph + vowelEnv, 0.0f, 1.0f);
        const float size = clampf (p.size, -1.0f, 1.0f);
        const float high = clampf ((pitchNote - 74.0f) / 24.0f, 0.0f, 1.0f);
        const float low  = clampf ((50.0f - pitchNote) / 14.0f, 0.0f, 1.0f);
        const float scale = std::exp2 (size * 0.2f + high * 0.16f - low * 0.1f);
        // Who sings: a man's throat is longer than a woman's (all formants lower), and his folds
        // close for longer and leak less air. By key, the voices change along the keyboard.
        const auto gender = (VoiceGender) std::clamp (p.gender, 0, (int) VoiceGender::count - 1);
        float womanly[2];   // per throat: 0 a man, 1 a woman
        if (gender == VoiceGender::male)        womanly[0] = womanly[1] = 0.0f;
        else if (gender == VoiceGender::female) womanly[0] = womanly[1] = 1.0f;
        else if (gender == VoiceGender::mixed)  { womanly[0] = 0.0f; womanly[1] = 1.0f; }
        else
        {
            womanly[0] = clampf ((pitchNote - 52.0f) / 16.0f, 0.0f, 1.0f);
            womanly[1] = std::min (1.0f, womanly[0] + 0.2f);
        }
        const bool fixedGender = gender != VoiceGender::byKey;
        for (int w = 0; w < 2; ++w)
        {
            const float registerNow = clampf (womanly[w] + size * 0.5f, 0.0f, 1.0f);
            const float throatScale = scale * (w == 0 ? 0.985f : 1.02f) * (fixedGender ? std::exp2 ((womanly[w] - 0.5f) * 0.16f) : 1.0f);
            tune (w, p, t, registerNow, throatScale, f0, tiltHz, effort, con, pull);
        }
        const bool apart = gender == VoiceGender::mixed;   // men to one throat, women to the other

        float pan[kMaxSingers][2];
        float inc[kMaxSingers], openQ[kMaxSingers], invOpen[kMaxSingers], amp[kMaxSingers];
        const float vibFade = 0.4f;
        for (int i = 0; i < count; ++i)
        {
            auto& s = singers[(size_t) i];
            const float drift = s.drift.next();
            s.jitter += (rng.nextBipolar() - s.jitter) * 0.35f;

            s.vibPhase += p.vibratoRateHz * s.vibRate * (1.0f + 0.05f * drift) * dt;
            if (s.vibPhase >= 1.0f) s.vibPhase -= 1.0f;
            const float fadeIn  = clampf ((seconds - p.vibratoDelay * s.vibDelay) / vibFade, 0.0f, 1.0f);
            const float vibrato = std::sin (kTwoPi * s.vibPhase) * p.vibratoCents * s.vibDepth * fadeIn * fadeIn;

            const float entryAt = s.entry * human * 0.055f;
            const float since   = seconds - entryAt;
            const float cents   = (count > 1 ? s.tuning * human * 11.0f : 0.0f)
                                + drift * (3.0f + human * 9.0f)
                                + s.jitter * (1.5f + human * 3.0f)
                                + vibrato
                                - s.scoop * human * 45.0f * std::exp (-std::max (0.0f, since) / 0.06f);
            inc[i]   = std::min (0.45f, f0 * std::exp2 (cents * (1.0f / 1200.0f)) / sr);
            const float where = count > 1 ? (apart ? (float) (i & 1) : (float) i / (float) (count - 1)) : 0.5f;
            const float woman = womanly[0] + (womanly[1] - womanly[0]) * where;
            openQ[i] = clampf (0.78f - 0.36f * effort + 0.1f * woman + 0.04f * s.open, 0.4f, 0.92f);
            invOpen[i] = 1.0f / openQ[i];

            const float onsetTarget = since >= 0.0f ? 1.0f : 0.0f;
            s.onset += (onsetTarget - s.onset) * (1.0f - std::exp (-dt / 0.012f));
            amp[i] = s.level * s.onset * voiceGain * (1.0f + 0.05f * s.jitter);

            // Where the singer stands: spread over the two throats.
            const float angle = where * kPi * 0.5f;
            pan[i][0] = std::cos (angle);
            pan[i][1] = std::sin (angle);
        }

        // More voices do not make the note louder, and neither does a higher note (more pulses a second).
        const float norm = kLevel / std::sqrt ((float) count) * std::pow (std::max (40.0f, f0) * (1.0f / 220.0f), -0.45f);
        const float breathNow  = breath * (0.045f + 0.1f * (1.0f - effort)) * (0.75f + 0.6f * 0.5f * (womanly[0] + womanly[1])) * (1.0f + 2.5f * std::exp (-seconds / 0.09f)) + 0.5f * breathBoost;
        const float breathLowA = 1.0f - std::exp (-kTwoPi * 900.0f / sr);

        float lev = lastLevel;
        const float levStep = (level - lastLevel) / (float) n;
        lastLevel = level;

        for (int k = 0; k < n; ++k)
        {
            lev += levStep;
            float in0 = 0.0f, in1 = 0.0f, flow0 = 0.0f;
            for (int i = 0; i < count; ++i)
            {
                auto& s = singers[(size_t) i];
                const float oq = openQ[i], d = inc[i];
                // The flow through the folds over one cycle is x^2 - x^3 while they are open; what
                // leaves the mouth is its slope: it rises, falls, and snaps shut. The snap is the
                // one step in the wave, and it is band-limited like a saw's.
                float y = 0.0f;
                if (s.phase < oq)
                {
                    const float x = s.phase * invOpen[i];
                    y = x * (2.0f - 3.0f * x);
                    if (i == 0) flow0 = 6.75f * x * x * (1.0f - x);
                }
                float after = s.phase - oq;
                if (after < 0.0f) after += 1.0f;
                y += 0.5f * polyBlep (after, d);
                s.phase += d;
                if (s.phase >= 1.0f) s.phase -= 1.0f;

                s.tilt += tiltA * (y - s.tilt);
                const float v = s.tilt * amp[i];
                in0 += v * pan[i][0];
                in1 += v * pan[i][1];
            }

            // Breath: through the same throats, in step with the first singer's folds.
            const float gate = (0.3f + 0.7f * flow0) * breathNow * std::sqrt ((float) count);
            const float n0 = rng.nextBipolar(), n1 = rng.nextBipolar();
            breathLow[0] += breathLowA * (n0 - breathLow[0]);
            breathLow[1] += breathLowA * (n1 - breathLow[1]);
            in0 += (n0 - breathLow[0]) * gate;
            in1 += (n1 - breathLow[1]) * gate;

            presenceLow[0] += presenceA * (in0 - presenceLow[0]);
            presenceLow[1] += presenceA * (in1 - presenceLow[1]);
            in0 += presence * (in0 - presenceLow[0]);
            in1 += presence * (in1 - presenceLow[1]);

            float a = in0 * lev * norm + 1.0e-18f, b = in1 * lev * norm + 1.0e-18f;
            for (int f = 0; f < 5; ++f)
            {
                a = throat[0][(size_t) f].process (a);
                b = throat[1][(size_t) f].process (b);
            }
            // The mouth: nearly shut during a consonant's hold; its burst and hiss do not pass the throat.
            mouthGain += mouthStep;
            burstLevel *= burstDecay;
            const float outside = mouthNoise.process (n0 + n1) * (burstLevel + hissNow * 0.25f) * lev * kLevel * 1.5f;
            a = a * throatGain[0] * mouthGain + outside;
            b = b * throatGain[1] * mouthGain + outside;
            outL[k] += (a * 0.88f + b * 0.3f) * gainL;
            outR[k] += (b * 0.88f + a * 0.3f) * gainR;
        }
    }

    // The level of the engine against the string engine (set by measurement, RenderTests).
    static constexpr float kLevel = 0.5f;
    // The first formant is wider than a single throat's: it evens the level from note to note,
    // as a group of singers with different throats does.
    static constexpr float kFirstWidth = 1.6f;
    static constexpr float kEvenOut = 0.9f;
    // What is left between the vowels after that, measured with chords in four registers: every
    // vowel sits about 1.5 dB above the string engine, like the classic choir.
    static constexpr float kVowelTrimDb[kNumVowels] = { 1.4f, 4.3f, 5.1f, 3.8f, 4.3f, 1.4f, 4.1f, 4.9f, 2.4f, 5.0f };

private:
    struct Singer
    {
        AnalogDrift drift;
        float phase = 0.0f, tilt = 0.0f, vibPhase = 0.0f, jitter = 0.0f, onset = 0.0f;
        float tuning = 0.0f, vibRate = 1.0f, vibDepth = 1.0f, vibDelay = 1.0f, entry = 0.0f, scoop = 0.0f, level = 1.0f, open = 0.0f;
    };

    static float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }

    /** Tunes one throat: the vowel between A and B, the voice between tenor and alto, scaled. */
    void tune (int which, const VoicesParams& p, float t, float registerNow, float scale, float f0, float tiltHz,
               float effort, const ConsonantShape& con, float pull) noexcept
    {
        const int a = std::clamp ((int) p.vowelA, 0, kNumVowels - 1), b = std::clamp ((int) p.vowelB, 0, kNumVowels - 1);
        const auto& ta = FormantTables::tenor[a]; const auto& tb = FormantTables::tenor[b];
        const auto& aa = FormantTables::alto [a]; const auto& ab = FormantTables::alto [b];
        float below = 0.0f, peak = 1.0f, firstHz = 500.0f, secondHz = 1500.0f, secondPeak = 10.0f;
        for (int f = 0; f < 5; ++f)
        {
            // (formants move along a straight line here, not in log frequency: between two close
            // vowels it is the same, and it saves ten logarithms per note and block)
            float hz = mix (mix (ta.freq[f], tb.freq[f], t), mix (aa.freq[f], ab.freq[f], t), registerNow) * scale;
            float bw = mix (mix (ta.bw[f],   tb.bw[f],   t), mix (aa.bw[f],   ab.bw[f],   t), registerNow);
            if (f < 3 && pull > 0.0f && con.locus[f] > 0.0f)   // on the way from the consonant to the vowel
                hz *= std::pow (con.locus[f] * scale / hz, pull);
            if (f == 0)
            {
                if (pull < 0.5f) hz = std::max (hz, f0 * 1.02f);          // the vowel opens on a high note
                bw = std::max ({ bw * kFirstWidth, hz * 0.14f, f0 * 0.4f });   // wide enough to hold a harmonic
                peak = hz / bw;
                firstHz = hz;
            }
            else
            {
                hz = std::max (hz, below * 1.25f);       // the formants keep their order
                // (the upper three ring more with effort: the carrying ring of a trained voice)
                bw = std::max (bw * (f >= 2 ? 1.35f - 0.55f * effort : 1.15f), f0 * 0.25f);
                if (f == 1) { secondHz = hz; secondPeak = hz / bw; }
            }
            below = hz;
            throat[(size_t) which][(size_t) f].set (sr, hz, bw);
        }
        // How loud will this note be through this throat? A note is lifted by whichever of its
        // harmonics meet the first two formants, so single notes would differ by 15 dB and more
        // along the keyboard. Singers even that out without thinking; here it is worked out from
        // the harmonics and most of it taken back.
        float power = 0.0f;
        for (int h = 1; h <= 10; ++h)
        {
            const float hz = f0 * (float) h;
            if (hz > 5000.0f) break;
            const float x1 = hz / firstHz, x2 = hz / secondHz, t1 = hz / tiltHz;
            const float d1 = (1.0f - x1 * x1) * (1.0f - x1 * x1) + (x1 / peak) * (x1 / peak);
            const float d2 = (1.0f - x2 * x2) * (1.0f - x2 * x2) + (x2 / secondPeak) * (x2 / secondPeak);
            power += (h == 1 ? 0.45f : 1.0f) / ((float) (h * h) * (1.0f + t1 * t1) * d1 * d2);   // (the first harmonic of the pulse is weaker than a saw's)
        }
        throatGain[which] = clampf (std::pow (std::max (power, 1.0e-6f), -0.5f * kEvenOut), 0.05f, 3.0f)
                          * dbToGain (mix (kVowelTrimDb[a], kVowelTrimDb[b], t));
    }

    float sr = 48000.0f, seconds = 0.0f, lastLevel = 0.0f;
    Random rng;
    std::array<Singer, kMaxSingers> singers;
    std::array<std::array<FormantResonator, 5>, 2> throat;
    float throatGain[2] = { 1.0f, 1.0f };
    float breathLow[2] = { 0.0f, 0.0f }, presenceLow[2] = { 0.0f, 0.0f };
    SvfBandpass mouthNoise;
    float voiceGain = 1.0f, mouthGain = 1.0f, burstLevel = 0.0f;
};

} // namespace jousimies::dsp
