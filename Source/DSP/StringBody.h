/*
  ==============================================================================
    Jousimies - StringBody.h

    The wooden body of a string instrument, for the Strings panel.

    A bowed string on its own is a buzz: what makes it a violin or a cello is
    the box it sits on. The box does not follow the note. It has its own fixed
    resonances (the air inside, the wood, the "bridge hill" around 2.5 kHz on a
    violin) and nothing below its lowest note. So every note lights up another
    part of it, which is why real strings sound alive along the keyboard and
    why they leave room in a mix.

      Body        how much of the box is heard: 0 = the bare string machine
      Size        the size of the box: violins - violas - cellos - basses
      Brightness  the bow's place on the string: over the fingerboard (soft)
                  to near the bridge (thin and bright); a tilt of the tone

    Seven filters on the string bus (before the ensemble), state-variable ones,
    so the knobs can be moved and automated without zipper noise. responseDb()
    gives the same curve for the picture in the window.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include <complex>

namespace jousimies::dsp
{

struct StringBodyParams
{
    float body       = 0.0f;   // 0..1
    float size       = 0.5f;   // 0..1: 0 small and bright ... 0.35 violins ... 0.55 violas ... 0.8 cellos ... 1 basses
    float brightness = 0.5f;   // 0..1, 0.5 = as it is
};

class StringBody
{
public:
    enum class Kind { highpass, bell, lowShelf, highShelf };
    struct Section { Kind kind; float hz, gainDb, q; };
    static constexpr int kNumSections = 7;

    /** The seven filters for a setting. */
    static std::array<Section, kNumSections> design (const StringBodyParams& p) noexcept
    {
        const float body = clampf (p.body, 0.0f, 1.0f);
        const float k    = std::exp2 ((0.35f - clampf (p.size, 0.0f, 1.0f)) * 3.0f);   // 1 = a violin
        const float tilt = (clampf (p.brightness, 0.0f, 1.0f) - 0.5f) * 2.0f * 8.0f;     // dB

        return { {
            { Kind::highpass,  20.0f + body * (190.0f * k - 20.0f), 0.0f,  0.7f },        // nothing below the lowest string
            { Kind::bell,       280.0f * k,                         4.5f * body, 3.2f },  // the air in the box
            { Kind::bell,       490.0f * k,                         6.5f * body, 3.0f },  // the wood
            { Kind::bell,      1150.0f * k,                        -4.5f * body, 1.6f },  // the hollow between wood and bridge
            { Kind::bell,      2650.0f * k,                         6.0f * body, 1.3f },  // the bridge hill: the "singing" range
            { Kind::lowShelf,   320.0f,                            -0.6f * tilt, 0.7f },  // Brightness: a tilt around 1 kHz
            { Kind::highShelf, 2200.0f,                             tilt,        0.7f },
        } };
    }

    /** What the body does at one frequency, in dB (for the picture). */
    static float responseDb (const StringBodyParams& p, float hz) noexcept
    {
        float db = 0.0f;
        for (const auto& sec : design (p))
        {
            const float A = std::pow (10.0f, sec.gainDb / 40.0f), k = 1.0f / sec.q;
            float w = hz / sec.hz;
            std::complex<float> h (1.0f, 0.0f);
            if (sec.kind == Kind::lowShelf)  w *= std::sqrt (A);
            if (sec.kind == Kind::highShelf) w /= std::sqrt (A);
            const std::complex<float> s (0.0f, w);
            const float kk = sec.kind == Kind::bell ? 1.0f / (sec.q * A) : k;
            const std::complex<float> den = s * s + kk * s + 1.0f, bp = s / den, lp = 1.0f / den;
            switch (sec.kind)
            {
                case Kind::highpass:  h = s * s / den; break;
                case Kind::bell:      h = 1.0f + kk * (A * A - 1.0f) * bp; break;
                case Kind::lowShelf:  h = 1.0f + k * (A - 1.0f) * bp + (A * A - 1.0f) * lp; break;
                case Kind::highShelf: h = A * A + k * (1.0f - A) * A * bp + (1.0f - A * A) * lp; break;
            }
            db += 20.0f * std::log10 (std::max (1.0e-6f, std::abs (h)));
        }
        return db;
    }

    void prepare (float sampleRate) noexcept { sr = sampleRate; made = false; reset(); }
    void reset() noexcept                    { for (auto& f : filters) f = {}; }

    /** Filters n samples in place. The settings may change every call. */
    void process (const StringBodyParams& p, float* l, float* r, int n) noexcept
    {
        // (what the seven filters count with is worked out anew only when a setting has moved: the
        // same numbers come out of the same settings, and nearly every block finds them as they were)
        if (! made || p.body != madeFor.body || p.size != madeFor.size || p.brightness != madeFor.brightness)
        {
            const auto sections = design (p);
            for (int i = 0; i < kNumSections; ++i)
            {
                const auto& sec = sections[(size_t) i];
                const float A = std::pow (10.0f, sec.gainDb / 40.0f);
                float g = std::tan (kPi * clampf (sec.hz, 10.0f, sr * 0.45f) / sr), k = 1.0f / sec.q;
                float m0 = 1.0f, m1 = 0.0f, m2 = 0.0f;
                switch (sec.kind)
                {
                    case Kind::highpass:  m1 = -k; m2 = -1.0f; break;
                    case Kind::bell:      k = 1.0f / (sec.q * A); m1 = k * (A * A - 1.0f); break;
                    case Kind::lowShelf:  g /= std::sqrt (A); m1 = k * (A - 1.0f); m2 = A * A - 1.0f; break;
                    case Kind::highShelf: g *= std::sqrt (A); m0 = A * A; m1 = k * (1.0f - A) * A; m2 = 1.0f - A * A; break;
                }
                const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                counts[(size_t) i] = { a1, a2, a3, m0, m1, m2 };
            }
            madeFor = p;
            made = true;
        }
        for (int i = 0; i < kNumSections; ++i)
        {
            auto& f = filters[(size_t) i];
            const float a1 = counts[(size_t) i].a1, a2 = counts[(size_t) i].a2, a3 = counts[(size_t) i].a3;
            const float m0 = counts[(size_t) i].m0, m1 = counts[(size_t) i].m1, m2 = counts[(size_t) i].m2;
            float* channel[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                float z1 = f.z1[c], z2 = f.z2[c];
                float* x = channel[c];
                for (int j = 0; j < n; ++j)
                {
                    const float v3 = x[j] - z2, v1 = a1 * z1 + a2 * v3, v2 = z2 + a2 * z1 + a3 * v3;
                    z1 = 2.0f * v1 - z1;
                    z2 = 2.0f * v2 - z2;
                    x[j] = m0 * x[j] + m1 * v1 + m2 * v2;
                }
                f.z1[c] = z1;
                f.z2[c] = z2;
            }
        }
    }

private:
    struct State  { float z1[2] = { 0.0f, 0.0f }, z2[2] = { 0.0f, 0.0f }; };
    struct Counts { float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, m0 = 1.0f, m1 = 0.0f, m2 = 0.0f; };
    std::array<State, kNumSections>  filters {};
    std::array<Counts, kNumSections> counts {};      // (for the settings in madeFor, at this sample rate)
    StringBodyParams madeFor;
    bool  made = false;
    float sr = 48000.0f;
};

} // namespace jousimies::dsp
