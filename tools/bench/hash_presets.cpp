/*
  ==============================================================================
    Jousimies - tools/bench/hash_presets.cpp

    One line per preset of a bank: a hash of what the engine plays for a fixed
    chord, its level and the preset's name. Build it before a change and once
    more after it: where the lines are equal, the presets sound the same, sample
    for sample.

      g++ -std=c++20 -O2 -I. tools/bench/hash_presets.cpp -o build/hash_presets -lpthread       (from the root of the repository)
      build/hash_presets Presets/Factory.jbank > before.txt
  ==============================================================================
*/
#include "Tests/PresetLoader.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <thread>

using namespace jousimies::dsp;
namespace presets = jousimies::presets;

struct Heard { uint64_t hash = 0xcbf29ce484222325ull; double levelDb = 0.0; };

static Heard listenTo (const presets::BankPreset& preset)
{
    constexpr double kSampleRate = 48000.0, kBpm = 120.0;
    constexpr int    kBlock = 256, kChord[] = { 48, 55, 60, 64, 72 };
    constexpr long   kTotal = (long) (1.8 * kSampleRate), kKeysUp = (long) (1.3 * kSampleRate);

    auto e = std::make_unique<JousimiesEngine>();
    e->prepare (kSampleRate);
    e->setParameters (presets::parametersFrom (preset.text), true);
    for (int k = 0; k < 5; ++k) e->noteOn ((NoteKey) (k + 1), kChord[k], 0.5f + 0.1f * (float) k);

    Heard heard;
    double sum = 0.0, beat = 0.0;
    long samples = 0;
    bool down = true;
    for (long done = 0; done < kTotal; done += kBlock)
    {
        if (down && done >= kKeysUp) { for (int k = 0; k < 5; ++k) e->noteOff ((NoteKey) (k + 1)); down = false; }
        float l[kBlock], r[kBlock];
        e->setTransport (kBpm, beat, true);
        e->render (l, r, kBlock);
        beat += kBlock / kSampleRate * kBpm / 60.0;
        for (int i = 0; i < kBlock; ++i)
            for (const float v : { l[i], r[i] })
            {
                uint32_t bits; std::memcpy (&bits, &v, 4);
                for (int b = 0; b < 4; ++b) heard.hash = (heard.hash ^ ((bits >> (8 * b)) & 0xffu)) * 0x100000001b3ull;
                sum += (double) v * v; ++samples;
            }
    }
    heard.levelDb = 10.0 * std::log10 (sum / (double) samples + 1e-20);
    return heard;
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::fprintf (stderr, "usage: hash_presets <bank.jbank>\n"); return 2; }
    const auto bank = presets::readBank (argv[1]);
    std::vector<Heard> heard (bank.size());
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < std::max (1u, std::thread::hardware_concurrency()); ++t)
        pool.emplace_back ([&] { for (size_t i = next++; i < bank.size(); i = next++) heard[i] = listenTo (bank[i]); });
    for (auto& t : pool) t.join();
    for (size_t i = 0; i < bank.size(); ++i)
        std::printf ("%016llx %7.2f %s\n", (unsigned long long) heard[i].hash, heard[i].levelDb, bank[i].name.c_str());
    return 0;
}
