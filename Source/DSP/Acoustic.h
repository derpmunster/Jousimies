/*
  ==============================================================================
    Jousimies - Acoustic.h

    THE ACOUSTIC ENGINE: bowed strings as players on wooden instruments.

    The string machine (EngineA.h) is saws through a filter and an ensemble
    effect. This engine is built like a string section:

      every note = a small group of PLAYERS, each with
          a bowed string: the sawtooth-like pull of the string on the bridge,
          rounded off by the pressure of the bow, thinned by where the bow
          sits on the string, with the rosin's noise on top,
          their own tuning, slow drift, vibrato (speed, depth and the moment
          it starts), a slightly early or late entry, and their own moments
          to turn the bow on a long note,
      -> the BODIES: one left and one right box per instrument family
          (basses, cellos, violas, violins). A body does not follow the note.
          Its resonances stay where they are, so every note lights up another
          part of it, and a vibrato moves every overtone up and down its
          peaks: each overtone gets a tremolo of its own. That is most of what
          tells the ear "a real string" from "a sawtooth".
      -> a STAGE: a few early reflections, not a reverb.

    It is a model of the signal, not of the friction between bow and string:
    cheaper, easier to control, and in a section the difference is small.

    No samples, no recorded impulse responses: waves, noise and resonators.
  ==============================================================================
*/
#pragma once

#include "AnalogDrift.h"
#include "Formant.h"
#include <array>
#include <complex>
#include <vector>

namespace jousimies::dsp
{

/** Which instruments play. orchestra: basses at the bottom of the keyboard, then cellos, violas
    and violins. New entries only ever go at the end: presets and automation store the index. */
enum class AcousticInstrument : int { orchestra = 0, violins, violas, cellos, basses, count };
inline constexpr const char* kAcousticInstrumentNames[] = { "Orchestra (by key)", "Violins", "Violas", "Cellos", "Basses" };

/** What every note of the Acoustic engine is told, once per control block. */
struct AcousticParams
{
    int   players     = 4;      // 1..6 per note
    int   quality     = 1;      // 0 eco (three players at most), 1 normal (four), 2 high (six)
    float bow         = 0.55f;  // the pressure of the bow: 0 airy .. 1 hard
    float position    = 0.5f;   // where the bow sits: 0 over the fingerboard .. 0.5 natural .. 1 at the bridge
    float vibrato     = 0.5f;   // 0 none .. 0.5 as a section plays .. 1 wide
    float human       = 0.5f;   // 0 all players as one .. 0.5 a good section .. 1 a loose one
    float rosin       = 0.5f;   // the noise of the bow
    int   instrument  = 0;      // AcousticInstrument
    float vibratoRate = 1.0f;   // the Vibrato Rate knob against its usual 5 Hz
    float spread      = 0.3f;   // the Stereo Spread knob: how far apart the players sit
    float size        = 0.0f;   // the size of the boxes (AcousticBodies), -1 smaller .. +1 larger: the players know their instruments
};

/** One stereo bus per instrument family for one control block: the players of a note write
    into the bus of their instrument, and AcousticBodies puts each bus through its boxes. */
struct AcousticBus
{
    static constexpr int kFamilies = 4;   // 0 basses, 1 cellos, 2 violas, 3 violins

    void begin() noexcept { for (auto& u : used) u = false; }

    /** Clears a family's bus the first time a note asks for it in a block. */
    void open (int family) noexcept
    {
        if (used[family]) return;
        std::fill (l[family], l[family] + kControlBlock, 0.0f);
        std::fill (r[family], r[family] + kControlBlock, 0.0f);
        used[family] = true;
    }

    float l[kFamilies][kControlBlock], r[kFamilies][kControlBlock];
    bool  used[kFamilies] = { false, false, false, false };
};

//==============================================================================
/** The wooden bodies: for each family a left and a right box, a few per cent apart, so that the
    players on the two sides of the stage do not ring in the same places.

    A box is a steep low cut under its air resonance (below it a box gives out little sound: the
    lowest notes of every string instrument are mostly overtones, which is their woody tone),
    thirteen resonances (the air inside, the wood, and the many small ones above them), a wide
    dip where a good instrument holds back (the "nasal" range), the wide bridge hill above it
    (the singing range), and a steep fall over the top. The violin's figures are published ones (air 270-290 Hz, wood 430-480 and 510-580 Hz,
    hill 2-3 kHz); the larger instruments are set lower by ear and by the pitch of their wolf
    notes (cello between E and F sharp, bass near G sharp).

    The boxes are the same for every note, so their cost does not grow with the notes played,
    and a family nobody plays costs nothing. */
class AcousticBodies
{
public:
    static constexpr int kFamilies = AcousticBus::kFamilies;
    static constexpr int kPeaks    = 13;
    static constexpr int kSections = kPeaks + 7;   // two low cuts, the peaks, dip, hill, the mute, two cuts over the top

    enum class Kind { highpass, lowpass, bell, highShelf };
    struct Section { Kind kind; float hz, gainDb, q; };

    /** The filters of one box. side: 0 left, 1 right. size: -1 smaller .. +1 larger instruments.
        mute: 0..1, the mute on the bridge (the hill sinks and moves down, the top goes dull). */
    static std::array<Section, kSections> design (int family, int side, float size, float mute) noexcept
    {
        const auto& t = kBoxes[(size_t) std::clamp (family, 0, kFamilies - 1)];
        const float m = clampf (mute, 0.0f, 1.0f);
        const float scale = std::exp2 (-clampf (size, -1.0f, 1.0f) * 0.263f) * (side == 0 ? 0.985f : 1.017f);
        std::array<Section, kSections> out;
        size_t k = 0;
        out[k++] = { Kind::highpass, t.lowCutHz * scale, 0.0f, 0.75f };
        out[k++] = { Kind::highpass, t.lowCutHz * scale, 0.0f, 0.75f };
        for (int i = 0; i < kPeaks; ++i)
        {
            const auto& pk = t.peaks[i];
            // (no two boxes are built alike: every resonance a little off its book value)
            const float own   = 1.0f + 0.012f * kOwn[(size_t) ((i * 2 + side * 5 + family * 3) % 16)];
            const float muted = pk.hz > t.muteHz ? 1.0f - 0.6f * m : 1.0f;
            out[k++] = { Kind::bell, pk.hz * scale * own, pk.gainDb * muted, pk.q };
        }
        out[k++] = { Kind::bell,      t.dip.hz * scale,                      t.dip.gainDb,             t.dip.q };
        out[k++] = { Kind::bell,      t.hill.hz * scale * (1.0f - 0.3f * m), t.hill.gainDb - 8.0f * m, t.hill.q };
        // (the top of a box does not reach the listener as its middle does: it leaves the instrument
        // in narrow beams. Measured against long-term spectra of sections, the boxes alone were some
        // 5 dB too bright between 2 and 4 kHz; the mute then takes much more.)
        out[k++] = { Kind::highShelf, t.muteHz * scale,                      -3.5f - 9.0f * m,         0.7f };
        out[k++] = { Kind::lowpass,   t.topHz * scale,                       0.0f,                     0.75f };
        out[k++] = { Kind::lowpass,   t.top2Hz * scale,                      0.0f,                     0.7f };
        return out;
    }

