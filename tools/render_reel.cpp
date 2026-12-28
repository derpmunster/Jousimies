/*
  ==============================================================================
    Jousimies - tools/render_reel.cpp

    Plays a demo reel script through the engine: one preset after another while
    its knobs move, each ringing out under the next. Segments that start together
    sound together. The script is written by tools/make_reel.py.

      g++ -std=c++20 -O2 tools/render_reel.cpp -o /tmp/render_reel -lpthread
      /tmp/render_reel Presets/Factory.jbank reel.txt reel.wav

    Script lines (times in seconds from the start of the segment):
      seg <start> <length> <ring> <bpm> |<preset name>     a new segment
      level <dB>                                           louder or softer than the others (0 if not said)
      set <id> <value>                                     a parameter before it starts
      note <t> <length> <key> <velocity> [<colour> [<arm> <pan>]]   the colour from 0 to 15, as in FL Studio's piano roll; how a held
                                                           note swells (BowTouch::arm) and where it sits, -100..100
      ramp <id> <t0> <t1> <v0> <v1> <ratio>                a knob moves (ratio 1: evenly in ratio, as for Hz)
      wheel <t0> <t1> <v0> <v1>                            the mod wheel
      bend <note> <t0> <t1> <st0> <st1>                    one note's own pitch (the note's number, from 0)
      press <note> <t0> <t1> <v0> <v1>                     one note's pressure
  ==============================================================================
*/
#include "../Tests/PresetLoader.h"
#include <atomic>
#include <cstdio>
#include <sstream>
#include <thread>

using namespace jousimies::dsp;
namespace presets = jousimies::presets;

namespace
{
constexpr double kRate = 48000.0;
constexpr int kBlock = 128;

struct Note  { double t, len; int key; float vel; int colour = -1, arm = 0; float pan = 0; };
struct Ramp  { std::string id; double t0, t1; float v0, v1; bool ratio; int note; };   // id: a parameter, "wheel", "bend" or "press"
struct Segment
{
    double start = 0, length = 8, ring = 4, bpm = 120, level = 0;
    std::string preset;
    std::map<std::string, float> sets;
    std::vector<Note> notes;
    std::vector<Ramp> ramps;
    std::vector<float> l, r;
};

float rampValue (const Ramp& rp, double t)
{
    const double x = rp.t1 > rp.t0 ? std::clamp ((t - rp.t0) / (rp.t1 - rp.t0), 0.0, 1.0) : 1.0;
    if (rp.ratio && rp.v0 > 0 && rp.v1 > 0) return (float) (rp.v0 * std::pow ((double) rp.v1 / rp.v0, x));
    return (float) (rp.v0 + (rp.v1 - rp.v0) * x);
}

bool renderSegment (Segment& s, const std::vector<presets::BankPreset>& bank)
{
    const presets::BankPreset* bp = nullptr;
    for (const auto& b : bank) if (b.name == s.preset) bp = &b;
    if (bp == nullptr) { std::printf ("no preset called %s\n", s.preset.c_str()); return false; }

    auto values = presets::valuesOf (bp->text);
    const uint32_t order = presets::fxOrderOf (bp->text);
    for (auto& kv : s.sets) values[kv.first] = kv.second;
    // A ramp holds its first value until it starts.
    for (auto it = s.ramps.rbegin(); it != s.ramps.rend(); ++it)
        if (it->id != "wheel" && it->id != "bend" && it->id != "press") values[it->id] = it->v0;

    auto engine = std::make_unique<JousimiesEngine>();
    auto& e = *engine;
    e.prepare (kRate);
    e.setParameters (presets::parametersFromValues (values, order), true);

    const int total = (int) ((s.length + s.ring) * kRate);
    s.l.assign ((size_t) total, 0.0f);
    s.r.assign ((size_t) total, 0.0f);
    std::vector<int> state (s.notes.size(), 0);     // 0 waiting, 1 sounding, 2 done

    for (int pos = 0; pos < total; pos += kBlock)
    {
        const int n = std::min (kBlock, total - pos);
        const double t = (double) pos / kRate;

        bool changed = false;
        for (const auto& rp : s.ramps)
        {
            if (t < rp.t0 || t > rp.t1 + 0.05) continue;
            const float v = rampValue (rp, t);
            if (rp.id == "wheel")      e.setModWheel (v);
            else if (rp.id == "bend")  { if (state[(size_t) rp.note] == 1) e.setNotePitchBend ((NoteKey) (1 + rp.note), v); }
            else if (rp.id == "press") { if (state[(size_t) rp.note] == 1) e.setNotePressure ((NoteKey) (1 + rp.note), v); }
            else { values[rp.id] = v; changed = true; }
        }
        if (changed) e.setParameters (presets::parametersFromValues (values, order), false);

        for (size_t i = 0; i < s.notes.size(); ++i)
        {
            const auto& nt = s.notes[i];
            if (state[i] == 0 && t >= nt.t)
            {
                NoteExpression x;
                if (nt.colour >= 0) { x.colour = nt.colour; x.lasts = (float) nt.len; }     // (FL Studio tells both)
                for (const auto& rp : s.ramps)      // a bend that is already under way when the note starts
                    if (rp.id == "bend" && rp.note == (int) i && t >= rp.t0) x.pitchBendSemis = rampValue (rp, t);
                x.pan = 0.01f * nt.pan;
                e.noteOn ((NoteKey) (1 + i), nt.key, nt.vel, x);
                state[i] = 1;
            }
            else if (state[i] == 1 && t >= nt.t + nt.len) { e.noteOff ((NoteKey) (1 + i)); state[i] = 2; }
            if (state[i] == 1 && nt.arm != 0)
            {
                const float at = (float) std::clamp ((t - nt.t) / nt.len, 0.0, 1.0);
                e.setNoteBowed ((NoteKey) (1 + i), bowArmAt ((uint8_t) nt.arm, at), 0.45f + 0.85f * std::min (1.0f, 1.25f * at));
            }
        }

        e.setTransport (s.bpm, t * s.bpm / 60.0, true);
        e.render (s.l.data() + pos, s.r.data() + pos, n);
    }

    // Every segment at the same level: its loudest 0.4 s, within reason.
    const size_t win = (size_t) (0.4 * kRate), held = (size_t) (s.length * kRate);
    double best = 0.0;
    for (size_t from = 0; from + win <= held; from += win / 2)
    {
        double sum = 0;
        for (size_t i = from; i < from + win; ++i) sum += 0.5 * ((double) s.l[i] * s.l[i] + (double) s.r[i] * s.r[i]);
        best = std::max (best, std::sqrt (sum / (double) win));
    }
    const float gain = (float) std::clamp (dbToGain (-19.0f) / std::max (1e-6, best), 0.35, 2.8) * dbToGain ((float) s.level);

    // In with a short fade, out with a long one at the end of its ring.
    const size_t fadeIn = (size_t) (0.01 * kRate), fadeOut = (size_t) (std::min (2.5, s.ring * 0.6) * kRate);
    for (size_t i = 0; i < s.l.size(); ++i)
    {
        float g = gain;
        if (i < fadeIn) g *= (float) i / (float) fadeIn;
        if (i + fadeOut > s.l.size()) { const float x = (float) (s.l.size() - i) / (float) fadeOut; g *= x * x; }
        s.l[i] *= g; s.r[i] *= g;
    }
    return true;
}

void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r)
{
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (uint32_t v) { f.write (reinterpret_cast<const char*> (&v), 4); };
    auto u16 = [&] (uint16_t v) { f.write (reinterpret_cast<const char*> (&v), 2); };
    const uint32_t frames = (uint32_t) l.size(), dataBytes = frames * 2 * 4;
    f.write ("RIFF", 4); u32 (36 + dataBytes); f.write ("WAVE", 4);
    f.write ("fmt ", 4); u32 (16); u16 (3); u16 (2); u32 ((uint32_t) kRate);
    u32 ((uint32_t) kRate * 8); u16 (8); u16 (32);
    f.write ("data", 4); u32 (dataBytes);
    for (uint32_t i = 0; i < frames; ++i) { f.write ((const char*) &l[i], 4); f.write ((const char*) &r[i], 4); }
}
}

