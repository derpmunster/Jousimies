/*
  ==============================================================================
    Jousimies - tools/preset_stats.cpp

    Plays one chord through every preset of a bank and writes what it measures
    to a CSV file. tools/make_presets.py reads it to level the factory presets
    (every preset about as loud as the next) and to check their balance.

      g++ -std=c++20 -O2 tools/preset_stats.cpp -o /tmp/preset_stats -lpthread
      /tmp/preset_stats Presets/Factory.jbank /tmp/stats.csv

    Columns: name, peak dB, loudness dB (the loudest 0.2 s of a held C minor
    chord), low % (the share of the energy below 180 Hz), bright Hz (where the
    weight of the spectrum sits), attack s (to half the level), move (how much
    the brightness changes while the chord is held, 0 = not at all).
  ==============================================================================
*/
#include "../Tests/PresetLoader.h"
#include <atomic>
#include <cstdio>
#include <thread>

using namespace jousimies::dsp;
namespace presets = jousimies::presets;

namespace
{
constexpr double kRate = 48000.0;

struct Stats { double peakDb = -200, loudDb = -200, lowPercent = 0, brightHz = 0, attack = 0, move = 0; bool finite = true; };

void render (JousimiesEngine& e, double seconds, std::vector<float>& l, std::vector<float>& r, double& beat)
{
    const int block = 256;
    const int total = (int) (seconds * kRate);
    float bl[block], br[block];
    for (int done = 0; done < total; done += block)
    {
        const int n = std::min (block, total - done);
        e.setTransport (120.0, beat, true);
        e.render (bl, br, n);
        beat += (double) n / kRate * 2.0;
        l.insert (l.end(), bl, bl + n);
        r.insert (r.end(), br, br + n);
    }
}

Stats measure (const presets::BankPreset& bp)
{
    auto p = presets::parametersFrom (bp.text);
    p.bowshots.on = 0;
    auto engine = std::make_unique<JousimiesEngine>();
    auto& e = *engine;
    e.prepare (kRate);
    e.setParameters (p, true);
    std::vector<float> L, R;
    double beat = 0.0;
    const int chord[4] = { 48, 51, 55, 60 };
    for (int n = 0; n < 4; ++n) e.noteOn ((NoteKey) (1 + n), chord[n], 0.7f);
    render (e, 4.0, L, R, beat);
    const size_t held = L.size();
    for (int n = 0; n < 4; ++n) e.noteOff ((NoteKey) (1 + n));
    render (e, 1.0, L, R, beat);

    Stats s;
    float peak = 0.0f;
    for (size_t i = 0; i < L.size(); ++i)
    {
        s.finite = s.finite && std::isfinite (L[i]) && std::isfinite (R[i]);
        peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i])));
    }
    s.peakDb = 20.0 * std::log10 (std::max (1e-9f, peak));

    const size_t win = (size_t) (0.2 * kRate);
    double best = 0.0;
    std::vector<double> brights;
    for (size_t from = 0; from + win <= held; from += win / 2)
    {
        double sum = 0, diff = 0;
        for (size_t i = from; i < from + win; ++i)
        {
            const double m = 0.5 * ((double) L[i] + R[i]);
            const double before = i > 0 ? 0.5 * ((double) L[i - 1] + R[i - 1]) : 0.0;
            sum += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
            diff += (m - before) * (m - before);
        }
        best = std::max (best, std::sqrt (sum / (double) win));
        if (sum > 1e-9) brights.push_back (kRate / (2.0 * 3.14159265) * std::sqrt (diff / sum));
    }
    s.loudDb = 20.0 * std::log10 (std::max (1e-9, best));

    // Low share: two one-pole lowpasses at 180 Hz in a row.
    {
        const double k = 1.0 - std::exp (-2.0 * 3.14159265 * 180.0 / kRate);
        double a = 0, b = 0, low = 0, all = 0;
        for (size_t i = 0; i < held; ++i)
        {
            const double m = 0.5 * ((double) L[i] + R[i]);
            a += k * (m - a); b += k * (a - b);
            low += b * b; all += m * m;
        }
        s.lowPercent = 100.0 * low / std::max (1e-12, all);
    }
    if (! brights.empty())
    {
        double mean = 0; for (double b : brights) mean += b; mean /= (double) brights.size();
        double var = 0;  for (double b : brights) var += (b - mean) * (b - mean);
        s.brightHz = mean;
        s.move = std::sqrt (var / (double) brights.size()) / std::max (1.0, mean);
    }
    // Attack: when a 20 ms level first reaches half of its highest.
    {
        const size_t hop = (size_t) (0.02 * kRate);
        std::vector<double> env;
        for (size_t from = 0; from + hop <= held; from += hop)
        {
            double sum = 0;
            for (size_t i = from; i < from + hop; ++i) sum += (double) L[i] * L[i] + (double) R[i] * R[i];
            env.push_back (std::sqrt (sum / (double) hop));
        }
        const double top = *std::max_element (env.begin(), env.end());
        for (size_t i = 0; i < env.size(); ++i)
            if (env[i] >= 0.5 * top) { s.attack = (double) i * 0.02; break; }
    }
    return s;
}
}

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("usage: preset_stats <bank.jbank> <out.csv>\n"); return 2; }
    const auto bank = presets::readBank (argv[1]);
    if (bank.empty()) { std::printf ("no presets in %s\n", argv[1]); return 1; }

    std::vector<Stats> stats (bank.size());
    std::atomic<size_t> next { 0 };
    const unsigned threads = std::max (1u, std::thread::hardware_concurrency());
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threads; ++t)
        pool.emplace_back ([&]
        {
            for (size_t i = next++; i < bank.size(); i = next++)
                stats[i] = measure (bank[i]);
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
