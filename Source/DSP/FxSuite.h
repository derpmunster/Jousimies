/*
  ==============================================================================
    Jousimies - FxSuite.h

    The integrated FX suite: seven effects in an order the user chooses -
      Distortion (18 types, anti-aliased through antiderivatives, with Tone)
      Phaser (with Pan), Chorus (Wide + 8 classic-circuit types),
      Delay (synced or free, feedback filter with 7 types, 3 routings),
      Reverb (Size, Decay, Damp, Air), 3-band Compressor, 6-band EQ.
    Each effect is skipped while its mix is zero; a new order takes over
    in a 5 ms dip so it never clicks.

    PORTED FROM TAPPARSAW 1.10.1 (engine/Effects.h, engine/Compressor.h,
    engine/Simd.h), used under the MIT licence:

      MIT License
      Copyright (c) 2026 the TapparSAW author

      Permission is hereby granted, free of charge, to any person obtaining a
      copy of this software and associated documentation files (the
      "Software"), to deal in the Software without restriction, including
      without limitation the rights to use, copy, modify, merge, publish,
      distribute, sublicense, and/or sell copies of the Software, and to
      permit persons to whom the Software is furnished to do so, subject to
      the following conditions:

      The above copyright notice and this permission notice shall be included
      in all copies or substantial portions of the Software.

      THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
      OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
      MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
      IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
      CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
      TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
      SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

    Changes for Jousimies: namespace, parameters come as a flat array
    indexed by FxParam (FxParams.h) instead of TapparSAW's Patch, process()
    accepts any block length, the order helpers moved to FxParams.h, and the
    integer SIMD lanes and denormal guard (not used here) were left out.
    The DSP itself is unchanged, so presets sound the same in both synths.

    The code keeps TapparSAW's compact style, so the strict warning set used
    for the rest of Jousimies is relaxed inside this one header.
  ==============================================================================
*/
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include "DspUtils.h"
#include "FxParams.h"

#if defined(__clang__)
 #pragma clang diagnostic push
 #pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wshadow"
 #pragma GCC diagnostic ignored "-Wfloat-equal"
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
 #pragma GCC diagnostic ignored "-Wfloat-conversion"
 #pragma GCC diagnostic ignored "-Wdouble-promotion"
 #pragma GCC diagnostic ignored "-Wswitch-enum"
 #pragma GCC diagnostic ignored "-Wswitch-default"
 #pragma GCC diagnostic ignored "-Wold-style-cast"
 #pragma GCC diagnostic ignored "-Wuseless-cast"
 #pragma GCC diagnostic ignored "-Wsign-compare"
 #pragma GCC diagnostic ignored "-Wunused-parameter"
 #pragma GCC diagnostic ignored "-Wunused-variable"
 #pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
 #pragma GCC diagnostic ignored "-Wpedantic"
 #pragma GCC diagnostic ignored "-Wcast-align"
 #pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
 #pragma GCC diagnostic ignored "-Wmissing-field-initializers"
 #pragma GCC diagnostic ignored "-Wredundant-decls"
 #pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
 #pragma GCC diagnostic ignored "-Wmisleading-indentation"
#elif defined(_MSC_VER)
 #pragma warning(push, 0)
#endif

#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
namespace jousimies::dsp::fx {
struct F4 { float32x4_t v; F4(float32x4_t x) : v(x) {} explicit F4(float x) : v(vdupq_n_f32(x)) {} static F4 load(const float* p) { return vld1q_f32(p); } void store(float* p) const { vst1q_f32(p, v); } };
inline F4 operator+(F4 a, F4 b) { return vaddq_f32(a.v, b.v); }
inline F4 operator-(F4 a, F4 b) { return vsubq_f32(a.v, b.v); }
inline F4 operator*(F4 a, F4 b) { return vmulq_f32(a.v, b.v); }
inline F4 operator/(F4 a, F4 b) { return vdivq_f32(a.v, b.v); }
inline F4 min4(F4 a, F4 b) { return vminq_f32(a.v, b.v); }
inline F4 max4(F4 a, F4 b) { return vmaxq_f32(a.v, b.v); }
inline F4 abs4(F4 a) { return vabsq_f32(a.v); }
inline F4 pickPositive(F4 x, F4 yes, F4 no) { return vbslq_f32(vcgtq_f32(x.v, vdupq_n_f32(0)), yes.v, no.v); }
inline F4 withSign(F4 size, F4 sign) { return vbslq_f32(vdupq_n_u32(0x80000000u), sign.v, size.v); }
inline F4 pair4(float a, float b) { const float t[4] = {a, b, 0, 0}; return vld1q_f32(t); }
inline void unpair4(F4 x, float& a, float& b) { a = vgetq_lane_f32(x.v, 0); b = vgetq_lane_f32(x.v, 1); }
}
#else
#include <emmintrin.h>
namespace jousimies::dsp::fx {
struct F4 { __m128 v; F4(__m128 x) : v(x) {} explicit F4(float x) : v(_mm_set1_ps(x)) {} static F4 load(const float* p) { return _mm_loadu_ps(p); } void store(float* p) const { _mm_storeu_ps(p, v); } };
inline F4 operator+(F4 a, F4 b) { return _mm_add_ps(a.v, b.v); }
inline F4 operator-(F4 a, F4 b) { return _mm_sub_ps(a.v, b.v); }
inline F4 operator*(F4 a, F4 b) { return _mm_mul_ps(a.v, b.v); }
inline F4 operator/(F4 a, F4 b) { return _mm_div_ps(a.v, b.v); }
inline F4 min4(F4 a, F4 b) { return _mm_min_ps(a.v, b.v); }
inline F4 max4(F4 a, F4 b) { return _mm_max_ps(a.v, b.v); }
inline F4 abs4(F4 a) { return _mm_andnot_ps(_mm_set1_ps(-0.f), a.v); }
inline F4 pickPositive(F4 x, F4 yes, F4 no) { const __m128 m = _mm_cmpgt_ps(x.v, _mm_setzero_ps()); return _mm_or_ps(_mm_and_ps(m, yes.v), _mm_andnot_ps(m, no.v)); }
inline F4 withSign(F4 size, F4 sign) { const __m128 m = _mm_set1_ps(-0.f); return _mm_or_ps(_mm_and_ps(m, sign.v), _mm_andnot_ps(m, size.v)); }
inline F4 pair4(float a, float b) { return _mm_unpacklo_ps(_mm_set_ss(a), _mm_set_ss(b)); }
inline void unpair4(F4 x, float& a, float& b) { a = _mm_cvtss_f32(x.v); b = _mm_cvtss_f32(_mm_shuffle_ps(x.v, x.v, 1)); }
}
#endif

