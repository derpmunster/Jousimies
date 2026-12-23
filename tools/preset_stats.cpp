/*
  ==============================================================================
    Jousimies - tools/preset_stats.cpp

    Plays one chord through every preset of a bank (six through one that chants)
    and writes what it measures to a CSV file. tools/make_presets.py reads it to
    level the factory presets (every preset about as loud as the next) and to check
    their balance.

      g++ -std=c++20 -O2 tools/preset_stats.cpp -o /tmp/preset_stats -lpthread
      /tmp/preset_stats Presets/Factory.jbank /tmp/stats.csv

    Columns: name, peak dB, loudness dB (the loudest 0.2 s of a held C minor
    chord; violins alone an octave higher, basses alone an octave lower), low %
    (the share of the energy below 180 Hz), bright Hz (where the
    weight of the spectrum sits), attack s (to half the level), move (how much
    the brightness changes while the chord is held, 0 = not at all).
  ==============================================================================
*/
#include "../Tests/PresetStats.h"
#include <atomic>
#include <cstdio>
#include <thread>

namespace presets = jousimies::presets;

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("usage: preset_stats <bank.jbank> <out.csv>\n"); return 2; }
    const auto bank = presets::readBank (argv[1]);
    if (bank.empty()) { std::printf ("no presets in %s\n", argv[1]); return 1; }

    std::vector<presets::Stats> stats (bank.size());
    std::atomic<size_t> next { 0 };
    const unsigned threads = std::max (1u, std::thread::hardware_concurrency());
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threads; ++t)
        pool.emplace_back ([&]
        {
            for (size_t i = next++; i < bank.size(); i = next++)
                stats[i] = presets::measure (bank[i]);
        });
    for (auto& t : pool) t.join();

    FILE* f = std::fopen (argv[2], "w");
    if (f == nullptr) { std::printf ("cannot write %s\n", argv[2]); return 1; }
    std::fprintf (f, "name\tpeakDb\tloudDb\tlowPercent\tbrightHz\tattack\tmove\tfinite\n");
    for (size_t i = 0; i < bank.size(); ++i)
        std::fprintf (f, "%s\t%.2f\t%.2f\t%.2f\t%.0f\t%.2f\t%.3f\t%d\n", bank[i].name.c_str(), stats[i].peakDb, stats[i].loudDb,
                      stats[i].lowPercent, stats[i].brightHz, stats[i].attack, stats[i].move, stats[i].finite ? 1 : 0);
    std::fclose (f);
    std::printf ("%zu presets measured\n", bank.size());
    return 0;
}
