/*
  ==============================================================================
    Jousimies - Tests/DenormalsOff.h

    The plugin plays the engine with denormal numbers switched off
    (juce::ScopedNoDenormals around every block, in the processor and in the
    FL Studio wrapper): what is too small for a float's full precision counts
    as nothing, and a silence costs no more than a sound.

    The tests and the bench play the engine as the compiler leaves it. What
    there is to hear is the same, sample for sample (test 33), but every tail
    that dies away is paid for: a string preset that needs 2 % of a core in a
    host twenty seconds after its last note needs over 40 % here. Whoever
    measures load, or plays through long silences, makes one of these first.
  ==============================================================================
*/
#pragma once

#include <cstdint>

#if defined (__SSE__) || defined (_M_X64) || (defined (_M_IX86_FP) && _M_IX86_FP >= 1)
 #define JOUSIMIES_DENORMALS_SSE 1
 #include <xmmintrin.h>
#endif

namespace jousimies
{

/** While one of these lives, this thread counts as the plugin does (the same two switches as JUCE sets:
    flush to zero and denormals are zero; on a Mac with Apple's own processor the one it has). */
struct DenormalsOff
{
    DenormalsOff() noexcept
    {
       #if JOUSIMIES_DENORMALS_SSE
        before = _mm_getcsr();
        _mm_setcsr (before | 0x8040u);
       #elif defined (__aarch64__)
        asm volatile ("mrs %0, fpcr" : "=r" (before));
        const uint64_t off = before | (uint64_t (1) << 24);
        asm volatile ("msr fpcr, %0" : : "r" (off));
       #endif
    }

    ~DenormalsOff() noexcept
    {
       #if JOUSIMIES_DENORMALS_SSE
        _mm_setcsr (before);
       #elif defined (__aarch64__)
        asm volatile ("msr fpcr, %0" : : "r" (before));
       #endif
    }

    DenormalsOff (const DenormalsOff&) = delete;
    DenormalsOff& operator= (const DenormalsOff&) = delete;

    /** False where this computer has no such switch: everything is then played as the tests play it. */
    static constexpr bool works =
       #if JOUSIMIES_DENORMALS_SSE || defined (__aarch64__)
        true;
       #else
        false;
       #endif

private:
   #if JOUSIMIES_DENORMALS_SSE
    unsigned int before = 0;
   #else
    uint64_t before = 0;
   #endif
};

} // namespace jousimies