namespace jousimies::dsp::fx {

using jousimies::dsp::fastTanh;

// =====================================================================================
// Three-band compressor (TapparSAW engine/Compressor.h)
// =====================================================================================


constexpr int kStepMax = 16; // longest call

// Ready-made settings, in the order of the parameters from CPush on. Output is matched to the factory presets' loudness.
struct CompStyle { const char* name; float v[24]; };
inline const CompStyle kCompStyles[] = { // push, mix, low split, high split, knee, output, then threshold, ratio, attack, release, upward, gain per band
    {"Glue",        {0, 1, 120, 2500, 12, 3.5f,   -15, 2, 30, 200, 0, 0,   -16, 2, 30, 180, 0, 0,   -20, 2, 15, 120, 0, 0}},
    {"Punch",       {0, 1, 140, 2500, 6, 7.5f,   -20, 4, 40, 120, 0, 0,   -20, 4, 30, 90, 0, 0,   -26, 4, 15, 60, 0, 0}},
    {"Wall",        {0, 1, 120, 2500, 6, 10.5f,   -20, 10, 10, 120, .7f, 0,   -22, 10, 5, 90, .7f, 0,   -28, 10, 2, 60, .7f, 2}},
    {"Tight bass",  {0, 1, 160, 2500, 6, 5.0f,   -22, 8, 4, 90, 0, 0,   -18, 2, 15, 120, 0, 0,   -24, 1.5f, 5, 80, 0, 0}},
    {"Smooth highs",{0, 1, 120, 3500, 18, 2.5f,   -12, 1.5f, 20, 200, 0, 0,   -14, 1.5f, 15, 150, 0, 0,   -30, 5, 1, 100, 0, 0}},
    {"Air",         {0, 1, 120, 4000, 12, 4.5f,   -16, 1.5f, 20, 200, 0, 0,   -18, 2, 15, 150, .15f, 0,   -30, 2, 3, 90, .7f, 2}},
};

class Compressor {
public:
    static constexpr int kSettings = C2Thr - C1Thr; // per band: threshold, ratio, attack, release, upward, gain

    // Gain change in dB for a level in dB. The window draws its curves with this too.
    static float change(float level, float thr, float ratio, float knee, float up) {
        const float over = level - thr; auto bend = [&](float x) { return knee > 0 && std::fabs(x) < knee / 2 ? (x + knee / 2) * (x + knee / 2) / (2 * knee) : std::max(0.f, x); }; // rounded corner
        const float lift = up > 0 ? std::min(24.f, bend(-over) * .8f * up) * std::clamp((level + 84) / 24, 0.f, 1.f) : 0; // leaves near-silence alone, so tails still end
        return lift - bend(over) * (1 - 1 / ratio);
    }

    std::atomic<int> solo{-1};                       // a band to hear by itself; not saved
    std::atomic<float> level[3] = {-90.f, -90.f, -90.f}, moved[3] = {0.f, 0.f, 0.f}; // for the meters

    void prepare(double rate) { sr = (float)rate; low = high = 0; reset(); }
    void reset() { for (auto& f : f4) f = {}; for (auto& b : band) b = {}; in = 0; }

