/*
  ==============================================================================
    Jousimies - tools/bench/bench.cpp

    The measuring bench: plays notes through the engine as a factory preset sets
    it up, with any control changed, and writes what it hears (32-bit float WAV,
    stereo). Or it measures the level along the keyboard, or the load.

      g++ -std=c++20 -O2 -I. tools/bench/bench.cpp -o build/bench       (from the root of the repository)
      build/bench <bank.jbank> <mode> "<preset>" <out.wav> [id=value ...]

    Modes:
      phrase   plays PHRASE="start,length,note,velocity;..." (seconds, MIDI note, 0..1), SECS seconds in all.
               (a velocity under 0.001 is a note nobody hears: it takes a voice, so that somebody else gets the next note)
               A fifth number is the colour of the note, 0..15; LASTS=1 tells the engine how long each note will be, as FL Studio does
               SETAT="seconds,id=value;..."   moves a control while it plays
               PRESS="seconds,value;..."      the pressure of every note, in straight lines from point to point
               BOW=1                          a held key plays the preset's Bowshots phrase, if it has one
      keys     the level of one held note after the other, from LO to HI in steps of STEP, in dB
      level    the level of four chords, in dB
      cpu      what NOTES held notes cost, in per cent of real time, with denormal numbers off as in the plugin
               (DENORMALS=1 leaves them on, as the other modes play: see Tests/DenormalsOff.h)
      blow     what one key and NOTES keys (4) at full force cost while they sound, half a second at a time, the least of GOES (4) goes:
               a hit is over after a second, and the ten seconds of cpu make it look five times lighter than it is

    Environment for every mode: SR=48000, BPM=120; for keys, level and cpu: VEL=0.75.
    The Python scripts beside it use it through benchlib.py.
  ==============================================================================
*/
#include "Tests/PresetLoader.h"
#include "Tests/DenormalsOff.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

using namespace jousimies::dsp;
namespace presets = jousimies::presets;

namespace
{
    double number (const char* name, double fallback)
    {
        const char* text = std::getenv (name);
        return text != nullptr ? std::atof (text) : fallback;
    }

    /** "a;b;c" from the environment, piece by piece. */
    std::vector<std::string> pieces (const char* name)
    {
        std::vector<std::string> out;
        const std::string all = std::getenv (name) != nullptr ? std::getenv (name) : "";
        for (size_t from = 0; from < all.size();)
        {
            const size_t to = std::min (all.find (';', from), all.size());
            out.push_back (all.substr (from, to - from));
            from = to + 1;
        }
        return out;
    }

    bool writeWav (const char* path, const std::vector<float>& s, double sampleRate)
    {
        FILE* out = std::fopen (path, "wb");
        if (out == nullptr) return false;
        const uint32_t bytes = (uint32_t) (s.size() * sizeof (float)), rate = (uint32_t) sampleRate, perSecond = rate * 8, whole = 36 + bytes, sixteen = 16;
        const uint16_t isFloat = 3, channels = 2, frame = 8, bits = 32;
        std::fwrite ("RIFF", 1, 4, out);     std::fwrite (&whole, 4, 1, out);
        std::fwrite ("WAVEfmt ", 1, 8, out); std::fwrite (&sixteen, 4, 1, out);
        std::fwrite (&isFloat, 2, 1, out);   std::fwrite (&channels, 2, 1, out);
        std::fwrite (&rate, 4, 1, out);      std::fwrite (&perSecond, 4, 1, out);
        std::fwrite (&frame, 2, 1, out);     std::fwrite (&bits, 2, 1, out);
        std::fwrite ("data", 1, 4, out);     std::fwrite (&bytes, 4, 1, out);
        std::fwrite (s.data(), sizeof (float), s.size(), out);
        std::fclose (out);
        return true;
    }
}

