// Plays every preset of the Performance Strings with the phrase it is made for (Tests/PerformancePhrases.h), as FL
// Studio's piano roll would: every note with its length and its colour. Writes a WAV file for each and prints its
// level, so that they can be heard and levelled.
//
//   g++ -std=c++20 -O2 -I. tools/bench/phrases.cpp -o /tmp/phrases -lpthread
//   /tmp/phrases Presets/Factory.jbank /tmp/out [gain, default 1] [a part of a name]
//
// Under each line: how often each stroke was played in the first three colours.
// Columns: seconds, peak, loudness of the loudest second (dB), of the whole (dB), restarts of the engine, what is left
// three seconds after the last key (dB under the loudest second), and the largest step from one sample to the next.
#include <cstdlib>
#include "Source/DSP/JousimiesEngine.h"
#include "Tests/PresetLoader.h"
#include "Tests/PerformancePhrases.h"
#include "Tests/DenormalsOff.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace jousimies::dsp;
namespace presets = jousimies::presets;
namespace phrases = jousimies::phrases;

static constexpr double kRate = 48000.0;

static void wav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r)
{
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); }; auto u16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    const uint32_t frames = (uint32_t) l.size(), bytes = frames * 4;
    f.write ("RIFF", 4); u32 (36 + bytes); f.write ("WAVE", 4); f.write ("fmt ", 4); u32 (16); u16 (1); u16 (2); u32 (48000); u32 (48000 * 4); u16 (4); u16 (16);
    f.write ("data", 4); u32 (bytes);
    for (uint32_t i = 0; i < frames; ++i) for (float v : { l[i], r[i] }) { const int16_t s = (int16_t) std::lround (std::clamp (v, -1.0f, 1.0f) * 32767.0f); f.write ((const char*) &s, 2); }
}

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("phrases <bank> <folder> [gain] [a part of a name]\n"); return 1; }
    const jousimies::DenormalsOff off;
    const auto bank = presets::readBank (argv[1]);
    const std::string out = argv[2], only = argc > 4 ? argv[4] : "";
    const float gain = argc > 3 ? (float) std::atof (argv[3]) : 1.0f;
    const bool listed = std::getenv ("NOTES") != nullptr;      // NOTES=1: every note as it is struck (seconds, seconds it lasts, key, velocity, colour)
    const char* onlyColours = std::getenv ("COLOURS");
    const char* piece = std::getenv ("PIECE");             // PIECE="aase" BPM=50 [PLAIN=1] with a part of a name: that sound plays this piece in place of its own
    int number = 0;
    for (const auto& job : phrases::kJobs)
    {
        ++number;
        if (! only.empty() && std::string (job.preset).find (only) == std::string::npos) continue;
        const presets::BankPreset* found = nullptr;
        for (const auto& p : bank) if (p.name == job.preset) found = &p;
        if (found == nullptr) { std::printf ("%-28s is not in the bank\n", job.preset); continue; }
        const auto sound = presets::parametersFrom (found->text);
        auto phrase = phrases::phraseOf (job);
        double bpm = job.bpm;
        if (piece != nullptr && ! only.empty())
        {
            phrase = phrases::phrase (piece);
            if (const char* t = std::getenv ("BPM")) bpm = std::max (20.0, std::atof (t));
            // (PLAIN=1: every part in a colour that is read as the first, for a sound whose colours choose strokes)
            if (std::getenv ("PLAIN") != nullptr) for (auto& n : phrase.notes) if (n.colour > 0) n.colour = 10 + (n.colour - 1) % 3;
        }
        if (onlyColours != nullptr)        // COLOURS=0,2: only the notes of these colours (the first is 0), to hear a part alone
        {
            const std::string keep = std::string (",") + onlyColours + ",";
            std::vector<phrases::Note> kept;
            for (const auto& n : phrase.notes) if (keep.find ("," + std::to_string (n.colour) + ",") != std::string::npos) kept.push_back (n);
            phrase.notes = kept; phrase.bends.clear();
            std::vector<phrases::Level> lines;
            for (const auto& l : phrase.levels) if (keep.find ("," + std::to_string (l.colour) + ",") != std::string::npos) lines.push_back (l);
            phrase.levels = lines;
        }

        auto e = std::make_unique<JousimiesEngine>();
        e->prepare (kRate); e->setParameters (sound, true);
        struct Ev { double at; int type, index; float v; };
        std::vector<Ev> evs;
        double lastUp = 0.0;
        for (size_t i = 0; i < phrase.notes.size(); ++i)
        {
            evs.push_back ({ phrase.notes[i].at, 0, (int) i, 0 }); evs.push_back ({ phrase.notes[i].at + phrase.notes[i].len, 1, (int) i, 0 });
            lastUp = std::max (lastUp, phrase.notes[i].at + phrase.notes[i].len);
        }
        for (const auto& b : phrase.bends) evs.push_back ({ b.at, 2, b.index, b.semis });
        if (std::getenv ("FLAT") == nullptr)       // (FLAT=1: without the dynamics lines of the parts, to measure what they do)
            for (const auto& l : phrase.levels) evs.push_back ({ l.at, 3, l.colour, l.level });
        std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
        const double spb = 60.0 / bpm, start = 0.2, tail = 3.5;
        const size_t total = (size_t) ((start + lastUp * spb + tail) * kRate) / 16 * 16;
        std::vector<float> L (total), R (total);
        size_t next = 0;
        int played[3][(int) AcousticArticulation::count] = {};       // how often each stroke was played, in the first three colours
        std::vector<int> asked;
        for (size_t at = 0; at < total; at += 16)
        {
            const double beat = ((double) at / kRate - start) / spb;
            e->setTransport (bpm, std::max (0.0, beat), beat >= 0.0 && beat < lastUp);
            for (; next < evs.size() && evs[next].at <= beat + 1e-9; ++next)
            {
                const auto& ev = evs[next];
                if (ev.type == 3) { e->setPartExpression (ev.index, ev.v); continue; }
                const auto& n = phrase.notes[(size_t) ev.index];
                if (ev.type == 0) { NoteExpression x; x.colour = n.colour; x.lasts = (float) (n.len * spb); e->noteOn ((NoteKey) (ev.index + 1), n.note, n.vel, x); asked.push_back (n.colour);
                                    if (listed) std::printf ("note %.4f %.4f %d %.2f %d\n", (double) at / kRate, n.len * spb, n.note, (double) n.vel, n.colour); }
                else if (ev.type == 1) e->noteOff ((NoteKey) (ev.index + 1));
                else e->setNotePitchBend ((NoteKey) (ev.index + 1), ev.v);
            }
            e->render (L.data() + at, R.data() + at, 16);
            for (int colour : asked)
                if (const int stroke = e->getStrokeNow (colour); colour < 3 && stroke >= 0 && stroke < (int) AcousticArticulation::count) ++played[colour][stroke];
            asked.clear();
        }
        double peak = 0.0, all = 0.0, loudest = 0.0, left = 0.0, step = 0.0;
        for (size_t i = 1; i < total; ++i) step = std::max (step, (double) std::abs (L[i] - L[i - 1]));
        const size_t second = (size_t) kRate, upAt = (size_t) ((start + lastUp * spb) * kRate);
        for (size_t i = 0; i < total; ++i) { peak = std::max (peak, (double) std::max (std::abs (L[i]), std::abs (R[i]))); all += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]); }
        for (size_t from = 0; from + second <= upAt + second / 2 && from + second <= total; from += second / 4)
        {
            double sum = 0.0;
            for (size_t i = from; i < from + second; ++i) sum += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
            loudest = std::max (loudest, sum / (double) second);
        }
        for (size_t i = upAt + 3 * second; i < total; ++i) left += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
        left /= (double) std::max<size_t> (1, total - upAt - 3 * second);
        const auto db = [] (double power) { return 10.0 * std::log10 (std::max (power, 1.0e-12)); };
        std::printf ("%-28s %5.1f s  peak %.2f  loudest %6.1f  all %6.1f  restarts %d  left %6.1f  step %.3f\n", job.preset, (double) total / kRate, peak,
                     db (loudest), db (all / (double) upAt), e->getRecoveryCount(), db (left) - db (loudest), step);
        for (int colour = 0; colour < 3; ++colour)
        {
            std::string line;
            for (int k = 0; k < (int) AcousticArticulation::count; ++k)
                if (played[colour][k] > 0) line += std::string (line.empty() ? "" : ", ") + std::to_string (played[colour][k]) + " " + kAcousticArticulationNames[k];
            if (! line.empty()) std::printf ("      colour %d: %s\n", colour + 1, line.c_str());
        }
        for (size_t i = 0; i < total; ++i) { L[i] *= gain; R[i] *= gain; }
        char file[16]; std::snprintf (file, sizeof file, "%02d-", number);
        std::string name = job.preset;
        for (auto& c : name) if (c == ' ' || c == '&') c = '-';
        wav (out + "/" + file + name + ".wav", L, R);
    }
    return 0;
}