    void process(float* L, float* R, int n, const float* v, bool on, float mix) {
        if (!on && in <= 0) { if (running) { running = false; reset(); for (auto& x : level) x = -90; for (auto& x : moved) x = 0; } return; }
        running = true; const float step = 1 / (.01f * sr); // fades in and out of the circuit, because the crossovers turn the phase
        if (v[CLow] != low || v[CHigh] != high) { low = v[CLow]; high = v[CHigh]; tune(one, low); tune(two, std::max(high, low * 1.5f)); }
        const float push = std::pow(10.f, v[CPush] / 20), out = std::pow(10.f, v[COut] / 20); const int alone = solo;
        alignas(16) float a[kStepMax][4], b[kStepMax][4]; float peak[3] = {}; // a: low and mid, b: high; each left, right
        for (int i = 0; i < n; ++i) {
            const F4 x = pairs(L[i], R[i], L[i], R[i]);
            const Out s1 = f4[0].tick(one, x), s2 = f4[1].tick(one, mixLanes(s1.low, s1.high)); // 24 dB per octave from two 12 dB stages
            const F4 split = mixLanes(s2.low, s2.high);                                       // low | rest
            const Out t1 = f4[2].tick(two, split); const F4 lowBand = split - F4(2 * two.k) * t1.band; // the low band gets the same phase turn as the upper crossover
            const Out t2 = f4[3].tick(two, mixHigh(t1.low, t1.high));                          // mid | high
            alignas(16) float l[4], m[4], h[4]; lowBand.store(l); t2.low.store(m); t2.high.store(h);
            a[i][0] = l[0]; a[i][1] = l[1]; a[i][2] = m[0]; a[i][3] = m[1]; b[i][0] = h[2]; b[i][1] = h[3];
            peak[0] = std::max({peak[0], std::fabs(l[0]), std::fabs(l[1])}); peak[1] = std::max({peak[1], std::fabs(m[0]), std::fabs(m[1])}); peak[2] = std::max({peak[2], std::fabs(h[2]), std::fabs(h[3])});
        }
        float from[3], to[3]; static const float hold[3] = {15, 3, 1}, fall[3] = {30, 12, 6}; // ms; half a cycle of the lowest notes, so the level does not follow single cycles
        for (int k = 0; k < 3; ++k) {
            const float* q = v + C1Thr + k * kSettings; Band& c = band[k]; const float p = peak[k] * push;
            if (p >= c.env) { c.env = p; c.wait = hold[k] * .001f * sr; } else if (c.wait > 0) c.wait -= n; else c.env = std::max(p, c.env * std::exp(-n * 1000.f / (fall[k] * sr)));
            const float db = 20 * std::log10(std::max(c.env, 1e-6f)), want = change(db, q[0], q[1], v[CKnee], q[4]);
            c.db += (want - c.db) * (1 - std::exp(-n * 1000.f / ((want < c.db ? q[2] : q[3]) * sr)));
            from[k] = c.gain; const float wet = std::pow(10.f, (c.db + q[5]) / 20) * push * out;
            to[k] = c.gain = (1 + mix * (wet - 1)) * (alone < 0 || alone == k ? 1.f : 0.f); if (in <= 0) from[k] = to[k];
            level[k].store(db, std::memory_order_relaxed); moved[k].store(c.db, std::memory_order_relaxed);
        }
        for (int i = 0; i < n; ++i) {
            const float t = (i + 1.f) / n, g0 = from[0] + (to[0] - from[0]) * t, g1 = from[1] + (to[1] - from[1]) * t, g2 = from[2] + (to[2] - from[2]) * t;
            in = std::clamp(in + (on ? step : -step), 0.f, 1.f);
            L[i] += (a[i][0] * g0 + a[i][2] * g1 + b[i][0] * g2 - L[i]) * in; R[i] += (a[i][1] * g0 + a[i][3] * g1 + b[i][1] * g2 - R[i]) * in;
        }
    }

private:
    struct Coef { float k = 1.41421356f, a1 = 0, a2 = 0, a3 = 0; };
    struct Out { F4 low, band, high; };
    struct Svf { F4 p{0.f}, q{0.f}; Out tick(const Coef& c, F4 x) { const F4 v3 = x - q, v1 = F4(c.a1) * p + F4(c.a2) * v3, v2 = q + F4(c.a2) * p + F4(c.a3) * v3; p = F4(2.f) * v1 - p; q = F4(2.f) * v2 - q; return {v2, v1, x - F4(c.k) * v1 - v2}; } };
    struct Band { float wait = 0, env = 0, db = 0, gain = 1; };
    void tune(Coef& c, float hz) { const float g = std::tan(3.14159265f * std::min(hz / sr, .45f)); c.a1 = 1 / (1 + g * (g + c.k)); c.a2 = g * c.a1; c.a3 = g * c.a2; }
    static F4 pairs(float a, float b, float c, float d) { const float t[4] = {a, b, c, d}; return F4::load(t); }
    static F4 mixLanes(F4 a, F4 b) { float x[4], y[4]; a.store(x); b.store(y); return pairs(x[0], x[1], y[2], y[3]); } // first half of a, second half of b
    static F4 mixHigh(F4 a, F4 b) { float x[4], y[4]; a.store(x); b.store(y); return pairs(x[2], x[3], y[2], y[3]); }
    Svf f4[4]; Coef one, two; Band band[3]; float sr = 44100, low = 0, high = 0, in = 0; bool running = false;
};


// =====================================================================================
// The effects (TapparSAW engine/Effects.h)
// =====================================================================================


struct Line { // delay line with interpolated reads
    struct Free { void operator()(float* p) const { std::free(p); } };
    std::unique_ptr<float[], Free> b; int w = 0, mask = 0; bool used = false; // the system hands out calloc's memory as it is touched, so an effect that is off costs almost none
    void size(int n) { int s = 1; while (s < n + 4) s <<= 1; if (b && mask == s - 1) { clear(); w = 0; return; } b.reset((float*)std::calloc(s, sizeof(float))); if (!b) throw std::bad_alloc(); mask = s - 1; w = 0; used = false; }
    void clear() { if (used) std::memset(b.get(), 0, (mask + 1) * sizeof(float)); used = false; }
    void push(float x) { used = true; b[w] = x; w = (w + 1) & mask; }
    float at(int d) const { return b[(w - d) & mask]; } // d = 1 is the newest sample
    float read(float d) const { const int i = (int)d; const float f = d - i; return at(i) + (at(i + 1) - at(i)) * f; }
};

struct Lanes { // eight channels side by side, read at eight different distances
    static constexpr int kN = 8; std::unique_ptr<float[], Line::Free> b; int w = 0, mask = 0; bool used = false;
    void size(int n) { int s = 1; while (s < n + 2) s <<= 1; if (b && mask == s - 1) { clear(); w = 0; return; } b.reset((float*)std::calloc((size_t)s * kN, sizeof(float))); if (!b) throw std::bad_alloc(); mask = s - 1; w = 0; used = false; }
    void clear() { if (used) std::memset(b.get(), 0, (size_t)(mask + 1) * kN * sizeof(float)); used = false; }
    void push(F4 x, F4 y) { used = true; float* at = b.get() + (size_t)w * kN; x.store(at); y.store(at + 4); w = (w + 1) & mask; }
    float at(int lane, int d) const { return b[(size_t)((w - d) & mask) * kN + lane]; }
};

// ---- equalizer: low cut, low shelf, two bells, high shelf, high cut. The window draws its curve with the same numbers.
struct EqBand { // one state-variable stage; out = x * m0 + band * m1 + low * m2
    float a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0, g = 0, k = 1;
    enum Type { LowCut, LowShelf, Bell, HighShelf, HighCut };
    static EqBand make(int type, float hz, float db, float q, float sr) {
        EqBand b; const float A = std::pow(10.f, db / 40); b.g = std::tan(3.14159265f * std::min(hz, .49f * sr) / sr); b.k = 1 / q;
        switch (type) {
            case LowCut: b.m1 = -b.k; b.m2 = -1; break; case HighCut: b.m0 = 0; b.m2 = 1; break;
            case Bell: b.k = 1 / (q * A); b.m1 = b.k * (A * A - 1); break;
            case LowShelf: b.g /= std::sqrt(A); b.m1 = b.k * (A - 1); b.m2 = A * A - 1; break;
            default: b.g *= std::sqrt(A); b.m0 = A * A; b.m1 = b.k * (1 - A) * A; b.m2 = 1 - A * A; }
        b.a1 = 1 / (1 + b.g * (b.g + b.k)); b.a2 = b.g * b.a1; b.a3 = b.g * b.a2; return b;
    }
    float gainAt(float hz, float sr) const { // how much it lifts or cuts a steady tone
        const std::complex<float> s(0, std::tan(3.14159265f * std::min(hz, .4999f * sr) / sr) / g), d = s * s + k * s + 1.f; return std::abs(m0 + m1 * s / d + m2 / d); }
};
constexpr int kEqBands = 8; // the cuts are two stages each, 24 dB per octave
inline bool eqActive(const float* v) { return v[EOn] > .5f && (v[ELoCut] > 10.5f || v[EHiCut] < 19900 || std::fabs(v[ELoG]) > .02f || std::fabs(v[E1G]) > .02f || std::fabs(v[E2G]) > .02f || std::fabs(v[EHiG]) > .02f); }
// Fills the stages in use and returns how many there are.
inline int eqStages(const float* v, float sr, EqBand* b, int* slots) { // "slots", not "id": the Mac window compiles this as Objective-C++
    int n = 0; auto add = [&](int slot, int type, float hz, float db, float q) { slots[n] = slot; b[n++] = EqBand::make(type, hz, db, q, sr); };
    if (v[ELoCut] > 10.5f) { add(0, EqBand::LowCut, v[ELoCut], 0, .5412f); add(1, EqBand::LowCut, v[ELoCut], 0, 1.3066f); }
    if (std::fabs(v[ELoG]) > .02f) add(2, EqBand::LowShelf, v[ELoF], v[ELoG], .7071f);
    if (std::fabs(v[E1G]) > .02f) add(3, EqBand::Bell, v[E1F], v[E1G], v[E1Q]);
    if (std::fabs(v[E2G]) > .02f) add(4, EqBand::Bell, v[E2F], v[E2G], v[E2Q]);
    if (std::fabs(v[EHiG]) > .02f) add(5, EqBand::HighShelf, v[EHiF], v[EHiG], .7071f);
    if (v[EHiCut] < 19900) { add(6, EqBand::HighCut, v[EHiCut], 0, .5412f); add(7, EqBand::HighCut, v[EHiCut], 0, 1.3066f); }
    return n;
}

constexpr int kNumFx13 = 6; // the effects that have a mix knob

// Jousimies' own additions (FxExtras.h) are called after each effect: they are not part of TapparSAW's suite.
struct FxHooks { virtual ~FxHooks() = default; virtual void after(int effect, float* L, float* R, int n, const float* v, float mix) noexcept = 0; };

class Effects {
public:
    FxHooks* hooks = nullptr;
    std::atomic<uint32_t> order{packOrder(kFxDefault)};
    Compressor comp;
    static float curveAt(int type, float drive, float x) { // what a distortion does to a level, for the picture: -1..1 in, about -1..1 out
        const float g = 1.2f * std::exp2(drive * 6); switch (type) {
            case Crush: { const float q = std::exp2(6.5f - 6.2f * drive); return std::floor(x * q + .5f) / q; } case LoFi: { const float q = std::exp2(5 - 4 * drive); return std::tanh(1.4f * (std::floor(x * q) + .5f) / q); }
            case Console: return shape(Console, x * .8f * std::exp2(drive * 2.5f)) * loudness(Console, drive); case Transformer: return (1.3f * shape(Transformer, x * g * .6f)) * loudness(Transformer, drive);
            case Exciter: return (x + (.2f + .6f * drive) * shape(Exciter, x * g * .35f)) * loudness(Exciter, drive); case Rectify: return shape(Rectify, x * g * .6f) * loudness(Rectify, drive);
            case Bias: return shape(Bias, x * 3.2f * (1 - .6f * drive)) * loudness(Bias, drive); case Squash: return shape(Squash, x * g * .4f) * loudness(Squash, drive);
            case Over: return .75f * shape(Over, x * g * 1.6f); case Tape: return shape(Tape, x * g * 1.4f); case Fuzz: return shape(Fuzz, x * g * 1.5f); case Zigzag: return shape(Zigzag, x * g * .8f) * .8f; case Octave: return shape(Octave, x * g) * .7f; case Fold: return shape(Fold, x * g) * .9f; default: return shape(type, x * g); } }
    void settle() { now = unpackOrder(order); dip = 1; } // silent: take a new order at once

