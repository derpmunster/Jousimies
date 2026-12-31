/*
  ==============================================================================
    Jousimies - ChantScore.h

    Four bars for four voices, for whoever wants to begin a choral arrangement: what
    "To piano roll" writes into FL Studio, and what other hosts get as a MIDI file.
    They show what the words can do:

                  1          2          3            4
      sopranos    word 1     word 2     word 3 (2x)  the last word
      altos       word 1     word 2     a vowel      the last word
      tenors      word 1     another vowel, held     the last word
      basses      word 1     the same one            the last word

    The music is A minor, F, D minor over F and E, which leads back to the beginning.
    Where one word at a time is all there can be (in turn, by low keys), everybody
    sings every word together, over the same chords.
  ==============================================================================
*/
#pragma once

#include "BowshotsMidi.h"
#include "Chants.h"

namespace jousimies::dsp
{

/** Those bars, in beats from their beginning, for these words and the way a key gets its word. oneSyllable: a key sings no more than that,
    so a word has as many notes as syllables. */
inline std::vector<BowMidiEvent> chantScore (const ChantVerse& verse, WordsBy by, bool oneSyllable)
{
    std::vector<BowMidiEvent> notes;
    if (verse.count == 0) return notes;

    // Who sings what. The vowels lie under the others: without any, two more words do so.
    const int count = verse.count;
    const auto isVowel = [&] (int which) { return isHeldVowel (verse.word[which]); };
    int low = -1, high = -1, last = -1;
    for (int i = 0; i < count; ++i)
    {
        if (isVowel (i)) { if (high < 0) high = i; low = i; }
        else if (last < 0 || verse.turn[last] != 7) last = i;            // (the eighth place is where a verse ends)
    }
    const int second = std::min (1, count - 1), third = std::min (2, count - 1);
    if (last < 0) last = count - 1;
    if (low < 0)  { low = std::min (3, count - 1); high = std::min (4, count - 1); }

    constexpr float kSings = 0.8f, kAccompanies = 0.7f;
    const auto add = [&] (double at, double lasts, int note, float loud, int which)
    {
        const int syllables = oneSyllable ? verse.syllables (which) : 1, colour = by == WordsBy::colour ? verse.turn[which] : 0;
        for (int i = 0; i < syllables; ++i) notes.push_back ({ at + lasts * i / syllables, lasts / syllables, note, loud, colour });
    };
    constexpr int kChords[5][4] = { { 45, 60, 64, 69 }, { 41, 57, 65, 72 }, { 41, 57, 62, 74 }, { 41, 57, 62, 71 }, { 40, 59, 64, 68 } };      // (basses to sopranos)
    constexpr double kBegins[5] = { 0.0, 4.0, 8.0, 10.0, 12.0 }, kLasts[5] = { 4.0, 4.0, 2.0, 2.0, 3.5 };                                     // (before the first bar comes round again everybody breathes)

    if (by == WordsBy::colour)
    {
        for (const int note : kChords[0]) add (kBegins[0], kLasts[0], note, kSings, 0);
        for (int part = 0; part < 2; ++part)
        {
            add (kBegins[1], 8.0, kChords[1][part], kAccompanies, low);
            add (kBegins[1], kLasts[1], kChords[1][part + 2], kSings, second);
        }
        add (kBegins[2], 4.0, kChords[2][2], kAccompanies, high);
        for (const int chord : { 2, 3 }) add (kBegins[chord], kLasts[chord], kChords[chord][3], kSings, third);
        for (const int note : kChords[4]) add (kBegins[4], kLasts[4], note, kSings, last);
        return notes;
    }
    const int called[5] = { 0, second, third, third, last };
    for (int c = 0; c < 5; ++c)
    {
        const int which = by == WordsBy::lowKeys ? called[c] : c % count;            // (in turn it is the next one, whatever anybody writes)
        if (by == WordsBy::lowKeys) notes.push_back ({ kBegins[c], kLasts[c], ChantVerse::kLowKeys + verse.turn[which], kSings });
        for (const int note : kChords[c]) add (kBegins[c], kLasts[c], note, kSings, which);
    }
    return notes;
}

} // namespace jousimies::dsp