    /** What a box does at one frequency, in dB (for the picture in the window and for the tests). */
    static float responseDb (int family, int side, float size, float mute, float hz) noexcept
    {
        float db = 0.0f;
        for (const auto& sec : design (family, side, size, mute))
        {
            const float A = std::pow (10.0f, sec.gainDb / 40.0f), k = 1.0f / sec.q;
            float w = hz / sec.hz;
            if (sec.kind == Kind::highShelf) w /= std::sqrt (A);
            const std::complex<float> s (0.0f, w);
            const float kk = sec.kind == Kind::bell ? 1.0f / (sec.q * A) : k;
            const std::complex<float> den = s * s + kk * s + 1.0f, bp = s / den, lp = 1.0f / den;
            std::complex<float> h (1.0f, 0.0f);
            switch (sec.kind)
            {
                case Kind::highpass:  h = s * s / den; break;
                case Kind::lowpass:   h = lp; break;
                case Kind::bell:      h = 1.0f + kk * (A * A - 1.0f) * bp; break;
                case Kind::highShelf: h = A * A + k * (1.0f - A) * A * bp + (1.0f - A * A) * lp; break;
            }
            db += 20.0f * std::log10 (std::max (1.0e-6f, std::abs (h)));
        }
        return db;
    }

    //==============================================================================
    /** How loud each box makes each note. A box lifts a note that sits on one of its resonances
        by several dB over its neighbours; the players even most of that out (AcousticNote::render). */
    struct NoteLevels
    {
        static constexpr int kPerSemitone = 4, kLowNote = 12, kHighNote = 108;
        static constexpr int kSize = (kHighNote - kLowNote) * kPerSemitone + 1;

        float db[kFamilies][kSize];      // what the box does to the level of a bowed note at that pitch (both sides together)
        float mean[kFamilies];           // the average over the instrument's own notes

        float dbFor (int family, float pitch) const noexcept
        {
            const float x = clampf ((pitch - (float) kLowNote) * (float) kPerSemitone, 0.0f, (float) (kSize - 1) - 0.001f);
            const int   i = (int) x;
            return db[family][i] + (db[family][i + 1] - db[family][i]) * (x - (float) i);
        }

        /** The gain that brings a note to the common level: all of what the box does on average,
            and kEvenOut of what it does to this note more or less than to the others. */
        float gainFor (int family, float pitch) const noexcept
        {
            const float own = dbFor (family, pitch) - mean[family];
            return std::exp2 (-(mean[family] + kEvenOut * own) * 0.16609640f);     // (dB to gain: 2^(dB / 6.02))
        }
    };
    static constexpr float kEvenOut = 0.7f;

    /** Worked out once, the first time it is asked for (prepare asks, so never while playing). */
    static const NoteLevels& noteLevels() noexcept { static const NoteLevels table = makeNoteLevels(); return table; }

    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        tailBlocks = (int) (0.7f * sr / (float) kControlBlock);   // a box rings on for a third of a second at most
        lastSize = lastMute = 1.0e9f;
        (void) noteLevels();
        reset();
    }

    void reset() noexcept
    {
        for (auto& family : state) for (auto& side : family) for (auto& s : side) s = {};
        for (auto& t : tail) t = 0;
    }

    /** Puts every family's bus through its two boxes and adds the result into outL / outR. */
    void process (AcousticBus& bus, float size, float mute, float* outL, float* outR, int n) noexcept
    {
        if (std::abs (size - lastSize) > 1.0e-5f || std::abs (mute - lastMute) > 1.0e-5f)
        {
            lastSize = size; lastMute = mute;
            for (auto& d : dirty) d = true;
        }

        for (int f = 0; f < kFamilies; ++f)
        {
            if (bus.used[f]) tail[f] = tailBlocks;
            else if (tail[f] > 0)
            {
                // nobody plays this instrument any more: let the boxes ring out, then they rest
                if (--tail[f] == 0) { for (auto& side : state[f]) for (auto& s : side) s = {}; continue; }
                std::fill (bus.l[f], bus.l[f] + n, 0.0f);
                std::fill (bus.r[f], bus.r[f] + n, 0.0f);
            }
            else continue;

            if (dirty[f]) { tune (f); dirty[f] = false; }

            for (int side = 0; side < 2; ++side)
            {
                float* x = side == 0 ? bus.l[f] : bus.r[f];
                for (int k = 0; k < kSections; ++k)
                {
                    const auto& c = coeff[f][side][k];
                    if (! c.on) continue;
                    auto& st = state[f][side][k];
                    float z1 = st.z1, z2 = st.z2;
                    for (int j = 0; j < n; ++j)
                    {
                        const float v3 = x[j] - z2, v1 = c.a1 * z1 + c.a2 * v3, v2 = z2 + c.a2 * z1 + c.a3 * v3;
                        z1 = 2.0f * v1 - z1;
                        z2 = 2.0f * v2 - z2;
                        x[j] = c.m0 * x[j] + c.m1 * v1 + c.m2 * v2;
                    }
                    // (a box that rings out must end at nothing: numbers too small to hear cost a lot to add up)
                    st.z1 = std::abs (z1) < 1.0e-15f ? 0.0f : z1;
                    st.z2 = std::abs (z2) < 1.0e-15f ? 0.0f : z2;
                }
                float* out = side == 0 ? outL : outR;
                for (int j = 0; j < n; ++j) out[j] += x[j];
            }
        }
    }

private:
    struct Peak { float hz, gainDb, q; };
    struct Box
    {
        float lowCutHz;          // three quarters of the air resonance, twice over (24 dB per octave)
        Peak  peaks[kPeaks];
        Peak  dip, hill;
        float muteHz, topHz, top2Hz;
    };

