/*
  ==============================================================================
    Jousimies - EngineA.h

    ENGINE A: virtual analog subtractive string body (one voice of DSP).

      2x PolyBLEP saw, detuned +/- N cents
      1x PolyBLEP sub square, -1 octave
      Per-voice analog drift (independent random walks, see AnalogDrift.h)
      24 dB/oct ladder lowpass with its own ADSR
      Analog-style amp ADSR

    This class knows nothing about MIDI, MPE or hosts. It is told a pitch (in
    fractional MIDI notes), a cutoff offset and output gains every control
    block by PerNoteVoice, which owns the per-note expression state.
  ==============================================================================
*/
#pragma once

#include "AnalogDrift.h"
#include "Envelope.h"
#include "LadderFilter.h"

namespace jousimies::dsp
{

/** Snapshot of the (already smoothed) global parameters for Engine A. */
struct EngineAParams
{
    float sawLevel           = 1.0f;    // 0..1
    float subLevel           = 0.35f;   // 0..1
    float detuneCents        = 6.0f;    // each saw is offset by +/- this amount
    float driftAmount        = 0.5f;    // 0..1 -> up to +/- 4 cents of random walk
    float cutoffHz           = 3500.0f;
    float resonance          = 0.1f;    // 0..1 of self-oscillation (UI limits to 0..0.2)
    float keyTrack           = 0.5f;    // 0..1
    float filterEnvOctaves   = 2.0f;    // filter envelope depth
    float velocityToCutoff   = 1.0f;    // octaves at full velocity (scaled by velocitySens)
    float velocitySens       = 0.5f;    // 0..1

    float ampAttack = 0.25f, ampDecay = 0.3f, ampSustain = 0.8f, ampRelease = 1.0f;
    float filtAttack = 0.4f, filtDecay = 0.8f, filtSustain = 0.5f, filtRelease = 1.2f;
};

/** Per-voice, per-control-block modulation computed by PerNoteVoice. */
struct VoiceModulation
{
    float pitchNote      = 60.0f;  // fractional MIDI note incl. per-note bend + vibrato
    float cutoffOctaves  = 0.0f;   // per-note offset (pressure, timbre, ...)
    float gainL          = 1.0f;
    float gainR          = 1.0f;
};

//==============================================================================
class PolyBlepSaw
{
public:
    void  setPhase (float p) noexcept     { phase = p; }
    void  setIncrement (float i) noexcept { inc = i; }

    float process() noexcept
    {
        const float y = 2.0f * phase - 1.0f - polyBlep (phase, inc);
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        return y;
    }

private:
    float phase = 0.0f, inc = 0.0f;
};

class PolyBlepSquare
{
public:
    void  setPhase (float p) noexcept     { phase = p; }
    void  setIncrement (float i) noexcept { inc = i; }

    float process() noexcept
    {
        float y = phase < 0.5f ? 1.0f : -1.0f;
        y += polyBlep (phase, inc);
        float t2 = phase + 0.5f;
        if (t2 >= 1.0f) t2 -= 1.0f;
        y -= polyBlep (t2, inc);
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        return y;
    }

private:
    float phase = 0.0f, inc = 0.0f;
};

//==============================================================================
class EngineAVoice
{
public:
    void prepare (float sampleRate, int voiceIndex) noexcept
    {
        sr = sampleRate;
        const float controlRate = sr / (float) kControlBlock;
        const uint32_t base = 0xA511E9B3u * (uint32_t) (voiceIndex + 1);

        driftCommon.prepare (controlRate, base ^ 0x1234567u, 3.0f);
        driftSaw1  .prepare (controlRate, base ^ 0x2468ACEu, 1.7f);
        driftSaw2  .prepare (controlRate, base ^ 0x369CF03u, 1.9f);
        driftSub   .prepare (controlRate, base ^ 0x48D159Eu, 2.3f);

        rng.setSeed (base ^ 0xDEADBEEFu);
        // "Voice card" tolerance: every voice's filter sits slightly differently.
        cutoffTolerance = rng.nextBipolar() * 0.08f;   // +/- 0.08 octave

        filter.prepare (sr);
        ampEnv.prepare (sr);
        filtEnv.prepare (sr);
        ampEnv.reset();
        filtEnv.reset();
    }

    void startNote (float vel) noexcept
    {
        velocity = vel;

        if (! ampEnv.isActive())
        {
            // Free-running oscillators: random start phase, like real VCOs.
            saw1.setPhase (rng.nextUnipolar());
            saw2.setPhase (rng.nextUnipolar());
            sub .setPhase (rng.nextUnipolar());
            filter.reset();
            driftCommon.randomiseStart();
            driftSaw1.randomiseStart();
            driftSaw2.randomiseStart();
            driftSub.randomiseStart();
        }

        ampEnv.noteOn();
        filtEnv.noteOn();
    }