int main (int argc, char** argv)
{
    if (argc < 5) { std::fprintf (stderr, "usage: bench <bank.jbank> <phrase|keys|level|cpu|blow> \"<preset>\" <out.wav> [id=value ...]\n"); return 2; }
    const std::string mode = argv[2], name = argv[3];
    const double sampleRate = number ("SR", 48000.0), bpm = number ("BPM", 120.0);
    const float  velocity   = (float) number ("VEL", 0.75);
    const bool   bow        = std::getenv ("BOW") != nullptr;

    std::map<std::string, float> values;
    uint32_t order = 0;
    bool found = false;
    for (const auto& preset : presets::readBank (argv[1]))
        if (preset.name == name) { values = presets::valuesOf (preset.text); order = presets::fxOrderOf (preset.text); found = true; break; }
    if (! found) { std::fprintf (stderr, "no preset %s\n", name.c_str()); return 1; }
    for (int i = 5; i < argc; ++i)
        if (const char* equals = std::strchr (argv[i], '=')) values[std::string (argv[i], (size_t) (equals - argv[i]))] = std::stof (equals + 1);

    auto patch = [&]
    {
        auto p = presets::parametersFromValues (values, order);
        if (! bow) p.bowshots.on = 0;
        return p;
    };
    auto newEngine = [&]
    {
        auto e = std::make_unique<JousimiesEngine>();
        e->prepare (sampleRate);
        e->setParameters (patch(), true);
        return e;
    };
    auto complain = [] (const JousimiesEngine& e) { if (e.getRecoveryCount() > 0) std::fprintf (stderr, "the engine restarted itself %d times\n", e.getRecoveryCount()); };

    if (mode == "phrase")
    {
        auto sample = [&] (double seconds) { return std::lround (seconds * sampleRate); };
        struct Event { long at; int key, note; float velocity; bool on; int colour = -1; float lasts = 0.0f; };
        std::vector<Event> events;
        int key = 1;
        for (const auto& text : pieces ("PHRASE"))
        {
            double at, length; int note, colour = -1; float v;
            if (std::sscanf (text.c_str(), "%lf,%lf,%d,%f,%d", &at, &length, &note, &v, &colour) < 4) continue;
            events.push_back ({ sample (at), key, note, v, true, colour, std::getenv ("LASTS") != nullptr ? (float) length : 0.0f });
            events.push_back ({ sample (at + length), key, note, v, false });
            ++key;
        }
        std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.at < b.at; });

        struct Move { long at; std::string id; float value; };
        std::vector<Move> moves;
        for (const auto& text : pieces ("SETAT"))
        {
            double at; char id[64]; float value;
            if (std::sscanf (text.c_str(), "%lf,%63[^=]=%f", &at, id, &value) == 3) moves.push_back ({ sample (at), id, value });
        }
        std::vector<std::pair<double, float>> press;
        for (const auto& text : pieces ("PRESS"))
        {
            double at; float value;
            if (std::sscanf (text.c_str(), "%lf,%f", &at, &value) == 2) press.push_back ({ at, value });
        }
        auto pressureAt = [&] (double t)
        {
            float v = press.front().second;
            for (size_t i = 0; i < press.size(); ++i)
            {
                if (t < press[i].first) break;
                v = press[i].second;
                if (i + 1 < press.size() && t < press[i + 1].first)
                    v += (press[i + 1].second - v) * (float) ((t - press[i].first) / (press[i + 1].first - press[i].first));
            }
            return v;
        };

        auto e = newEngine();
        constexpr int kBlock = 64;
        std::vector<float> out;
        float l[kBlock], r[kBlock];
        double beat = 0.0;
        size_t nextEvent = 0, nextMove = 0;
        const long total = (long) (number ("SECS", 4.0) * sampleRate);
        for (long done = 0; done < total; done += kBlock)
        {
            if (! press.empty()) for (int k = 1; k < key; ++k) e->setNotePressure ((NoteKey) k, pressureAt ((double) done / sampleRate));
            for (; nextMove < moves.size() && moves[nextMove].at <= done; ++nextMove)
            {
                values[moves[nextMove].id] = moves[nextMove].value;
                e->setParameters (patch(), false);
            }
            for (; nextEvent < events.size() && events[nextEvent].at <= done; ++nextEvent)
            {
                const auto& v = events[nextEvent];
                if (v.on) { NoteExpression how; how.colour = v.colour; how.lasts = v.lasts; if (v.velocity < 0.001f) how.volume = 0.0f; e->noteOn ((NoteKey) v.key, v.note, v.velocity, how); } else e->noteOff ((NoteKey) v.key);
            }
            e->setTransport (bpm, beat, true);
            e->render (l, r, kBlock);
            beat += kBlock / sampleRate * bpm / 60.0;
            for (int i = 0; i < kBlock; ++i) { out.push_back (l[i]); out.push_back (r[i]); }
        }
        complain (*e);
        if (! writeWav (argv[4], out, sampleRate)) { std::fprintf (stderr, "cannot write %s\n", argv[4]); return 1; }
        return 0;
    }

    // Held chords one after the other: the level of their held part (from half a second on), in dB.
    auto hold = [&] (const std::vector<std::vector<int>>& chords, double seconds, double gap)
    {
        auto e = newEngine();
        constexpr int kBlock = 256;
        float l[kBlock], r[kBlock];
        double beat = 0.0, sum = 0.0;
        long count = 0;
        int key = 1;
        for (const auto& chord : chords)
        {
            const int firstKey = key;
            for (const int note : chord) e->noteOn ((NoteKey) key++, note, velocity);
            const long total = (long) ((seconds + gap) * sampleRate), offAt = (long) (seconds * sampleRate), from = (long) (0.5 * sampleRate);
            bool down = true;
            for (long done = 0; done < total; done += kBlock)
            {
                if (down && done >= offAt) { for (int k = firstKey; k < key; ++k) e->noteOff ((NoteKey) k); down = false; }
                e->setTransport (bpm, beat, true);
                e->render (l, r, kBlock);
                beat += kBlock / sampleRate * bpm / 60.0;
                if (done > from && done < offAt) for (int i = 0; i < kBlock; ++i) { sum += 0.5 * (l[i] * l[i] + r[i] * r[i]); ++count; }
            }
        }
        complain (*e);
        return 10.0 * std::log10 (sum / (double) std::max (1L, count) + 1e-12);
    };

    if (mode == "keys")
    {
        const int lo = (int) number ("LO", 36), hi = (int) number ("HI", 96), step = std::max (1, (int) number ("STEP", 1));
        double least = 1e9, most = -1e9;
        for (int note = lo; note <= hi; note += step)
        {
            const double level = hold ({ { note } }, 2.5, 0.1);
            least = std::min (least, level); most = std::max (most, level);
            std::printf ("%d:%.1f ", note, level);
        }
        std::printf ("\nspread %.1f dB (%.1f .. %.1f)\n", most - least, least, most);
    }
    else if (mode == "level")
        std::printf ("%.2f\n", hold ({ { 48, 55, 60, 64 }, { 57, 60, 64, 69 }, { 36, 43, 48 }, { 67, 72, 76 } }, 2.5, 0.2));
    else if (mode == "cpu")
    {
        const int notes = std::clamp ((int) number ("NOTES", 8), 1, 32);
        std::unique_ptr<jousimies::DenormalsOff> asThePlugin;
        if (std::getenv ("DENORMALS") == nullptr) asThePlugin = std::make_unique<jousimies::DenormalsOff>();
        std::vector<int> chord;
        for (int i = 0; i < notes; ++i) chord.push_back (notes <= 8 ? 48 + 3 * i : 36 + i);
        const auto start = std::chrono::steady_clock::now();
        hold ({ chord }, 10.0, 0.0);
        std::printf ("%.2f %% of real time, %d notes\n", 10.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count(), notes);
    }
    else if (mode == "blow")
    {
        jousimies::DenormalsOff asThePlugin;
        const int goes = (int) number ("GOES", 4), many = std::clamp ((int) number ("NOTES", 4), 1, 8), parts = (int) std::ceil (2.0 * number ("SECS", 2)), block = 256, blocks = (int) (0.5 * sampleRate / block);
        const int chord[] = { 48, 51, 55, 60, 63, 67, 72, 75 };
        for (const int keys : { 1, many })
        {
            std::vector<double> least ((size_t) parts, 1.0e9); std::vector<float> l ((size_t) block), r ((size_t) block);
            for (int go = 0; go < goes; ++go)
            {
                auto e = newEngine();
                for (int k = 0; k < keys; ++k) e->noteOn ((NoteKey) (k + 1), keys == 1 ? 50 : chord[k], 1.0f);
                for (int part = 0; part < parts; ++part)
                {
                    const auto start = std::chrono::steady_clock::now();
                    for (int b = 0; b < blocks; ++b) { e->render (l.data(), r.data(), block);  }
                    least[(size_t) part] = std::min (least[(size_t) part], 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() * sampleRate / (block * blocks));
                }
                complain (*e);
            }
            std::printf ("%d key%s, %% of a core in each half second:", keys, keys == 1 ? " " : "s"); for (const double v : least) std::printf (" %5.1f", v); std::printf ("\n");
        }
    }
    else { std::fprintf (stderr, "no mode %s\n", mode.c_str()); return 2; }
    return 0;
}
