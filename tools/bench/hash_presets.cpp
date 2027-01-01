/*
  ==============================================================================
    Jousimies - tools/bench/hash_presets.cpp

    One line per preset of a bank: a hash of what the engine plays for a fixed
    chord, its level and the preset's name. Build it before a change and once
    more after it: where the lines are equal, the presets sound the same, sample
    for sample.

      g++ -std=c++20 -O2 -I. tools/bench/hash_presets.cpp -o build/hash_presets -lpthread       (from the root of the repository)
      build/hash_presets Presets/Factory.jbank > before.txt
      build/hash_presets Presets/Factory.jbank phrases > before2.txt        every preset plays eight seconds of its own Bowshot instead
      build/hash_presets Presets/Factory.jbank keys > before3.txt           one key after the other, soft, middle and hard, from the lows up: for the hits, where keys that are struck together share the players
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

static Heard listenTo (const presets::BankPreset& preset, bool phrase, bool alone)
{
    constexpr double kSampleRate = 48000.0, kBpm = 120.0;
    constexpr int    kBlock = 256, kChord[] = { 48, 55, 60, 64, 72 };
    constexpr int    kAlone[] = { 38, 50, 57, 62, 74 };                     // (each soft, middle and hard)
    const long kTotal = (long) ((phrase ? 8.5 : alone ? 9.0 : 1.8) * kSampleRate), kKeysUp = (long) ((phrase ? 8.0 : 1.3) * kSampleRate), kStep = 36 * kBlock * 3, kDown = 18 * kBlock * 3;

    auto e = std::make_unique<JousimiesEngine>();
    e->prepare (kSampleRate);
    auto p = presets::parametersFrom (preset.text);
    if (phrase) p.bowshots.on = 1;
    e->setParameters (p, true);
    if (phrase) { e->setTransport (kBpm, 0.0, true); e->noteOn (1, 60, 0.78f); }
    else if (! alone) for (int k = 0; k < 5; ++k) e->noteOn ((NoteKey) (k + 1), kChord[k], 0.5f + 0.1f * (float) k);

    Heard heard;
    double sum = 0.0, beat = 0.0;
    long samples = 0;
    bool down = true;
    for (long done = 0; done < kTotal; done += kBlock)
    {
        if (alone)
        {
            const long i = done / kStep; const NoteKey key = (NoteKey) (i + 1);
            if (i < 15 && done % kStep == 0) e->noteOn (key, kAlone[i / 3], 0.35f + 0.325f * (float) (i % 3));
            if (i < 15 && done % kStep == kDown) e->noteOff (key);
        }
        else if (down && done >= kKeysUp) { for (int k = 0; k < 5; ++k) e->noteOff ((NoteKey) (k + 1)); down = false; }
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
    if (argc < 2) { std::fprintf (stderr, "usage: hash_presets <bank.jbank> [phrases|keys]\n"); return 2; }
    const auto bank = presets::readBank (argv[1]);
    const bool phrases = argc > 2 && std::strcmp (argv[2], "phrases") == 0, alone = argc > 2 && ! phrases;
    std::vector<Heard> heard (bank.size());
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < std::max (1u, std::thread::hardware_concurrency()); ++t)
        pool.emplace_back ([&] { for (size_t i = next++; i < bank.size(); i = next++) heard[i] = listenTo (bank[i], phrases, alone); });
    for (auto& t : pool) t.join();
    for (size_t i = 0; i < bank.size(); ++i)
        std::printf ("%016llx %7.2f %s\n", (unsigned long long) heard[i].hash, heard[i].levelDb, bank[i].name.c_str());
    return 0;
}