    void prepare(double rate) {
        sr = (float)rate;
        for (auto& l : ch) l.size((int)(.05f * sr));
        for (auto& l : dl) l.size((int)(4.1f * sr));
        static const float ms[8] = {31.7f, 37.3f, 41.9f, 47.1f, 53.9f, 59.3f, 67.1f, 73.7f};
        for (int i = 0; i < 8; ++i) { base[i] = ms[i] * .001f * sr; rv[i].size((int)(base[i] * 1.7f) + 64); }
        for (int k = 0; k < kRounds; ++k) diff[k].size((int)(kSpan[k] * 1.65f * .001f * sr) + 2);
        pre[0].size((int)(.03f * sr)); pre[1].size((int)(.03f * sr)); comp.prepare(rate);
        flush();
    }
    void flush() {
        for (auto& l : ch) l.clear();
        for (auto& l : dl) l.clear();
        for (auto& l : rv) l.clear();
        for (auto& l : diff) l.clear();
        for (auto& l : pre) l.clear();
        for (auto& s : apz) for (float& x : s) x = 0;
        for (int i = 0; i < 2; ++i) { dx[i] = dF[i] = phFb[i] = dlLp[i] = dlHp[i] = dDc[i] = dHp[i] = dPre[i] = dPost[i] = dHold[i] = dNext[i] = dTone[i] = dTone2[i] = 0; }
        for (float& x : chLp) x = 0;
        for (float& x : chAt) x = -1;
        for (auto& c : echo) for (Echo& e : c) e = Echo();
        for (float& x : lp) x = 0;
        for (auto& q : rvShelf) q[0] = q[1] = 0;
        dType = -1; // the next block starts the distortion's memory afresh: its curve integral is not 0 at 0 for every type
        for (auto& z : eqZ) z = {}; rvIn[0] = rvIn[1] = rvCut[0] = rvCut[1] = 0; rvFresh = true; dlNow = -1; comp.reset();
    }

    // Any length: runs in steps of at most kStepMax samples, as the original does.
    void process(float* L, float* R, int n, const float* v, double bpm) {
        for (int at = 0; at < n; at += kStepMax) processStep(L + at, R + at, std::min(kStepMax, n - at), v, bpm);
    }
    void processStep(float* L, float* R, int n, const float* v, double bpm) {
        // mixes glide, so automation and preset changes do not click
        auto ease = [&](float& m, float target) { m += (target - m) * (1 - std::exp(-n / (.01f * sr))); if (m < 1e-4f && target == 0) m = 0; return m; };
        static const int mixes[kNumFx13] = {DistMix, PhMix, ChMix, DlMix, RvMix, CMix}; bool any = false; for (int f = 0; f < kNumFx13; ++f) any |= ease(mx[f], v[mixes[f]]) > 0;
        any |= ease(mx[FxEq], eqActive(v) ? 1.f : 0.f) > 0; if (mx[FxEq] > .9999f) mx[FxEq] = 1;
        const uint32_t want = order; const bool change = want != packOrder(now); if (change && !any) settle();
        for (uint8_t f : now) {
            if (f == FxComp) { comp.process(L, R, n, v, v[CMix] > 0 || mx[f] > 0, mx[f]); continue; }
            if (mx[f] <= 0) { if (hooks) hooks->after(f, L, R, n, v, 0); continue; }
            switch (f) {
                case FxDistort: distort(L, R, n, (int)v[DistType], v[DistDrive], v[DistTone], mx[f]); break;
                case FxPhaser: phase(L, R, n, v[PhRate], v[PhDepth], v[PhFeed], v[PhPan], mx[f]); break;
                case FxChorus: chorus(L, R, n, (int)v[ChType], v[ChRate], v[ChDepth], mx[f]); break;
                case FxDelay: delay(L, R, n, v, mx[f], bpm); break;
                case FxEq: equalize(L, R, n, v, mx[f]); break;
                default: reverb(L, R, n, v[RvSize], v[RvDecay], v[RvDamp], v[RvAir], mx[f]);
            }
            if (hooks) hooks->after(f, L, R, n, v, mx[f]);
        }
        if (change || dip < 1) { // a new order takes over in a 5 ms dip, so it never clicks
            const float d = n / (.005f * sr), next = std::clamp(dip + (change ? -d : d), 0.f, 1.f); for (int i = 0; i < n; ++i) { const float g = dip + (next - dip) * (i + 1) / n; L[i] *= g; R[i] *= g; } dip = next; if (change && dip <= 0) now = unpackOrder(want);
        }
    }

private:
    void equalize(float* L, float* R, int n, const float* v, float mix) {
        EqBand b[kEqBands]; int id[kEqBands]; const int stages = eqStages(v, sr, b, id); unsigned used = 0; alignas(16) float x[4] = {};
        for (int s = 0; s < stages; ++s) used |= 1u << id[s];
        for (int s = 0; s < kEqBands; ++s) if (!(used >> s & 1)) eqZ[s] = {}; // a stage that went flat starts clean next time
        for (int i = 0; i < n; ++i) {
            x[0] = L[i]; x[1] = R[i]; F4 y = F4::load(x); const F4 two(2.f);
            for (int s = 0; s < stages; ++s) { const EqBand& c = b[s]; EqState& z = eqZ[id[s]]; const F4 v3 = y - z.q, v1 = F4(c.a1) * z.p + F4(c.a2) * v3, v2 = z.q + F4(c.a2) * z.p + F4(c.a3) * v3; z.p = two * v1 - z.p; z.q = two * v2 - z.q; y = F4(c.m0) * y + F4(c.m1) * v1 + F4(c.m2) * v2; }
            alignas(16) float o[4]; y.store(o); L[i] += (o[0] - L[i]) * mix; R[i] += (o[1] - R[i]) * mix;
        }
    }
    struct EqState { F4 p{0.f}, q{0.f}; } eqZ[kEqBands];