    void releaseNote (float releaseScale) noexcept
    {
        ampEnv.noteOff (releaseScale);
        filtEnv.noteOff (releaseScale);
    }

    void kill() noexcept         { ampEnv.kill(); }
    void hardReset() noexcept    { ampEnv.reset(); filtEnv.reset(); filter.reset(); }

    bool  isActive() const noexcept     { return ampEnv.isActive(); }
    bool  isReleasing() const noexcept  { return ampEnv.isReleasing(); }
    bool  isKilled() const noexcept     { return ampEnv.getStage() == AdsrEnvelope::Stage::fastKill; }
    float getLevel() const noexcept     { return ampEnv.getLevel(); }

    /** Last computed oscillator frequency of saw 1 (Hz) - used by the tests. */
    float getDebugFrequency() const noexcept { return debugFreq; }

    /** Adds n (<= kControlBlock) samples of this voice into outL / outR (the
        filtered string body). If choirL / choirR are not null, the unfiltered
        oscillator mix (same envelope and pan) is also added there: that is the
        bright source the formant choir needs. */
    void render (const EngineAParams& p, const VoiceModulation& m, float* outL, float* outR,
                 float* choirL, float* choirR, int n) noexcept
    {
        ampEnv.setParameters  (p.ampAttack,  p.ampDecay,  p.ampSustain,  p.ampRelease);
        filtEnv.setParameters (p.filtAttack, p.filtDecay, p.filtSustain, p.filtRelease);

        // ---- Pitch (control rate) -------------------------------------------------
        const float driftCents = 4.0f * clampf (p.driftAmount, 0.0f, 1.0f);
        const float dc = driftCommon.next();
        const float cents1 = -p.detuneCents + driftCents * (0.75f * dc + 0.25f * driftSaw1.next());
        const float cents2 =  p.detuneCents + driftCents * (0.75f * dc + 0.25f * driftSaw2.next());
        const float centsS =                  driftCents * (0.75f * dc + 0.25f * driftSub.next());

        const float f1 = midiNoteToHz (m.pitchNote + cents1 * 0.01f);
        const float f2 = midiNoteToHz (m.pitchNote + cents2 * 0.01f);
        const float fs = midiNoteToHz (m.pitchNote - 12.0f + centsS * 0.01f);
        debugFreq = f1;

        const float maxInc = 0.45f;
        saw1.setIncrement (std::min (maxInc, f1 / sr));
        saw2.setIncrement (std::min (maxInc, f2 / sr));
        sub .setIncrement (std::min (maxInc, fs / sr));

        // ---- Filter (control rate, interpolated per sample) -----------------------
        const float fenv = filtEnv.getLevel();
        const float octaves = p.keyTrack * (m.pitchNote - 60.0f) / 12.0f
                            + fenv * p.filterEnvOctaves
                            + velocity * p.velocityToCutoff * p.velocitySens
                            + m.cutoffOctaves
                            + cutoffTolerance;
        filter.setBlockTarget (p.cutoffHz * std::exp2 (octaves), p.resonance, n);

        // ---- Audio rate -----------------------------------------------------------
        const float sawGain = p.sawLevel;
        const float subGain = p.subLevel;

        for (int i = 0; i < n; ++i)
        {
            filtEnv.process();
            const float env = ampEnv.process();

            const float saws = saw1.process() + saw2.process();
            float x = saws * sawGain + sub.process() * subGain;
            x *= 0.3f;                              // keep the ladder's tanh in its soft region
            const float y = filter.process (x) * 1.6f * env;

            outL[i] += y * m.gainL;
            outR[i] += y * m.gainR;

            if (choirL != nullptr)
            {
                const float c = saws * 0.5f * env;  // saws only: the sub muddies the vowels
                choirL[i] += c * m.gainL;
                choirR[i] += c * m.gainR;
            }
        }
    }

private:
    float sr = 48000.0f;
    float velocity = 1.0f;
    float cutoffTolerance = 0.0f;
    float debugFreq = 0.0f;

    PolyBlepSaw saw1, saw2;
    PolyBlepSquare sub;
    AnalogDrift driftCommon, driftSaw1, driftSaw2, driftSub;
    LadderFilter filter;
    AdsrEnvelope ampEnv, filtEnv;
    Random rng;
};

} // namespace jousimies::dsp
