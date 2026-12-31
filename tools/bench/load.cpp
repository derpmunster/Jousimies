/*
  ==============================================================================
    Jousimies - tools/bench/load.cpp

    What every preset of a bank costs the processor, played the way the plugin
    plays it (denormal numbers off, see Tests/DenormalsOff.h). One line each:

      silent   nothing has been played yet: what an instance costs by being there
      held     eight keys held
      struck   the same eight keys twice a second (0.4 s down, 0.1 s up), with
               the tails of the chords before under each
      worst    the costliest block of 256 samples of `struck`, in per cent of
               its own length

    all in per cent of one core, then how often the engine had to start itself
    clean (it never should), the category and the name. At the end the middle
    and the most of every category.

      g++ -std=c++20 -O2 -I. tools/bench/load.cpp -o build/load -lpthread       (from the root of the repository)
      build/load Presets/Factory.jbank [first] [one past the last]

    Environment: SECS=3 (the length of each), GOES=2, THREADS=1.
    The whole bank is played GOES times over and every figure is the least of
    them (every block of `struck` for itself): a computer that is busy for a
    minute reads half as much again, and a second go some minutes later does
    not meet the same minute. One thread tells the truth and takes about
    twenty minutes for the factory bank. More of them are for an order only:
    on four cores three threads read a third to nine tenths too much, the
    costly presets most.
  ==============================================================================
*/
#include "Tests/PresetLoader.h"
#include "Tests/DenormalsOff.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>

using namespace jousimies::dsp;
namespace presets = jousimies::presets;

namespace
{
    struct Cost
    {
        double silent = 1.0e9, held = 1.0e9, struck = 1.0e9;
        std::vector<double> blocks;                                      // (of `struck`: the least each block has taken)
        int restarts = 0;
        double worst (double blockSeconds) const { double most = 0.0; for (const double took : blocks) most = std::max (most, 100.0 * took / blockSeconds); return most; }
    };

    double number (const char* name, double fallback)
    {
        const char* text = std::getenv (name);
        return text != nullptr ? std::atof (text) : fallback;
    }

    constexpr double kSampleRate = 48000.0, kBpm = 120.0;
    constexpr int    kBlock = 256;

    /** Plays the three scenes once and keeps whatever was quicker than before. */
    void measure (const presets::BankPreset& preset, double seconds, Cost& cost)
    {
        enum Scene { silent, held, struck, numScenes };
        const int  blocks = (int) (seconds * kSampleRate / kBlock);
        const auto patch  = presets::parametersFrom (preset.text);
        cost.blocks.resize ((size_t) blocks, 1.0e9);
        float l[kBlock], r[kBlock];

        for (int scene = 0; scene < numScenes; ++scene)
        {
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate);
            e->setParameters (patch, true);
            double beat = 0.0, sum = 0.0;
            int  key = 1, firstKey = 1;
            bool down = false;
            for (int b = 0; b < blocks; ++b)
            {
                const double t    = b * kBlock / kSampleRate;
                const bool   want = scene == held || (scene == struck && std::fmod (t, 0.5) < 0.4);
                const auto   t0   = std::chrono::steady_clock::now();
                if (want && ! down)  { firstKey = key; for (int i = 0; i < 8; ++i) e->noteOn ((NoteKey) key++, 48 + 3 * i, 0.8f); down = true; }
                if (! want && down)  { for (int k = firstKey; k < key; ++k) e->noteOff ((NoteKey) k); down = false; }
                e->setTransport (kBpm, beat, true);
                e->render (l, r, kBlock);
                const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                beat += kBlock / kSampleRate * kBpm / 60.0;
                sum  += took;
                if (scene == struck) cost.blocks[(size_t) b] = std::min (cost.blocks[(size_t) b], took);
            }
            const double percent = 100.0 * sum / (blocks * kBlock / kSampleRate);
            double& figure = scene == silent ? cost.silent : scene == held ? cost.held : cost.struck;
            figure = std::min (figure, percent);
            cost.restarts += e->getRecoveryCount();
        }
    }

    double middleOf (std::vector<double> v) { std::sort (v.begin(), v.end()); return v.empty() ? 0.0 : v[v.size() / 2]; }
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::fprintf (stderr, "usage: load <bank.jbank> [first] [one past the last]\n"); return 2; }
    const auto   bank    = presets::readBank (argv[1]);
    const size_t first   = argc > 2 ? (size_t) std::atoi (argv[2]) : 0, last = std::min (bank.size(), argc > 3 ? (size_t) std::atoi (argv[3]) : bank.size());
    const double seconds = number ("SECS", 3.0);
    if (! jousimies::DenormalsOff::works) std::fprintf (stderr, "this computer cannot switch denormal numbers off: the figures are not what a host sees\n");

    std::vector<Cost> cost (bank.size());
    for (int go = 0; go < std::max (1, (int) number ("GOES", 2.0)); ++go)
    {
        std::atomic<size_t> next { first };
        std::vector<std::thread> pool;
        for (int t = 0; t < std::max (1, (int) number ("THREADS", 1.0)); ++t)
            pool.emplace_back ([&]
            {
                const jousimies::DenormalsOff asThePlugin;
                for (size_t i = next++; i < last; i = next++) measure (bank[i], seconds, cost[i]);
            });
        for (auto& t : pool) t.join();
    }
    constexpr double kBlockSeconds = kBlock / kSampleRate;

    std::printf ("   #  silent    held  struck   worst  restarts  category, name\n");
    std::vector<std::string> categories;
    for (size_t i = first; i < last; ++i)
    {
        std::printf ("%4zu  %6.2f  %6.2f  %6.2f  %6.1f  %d  %s, %s\n", i, cost[i].silent, cost[i].held, cost[i].struck, cost[i].worst (kBlockSeconds), cost[i].restarts, bank[i].category.c_str(), bank[i].name.c_str());
        if (std::find (categories.begin(), categories.end(), bank[i].category) == categories.end()) categories.push_back (bank[i].category);
    }
    std::printf ("\nthe middle and the most of each category (silent, held, struck, worst block):\n");
    for (const auto& category : categories)
    {
        std::vector<double> silent, held, struck, worst;
        for (size_t i = first; i < last; ++i)
            if (bank[i].category == category) { silent.push_back (cost[i].silent); held.push_back (cost[i].held); struck.push_back (cost[i].struck); worst.push_back (cost[i].worst (kBlockSeconds)); }
        auto most = [] (const std::vector<double>& v) { return *std::max_element (v.begin(), v.end()); };
        std::printf ("%-18s %4zu   %5.2f %5.2f   %5.2f %5.2f   %5.2f %5.2f   %5.1f %5.1f\n", category.c_str(), silent.size(),
                     middleOf (silent), most (silent), middleOf (held), most (held), middleOf (struck), most (struck), middleOf (worst), most (worst));
    }
    return 0;
}