int main (int argc, char** argv)
{
    if (argc < 4) { std::printf ("usage: render_reel <bank.jbank> <script.txt> <out.wav>\n"); return 2; }
    const auto bank = presets::readBank (argv[1]);
    std::ifstream script (argv[2]);
    if (bank.empty() || ! script) { std::printf ("cannot read the bank or the script\n"); return 1; }

    std::vector<Segment> segments;
    for (std::string line; std::getline (script, line);)
    {
        std::istringstream in (line);
        std::string word; in >> word;
        if (word == "seg")
        {
            Segment s; in >> s.start >> s.length >> s.ring >> s.bpm;
            s.preset = line.substr (line.find ('|') + 1);
            segments.push_back (std::move (s));
        }
        else if (segments.empty()) continue;
        else if (word == "level") in >> segments.back().level;
        else if (word == "set")   { std::string id; float v; in >> id >> v; segments.back().sets[id] = v; }
        else if (word == "note")  { Note n; in >> n.t >> n.len >> n.key >> n.vel; if (! (in >> n.colour)) n.colour = -1; else if (! (in >> n.arm >> n.pan)) n.arm = 0; segments.back().notes.push_back (n); }
        else if (word == "ramp")  { Ramp r; int ratio; in >> r.id >> r.t0 >> r.t1 >> r.v0 >> r.v1 >> ratio; r.ratio = ratio != 0; r.note = -1; segments.back().ramps.push_back (r); }
        else if (word == "wheel") { Ramp r; r.id = "wheel"; in >> r.t0 >> r.t1 >> r.v0 >> r.v1; r.ratio = false; r.note = -1; segments.back().ramps.push_back (r); }
        else if (word == "bend" || word == "press") { Ramp r; r.id = word; in >> r.note >> r.t0 >> r.t1 >> r.v0 >> r.v1; r.ratio = false; segments.back().ramps.push_back (r); }
    }

    std::atomic<size_t> next { 0 };
    std::atomic<bool> ok { true };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < std::max (1u, std::thread::hardware_concurrency()); ++t)
        pool.emplace_back ([&] { for (size_t i = next++; i < segments.size(); i = next++) if (! renderSegment (segments[i], bank)) ok = false; });
    for (auto& t : pool) t.join();
    if (! ok) return 1;

    double end = 0;
    for (auto& s : segments) end = std::max (end, s.start + s.length + s.ring);
    std::vector<float> L ((size_t) (end * kRate) + 1, 0.0f), R (L.size(), 0.0f);
    for (auto& s : segments)
    {
        const size_t at = (size_t) (s.start * kRate);
        for (size_t i = 0; i < s.l.size() && at + i < L.size(); ++i) { L[at + i] += s.l[i]; R[at + i] += s.r[i]; }
    }
    float peak = 0;
    for (size_t i = 0; i < L.size(); ++i) peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i])));
    writeWav (argv[3], L, R);
    std::printf ("%zu segments, %.1f s, peak %.1f dB\n", segments.size(), end, 20.0 * std::log10 (std::max (1e-9f, peak)));
    return 0;
}