    // ---- distortion. Every curve is applied through its antiderivative, which keeps aliasing down without oversampling.
    enum Dist { Warm, Hard, Fold, Tube, Tape, Diode, Over, Fuzz, Octave, Zigzag, Crush, LoFi, Console, Transformer, Exciter, Rectify, Bias, Squash };
    static double lncosh(double x) { const double a = std::fabs(x); return a + std::log1p(std::exp(-2 * a)) - .69314718056; }
    static constexpr float kBias = .6f, kBiasT = .53704957f;                         // tube: tanh around an off-centre point
    static constexpr float kGap = .05f, kTop = .55f, kLow = .4f, kDeep = .62f;       // fuzz: a dead spot, then steep, clipping lower on one side
    static constexpr float kHalf = 1.5707963f, kStarve = .85f, kCross = .3f, kBack = .15f; // console: a sine up to its top. bias: the middle starved. rectify: the lower half held back
    static float shape(int t, float x) {
        switch (t) {
            case Warm: case Over: return std::tanh(x);
            case Hard: return std::clamp(x, -1.f, 1.f);
            case Fold: return std::sin(x * 1.5f);
            case Tube: return std::tanh(x + kBias) - kBiasT;
            case Tape: return x / std::sqrt(1 + x * x);
            case Diode: return x >= 0 ? -std::expm1(-x) : .5f * std::expm1(2 * x);
            case Fuzz: return x > 0 ? std::clamp((x - kGap) / (kTop - kGap), 0.f, 1.f) : -kDeep * std::clamp((-x - kGap) / (kLow - kGap), 0.f, 1.f);
            case Octave: { const float y = std::tanh(x); return .35f * y + 1.1f * std::fabs(y); }
            case Console: return std::fabs(x) < kHalf ? std::sin(x) : x > 0 ? 1.f : -1.f;
            case Transformer: return x / (1 + std::fabs(x));
            case Exciter: { const float y = std::tanh(x); return y + .3f * y * y; }
            case Rectify: return x > 0 ? std::tanh(x) : kBack * std::tanh(x);
            case Bias: return std::tanh(x) - kStarve * x / (1 + x * x / (kCross * kCross));
            case Squash: return .63661977f * std::atan(1.5707963f * x);
            default: { float r = (x + 1) * .25f; r = 4 * (r - std::floor(r)) - 1; return r <= 1 ? r : 2 - r; } // zigzag
        }
    }
    static double shapeF(int t, double x) {
        const double a = std::fabs(x);
        switch (t) {
            case Warm: case Over: return lncosh(x);
            case Hard: return a < 1 ? .5 * x * x : a - .5;
            case Fold: return -std::cos(x * 1.5) / 1.5;
            case Tube: return lncosh(x + kBias) - x * kBiasT;
            case Tape: return std::sqrt(1 + x * x);
            case Diode: return x >= 0 ? x + std::expm1(-x) : -.5 * x + .25 * std::expm1(2 * x);
            case Fuzz: { const double top = x > 0 ? kTop : kLow, w = top - kGap, u = std::clamp(a - kGap, 0., w), area = .5 * u * u / w + std::max(0., a - top); return x > 0 ? area : kDeep * area; }
            case Octave: return .35 * lncosh(x) + (x > 0 ? 1.1 : -1.1) * lncosh(x);
            case Console: return a < kHalf ? 1 - std::cos(x) : a - kHalf + 1;
            case Transformer: return a - std::log1p(a);
            case Exciter: return lncosh(x) + .3 * (x - std::tanh(x));
            case Rectify: return (x > 0 ? 1 : kBack) * lncosh(x);
            case Bias: return lncosh(x) - kStarve * .5 * kCross * kCross * std::log1p(x * x / (kCross * kCross));
            case Squash: { const double k = 1.5707963267948966; return .6366197723675814 * (x * std::atan(k * x) - std::log1p(k * k * x * x) / (2 * k)); }
            default: { double r = (x + 1) * .25; r = 4 * (r - std::floor(r)) - 1; return r <= 1 ? .5 * r * r : 2 * r - .5 * r * r - 1; }
        }
    }
    float bend(int c, int type, float x) { // one sample through the curve
        const float diffx = x - dx[c]; const double F = shapeF(type, x);
        const float y = std::fabs(diffx) > 1e-3f ? float((F - dF[c]) / ((double)x - dx[c])) : shape(type, .5f * (x + dx[c]));
        dx[c] = x; dF[c] = F; return y;
    }
    static float loudness(int type, float d) { // evens out the types, so trying them does not jump
        static const float k[18][3] = {{}, {}, {}, {1.02f, -.36f, .05f}, {1.f, -.4f, .06f}, {1.15f, -.36f, .06f}, {1.22f, -.4f, .03f}, {.72f, -.1f, 0}, {1.22f, -.5f, .2f}, {.85f, 0, 0}, {1.45f, 0, 0}, {1.5f, 0, 0},
                                       {1.26f, 2.15f, -2.26f}, {1.11f, .61f, -1.21f}, {.9f, 6.15f, -4.23f}, {3.32f, -4.59f, 2.23f}, {.53f, .81f, 5.88f}, {2.11f, -2.38f, .94f}};
        return k[type][0] + d * (k[type][1] + d * k[type][2]);
    }
    void distort(float* L, float* R, int n, int type, float drive, float tone, float mix) {
        const float g = 1.2f * std::exp2(drive * 6), out = type == Fold ? .5f : type <= Hard ? .75f / (.6f + .5f * drive) : loudness(type, drive);
        if (type != dType) { dType = type; for (int c = 0; c < 2; ++c) { dF[c] = shapeF(type, dx[c]); dDc[c] = dHp[c] = dPre[c] = dPost[c] = dHold[c] = dNext[c] = 0; } dCount = 0; }
        toneNow += (tone - toneNow) * (1 - std::exp(-n / (.01f * sr))); if (std::fabs(tone - toneNow) < 1e-4f) toneNow = tone;
        const bool toned = toneNow < 1; const float ta = 1 - std::exp(-6.2832f * std::min(.45f * sr, 350 * std::exp2(toneNow * 5.8f)) / sr);
        const float dc = 6.2832f * 12 / sr, hp = 1 - std::exp(-6.2832f * 620 / sr), em = 1 - std::exp(-6.2832f * 2600 / sr), lo = 1 - std::exp(-6.2832f * 220 / sr);
        const float soft = .8f * std::exp2(drive * 2.5f), starve = 3.2f * (1 - .6f * drive); // console stays gentle; bias starves more as drive rises
        const double q = type == Crush ? std::exp2(6.5 - 6.2 * drive) : 1; const float hold = sr / std::min(sr, 18000.f * std::exp2(-4.2f * drive));
        for (int c = 0; c < 2; ++c) {
            float* s = c ? R : L; float count = dCount;
            for (int i = 0; i < n; ++i) {
                const float x = s[i]; float y;
                switch (type) {
                    case Warm: case Hard: case Fold: y = bend(c, type, x * g); break;
                    case Over: { dHp[c] += (x - dHp[c]) * hp; y = .75f * bend(c, type, (x - dHp[c]) * g * 1.6f) + 1.1f * dHp[c] / (1 + .4f * std::fabs(dHp[c])); break; } // the lows stay clean
                    case Tape: { dPre[c] += (x - dPre[c]) * em; y = bend(c, type, (x + 1.6f * (x - dPre[c])) * g * .8f); dPost[c] += (y - dPost[c]) * em * .3846f / (1 - em * .6154f); y = dPost[c] + (y - dPost[c]) * .3846f; break; } // the highs saturate first
                    case Crush: { const double v = std::clamp(x, -1.5f, 1.5f), d = v - dx[c], k = std::floor(v * q + .5), F = (k * v - k * k / (2 * q)) / q; y = std::fabs(d) > 1e-6 ? (float)((F - dF[c]) / d) : (float)(k / q); dx[c] = (float)v; dF[c] = (k * (double)dx[c] - k * k / (2 * q)) / q; break; }
                    case LoFi: { count += 1; if (count >= hold) { count -= hold; const float f = std::min(1.f, count); dHold[c] = dNext[c]; dNext[c] = x; y = dHold[c] + (x - dHold[c]) * f; dHold[c] = x; } else y = dHold[c]; y = std::tanh(y); break; }
                    case Fuzz: y = bend(c, type, x * g * 1.5f); break;
                    case Zigzag: y = bend(c, type, x * g * .8f); break;
                    case Console: y = bend(c, type, x * soft); break;
                    case Transformer: { dPre[c] += (x - dPre[c]) * lo; y = 1.3f * bend(c, type, dPre[c] * g * .6f) + (x - dPre[c]); break; } // the lows saturate, the highs pass
                    case Exciter: { dPre[c] += (x - dPre[c]) * em; y = x + (.2f + .6f * drive) * bend(c, type, (x - dPre[c]) * g * .35f); break; } // new harmonics from the highs, added to the sound
                    case Rectify: y = bend(c, type, x * g * .6f); break;
                    case Bias: y = bend(c, type, x * starve); break;
                    case Squash: y = bend(c, type, x * g * .4f); break;
                    default: y = bend(c, type, x * g);
                }
                dDc[c] += (y - dDc[c]) * dc; y -= dDc[c]; // uneven curves and uneven waves leave an offset
                if (toned) { dTone[c] += (y - dTone[c]) * ta; dTone2[c] += (dTone[c] - dTone2[c]) * ta; y = dTone2[c]; } else { dTone[c] = dTone2[c] = y; }
                s[i] += (y * out - s[i]) * mix;
            }
            if (c) dCount = count;
        }
    }
    void phase(float* L, float* R, int n, float rate, float depth, float feed, float pan, float mix) {
        const float side[2] = {mix * (1 - std::max(0.f, pan)), mix * (1 + std::min(0.f, pan))}; // panned, the other side stays dry
        for (int i = 0; i < n; ++i) {
            phPos += rate / sr; if (phPos >= 1) phPos -= 1;
            if ((i & 7) == 0) for (int c = 0; c < 2; ++c) {
                float t = phPos + c * .25f; t -= std::floor(t);
                const float tri = t < .5f ? 4 * t - 1 : 3 - 4 * t;
                const float g = std::tan(3.14159f * std::min(.45f, 700.f * std::exp2(tri * depth * 2.4f) / sr));
                phA[c] = (g - 1) / (g + 1);
            }
            for (int c = 0; c < 2; ++c) {
                float& s = c ? R[i] : L[i];
                float x = s + phFb[c] * feed * .85f;
                for (float& z : apz[c]) { const float y = phA[c] * x + z; z = x - phA[c] * y; x = y; }
                phFb[c] = fastTanh(x);
                s += (x - s) * side[c] * .5f;
            }
        }
    }
    // ---- chorus. Wide is this synth's own. The others follow the circuits of classic synths: at the default Rate and
    // Depth they run at the original's speed and sweep, and the two knobs stretch that.
    struct ChorusKind {
        int taps; float base, slow, slowHz, fast, fastHz; bool triangle; // times in ms around `base`
        float phase[3], toL[3], toR[3], dry, wet, dark, sway;            // dark: the delay chips' top end in Hz. sway: loudness moving from side to side
    };
    static const ChorusKind& chorusKind(int t) {
        static const ChorusKind k[9] = {{},
            {2, 3.40f, 1.87f, .513f, 0, 0, true, {0, .5f}, {1, 0}, {0, 1}, .62f, .79f, 9000, 0},                  // June I: measured 1.5 to 5.3 ms, the sides in opposite directions
            {2, 3.40f, 1.87f, .863f, 0, 0, true, {0, .5f}, {1, 0}, {0, 1}, .62f, .79f, 9000, 0},                  // June II: the same, faster
            {2, 3.43f, .18f, 9.75f, 0, 0, false, {0, 0}, {1, 0}, {0, 1}, .62f, .79f, 9000, 0},                    // June I+II: a quick shimmer, the sides together
            {2, 7.20f, 2.60f, .36f, .10f, 5.1f, true, {0, .5f}, {1, .25f}, {.25f, 1}, .60f, .74f, 4600, 0},       // Jove 4: slow, deep and dark
            {3, 5.00f, 1.30f, .60f, .16f, 6.0f, false, {0, .3333f, .6667f}, {.85f, .55f, .15f}, {.15f, .55f, .85f}, 0, .95f, 6500, 0},   // Solana: string ensemble, three lines and no dry sound
            {3, 8.50f, 2.30f, .42f, .22f, 4.3f, false, {0, .3333f, .6667f}, {.75f, .35f, .55f}, {.35f, .75f, .55f}, .30f, .88f, 8000, 0}, // Polyhex: longer lines, broader sweep
            {2, 4.60f, 1.10f, .78f, .05f, 6.3f, false, {0, .25f}, {1, .2f}, {.2f, 1}, .55f, .78f, 7000, .16f},    // C-sharp 80: turning, a little like a rotating speaker
            {2, 6.50f, .75f, .50f, 0, 0, true, {0, .5f}, {1, -.55f}, {-.55f, 1}, .80f, .62f, 10000, 0}};          // Space D: wide without wobble
        return k[t];
    }
    static float swing(double p, bool triangle) { p -= std::floor(p); return triangle ? (float)(p < .5 ? 4 * p - 1 : 3 - 4 * p) : std::sin(6.2831853f * (float)p); }
    void chorus(float* L, float* R, int n, int type, float rate, float depth, float mix) {
        if (type != chType) { // another type takes over in a 4 ms dip
            chDip -= n / (.004f * sr); if (chDip <= 0) { chDip = 0; chType = type; chFast = 0; for (float& t : chAt) t = -1; } } else chDip = std::min(1.f, chDip + n / (.004f * sr));
        const float m1 = mix * chDip, m0 = chMix; chMix = m1;
        if (chType == 0) {
            for (int i = 0; i < n; ++i) {
                chPos += rate / sr; if (chPos >= 1) chPos -= 1;
                const float tri = chPos < .5f ? 4 * chPos - 1 : 3 - 4 * chPos;
                const float sweep = tri * depth * .0035f * sr, mid = .0075f * sr;
                ch[0].push(L[i]); ch[1].push(R[i]);
                // left and right sweep in opposite directions, as in the classic string and poly choruses
                const float l = ch[0].read(mid + sweep), r = ch[1].read(mid * 1.07f - sweep), mx1 = chDip < 1 || m0 != m1 ? m0 + (m1 - m0) * (i + 1) / n : mix;
                L[i] += (l - .3f * L[i]) * mx1 * .8f; R[i] += (r - .3f * R[i]) * mx1 * .8f;
            }
            return;
        }
        const ChorusKind& k = chorusKind(chType); const float speed = rate * 2, reach = depth * 2, ms = .001f * sr, a = 1 - std::exp(-6.2832f * std::min(k.dark, .4f * sr) / sr);
        chPos += k.slowHz * speed * n / sr; chPos -= std::floor(chPos); chFast += k.fastHz * std::sqrt(speed) * n / sr; chFast -= std::floor(chFast);
        float to[4], add[4]; for (int t = 0; t < k.taps; ++t) {
            const float sweep = std::min(k.slow * reach, k.base - .5f) * swing(chPos + k.phase[t], k.triangle) + k.fast * reach * swing(chFast + k.phase[t], false);
            to[t] = std::max(.3f, k.base * (t == 1 && k.taps == 2 ? 1.03f : 1) + sweep) * ms; if (chAt[t] < 0) chAt[t] = to[t]; add[t] = (to[t] - chAt[t]) / n; }
        to[3] = k.sway * std::min(1.5f, reach) * swing(chPos, false); if (chAt[3] < -.9f) chAt[3] = to[3]; add[3] = (to[3] - chAt[3]) / n;
        for (int i = 0; i < n; ++i) {
            ch[0].push(L[i]); ch[1].push(R[i]); float l = 0, r = 0;
            for (int t = 0; t < k.taps; ++t) { chAt[t] += add[t]; if (k.toL[t] != 0) l += k.toL[t] * ch[0].read(chAt[t]); if (k.toR[t] != 0) r += k.toR[t] * ch[1].read(chAt[t]); }
            chLp[0] += (l - chLp[0]) * a; chLp[1] += (r - chLp[1]) * a; chLp[2] += (chLp[0] - chLp[2]) * a; chLp[3] += (chLp[1] - chLp[3]) * a; chAt[3] += add[3];
            const float m = m0 + (m1 - m0) * (i + 1) / n;
            L[i] = (L[i] * (1 - (1 - k.dry) * m) + chLp[2] * k.wet * m) * (1 + chAt[3] * m); R[i] = (R[i] * (1 - (1 - k.dry) * m) + chLp[3] * k.wet * m) * (1 - chAt[3] * m);
        }
    }
    // ---- delay. Every repeat passes through the filter again.
    struct Echo { float ic[2] = {}; float run(float x, float g, float k, float a1, int out) { // one state-variable stage: 0 low, 1 high, 2 band, 3 notch
        const float v3 = x - ic[1], v1 = a1 * (ic[0] + g * v3), v2 = ic[1] + g * v1; ic[0] = 2 * v1 - ic[0]; ic[1] = 2 * v2 - ic[1]; return out == 0 ? v2 : out == 1 ? x - k * v1 - v2 : out == 2 ? k * v1 : x - k * v1; } };
    static float echoWidth(float res) { return 1.4142f * std::exp2(res * -2.237f); } // damping, 1.41 (flat) to 0.3 (a 10 dB peak)
    void delay(float* L, float* R, int n, const float* v, float mix, double bpm) {
        static const double beats[8] = {.25, 1 / 3., .5, .75, 2 / 3., 1, 1.5, 2};
        const int div = (int)v[DlTime], route = (int)v[DlRoute], filter = (int)v[DlFilter]; const float feed = v[DlFeed], tone = v[DlTone];
        const float target = std::clamp((float)((div >= kFreeTime ? v[DlFree] * .001 : beats[div] * 60 / std::max(20., bpm)) * sr), 32.f, 4 * sr);
        if (dlNow < 0) dlNow = target;
        if (route != dlRoute || filter != dlFilter) { // another routing or filter takes over in a 4 ms dip
            dlDip -= n / (.004f * sr); if (dlDip <= 0) { dlDip = 0; dlRoute = route; dlFilter = filter; for (auto& c : echo) for (Echo& e : c) e = Echo(); } } else dlDip = std::min(1.f, dlDip + n / (.004f * sr));
        const float m1 = mix * dlDip, m0 = dlMix0; dlMix0 = m1;
        const float a = 1 - std::exp(-6.2832f * (800 * std::exp2(tone * 4.2f)) / sr), h = 6.2832f * (dlFilter ? 18 : 120) / sr, slew = 1 - std::exp(-1 / (.08f * sr));
        const float fg = std::tan(3.14159265f * std::min(v[DlCut], .45f * sr) / sr), k = echoWidth(v[DlRes]), a1 = 1 / (1 + fg * (fg + k)), b1 = 1 / (1 + fg * (fg + 1.8478f)), peak = dlFilter == 5 || dlFilter == 6 ? 1 : 1 / std::sqrt(std::max(1.f, 1 / k));
        const bool steep = dlFilter == 2 || dlFilter == 4; const int out = dlFilter <= 2 ? 0 : dlFilter <= 4 ? 1 : dlFilter - 3; const float g = feed * .95f * (dlFilter ? peak : 1);
        for (int i = 0; i < n; ++i) {
            dlNow += (target - dlNow) * slew;
            const float l = dl[0].read(dlNow), r = dlRoute == 2 ? l : dl[1].read(dlNow);
            float wl, wr;
            if (!dlFilter) { dlLp[0] += (l - dlLp[0]) * a; dlLp[1] += (r - dlLp[1]) * a; }
            else {
                float x = echo[0][0].run(l, fg, k, a1, out); if (steep) x = echo[0][1].run(x, fg, 1.8478f, b1, out); dlLp[0] = x;
                if (dlRoute != 2) { x = echo[1][0].run(r, fg, k, a1, out); if (steep) x = echo[1][1].run(x, fg, 1.8478f, b1, out); } dlLp[1] = x;
            }
            dlHp[0] += (dlLp[0] - dlHp[0]) * h; dlHp[1] += (dlLp[1] - dlHp[1]) * h;
            wl = dlLp[0] - dlHp[0]; wr = dlLp[1] - dlHp[1];
            if (dlRoute == 0) { // ping-pong: the repeats cross sides
                dl[0].push(fastTanh((.5f * (L[i] + R[i]) + wr * g) * .5f) * 2);
                dl[1].push(fastTanh(wl * g * .5f + .0f) * 2);
            } else if (dlRoute == 1) { dl[0].push(fastTanh((L[i] + wl * g) * .5f) * 2); dl[1].push(fastTanh((R[i] + wr * g) * .5f) * 2); }
            else { const float x = fastTanh((.5f * (L[i] + R[i]) + wl * g) * .5f) * 2; dl[0].push(x); dl[1].push(x); }
            const float m = dlDip < 1 || m0 != m1 ? m0 + (m1 - m0) * (i + 1) / n : mix;
            L[i] += wl * m; R[i] += wr * m;
        }
    }
    // ---- reverb. Three rounds of "spread in time, then mix" turn a sound into hundreds of soft echoes within its first
    // 50 ms, so even a click blends at once. A loop of eight slowly moving delays then carries the tail.
    static constexpr int kRounds = 3; static constexpr float kSpan[kRounds] = {5, 13, 31}; // ms at medium size
    static void mix8(F4& a, F4& b) { // every channel into every other, at equal power
        auto four = [](F4 v) { alignas(16) float t[4]; v.store(t); const float p = t[0] + t[1], q = t[0] - t[1], r = t[2] + t[3], s = t[2] - t[3]; alignas(16) const float o[4] = {p + r, q + s, p - r, q - s}; return F4::load(o); };
        a = four(a); b = four(b); const F4 k(.35355339f), s = (a + b) * k; b = (a - b) * k; a = s;
    }
    void reverb(float* L, float* R, int n, float size, float decay, float damp, float air, float mix) {
        // Air: a low shelf on the reverb alone, down to -30 dB, its corner moving from 200 to 500 Hz
        const bool shelf = air > .001f; const float A = std::pow(10.f, -.75f * air), sg = std::tan(3.14159265f * 200 * std::exp2(1.32f * air) / sr) / std::sqrt(A), sa = 1 / (1 + sg * (sg + 1.4142f)), m1 = 1.4142f * (A - 1), m2 = A * A - 1;
        const float sc = .4f + 1.2f * size, a = 1 - std::exp(-6.2832f * (14000 * std::exp2(-damp * 3.6f)) / sr), soft = 1 - std::exp(-6.2832f * std::min(9000 * std::exp2(-damp * 1.9f), .45f * sr) / sr), rumble = 6.2832f * 35 / sr;
        if (rvFresh) rvSize = sc;
        rvSize += (sc - rvSize) * .02f;
        // where every echo of the spreading rounds falls: one per eighth of the span. While Size moves they walk there sample by sample.
        static const float place[kRounds][8] = {{.052f, .187f, .334f, .441f, .588f, .672f, .851f, .964f}, {.031f, .214f, .289f, .467f, .541f, .738f, .806f, .991f}, {.083f, .146f, .371f, .402f, .617f, .693f, .874f, .942f}};
        for (int k = 0; k < kRounds; ++k) for (int j = 0; j < 8; ++j) { const int to = std::max(1, (int)(place[k][(j * 5 + 3 * k) & 7] * kSpan[k] * sc * .001f * sr)); int& d = reach[k][j]; d = rvFresh ? to : d + (to > d) - (to < d); }
        { const int to = (int)((3 + 9 * size) * .001f * sr) + 1; rvPre = rvFresh ? to : rvPre + (to > rvPre) - (to < rvPre); }
        float len[8], g[8], add[8]; rvPos += .41f * n / sr; rvPos -= std::floor(rvPos); rvPos2 += .67f * n / sr; rvPos2 -= std::floor(rvPos2);
        const float s1 = std::sin(6.2832f * rvPos), c1 = std::cos(6.2832f * rvPos), s2 = std::sin(6.2832f * rvPos2), c2 = std::cos(6.2832f * rvPos2), sway[8] = {s1, c2, -c1, -s2, c1, s2, -s1, -c2};
        for (int i = 0; i < 8; ++i) { const float to = base[i] * rvSize + sway[i] * .00034f * sr; if (rvFresh) rvLen[i] = to; len[i] = rvLen[i]; add[i] = (to - rvLen[i]) / n; rvLen[i] = to; g[i] = std::pow(10.f, -3 * base[i] * rvSize / (decay * sr)); }
        rvFresh = false; static const float turn1[4] = {1, -1, -1, 1}, turn2[4] = {-1, -1, 1, 1}; const F4 t1 = F4::load(turn1), t2 = F4::load(turn2);
        for (int i = 0; i < n; ++i) {
            pre[0].push(L[i]); pre[1].push(R[i]); float x[2] = {pre[0].at(rvPre), pre[1].at(rvPre)};
            for (int c = 0; c < 2; ++c) { rvIn[c] += (x[c] - rvIn[c]) * soft; rvCut[c] += (rvIn[c] - rvCut[c]) * rumble; x[c] = rvIn[c] - rvCut[c]; }
            alignas(16) const float in[4] = {x[0], x[1], x[0], x[1]}; F4 p = F4::load(in), q = p * t1;
            for (int k = 0; k < kRounds; ++k) {
                diff[k].push(p, q); const int* d = reach[k]; const Lanes& b = diff[k];
                alignas(16) const float u[8] = {b.at(0, d[0]), b.at(1, d[1]), b.at(2, d[2]), b.at(3, d[3]), b.at(4, d[4]), b.at(5, d[5]), b.at(6, d[6]), b.at(7, d[7])};
                p = F4::load(u); q = F4::load(u + 4); mix8(p, q); if (k & 1) p = p * t2, q = q * t1; else p = p * t1, q = q * t2;
            }
            alignas(16) float e[8], s[8]; p.store(e); q.store(e + 4);
            for (int j = 0; j < 8; ++j) { const float d = rv[j].read(len[j]); len[j] += add[j]; lp[j] += (d - lp[j]) * a; s[j] = lp[j] * g[j]; }
            float w[2] = {s[0] - s[2] + s[4] - s[6] + (e[0] + e[3] - e[4] + e[7]) * .4f, s[1] - s[3] + s[5] - s[7] + (e[1] - e[2] + e[5] + e[6]) * .4f};
            if (shelf) for (int c = 0; c < 2; ++c) { float* z = rvShelf[c]; const float v3 = w[c] - z[1], v1 = sa * (z[0] + sg * v3), v2 = z[1] + sg * v1; z[0] = 2 * v1 - z[0]; z[1] = 2 * v2 - z[1]; w[c] += m1 * v1 + m2 * v2; }
            p = F4::load(s); q = F4::load(s + 4); mix8(p, q); p.store(s); q.store(s + 4);
            for (int j = 0; j < 8; ++j) rv[j].push(s[j] + e[j] * .5f);
            L[i] += (w[0] * kRoom - .35f * L[i]) * mix; R[i] += (w[1] * kRoom - .35f * R[i]) * mix;
        }
    }
    static constexpr float kRoom = .78f;

