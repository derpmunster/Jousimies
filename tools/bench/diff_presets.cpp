/*
  ==============================================================================
    Jousimies - tools/bench/diff_presets.cpp

    How far are two engines apart? Plays the same chord with every preset of a
    bank on both and tells the largest difference, in dB of the sound's own peak.
    For a change that saves work and may round differently: hash_presets.cpp says
    only that something is different, this says how much.

    The file is compiled three times: with the old engine, with the new one, and
    once more for the part that compares.

      git worktree add /tmp/old <commit>
      g++ -std=c++20 -O2 -I/tmp/old -Djousimies=jousimies_old -DSIDE=playOld -c tools/bench/diff_presets.cpp -o build/diff_old.o
      g++ -std=c++20 -O2 -I. -DSIDE=playNew -c tools/bench/diff_presets.cpp -o build/diff_new.o
      g++ -std=c++20 -O2 tools/bench/diff_presets.cpp build/diff_old.o build/diff_new.o -o build/diff_presets -lpthread
      build/diff_presets Presets/Factory.jbank [limit in dB, default -100]
  ==============================================================================
*/
#ifdef SIDE

#include "Tests/PresetLoader.h"
#include <memory>

/** What one engine makes of a preset: left and right by turns. An empty name at the end of the bank. */
std::vector<float> SIDE (const char* bankFile, size_t index, std::string& name)
{
    using namespace jousimies::dsp;
    static const auto bank = jousimies::presets::readBank (bankFile);
    if (index >= bank.size()) { name.clear(); return {}; }
    name = bank[index].name;

    constexpr double kSampleRate = 48000.0, kBpm = 120.0;
    constexpr int    kBlock = 256, kChord[] = { 48, 55, 60, 64, 72 };
    constexpr long   kTotal = (long) (1.8 * kSampleRate), kKeysUp = (long) (1.3 * kSampleRate);
    auto e = std::make_unique<JousimiesEngine>();
    e->prepare (kSampleRate);
    e->setParameters (jousimies::presets::parametersFrom (bank[index].text), true);
    for (int k = 0; k < 5; ++k) e->noteOn ((NoteKey) (k + 1), kChord[k], 0.5f + 0.1f * (float) k);

    std::vector<float> out;
    double beat = 0.0;
    bool down = true;
    for (long done = 0; done < kTotal; done += kBlock)
    {
        if (down && done >= kKeysUp) { for (int k = 0; k < 5; ++k) e->noteOff ((NoteKey) (k + 1)); down = false; }
        float l[kBlock], r[kBlock];
        e->setTransport (kBpm, beat, true);
        e->render (l, r, kBlock);
        beat += kBlock / kSampleRate * kBpm / 60.0;
        for (int i = 0; i < kBlock; ++i) { out.push_back (l[i]); out.push_back (r[i]); }
    }
    return out;
}

#else

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

std::vector<float> playOld (const char* bankFile, size_t index, std::string& name);
std::vector<float> playNew (const char* bankFile, size_t index, std::string& name);

int main (int argc, char** argv)
{
    if (argc < 2) { std::fprintf (stderr, "usage: diff_presets <bank.jbank> [limit in dB]\n"); return 2; }
    const double limit = argc > 2 ? std::atof (argv[2]) : -100.0;
    struct Row { std::string name; double under = -999.0; };
    std::vector<Row> rows (4096);
    std::atomic<size_t> next { 0 }, last { rows.size() };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < std::max (1u, std::thread::hardware_concurrency()); ++t)
        pool.emplace_back ([&]
        {
            for (size_t i = next++; i < last; i = next++)
            {
                std::string name, other;
                const auto a = playOld (argv[1], i, name), b = playNew (argv[1], i, other);
                if (name.empty()) { size_t end = last; while (i < end && ! last.compare_exchange_weak (end, i)) {} return; }
                double peak = 0.0, apart = 0.0;
                for (size_t j = 0; j < a.size(); ++j)
                {
                    peak  = std::max (peak,  std::abs ((double) a[j]));
                    apart = std::max (apart, std::abs ((double) a[j] - (double) b[j]));
                }
                rows[i] = { name, apart > 0.0 ? 20.0 * std::log10 (apart / std::max (peak, 1.0e-9)) : -999.0 };
            }
        });
    for (auto& t : pool) t.join();
    rows.resize (last);
    std::stable_sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b) { return a.under > b.under; });

    size_t same = 0, over = 0;
    for (auto& r : rows)
    {
        if (r.under <= -999.0) { ++same; continue; }
        if (r.under > limit) ++over;
        std::printf ("%8.1f dB  %s\n", r.under, r.name.c_str());
    }
    std::printf ("%zu presets: %zu the same samples, %zu within %g dB, %zu further apart\n", rows.size(), same, rows.size() - same - over, limit, over);
    return over > 0 ? 1 : 0;
}

#endif