    static constexpr Box kBoxes[kFamilies] = {
        // basses: the air near 60 Hz, the wood near 104 and 122 Hz (the wolf sits near G sharp)
        { 46.0f,
          { { 61.0f, 7.0f, 9.0f }, { 82.0f, 2.0f, 11.0f }, { 104.0f, 8.0f, 13.0f }, { 122.0f, 7.0f, 13.0f }, { 165.0f, 4.5f, 9.0f },
            { 212.0f, 4.5f, 9.0f }, { 272.0f, 4.0f, 8.0f }, { 350.0f, 4.0f, 8.0f }, { 455.0f, 4.0f, 8.0f }, { 590.0f, 3.5f, 8.0f },
            { 950.0f, 3.5f, 7.0f }, { 1250.0f, 3.0f, 7.0f }, { 1700.0f, 2.5f, 6.0f } },
          { 310.0f, -3.0f, 0.9f }, { 780.0f, 3.0f, 1.1f }, 640.0f, 2500.0f, 4200.0f },
        // cellos: the air near 100 Hz, the wood at 170 and 196 Hz (the wolf sits between E and F sharp)
        { 75.0f,
          { { 100.0f, 8.0f, 11.0f }, { 138.0f, 2.5f, 13.0f }, { 170.0f, 9.0f, 15.0f }, { 196.0f, 9.0f, 15.0f }, { 262.0f, 5.0f, 10.0f },
            { 335.0f, 5.0f, 10.0f }, { 430.0f, 4.0f, 9.0f }, { 560.0f, 4.0f, 8.0f }, { 720.0f, 4.0f, 8.0f }, { 930.0f, 4.0f, 8.0f },
            { 1400.0f, 4.0f, 8.0f }, { 1800.0f, 3.0f, 7.0f }, { 2400.0f, 3.0f, 6.0f } },
          { 480.0f, -3.0f, 0.9f }, { 1200.0f, 3.5f, 1.1f }, 950.0f, 3400.0f, 5500.0f },
        // violas: a body that is small for its tuning, which gives the veiled tone
        { 171.0f,
          { { 228.0f, 8.0f, 13.0f }, { 332.0f, 3.0f, 15.0f }, { 376.0f, 8.0f, 16.0f }, { 449.0f, 9.0f, 16.0f }, { 570.0f, 5.0f, 10.0f },
            { 730.0f, 5.0f, 10.0f }, { 960.0f, 5.0f, 9.0f }, { 1240.0f, 4.0f, 8.0f }, { 1530.0f, 4.0f, 8.0f }, { 1900.0f, 4.0f, 8.0f },
            { 2350.0f, 4.0f, 8.0f }, { 2850.0f, 3.0f, 7.0f }, { 3500.0f, 3.0f, 6.0f } },
          { 850.0f, -2.5f, 0.9f }, { 2100.0f, 3.0f, 1.2f }, 1500.0f, 4500.0f, 7000.0f },
        // violins: air 278 Hz, wood 458 and 548 Hz, bridge hill at 2.5 kHz, a steep fall over 5 kHz
        { 208.0f,
          { { 278.0f, 9.0f, 14.0f }, { 405.0f, 3.0f, 16.0f }, { 458.0f, 9.0f, 18.0f }, { 548.0f, 10.0f, 18.0f }, { 690.0f, 5.0f, 10.0f },
            { 880.0f, 5.0f, 10.0f }, { 1150.0f, 4.0f, 9.0f }, { 1480.0f, 4.0f, 8.0f }, { 1820.0f, 5.0f, 8.0f }, { 2250.0f, 4.0f, 8.0f },
            { 2800.0f, 5.0f, 8.0f }, { 3350.0f, 4.0f, 7.0f }, { 4100.0f, 3.0f, 6.0f } },
          { 1000.0f, -4.0f, 0.9f }, { 2500.0f, 3.5f, 1.2f }, 1800.0f, 5200.0f, 8000.0f },
    };

    // the notes each instrument plays (for the average of its box, see NoteLevels): basses E1 to C4,
    // cellos C2 to E5, violas C3 to C6, violins G3 to E7
    static constexpr int kRanges[kFamilies][2] = { { 28, 60 }, { 36, 76 }, { 48, 84 }, { 55, 100 } };

    static NoteLevels makeNoteLevels() noexcept
    {
        NoteLevels t {};
        constexpr int kPerOctave = 96, kGrid = kPerOctave * 10 + 1;      // 16 Hz to 16 kHz
        std::array<float, (size_t) kGrid> power {};
        for (int f = 0; f < kFamilies; ++f)
        {
            // the box on a fine grid first: both sides, as power
            for (int g = 0; g < kGrid; ++g)
            {
                const float hz = 16.0f * std::exp2 ((float) g / (float) kPerOctave);
                power[(size_t) g] = 0.5f * (std::pow (10.0f, 0.1f * responseDb (f, 0, 0.0f, 0.0f, hz))
                                          + std::pow (10.0f, 0.1f * responseDb (f, 1, 0.0f, 0.0f, hz)));
            }
            // then every note: its overtones at a natural bow (a sawtooth, rounded off above twelve
            // times its pitch, see AcousticNote), each one through the box
            for (int i = 0; i < NoteLevels::kSize; ++i)
            {
                const float pitch  = (float) NoteLevels::kLowNote + (float) i / (float) NoteLevels::kPerSemitone;
                const float f0     = midiNoteToHz (pitch);
                const float corner = 12.5f * f0 * std::exp2 (0.025f * std::max (0.0f, 57.0f - pitch));
                double in = 0.0, out = 0.0;
                for (int k = 1; k <= 80; ++k)
                {
                    const float hz = f0 * (float) k;
                    if (hz > 15000.0f) break;
                    const float roll  = 1.0f / (1.0f + (hz / corner) * (hz / corner));
                    const float tone  = roll * roll / (float) (k * k);
                    const float x     = clampf (std::log2 (hz / 16.0f) * (float) kPerOctave, 0.0f, (float) (kGrid - 1) - 0.001f);
                    const int   gi    = (int) x;
                    const float box   = power[(size_t) gi] + (power[(size_t) gi + 1] - power[(size_t) gi]) * (x - (float) gi);
                    in  += (double) tone;
                    out += (double) (tone * box);
                }
                t.db[f][i] = (float) (10.0 * std::log10 (std::max (1.0e-9, out / std::max (1.0e-12, in))));
            }
            double sum = 0.0;
            int    notes = 0;
            for (int i = (kRanges[f][0] - NoteLevels::kLowNote) * NoteLevels::kPerSemitone; i <= (kRanges[f][1] - NoteLevels::kLowNote) * NoteLevels::kPerSemitone; ++i)
            {
                sum += (double) t.db[f][i];
                ++notes;
            }
            t.mean[f] = (float) (sum / (double) notes);
        }
        return t;
    }