    float sr = 44100, mx[kNumFx] = {}; FxOrder now = kFxDefault; float dip = 1;
    int dType = -1; float dx[2] = {}, dDc[2] = {}, dHp[2] = {}, dPre[2] = {}, dPost[2] = {}, dHold[2] = {}, dNext[2] = {}, dTone[2] = {}, dTone2[2] = {}, dCount = 0, toneNow = 1; double dF[2] = {};
    float phPos = 0, phA[2] = {}, phFb[2] = {}, apz[2][6] = {};
    Line ch[2]; float chPos = 0, chFast = 0, chAt[4] = {-1, -1, -1, -1}, chLp[4] = {}, chDip = 1, chMix = 0; int chType = 0;
    Line dl[2]; float dlNow = -1, dlLp[2] = {}, dlHp[2] = {}, dlDip = 1, dlMix0 = 0; int dlRoute = 0, dlFilter = 0; Echo echo[2][2];
    Line rv[8], pre[2]; Lanes diff[kRounds]; float base[8] = {}, lp[8] = {}, rvPos = 0, rvPos2 = .3f, rvSize = 1, rvShelf[2][2] = {}, rvLen[8] = {}, rvIn[2] = {}, rvCut[2] = {}; int reach[kRounds][8] = {}, rvPre = 1; bool rvFresh = true;
};


} // namespace jousimies::dsp::fx

#if defined(__clang__)
 #pragma clang diagnostic pop
#elif defined(__GNUC__)
 #pragma GCC diagnostic pop
#elif defined(_MSC_VER)
 #pragma warning(pop)
#endif
