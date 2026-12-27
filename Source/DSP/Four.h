/*
  ==============================================================================
    Jousimies - Four.h

    Four numbers at once.

    Most loops of the engine are left to the compiler, which works out several
    voices or resonances in one go wherever it can. Not every compiler can do it
    everywhere: the players behind a section and their stage took half as much
    time again on Windows as on Linux, and twice as much as on a Mac. Loops as
    busy as those are written with Four instead, and are equally fast everywhere.

    It counts exactly like four floats one after the other. A loop that is written
    with it gives the same samples as before as long as every sum is made in the
    same order.
  ==============================================================================
*/
#pragma once

#if defined (__SSE2__) || defined (_M_X64) || (defined (_M_IX86_FP) && _M_IX86_FP >= 2)
 #define JOUSIMIES_FOUR_SSE 1
 #include <emmintrin.h>
#elif defined (__aarch64__) || defined (_M_ARM64)
 #define JOUSIMIES_FOUR_NEON 1
 #include <arm_neon.h>
#else
 #include <cmath>
#endif

namespace jousimies::dsp
{

struct Four
{
    static constexpr int kSize = 4;

   #if JOUSIMIES_FOUR_SSE
    __m128 v;
    Four() noexcept = default;
    Four (__m128 x) noexcept : v (x) {}
    Four (float x) noexcept : v (_mm_set1_ps (x)) {}
    static Four of (float a, float b, float c, float d) noexcept { return _mm_setr_ps (a, b, c, d); }
    static Four from (const float* p) noexcept { return _mm_loadu_ps (p); }
    void to (float* p) const noexcept          { _mm_storeu_ps (p, v); }
    friend Four operator+ (Four a, Four b) noexcept { return _mm_add_ps (a.v, b.v); }
    friend Four operator- (Four a, Four b) noexcept { return _mm_sub_ps (a.v, b.v); }
    friend Four operator* (Four a, Four b) noexcept { return _mm_mul_ps (a.v, b.v); }
    friend Four operator/ (Four a, Four b) noexcept { return _mm_div_ps (a.v, b.v); }
    /** Without its sign. */
    friend Four abs (Four a) noexcept { return _mm_andnot_ps (_mm_set1_ps (-0.0f), a.v); }
    /** Without what comes after the point, as (float) (int) x does it. */
    friend Four whole (Four a) noexcept { return _mm_cvtepi32_ps (_mm_cvttps_epi32 (a.v)); }
    /** Nothing in the place of those that are smaller than that, whatever their sign. */
    friend Four unlessUnder (Four least, Four a) noexcept { return _mm_and_ps (a.v, _mm_cmpnlt_ps (abs (a).v, least.v)); }
    friend Four lesser (Four a, Four b) noexcept  { return _mm_min_ps (a.v, b.v); }
    friend Four greater (Four a, Four b) noexcept { return _mm_max_ps (a.v, b.v); }
    friend Four root (Four a) noexcept { return _mm_sqrt_ps (a.v); }
    /** x where a is under b, nothing elsewhere. */
    friend Four whereUnder (Four a, Four b, Four x) noexcept { return _mm_and_ps (_mm_cmplt_ps (a.v, b.v), x.v); }
    /** The sum of each: the first of the four is that of a. */
    static Four sums (Four a, Four b, Four c, Four d) noexcept
    {
        _MM_TRANSPOSE4_PS (a.v, b.v, c.v, d.v);
        return _mm_add_ps (_mm_add_ps (a.v, b.v), _mm_add_ps (c.v, d.v));
    }

   #elif JOUSIMIES_FOUR_NEON
    float32x4_t v;
    Four() noexcept = default;
    Four (float32x4_t x) noexcept : v (x) {}
    Four (float x) noexcept : v (vdupq_n_f32 (x)) {}
    static Four of (float a, float b, float c, float d) noexcept { const float x[4] { a, b, c, d }; return vld1q_f32 (x); }
    static Four from (const float* p) noexcept { return vld1q_f32 (p); }
    void to (float* p) const noexcept          { vst1q_f32 (p, v); }
    friend Four operator+ (Four a, Four b) noexcept { return vaddq_f32 (a.v, b.v); }
    friend Four operator- (Four a, Four b) noexcept { return vsubq_f32 (a.v, b.v); }
    friend Four operator* (Four a, Four b) noexcept { return vmulq_f32 (a.v, b.v); }
    friend Four operator/ (Four a, Four b) noexcept { return vdivq_f32 (a.v, b.v); }
    friend Four abs (Four a) noexcept   { return vabsq_f32 (a.v); }
    friend Four whole (Four a) noexcept { return vcvtq_f32_s32 (vcvtq_s32_f32 (a.v)); }
    friend Four unlessUnder (Four least, Four a) noexcept { return vbslq_f32 (vcltq_f32 (vabsq_f32 (a.v), least.v), vdupq_n_f32 (0.0f), a.v); }
    friend Four lesser (Four a, Four b) noexcept  { return vminq_f32 (a.v, b.v); }
    friend Four greater (Four a, Four b) noexcept { return vmaxq_f32 (a.v, b.v); }
    friend Four root (Four a) noexcept { return vsqrtq_f32 (a.v); }
    friend Four whereUnder (Four a, Four b, Four x) noexcept { return vbslq_f32 (vcltq_f32 (a.v, b.v), x.v, vdupq_n_f32 (0.0f)); }
    static Four sums (Four a, Four b, Four c, Four d) noexcept { return vpaddq_f32 (vpaddq_f32 (a.v, b.v), vpaddq_f32 (c.v, d.v)); }