    // how far each resonance of a box sits off the book (fixed: the same boxes every time)
    static constexpr float kOwn[16] = { 0.62f, -0.81f, 0.17f, -0.44f, 0.93f, -0.29f, -0.68f, 0.38f,
                                        -0.12f, 0.77f, -0.95f, 0.51f, 0.05f, -0.57f, 0.84f, -0.33f };

    void tune (int family) noexcept
    {
        for (int side = 0; side < 2; ++side)
        {
            const auto sections = design (family, side, lastSize, lastMute);
            for (int i = 0; i < kSections; ++i)
            {
                const auto& sec = sections[(size_t) i];
                auto& c = coeff[family][side][i];
                const float A = std::pow (10.0f, sec.gainDb / 40.0f);
                float g = std::tan (kPi * clampf (sec.hz, 10.0f, sr * 0.45f) / sr), k = 1.0f / sec.q;
                c.m0 = 1.0f; c.m1 = 0.0f; c.m2 = 0.0f;
                c.on = true;
                switch (sec.kind)
                {
                    case Kind::highpass:  c.m1 = -k; c.m2 = -1.0f; break;
                    case Kind::lowpass:   c.m0 = 0.0f; c.m2 = 1.0f; break;
                    case Kind::bell:      k = 1.0f / (sec.q * A); c.m1 = k * (A * A - 1.0f); c.on = std::abs (sec.gainDb) > 0.01f; break;
                    case Kind::highShelf: g *= std::sqrt (A); c.m0 = A * A; c.m1 = k * (1.0f - A) * A; c.m2 = 1.0f - A * A; c.on = std::abs (sec.gainDb) > 0.01f; break;
                }
                c.a1 = 1.0f / (1.0f + g * (g + k));
                c.a2 = g * c.a1;
                c.a3 = g * c.a2;
            }
        }
    }

    struct Coeff { float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, m0 = 1.0f, m1 = 0.0f, m2 = 0.0f; bool on = false; };
    struct State { float z1 = 0.0f, z2 = 0.0f; };
    Coeff coeff[kFamilies][2][kSections];
    State state[kFamilies][2][kSections];
    int   tail[kFamilies] = { 0, 0, 0, 0 }, tailBlocks = 2000;
    bool  dirty[kFamilies] = { true, true, true, true };
    float sr = 48000.0f, lastSize = 1.0e9f, lastMute = 1.0e9f;
};

//==============================================================================
/** The stage the players sit on: four single reflections between 11 and 43 ms, 14 to 20 dB
    down. Too early and too quiet to be heard as echoes or as a reverb; they are why a dry
    recording of a section still sounds like people sitting somewhere. One for all notes. */
class AcousticStage
{
public:
    void prepare (float sampleRate)
    {
        size_t size = 1;
        while ((float) size < sampleRate * 0.05f) size <<= 1;
        for (auto& b : buffer) b.assign (size, 0.0f);
        mask = size - 1;
        lowCut = 1.0f - std::exp (-kTwoPi * 22.0f / sampleRate);   // (basses reach 41 Hz: only what lies under them goes)
        const float ms[4] = { 0.011f, 0.019f, 0.031f, 0.043f };
        for (int i = 0; i < 4; ++i) tap[i] = (size_t) (sampleRate * ms[i]);
        at = 0;
    }

    void reset() noexcept { for (auto& b : buffer) std::fill (b.begin(), b.end(), 0.0f); for (auto& v : low) v = 0.0f; }

    void process (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            low[0] += lowCut * (l[i] - low[0]);   l[i] -= low[0];
            low[1] += lowCut * (r[i] - low[1]);   r[i] -= low[1];
            buffer[0][at] = l[i];
            buffer[1][at] = r[i];
            // the floor in front (11 ms, 19 ms), then the side walls, crossed over (31 ms, 43 ms)
            l[i] += 0.2f   * buffer[0][(at - tap[0]) & mask] + 0.126f * buffer[1][(at - tap[2]) & mask];
            r[i] += 0.158f * buffer[1][(at - tap[1]) & mask] + 0.1f   * buffer[0][(at - tap[3]) & mask];
            at = (at + 1) & mask;
        }
        for (auto& v : low) if (std::abs (v) < 1.0e-15f) v = 0.0f;
    }

private:
    std::vector<float> buffer[2];
    size_t mask = 0, at = 0, tap[4] = { 0, 0, 0, 0 };
    float lowCut = 0.0f, low[2] = { 0.0f, 0.0f };
};

//==============================================================================
/** One note of the Acoustic engine: up to six players on the same pitch (see the top of the file). */
class AcousticNote
{
public:
    static constexpr int kMaxPlayers = 6;
    static constexpr int kFamilies   = AcousticBus::kFamilies;

    void prepare (float sampleRate, int index) noexcept
    {
        sr = sampleRate;
        const float controlRate = sr / (float) kControlBlock;
        rng.setSeed (0xB0D1E5u * (uint32_t) (index + 5) ^ 0x3C6EF372u);
        for (int i = 0; i < kMaxPlayers; ++i)
            players[(size_t) i].drift.prepare (controlRate, (0x9E3779B9u * (uint32_t) (index * kMaxPlayers + i + 11)) | 1u, 1.3f + 0.4f * (float) i);
        // (white noise is spread over everything up to half the sample rate: this keeps the hiss the same at any rate)
        rateTrim = std::sqrt (sr / 48000.0f);
        hardReset();
    }

    void hardReset() noexcept
    {
        for (auto& s : players)
        {
            s.lp1 = s.lp2 = 0.0f; s.amp = 0.0f; s.onset = 0.0f; s.a = 0.0f; s.present = 0.0f;
            for (auto& w : s.wanderPitch) w = 0.0f;
            for (auto& w : s.wanderLevel) w = 0.0f;
        }
        for (auto& b : noiseBand) b.reset();
        noiseNow[0] = noiseNow[1] = 0.0f;
        lastLevel = 0.0f;
        live = 0;
        block = 0;
    }

