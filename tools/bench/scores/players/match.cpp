// Plays one part of a piece with one sound, any of its parameters changed, for the comparison with a recorded player.
//
//   g++ -std=c++20 -O2 -I. tools/bench/scores/players/match.cpp -o /tmp/match -lpthread
//   /tmp/match Presets/Factory.jbank "<sound>" part.txt out.f32 [parameter=value ...]
//
// part.txt: lines "n <second> <seconds long> <key> <velocity 0..1>", "l <second> <level 0..1>" (the expression of the part)
// and "e <second>" (the end). out.f32: mono, 48 kHz, 32-bit floats; second 0 of the part is its first sample.
#include "Source/DSP/JousimiesEngine.h"
#include "Tests/PresetLoader.h"
#include "Tests/DenormalsOff.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace jousimies::dsp;
namespace presets = jousimies::presets;

int main (int argc, char** argv)
{
    if (argc < 5) { std::printf ("match <bank> <sound> <part.txt> <out.f32> [parameter=value ...]\n"); return 1; }
    const jousimies::DenormalsOff off;
    const presets::BankPreset* found = nullptr;
    const auto bank = presets::readBank (argv[1]);
    for (const auto& p : bank) if (p.name == argv[2]) found = &p;
    if (found == nullptr) { std::printf ("%s is not in the bank\n", argv[2]); return 1; }
    auto values = presets::valuesOf (found->text);
    for (int i = 5; i < argc; ++i)
        if (const std::string a = argv[i]; a.find ('=') != std::string::npos) values[a.substr (0, a.find ('='))] = std::stof (a.substr (a.find ('=') + 1));

    struct Ev { double at; int type; int index; float v; };
    struct Note { double at, len; int key; float vel; };
    std::vector<Note> notes; std::vector<Ev> evs; double end = 0.0;
    std::ifstream f (argv[3]); std::string line;
    while (std::getline (f, line))
    {
        std::istringstream s (line); char kind = 0; s >> kind;
        if (kind == 'n') { Note n; s >> n.at >> n.len >> n.key >> n.vel; evs.push_back ({ n.at, 2, (int) notes.size(), 0.0f }); evs.push_back ({ n.at + n.len, 1, (int) notes.size(), 0.0f }); notes.push_back (n); }
        else if (kind == 'l') { double at; float v; s >> at >> v; evs.push_back ({ at, 0, 0, v }); }
        else if (kind == 'e') s >> end;
    }
    std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
    auto e = std::make_unique<JousimiesEngine>();
    e->prepare (48000.0); e->setParameters (presets::parametersFromValues (values, presets::fxOrderOf (found->text)), true);
    const size_t total = (size_t) (end * 48000.0) / 16 * 16;
    std::vector<float> L (total), R (total);
    size_t next = 0;
    for (size_t at = 0; at < total; at += 16)
    {
        const double now = (double) at / 48000.0;
        e->setTransport (60.0, now, true);
        for (; next < evs.size() && evs[next].at <= now + 1e-9; ++next)
        {
            const auto& ev = evs[next];
            if (ev.type == 0) { e->setPartExpression (0, ev.v); continue; }
            const auto& n = notes[(size_t) ev.index];
            if (ev.type == 1) e->noteOff ((NoteKey) (ev.index + 1));
            else { NoteExpression x; x.colour = 0; x.lasts = (float) n.len; e->noteOn ((NoteKey) (ev.index + 1), n.key, n.vel, x); }
        }
        e->render (L.data() + at, R.data() + at, 16);
    }
    for (size_t i = 0; i < total; ++i) L[i] = 0.5f * (L[i] + R[i]);
    std::ofstream (argv[4], std::ios::binary).write ((const char*) L.data(), (std::streamsize) (total * sizeof (float)));
    return 0;
}
