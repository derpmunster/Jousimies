// Plays shouts of Source/DSP/Shouts.h without the synth: shout OUT.wav take key velocity seconds-the-key-is-held name=value ...
//   g++ -std=c++20 -O2 -I. tools/bench/shouts/shout.cpp -o build/shout
#define JOUSIMIES_SETTLING_SHOUTS 1
#include "Source/DSP/Shouts.h"
#include "Tests/DenormalsOff.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <memory>
#include <string>
using namespace jousimies::dsp;
int main (int argc, char** argv)
{
    const jousimies::DenormalsOff off;
    if (argc < 6) return 1;
    ShoutParams p; float rate = 48000.0f;
    for (int i = 6; i < argc; ++i)
    {
        const std::string a = argv[i]; const auto e = a.find ('='); const std::string k = a.substr (0, e); const float v = (float) std::atof (a.c_str() + e + 1);
        if (k == "kind") p.kind = (int) v; else if (k == "says") p.says = (int) v; else if (k == "people") p.people = (int) v; else if (k == "force") p.force = v;
        else if (k == "rough") p.rough = v; else if (k == "breaks") p.breaks = v; else if (k == "travel") p.travel = v; else if (k == "length") p.length = v;
        else if (k == "air") p.air = v; else if (k == "size") p.size = v; else if (k == "width") p.width = v; else if (k == "oneShot") p.oneShot = v > 0.5f; else if (k == "rate") rate = v;
       #define KNOB(name) else if (k == #name) ShoutNote::name = v;
        KNOB (kBreathy) KNOB (kLipsOff) KNOB (kFirstUp) KNOB (kJaw) KNOB (kSecondUp) KNOB (kCut) KNOB (kShelf) KNOB (kPresses) KNOB (kFalseHz) KNOB (kRushes) KNOB (kJitter) KNOB (kWanders)
        KNOB (kQuivers) KNOB (kGives) KNOB (kShut) KNOB (kPulls) KNOB (kUneven) KNOB (kWiden) KNOB (kFold) KNOB (kEndings) KNOB (kGate) KNOB (kAirTop) KNOB (kTop)
        else { std::fprintf (stderr, "%s?\n", k.c_str()); return 1; }
    }
    auto s = std::make_unique<ShoutNote>();
    s->prepare (rate, std::atoi (argv[2]));
    s->start (p, (float) std::atof (argv[3]), (float) std::atof (argv[4]));
    const float held = (float) std::atof (argv[5]);
    std::vector<float> x; float t = 0;
    const auto from = std::chrono::steady_clock::now();
    while (! s->finished() && t < 12.0f)
    {
        float l[ShoutNote::kBlock] = {}, r[ShoutNote::kBlock] = {};
        if (t >= held) s->letGo();
        s->render (0.0f, l, r);
        for (int i = 0; i < ShoutNote::kBlock; ++i) { x.push_back (l[i]); x.push_back (r[i]); }
        t += ShoutNote::kBlock / rate;
    }
    const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - from).count();
    float most = 0; double sum = 0; for (float v : x) { most = std::max (most, std::abs (v)); sum += (double) v * v; }
    std::printf ("%.2f s, peak %.2f, rms %.3f, load %.2f %%\n", t, most, std::sqrt (sum / (double) x.size()), 100.0 * took / t);
    FILE* f = std::fopen (argv[1], "wb"); if (! f) return 1;
    const uint32_t bytes = (uint32_t) (x.size() * 4), r32 = (uint32_t) rate, bps = r32 * 8, sixteen = 16, all = 36 + bytes; const uint16_t three = 3, two = 2, eight = 8, bits = 32;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&all, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f); std::fwrite (&sixteen, 4, 1, f); std::fwrite (&three, 2, 1, f); std::fwrite (&two, 2, 1, f);
    std::fwrite (&r32, 4, 1, f); std::fwrite (&bps, 4, 1, f); std::fwrite (&eight, 2, 1, f); std::fwrite (&bits, 2, 1, f); std::fwrite ("data", 1, 4, f); std::fwrite (&bytes, 4, 1, f); std::fwrite (x.data(), 4, x.size(), f);
    std::fclose (f);
}