    /** A note starts. fresh = the voice was silent (not a new stroke on a note that still sounds). */
    void start (bool isFresh) noexcept
    {
        if (isFresh) hardReset();
        // Sharp and flat take turns along the desk, and which comes first changes from note to
        // note: the group stays centred on the pitch however few play.
        const float first = rng.nextBipolar() < 0.0f ? -1.0f : 1.0f;
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            auto& s = players[(size_t) i];
            if (isFresh)
            {
                s.phase    = rng.nextUnipolar();
                s.vibPhase = rng.nextUnipolar();
                s.drift.randomiseStart();
            }
            // What makes this player a person on this note (what the numbers mean is worked
            // out in render, where Human and the instrument are known).
            s.tuning     = ((i & 1) ? -first : first) * (0.4f + 0.6f * rng.nextUnipolar());
            s.vibRate    = rng.nextBipolar();
            s.vibDepth   = rng.nextBipolar();
            s.vibDelay   = rng.nextBipolar();
            s.entry      = rng.nextUnipolar();
            s.levelDb    = rng.nextBipolar() * 1.5f;
            s.bowOff     = rng.nextBipolar();
            s.posOff     = rng.nextBipolar();
            // most strokes catch a little under the note, one in five a little over it
            s.startCents = (5.0f + 10.0f * rng.nextUnipolar()) * (rng.nextUnipolar() < 0.8f ? 1.0f : -1.0f);
            s.nextChange = 1.2f + 2.3f * rng.nextUnipolar();
            s.changeAt   = -1.0f;
            s.starting   = 1.0f;
        }
        for (int i = 1; i < kMaxPlayers; ++i) keepApart (i);
        seconds = 0.0f;
        bowContact = 1.0f;
        releaseLevel = 1.0f;
        wasReleased = false;
        block = 0;
    }

    /** Adds n (<= kControlBlock) samples into the bus of the note's instrument.
        pitchIn: fractional MIDI note with the note's bend, without any vibrato (each player has their own).
        level: the note's volume envelope now (the bow's speed; the ramp from the last call is made here).
        brightHz: where the Cutoff knob, the filter envelope, velocity and the note's own modulation
        have the filter: here it is how bright the bow may get.
        released: the key is up, so the bow has left the string and the note rings out. */
    void render (const AcousticParams& p, float pitchIn, float level, float brightHz, float velocity01,
                 float pressure, float timbre, bool released, float gainL, float gainR, AcousticBus& bus, int n) noexcept
    {
        const float dt = (float) n / sr;
        seconds += dt;
        const bool first = block == 0;
        ++block;

        const float human = clampf (p.human, 0.0f, 1.0f) * 2.0f;     // 1 at the usual 50 %
        const float apart = std::min (1.0f, human);
        // The quality mode only ever takes players away, never what makes each one a person.
        // (With Human at nothing they would all play the very same thing: then one player does.)
        const int wanted = std::clamp (std::min (p.players, p.quality <= 0 ? 3 : p.quality == 1 ? 4 : kMaxPlayers), 1, kMaxPlayers);
        const int count  = human > 0.0f ? wanted : 1;
        const int run    = first ? count : std::max (count, live);   // (players who leave fade out, see present)

        // The string follows the pitch at once. What is shaped from the pitch (brightness, the
        // instrument) follows it slowly: re-shaping a tone in steps, block after block, is heard
        // as a thin noise under it.
        if (first) pitchSlow = pitchIn;
        pitchSlow += (pitchIn - pitchSlow) * (1.0f - std::exp (-dt / 0.08f));
        const float f0Now = midiNoteToHz (pitchIn), f0 = midiNoteToHz (pitchSlow);

        // ---- Which instrument plays the note -----------------------------------------
        const float place   = placeOf (p.instrument, pitchSlow);            // 0 basses .. 3 violins
        const int   lower   = std::clamp ((int) place, 0, kFamilies - 2);
        const float between = clampf (place - (float) lower, 0.0f, 1.0f);
        const auto& ta = kTraits[(size_t) lower];
        const auto& tb = kTraits[(size_t) lower + 1];
        const float vibHz     = mix (ta.vibratoHz,     tb.vibratoHz,     between);
        const float vibWidth  = mix (ta.vibratoSpread, tb.vibratoSpread, between);
        const float vibDepth  = mix (ta.vibratoDepth,  tb.vibratoDepth,  between);
        const float catchSecs = mix (ta.catchSeconds,  tb.catchSeconds,  between);
        const float rosinHz   = mix (ta.rosinHz,       tb.rosinHz,       between);
        const float rosinTrim = mix (ta.rosinGain,     tb.rosinGain,     between);

        // ---- The bow -----------------------------------------------------------------
        // Key up: the bow leaves the string within a few hundredths of a second, and what is
        // left of the note is the string and the box ringing out (the volume envelope's release).
        if (released && ! wasReleased) releaseLevel = std::max (lastLevel, 1.0e-4f);
        wasReleased = released;
        const float ring = released ? clampf (level / releaseLevel, 0.0f, 1.0f) : 1.0f;
        bowContact += ((released ? 0.0f : 1.0f) - bowContact) * (1.0f - std::exp (-dt / 0.012f));
        if (bowContact < 1.0e-5f) bowContact = 0.0f;

        const float bow    = clampf (p.bow + (velocity01 - 0.7f) * 0.35f + pressure * 0.4f, 0.0f, 1.0f);
        const float posMid = clampf (p.position + (timbre - 0.5f) * 0.8f, 0.0f, 1.0f);
        // The start of a stroke: it takes the string a few hundredths of a second to settle into
        // its even stick-and-slip (about 50 ms on a violin, 90 ms on a cello or bass; longer than
        // that is heard as a scratch). A firmer bow catches sooner.
        const float catchT     = catchSecs * (1.0f / 3.0f) * (1.3f - 0.6f * bow);
        const float startDecay = std::exp (-dt / catchT);
        const float onsetA     = 1.0f - std::exp (-dt / (catchT * 0.6f));
        const float presentA   = 1.0f - std::exp (-dt / 0.006f);
        // Life: nobody holds a bow dead still. Pitch and level wander a little, slower than 12 Hz.
        // Slow on purpose, and smoothed three times over: whatever of this movement is faster than
        // a few tens of Hz is no longer life, it is a noise beside every overtone of the note
        // (measured: one smoothing left it only 29 dB under the tone, three leave nothing to find).
        const float wanderA    = 1.0f - std::exp (-kTwoPi * 6.0f * dt);
        const float wanderP2   = (1.0f - wanderA) * (1.0f - wanderA);
        const float wanderLeak = 1.0f - wanderP2;
        const float wanderA3   = wanderA * wanderA * wanderA;
        // (to a spread of one: the variance of evenly spread noise, 1/3, through three such smoothings)
        const float wanderUnit = 1.0f / std::sqrt ((1.0f / 3.0f) * wanderA3 * wanderA3 * (1.0f + 4.0f * wanderP2 + wanderP2 * wanderP2)
                                                    / (wanderLeak * wanderLeak * wanderLeak * wanderLeak * wanderLeak));
        const float lowNote    = clampf ((60.0f - pitchSlow) * (1.0f / 12.0f), 0.0f, 1.0f);
        // Low notes keep a little more of their top: a cello's low C is not dull. (220 Hz is note 57.)
        const float lowBoost   = std::exp2 (0.025f * std::max (0.0f, 57.0f - pitchSlow));
        const float brightCap  = std::max (60.0f, brightHz);
        const float ringDark   = released ? 0.3f + 0.7f * std::sqrt (ring) : 1.0f;   // ringing out, the top dies first
        // Vibrato depth: 15 cents either way at "as a section plays", 26 at "wide" (a soloist's).
        const float vibKnob    = clampf (p.vibrato, 0.0f, 1.0f);
        const float vibCents   = (vibKnob <= 0.5f ? 30.0f * vibKnob : 15.0f + 22.0f * (vibKnob - 0.5f)) * vibDepth * (1.0f + pressure);

        // Where the players sit: a fixed chair for each, spread over the stage by Spread.
        const float width = std::min (1.0f, clampf (p.spread, 0.0f, 1.0f) * 1.5f);
        if (first || count != seatCount || std::abs (width - seatWidth) > 1.0e-4f)
        {
            seatCount = count; seatWidth = width;
            for (int i = 0; i < count; ++i)
            {
                const float seat  = ((float) (2 * kSeats[count - 1][i] + 1) / (float) count - 1.0f) * width;
                const float angle = (seat + 1.0f) * (kPi * 0.25f);
                players[(size_t) i].panL = std::cos (angle) * 1.41421356f;
                players[(size_t) i].panR = std::sin (angle) * 1.41421356f;
            }
        }

        float inc[kMaxPlayers], ampStep[kMaxPlayers], aStep[kMaxPlayers], betaStep[kMaxPlayers], comb[kMaxPlayers];
        float noiseTarget[2] = { 0.0f, 0.0f }, crowd = 0.0f;
        int   stillHere = count;

        for (int i = 0; i < run; ++i)
        {
            auto& s = players[(size_t) i];
            const float drift = s.drift.next();
            s.wanderPitch[0] += wanderA * (rng.nextBipolar() - s.wanderPitch[0]);
            s.wanderPitch[1] += wanderA * (s.wanderPitch[0] - s.wanderPitch[1]);
            s.wanderPitch[2] += wanderA * (s.wanderPitch[1] - s.wanderPitch[2]);
            s.wanderLevel[0] += wanderA * (rng.nextBipolar() - s.wanderLevel[0]);
            s.wanderLevel[1] += wanderA * (s.wanderLevel[0] - s.wanderLevel[1]);
            s.wanderLevel[2] += wanderA * (s.wanderLevel[1] - s.wanderLevel[2]);

            // A player who joins or leaves while the note sounds (the Players knob, the quality
            // mode) fades in or out over a hundredth of a second.
            const bool plays = i < count;
            if (first) s.present = plays ? 1.0f : 0.0f;
            else       s.present += ((plays ? 1.0f : 0.0f) - s.present) * presentA;
            if (! plays && s.present < 1.0e-3f) s.present = 0.0f;
            if (s.present > 0.0f) stillHere = std::max (stillHere, i + 1);
            crowd += s.present;

            // Nobody comes in together: one player is on time, the others up to 30 ms late (at
            // Human 50 %). Too short to hear as an echo, long enough that the start is a group's.
            const float entryAt = i == 0 ? 0.0f : 0.03f * s.entry * human;
            const float since   = seconds - entryAt;
            if (since >= 0.0f) { s.starting *= startDecay; if (s.starting < 1.0e-4f) s.starting = 0.0f; }

            // Vibrato: every player's own, never the same speed, depth or start twice. One
            // vibrato shared by all is one instrument through a chorus, however many strings
            // there are. It starts a moment into the note and grows.
            const float rate = (vibHz + vibWidth * s.vibRate * human) * p.vibratoRate * (1.0f + 0.05f * drift * apart);
            s.vibPhase += rate * dt;
            if (s.vibPhase >= 1.0f) s.vibPhase -= 1.0f;
            const float delay  = std::max (0.05f, 0.3f + 0.15f * s.vibDelay * human);
            const float fadeIn = clampf ((since - delay) / 0.3f, 0.0f, 1.0f);
            const float vibrato = vibCents > 0.0f ? std::sin (kTwoPi * s.vibPhase) * fadeIn * fadeIn * vibCents * std::max (0.0f, 1.0f + 0.4667f * s.vibDepth * human) : 0.0f;

            // Turning the bow: on a long note every player comes to the end of the bow at their
            // own moment and turns it. A dip of a few dB for a twentieth of a second with a touch
            // of rosin, and never two players at once: that is how a section holds a chord for ever.
            float turn = 0.0f;
            if (! released && apart > 0.0f)
            {
                if (seconds >= s.nextChange)
                {
                    s.changeAt   = seconds;
                    s.changeLen  = 0.04f + 0.03f * rng.nextUnipolar();
                    s.changeDip  = 1.0f - dbToGain (-(3.0f + 2.0f * rng.nextUnipolar()));
                    s.nextChange = seconds + 1.5f + 2.5f * rng.nextUnipolar();
                    keepApart (i);
                }
                if (s.changeAt >= 0.0f)
                {
                    const float x = (seconds - s.changeAt) / s.changeLen;
                    if (x >= 1.0f) s.changeAt = -1.0f;
                    else { const float h = std::sin (kPi * x); turn = h * h * apart; }
                }
            }

            // Tuning: a fixed place for the whole note, 4 to 10 cents out at Human 50 %, with a
            // slow wander on top. The fixed part makes the steady slow beating of a real section.
            const float cents = (count > 1 ? s.tuning * human * 10.0f : 0.0f)
                              + drift * human * 3.0f
                              + s.wanderPitch[2] * wanderUnit
                              + vibrato
                              - s.startCents * s.starting
                              - 2.0f * turn;
            const float bent = cents * 5.7762265e-4f;                               // 2^(cents/1200), near enough for a semitone
            inc[i] = std::min (0.45f, f0Now * (1.0f + bent + 0.5f * bent * bent) / sr);

            // The bow's place on the string. Where the bow sits, the string cannot swing freely:
            // the overtones that would have a still point there are held back. A second copy of the
            // wave, shifted by the bow's place and taken away, does exactly that; near the bridge it
            // also thins the low overtones and lifts the high ones, as a real bow there does.
            // (A twelfth of the string at the natural place, a fifth over the fingerboard, a twenty-fifth at the bridge.)
            const float pos  = clampf (posMid + s.posOff * 0.1f * human, 0.0f, 1.0f);
            const float beta = (1.0f / 12.0f) * std::exp2 (pos < 0.5f ? 1.2630344f * (1.0f - 2.0f * pos) : -1.0588936f * (2.0f * pos - 1.0f));
            comb[i] = 0.5f - 0.2f * pos;
            const float alike    = 1.0f - 6.0f * beta + 6.0f * beta * beta;      // how alike the wave and its shifted copy are
            const float combNorm = 1.0f / std::sqrt (1.0f + comb[i] * comb[i] - 2.0f * comb[i] * alike);
            if (first) s.beta = beta;
            betaStep[i] = (beta - s.beta) / (float) n;

            // The pressure of the bow rounds the wave's corner: a light bow leaves a soft, airy
            // tone with few overtones, a heavy one a hard, bright one. The corner runs from 3 times
            // the note's pitch to 40 times; darker over the fingerboard, brighter at the bridge.
            const float bowOwn = clampf (bow + s.bowOff * 0.1f * human, 0.0f, 1.0f);
            float corner = 3.0f * std::exp2 (bowOwn * 3.737f + (pos - 0.5f) * 1.6f) * f0 * lowBoost
                         * (1.0f - 0.65f * s.starting)                           // a stroke opens from dark
                         * (1.0f - 0.3f * turn)
                         * ringDark;
            corner = corner * brightCap / std::sqrt (corner * corner + brightCap * brightCap);
            corner = std::min ({ corner, 12000.0f, sr * 0.45f });
            const float a = 1.0f - std::exp (-kTwoPi * corner / sr);
            if (first || s.a <= 0.0f) s.a = a;
            aStep[i] = (a - s.a) / (float) n;

            // Level: the stroke sets in, every player a little louder or softer than the next,
            // none of them steady.
            s.onset += ((since >= 0.0f ? 1.0f : 0.0f) - s.onset) * onsetA;
            const float ampTarget = s.onset * s.present * (1.0f - s.changeDip * turn) * combNorm
                                  * (1.0f + 0.115f * s.levelDb * human)
                                  * (1.0f + 0.029f * s.wanderLevel[2] * wanderUnit)
                                  * (1.0f - 0.08f * drift * apart);
            ampStep[i] = (ampTarget - s.amp) / (float) n;

            // Rosin: the hiss of the hair on the string. More at the start of a stroke and when
            // the bow turns, more for an airy bow or one near the bridge; it comes from the chair.
            const float airy = clampf (std::max ((0.55f - bowOwn) * (1.0f / 0.55f), (pos - 0.5f) * 2.0f), 0.0f, 1.0f);
            const float hiss = s.onset * s.present * (1.0f + 2.2f * s.starting + 1.5f * turn) * std::exp2 (1.993f * airy);   // (up to 12 dB)
            noiseTarget[0] += hiss * s.panL;
            noiseTarget[1] += hiss * s.panR;
        }
        live = stillHere;

        // More players do not make the note louder; a firmer bow does, a little.
        const float crowdTrim  = 1.0f / std::sqrt (std::max (1.0f, crowd));
        const float normTarget = kLevel * (0.75f + 0.5f * bow) * crowdTrim;
        if (first) normNow = normTarget;
        const float normStep = (normTarget - normNow) / (float) n;
        float lev = lastLevel;
        const float levStep = (level - lastLevel) / (float) n;
        lastLevel = level;

        // The rosin's hiss sits where the instrument sings (around 3 kHz on a violin), 30 dB under
        // the tone at a natural bow (at Rosin 50 %), 6 dB less on low notes, where there is nothing
        // up there to cover it. It follows the bow, never the string's cycle: noise switched at
        // the pitch is a rattle.
        const float hissLevel = kRosin * rosinTrim * rateTrim * clampf (p.rosin, 0.0f, 1.0f) * 2.0f * dbToGain (-6.0f * lowNote) * bowContact * crowdTrim;
        float noiseStep[2];
        if (std::abs (rosinHz - noiseHz) > 1.0f) { noiseHz = rosinHz; for (auto& b : noiseBand) b.set (sr, rosinHz, 0.7f); }
        for (int c = 0; c < 2; ++c) noiseStep[c] = (noiseTarget[c] * hissLevel - noiseNow[c]) / (float) n;
        const bool hissing = hissLevel > 0.0f || noiseNow[0] != 0.0f || noiseNow[1] != 0.0f;

        // ---- The instrument's bus (two of them where one instrument hands over to the next) ----
        // Every box makes some notes much louder than others (a note that sits on one of its
        // resonances). A player evens most of that out with the bow, and so does this: the note's
        // colour keeps what the box does to it, its loudness only a part.
        const auto& levels = AcousticBodies::noteLevels();
        const float seenAs = pitchSlow + clampf (p.size, -1.0f, 1.0f) * 3.156f;    // (a larger box: as if the note were higher)
        // (Where two instruments share a note, their boxes get the same players and mostly agree:
        // the two add up as one sound, so the shares add up to one. Measured: with shares of equal
        // power the notes at each hand-over came out 3 dB louder than their neighbours.)
        const float waTarget = (1.0f - between) * levels.gainFor (lower, seenAs);
        const float wbTarget = between * levels.gainFor (lower + 1, seenAs);
        if (first) { waNow = waTarget; wbNow = wbTarget; glNow = gainL; grNow = gainR; }
        const float waStep = (waTarget - waNow) / (float) n, wbStep = (wbTarget - wbNow) / (float) n;
        const float glStep = (gainL - glNow) / (float) n,    grStep = (gainR - grNow) / (float) n;
        const bool  toA = waTarget > 1.0e-4f || waNow > 1.0e-4f, toB = wbTarget > 1.0e-4f || wbNow > 1.0e-4f;
        if (toA) bus.open (lower);
        if (toB) bus.open (lower + 1);
        float* al = bus.l[lower];     float* ar = bus.r[lower];
        float* bl = bus.l[lower + 1]; float* br = bus.r[lower + 1];

        for (int k = 0; k < n; ++k)
        {
            float left = 0.0f, right = 0.0f;
            for (int i = 0; i < run; ++i)
            {
                auto& s = players[(size_t) i];
                const float d = inc[i];
                // The string's pull on the bridge is a sawtooth: it follows the bow, then snaps
                // back. Minus its shifted copy (see the bow's place above); both band-limited.
                float y = 2.0f * s.phase - 1.0f - polyBlep (s.phase, d);
                s.beta += betaStep[i];
                float shifted = s.phase + s.beta;
                if (shifted >= 1.0f) shifted -= 1.0f;
                y -= comb[i] * (2.0f * shifted - 1.0f - polyBlep (shifted, d));
                s.phase += d;
                if (s.phase >= 1.0f) s.phase -= 1.0f;

                s.a   += aStep[i];
                s.lp1 += s.a * (y - s.lp1);
                s.lp2 += s.a * (s.lp1 - s.lp2);
                s.amp += ampStep[i];
                const float v = s.lp2 * s.amp;
                left  += v * s.panL;
                right += v * s.panR;
            }

            if (hissing)
            {
                noiseNow[0] += noiseStep[0];
                noiseNow[1] += noiseStep[1];
                left  += noiseBand[0].process (rng.nextBipolar()) * noiseNow[0];
                right += noiseBand[1].process (rng.nextBipolar()) * noiseNow[1];
            }

            lev += levStep;  normNow += normStep;  glNow += glStep;  grNow += grStep;  waNow += waStep;  wbNow += wbStep;
            const float g = lev * normNow;
            const float outL = left * g * glNow + 1.0e-18f, outR = right * g * grNow + 1.0e-18f;
            if (toA) { al[k] += outL * waNow; ar[k] += outR * waNow; }
            if (toB) { bl[k] += outL * wbNow; br[k] += outR * wbNow; }
        }
        if (! hissing) { noiseNow[0] = noiseNow[1] = 0.0f; }
    }

    /** Where a note sits among the instruments: 0 basses, 1 cellos, 2 violas, 3 violins. By key
        the basses play below C2, the cellos from C2, the violas from G3, the violins from D4,
        handing over across five semitones. (Middle C is C4 here, MIDI note 60.) */
    static float placeOf (int instrument, float pitch) noexcept
    {
        switch ((AcousticInstrument) instrument)
        {
            case AcousticInstrument::violins: return 3.0f;
            case AcousticInstrument::violas:  return 2.0f;
            case AcousticInstrument::cellos:  return 1.0f;
            case AcousticInstrument::basses:  return 0.0f;
            default: break;
        }
        auto step = [] (float x) noexcept { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); };
        return step ((pitch - 33.5f) * 0.2f) + step ((pitch - 52.5f) * 0.2f) + step ((pitch - 59.5f) * 0.2f);
    }

    // The level of the engine against the string machine (the median dry Strings preset), and of
    // the rosin against the tone (30 dB under it on a violin at Rosin 50 %): both set by measurement.
    static constexpr float kLevel = 0.33f;
    static constexpr float kRosin = 0.05f;