   #else
    float v[4];
    Four() noexcept = default;
    Four (float x) noexcept : v { x, x, x, x } {}
    Four (float a, float b, float c, float d) noexcept : v { a, b, c, d } {}
    static Four of (float a, float b, float c, float d) noexcept { return { a, b, c, d }; }
    static Four from (const float* p) noexcept { return { p[0], p[1], p[2], p[3] }; }
    void to (float* p) const noexcept          { for (int i = 0; i < 4; ++i) p[i] = v[i]; }
    friend Four operator+ (Four a, Four b) noexcept { return { a.v[0] + b.v[0], a.v[1] + b.v[1], a.v[2] + b.v[2], a.v[3] + b.v[3] }; }
    friend Four operator- (Four a, Four b) noexcept { return { a.v[0] - b.v[0], a.v[1] - b.v[1], a.v[2] - b.v[2], a.v[3] - b.v[3] }; }
    friend Four operator* (Four a, Four b) noexcept { return { a.v[0] * b.v[0], a.v[1] * b.v[1], a.v[2] * b.v[2], a.v[3] * b.v[3] }; }
    friend Four operator/ (Four a, Four b) noexcept { return { a.v[0] / b.v[0], a.v[1] / b.v[1], a.v[2] / b.v[2], a.v[3] / b.v[3] }; }
    friend Four abs (Four a) noexcept   { return { std::abs (a.v[0]), std::abs (a.v[1]), std::abs (a.v[2]), std::abs (a.v[3]) }; }
    friend Four whole (Four a) noexcept { return { (float) (int) a.v[0], (float) (int) a.v[1], (float) (int) a.v[2], (float) (int) a.v[3] }; }
    friend Four unlessUnder (Four least, Four a) noexcept
    {
        for (int i = 0; i < 4; ++i) if (std::abs (a.v[i]) < least.v[i]) a.v[i] = 0.0f;
        return a;
    }
    friend Four lesser (Four a, Four b) noexcept  { for (int i = 0; i < 4; ++i) if (b.v[i] < a.v[i]) a.v[i] = b.v[i]; return a; }
    friend Four greater (Four a, Four b) noexcept { for (int i = 0; i < 4; ++i) if (b.v[i] > a.v[i]) a.v[i] = b.v[i]; return a; }
    friend Four root (Four a) noexcept { return { std::sqrt (a.v[0]), std::sqrt (a.v[1]), std::sqrt (a.v[2]), std::sqrt (a.v[3]) }; }
    friend Four whereUnder (Four a, Four b, Four x) noexcept { for (int i = 0; i < 4; ++i) if (! (a.v[i] < b.v[i])) x.v[i] = 0.0f; return x; }
    static Four sums (Four a, Four b, Four c, Four d) noexcept
    {
        const auto of = [] (const Four& x) { return (x.v[0] + x.v[1]) + (x.v[2] + x.v[3]); };
        return { of (a), of (b), of (c), of (d) };
    }
   #endif

    /** The four of them added up, from the first to the last. */
    float sum() const noexcept
    {
        float x[4];
        to (x);
        return x[0] + x[1] + x[2] + x[3];
    }
};

/** Four generators of chance side by side (Marsaglia's xorshift): four numbers from -1 to 1 at a time, the same on every computer. */
struct FourRandom
{
    unsigned seeds[4] { 0x3C6EF372u, 0xA54FF53Au, 0x510E527Fu, 0x9B05688Cu };

    /** Of the generator i. (It must not be nothing: that is where it would stay.) */
    void setSeed (int i, unsigned s) noexcept { seeds[i] = s != 0u ? s : 1u; }

    Four nextBipolar() noexcept
    {
       #if JOUSIMIES_FOUR_SSE
        __m128i x = _mm_loadu_si128 (reinterpret_cast<const __m128i*> (seeds));
        x = _mm_xor_si128 (x, _mm_slli_epi32 (x, 13));
        x = _mm_xor_si128 (x, _mm_srli_epi32 (x, 17));
        x = _mm_xor_si128 (x, _mm_slli_epi32 (x, 5));
        _mm_storeu_si128 (reinterpret_cast<__m128i*> (seeds), x);
        return Four (_mm_cvtepi32_ps (x)) * Four (1.0f / 2147483648.0f);
       #else
        float out[4];
        for (int i = 0; i < 4; ++i)
        {
            auto& x = seeds[i];
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            out[i] = (float) (int) x * (1.0f / 2147483648.0f);
        }
        return Four::from (out);
       #endif
    }
};

} // namespace jousimies::dsp