private:
    struct Player
    {
        AnalogDrift drift;
        float phase = 0.0f, beta = 1.0f / 12.0f, lp1 = 0.0f, lp2 = 0.0f, a = 0.0f, amp = 0.0f, onset = 0.0f, present = 0.0f;
        float vibPhase = 0.0f, starting = 1.0f, panL = 1.0f, panR = 1.0f;
        float wanderPitch[3] = { 0.0f, 0.0f, 0.0f }, wanderLevel[3] = { 0.0f, 0.0f, 0.0f };
        float tuning = 0.0f, vibRate = 0.0f, vibDepth = 0.0f, vibDelay = 0.0f, entry = 0.0f, levelDb = 0.0f, bowOff = 0.0f, posOff = 0.0f, startCents = 0.0f;
        float nextChange = 2.0f, changeAt = -1.0f, changeLen = 0.05f, changeDip = 0.37f;
    };

    /** What an instrument's players do differently from the next one's. */
    struct Traits { float vibratoHz, vibratoSpread, vibratoDepth, catchSeconds, rosinHz, rosinGain; };
    static constexpr Traits kTraits[kFamilies] = {
        { 5.4f,  0.4f,  0.5f, 0.09f, 1600.0f, 3.0f },    // basses: a slow, narrow vibrato
        { 5.5f,  0.5f,  0.9f, 0.09f, 2200.0f, 2.5f },    // cellos
        { 6.1f,  0.7f,  1.0f, 0.06f, 2800.0f, 1.9f },    // violas
        { 6.25f, 0.75f, 1.0f, 0.05f, 3200.0f, 1.9f },    // violins: 5.5 to 7 Hz
    };
    // The chairs for one to six players, left to right: the player who is on time sits near the middle.
    static constexpr int kSeats[kMaxPlayers][kMaxPlayers] = {
        { 0, 0, 0, 0, 0, 0 }, { 0, 1, 0, 0, 0, 0 }, { 1, 2, 0, 0, 0, 0 }, { 1, 2, 0, 3, 0, 0 }, { 2, 1, 3, 0, 4, 0 }, { 2, 3, 1, 4, 0, 5 },
    };

    static float mix (float a, float b, float t) noexcept { return a + (b - a) * t; }

    /** Two players never turn the bow at the same moment. */
    void keepApart (int i) noexcept
    {
        auto& s = players[(size_t) i];
        for (int round = 0; round < 3; ++round)
            for (int j = 0; j < kMaxPlayers; ++j)
                if (j != i && std::abs (players[(size_t) j].nextChange - s.nextChange) < 0.15f)
                    s.nextChange += 0.2f;
    }

    float sr = 48000.0f, rateTrim = 1.0f, seconds = 0.0f, lastLevel = 0.0f, pitchSlow = 60.0f, normNow = 0.0f;
    float bowContact = 1.0f, releaseLevel = 1.0f, waNow = 0.0f, wbNow = 0.0f, glNow = 0.0f, grNow = 0.0f;
    float seatWidth = -1.0f, noiseHz = 0.0f;
    bool  wasReleased = false;
    int   block = 0, live = 0, seatCount = 0;
    Random rng;
    std::array<Player, kMaxPlayers> players;
    SvfBandpass noiseBand[2];
    float noiseNow[2] = { 0.0f, 0.0f };
};

} // namespace jousimies::dsp
