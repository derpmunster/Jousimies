/*
  ==============================================================================
    Jousimies - RenderTests.cpp

    Headless test-bench (Stage 1 + Stage 2). Builds against Source/DSP only (no JUCE, no
    host), renders listening examples to WAV and checks the behaviour that
    matters most:

      1. Solina-style chord render (listening test).
      2. Per-note pitch bend independence: one note of a chord slides +12 st
         like an FL Studio slide note; the other notes must not move at all.
      3. +/-48 semitone per-note range, verified from the rendered audio.
      4. Analog drift: two voices on the same note wander independently and stay
         inside +/-4 cents (plus detune).
      5. Voice stealing: 24 notes into 16 voices, newest notes always sound.
      6. Limiter ceiling: output never exceeds -0.1 dBFS.
      7. CPU: 16 voices + ensemble + master, realtime factor.
      Stage 2:
      8. Granular layer transposes -12 st.          9. Formant choir: A is brighter than U.
     10. Choir vibrato is delayed, then +/-8 cents. 11. Trance gate: on/off steps, > 30 dB apart.
     12. Bowshots: notes, major/minor from a held third, leading key's expression,
         Hold, song sync (joining a chord under way), Play with no key, MIDI export.
     13. FX suite: every effect is active and safe; reordering does not click.
     14. LFO -> pitch through the mod matrix.     15. CPU with everything on.
      0.4.0:
     18. Envelope bends: a bend changes a segment's shape, never its time, and the
         engine plays the curve the window draws.
     19. Strings panel: Body / Size / Brightness filter, Section, Vibrato, Bow.
      0.5.0:
     20. The Voices engine: vowels, no noise between overtones, singers apart, consonants.
      0.6.0:
     21. The Acoustic engine: fixed bodies, a clean tone, the section, even keys, engine
         changes without clicks, every sample rate, cost.
     22. The travelling bow (strokes, turns, the lean of a stroke, swells, starts), the grain of
         its noise, and the boxes of the violins with their small resonances.
     23. The three violins, the strings (even, gut, synthetic, steel) with the open ones ringing
         along, and the soloist.
     24. The Acoustic engine's controls: moved under held notes, and its two mod destinations.
     25 to 29. The Acoustic Strings presets, the short strokes, the ornaments, the section and its stage.
      0.7.0:
     30. The choir of the Voices engine: its people, its rows and its stage, lines, the nose, cost.
      0.8.0:
     31. The chants of that choir: when they speak and end, their levels, Pace, Length, whose turn it is, verses and lines,
         the six singers, the robot, and the sixty presets that chant.
     32. Which of sixteen words a note sings: by its colour, by low keys or in turn; the sets, four bars for four voices, and
         the 24 presets whose words go by colour.

     33. What every instance does all the time (limiter, string body, grains) gives the same samples as the plain way of
         doing it, and the engine as the plugin runs it, with denormal numbers off: the same samples wherever there is
         something to hear, no restart, and what a silent instance costs.
      1.0.0 (35. Performance strings: what a sound settles about Auto, and forty sounds each with its phrase):
     34. Intelligent strings: what a note is read as (stroke by length and velocity, the four dynamics, bows in turn,
         intonation in cents, vibrato), and what is heard of it: plucks and bows, taps on a played keyboard, slurs and
         slides, bends, a tremolo note by note, colours that leave each other alone, nothing that hangs, the cost, the
         sound that comes with it and the seventeen bars of test phrases.

    Usage: JousimiesRenderTests [outputDir [section ...]]
           (JousimiesRenderTests /tmp/renders 9b 21 runs those two sections only)
  ==============================================================================
*/

#include "../Source/DSP/JousimiesEngine.h"
#include "../Source/DSP/BowshotsMidi.h"
#include "../Source/DSP/ChantScore.h"
#include "../Source/DSP/AcousticScore.h"
#include "PerformancePhrases.h"
#include "PresetStats.h"
#include "DenormalsOff.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <limits>
#include <filesystem>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <tuple>
#include <string>
#include <thread>
#include <atomic>
#include <memory>
#include <vector>

using namespace jousimies::dsp;
namespace presets = jousimies::presets;

namespace
{
constexpr double kSampleRate = 48000.0;
int failures = 0;

void check (bool ok, const std::string& what)
{
    std::printf ("  [%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (! ok) ++failures;
}

/** The sections named on the command line. None: every section runs. */
std::set<std::string> chosen;

/** Prints a section's heading and says whether it runs. */
bool section (const std::string& id, const std::string& title)
{
    if (! chosen.empty() && chosen.count (id) == 0) return false;
    std::printf ("\n%s) %s\n", id.c_str(), title.c_str());
    return true;
}

/** Minimal 32-bit float stereo WAV writer (keeps the tests dependency-free). */
void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r)
{
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (uint32_t v) { f.write (reinterpret_cast<const char*> (&v), 4); };
    auto u16 = [&] (uint16_t v) { f.write (reinterpret_cast<const char*> (&v), 2); };
    const uint32_t frames = (uint32_t) l.size(), dataBytes = frames * 2 * 4;
    f.write ("RIFF", 4); u32 (36 + dataBytes); f.write ("WAVE", 4);
    f.write ("fmt ", 4); u32 (16); u16 (3); u16 (2); u32 ((uint32_t) kSampleRate);
    u32 ((uint32_t) kSampleRate * 8); u16 (8); u16 (32);
    f.write ("data", 4); u32 (dataBytes);
    for (uint32_t i = 0; i < frames; ++i) { f.write ((const char*) &l[i], 4); f.write ((const char*) &r[i], 4); }
}

#ifndef JOUSIMIES_PRESET_DIR
 #define JOUSIMIES_PRESET_DIR "Presets"
#endif
#ifndef JOUSIMIES_TEST_DIR
 #define JOUSIMIES_TEST_DIR "Tests"
#endif

/** The factory bank, read once. */
const std::vector<presets::BankPreset>& factoryBank()
{
    static const auto bank = presets::readBank (std::string (JOUSIMIES_PRESET_DIR) + "/Factory.jbank");
    return bank;
}

/** What these patches cost to play, in per cent of one core: for each the least of several goes, taken
    in turns, so that whatever else the computer is doing meets them all alike. play (engine, block) is
    called before every block of 512 samples. A computer that is busy for a while only makes it take
    longer: it stops once `enough` is content with the figures, and gives up after twelve goes. */
std::vector<double> costs (const std::vector<EngineParameters>& patches, double seconds, const std::function<void (JousimiesEngine&, int)>& play,
                           const std::function<bool (const std::vector<double>&)>& enough)
{
    std::vector<double> least (patches.size(), 1.0e9);
    std::vector<float> L (512), R (512);
    const int blocks = (int) (seconds * kSampleRate / 512);
    for (int go = 1; go <= 12; ++go)
    {
        for (size_t k = 0; k < patches.size(); ++k)
        {
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate);
            e->setParameters (patches[k], true);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocks; ++b) { play (*e, b); e->render (L.data(), R.data(), 512); }
            least[k] = std::min (least[k], 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds);
        }
        if (go >= 3 && enough (least)) break;
    }
    return least;
}
/** Eight keys held from the start (for costs). */
void eightKeys (JousimiesEngine& e, int block) { if (block == 0) for (int i = 0; i < 8; ++i) e.noteOn ((NoteKey) (i + 1), 48 + 3 * i, 0.8f); }

constexpr const char* kAcousticStrings = "Acoustic Strings";   // the category that came after the first 900

/** The presets the tests measure things on: the 0.3 set, kept as it was (Tests/TestPresets.jbank),
    so that voicing the factory presets never moves a test. */
EngineParameters loadPreset (const std::string& name, uint32_t* fxOrderOut = nullptr)
{
    static const auto bank = presets::readBank (std::string (JOUSIMIES_TEST_DIR) + "/TestPresets.jbank");
    for (const auto& p : bank)
        if (p.name == name)
            return presets::parametersFrom (p.text, fxOrderOut);
    std::printf ("  !! no test preset called %s\n", name.c_str());
    ++failures;
    return {};
}

EngineParameters solinaPreset() { return loadPreset ("Solina Strings 77"); }

/** A dry, clean, drift-free patch for measuring pitch from audio. */
EngineParameters measurementPreset()
{
    EngineParameters p;
    auto& a = p.engineA;
    a.sawLevel = 1.0f; a.subLevel = 0.0f; a.detuneCents = 0.0f; a.driftAmount = 0.0f;
    a.cutoffHz = 400.0f; a.keyTrack = 1.0f; a.filterEnvOctaves = 0.0f; a.resonance = 0.0f;
    a.velocitySens = 0.0f; a.ampAttack = 0.005f; a.ampSustain = 1.0f;
    p.ensemble.mix = 0.0f;
    p.layers.granularMix = 0.0f;
    p.master.driveDb = 0.0f;
    p.expression.voiceSpread = 0.0f;
    return p;
}

/** Renders `seconds` of audio, calling `onTick(timeSeconds)` every control block. */
void render (JousimiesEngine& e, double seconds, std::vector<float>& L, std::vector<float>& R,
             const std::function<void (double)>& onTick = {})
{
    const int total = (int) (seconds * kSampleRate);
    const size_t start = L.size();
    L.resize (start + (size_t) total);
    R.resize (start + (size_t) total);

    for (int pos = 0; pos < total; pos += kControlBlock)
    {
        const int n = std::min (kControlBlock, total - pos);
        if (onTick) onTick ((double) (start + (size_t) pos) / kSampleRate);
        e.render (L.data() + start + pos, R.data() + start + pos, n);
    }
}

/** Frequency estimate from rising zero crossings with linear interpolation. */
double estimateFrequency (const std::vector<float>& x, size_t from, size_t to)
{
    double first = -1, last = -1;
    int crossings = 0;
    for (size_t i = from + 1; i < to; ++i)
    {
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
        {
            const double t = (double) (i - 1) + (double) (-x[i - 1]) / (double) (x[i] - x[i - 1]);
            if (first < 0) first = t; else ++crossings;
            last = t;
        }
    }
    return crossings > 0 ? kSampleRate * crossings / (last - first) : 0.0;
}

double centsBetween (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

/** The power spectrum of 32768 samples from one place in a signal (Hann window): one value per
    kSampleRate / 32768 = 1.46 Hz, up to half the sample rate. */
std::vector<double> powerSpectrum (const std::vector<float>& x, double fromSeconds)
{
    const size_t n = 32768, from = (size_t) (fromSeconds * kSampleRate);
    std::vector<std::complex<double>> a (n);
    for (size_t i = 0, j = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979323846 * (double) i / (double) n);
        a[j] = from + i < x.size() ? w * (double) x[from + i] : 0.0;       // (written in the order the passes below want)
        size_t bit = n >> 1;
        while (bit > 0 && (j & bit) != 0) { j ^= bit; bit >>= 1; }
        j |= bit;
    }
    for (size_t half = 1; half < n; half <<= 1)
    {
        const std::complex<double> step = std::polar (1.0, -3.14159265358979323846 / (double) half);
        for (size_t start = 0; start < n; start += 2 * half)
        {
            std::complex<double> turn (1.0, 0.0);
            for (size_t i = start; i < start + half; ++i, turn *= step)
            {
                const auto odd = turn * a[i + half];
                a[i + half] = a[i] - odd;
                a[i] += odd;
            }
        }
    }
    std::vector<double> power (n / 2);
    for (size_t i = 0; i < n / 2; ++i) power[i] = std::norm (a[i]);
    return power;
}

/** RMS of `x` between two times in seconds. */
double rms (const std::vector<float>& x, double fromSeconds, double toSeconds)
{
    const size_t a = std::min (x.size(), (size_t) (fromSeconds * kSampleRate)), b = std::min (x.size(), (size_t) (toSeconds * kSampleRate));
    double sum = 0.0;
    for (size_t i = a; i < b; ++i) sum += (double) x[i] * (double) x[i];
    return b > a ? std::sqrt (sum / (double) (b - a)) : 0.0;
}

} // namespace

int main (int argc, char** argv)
{
    const std::string outDir = argc > 1 ? argv[1] : ".";
    {
        std::error_code ec;
        std::filesystem::create_directories (outDir, ec);
    }
    for (int i = 2; i < argc; ++i) chosen.insert (argv[i]);
    std::setvbuf (stdout, nullptr, _IONBF, 0);   // every line shows at once, also if a test should crash
    std::printf ("Jousimies render tests (Stage 1 + 2)\n");

    //==========================================================================
    if (section ("1", "Solina chord render"))
    {
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        e.prepare (kSampleRate);
        e.setParameters (solinaPreset(), true);
        std::vector<float> L, R;

        // A slow progression: Cmaj7 -> Am9 -> Fmaj7 -> G6, each 3 s, then release.
        const int chords[4][5] = { { 48, 55, 59, 64, 67 }, { 45, 52, 59, 60, 64 },
                                   { 41, 48, 57, 60, 64 }, { 43, 50, 59, 62, 64 } };
        NoteKey key = 1;
        for (auto& chord : chords)
        {
            std::vector<NoteKey> keys;
            for (int note : chord) { e.noteOn (key, note, 0.8f); keys.push_back (key++); }
            render (e, 2.8, L, R);
            for (auto k : keys) e.noteOff (k);
            render (e, 0.2, L, R);
        }
        render (e, 2.5, L, R);

        float peak = 0.0f;
        for (size_t i = 0; i < L.size(); ++i) peak = std::max ({ peak, std::abs (L[i]), std::abs (R[i]) });
        writeWav (outDir + "/01_solina_strings_77_chords.wav", L, R);
        check (peak > 0.05f && peak <= dbToGain (-0.1f) + 1e-6f, "chord render has signal and respects -0.1 dBFS (peak " + std::to_string (20 * std::log10 (peak)) + " dBFS)");

        // Stereo width from the ensemble: L/R correlation clearly below 1.
        double sLR = 0, sLL = 0, sRR = 0;
        for (size_t i = 0; i < L.size(); ++i) { sLR += L[i] * R[i]; sLL += L[i] * L[i]; sRR += R[i] * R[i]; }
        const double corr = sLR / std::sqrt (sLL * sRR);
        check (corr < 0.9 && corr > 0.0, "ensemble produces mono-compatible stereo width (L/R correlation " + std::to_string (corr) + ")");
    }

    //==========================================================================
    if (section ("1b", "Vapor Strings + per-note pressure swell (listening examples)"))
    {
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        e.prepare (kSampleRate);
        e.setParameters (loadPreset ("Vapor Strings"), true);
        std::vector<float> L, R;
        const int chord[] = { 45, 52, 57, 60, 64 };
        for (int i = 0; i < 5; ++i) e.noteOn (200 + i, chord[i], 0.7f);
        // Top note (E4) gets an MPE-style pressure swell: brighter + vibrato, others untouched.
        render (e, 7.0, L, R, [&] (double t)
        {
            const float pr = t < 2.0 ? 0.0f : (float) std::min (1.0, std::sin ((t - 2.0) / 4.0 * 3.14159));
            e.setNotePressure (204, std::max (0.0f, pr));
        });
        for (int i = 0; i < 5; ++i) e.noteOff (200 + i);
        render (e, 3.5, L, R);
        writeWav (outDir + "/03_vapor_strings_pressure_swell_top_note.wav", L, R);
        float peak = 0.0f;
        for (float v : L) peak = std::max (peak, std::abs (v));
        check (peak > 0.05f, "Vapor Strings renders (peak " + std::to_string (20 * std::log10 (peak)) + " dBFS)");
    }

    //==========================================================================
    if (section ("2", "Per-note pitch bend independence (FL-style slide on one chord note)"))
    {
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        e.prepare (kSampleRate);
        e.setParameters (solinaPreset(), true);
        std::vector<float> L, R;

        e.noteOn (101, 60, 0.8f);   // C4  - must stay put
        e.noteOn (102, 64, 0.8f);   // E4  - slides up an octave and back
        e.noteOn (103, 67, 0.8f);   // G4  - must stay put

        double maxDevOthers = 0.0, maxBend = 0.0;
        render (e, 5.0, L, R, [&] (double t)
        {
            // Slide: 1.0 -> 2.0 s up to +12, hold, 3.0 -> 3.5 s back to 0
            float bend = 0.0f;
            if (t >= 1.0 && t < 2.0)      bend = (float) (12.0 * (t - 1.0));
            else if (t >= 2.0 && t < 3.0) bend = 12.0f;
            else if (t >= 3.0 && t < 3.5) bend = (float) (12.0 * (1.0 - (t - 3.0) / 0.5));
            e.setNotePitchBend (102, bend);

            if (auto* v1 = e.getVoiceForKey (101)) maxDevOthers = std::max (maxDevOthers, (double) std::abs (v1->getCurrentPitch() - 60.0f));
            if (auto* v3 = e.getVoiceForKey (103)) maxDevOthers = std::max (maxDevOthers, (double) std::abs (v3->getCurrentPitch() - 67.0f));
            if (auto* v2 = e.getVoiceForKey (102)) maxBend = std::max (maxBend, (double) v2->getCurrentPitch() - 64.0);
        });
        e.noteOff (101); e.noteOff (102); e.noteOff (103);
        render (e, 2.0, L, R);
        writeWav (outDir + "/02_per_note_slide_E4_up_octave.wav", L, R);

        check (maxDevOthers == 0.0, "C4 and G4 did not move while E4 slid (max deviation " + std::to_string (maxDevOthers) + " st)");
        check (std::abs (maxBend - 12.0) < 0.05, "E4 reached +12 st (" + std::to_string (maxBend) + ")");
    }

    //==========================================================================
    if (section ("3", "+/-48 semitone per-note range, measured from audio"))
    {
        for (float bend : { 48.0f, 24.0f, 7.0f, -12.0f, -36.0f, -48.0f })
        {
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld;
            e.prepare (kSampleRate);
            e.setParameters (measurementPreset(), true);
            std::vector<float> L, R;
            const int note = 60;
            e.noteOn (7, note, 1.0f, NoteExpression { bend });
            render (e, 0.6, L, R);

            const double expected = 440.0 * std::pow (2.0, (note + bend - 69.0) / 12.0);
            const double measured = estimateFrequency (L, (size_t) (0.2 * kSampleRate), L.size());
            const double cents = centsBetween (measured, expected);
            char buf[160];
            std::snprintf (buf, sizeof buf, "bend %+5.1f st -> %8.2f Hz (expected %8.2f Hz, %+.2f cents)", bend, measured, expected, cents);
            check (std::abs (cents) < 3.0, buf);
        }

        // Two notes, opposite bends at the same time.
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        auto p = measurementPreset();
        e.prepare (kSampleRate);
        e.setParameters (p, true);
        e.noteOn (1, 60, 1.0f);
        e.noteOn (2, 60, 1.0f);
        std::vector<float> L, R;
        render (e, 0.3, L, R, [&] (double) { e.setNotePitchBend (1, 12.0f); e.setNotePitchBend (2, -12.0f); });
        auto* v1 = e.getVoiceForKey (1);
        auto* v2 = e.getVoiceForKey (2);
        check (v1 && v2 && std::abs (v1->getCurrentPitch() - 72.0f) < 0.01f && std::abs (v2->getCurrentPitch() - 48.0f) < 0.01f,
               "two voices on the same key bend in opposite directions simultaneously");
    }

    //==========================================================================
    if (section ("4", "Analog drift: per-voice random walk"))
    {
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        auto p = solinaPreset();
        p.engineA.driftAmount = 1.0f;
        p.engineA.detuneCents = 0.0f;
        e.prepare (kSampleRate);
        e.setParameters (p, true);
        e.noteOn (1, 57, 1.0f);
        e.noteOn (2, 57, 1.0f);
        std::vector<float> L, R;
        double maxAbs = 0.0, maxDiff = 0.0, sumProd = 0, sumA = 0, sumB = 0;
        const double ref = 220.0;
        render (e, 20.0, L, R, [&] (double)
        {
            if (e.getVoiceForKey (1)->getDebugFrequency() <= 0.0f) return;   // before first block
            const double a = centsBetween (e.getVoiceForKey (1)->getDebugFrequency(), ref);
            const double b = centsBetween (e.getVoiceForKey (2)->getDebugFrequency(), ref);
            maxAbs  = std::max ({ maxAbs, std::abs (a), std::abs (b) });
            maxDiff = std::max (maxDiff, std::abs (a - b));
            sumProd += a * b; sumA += a * a; sumB += b * b;
        });
        const double corr = sumProd / std::sqrt (sumA * sumB + 1e-12);
        check (maxAbs <= 12.05 && maxAbs > 4.0, "drift at full reaches past +/-4 cents and stays within +/-12 (max " + std::to_string (maxAbs) + ")");
        check (maxDiff > 1.0, "two voices drift apart (max difference " + std::to_string (maxDiff) + " cents)");
        check (std::abs (corr) < 0.8, "voice drifts are uncorrelated - not a shared LFO (corr " + std::to_string (corr) + ")");
    }

    //==========================================================================
    if (section ("5", "Voice allocation & stealing"))
    {
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        e.prepare (kSampleRate);
        e.setParameters (solinaPreset(), true);
        std::vector<float> L, R;
        const int played = JousimiesEngine::kNumVoices + JousimiesEngine::kNumVoices / 2;
        for (int i = 0; i < played; ++i)
        {
            e.noteOn (1000 + i, 36 + i, 0.8f);
            render (e, 0.05, L, R);
        }
        render (e, 0.2, L, R);
        check (e.getNumActiveVoices() == JousimiesEngine::kNumVoices, "polyphony capped at " + std::to_string (JousimiesEngine::kNumVoices) + " voices (" + std::to_string (e.getNumActiveVoices()) + ")");
        bool newestPresent = true;
        for (int i = played - JousimiesEngine::kNumVoices; i < played; ++i) newestPresent &= (e.getVoiceForKey (1000 + i) != nullptr);
        check (newestPresent, "the " + std::to_string (JousimiesEngine::kNumVoices) + " newest notes are the ones sounding (last-note priority)");

        // No click from stealing: largest sample-to-sample jump stays small.
        float maxJump = 0.0f;
        for (size_t i = 1; i < L.size(); ++i) maxJump = std::max (maxJump, std::abs (L[i] - L[i - 1]));
        check (maxJump < 0.25f, "no hard discontinuities while stealing (max step " + std::to_string (maxJump) + ")");
        writeWav (outDir + "/05_voice_stealing.wav", L, R);
    }

    //==========================================================================
    if (section ("6", "Limiter ceiling under abuse"))
    {
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        auto p = solinaPreset();
        p.master.driveDb = 12.0f;
        p.master.outputGainDb = 6.0f;
        e.prepare (kSampleRate);
        e.setParameters (p, true);
        for (int i = 0; i < 16; ++i) e.noteOn (i + 1, 36 + i, 1.0f);
        std::vector<float> L, R;
        render (e, 2.0, L, R);
        float peak = 0.0f;
        for (size_t i = 0; i < L.size(); ++i) peak = std::max ({ peak, std::abs (L[i]), std::abs (R[i]) });
        check (peak <= dbToGain (-0.1f) + 1e-6f, "peak " + std::to_string (20 * std::log10 (peak)) + " dBFS <= -0.1 dBFS");
    }

    //==========================================================================
    if (section ("7", "CPU: 16 voices + ensemble + master"))
    {
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        e.prepare (kSampleRate);
        e.setParameters (solinaPreset(), true);
        for (int i = 0; i < 16; ++i) e.noteOn (i + 1, 40 + i * 2, 0.8f);
        std::vector<float> L (512), R (512);
        const int blocks = (int) (20.0 * kSampleRate / 512);
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b) e.render (L.data(), R.data(), 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double load = 100.0 * secs / 20.0;
        std::printf ("  20 s of audio rendered in %.3f s -> %.2f%% of one core\n", secs, load);
        check (load < 15.0, "16 voices under 15% of one core on this machine");
    }


    //==========================================================================
    if (section ("8", "Granular layer: grains transposed -12 st"))
    {
        GranularLayer gr;
        gr.prepare ((float) kSampleRate, 0x1234u);
        GranularParams gp;
        gp.pitchSemis = -12.0f; gp.scatterCents = 0.0f; gp.stereoWidth = 0.0f; gp.sizeJitter = 0.0f; gp.positionSeconds = 0.3f;
        gr.setParameters (gp);
        std::vector<float> outL;
        double phase = 0.0;
        for (int pos = 0; pos < (int) (3.0 * kSampleRate); pos += kControlBlock)
        {
            float inL[kControlBlock], inR[kControlBlock], oL[kControlBlock] = {}, oR[kControlBlock] = {};
            for (int i = 0; i < kControlBlock; ++i) { inL[i] = inR[i] = 0.5f * (float) std::sin (phase); phase += 2.0 * 3.14159265358979 * 440.0 / kSampleRate; }
            gr.process (inL, inR, oL, oR, kControlBlock, true);
            outL.insert (outL.end(), oL, oL + kControlBlock);
        }
        const double fq = estimateFrequency (outL, (size_t) (1.0 * kSampleRate), outL.size());
        check (std::abs (centsBetween (fq, 220.0)) < 15.0, "440 Hz in -> " + std::to_string (fq) + " Hz out (expected 220 Hz)");
    }

    //==========================================================================
    auto choirOnly = [] (Vowel v)
    {
        auto p = measurementPreset();
        p.engineA.cutoffHz = 9000.0f;
        p.layers.choirOn = true; p.layers.xyY = 1.0f; p.layers.xyX = 0.0f;
        p.layers.vowelA = v; p.layers.vowelB = v; p.layers.vowelMorph = 0.0f; p.layers.vowelLfoDepth = 0.0f;
        p.layers.choirAir = 0.0f; p.layers.choirToneHz = 12000.0f;
        return p;
    };
    auto highFraction = [] (const std::vector<float>& x, size_t from)
    {
        // energy above ~1.2 kHz (two one-pole highpasses) over total energy
        const float a = 1.0f - std::exp (-2.0f * 3.14159265f * 1200.0f / (float) kSampleRate);
        float lp1 = 0, lp2 = 0; double hi = 0, all = 0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            lp1 += a * (x[i] - lp1); const float h1 = x[i] - lp1;
            lp2 += a * (h1 - lp2);   const float h2 = h1 - lp2;
            if (i >= from) { hi += h2 * h2; all += x[i] * x[i]; }
        }
        return hi / std::max (1e-12, all);
    };

    if (section ("9", "Formant choir: vowel A is brighter than vowel U"))
    {
        double frac[2] = {};
        int k = 0;
        for (Vowel v : { Vowel::A, Vowel::U })
        {
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld;
            e.prepare (kSampleRate);
            e.setParameters (choirOnly (v), true);
            std::vector<float> L, R;
            for (int n : { 48, 55, 60 }) e.noteOn (n, n, 0.9f);
            render (e, 1.5, L, R);
            frac[k++] = highFraction (L, (size_t) (0.5 * kSampleRate));
        }
        check (frac[0] > 1.5 * frac[1], "energy above 1.2 kHz: A " + std::to_string (frac[0]) + " vs U " + std::to_string (frac[1]));
    }

    //==========================================================================
    if (section ("9b", "Choir level: against the strings, from vowel to vowel and along the keyboard"))
    {
        auto level = [] (const EngineParameters& p, std::initializer_list<int> notes, double seconds)
        {
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true);
            int key = 1;
            for (int n : notes) e.noteOn (key++, n, 0.8f);
            std::vector<float> L, R;
            render (e, seconds, L, R);
            return 20.0 * std::log10 (std::max (1e-9, rms (L, 0.6, seconds)));
        };
        EngineParameters p;
        p.fx = {};
        p.layers.xyX = 0.0f; p.layers.xyY = 0.0f;
        const double strings = level (p, { 48, 55, 60, 63, 67, 70 }, 2.5);
        p.layers.choirOn = true; p.layers.xyY = 1.0f; p.layers.vowelLfoDepth = 0.0f;
        double lo = 1e9, hi = -1e9;
        for (int v = 0; v < kNumVowels; ++v)
        {
            p.layers.vowelA = p.layers.vowelB = (Vowel) v;
            const double d = level (p, { 48, 55, 60, 63, 67, 70 }, 2.5) - strings;
            lo = std::min (lo, d); hi = std::max (hi, d);
        }
        check (lo > -1.0 && hi < 7.0 && hi - lo < 4.0,
               "a chord on the choir is as loud as on the strings, whichever of the " + std::to_string (kNumVowels) + " vowels (" + std::to_string (lo) + " to " + std::to_string (hi) + " dB against the strings)");

        double worst = 0.0;
        for (Vowel v : { Vowel::A, Vowel::I, Vowel::MM })
        {
            p.layers.vowelA = p.layers.vowelB = v;
            double mn = 1e9, mx = -1e9;
            for (int n = 36; n <= 84; n += 4) { const double d = level (p, { n }, 1.2); mn = std::min (mn, d); mx = std::max (mx, d); }
            worst = std::max (worst, mx - mn);
        }
        // 0.4.1: 15 dB, not 11. The owner wants the vowel as the main element of a choir, so the body
        // that evened the notes out is held back; the hum (MM) is the least even, at about 14 dB.
        check (worst < 15.0, "single notes from C2 to C6 stay within " + std::to_string (worst) + " dB of each other on A, I and MM (0.3.1: about 20 dB)");
    }

    //==========================================================================
    if (section ("10", "Choir vibrato: silent for 300 ms, then about +/-8 cents"))
    {
        auto p = choirOnly (Vowel::A);
        p.expression.choirVibratoCents = 8.0f;
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        e.prepare (kSampleRate);
        e.setParameters (p, true);
        e.noteOn (1, 57, 0.9f);
        std::vector<float> L, R;
        double earlyMax = 0.0, lateMin = 1e9, lateMax = -1e9;
        render (e, 2.0, L, R, [&] (double t)
        {
            auto* v = e.getVoiceForKey (1);
            if (v == nullptr || v->getDebugFrequency() <= 0.0f) return;
            const double c = centsBetween (v->getDebugFrequency(), 220.0);
            if (t > 0.02 && t < 0.28) earlyMax = std::max (earlyMax, std::abs (c));
            if (t > 1.0) { lateMin = std::min (lateMin, c); lateMax = std::max (lateMax, c); }
        });
        check (earlyMax < 1.0, "no vibrato in the first 280 ms (max " + std::to_string (earlyMax) + " cents)");
        check (lateMax - lateMin > 12.0 && lateMax - lateMin < 20.0, "full vibrato after 1 s: " + std::to_string (lateMax - lateMin) + " cents peak to peak (expected ~16)");
    }

    //==========================================================================
    if (section ("11", "Trance gate: alternating 1/16 steps"))
    {
        auto p = measurementPreset();
        p.gate.on = true; p.gate.division = 2; p.gate.steps = 16; p.gate.depth = 1.0f; p.gate.length = 1.0f;
        p.gate.swing = 0.0f; p.gate.attackMs = 1.0f; p.gate.releaseMs = 1.0f;
        for (int i = 0; i < kGateMaxSteps; ++i) p.gate.levels[(size_t) i] = (i % 2 == 0) ? 1.0f : 0.0f;
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        e.prepare (kSampleRate);
        e.setParameters (p, true);
        e.setTransport (120.0, 0.0, false);
        e.noteOn (1, 60, 1.0f);
        std::vector<float> L, R;
        render (e, 2.0, L, R);
        const size_t step = (size_t) (0.125 * kSampleRate);
        double on = 0, off = 0; int nOn = 0, nOff = 0;
        for (size_t k = 4; k < 15; ++k)
        {
            double s = 0;
            const size_t a = k * step + step / 5, b = (k + 1) * step - step / 5;
            for (size_t i = a; i < b; ++i) s += L[i] * L[i];
            s = std::sqrt (s / (double) (b - a));
            if (k % 2 == 0) { on += s; ++nOn; } else { off += s; ++nOff; }
        }
        const double ratioDb = 20.0 * std::log10 ((on / nOn) / std::max (1e-9, off / nOff));
        check (ratioDb > 30.0, "open steps are " + std::to_string (ratioDb) + " dB louder than closed steps");
        check (kNumGatePatterns >= 16, std::to_string (kNumGatePatterns) + " ready-made gate patterns");
    }

    //==========================================================================
    if (section ("12", "Bowshots"))
    {
        auto bowPreset = []
        {
            auto p = measurementPreset();
            p.engineA.ampRelease = 0.05f;
            p.bowshots.on = 1; p.bowshots.phrase = 0; p.bowshots.length = 1.0f; p.bowshots.swell = 0.5f;
            return p;
        };
        auto bowNotesNow = [] (JousimiesEngine& e)
        {
            std::multiset<int> s;
            for (auto& v : e.getVoices()) if (v.isActive() && v.isHeld() && v.getKey() >= BowshotsPlayer::kKeyBase) s.insert (v.getNote());
            return s;
        };
        auto expectedAt = [] (const BowSettings& s, int rootPc, int minor, double beat)
        {
            std::multiset<int> out;
            for (auto& n : bowPassNotes (s, rootPc, minor, 0)) if (n.at <= beat + 1e-6 && n.at + n.len > beat + 1e-6) out.insert (n.note);
            return out;
        };

        {   // a) On: a held key plays the phrase at once, in that key's chord; the key itself stays silent
            const auto p = bowPreset();
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 0.0, false);
            std::vector<float> L, R;
            render (e, 0.2, L, R);
            check (bowNotesNow (e).empty() && e.getBowshotsPosition() < 0.0f, "On with no key held: nothing plays");
            e.noteOn (1, 48, 0.9f);
            render (e, 0.1, L, R);
            check (bowNotesNow (e) == expectedAt (p.bowshots, 0, -1, 0.0) && e.getBowshotsRootPc() == 0,
                   "On: holding C3 plays the phrase's first chord in C at once, without Play (" + std::to_string (bowNotesNow (e).size()) + " notes)");
            check (e.getVoiceForKey (1) == nullptr && e.isKeyAlive (1), "the held key itself stays silent (Bowshots plays instead)");

            // c) the leading key's per-note bend reaches every note
            e.setNotePitchBend (1, 2.0f);
            render (e, 0.1, L, R);
            bool allBent = true; int count = 0;
            for (auto& v : e.getVoices())
                if (v.isActive() && v.isHeld() && v.getKey() >= BowshotsPlayer::kKeyBase)
                { ++count; allBent &= std::abs (v.getCurrentPitch() - (float) v.getNote() - 2.0f) < 0.02f; }
            check (count > 0 && allBent, "a per-note bend on the held key moves all " + std::to_string (count) + " phrase notes by +2 st");

            // d) letting go stops it; the next key starts it again from the first chord
            e.noteOff (1);
            render (e, 0.3, L, R);
            check (bowNotesNow (e).empty() && e.getBowshotsPosition() < 0.0f && ! e.isKeyAlive (1), "letting go of the key stops the phrase");
            e.noteOn (2, 50, 0.9f);
            render (e, 0.1, L, R);
            check (bowNotesNow (e) == expectedAt (p.bowshots, 2, -1, 0.0), "the next key (D3) starts the phrase again from its first chord, in D");
            e.noteOff (2);
            render (e, 2.0, L, R);
            check (e.getNumActiveVoices() == 0, "after the last key everything dies away (no stuck notes)");
        }
        {   // b) a held major third turns the minor phrase major (Mixolydian)
            const auto p = bowPreset();
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 0.0, false);
            e.noteOn (1, 48, 0.9f); e.noteOn (2, 52, 0.9f);
            std::vector<float> L, R;
            render (e, 0.1, L, R);
            const auto now = bowNotesNow (e);
            check (now == expectedAt (p.bowshots, 0, 0, 0.0) && now.count (64) == 1 && now.count (63) == 0, "C + E held: the chord turns major (E4 instead of Eb4)");

            // only the lowest key leads: a bend on E does nothing
            e.setNotePitchBend (2, 5.0f);
            render (e, 0.05, L, R);
            bool unbent = true;
            for (auto& v : e.getVoices()) if (v.isActive() && v.getKey() >= BowshotsPlayer::kKeyBase) unbent &= std::abs (v.getCurrentPitch() - (float) v.getNote()) < 0.02f;
            check (unbent, "a bend on a higher held key does not move the phrase (the lowest key leads)");
        }
        {   // e) Hold keeps the chord after the key goes up; Pause / Play / Stop work on it
            auto p = bowPreset(); p.bowshots.hold = 1;
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 0.0, false);
            e.noteOn (1, 48, 0.9f);
            std::vector<float> L, R;
            render (e, 0.1, L, R);
            e.noteOff (1);
            render (e, 2.5, L, R);
            check (! bowNotesNow (e).empty() && e.getBowshotsPosition() > 4.0f, "with Hold the phrase keeps playing after the key is released (now at beat " + std::to_string (e.getBowshotsPosition()) + ")");
            check (! e.isKeyAlive (1), "with Hold the released key is handed back to the host (Bowshots keeps the chord, not the key)");

            e.setBowshotsDeck (BowshotsPlayer::kDeckPause);
            render (e, 0.3, L, R);
            const float pausedAt = e.getBowshotsPosition();
            check (bowNotesNow (e).empty() && pausedAt > 4.0f, "Pause silences it with the chord held, and keeps the place (beat " + std::to_string (pausedAt) + ")");
            render (e, 1.0, L, R);
            check (bowNotesNow (e).empty() && std::abs (e.getBowshotsPosition() - pausedAt) < 1e-4f, "while paused nothing plays and the place stays");
            e.setBowshotsDeck (BowshotsPlayer::kDeckPlay);
            render (e, 0.05, L, R);
            check (! bowNotesNow (e).empty() && e.getBowshotsPosition() > pausedAt && e.getBowshotsPosition() < pausedAt + 0.2f, "Play goes on from where Pause left it (beat " + std::to_string (e.getBowshotsPosition()) + ", " + std::to_string (bowNotesNow (e).size()) + " notes)");

            e.setBowshotsDeck (BowshotsPlayer::kDeckStop);
            render (e, 1.0, L, R);
            check (bowNotesNow (e).empty() && e.getBowshotsPosition() < 0.0f, "Stop ends it, and lets go of the chord Hold kept");
            e.setBowshotsDeck (BowshotsPlayer::kDeckPlay);
            render (e, 0.05, L, R);
            check (bowNotesNow (e) == expectedAt (p.bowshots, 0, -1, 0.0), "after Stop, Play starts again from the first chord, in the last chord played (C)");

            // a key pressed while paused always plays (the synth is never left paused and silent)
            e.setBowshotsDeck (BowshotsPlayer::kDeckPause);
            render (e, 0.2, L, R);
            check (bowNotesNow (e).empty(), "paused again: silent");
            e.noteOn (3, 53, 0.9f);
            render (e, 0.1, L, R);
            check (bowNotesNow (e) == expectedAt (p.bowshots, 5, -1, 0.0), "a key pressed while paused plays at once (F3: the phrase from its first chord, in F)");
        }
        {   // f) following the song: a key pressed at beat 5 joins bar 2's chord at once
            const auto p = bowPreset();
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 5.0, true);
            std::vector<float> L0, R0;
            render (e, 0.05, L0, R0);
            check (bowNotesNow (e).empty(), "the song playing does not start Bowshots by itself");
            e.setTransport (120.0, 5.0, true);
            e.noteOn (1, 48, 0.9f);
            std::vector<float> L, R;
            render (e, 0.05, L, R);
            check (bowNotesNow (e) == expectedAt (p.bowshots, 0, -1, 5.0) && std::abs (e.getBowshotsPosition() - 5.1f) < 0.05f,
                   "with the song at beat 5, a key joins the chord under way (bar 2) at once, in time");
        }
        {   // g) Play / Stop try the phrase out with no key, Bowshots on
            const auto p = bowPreset();
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 0.0, false);
            e.setBowshotsDeck (BowshotsPlayer::kDeckPlay);
            std::vector<float> L, R;
            render (e, 0.1, L, R);
            check (bowNotesNow (e) == expectedAt (p.bowshots, 9, -1, 0.0), "Play with no key held plays the phrase in A");
            e.setBowshotsDeck (BowshotsPlayer::kDeckStop);
            render (e, 0.1, L, R);
            check (bowNotesNow (e).empty(), "Stop ends it");
        }
        {   // i) Off: keys play the synth as usual, and Play / Pause / Stop still try the phrase out
            auto p = bowPreset(); p.bowshots.on = 0;
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 0.0, false);
            std::vector<float> L, R;
            e.noteOn (1, 50, 0.9f);
            render (e, 0.2, L, R);
            check (e.getVoiceForKey (1) != nullptr && bowNotesNow (e).empty() && rms (L, 0.05, 0.2) > 1e-3,
                   "Off: a key plays its own note and no phrase");
            e.noteOff (1);
            render (e, 0.5, L, R);
            e.setBowshotsDeck (BowshotsPlayer::kDeckPlay);
            render (e, 0.1, L, R);
            check (bowNotesNow (e) == expectedAt (p.bowshots, 2, -1, 0.0), "Off: Play tries the phrase out, in the last key played (D)");
            e.noteOn (2, 60, 0.9f);
            render (e, 0.1, L, R);
            check (e.getVoiceForKey (2) != nullptr && ! bowNotesNow (e).empty(), "Off: keys keep playing the synth while the phrase is tried out");
            e.noteOff (2);
            e.setBowshotsDeck (BowshotsPlayer::kDeckPause);
            render (e, 0.3, L, R);
            check (bowNotesNow (e).empty() && e.getBowshotsPosition() >= 0.0f, "Off: Pause keeps the place");
            e.setBowshotsDeck (BowshotsPlayer::kDeckStop);
            render (e, 0.3, L, R);
            check (bowNotesNow (e).empty() && e.getBowshotsPosition() < 0.0f, "Off: Stop ends it");
        }
        {   // j) switching Bowshots off while a key is down: the key plays as a plain note; on again: it leads a phrase
            auto p = bowPreset();
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 0.0, false);
            std::vector<float> L, R;
            e.noteOn (1, 48, 0.9f);
            render (e, 0.2, L, R);
            p.bowshots.on = 0; e.setParameters (p);
            render (e, 0.2, L, R);
            check (bowNotesNow (e).empty() && e.getVoiceForKey (1) != nullptr, "switching Off with a key down: the phrase stops and the key plays its own note");
            p.bowshots.on = 1; e.setParameters (p);
            render (e, 0.2, L, R);
            check (! bowNotesNow (e).empty() && e.isKeyAlive (1), "switching On with a key down: the key leads a phrase again");
            e.noteOff (1);
            render (e, 2.0, L, R);
            check (e.getNumActiveVoices() == 0 && ! e.isKeyAlive (1), "and letting go ends everything");
        }
        {   // h) MIDI export
            BowSettings s; s.on = 1; s.phrase = 1; s.flair = 1;
            const auto ev = bowNotes (s, 0, -1, 4);
            const auto file = bowMidiFile (ev, 120.0, "test");
            int noteOns = 0;
            for (size_t i = 0; i + 2 < file.size(); ++i) if (file[i] == 0x90) ++noteOns;
            check (file.size() > 22 && file[0] == 'M' && file[1] == 'T' && file[2] == 'h' && file[3] == 'd' && noteOns >= (int) ev.size(),
                   "Save as MIDI: a valid file with " + std::to_string (ev.size()) + " notes over 4 passes (Flair on)");
            const auto again = bowNotes (s, 0, -1, 4);
            bool same = again.size() == ev.size();
            for (size_t i = 0; same && i < ev.size(); ++i) same = again[i].note == ev[i].note && std::abs (again[i].at - ev[i].at) < 1e-9;
            check (same, "Flair is repeatable: the same seed plays the same notes");
        }

        // Listening examples (with the presets' FX).
        for (auto [preset, file, playing, bpm] : { std::tuple<const char*, const char*, bool, double> { "TEST Bowshots Melancholy", "/10_bowshots_melancholy_hold_C3.wav", false, 90.0 },
                                                    { "TEST Bowshots Dark Pulse", "/11_bowshots_dark_pulse_song_110bpm.wav", true, 110.0 } })
        {
            uint32_t order = 0;
            auto p = loadPreset (preset, &order);
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (bpm, 0.0, playing);
            std::vector<float> L, R;
            render (e, 0.05, L, R);
            e.noteOn (1, 48, 0.85f);
            e.setBowshotsDeck (BowshotsPlayer::kDeckPlay);
            render (e, 15.0, L, R);
            e.noteOff (1);
            p.bowshots.on = 0; e.setParameters (p);   // Hold off -> let it ring out
            render (e, 4.0, L, R);
            float peak = 0.0f;
            for (float v : L) peak = std::max (peak, std::abs (v));
            writeWav (outDir + file, L, R);
            check (peak > 0.05f && peak <= dbToGain (-0.1f) + 1e-6f, std::string (preset) + " renders (peak " + std::to_string (20 * std::log10 (peak)) + " dBFS)");
        }
    }

    if (section ("12b", "Bowshots library: every phrase, as written and with Flair"))
    {
        int perGenre[kBowGenres] = {}, perRole[kBowRoles] = {}, perMood[kBowMoods] = {};
        int bad = 0, lowest = 127, highest = 0, most = 0, overlapping = 0;
        long notes = 0;
        std::set<std::string> names;
        static BowNote pass[kBowMost];
        for (int i = 0; i < kNumBowPhrases; ++i)
        {
            const auto& info = kBowPhrases[i];
            ++perGenre[info.genre]; ++perRole[info.role]; ++perMood[info.mood];
            names.insert (info.name);
            notes += info.numNotes;
            for (int flair = 0; flair < 2; ++flair)
                for (long p = 0; p < (flair ? 4 : 1); ++p)
                {
                    BowSettings s; s.on = 1; s.phrase = i; s.flair = flair; s.seed = 7 + i;
                    const int n = buildBowPass (s, p, pass, kBowMost);
                    const double beats = bowPassBeats (s);
                    bool ok = n > 0 && n < kBowMost && beats >= 4.0;
                    for (int k = 0; k < n && ok; ++k)
                    {
                        ok = pass[k].at >= 0.0f && pass[k].at < beats + 0.5 && pass[k].len > 0.0f && pass[k].vel > 0.0f && pass[k].vel <= 1.0f;
                        for (int rootPc : { 9, 8 })   // the lowest and the highest key a phrase can be played in
                        {
                            const int note = bowRootNote (info.role, rootPc) + bowSemis (pass[k].deg, info.scale, pass[k].alt);
                            lowest = std::min (lowest, note); highest = std::max (highest, note);
                        }
                        // a line is one note at a time (a legato overlap of a tick or two is fine)
                        if (info.role == kRoleLine && flair == 0 && k + 1 < n && pass[k].at + pass[k].len > pass[k + 1].at + 0.2f) ++overlapping;
                    }
                    most = std::max (most, n);
                    if (! ok) { ++bad; std::printf ("  !! phrase %d (%s), flair %d, pass %ld\n", i, info.name, flair, p); }
                }
        }
        std::printf ("  %d phrases, %ld notes as written; the busiest pass has %d notes; MIDI notes %d to %d over all keys\n", kNumBowPhrases, notes, most, lowest, highest);
        std::printf ("  by genre:");
        for (int g = 0; g < kBowGenres; ++g) std::printf (" %s %d", kBowGenreNames[g], perGenre[g]);
        std::printf ("\n  by role:");
        for (int r = 0; r < kBowRoles; ++r) std::printf (" %s %d", kBowRoleNames[r], perRole[r]);
        std::printf ("\n  by mood:");
        for (int m = 0; m < kBowMoods; ++m) std::printf (" %s %d", kBowMoodNames[m], perMood[m]);
        std::printf ("\n");
        check (kNumBowPhrases >= 1200 && (int) names.size() == kNumBowPhrases, "every phrase has a name of its own");
        check (perRole[0] + perRole[1] + perRole[2] + perRole[3] == 1200 && ! bowInParts (kBowPhrases[1199].role) && (kNumBowPhrases == 1200 || bowInParts (kBowPhrases[1200].role)),
               "1,200 for any sound, and behind them the ones for players and singers");
        for (int i = 1200; i < kNumBowPhrases; ++i) --perGenre[kBowPhrases[i].genre];
        check (perGenre[0] == 200 && perGenre[1] == 200 && perGenre[2] == 100 && perGenre[3] == 100 && perGenre[4] == 100 && perGenre[5] == 200 && perGenre[6] == 200 && perGenre[7] == 100,
               "200 classical, 200 cinematic, 100 jazz, 100 soul, 100 gospel, 200 trance, 200 house, 100 hip-hop");
        check (bad == 0, "every phrase builds, as written and through four passes of Flair");
        check (lowest >= 21 && highest <= 108, "every note is on the piano in every key (A0 to C8)");
        check (overlapping == 0, "lines play one note at a time");
        check (std::string (kBowPhrases[0].name) == "Melancholy" && kBowPhrases[2].role == kRoleProgression && kBowPhrases[3].role == kRoleLine,
               "the four phrases of 0.3 keep their numbers (songs and presets store the number)");
    }

    //==========================================================================
    if (section ("13", "FX suite"))
    {
        auto renderWith = [] (const EngineParameters& p, std::vector<float>& L, std::vector<float>& R, const std::function<void (double)>& tick = {})
        {
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 0.0, false);
            for (int n : { 48, 55, 60, 64 }) e.noteOn (n, n, 0.8f);
            render (e, 1.5, L, R, tick ? [&] (double t) { tick (t); e.setParameters (p); } : std::function<void (double)> {});
            for (int n : { 48, 55, 60, 64 }) e.noteOff (n);
            render (e, 2.0, L, R);
        };
        const auto dryP = solinaPreset();
        std::vector<float> dryL, dryR;
        renderWith (dryP, dryL, dryR);

        const std::pair<int, std::vector<std::pair<int, float>>> setups[] = {
            { fx::FxDistort, { { fx::DistMix, 1.0f }, { fx::DistDrive, 0.6f }, { fx::DistType, 7.0f } } },
            { fx::FxPhaser,  { { fx::PhMix, 1.0f } } },
            { fx::FxChorus,  { { fx::ChMix, 1.0f }, { fx::ChType, 5.0f } } },
            { fx::FxDelay,   { { fx::DlMix, 0.5f }, { fx::DlFeed, 0.6f } } },
            { fx::FxReverb,  { { fx::RvMix, 0.5f }, { fx::RvDecay, 4.0f } } },
            { fx::FxComp,    { { fx::CMix, 1.0f }, { fx::CPush, 12.0f } } },
            { fx::FxEq,      { { fx::E1G, 9.0f }, { fx::E1F, 1000.0f }, { fx::ELoCut, 200.0f } } },
        };
        for (auto& [effect, values] : setups)
        {
            auto p = dryP;
            for (auto [param, v] : values) p.fx.v[(size_t) param] = v;
            std::vector<float> L, R;
            renderWith (p, L, R);
            double diff = 0, ref = 0; bool finite = true; float peak = 0;
            for (size_t i = 0; i < L.size(); ++i) { diff += (L[i] - dryL[i]) * (L[i] - dryL[i]); ref += dryL[i] * dryL[i]; finite &= std::isfinite (L[i]) && std::isfinite (R[i]); peak = std::max (peak, std::abs (L[i])); }
            const double changeDb = 10.0 * std::log10 (diff / std::max (1e-12, ref));
            check (finite && peak <= dbToGain (-0.1f) + 1e-6f && changeDb > -30.0,
                   std::string (fx::kFxNames[effect]) + ": active (difference " + std::to_string (changeDb) + " dB re dry), finite, under the ceiling");
            if (effect == fx::FxDelay || effect == fx::FxReverb)
            {
                double tail = 0, dryTail = 0;
                for (size_t i = (size_t) (3.0 * kSampleRate); i < L.size(); ++i) { tail += L[i] * L[i]; dryTail += dryL[i] * dryL[i]; }
                check (tail > 10.0 * dryTail, std::string (fx::kFxNames[effect]) + " leaves a tail after the notes end");
            }
        }

        {   // reordering while playing does not click; the FX Chain preset renders
            auto p = loadPreset ("TEST FX Chain");
            std::vector<float> L, R;
            int flips = 0;
            renderWith (p, L, R, [&] (double t)
            {
                const int k = (int) (t / 0.25);
                if (k != flips) { flips = k; fx::FxOrder o = fx::unpackOrder (p.fx.order); std::rotate (o.begin(), o.begin() + 1, o.end()); p.fx.order = fx::packOrder (o); }
            });
            float maxStep = 0.0f, peak = 0.0f;
            for (size_t i = 1; i < L.size(); ++i) { maxStep = std::max (maxStep, std::abs (L[i] - L[i - 1])); peak = std::max (peak, std::abs (L[i])); }
            check (maxStep < 0.2f, "changing the effect order " + std::to_string (flips) + " times while playing: no clicks (max step " + std::to_string (maxStep) + ")");

            std::vector<float> L2, R2;
            renderWith (loadPreset ("TEST FX Chain"), L2, R2);
            writeWav (outDir + "/12_fx_chain.wav", L2, R2);
        }
    }

    //==========================================================================
    if (section ("14", "Mod matrix: LFO 1 -> pitch"))
    {
        auto p = measurementPreset();
        p.lfo[0].shape = LfoShape::sine; p.lfo[0].rateHz = 2.0f; p.lfo[0].sync = false;
        p.modulation.matrix[0] = { ModSource::lfo1, ModDest::pitch, 0.05f };   // 0.05 x 24 st = +/-1.2 st
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true);
        e.noteOn (1, 60, 1.0f);
        std::vector<float> L, R;
        double lo = 1e9, hi = -1e9;
        render (e, 2.0, L, R, [&] (double t)
        {
            auto* v = e.getVoiceForKey (1);
            if (t < 0.2 || v == nullptr || v->getDebugFrequency() <= 0.0f) return;
            const double c = centsBetween (v->getDebugFrequency(), 261.6256);
            lo = std::min (lo, c); hi = std::max (hi, c);
        });
        check (hi - lo > 220.0 && hi - lo < 260.0, "pitch sweeps " + std::to_string (hi - lo) + " cents peak to peak (expected 240)");
    }

    //==========================================================================
    if (section ("15", "CPU: 16 voices + choir + granular + gate + all 7 effects"))
    {
        auto p = loadPreset ("TEST FX Chain");
        p.layers.choirOn = true; p.layers.xyY = 0.6f; p.layers.granularMix = 0.3f; p.layers.xyX = 0.7f;
        p.gate.on = true;
        p.fx.v[(size_t) fx::PhMix] = 0.3f; p.fx.v[(size_t) fx::RvMix] = 0.3f;
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true);
        for (int i = 0; i < 16; ++i) e.noteOn (i + 1, 40 + i * 2, 0.8f);
        std::vector<float> L (512), R (512);
        const int blocks = (int) (20.0 * kSampleRate / 512);
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b) e.render (L.data(), R.data(), 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double load = 100.0 * secs / 20.0;
        std::printf ("  20 s of audio rendered in %.3f s -> %.2f%% of one core\n", secs, load);
        check (load < 20.0, "everything on, 16 voices: under 20% of one core on this machine");
    }

    //==========================================================================
    if (section ("6b", "Safety net: a sample that is not a number"))
    {
        const auto eHeld = std::make_unique<JousimiesEngine>();
        JousimiesEngine& e = *eHeld;
        e.prepare (kSampleRate);
        auto p = solinaPreset();
        e.setParameters (p, true);
        e.noteOn (1, 60, 0.8f);
        std::vector<float> L, R;
        render (e, 0.5, L, R);
        check (e.getRecoveryCount() == 0, "a healthy run never trips the safety net");
        e.injectFaultForTest();   // one bad sample into the voice bus: it would live on in the ensemble, the delays and the reverb
        render (e, 0.1, L, R);
        const int tripped = e.getRecoveryCount();
        bool finite = true;
        for (size_t i = 0; i < L.size(); ++i) finite &= std::isfinite (L[i]) && std::isfinite (R[i]);
        e.noteOn (2, 64, 0.8f);
        const size_t from = L.size();
        render (e, 0.5, L, R);
        for (size_t i = from; i < L.size(); ++i) finite &= std::isfinite (L[i]) && std::isfinite (R[i]);
        check (tripped > 0 && finite, "a not-a-number in the chain never reaches the output (the engine started clean " + std::to_string (tripped) + " time)");
        check (rms (L, (double) from / kSampleRate + 0.1, (double) L.size() / kSampleRate) > 1e-3 && e.getRecoveryCount() == tripped,
               "and the next note plays as usual: no reload needed");
    }

    //==========================================================================
    if (section ("16", "Every factory preset: one chord (Cm, 2.4 s and its tail); every " + std::to_string (std::max (1, (int) factoryBank().size() / 30))
                     + "th one the whole phrase (Cm Ab Eb Bb, 2 s each, 4 s of tail)"))
    {
        const auto& bank = factoryBank();
        const int every = std::max (1, (int) bank.size() / 30);
        std::filesystem::create_directories (outDir + "/presets");

        // The plugin reads the bank with JUCE's XML parser, which drops a preset with a bare
        // '&' or '<' in an attribute (0.3.1 lost two presets and garbled a menu heading).
        // Check each preset is clean XML text, has what the browser needs, and a name of its own.
        {
            int clean = 0;
            std::set<std::string> seen;
            for (const auto& bp : bank)
            {
                const std::string& text = bp.text;
                bool ok = ! bp.name.empty() && ! bp.category.empty() && seen.insert (bp.name).second;
                for (size_t i = text.find ('&'); ok && i != std::string::npos; i = text.find ('&', i + 1))
                {
                    const std::string rest = text.substr (i, 6);
                    ok = rest.rfind ("&amp;", 0) == 0 || rest.rfind ("&lt;", 0) == 0 || rest.rfind ("&gt;", 0) == 0
                      || rest.rfind ("&quot;", 0) == 0 || rest.rfind ("&apos;", 0) == 0 || rest.rfind ("&#", 0) == 0;
                }
                // Inside the opening tag, '<' may only start it.
                const size_t tagEnd = text.find ('>');
                if (ok && tagEnd != std::string::npos)
                    ok = text.substr (1, tagEnd - 1).find ('<') == std::string::npos;
                if (! ok) std::printf ("  !! %s is not clean XML, has no category, or its name is taken\n", bp.name.c_str());
                clean += ok ? 1 : 0;
            }
            check (clean == (int) bank.size(), "all " + std::to_string (bank.size()) + " factory presets are clean XML with a category and a name of their own");

            // The first 900. (The Acoustic Strings follow them, see section 25, and forty choirs, see section 30.)
            std::map<std::string, int> genres, characters;
            int first = 0;
            for (; first < (int) bank.size() && bank[(size_t) first].category != kAcousticStrings; ++first) { ++genres[bank[(size_t) first].genre]; ++characters[bank[(size_t) first].character]; }
            check (first == 900 && genres.size() == 5 && genres["Trance"] == 180 && genres["House"] == 180 && genres["Ambient"] == 180
                     && genres["Cinematic"] == 180 && genres["Pop"] == 180,
                   "the first 900: 180 presets for each genre, Trance, House, Ambient, Cinematic, Pop");
            check (characters.size() == 4 && characters["Classic"] == 300 && characters["Morphing"] == 300
                     && characters["Unique"] == 150 && characters["Experimental"] == 150,
                   "the first 900: a third Classic, a third Morphing, a sixth Unique, a sixth Experimental");
        }

        const int chords[4][4] = { { 48, 51, 55, 60 }, { 44, 48, 51, 56 }, { 51, 55, 58, 63 }, { 46, 50, 53, 58 } };
        std::printf ("  %-28s %8s %8s %8s %9s %6s\n", "preset", "peak dB", "rms dB", "tail dB", "bright Hz", "corr");
        // The short check (one chord, clean and in level) for all the others, on every core.
        struct ShortCheck { bool finite = true; float peak = 0.0f; double rmsDb = -200.0; };
        std::vector<ShortCheck> shortChecks (bank.size());
        {
            std::atomic<size_t> next { 0 };
            std::vector<std::thread> pool;
            for (unsigned t = 0; t < std::max (1u, std::thread::hardware_concurrency()); ++t)
                pool.emplace_back ([&]
                {
                    for (size_t index = next++; index < bank.size(); index = next++)
                    {
                        if (index % (size_t) every == 0) continue;
                        auto p = presets::parametersFrom (bank[index].text);
                        p.bowshots.on = 0;
                        auto engine = std::make_unique<JousimiesEngine>();
                        auto& e = *engine;
                        e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 0.0, true);
                        std::vector<float> L, R;
                        for (int n = 0; n < 4; ++n) e.noteOn ((NoteKey) (1 + n), chords[0][n], 0.6f + 0.08f * (float) n);
                        render (e, 2.4, L, R);
                        for (int n = 0; n < 4; ++n) e.noteOff ((NoteKey) (1 + n));
                        const size_t held = L.size();
                        render (e, 1.2, L, R);
                        ShortCheck sc; double best = 0.0;
                        for (size_t i = 0; i < L.size(); ++i)
                        {
                            sc.finite = sc.finite && std::isfinite (L[i]) && std::isfinite (R[i]);
                            sc.peak = std::max (sc.peak, std::max (std::abs (L[i]), std::abs (R[i])));
                        }
                        // Slow sounds are loudest late and plucks early: the loudest 0.4 s counts.
                        const size_t win = (size_t) (0.4 * kSampleRate);
                        for (size_t from = 0; from + win <= held; from += win / 2)
                        {
                            double sum = 0;
                            for (size_t i = from; i < from + win; ++i) sum += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
                            best = std::max (best, std::sqrt (sum / (double) win));
                        }
                        sc.rmsDb = 20 * std::log10 (std::max (1e-9, best));
                        shortChecks[index] = sc;
                    }
                });
            for (auto& t : pool) t.join();
        }
        int inLevel = 0, shortOnes = 0;
        for (size_t index = 0; index < bank.size(); ++index)
        {
            const auto& name = bank[index].name;
            auto p = presets::parametersFrom (bank[index].text);
            p.bowshots.on = 0;   // the sound itself, not a phrase
            if (index % (size_t) every != 0)
            {
                const auto& sc = shortChecks[index];
                const bool ok = sc.finite && sc.peak <= dbToGain (-0.1f) + 1e-6f && sc.rmsDb > -40.0 && sc.rmsDb < -8.0;   // the slowest swells are still on their way up
                if (! ok) std::printf ("  !! %s: peak %.1f dB, loudest 0.4 s %.1f dB\n", name.c_str(), 20 * std::log10 (std::max (1e-9f, sc.peak)), sc.rmsDb);
                inLevel += ok ? 1 : 0;
                ++shortOnes;
                continue;
            }
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld; e.prepare (kSampleRate); e.setParameters (p, true); e.setTransport (120.0, 0.0, true);
            std::vector<float> L, R;
            NoteKey key = 1;
            for (int c = 0; c < 4; ++c)
            {
                for (int n = 0; n < 4; ++n) e.noteOn (key + n, chords[c][n], 0.6f + 0.08f * (float) n);
                render (e, 2.0, L, R);
                for (int n = 0; n < 4; ++n) e.noteOff (key + n);
                key += 4;
            }
            const size_t tailFrom = L.size();
            render (e, 4.0, L, R);

            bool finite = true; float peak = 0.0f;
            double sum = 0, diff = 0, lr = 0, ll = 0, rr = 0, tail = 0;
            const size_t a = (size_t) (0.5 * kSampleRate), b = tailFrom;
            for (size_t i = 0; i < L.size(); ++i)
            {
                finite &= std::isfinite (L[i]) && std::isfinite (R[i]);
                peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i])));
                if (i >= a && i < b)
                {
                    sum += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
                    const double d = (double) L[i] - L[i - 1];
                    diff += d * d;
                    lr += (double) L[i] * R[i]; ll += (double) L[i] * L[i]; rr += (double) R[i] * R[i];
                }
                if (i >= L.size() - (size_t) kSampleRate) tail += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
            }
            // Plucks fade within a chord, so the level is the louder of: the whole held part, or the first 0.4 s of each chord.
            double onsets = 0;
            for (int c = 0; c < 4; ++c)
                for (size_t i = (size_t) (c * 2.0 * kSampleRate); i < (size_t) ((c * 2.0 + 0.4) * kSampleRate); ++i)
                    onsets += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
            const double level = std::max (std::sqrt (sum / (double) (b - a)), std::sqrt (onsets / (4 * 0.4 * kSampleRate)));
            const double tailRms = std::sqrt (tail / kSampleRate);
            const double bright = kSampleRate / (2.0 * 3.14159265) * std::sqrt (diff / std::max (1e-12, ll));
            const double corr = lr / std::sqrt (std::max (1e-12, ll * rr));
            const double peakDb = 20 * std::log10 (std::max (1e-9f, peak)), rmsDb = 20 * std::log10 (std::max (1e-9, level));
            std::printf ("  %-28s %8.1f %8.1f %8.1f %9.0f %6.2f\n", name.c_str(), peakDb, rmsDb, 20 * std::log10 (std::max (1e-9, tailRms)), bright, corr);
            writeWav (outDir + "/presets/" + name + ".wav", L, R);
            const double least = p.engineA.ampAttack > 2.0f ? -40.0 : -30.0;   // (a swell longer than its chord is still on its way up when the chord ends)
            check (finite && peak <= dbToGain (-0.1f) + 1e-6f && rmsDb > least && rmsDb < -9.0,
                   name + ": clean and in level (peak " + std::to_string ((int) std::lround (peakDb)) + " dB, rms " + std::to_string ((int) std::lround (rmsDb)) + " dB)");
        }
        check (inLevel == shortOnes, "the other " + std::to_string (shortOnes) + " presets: one chord each, clean and in level");
    }

    if (section ("17", "Chords stay clean: intermodulation in the stages every note passes through"))
    {
        // Two tones (300 Hz + 400 Hz, 0.7 peak together: a loud chord on the string bus)
        // through the ensemble and the tape stage. A bent curve here mixes the notes into
        // sum and difference tones (100, 200, 500, 700 Hz): the growl heard on chords with
        // the filter low, where no bright harmonics cover it.
        const int n = 1 << 16, warm = 24000;
        auto measure = [&] (bool ensembleOn, bool tapeOn)
        {
            Ensemble ens; ens.prepare ((float) kSampleRate);
            EnsembleParams ep; ep.mix = 0.7f; ens.setParameters (ep, true);
            TapeSaturation tape; tape.prepare ((float) kSampleRate); tape.setDrive (2.5f, true);
            std::vector<float> L ((size_t) (n + warm)), R ((size_t) (n + warm));
            for (size_t i = 0; i < L.size(); ++i)
                L[i] = R[i] = 0.35f * (float) (std::sin (kTwoPi * 300.0 * (double) i / kSampleRate) + std::sin (kTwoPi * 400.0 * (double) i / kSampleRate));
            for (int pos = 0; pos < (int) L.size(); pos += kControlBlock)
            {
                const int m = std::min (kControlBlock, (int) L.size() - pos);
                if (ensembleOn) ens.process (L.data() + pos, R.data() + pos, m);
                if (tapeOn) tape.process (L.data() + pos, R.data() + pos, m);
            }
            auto band = [&] (double centre)   // Hann-windowed power within +/-25 Hz
            {
                double sum = 0;
                for (double f = centre - 25; f <= centre + 25; f += 1.0)
                {
                    double re = 0, im = 0;
                    for (int i = 0; i < n; ++i)
                    {
                        const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / (n - 1)), ph = kTwoPi * f * i / kSampleRate;
                        re += L[(size_t) (warm + i)] * w * std::cos (ph); im += L[(size_t) (warm + i)] * w * std::sin (ph);
                    }
                    sum += re * re + im * im;
                }
                return sum;
            };
            const double tones = band (300) + band (400), products = band (100) + band (200) + band (500) + band (700);
            return 10 * std::log10 (products / tones);
        };
        const double ensImd = measure (true, false), tapeImd = measure (false, true), bothImd = measure (true, true);
        std::printf ("  intermodulation: ensemble %.1f dB, tape (2.5 dB drive) %.1f dB, both %.1f dB\n", ensImd, tapeImd, bothImd);
        check (ensImd < -50.0 && tapeImd < -50.0 && bothImd < -45.0,
               "a loud chord stays clean through the ensemble and the tape stage (0.3.1: about -30 dB)");
    }

    //==========================================================================
    if (section ("18", "Envelope bends: a bend changes the shape of a segment, never its time"))
    {
        const float A = 0.2f, D = 0.3f, S = 0.5f, Rl = 0.4f;
        for (float c : { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f })
        {
            AdsrEnvelope env;
            env.prepare ((float) kSampleRate);
            env.setParameters (A, D, S, Rl, c, c, c);
            env.noteOn();
            const int offAt = (int) kSampleRate;                       // the key goes up after 1 s
            double attackEnd = -1, decayEnd = -1, releaseEnd = -1, worst = 0.0;
            float halfAttack = 0, quarterRelease = 0, prev = 0;
            bool oneWay = true;
            for (int i = 0; i < (int) (2.0 * kSampleRate); ++i)
            {
                if (i == offAt) env.noteOff();
                const auto before = env.getStage();
                const float v = env.process();
                const double t = (double) (i + 1) / kSampleRate;
                if (attackEnd < 0 && env.getStage() == AdsrEnvelope::Stage::decay)   attackEnd = t;
                if (decayEnd < 0 && env.getStage() == AdsrEnvelope::Stage::sustain)  decayEnd = t;
                if (releaseEnd < 0 && i >= offAt && ! env.isActive())                releaseEnd = t - 1.0;
                if (i == (int) (0.5 * A * kSampleRate))                              halfAttack = v;
                if (i == offAt + (int) (0.25 * Rl * kSampleRate))                    quarterRelease = v / S;
                if (before == AdsrEnvelope::Stage::attack && v < prev - 1.0e-6f)     oneWay = false;
                if ((before == AdsrEnvelope::Stage::decay || before == AdsrEnvelope::Stage::release) && v > prev + 1.0e-6f) oneWay = false;
                prev = v;

                // The window draws attackShape() / fallShape(): the engine must play the same curve.
                float drawn = v;
                if (t <= A)                              drawn = AdsrEnvelope::attackShape ((float) (t / A), c);
                else if (t <= A + D)                     drawn = S + (1.0f - S) * AdsrEnvelope::fallShape ((float) ((t - A) / D), AdsrEnvelope::kDecaySharpness, c);
                else if (t > 1.0 && t <= 1.0 + Rl)       drawn = S * AdsrEnvelope::fallShape ((float) ((t - 1.0) / Rl), AdsrEnvelope::kReleaseSharpness, c);
                worst = std::max (worst, (double) std::abs (drawn - v));
            }
            std::printf ("  bend %+.1f: attack %.1f ms, decay %.1f ms, release over after %.1f ms; half-way up %.2f, a quarter into the release %.2f; off the drawn curve by %.4f at most\n",
                         (double) c, attackEnd * 1000, (decayEnd - attackEnd) * 1000, releaseEnd * 1000, (double) halfAttack, (double) quarterRelease, worst);
            const std::string tag = "bend " + std::to_string ((int) std::lround (c * 100)) + " %: ";
            check (std::abs (attackEnd - A) < 0.003 && std::abs (decayEnd - attackEnd - D) < 0.006,
                   tag + "attack and decay take their set time (200 ms, 300 ms)");
            // A release bent early is under -100 dB (and switched off) before its time is up; it is never late.
            check (releaseEnd > 0 && releaseEnd <= Rl + 0.004 && (c > 0.0f || releaseEnd > Rl * 0.97),
                   tag + "release is over on time (400 ms)");
            check (oneWay && worst < 0.01, tag + "moves one way only and follows the curve the window draws");
            if (c == 1.0f)  check (halfAttack > 0.9f && quarterRelease < 0.08f, "bend +100 %: moves early (snappy attack, plucked release)");
            if (c == 0.0f)  check (halfAttack > 0.6f && halfAttack < 0.75f && quarterRelease > 0.12f && quarterRelease < 0.25f, "no bend: the analog shape of 0.3.9");
            if (c == -1.0f) check (halfAttack < 0.15f && quarterRelease > 0.9f, "bend -100 %: waits, then moves late (a swell, a level that holds and drops)");
        }

        // Long segments at a high sample rate: a step of the level is smaller there than a
        // float can hold, so an envelope that steps its level stands still. Every segment
        // must still end on time (8 s each, 192 kHz, every bend).
        {
            bool onTime = true;
            double worstMs = 0.0;
            for (float c : { -1.0f, -0.3f, 0.0f, 0.3f, 1.0f })
            {
                const double sr = 192000.0;
                AdsrEnvelope env;
                env.prepare ((float) sr);
                env.setParameters (8.0f, 8.0f, 0.6f, 8.0f, c, c, c);
                env.noteOn();
                double attackEnd = -1, decayEnd = -1, releaseEnd = -1;
                const int offAt = (int) (17.0 * sr);
                for (int i = 0; i < (int) (26.0 * sr); ++i)
                {
                    if (i == offAt) env.noteOff();
                    env.process();
                    const double t = (double) (i + 1) / sr;
                    if (attackEnd < 0 && env.getStage() == AdsrEnvelope::Stage::decay)  attackEnd = t;
                    if (decayEnd < 0 && env.getStage() == AdsrEnvelope::Stage::sustain) decayEnd = t;
                    if (releaseEnd < 0 && i >= offAt && ! env.isActive())               releaseEnd = t - 17.0;
                }
                const bool ok = std::abs (attackEnd - 8.0) < 0.02 && std::abs (decayEnd - 16.0) < 0.02 && releaseEnd > 0 && releaseEnd < 8.02 && (c > 0.0f || releaseEnd > 7.7);
                if (! ok) std::printf ("  !! bend %+.1f: attack ends at %.3f s, decay at %.3f s, release after %.3f s\n", (double) c, attackEnd, decayEnd, releaseEnd);
                onTime = onTime && ok;
                worstMs = std::max ({ worstMs, std::abs (attackEnd - 8.0) * 1000, std::abs (decayEnd - 16.0) * 1000 });
            }
            check (onTime, "8-second segments at 192 kHz end on time with every bend (attack and decay within " + std::to_string (worstMs) + " ms): no note can hang");
        }

        // The bend reaches the sound: the same 600 ms attack, bent early and late.
        auto early = [&] (float curve)
        {
            auto p = measurementPreset();
            p.engineA.ampAttack = 0.6f; p.engineA.ampCurveA = curve; p.engineA.cutoffHz = 2000.0f;
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld;
            e.prepare (kSampleRate);
            e.setParameters (p, true);
            e.noteOn (1, 57, 0.9f);
            std::vector<float> L, R;
            render (e, 1.2, L, R);
            return 20.0 * std::log10 (std::max (1e-9, rms (L, 0.10, 0.20)) / std::max (1e-9, rms (L, 0.9, 1.1)));
        };
        const double snappy = early (1.0f), plain = early (0.0f), swell = early (-1.0f);
        std::printf ("  a note 100-200 ms into a 600 ms attack, against its full level: bend +100 %% %.1f dB, none %.1f dB, -100 %% %.1f dB\n", snappy, plain, swell);
        check (snappy > -3.0 && plain < snappy - 3.0 && swell < plain - 10.0, "the amp envelope's bend is heard in the note");
    }

    //==========================================================================
    if (section ("19", "Strings panel: Body, Size, Brightness, Section, Vibrato, Bow"))
    {
        // -- Body off and Brightness in the middle: nothing is changed.
        {
            StringBodyParams off;
            float worst = 0.0f;
            for (float hz = 60.0f; hz <= 12000.0f; hz *= 1.1f) worst = std::max (worst, std::abs (StringBody::responseDb (off, hz)));
            check (worst < 0.2f, "Body off: flat from 60 Hz to 12 kHz (" + std::to_string (worst) + " dB at most)");
        }
        // -- The filter does what the picture shows (sines through the real filter).
        {
            double worst = 0.0;
            for (const StringBodyParams sp : { StringBodyParams { 1.0f, 0.35f, 0.5f }, StringBodyParams { 0.6f, 0.8f, 0.2f }, StringBodyParams { 1.0f, 0.1f, 0.9f } })
                for (double hz : { 70.0, 150.0, 280.0, 490.0, 800.0, 1150.0, 2650.0, 5000.0, 9000.0 })
                {
                    StringBody sb; sb.prepare ((float) kSampleRate);
                    const int n = 24000;
                    std::vector<float> l ((size_t) n), r ((size_t) n);
                    for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = 0.25f * (float) std::sin (kTwoPi * hz * i / kSampleRate);
                    for (int pos = 0; pos < n; pos += kControlBlock) sb.process (sp, l.data() + pos, r.data() + pos, std::min (kControlBlock, n - pos));
                    double sum = 0.0;
                    for (int i = n / 2; i < n; ++i) sum += (double) l[(size_t) i] * l[(size_t) i];
                    const double measured = 20.0 * std::log10 (std::sqrt (sum / (n / 2)) / (0.25 / std::sqrt (2.0)));
                    worst = std::max (worst, std::abs (measured - (double) StringBody::responseDb (sp, (float) hz)));
                }
            check (worst < 0.6, "the filter matches the picture (within " + std::to_string (worst) + " dB over 27 points)");
        }
        // -- What the knobs do to the tone.
        {
            const StringBodyParams violins { 1.0f, 0.35f, 0.5f }, cellos { 1.0f, 0.8f, 0.5f };
            const float lowV = StringBody::responseDb (violins, 80.0f), lowC = StringBody::responseDb (cellos, 80.0f);
            const float hill = StringBody::responseDb (violins, 2650.0f);
            StringBodyParams dark, bright; dark.brightness = 0.0f; bright.brightness = 1.0f;
            const float tiltDark = StringBody::responseDb (dark, 6000.0f) - StringBody::responseDb (dark, 150.0f);
            const float tiltBright = StringBody::responseDb (bright, 6000.0f) - StringBody::responseDb (bright, 150.0f);
            std::printf ("  Body full: violins %.1f dB at 80 Hz and %+.1f dB at 2.65 kHz, cellos %.1f dB at 80 Hz; Brightness tilts 150 Hz - 6 kHz by %+.1f to %+.1f dB\n",
                         (double) lowV, (double) hill, (double) lowC, (double) tiltDark, (double) tiltBright);
            check (lowV < -12.0f && hill > 4.0f, "Body: a violin section has no bass and a singing range around 2.6 kHz");
            check (lowC > lowV + 9.0f, "Size: cellos keep the low notes that violins leave out");
            check (tiltDark < -9.0f && tiltBright > 9.0f, "Brightness: from over the fingerboard (dark) to near the bridge (bright)");
        }

        // -- Section: one to four players at about the same level; more players, more movement.
        auto sectionRun = [&] (float section, double& levelDb, double& movementDb)
        {
            auto p = measurementPreset();
            p.engineA.detuneCents = 7.0f; p.engineA.cutoffHz = 3000.0f; p.engineA.section = section;
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld;
            e.prepare (kSampleRate);
            e.setParameters (p, true);
            e.noteOn (1, 57, 0.9f);
            std::vector<float> L, R;
            render (e, 6.5, L, R);
            levelDb = 20.0 * std::log10 (std::max (1e-9, rms (L, 0.5, 6.5)));
            double lo = 1e9, hi = -1e9;
            for (double t = 0.5; t < 6.45; t += 0.05)
            {
                const double w = 20.0 * std::log10 (std::max (1e-9, rms (L, t, t + 0.05)));
                lo = std::min (lo, w); hi = std::max (hi, w);
            }
            movementDb = hi - lo;
        };
        double level[3], movement[3];
        sectionRun (0.0f, level[0], movement[0]); sectionRun (0.5f, level[1], movement[1]); sectionRun (1.0f, level[2], movement[2]);
        std::printf ("  Section solo / duo / full: level %.1f / %.1f / %.1f dB, movement of the level %.1f / %.1f / %.1f dB\n",
                     level[0], level[1], level[2], movement[0], movement[1], movement[2]);
        check (std::abs (level[0] - level[1]) < 3.0 && std::abs (level[2] - level[1]) < 3.0, "Section: the level stays within 3 dB from one player to four");
        check (movement[0] < 0.5 && movement[1] > 3.0 && movement[2] > 3.0, "Section: one player stands still, more players beat against each other");

        // -- Vibrato: starts after the note has settled, then wide; no two notes alike.
        {
            auto p = measurementPreset();
            p.expression.stringVibratoCents = 40.0f;
            const auto eHeld = std::make_unique<JousimiesEngine>();
            JousimiesEngine& e = *eHeld;
            e.prepare (kSampleRate);
            e.setParameters (p, true);
            e.noteOn (1, 57, 0.9f);
            e.noteOn (2, 64, 0.9f);
            std::vector<float> L, R;
            double earlyMax = 0.0, lo[2] = { 1e9, 1e9 }, hi[2] = { -1e9, -1e9 }, apart = 0.0;
            render (e, 2.5, L, R, [&] (double t)
            {
                const auto* v1 = e.getVoiceForKey (1); const auto* v2 = e.getVoiceForKey (2);
                if (v1 == nullptr || v2 == nullptr || v1->getDebugFrequency() <= 0.0f || v2->getDebugFrequency() <= 0.0f) return;
                const double c1 = centsBetween (v1->getDebugFrequency(), 220.0), c2 = centsBetween (v2->getDebugFrequency(), 220.0 * std::pow (2.0, 7.0 / 12.0));
                if (t > 0.02 && t < 0.16) earlyMax = std::max ({ earlyMax, std::abs (c1), std::abs (c2) });
                if (t > 1.2)
                {
                    lo[0] = std::min (lo[0], c1); hi[0] = std::max (hi[0], c1);
                    lo[1] = std::min (lo[1], c2); hi[1] = std::max (hi[1], c2);
                    apart = std::max (apart, std::abs (c1 - c2));
                }
            });
            std::printf ("  Vibrato at 100 %%: %.2f cents in the first 160 ms, then %.0f and %.0f cents peak to peak; the two notes are up to %.0f cents apart\n",
                         earlyMax, hi[0] - lo[0], hi[1] - lo[1], apart);
            check (earlyMax < 1.0, "Vibrato: the note starts straight");
            check (hi[0] - lo[0] > 50.0 && hi[0] - lo[0] < 110.0 && hi[1] - lo[1] > 50.0 && hi[1] - lo[1] < 110.0, "Vibrato: wide once the note is held (about +/-40 cents)");
            check (apart > 8.0, "Vibrato: every player has their own (two notes do not move together)");
        }

        // -- Bow: the note starts a little flat, bright and noisy, then settles.
        {
            auto bowRun = [&] (float bow, double& scoop, double& settled, double& onsetAir, double& rosin)
            {
                auto p = measurementPreset();
                p.engineA.bow = bow; p.engineA.cutoffHz = 1200.0f; p.engineA.keyTrack = 0.0f;
                const auto eHeld = std::make_unique<JousimiesEngine>();
                JousimiesEngine& e = *eHeld;
                e.prepare (kSampleRate);
                e.setParameters (p, true);
                e.noteOn (1, 57, 0.9f);
                std::vector<float> L, R;
                scoop = 0.0; settled = 0.0;
                render (e, 1.5, L, R, [&] (double t)
                {
                    const auto* v = e.getVoiceForKey (1);
                    if (v == nullptr || v->getDebugFrequency() <= 0.0f) return;
                    const double c = centsBetween (v->getDebugFrequency(), 220.0);
                    if (t < 0.02) scoop = std::min (scoop, c);
                    if (t > 0.5)  settled = std::max (settled, std::abs (c));
                });
                // "Air" at the start: what is left above 5 kHz (two differences in a row), against the whole note.
                {
                    const size_t a = (size_t) (0.005 * kSampleRate), b = (size_t) (0.08 * kSampleRate);
                    double high = 0.0, all = 0.0;
                    for (size_t i = a + 2; i < b; ++i)
                    {
                        const double d = (double) L[i] - 2.0 * (double) L[i - 1] + (double) L[i - 2];
                        high += d * d; all += (double) L[i] * (double) L[i];
                    }
                    onsetAir = 10.0 * std::log10 (std::max (1e-18, high) / std::max (1e-18, all));
                }
                // Rosin on the held note: what sounds between the harmonics of the note (220 Hz), against its fundamental.
                {
                    const int from = (int) (0.9 * kSampleRate), n = (int) (0.5 * kSampleRate);
                    auto power = [&] (double hz)
                    {
                        double re = 0, im = 0;
                        for (int i = 0; i < n; ++i)
                        {
                            const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / (n - 1)), ph = kTwoPi * hz * i / kSampleRate;
                            re += L[(size_t) (from + i)] * w * std::cos (ph); im += L[(size_t) (from + i)] * w * std::sin (ph);
                        }
                        return re * re + im * im;
                    };
                    double between = 0.0;
                    for (double hz = 300.0; hz < 1200.0; hz += 220.0)
                        for (double off : { 0.0, 13.0, 27.0, 41.0, 59.0 }) between += power (hz + off) / 20.0;
                    rosin = 10.0 * std::log10 (std::max (1e-30, between) / std::max (1e-30, power (220.0)));
                }
            };
            double scoop0, settled0, onset0, rosin0, scoop1, settled1, onset1, rosin1;
            bowRun (0.0f, scoop0, settled0, onset0, rosin0);
            bowRun (1.0f, scoop1, settled1, onset1, rosin1);
            std::printf ("  Bow off: start %.1f cents, air at the start %.1f dB, between the harmonics %.0f dB.  Bow hard: start %.1f cents, settles to %.2f; air at the start %.1f dB, rosin between the harmonics %.0f dB\n",
                         scoop0, onset0, rosin0, scoop1, settled1, onset1, rosin1);
            check (std::abs (scoop0) < 0.5 && scoop1 < -12.0 && scoop1 > -24.0 && settled1 < 0.5, "Bow: the note starts up to 22 cents flat and settles in tune");
            check (onset1 > onset0 + 5.0, "Bow: a brighter, noisier start");
            check (rosin0 < -80.0 && rosin1 > -65.0 && rosin1 < -25.0, "Bow: a little rosin while the note is held, and none with Bow off");
        }
    }

    // =========================================================================
    // 20. The Voices engine (0.5.0): sung voices in place of the classic choir.
    // =========================================================================
    if (section ("20", "The Voices engine"))
    {
        auto sung = [] (Vowel v)
        {
            auto p = measurementPreset();
            p.engineA.cutoffHz = 8000.0f;
            p.layers.choirEngine = 1; p.layers.xyY = 1.0f; p.layers.xyX = 0.0f;
            p.layers.vowelA = v; p.layers.vowelB = v; p.layers.vowelMorph = 0.0f; p.layers.vowelLfoDepth = 0.0f;
            p.layers.choirAir = 0.0f; p.layers.voiceBreath = 0.0f;
            return p;
        };
        auto play = [] (const EngineParameters& p, int note, double seconds, std::vector<float>& L, std::vector<float>& R)
        {
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate);
            e->setParameters (p, true);
            e->noteOn (1, note, 0.8f);
            render (*e, seconds, L, R);
            return e->getRecoveryCount();
        };
        // The power at one frequency over a stretch of a signal (Hann window).
        auto power = [] (const std::vector<float>& x, double fromSeconds, double seconds, double hz)
        {
            const int from = (int) (fromSeconds * kSampleRate), n = (int) (seconds * kSampleRate);
            double re = 0, im = 0;
            for (int i = 0; i < n; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / (n - 1)), ph = kTwoPi * hz * i / kSampleRate;
                re += x[(size_t) (from + i)] * w * std::cos (ph); im += x[(size_t) (from + i)] * w * std::sin (ph);
            }
            return re * re + im * im;
        };

        // a) It sings: sound with no strings under it, clean, about as loud for every vowel.
        double lo = 1e9, hi = -1e9; int recoveries = 0; bool finite = true;
        for (Vowel v : { Vowel::A, Vowel::E, Vowel::I, Vowel::O, Vowel::U })
        {
            std::vector<float> L, R;
            recoveries += play (sung (v), 57, 2.0, L, R);
            for (float x : L) finite = finite && std::isfinite (x);
            const double db = 20.0 * std::log10 (std::max (1e-9, rms (L, 0.8, 1.9)));
            lo = std::min (lo, db); hi = std::max (hi, db);
        }
        std::printf ("  five vowels on A3: %.1f to %.1f dB\n", lo, hi);
        check (finite && recoveries == 0 && lo > -40.0 && hi - lo < 6.0, "Voices: every vowel sounds, clean and within 6 dB of the others");

        // b) One steady singer is a voice, not a noise: next to nothing between the overtones.
        //    (Cycle-to-cycle variation drawn afresh every cycle once put a rattle 27 dB under the voice.)
        {
            auto p = sung (Vowel::U);
            p.layers.voiceSingers = 1; p.layers.voiceHuman = 0.0f; p.layers.voiceVibVariation = 0.0f; p.expression.choirVibratoCents = 0.0f;
            std::vector<float> L, R;
            play (p, 36, 3.0, L, R);
            const double f0 = 440.0 * std::pow (2.0, (36 - 69) / 12.0);
            double on = 0.0, between = 0.0;
            for (int h = 3; h <= 8; ++h) { on += power (L, 1.0, 1.9, f0 * h); between += power (L, 1.0, 1.9, f0 * (h + 0.5)); }
            const double db = 10.0 * std::log10 (std::max (1e-30, between) / std::max (1e-30, on));
            std::printf ("  one singer, low C: between the overtones %.1f dB\n", db);
            check (db < -45.0, "Voices: a low note has no noise between its overtones");
        }

        // c) Four singers are four people: at Human and Vibrato Variation zero they are one.
        {
            auto spreadOf = [&] (float human)
            {
                auto p = sung (Vowel::A);
                p.layers.voiceHuman = human; p.layers.voiceVibVariation = human; p.expression.choirVibratoCents = 0.0f;
                std::vector<float> L, R;
                play (p, 57, 3.0, L, R);
                // how much of the tenth overtone lies 6 to 12 cents off its place
                const double hz = 2200.0;
                double off = 0.0;
                for (double c : { -12.0, -9.0, -6.0, 6.0, 9.0, 12.0 }) off += power (L, 1.0, 1.9, hz * std::pow (2.0, c / 1200.0));
                return 10.0 * std::log10 (std::max (1e-30, off) / std::max (1e-30, power (L, 1.0, 1.9, hz) + off));
            };
            const double one = spreadOf (0.0f), four = spreadOf (0.5f);
            std::printf ("  the tenth overtone off its place: singers as one %.1f dB, four people %.1f dB\n", one, four);
            check (four > one + 6.0, "Voices: Human spreads the singers in pitch");
        }

        // d) A consonant: D holds the mouth shut before the vowel.
        {
            auto p = sung (Vowel::A);
            std::vector<float> L0, R0, L1, R1;
            play (p, 57, 0.5, L0, R0);
            p.layers.voiceConsonant = 1; p.layers.voiceConsonantStrength = 0.8f;
            play (p, 57, 0.5, L1, R1);
            const double plain = rms (L0, 0.005, 0.022), held = rms (L1, 0.005, 0.022), after = rms (L1, 0.15, 0.4), plainAfter = rms (L0, 0.15, 0.4);
            std::printf ("  first 20 ms: plain %.1f dB, with D %.1f dB; later %.1f against %.1f dB\n", 20 * std::log10 (plain + 1e-9), 20 * std::log10 (held + 1e-9),
                         20 * std::log10 (after + 1e-9), 20 * std::log10 (plainAfter + 1e-9));
            check (held < plain * 0.6 && std::abs (20.0 * std::log10 (after / plainAfter)) < 2.0, "Voices: a consonant holds the start back and leaves the vowel as it is");
        }

        // e) Quality: Eco never has more than three singers, and the engine off is the classic choir untouched.
        {
            auto p = sung (Vowel::A);
            p.layers.voiceSingers = 6; p.layers.voiceQuality = 0;
            std::vector<float> L, R;
            const int r = play (p, 57, 1.0, L, R);
            check (r == 0 && rms (L, 0.5, 0.9) > 1e-3, "Voices: Eco quality sings");
        }
    }

    // =========================================================================
    // 21 to 23. The Acoustic engine (0.6.0): players on wooden instruments in place of the string
    // machine. First the patches these sections play and the tools they measure with.
    // =========================================================================
    // A plain patch with the Acoustic engine on: nothing after the string layer, the filter out of the way.
    auto bowed = [] (int instrument)
    {
        EngineParameters p;
        auto& a = p.engineA;
        a.cutoffHz = 16000.0f; a.keyTrack = 0.0f; a.filterEnvOctaves = 0.0f; a.velocitySens = 0.0f;
        a.ampAttack = 0.05f; a.ampDecay = 0.3f; a.ampSustain = 1.0f; a.ampRelease = 0.2f;
        p.ensemble.mix = 0.0f; p.layers.granularMix = 0.0f; p.master.driveDb = 0.0f; p.expression.voiceSpread = 0.0f;
        p.layers.stringEngine = 1; p.layers.acInstrument = instrument;
        return p;
    };
    // One player and nothing that moves, the bow only turning and its noise (when there is any) a
    // steady hiss: for measuring the tone itself.
    auto steady = [&] (int instrument)
    {
        auto p = bowed (instrument);
        p.layers.acPlayers = 1; p.layers.acHuman = 0.0f; p.layers.acVibrato = 0.0f; p.layers.acRosin = 0.0f;
        p.layers.acMovement = 0.0f; p.layers.acTexture = 0.0f;
        return p;
    };
    auto play = [] (const EngineParameters& p, const std::vector<int>& notes, double seconds, std::vector<float>& L, std::vector<float>& R, double releaseAfter = -1.0)
    {
        auto e = std::make_unique<JousimiesEngine>();
        e->prepare (kSampleRate);
        e->setParameters (p, true);
        NoteKey key = 1;
        for (int n : notes) e->noteOn (key++, n, 0.8f);
        if (releaseAfter < 0.0) render (*e, seconds, L, R);
        else
        {
            render (*e, releaseAfter, L, R);
            for (NoteKey k = 1; k < key; ++k) e->noteOff (k);
            render (*e, seconds - releaseAfter, L, R);
        }
        return e->getRecoveryCount() + (e->getNumActiveVoices() > 0 && releaseAfter >= 0.0 ? 1000 : 0);
    };
    // The power around one frequency over a stretch of a signal (Hann window; a few Hz wide, so
    // that a player's slow wander stays inside).
    auto power = [] (const std::vector<float>& x, double fromSeconds, double seconds, double hz, int halfWidthHz = 3)
    {
        const int from = (int) (fromSeconds * kSampleRate), n = (int) (seconds * kSampleRate);
        double sum = 0.0;
        for (int d = -halfWidthHz; d <= halfWidthHz; ++d)
        {
            double re = 0, im = 0;
            const double w0 = kTwoPi * (hz + d / seconds) / kSampleRate;
            for (int i = 0; i < n; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / (n - 1));
                re += x[(size_t) (from + i)] * w * std::cos (w0 * i); im += x[(size_t) (from + i)] * w * std::sin (w0 * i);
            }
            sum += re * re + im * im;
        }
        return sum;
    };
    auto levelDb = [] (const std::vector<float>& L, const std::vector<float>& R, double from, double to)
    {
        const double l = rms (L, from, to), r = rms (R, from, to);
        return 10.0 * std::log10 (std::max (1e-18, 0.5 * (l * l + r * r)));
    };
    auto hzOf = [] (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); };
    // The noise under a tone: what lies between the overtones, counted over the whole of every gap
    // and on both channels (see c below). Returns it against the tone in dB, for the gaps whose
    // middle lies between fromHz and toHz.
    auto noiseOf = [&] (const EngineParameters& p, int note, double fromHz = 0.0, double toHz = 12000.0)
    {
        std::vector<float> L, R;
        play (p, { note }, 3.4, L, R);
        const double f0 = hzOf (note), seconds = 2.0;
        const int from = (int) (1.2 * kSampleRate), n = (int) (seconds * kSampleRate);
        std::vector<double> window ((size_t) n);
        for (int i = 0; i < n; ++i) window[(size_t) i] = 0.5 - 0.5 * std::cos (kTwoPi * i / (n - 1));
        double noise = 0.0, total = 0.0;
        for (const auto* x : { &L, &R })
        {
            // the stretch's power at one frequency (Goertzel), in the units of one spectrum line
            auto line = [&] (double hz)
            {
                const double c = 2.0 * std::cos (kTwoPi * hz / kSampleRate);
                double s1 = 0.0, s2 = 0.0;
                for (int i = 0; i < n; ++i) { const double s0 = (*x)[(size_t) (from + i)] * window[(size_t) i] + c * s1 - s2; s2 = s1; s1 = s0; }
                return s1 * s1 + s2 * s2 - c * s1 * s2;
            };
            for (int h = 0; (h + 1) * f0 < 12000.0; ++h)
            {
                const double middle = (h + 0.5) * f0;
                if (middle < fromHz || middle >= toHz) continue;
                // (the middle fifth of the gap: on the basses' lowest notes, whose overtones stand
                // 41 Hz apart, anything wider reaches into the skirts of the bow's slow wander)
                const double reach = std::max (1.5 / seconds, std::min (0.1 * f0, 0.5 * f0 - (6.0 + 0.002 * (h + 1) * f0)));
                double floor = 0.0;
                for (int k = -3; k <= 3; ++k) floor += line (middle + reach * k / 3.0) / 7.0;
                noise += floor * f0 * seconds;                                 // (a gap is f0 * seconds lines wide)
            }
            double sum = 0.0;
            for (int i = 0; i < n; ++i) { const double v = (*x)[(size_t) (from + i)] * window[(size_t) i]; sum += v * v; }
            total += 0.5 * n * sum;                                            // (all lines up to half the sample rate)
        }
        return 10.0 * std::log10 (std::max (1e-30, noise) / std::max (1e-30, total - noise));
    };
    const int kViolins = (int) AcousticInstrument::violins, kViolas = (int) AcousticInstrument::violas, kCellos = (int) AcousticInstrument::cellos, kBasses = (int) AcousticInstrument::basses;

    const double twoPi = 6.283185307179586;

    // One note, and every turn of every player's bow written down (read off the engine once per
    // control block). down: the stroke that begins at this turn is a down-bow, from the frog to
    // the tip; place: where on the hair the bow stood when it turned (0 frog .. 1 tip).
    struct Turn { double at; int player; bool down; float place; };
    auto playBowed = [] (const EngineParameters& p, int note, double seconds, std::vector<float>& L, std::vector<float>& R, std::vector<Turn>& turns,
                         const std::function<void (JousimiesEngine&, double)>& tick = {}, double sampleRate = kSampleRate, float velocity = 0.8f)
    {
        auto e = std::make_unique<JousimiesEngine>();
        e->prepare (sampleRate);
        e->setParameters (p, true);
        e->noteOn (1, note, velocity);
        const int total = (int) (seconds * sampleRate);
        L.assign ((size_t) total, 0.0f); R.assign ((size_t) total, 0.0f);
        turns.clear();
        bool seen[AcousticNote::kMaxPlayers] = {}, down[AcousticNote::kMaxPlayers] = {};
        for (int pos = 0; pos < total; pos += kControlBlock)
        {
            const double t = pos / sampleRate;
            if (tick) tick (*e, t);
            e->render (L.data() + pos, R.data() + pos, std::min (kControlBlock, total - pos));
            if (const auto* v = e->getVoiceForKey (1))
            {
                const auto& bows = v->getPlayers();
                for (int i = 0; i < bows.playersNow(); ++i)
                {
                    const bool d = bows.bowGoesDown (i);
                    if (seen[i] && d != down[i]) turns.push_back ({ t, i, d, bows.bowPlace (i) });
                    seen[i] = true; down[i] = d;
                }
            }
        }
        return e->getRecoveryCount();
    };
    // One violinist with a person's unevenness, nothing else that moves the level.
    auto violinist = [&] (float movement, float texture = 0.0f, float human = 0.5f)
    {
        auto p = bowed (kViolins);
        p.layers.acPlayers = 1; p.layers.acVibrato = 0.0f; p.layers.acRosin = 0.0f; p.layers.acHuman = human;
        p.layers.acMovement = movement; p.layers.acTexture = texture;
        return p;
    };

    // A steep low-pass (windowed sinc, no delay), to look at one band of a sound.
    auto lowpassed = [&] (const std::vector<float>& x, double cutoffHz)
    {
        const int half = 400;
        std::vector<double> h ((size_t) (2 * half + 1));
        double sum = 0.0;
        for (int k = -half; k <= half; ++k)
        {
            const double w = 0.5 + 0.5 * std::cos (twoPi * 0.5 * k / (half + 1)), a = twoPi * cutoffHz / kSampleRate * k;
            h[(size_t) (k + half)] = w * (k == 0 ? 1.0 : std::sin (a) / a);
            sum += h[(size_t) (k + half)];
        }
        std::vector<float> y (x.size(), 0.0f);
        for (int i = half; i + half < (int) x.size(); ++i)
        {
            double acc = 0.0;
            for (int k = -half; k <= half; ++k) acc += h[(size_t) (k + half)] * x[(size_t) (i + k)];
            y[(size_t) i] = (float) (acc / sum);
        }
        return y;
    };

    // How much left and right have in common: 1 the same in both, 0 nothing.
    auto together = [] (const std::vector<float>& L, const std::vector<float>& R, double from, double to)
    {
        double ll = 1e-20, rr = 1e-20, lr = 0.0;
        for (size_t i = (size_t) (from * kSampleRate); i < std::min (L.size(), (size_t) (to * kSampleRate)); ++i) { ll += (double) L[i] * L[i]; rr += (double) R[i] * R[i]; lr += (double) L[i] * R[i]; }
        return lr / std::sqrt (ll * rr);
    };

    // Controls thrown from one end to the other under a held chord and later back again, one after the other, each on
    // a fresh patch. What a click would show as: the largest step between two samples in the 60 ms after the change
    // and the loudest 2 ms above 12 kHz, both in dB against the held sound before and after, and which control it was.
    struct Control { const char* name; float from, to; std::function<void (EngineParameters&, float)> set; };
    struct Worst { double step = -1e9, burst = -1e9; int recoveries = 0; const char *stepName = "", *burstName = ""; };
    auto thrown = [&] (const std::vector<Control>& controls, const std::function<EngineParameters()>& patch)
    {
        Worst worst;
        for (const auto& c : controls)
        {
            auto p = patch();
            c.set (p, c.from);
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            int key = 1;
            for (int n : { 45, 57, 64, 73 }) e->noteOn (key++, n, 0.8f);
            std::vector<float> L, R;
            const double changes[2] = { 1.5, 3.0 };
            int next = 0;
            render (*e, 4.5, L, R, [&] (double t) { if (next < 2 && t >= changes[next]) { c.set (p, next == 0 ? c.to : c.from); e->setParameters (p); ++next; } });
            worst.recoveries += e->getRecoveryCount();
            std::vector<float> high (L.size());
            {
                std::vector<float> mono (L.size());
                for (size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (L[i] + R[i]);
                const auto low = lowpassed (mono, 12000.0);
                for (size_t i = 0; i < mono.size(); ++i) high[i] = mono[i] - low[i];
            }
            auto maxStep = [&] (double a, double b)
            {
                float m = 0.0f;
                for (size_t i = (size_t) (a * kSampleRate) + 1; i < (size_t) (b * kSampleRate); ++i) m = std::max ({ m, std::abs (L[i] - L[i - 1]), std::abs (R[i] - R[i - 1]) });
                return (double) m;
            };
            auto loudestHigh = [&] (double a, double b) { double m = 1e-9; for (double t = a; t + 0.002 < b; t += 0.001) m = std::max (m, rms (high, t, t + 0.002)); return m; };
            for (double at : changes)
            {
                const double step  = 20.0 * std::log10 (maxStep (at, at + 0.06) / std::max (maxStep (at - 0.8, at), maxStep (at + 0.5, at + 1.3)));
                const double burst = 20.0 * std::log10 (loudestHigh (at, at + 0.06) / std::max (loudestHigh (at - 0.8, at), loudestHigh (at + 0.5, at + 1.3)));
                if (step > worst.step) { worst.step = step; worst.stepName = c.name; }
                if (burst > worst.burst) { worst.burst = burst; worst.burstName = c.name; }
            }
        }
        return worst;
    };

    // How many of these presets sound, keep clear of clipping and sit at -20 dB within 1 dB, by the measure the
    // levelling tool uses, on every core. The others are named.
    auto inLevel = [] (const std::vector<size_t>& ours)
    {
        const auto& bank = factoryBank();
        std::vector<presets::Stats> stats (ours.size());
        std::atomic<size_t> next { 0 };
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < std::max (1u, std::thread::hardware_concurrency()); ++t)
            pool.emplace_back ([&] { for (size_t i = next++; i < ours.size(); i = next++) stats[i] = presets::measure (bank[ours[i]]); });
        for (auto& t : pool) t.join();
        int good = 0;
        double loudest = -200.0, softest = 0.0, peak = -200.0;
        for (size_t i = 0; i < ours.size(); ++i)
        {
            const auto& st = stats[i];
            const bool chants = presets::parametersFrom (bank[ours[i]].text).layers.voiceChant > 0;      // (nobody says a word twice alike)
            const bool ok = st.finite && std::abs (st.loudDb + 20.0) <= (chants ? 1.5 : 1.0) && st.peakDb < -1.0;
            if (! ok) std::printf ("  !! %s: loudness %.1f dB, peak %.1f dB\n", bank[ours[i]].name.c_str(), st.loudDb, st.peakDb);
            good += ok ? 1 : 0;
            loudest = std::max (loudest, st.loudDb); softest = std::min (softest, st.loudDb); peak = std::max (peak, st.peakDb);
        }
        std::printf ("  a held chord: %.1f to %.1f dB, highest peak %.1f dB\n", softest, loudest, peak);
        return good;
    };

    // =========================================================================
    // 21. Sustained notes: the bowed player, the bodies, the section, and what it all costs.
    // =========================================================================
    if (section ("21", "The Acoustic engine: sustained notes"))
    {
        // a) Every instrument plays, clean, and the players alone: the string machine is silent under them.
        {
            bool finite = true; int recoveries = 0; double lo = 1e9, hi = -1e9;
            const int notes[5] = { 60, 76, 64, 48, 33 };      // orchestra, violins, violas, cellos, basses
            for (int inst = 0; inst < (int) AcousticInstrument::count; ++inst)
            {
                std::vector<float> L, R;
                recoveries += play (bowed (inst), { notes[inst] }, 2.0, L, R);
                for (size_t i = 0; i < L.size(); ++i) finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]);
                const double db = levelDb (L, R, 0.8, 1.9);
                lo = std::min (lo, db); hi = std::max (hi, db);
            }
            std::printf ("  one note on the orchestra, violins, violas, cellos, basses: %.1f to %.1f dB\n", lo, hi);
            check (finite && recoveries == 0 && lo > -40.0 && hi - lo < 4.0, "Acoustic: every instrument sounds, clean and within 4 dB of the others");

            // with the saws of the string machine turned all the way down the classic engine is silent, the players are not
            auto p = bowed (kViolins); p.engineA.sawLevel = 0.0f; p.engineA.subLevel = 0.0f;
            std::vector<float> L, R, L2, R2;
            play (p, { 69 }, 1.5, L, R);
            p.layers.stringEngine = 0;
            play (p, { 69 }, 1.5, L2, R2);
            check (levelDb (L, R, 0.5, 1.4) > -40.0 && levelDb (L2, R2, 0.5, 1.4) < -100.0, "Acoustic: the players are their own sound source (no saws of the string machine in them)");
        }

        // b) The body stays put. A box is the same for every note: making the boxes larger (Size)
        //    moves every overtone by exactly what the box's own curve says for that frequency, and the
        //    same frequency reached from two notes a fifth apart (overtone 3 of D4, overtone 2 of A4)
        //    gets the same treatment. (Comparing a note with itself at two sizes leaves the string out
        //    of the sum: what differs is the box alone.)
        {
            const float sizeB = 0.6f;
            const int family = 3, side = 0;                    // violins, the left box
            const auto& levels = AcousticBodies::noteLevels();
            double worst = 0.0, span = 0.0, shared[2] = { 0.0, 0.0 };
            int at = 0;
            for (int note : { 62, 69 })
            {
                auto p = steady (kViolins);
                std::vector<float> L0, R0, L1, R1;
                play (p, { note }, 2.4, L0, R0);
                p.layers.acSize = sizeB;
                play (p, { note }, 2.4, L1, R1);
                // (what the note's players do about the box's loudness, see AcousticBodies::NoteLevels)
                const double evenOut = 20.0 * std::log10 (levels.gainFor (family, (float) note + sizeB * 3.156f) / levels.gainFor (family, (float) note));
                double lowest = 1e9, highest = -1e9;
                for (int k = 1; k <= 10; ++k)
                {
                    const double hz = hzOf (note) * k;
                    const double measured  = 10.0 * std::log10 (power (L1, 1.0, 1.0, hz) / power (L0, 1.0, 1.0, hz));
                    const double predicted = AcousticBodies::responseDb (family, side, sizeB, 0.0f, (float) hz) - AcousticBodies::responseDb (family, side, 0.0f, 0.0f, (float) hz) + evenOut;
                    worst = std::max (worst, std::abs (measured - predicted));
                    lowest = std::min (lowest, predicted); highest = std::max (highest, predicted);
                    if ((note == 62 && k == 3) || (note == 69 && k == 2)) shared[at++] = measured - evenOut;
                }
                span = std::max (span, highest - lowest);
            }
            std::printf ("  larger boxes move the overtones of D4 and A4 by up to %.1f dB apart; the engine follows the boxes' curve within %.2f dB\n", span, worst);
            std::printf ("  880 Hz reached from D4 (overtone 3) and from A4 (overtone 2): the box changes it by %.2f and %.2f dB\n", shared[0], shared[1]);
            // (the violin's box has no wide dip and no wide hill, so a larger one moves the overtones
            // less far apart than a box with both would: 5.6 dB here)
            check (span > 4.0 && worst < 1.0, "Acoustic: the bodies are fixed boxes (every overtone is shaped by its frequency, not by its number)");
            check (std::abs (shared[0] - shared[1]) < 0.5, "Acoustic: two notes a fifth apart meet the same box at the same frequency");
        }

        // c) One steady player is a tone, not a noise; and the rosin sits where it was put.
        //    The noise is what lies between the overtones, counted over the whole of every gap and
        //    on both channels: the middle of a gap is free of the tone and of its slow wander, so
        //    what is found there is the floor, and it is taken to run under the overtones too.
        //    (Counting only what a mask around the overtones leaves over reads low notes 4 to 12 dB
        //    too quiet: their gaps are narrow.)
        {
            auto cello = steady (kCellos); auto bass = steady (kBasses); auto violin = steady (kViolins);
            const double cleanC = noiseOf (cello, 36), cleanE = noiseOf (bass, 28), cleanA = noiseOf (violin, 69);
            cello.layers.acRosin = 0.5f; bass.layers.acRosin = 0.5f; violin.layers.acRosin = 0.5f;
            const double hissC = noiseOf (cello, 36), hissA = noiseOf (violin, 69);
            const double lowC = noiseOf (cello, 36, 0.0, 800.0), lowE = noiseOf (bass, 28, 0.0, 800.0);
            std::printf ("  between the overtones without rosin: cellos' low C %.1f dB, basses' low E %.1f dB, violins' A4 %.1f dB under the tone\n", cleanC, cleanE, cleanA);
            std::printf ("  the bow's hiss at Rosin 50 %%: violins' A4 %.1f dB, cellos' low C %.1f dB; below 800 Hz: low C %.1f dB, basses' low E %.1f dB\n", hissA, hissC, lowC, lowE);
            // (The basses' low E reads higher than the others, and not for a noise: its overtones stand
            // 41 Hz apart, and the bass's own air and wood resonances at 61 and 104 Hz sit right between
            // them, where they lift the skirts of the bow's slow wander.)
            check (cleanC < -55.0 && cleanA < -55.0 && cleanE < -46.0, "Acoustic: a steady player has nothing between the overtones (no rattle, no drone)");
            // (27 to 33 dB under a violin's tone, by the note: the hiss sits around 3 kHz, and a note
            // with a strong fundamental and a full middle, as A4 is, stands further above it)
            check (hissA > -37.0 && hissA < -29.0, "Acoustic: at Rosin 50 % the hiss under a violin's A4 is about 33 dB under its tone");
            check (hissC > -39.0 && hissC < -32.0, "Acoustic: under a held low C the hiss is about 35 dB under the tone (6 dB less than on high notes)");
            check (lowC < -40.0 && lowE < -40.0, "Acoustic: below 800 Hz the hiss stays 40 dB under a held low note (no growl)");
        }

        // d) Four players are four people: their tuning spreads the overtones, and one, four or six of
        //    them are about as loud. At Human zero they play as one.
        {
            auto spreadOf = [&] (float human, int players, double& level)
            {
                auto p = bowed (kViolins);
                p.layers.acHuman = human; p.layers.acPlayers = players; p.layers.acQuality = 2; p.layers.acVibrato = 0.0f; p.layers.acRosin = 0.0f;
                std::vector<float> L, R;
                play (p, { 69 }, 4.2, L, R);
                level = levelDb (L, R, 1.0, 4.0);
                // how much of the fifth overtone lies 5 to 12 cents off its place
                const double hz = 2200.0;
                double off = 0.0;
                for (double c : { -12.0, -9.5, -7.0, -5.0, 5.0, 7.0, 9.5, 12.0 }) off += power (L, 1.0, 3.0, hz * std::pow (2.0, c / 1200.0), 0);
                return 10.0 * std::log10 (std::max (1e-30, off) / std::max (1e-30, power (L, 1.0, 3.0, hz, 1) + off));
            };
            double l1, l4, l6, l0;
            const double asOne = spreadOf (0.0f, 4, l0), four = spreadOf (0.5f, 4, l4);
            spreadOf (0.5f, 1, l1); spreadOf (0.5f, 6, l6);
            std::printf ("  the fifth overtone off its place: as one %.1f dB, four people %.1f dB; level with 1 / 4 / 6 players %.1f / %.1f / %.1f dB, as one %.1f dB\n", asOne, four, l1, l4, l6, l0);
            check (four > asOne + 10.0, "Acoustic: Human spreads the players in pitch");
            check (std::max ({ l1, l4, l6, l0 }) - std::min ({ l1, l4, l6, l0 }) < 2.5, "Acoustic: more players are a fuller sound, not a louder one");
        }

        // e) Even along the keyboard. One steady player shows the instrument itself: within 3 dB up
        //    and down over its range. Four players add what several people add, on every note its
        //    own beat between them, so one note is a little louder for a second and the next a
        //    little softer (measured over 380 notes: about 1 dB either way, 1.5 at the bottom of
        //    the basses, where the beats are slow). Over all the notes they are as loud as one.
        {
            const int ranges[5][2] = { { 28, 100 }, { 55, 100 }, { 48, 84 }, { 36, 76 }, { 28, 60 } };
            double worst = 0.0, worstStray = 0.0, powerOne = 0.0, powerFour = 0.0;
            for (int inst = 0; inst < (int) AcousticInstrument::count; ++inst)
            {
                auto along = [&] (const EngineParameters& p)
                {
                    auto e = std::make_unique<JousimiesEngine>();
                    e->prepare (kSampleRate);
                    e->setParameters (p, true);
                    std::vector<double> levels;
                    NoteKey key = 1;
                    for (int note = ranges[inst][0]; note <= ranges[inst][1]; note += (inst == 0 ? 4 : 3))
                    {
                        std::vector<float> L, R;
                        e->noteOn (key, note, 0.8f);
                        render (*e, 1.6, L, R);
                        e->noteOff (key++);
                        std::vector<float> tl, tr;
                        render (*e, 0.5, tl, tr);
                        levels.push_back (levelDb (L, R, 0.5, 1.6));
                    }
                    return levels;
                };
                auto section = bowed (inst); section.layers.acRosin = 0.0f;
                const auto one = along (steady (inst)), four = along (section);
                worst = std::max (worst, *std::max_element (one.begin(), one.end()) - *std::min_element (one.begin(), one.end()));
                for (size_t i = 0; i < one.size(); ++i)
                {
                    powerOne += std::pow (10.0, one[i] * 0.1); powerFour += std::pow (10.0, four[i] * 0.1);
                    worstStray = std::max (worstStray, std::abs (four[i] - one[i]));
                }
            }
            const double sectionDb = 10.0 * std::log10 (powerFour / powerOne);
            std::printf ("  loudest against softest note along each instrument's range: %.1f dB at most (one player)\n", worst);
            std::printf ("  four players against one: %+.2f dB over all the notes, %.1f dB on the note where they differ most\n", sectionDb, worstStray);
            check (worst < 6.0, "Acoustic: every instrument is even along its range (within 3 dB up and down)");
            check (std::abs (sectionDb) < 1.5 && worstStray < 5.0, "Acoustic: four players on a note are as loud as one, give or take the beat between them");
        }

        // f) With the engine off nothing of it is there: the string machine plays bit for bit the
        //    same whatever the Acoustic controls say.
        {
            auto p = solinaPreset();
            std::vector<float> L0, R0, L1, R1;
            play (p, { 48, 55, 60, 64 }, 1.5, L0, R0, 1.0);
            p.layers.acPlayers = 6; p.layers.acBow = 1.0f; p.layers.acPosition = 0.9f; p.layers.acVibrato = 1.0f; p.layers.acHuman = 1.0f;
            p.layers.acSize = -1.0f; p.layers.acMute = 1.0f; p.layers.acRosin = 1.0f; p.layers.acMachine = 0.7f; p.layers.acInstrument = 3; p.layers.acQuality = 2;
            p.layers.acMovement = 1.0f; p.layers.acTexture = 1.0f; p.layers.acStrings = 3; p.layers.acViolin = 2; p.layers.acSolo = 1.0f;
            p.layers.acLength = 1.0f; p.layers.acKnock = 1.0f;
            play (p, { 48, 55, 60, 64 }, 1.5, L1, R1, 1.0);
            check (L0 == L1 && R0 == R1, "Acoustic off: the string machine is untouched, bit for bit");
        }

        // g) Changing engines, and bringing the string machine in under the players, with a chord
        //    held: no click and no hole. (A click is a step between two samples larger than any the
        //    steady sound has on either side of the change.)
        {
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate);
            auto p = solinaPreset();
            p.fx = {}; p.gate.on = false;
            e->setParameters (p, true);
            int key = 1;
            for (int n : { 48, 55, 60, 64 }) e->noteOn (key++, n, 0.8f);
            std::vector<float> L, R;
            const double changes[4] = { 2.0, 4.0, 6.0, 8.0 };     // to Acoustic, Machine in, Machine out, back to classic
            int next = 0;
            render (*e, 10.0, L, R, [&] (double t)
            {
                if (next < 4 && t >= changes[next])
                {
                    p.layers.stringEngine = next < 3 ? 1 : 0;
                    p.layers.acMachine = next == 1 ? 1.0f : 0.0f;
                    e->setParameters (p);
                    ++next;
                }
            });
            auto maxStep = [&] (double from, double to)
            {
                float m = 0.0f;
                for (size_t i = (size_t) (from * kSampleRate) + 1; i < (size_t) (to * kSampleRate); ++i)
                    m = std::max ({ m, std::abs (L[i] - L[i - 1]), std::abs (R[i] - R[i - 1]) });
                return m;
            };
            double worstStep = -1e9, deepest = 1e9;
            for (double c : changes)
            {
                const float around = std::max (maxStep (c - 1.0, c), maxStep (c + 0.3, c + 1.3));
                worstStep = std::max (worstStep, 20.0 * std::log10 (maxStep (c, c + 0.06) / around));
                for (double t = c; t < c + 0.1; t += 0.01)
                    deepest = std::min (deepest, levelDb (L, R, t, t + 0.02) - std::min (levelDb (L, R, c - 1.0, c), levelDb (L, R, c + 0.3, c + 1.3)));
            }
            std::printf ("  four changes under a held chord: largest step %.1f dB against the steady sound, deepest hole %.1f dB\n", worstStep, deepest);
            check (e->getRecoveryCount() == 0 && worstStep < 1.0 && deepest > -6.0, "Acoustic: changing engines and Machine under a held chord neither clicks nor drops out");
        }

        // h) A note ends: when the key is up the bow leaves, the string and the box ring out, and then
        //    there is nothing (no box or stage left ringing, no voice left on).
        {
            std::vector<float> L, R;
            const int left = play (bowed (0), { 48, 55, 60, 64 }, 3.0, L, R, 1.0);
            const double ringing = levelDb (L, R, 1.02, 1.08) - levelDb (L, R, 0.6, 1.0), gone = levelDb (L, R, 2.6, 3.0);
            std::printf ("  after the keys are up: %.1f dB in the first 80 ms, %.1f dB two seconds on\n", ringing, gone);
            check (left == 0 && ringing > -25.0 && ringing < -1.0 && gone < -150.0, "Acoustic: notes ring out and end in silence");
        }

        // i) Other sample rates: the same level and the same pitch, and nothing breaks.
        {
            auto at = [&] (double sr, double& level, double& cents)
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (sr);
                e->setParameters (steady (kViolins), true);
                e->noteOn (1, 69, 0.8f);
                const int total = (int) (2.5 * sr);
                std::vector<float> L ((size_t) total), R ((size_t) total);
                for (int pos = 0; pos < total; pos += 64) e->render (L.data() + pos, R.data() + pos, std::min (64, total - pos));
                bool finite = true; double sum = 0.0;
                for (int i = (int) sr; i < total; ++i) { finite = finite && std::isfinite (L[(size_t) i]); sum += (double) L[(size_t) i] * L[(size_t) i]; }
                level = 10.0 * std::log10 (sum / (total - sr) + 1e-18);
                // the pitch from the phase of the fundamental over the last second and a half
                double best = 0.0, bestHz = 440.0;
                for (double hz = 438.0; hz <= 442.0; hz += 0.02)
                {
                    double re = 0, im = 0;
                    for (int i = (int) sr; i < total; ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * (i - sr) / (total - sr - 1)); re += L[(size_t) i] * w * std::cos (kTwoPi * hz * i / sr); im += L[(size_t) i] * w * std::sin (kTwoPi * hz * i / sr); }
                    if (re * re + im * im > best) { best = re * re + im * im; bestHz = hz; }
                }
                cents = centsBetween (bestHz, 440.0);
                return finite && e->getRecoveryCount() == 0;
            };
            bool ok = true; double lo = 1e9, hi = -1e9, worstCents = 0.0;
            for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
            {
                double level, cents;
                ok = at (sr, level, cents) && ok;
                lo = std::min (lo, level); hi = std::max (hi, level); worstCents = std::max (worstCents, std::abs (cents));
            }
            std::printf ("  44.1 / 48 / 96 / 192 kHz: level within %.2f dB, A4 within %.2f cents\n", hi - lo, worstCents);
            check (ok && hi - lo < 1.5 && worstCents < 3.0, "Acoustic: the same sound at every sample rate");
        }

        // j) The cost: eight notes of four players each, and against the string machine in the
        //    same run (the same patch with the engine switched). Before the bow travelled it took
        //    1.93 times the string machine; now 2.2 to 2.6 times, by compiler and processor.
        {
            std::vector<EngineParameters> patches;
            for (int quality = 0; quality < 3; ++quality)
            {
                patches.push_back (bowed (0));
                patches.back().layers.acQuality = quality; patches.back().layers.acPlayers = 6;
            }
            auto machine = solinaPreset(); machine.fx = {}; machine.gate.on = false;
            patches.push_back (machine);
            machine.layers.stringEngine = 1;
            patches.push_back (machine);
            constexpr double kMost = 15.0, kTimes = 2.9;
            const auto loads = costs (patches, 4.0, eightKeys, [&] (const std::vector<double>& c) { return c[1] < kMost && c[4] < kTimes * c[3]; });
            const double classic = loads[3], acoustic = loads[4];
            std::printf ("  8 notes, Eco (3 players) / Normal (4) / High (6): %.2f / %.2f / %.2f %% of one core\n", loads[0], loads[1], loads[2]);
            std::printf ("  the same patch on the string machine %.2f %%, on the Acoustic engine %.2f %%: %.2f times\n", classic, acoustic, acoustic / classic);
            check (loads[1] < kMost, "Acoustic: 8 notes of 4 players under 15% of one core on this machine");
            check (acoustic / classic < kTimes, "Acoustic: 8 notes of 4 players cost under 2.9 times the string machine");
        }
    }

    // =========================================================================
    // 22. The travelling bow (Movement), the grain of its noise (Texture), and the boxes of the violins.
    // =========================================================================
    if (section ("22", "The Acoustic engine: the travelling bow and the boxes of the violins"))
    {
        // k) A stroke lasts as long as its hair. The bow turns where the hair ends, at the frog and at
        //    the tip in turn; a full stroke takes 2 to 3 s on a violin and less on a bass, whose bow
        //    is shorter; a swell (full pressure: one and a half times the bow) makes every stroke two
        //    thirds as long. And in a section never two players turn at once.
        {
            std::vector<float> L, R; std::vector<Turn> plain, pressed, bass, six;
            int recoveries = playBowed (violinist (0.5f), 69, 24.0, L, R, plain);
            recoveries += playBowed (violinist (0.5f), 69, 24.0, L, R, pressed, [] (JousimiesEngine& e, double) { e.setNotePressure (1, 1.0f); });
            auto low = violinist (0.5f); low.layers.acInstrument = kBasses;
            recoveries += playBowed (low, 33, 24.0, L, R, bass);
            auto strokes = [] (const std::vector<Turn>& t, double& shortest, double& longest)
            {
                shortest = 1e9; longest = 0.0;
                for (size_t i = 1; i < t.size(); ++i) { shortest = std::min (shortest, t[i].at - t[i - 1].at); longest = std::max (longest, t[i].at - t[i - 1].at); }
                return t.size() > 1 ? (t.back().at - t.front().at) / (double) (t.size() - 1) : 0.0;
            };
            bool atTheEnds = plain.size() >= 6, takeTurns = true;
            for (size_t i = 0; i < plain.size(); ++i)
            {
                atTheEnds = atTheEnds && (plain[i].down ? plain[i].place < 0.2f : plain[i].place > 0.8f);
                if (i > 0) takeTurns = takeTurns && plain[i].down != plain[i - 1].down;
            }
            double lo, hi, loP, hiP, loB, hiB;
            const double mean = strokes (plain, lo, hi), meanPressed = strokes (pressed, loP, hiP), meanBass = strokes (bass, loB, hiB);
            std::printf ("  a violinist's strokes: %.2f to %.2f s (%d turns in 24 s); under full pressure %.2f to %.2f s, %.2f times as long; a bass: %.2f to %.2f s\n",
                         lo, hi, (int) plain.size(), loP, hiP, meanPressed / std::max (1e-9, mean), loB, hiB);
            check (recoveries == 0 && atTheEnds && takeTurns, "Bow: it turns where the hair ends, at the frog and at the tip in turn");
            check (lo > 1.2 && hi < 3.2 && loB > 0.8 && hiB < 2.3 && meanBass < mean, "Bow: a stroke lasts as long as its hair (2 to 3 s for a full violin bow, less on a bass)");
            check (meanPressed / std::max (1e-9, mean) > 0.6 && meanPressed / std::max (1e-9, mean) < 0.75, "Bow: a swell takes more bow, so the stroke is shorter");

            auto section = bowed (kViolins); section.layers.acPlayers = 6; section.layers.acQuality = 2;
            recoveries = playBowed (section, 64, 40.0, L, R, six);
            double closest = 1e9; bool everyone = true; int turnsOf[6] = {};
            for (size_t i = 0; i < six.size(); ++i) { ++turnsOf[six[i].player]; if (i > 0) closest = std::min (closest, six[i].at - six[i - 1].at); }
            for (int n : turnsOf) everyone = everyone && n >= 8;
            std::printf ("  six players on one note for 40 s: %d turns, the two closest %.0f ms apart\n", (int) six.size(), closest * 1000.0);
            check (recoveries == 0 && everyone && closest > 0.06, "Bow: in a section never two players turn at once");
        }

        // l) Down-bow and up-bow lean opposite ways. The same note twice, with the bow's travel heard
        //    (Movement 100 %) and not (0): everything else about the player is the same, so the
        //    difference is the bow. A down-bow gets softer toward the tip, an up-bow louder toward the
        //    frog. With Movement at nothing a stroke leans neither way: what is left between two
        //    turns is the player's own slow unevenness, as before the bow travelled.
        {
            std::vector<float> L0, R0, L1, R1; std::vector<Turn> t0, t1;
            playBowed (violinist (0.0f), 69, 24.0, L0, R0, t0);
            playBowed (violinist (1.0f), 69, 24.0, L1, R1, t1);
            bool sameTurns = t0.size() == t1.size() && t0.size() >= 6;
            for (size_t i = 0; sameTurns && i < t0.size(); ++i) sameTurns = std::abs (t0[i].at - t1[i].at) < 1e-9 && t0[i].down == t1[i].down;
            double downLean = 0.0, upLean = 0.0, leastDown = 1e9, leastUp = 1e9, restWorst = 0.0, restDown = 0.0, restUp = 0.0, widest = 0.0;
            int downs = 0, ups = 0;
            for (size_t i = 0; sameTurns && i + 1 < t0.size(); ++i)
            {
                const double a = t0[i].at + 0.2, b = t0[i + 1].at - 0.2, third = (b - a) / 3.0;
                const double rest   = levelDb (L0, R0, b - third, b) - levelDb (L0, R0, a, a + third);
                const double moving = levelDb (L1, R1, b - third, b) - levelDb (L1, R1, a, a + third) - rest;
                restWorst = std::max (restWorst, std::abs (rest));
                if (t0[i].down) { downLean += moving; restDown += rest; leastDown = std::min (leastDown, -moving); ++downs; }
                else            { upLean   += moving; restUp   += rest; leastUp   = std::min (leastUp, moving);    ++ups; }
                // (how far the level strays between two turns with the bow at rest: 50 ms at a time)
                double least = 1e9, most = -1e9;
                for (double t = a; t + 0.05 <= b; t += 0.025) { const double v = levelDb (L0, R0, t, t + 0.05); least = std::min (least, v); most = std::max (most, v); }
                widest = std::max (widest, most - least);
            }
            if (downs > 0) { downLean /= downs; restDown /= downs; }
            if (ups > 0)   { upLean /= ups;     restUp /= ups; }
            std::printf ("  the last third of a stroke against its first, Movement 100 %% against 0: down-bows %+.2f dB, up-bows %+.2f dB (%d and %d strokes)\n", downLean, upLean, downs, ups);
            std::printf ("  Movement 0: a stroke's last third against its first %.2f dB at most (down-bows %+.2f, up-bows %+.2f on average), the level between two turns within %.2f dB\n",
                         restWorst, restDown, restUp, widest);
            check (sameTurns, "Bow: Movement changes what is heard of the bow's travel, not when it turns");
            check (downs >= 3 && ups >= 3 && leastDown > 0.5 && leastUp > 0.5 && downLean > -2.5 && upLean < 2.5, "Bow: a down-bow thins toward the tip and an up-bow grows toward the frog");
            check (restWorst < 0.75 && std::abs (restDown - restUp) < 0.3 && widest < 2.0, "Bow: with Movement at nothing a stroke leans neither way");

            // ... and with both controls at nothing every part of the travelling bow is off: the
            // same samples as with each part's own switch off.
            auto rest = violinist (0.0f); rest.layers.acRosin = 0.5f; rest.layers.acVibrato = 0.5f; rest.layers.acPlayers = 4;
            auto off = rest; off.layers.acMovement = 0.5f; off.layers.acTexture = 0.5f; off.layers.acParts = 0;
            std::vector<float> La, Ra, Lb, Rb;
            play (rest, { 57, 64 }, 4.0, La, Ra, 3.0);
            play (off,  { 57, 64 }, 4.0, Lb, Rb, 3.0);
            check (La == Lb && Ra == Rb, "Bow: Movement 0 and Texture 0 are the bow at rest (every part of it off, sample for sample)");
        }

        // m) A turn is a dip of a few dB for a twentieth of a second, and no click: around a turn no
        //    step between two samples is larger than the steady sound has (give or take the dB the
        //    bow rises into a turn: 1 at Movement 50 %, 2 at 100 %).
        {
            double worst[2] = { -1e9, -1e9 }, shallowest = 1e9, deepest = -1e9; int at = 0;
            for (float movement : { 0.5f, 1.0f })
            {
                std::vector<float> L, R; std::vector<Turn> turns;
                playBowed (violinist (movement, 0.0f, 1.0f), 69, 20.0, L, R, turns);
                auto maxStep = [&] (double from, double to)
                {
                    float m = 0.0f;
                    for (size_t i = (size_t) (from * kSampleRate) + 1; i < (size_t) (to * kSampleRate); ++i)
                        m = std::max ({ m, std::abs (L[i] - L[i - 1]), std::abs (R[i] - R[i - 1]) });
                    return m;
                };
                float steadyStep = 0.0f, turnStep = 0.0f;
                for (size_t i = 0; i < turns.size(); ++i)
                {
                    const double t = turns[i].at;
                    if (t < 1.0 || t > 19.0) continue;
                    turnStep = std::max (turnStep, maxStep (t - 0.07, t + 0.07));
                    if (i + 1 < turns.size()) steadyStep = std::max (steadyStep, maxStep (t + 0.25, turns[i + 1].at - 0.25));
                    double dip = 1e9;
                    for (double u = t - 0.05; u <= t + 0.03; u += 0.002) dip = std::min (dip, levelDb (L, R, u, u + 0.02));
                    dip -= levelDb (L, R, t - 0.45, t - 0.25);
                    shallowest = std::min (shallowest, -dip); deepest = std::max (deepest, -dip);
                }
                worst[at++] = 20.0 * std::log10 (std::max (1e-9f, turnStep) / std::max (1e-9f, steadyStep));
            }
            std::printf ("  the largest step around a turn against the steady sound: %+.1f dB at Movement 50 %%, %+.1f dB at 100 %%; the dips are %.1f to %.1f dB deep\n", worst[0], worst[1], shallowest, deepest);
            check (worst[0] < 1.0 && worst[1] < 2.5, "Bow: a turn does not click");
            check (shallowest > 1.5 && deepest < 7.0, "Bow: a turn is a dip of a few dB");
        }

        // n) The grain. The bow's noise alone (the strings silenced, as the test bench can), on one
        //    player: with Texture its level moves like uneven rosin, and as a whole it stays as loud
        //    as the steady hiss. It never follows the cycle of the string: a noise that burst with
        //    every slip of the string was built, listened to, and judged worse than a steady one.
        {
            // How far a band of the noise follows the string: its power by the place in the cycle
            // (eight parts), the loudest part against the quietest. The cycle is read off the tone
            // itself, a twentieth of a second at a time.
            auto burstDepth = [&] (const std::vector<float>& band, const std::vector<float>& tone, double f0, double from, double to)
            {
                const int bins = 8, seg = (int) (0.05 * kSampleRate);
                double sum[8] = {}; long count[8] = {};
                for (int a = (int) (from * kSampleRate); a + seg <= (int) (to * kSampleRate); a += seg)
                {
                    double re = 0.0, im = 0.0;
                    for (int i = 0; i < seg; ++i)
                    {
                        const double w = 0.5 - 0.5 * std::cos (twoPi * i / (seg - 1)), ph = twoPi * f0 * i / kSampleRate;
                        re += tone[(size_t) (a + i)] * w * std::cos (ph); im -= tone[(size_t) (a + i)] * w * std::sin (ph);
                    }
                    const double start = std::atan2 (im, re) / twoPi;            // where in its cycle the fundamental is as the stretch begins
                    for (int i = 0; i < seg; ++i)
                    {
                        double c = start + f0 * i / kSampleRate; c -= std::floor (c);
                        const int b = std::min (bins - 1, (int) (c * bins));
                        sum[b] += (double) band[(size_t) (a + i)] * band[(size_t) (a + i)]; ++count[b];
                    }
                }
                double lo = 1e30, hi = 0.0;
                for (int b = 0; b < bins; ++b) { const double m = sum[b] / (double) std::max (1L, count[b]); lo = std::min (lo, m); hi = std::max (hi, m); }
                return 10.0 * std::log10 (hi / std::max (1e-30, lo));
            };
            // the level of a stretch 50 ms at a time: how far it moves (one standard deviation, dB)
            auto unevenness = [&] (const std::vector<float>& L, const std::vector<float>& R, double from, double to)
            {
                std::vector<double> v;
                for (double t = from; t + 0.05 <= to; t += 0.05) v.push_back (levelDb (L, R, t, t + 0.05));
                double mean = 0.0, var = 0.0;
                for (double x : v) mean += x / (double) v.size();
                for (double x : v) var += (x - mean) * (x - mean) / (double) v.size();
                return std::sqrt (var);
            };

            const int note = 57; const double f0 = hzOf (note), seconds = 9.0;
            double high[3], low[3], level[3], moves[3], under800[3]; int at = 0;
            for (float texture : { 0.0f, 0.5f, 1.0f })
            {
                auto p = steady (kViolins); p.layers.acRosin = 0.5f; p.layers.acTexture = texture;
                std::vector<float> L, R, Ln, Rn; std::vector<Turn> turns;
                playBowed (p, note, seconds, L, R, turns, {}, kSampleRate, 0.7f);
                p.layers.acParts = AcousticPart::all | AcousticPart::noiseOnly;
                playBowed (p, note, seconds, Ln, Rn, turns, {}, kSampleRate, 0.7f);
                std::vector<float> tone (L.size());
                for (size_t i = 0; i < L.size(); ++i) tone[i] = L[i] - Ln[i];
                const auto lows = lowpassed (Ln, 700.0), mids = lowpassed (Ln, 1500.0);
                std::vector<float> highs (Ln.size());
                for (size_t i = 0; i < Ln.size(); ++i) highs[i] = Ln[i] - mids[i];
                high[at]     = burstDepth (highs, tone, f0, 1.0, seconds - 0.5);
                low[at]      = burstDepth (lows,  tone, f0, 1.0, seconds - 0.5);
                level[at]    = levelDb (Ln, Rn, 1.0, seconds - 0.5);
                moves[at]    = unevenness (Ln, Rn, 1.0, seconds - 0.5);
                under800[at] = 20.0 * std::log10 (std::max (1e-12, rms (lows, 1.0, seconds - 0.5)));
                ++at;
            }
            std::printf ("  the bow's noise alone at Texture 0 / 50 / 100 %%: follows the string's cycle by %.1f / %.1f / %.1f dB above 1.5 kHz and %.1f / %.1f / %.1f dB below 700 Hz\n",
                         high[0], high[1], high[2], low[0], low[1], low[2]);
            std::printf ("  its level %.1f / %.1f / %.1f dB, below 700 Hz %.1f / %.1f / %.1f dB, moving by %.2f / %.2f / %.2f dB (50 ms at a time)\n",
                         level[0], level[1], level[2], under800[0], under800[1], under800[2], moves[0], moves[1], moves[2]);
            check (high[0] < 1.5 && high[1] < 1.5 && high[2] < 1.5, "Grain: the bow's noise is steady through the cycle of the string at any Texture");
            check (low[0] < 1.0 && low[1] < 1.0 && low[2] < 1.0 && std::abs (under800[2] - under800[0]) < 1.0, "Grain: nothing moves with the string below 1 kHz either (no rattle under the note)");
            check (moves[0] < 0.5 && moves[1] > 0.5 && moves[1] < 1.3 && moves[2] > 1.0 && moves[2] < 2.3, "Grain: uneven rosin moves the noise by about 2 dB up and down at Texture 50 %, 4 dB at 100 %");

            // the noise as a whole, at a natural bow: one player, four players, low and high notes
            double worst = 0.0;
            struct Case { int instrument, note, players; };
            for (const auto& c : { Case { kViolins, 69, 1 }, Case { kViolins, 69, 4 }, Case { kCellos, 36, 1 }, Case { kViolins, 88, 1 }, Case { 0, 48, 4 } })
            {
                double db[2]; int k = 0;
                for (float texture : { 0.0f, 1.0f })
                {
                    auto p = bowed (c.instrument);
                    p.layers.acPlayers = c.players; p.layers.acVibrato = 0.0f; p.layers.acTexture = texture; p.layers.acParts = AcousticPart::all | AcousticPart::noiseOnly;
                    if (c.players == 1) p.layers.acHuman = 0.0f;
                    std::vector<float> L, R; std::vector<Turn> turns;
                    playBowed (p, c.note, 7.0, L, R, turns, {}, kSampleRate, 0.7f);
                    db[k++] = levelDb (L, R, 1.0, 6.8);
                }
                worst = std::max (worst, std::abs (db[1] - db[0]));
            }
            std::printf ("  the noise as a whole, Texture 100 %% against 0, at a natural bow: within %.2f dB (one and four players, low and high notes)\n", worst);
            check (worst < 1.0, "Grain: Texture changes what the noise is made of, not how loud it is");

            // the growl guard: under a held low note the noise below 800 Hz stays where it was
            auto cello = steady (kCellos); auto bass = steady (kBasses);
            for (auto* p : { &cello, &bass }) { p->layers.acRosin = 0.5f; p->layers.acMovement = 0.5f; p->layers.acTexture = 1.0f; }
            const double lowC = noiseOf (cello, 36, 0.0, 800.0), lowE = noiseOf (bass, 28, 0.0, 800.0);
            std::printf ("  Texture 100 %%, below 800 Hz: cellos' low C %.1f dB, basses' low E %.1f dB under the tone\n", lowC, lowE);
            check (lowC < -40.0 && lowE < -40.0, "Grain: at Texture 100 % the noise below 800 Hz stays 40 dB under a held low note (no growl)");
        }

        // o) The tone's own grain, and a clean tone still. The pitch of one steady player never
        //    stands quite still: with Texture a little less so, most on the thickest string (2
        //    cents there, never from cycle to cycle). And with the bow travelling there is still
        //    nothing between the overtones.
        {
            // The pitch near hz as a phase every 5 ms, in cycles against hz: its slope is how far off the pitch is, in Hz.
            auto phaseOf = [&] (const std::vector<float>& x, double hz, double from, double to)
            {
                const int win = (int) (0.04 * kSampleRate), hop = (int) (0.005 * kSampleRate);
                std::vector<double> out; double last = 0.0;
                for (int a = (int) (from * kSampleRate); a + win <= (int) (to * kSampleRate); a += hop)
                {
                    double re = 0.0, im = 0.0;
                    for (int i = 0; i < win; ++i)
                    {
                        const double w = 0.5 - 0.5 * std::cos (twoPi * i / (win - 1)), ph = twoPi * hz * (a + i) / kSampleRate;
                        re += x[(size_t) (a + i)] * w * std::cos (ph); im -= x[(size_t) (a + i)] * w * std::sin (ph);
                    }
                    double p = std::atan2 (im, re) / twoPi;
                    if (! out.empty()) { while (p - last > 0.5) p -= 1.0; while (p - last < -0.5) p += 1.0; }
                    out.push_back (p); last = p;
                }
                return out;
            };
            auto centsOff = [] (double hzOff, double hz) { return 1200.0 * std::log2 (1.0 + hzOff / hz); };
            // how far the pitch moves around its own middle, one standard deviation, in cents
            auto pitchMoves = [&] (const EngineParameters& p, int note)
            {
                std::vector<float> L, R;
                play (p, { note }, 10.0, L, R);
                const auto ph = phaseOf (L, hzOf (note), 1.0, 9.8);
                std::vector<double> cents;
                for (size_t i = 1; i < ph.size(); ++i) cents.push_back (centsOff ((ph[i] - ph[i - 1]) / 0.005, hzOf (note)));
                double mean = 0.0, var = 0.0;
                for (double c : cents) mean += c / (double) cents.size();
                for (double c : cents) var += (c - mean) * (c - mean) / (double) cents.size();
                return std::sqrt (var);
            };
            auto low = steady (kViolins), high = steady (kViolins);
            const double stillLow = pitchMoves (low, 55), stillHigh = pitchMoves (high, 88);
            low.layers.acTexture = 1.0f; high.layers.acTexture = 1.0f;
            const double grainLow = pitchMoves (low, 55), grainHigh = pitchMoves (high, 88);
            std::printf ("  how far the pitch moves (one player, no vibrato): a violin's open G %.2f cents, with Texture %.2f; its high E %.2f, with Texture %.2f\n", stillLow, grainLow, stillHigh, grainHigh);
            check (grainLow > stillLow + 0.4 && grainLow < 2.5 && grainHigh < grainLow - 0.4 && grainHigh < stillHigh + 0.6,
                   "Grain: the pitch is never quite still, most on the thickest string, and under 2.5 cents");

            auto cello = steady (kCellos); auto bass = steady (kBasses); auto violin = steady (kViolins);
            for (auto* p : { &cello, &bass, &violin }) { p->layers.acMovement = 0.5f; p->layers.acTexture = 0.5f; }
            const double cleanC = noiseOf (cello, 36), cleanE = noiseOf (bass, 28), cleanA = noiseOf (violin, 69);
            std::printf ("  between the overtones without rosin, the bow travelling: cellos' low C %.1f dB, basses' low E %.1f dB, violins' A4 %.1f dB under the tone\n", cleanC, cleanE, cleanA);
            check (cleanC < -55.0 && cleanA < -55.0 && cleanE < -48.0, "Bow: a travelling bow leaves nothing between the overtones (55 dB under the tone, 48 on the lowest bass notes)");

            // p) A firm bow holds the string back. One player, the same note twice: once with the
            //    bow pressed hard for a second (full pressure) and let go again. Against the plain
            //    note the pitch goes flat, by 4 cents at the most at Movement 50 % and 8 at 100 %,
            //    and comes back to within a cent.
            double flat[2], back[2]; int at = 0;
            for (float movement : { 0.5f, 1.0f })
            {
                auto p = steady (kViolins); p.layers.acMovement = movement;
                std::vector<float> L0, R0, L1, R1; std::vector<Turn> turns;
                playBowed (p, 69, 4.2, L0, R0, turns);
                playBowed (p, 69, 4.2, L1, R1, turns, [] (JousimiesEngine& e, double t)
                {
                    e.setNotePressure (1, (float) std::clamp (std::min ((t - 1.0) / 0.3, (2.6 - t) / 0.3), 0.0, 1.0));
                });
                const double hz = hzOf (69);
                auto slope = [&] (const std::vector<float>& x, double from, double to)
                {
                    const auto ph = phaseOf (x, hz, from, to);
                    return centsOff ((ph.back() - ph.front()) / (0.005 * (double) (ph.size() - 1)), hz);
                };
                flat[at] = slope (L1, 1.5, 2.2) - slope (L0, 1.5, 2.2);
                back[at] = slope (L1, 3.2, 4.0) - slope (L0, 3.2, 4.0);
                ++at;
            }
            std::printf ("  a hard bow flattens the note by %.1f cents at Movement 50 %%, %.1f at 100 %%; let go, it is back within %.2f and %.2f cents\n", -flat[0], -flat[1], std::abs (back[0]), std::abs (back[1]));
            check (flat[0] < -2.0 && flat[0] > -4.5 && flat[1] < -4.0 && flat[1] > -8.5, "Bow: a hard bow flattens the note, by 8 cents at the very most");
            check (std::abs (back[0]) < 1.0 && std::abs (back[1]) < 1.0, "Bow: let go, the note comes back to its pitch");
        }

        // q) Louder is more bow. A swell by pressure (up and back over four seconds) takes more bow:
        //    with the bow travelling it grows by some 3 dB more than without. And a note that
        //    swells by its volume envelope (up to full, then down to a sustain of 40 %) is brighter
        //    at its top than where it settles: the bow presses harder and moves toward the bridge.
        //    Without the travelling bow the envelope only makes it louder.
        {
            auto topShare = [&] (const std::vector<float>& x, double from, double to)
            {
                const auto below = lowpassed (x, 3000.0);
                std::vector<float> above (x.size());
                for (size_t i = 0; i < x.size(); ++i) above[i] = x[i] - below[i];
                return 20.0 * std::log10 (std::max (1e-12, rms (above, from, to)) / std::max (1e-12, rms (x, from, to)));
            };
            double grows[2], brighter[2]; int at = 0;
            for (float movement : { 0.0f, 0.5f })
            {
                std::vector<float> L, R; std::vector<Turn> turns;
                playBowed (violinist (movement), 69, 5.0, L, R, turns, [] (JousimiesEngine& e, double t)
                {
                    e.setNotePressure (1, (float) std::clamp (1.0 - std::abs (t - 2.5) / 2.0, 0.0, 1.0));
                });
                grows[at] = levelDb (L, R, 2.2, 2.8) - levelDb (L, R, 0.3, 0.5);

                auto shaped = violinist (movement);
                shaped.engineA.ampAttack = 1.0f; shaped.engineA.ampDecay = 1.5f; shaped.engineA.ampSustain = 0.4f;
                playBowed (shaped, 69, 6.0, L, R, turns);
                brighter[at] = topShare (L, 0.9, 1.3) - topShare (L, 4.6, 5.6);
                ++at;
            }
            std::printf ("  a swell by pressure grows by %.1f dB with the bow at rest and %.1f dB with the bow travelling\n", grows[0], grows[1]);
            std::printf ("  a note swelling by its envelope: above 3 kHz its top has %+.1f dB against where it settles with the bow at rest, %+.1f dB with the bow travelling\n", brighter[0], brighter[1]);
            check (grows[1] > grows[0] + 2.0, "Bow: a swell takes more bow (louder than pressing harder alone)");
            check (std::abs (brighter[0]) < 0.7 && brighter[1] > brighter[0] + 1.5, "Bow: louder is brighter too (the bow presses harder and moves toward the bridge)");
        }

        // r) The bow at other sample rates: the same strokes.
        {
            double means[4]; int counts[4]; int at = 0; bool ok = true;
            for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
            {
                std::vector<float> L, R; std::vector<Turn> turns;
                ok = playBowed (violinist (0.5f, 0.5f), 69, 16.0, L, R, turns, {}, sr) == 0 && ok;
                for (float v : L) ok = ok && std::isfinite (v);
                counts[at] = (int) turns.size();
                means[at++] = turns.size() > 1 ? (turns.back().at - turns.front().at) / (double) (turns.size() - 1) : 0.0;
            }
            std::printf ("  a violinist's stroke at 44.1 / 48 / 96 / 192 kHz: %.2f / %.2f / %.2f / %.2f s on average\n", means[0], means[1], means[2], means[3]);
            const double lo = *std::min_element (means, means + 4), hi = *std::max_element (means, means + 4);
            check (ok && lo > 0.0 && hi / lo < 1.15 && *std::min_element (counts, counts + 4) >= 5, "Bow: the same strokes at every sample rate");
        }

        // s) The full boxes do what their curve says, small resonances and all: a click through
        //    the boxes themselves (no players, no stage; all of the click goes round the small
        //    resonances, as a note's overtones do), band by band a quarter tone wide (as a note
        //    under its vibrato meets them), at three sample rates. The players' loudness is evened out
        //    from that curve, so the two have to agree. And the box is still a box: it rings out in a
        //    fraction of a second.
        for (int family = 3; family >= 0; --family)                // violins, violas, cellos, basses
        {
            const bool second = ! AcousticBodies::isFull (family, false);
            double worst = 0.0, longest = 0.0;
            for (double rate : { 44100.0, 48000.0, 96000.0 })
            {
                auto bodies = std::make_unique<AcousticBodies>();
                bodies->prepare ((float) rate);
                AcousticBus bus;
                const int n = ((int) ((second ? 0.5 : 0.3) * rate) / kControlBlock) * kControlBlock;
                std::vector<double> ir[2];
                for (auto& x : ir) x.assign ((size_t) n, 0.0);
                for (int b = 0; b < n / kControlBlock; ++b)
                {
                    bus.begin();
                    bus.open (family);
                    if (b == 0) { bus.l[family][0] = bus.r[family][0] = bus.overL[family][0] = bus.overR[family][0] = 1.0f; }
                    float l[kControlBlock] = {}, r[kControlBlock] = {};
                    AcousticBodies::Setting set;
                    set.low = second ? 1.0f : 0.0f;
                    bodies->process (bus, set, l, r, kControlBlock);
                    for (int i = 0; i < kControlBlock; ++i) { ir[0][(size_t) (b * kControlBlock + i)] = l[i]; ir[1][(size_t) (b * kControlBlock + i)] = r[i]; }
                }
                for (int side = 0; side < 2; ++side)
                {
                    const auto& x = ir[(size_t) side];
                    // how long it rings: the time after which less than a millionth of its energy is left
                    double total = 0.0, left = 0.0;
                    for (double v : x) total += v * v;
                    int at = n - 1;
                    for (; at > 0; --at) { left += x[(size_t) at] * x[(size_t) at]; if (left > 1.0e-6 * total) break; }
                    longest = std::max (longest, at / rate);
                    // quarter-tone bands from 200 Hz to 6 kHz: the click's spectrum against the curve
                    for (int band = 0; band < 118; ++band)
                    {
                        const double lo = 200.0 * std::pow (2.0, band / 24.0), hi = lo * std::pow (2.0, 1.0 / 24.0);
                        double measured = 0.0, curve = 0.0;
                        const int points = 6;
                        for (int k = 0; k < points; ++k)
                        {
                            const double hz = lo + (hi - lo) * (k + 0.5) / points, w = kTwoPi * hz / rate;
                            // (one line of the spectrum: a pointer that turns by w with every sample)
                            const double turnRe = std::cos (w), turnIm = -std::sin (w);
                            double re = 0.0, im = 0.0, pr = 1.0, pi = 0.0;
                            for (int i = 0; i < n; ++i)
                            {
                                re += x[(size_t) i] * pr; im += x[(size_t) i] * pi;
                                const double next = pr * turnRe - pi * turnIm;
                                pi = pr * turnIm + pi * turnRe;
                                pr = next;
                            }
                            measured += re * re + im * im;
                            curve += std::pow (10.0, 0.1 * (double) AcousticBodies::responseDb (family, side, 0.0f, 0.0f, (float) hz, 0.0f, second));
                        }
                        worst = std::max (worst, std::abs (10.0 * std::log10 (measured / curve)));
                    }
                }
            }
            static const char* const names[] = { "basses'", "cellos'", "violas'", "violins'" };
            std::printf ("  the %s full boxes against their curve, in quarter-tone bands at 44.1, 48 and 96 kHz: within %.2f dB; they ring for %.0f ms\n", names[family], worst, 1000.0 * longest);
            // (the resonances of the larger boxes stand closer together and ring longer: a band holds less of the average)
            check (worst < (family > 0 ? 1.2 : 1.8), std::string ("Body: the ") + names[family] + " full boxes do what their curve says, at every sample rate");
            check (longest < (second ? 0.4 : 0.2), std::string ("Body: the ") + names[family] + " boxes ring out within a fifth of a second (the full ones of the lower strings within two fifths)");
        }

        // t) A vibrato moves the overtones, each by its own amount. One violin on G4 with its vibrato,
        //    with the boxes' small resonances (Violin: Full) and without (Smooth): the level of
        //    overtones 3 to 8 over a few seconds, in steps of 5 ms. On a real violin some overtones
        //    swell and fade by 10 to 20 dB with every wave of the hand while others hardly move, some
        //    rising while others fall; the tone as a whole moves by about 2 dB (Fletcher and Sanders 1967).
        {
            auto solo = [&] (AcousticViolin violin)
            {
                auto p = bowed (kViolins);
                p.layers.acPlayers = 1; p.layers.acHuman = 0.0f; p.layers.acRosin = 0.0f;
                p.layers.acMovement = 0.0f; p.layers.acTexture = 0.0f;        // (the bow at rest: what moves is the vibrato)
                p.layers.acViolin = (int) violin;
                return p;
            };
            const int note = 67, first = 3, last = 8, steps = 500;
            const double f0 = hzOf (note), from = 1.0, hop = 0.005, window = 0.02;
            double middle[2] = { 0.0, 0.0 }, most[2] = { 0.0, 0.0 }, whole[2] = { 0.0, 0.0 }, apart = 1.0;
            for (int with = 0; with < 2; ++with)
            {
                std::vector<float> L, R;
                play (solo (with == 1 ? AcousticViolin::full : AcousticViolin::smooth), { note }, 4.0, L, R);
                const int n = (int) (window * kSampleRate);
                std::vector<std::vector<double>> track ((size_t) (last - first + 1), std::vector<double> ((size_t) steps));
                std::vector<double> all ((size_t) steps);
                for (int t = 0; t < steps; ++t)
                {
                    const int at = (int) ((from + hop * t) * kSampleRate);
                    for (int k = first; k <= last; ++k)
                    {
                        const double w0 = kTwoPi * f0 * k / kSampleRate;
                        double re = 0.0, im = 0.0;
                        for (int i = 0; i < n; ++i)
                        {
                            const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / (n - 1));
                            re += L[(size_t) (at + i)] * w * std::cos (w0 * i); im += L[(size_t) (at + i)] * w * std::sin (w0 * i);
                        }
                        track[(size_t) (k - first)][(size_t) t] = 10.0 * std::log10 (std::max (1e-30, re * re + im * im));
                    }
                    double sum = 0.0;
                    for (int i = 0; i < n; ++i) sum += (double) L[(size_t) (at + i)] * L[(size_t) (at + i)];
                    all[(size_t) t] = 10.0 * std::log10 (std::max (1e-30, sum));
                }
                auto span = [] (std::vector<double> v)       // from the 5th to the 95th of a hundred
                {
                    std::sort (v.begin(), v.end());
                    return v[v.size() * 95 / 100] - v[v.size() * 5 / 100];
                };
                std::vector<double> spans;
                for (const auto& tr : track) spans.push_back (span (tr));
                most[with] = *std::max_element (spans.begin(), spans.end());
                std::sort (spans.begin(), spans.end());
                middle[with] = 0.5 * (spans[spans.size() / 2 - 1] + spans[spans.size() / 2]);
                whole[with] = span (all);
                if (with == 1)
                    for (size_t a = 0; a < track.size(); ++a)
                        for (size_t b = a + 1; b < track.size(); ++b)
                        {
                            // do the two rise and fall together (+1), or one as the other falls (-1)?
                            double ma = 0.0, mb = 0.0, ab = 0.0, aa = 0.0, bb = 0.0;
                            for (int t = 0; t < steps; ++t) { ma += track[a][(size_t) t] / steps; mb += track[b][(size_t) t] / steps; }
                            for (int t = 0; t < steps; ++t)
                            {
                                const double da = track[a][(size_t) t] - ma, db = track[b][(size_t) t] - mb;
                                ab += da * db; aa += da * da; bb += db * db;
                            }
                            apart = std::min (apart, ab / std::sqrt (std::max (1e-30, aa * bb)));
                        }
            }
            std::printf ("  a vibrato on G4 moves overtones 3 to 8 by %.1f dB (the middle one; the most %.1f), the whole tone by %.1f dB; without the small resonances %.1f (most %.1f) and %.1f dB\n",
                         middle[1], most[1], whole[1], middle[0], most[0], whole[0]);
            std::printf ("  the two overtones least alike move against each other: %.2f (1 together, -1 one up as the other comes down)\n", apart);
            check (middle[1] > middle[0] + 2.0 && most[1] > 8.0, "Body: a vibrato moves a violin's overtones by several dB, some by 10 and more");
            check (apart < -0.3, "Body: under a vibrato some overtones rise while others fall");
            check (whole[1] < 4.0 && whole[1] < whole[0] + 2.0, "Body: the tone as a whole stays steady under its vibrato");
        }

        // u) The small resonances change how a box rings, not how loud or how bright it is: a full
        //    box's curve in third-octave bands with them stays close to the curve without them
        //    (the direct sound gives up what they add). The curve is the one for what goes round
        //    them: a note's overtones.
        for (int family = 3; family >= 0; --family)
        {
            const bool second = ! AcousticBodies::isFull (family, false);
            double worstBand = 0.0, wholeDb = 0.0, with = 0.0, without = 0.0;
            for (int band = 0; band < 14; ++band)                       // 250 Hz to 5 kHz
            {
                const double centre = 250.0 * std::pow (2.0, band / 3.0);
                double a = 0.0, b = 0.0;
                for (int k = 0; k < 200; ++k)
                {
                    const double hz = centre * std::pow (2.0, ((k + 0.5) / 200.0 - 0.5) / 3.0);
                    for (int side = 0; side < 2; ++side)
                    {
                        const double all = std::pow (10.0, 0.1 * (double) AcousticBodies::responseDb (family, side, 0.0f, 0.0f, (float) hz, 0.0f, second));
                        const double small = std::norm (AcousticBodies::woodGain (family, side, (float) hz));
                        a += all; b += all / std::max (1e-9, small);
                    }
                }
                worstBand = std::max (worstBand, std::abs (10.0 * std::log10 (a / b)));
                with += a; without += b;
            }
            wholeDb = 10.0 * std::log10 (with / without);
            static const char* const names[] = { "basses'", "cellos'", "violas'", "violins'" };
            std::printf ("  with their small resonances the %s boxes are %.2f dB from the boxes without them over all, %.2f dB in the third-octave band that differs most\n", names[family], wholeDb, worstBand);
            check (std::abs (wholeDb) < 1.5 && worstBand < 2.5, std::string ("Body: the small resonances of the ") + names[family] + " boxes add neither loudness nor brightness (within 2.5 dB in any third of an octave)");
        }

        // v) A note keeps its loudness and its place. Only a note's overtones go round the small
        //    resonances: its fundamental comes out of each box as it does without them. One steady
        //    violin along its range, every note with the small resonances (Full) and without
        //    (Smooth): the fundamental on either side, and how far the whole note leans to one
        //    side. (With the whole note going round, the two sides came out up to 20 dB apart on
        //    the fundamentals of the upper notes, worked out from the boxes' curves; the boxes'
        //    big resonances alone make a note lean by up to 5 dB.)
        {
            double worstFundamental = 0.0, worstLean = 0.0;
            for (int note = 64; note <= 100; note += 3)
            {
                std::vector<float> L[2], R[2];
                for (int with = 0; with < 2; ++with)
                {
                    auto p = steady (kViolins);
                    p.layers.acViolin = (int) (with == 1 ? AcousticViolin::full : AcousticViolin::smooth);
                    play (p, { note }, 2.2, L[with], R[with]);
                }
                const double hz = hzOf (note);
                worstFundamental = std::max ({ worstFundamental,
                                               std::abs (10.0 * std::log10 (power (L[1], 1.0, 1.0, hz) / power (L[0], 1.0, 1.0, hz))),
                                               std::abs (10.0 * std::log10 (power (R[1], 1.0, 1.0, hz) / power (R[0], 1.0, 1.0, hz))) });
                worstLean = std::max (worstLean, std::abs (20.0 * std::log10 (rms (L[1], 1.0, 2.0) / rms (R[1], 1.0, 2.0))));
            }
            std::printf ("  along the violin's range the small resonances change a note's fundamental by %.2f dB at most; the note that leans most to one side leans by %.1f dB\n", worstFundamental, worstLean);
            check (worstFundamental < 3.5, "Body: the small resonances leave a note's fundamental as it was (within 3.5 dB on either side, up to E7)");
            check (worstLean < 6.5, "Body: no note of the violin leans to one side by more than 6.5 dB");
        }
    }

    // =========================================================================
    // 23. What the players play on, and the player who plays alone: the three violins, the strings
    //     (Even, Gut, Synthetic, Steel) with the open ones ringing along, and the soloist.
    // =========================================================================
    if (section ("23", "The Acoustic engine: violins, strings and the soloist"))
    {
        // the share of a sound that lies between two frequencies, both sides together, in dB of the
        // whole: over the two thirds of a second that begin at fromSeconds
        auto share = [] (const std::vector<float>& L, const std::vector<float>& R, double fromSeconds, double lowHz, double highHz)
        {
            double in = 0.0, all = 0.0;
            for (const auto* x : { &L, &R })
            {
                const auto spectrum = powerSpectrum (*x, fromSeconds);
                const double hzPerBin = 0.5 * kSampleRate / (double) spectrum.size();
                for (size_t i = 0; i < spectrum.size(); ++i)
                {
                    all += spectrum[i];
                    if ((double) i * hzPerBin >= lowHz && (double) i * hzPerBin < highHz) in += spectrum[i];
                }
            }
            return 10.0 * std::log10 (std::max (1e-30, in) / std::max (1e-30, all));
        };

        // a) Three violins to choose from. Bright holds the middle back and lets the top out; Smooth has
        //    the balance of Full and none of its small resonances (what those do under a vibrato is
        //    measured in 22). They are the violins' business: a cello does not know which is chosen.
        {
            double middle[3], top[3], over[3];
            std::vector<float> cello[3], ignored;
            for (int violin = 0; violin < (int) AcousticViolin::count; ++violin)
            {
                auto p = steady (kViolins); p.layers.acViolin = violin;
                double m = 0.0, t = 0.0, o = 0.0;
                for (int note : { 67, 69, 71, 72 })
                {
                    std::vector<float> L, R;
                    play (p, { note }, 1.8, L, R);
                    m += share (L, R, 1.0, 650.0, 1300.0) / 4.0;
                    t += share (L, R, 1.0, 2600.0, 4200.0) / 4.0;
                    o += share (L, R, 1.0, 4200.0, 15000.0) / 4.0;
                }
                middle[violin] = m; top[violin] = t; over[violin] = o;
                auto low = bowed (kCellos); low.layers.acViolin = violin;
                play (low, { 48 }, 1.0, cello[violin], ignored);
            }
            std::printf ("  Full / Smooth / Bright, G4 to C5: 650 to 1300 Hz %.1f / %.1f / %.1f dB of the whole, 2.6 to 4.2 kHz %.1f / %.1f / %.1f, above %.1f / %.1f / %.1f\n",
                         middle[0], middle[1], middle[2], top[0], top[1], top[2], over[0], over[1], over[2]);
            check (middle[2] < middle[0] - 1.5 && top[2] > top[0] + 1.5 && over[2] > over[0] + 4.0, "Violin: Bright has less middle and more top than Full");
            check (std::abs (middle[1] - middle[0]) < 2.0 && std::abs (top[1] - top[0]) < 2.0, "Violin: Smooth has the balance of Full");
            check (cello[0] == cello[1] && cello[0] == cello[2], "Violin: the other instruments play the same whichever violin is chosen");
        }

        // a2) And two boxes for each of the lower strings. Full has their small resonances, so that a
        //     vibrato moves the overtones; Smooth is what songs of before 0.8.0 were made with. They
        //     are the business of violas, cellos and basses: a violin does not know which is chosen,
        //     and none of those three knows what the violins play on. Every note is as loud as its
        //     neighbours either way.
        {
            struct { int instrument, notes[3]; const char* name; } const who[] = { { kViolas, { 50, 57, 64 }, "a viola" }, { kCellos, { 41, 48, 55 }, "a cello" }, { kBasses, { 33, 38, 43 }, "a bass" } };
            for (const auto& w : who)
            {
                double moves[2] = { 0.0, 0.0 };
                for (int full = 0; full < 2; ++full)
                {
                    auto p = bowed (w.instrument);
                    p.layers.acPlayers = 1; p.layers.acHuman = 0.0f; p.layers.acRosin = 0.0f;
                    p.layers.acMovement = 0.0f; p.layers.acTexture = 0.0f; p.layers.acVibrato = 0.7f;
                    p.layers.acLowStrings = full;
                    int count = 0;
                    for (int note : w.notes)
                    {
                        std::vector<float> L, R;
                        play (p, { note }, 2.6, L, R);
                        // how far every overtone between 700 Hz and 4 kHz swells and fades, on average (the spread of its level, in dB)
                        const double f0 = hzOf (note);
                        const int n = (int) (std::max (0.03, 5.0 / f0) * kSampleRate), steps = 120;
                        for (int k = (int) (700.0 / f0) + 1; k * f0 < 4000.0; ++k, ++count)
                        {
                            double sum = 0.0, squares = 0.0;
                            for (int t = 0; t < steps; ++t)
                            {
                                const size_t at = (size_t) ((1.0 + 0.01 * t) * kSampleRate);
                                double re = 0.0, im = 0.0;
                                for (int i = 0; i < n; ++i)
                                {
                                    const double v = (0.5 - 0.5 * std::cos (kTwoPi * i / (n - 1))) * L[at + (size_t) i], turn = kTwoPi * f0 * k / kSampleRate * i;
                                    re += v * std::cos (turn); im += v * std::sin (turn);
                                }
                                const double db = 10.0 * std::log10 (std::max (1e-30, re * re + im * im));
                                sum += db; squares += db * db;
                            }
                            moves[full] += std::sqrt (std::max (0.0, squares / steps - sum * sum / steps / steps));
                        }
                    }
                    moves[full] /= count;
                }
                std::printf ("  the vibrato of %s moves its overtones by %.1f dB with the smooth box, %.1f dB with the full one\n", w.name, moves[0], moves[1]);
                check (moves[1] > moves[0] + 0.8, std::string ("Low strings: with the full box the overtones of ") + w.name + " swell and fade with its vibrato");
            }

            std::vector<float> violin[2], cello[3], ignored;
            for (int full = 0; full < 2; ++full)
            {
                auto p = bowed (kViolins); p.layers.acLowStrings = full;
                play (p, { 67 }, 1.0, violin[full], ignored);
            }
            for (int choice = 0; choice < (int) AcousticViolin::count; ++choice)
            {
                auto p = bowed (kCellos); p.layers.acLowStrings = 1; p.layers.acViolin = choice;
                play (p, { 48 }, 1.0, cello[choice], ignored);
            }
            check (violin[0] == violin[1], "Low strings: the violins play the same whichever boxes the others have");
            check (cello[0] == cello[1] && cello[0] == cello[2], "Low strings: a full cello plays the same whichever violin is chosen");

            struct { int instrument, low, high; } const range[] = { { kViolas, 48, 84 }, { kCellos, 36, 76 }, { kBasses, 28, 60 } };
            double furthest = 0.0;
            for (const auto& r : range)
            {
                std::vector<double> levels;
                for (int note = r.low; note <= r.high; note += 2)
                {
                    auto p = steady (r.instrument); p.layers.acLowStrings = 1;
                    std::vector<float> L, R;
                    play (p, { note }, 1.4, L, R);
                    levels.push_back (levelDb (L, R, 0.8, 1.3));
                }
                auto sorted = levels;
                std::sort (sorted.begin(), sorted.end());
                for (double v : levels) furthest = std::max (furthest, std::abs (v - sorted[sorted.size() / 2]));
            }
            std::printf ("  along the ranges of the full violas, cellos and basses no note is further than %.1f dB from the middle one\n", furthest);
            check (furthest < 3.5, "Low strings: the notes of the full boxes are as even as those of the others");
        }

        // b) Which string a note lies on: the highest one whose open note lies below it.
        {
            auto on = [] (int family, int note) { return AcousticStrings::stringFor (family, (float) note); };
            const bool violin = on (3, 55) == 0 && on (3, 62) == 0 && on (3, 63) == 1 && on (3, 69) == 1 && on (3, 70) == 2 && on (3, 76) == 2 && on (3, 77) == 3 && on (3, 100) == 3;
            const bool cello  = on (1, 36) == 0 && on (1, 43) == 0 && on (1, 44) == 1 && on (1, 51) == 2 && on (1, 58) == 3;
            const bool bass   = on (0, 28) == 0 && on (0, 34) == 1 && on (0, 39) == 2 && on (0, 44) == 3 && on (0, 20) == 0;
            check (violin && cello && bass, "Strings: a note lies on the highest string whose open note is below it");
        }

        // c) Even strings are one ideal string for every note: no string colours the note, none rings
        //    along (whatever the test bench asks of them), and every note rings as long as Release says.
        {
            auto p = bowed (0);
            std::vector<float> L0, R0, L1, R1;
            play (p, { 43, 55, 62, 69 }, 2.0, L0, R0, 1.2);
            p.layers.acRinging = 0.0f; p.layers.acStringColours = 3.0f;
            play (p, { 43, 55, 62, 69 }, 2.0, L1, R1, 1.2);
            check (L0 == L1 && R0 == R1, "Strings: on Even strings nothing colours a note and nothing rings along");
        }

        // How long a sound takes to fall by 30 dB once the key is up, in seconds.
        auto fallTime = [&] (const std::vector<float>& L, const std::vector<float>& R, double keyUp)
        {
            const double held = levelDb (L, R, keyUp - 0.3, keyUp);
            for (double t = keyUp; t + 0.02 < (double) L.size() / kSampleRate; t += 0.005)
                if (levelDb (L, R, t, t + 0.02) < held - 30.0) return t - keyUp;
            return 99.0;
        };

        // d) The three cores. From gut to steel a note gets brighter and rings longer, and they are
        //    as loud as each other. (The open strings are left out here: they have a test of their own.)
        {
            double level[4], bright[4], ring[4];
            for (int set = 0; set < (int) AcousticStringSet::count; ++set)
            {
                double sum = 0.0, b = 0.0, r = 0.0;
                int notes = 0;
                for (int inst : { kViolins, kCellos })
                    for (int note : { 0, 5, 10, 16, 21 })
                    {
                        auto p = steady (inst); p.layers.acStrings = set; p.layers.acRinging = 0.0f; p.engineA.ampRelease = 0.3f;
                        const int n = note + (inst == kViolins ? 57 : 38);
                        std::vector<float> L, R;
                        play (p, { n }, 3.4, L, R, 2.2);
                        sum += std::pow (10.0, 0.1 * levelDb (L, R, 1.0, 2.0));
                        b += share (L, R, 1.0, 6.5 * hzOf (n), 15000.0);
                        r += fallTime (L, R, 2.2);
                        ++notes;
                    }
                level[set] = 10.0 * std::log10 (sum / notes); bright[set] = b / notes; ring[set] = r / notes;
            }
            std::printf ("  Even / Gut / Synthetic / Steel: level %.1f / %.1f / %.1f / %.1f dB, above the sixth overtone %.1f / %.1f / %.1f / %.1f dB of the whole, 30 dB down after %.2f / %.2f / %.2f / %.2f s\n",
                         level[0], level[1], level[2], level[3], bright[0], bright[1], bright[2], bright[3], ring[0], ring[1], ring[2], ring[3]);
            check (bright[1] < bright[2] - 0.8 && bright[2] < bright[3] - 0.5, "Strings: steel is brighter than synthetic, synthetic than gut");
            check (ring[1] < 0.75 * ring[2] && ring[3] > 1.5 * ring[2], "Strings: steel rings longest once the bow has left, gut shortest");
            check (*std::max_element (level, level + 4) - *std::min_element (level, level + 4) < 1.0, "Strings: the cores are as loud as each other (within 1 dB)");
        }

        // e) A string has a colour. Against the ideal string the notes of a violin's G string come out
        //    darker and those of its E string brighter; and the lowest note is the open string: with no
        //    finger on it, it rings two and a half times as long as Release says, where a note stopped
        //    high up the same string rings shorter.
        {
            auto against = [&] (int note)
            {
                auto p = steady (kViolins); p.layers.acRinging = 0.0f;
                std::vector<float> L0, R0, L1, R1;
                play (p, { note }, 2.2, L0, R0);
                p.layers.acStrings = (int) AcousticStringSet::synthetic;
                play (p, { note }, 2.2, L1, R1);
                const double f0 = hzOf (note);
                return share (L1, R1, 1.0, 6.5 * f0, 15000.0) - share (L0, R0, 1.0, 6.5 * f0, 15000.0);
            };
            const double low = against (60), high = against (79);
            auto ringOf = [&] (int note)
            {
                auto p = steady (kViolins); p.layers.acStrings = (int) AcousticStringSet::synthetic;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true); e->noteOn (1, note, 0.8f);
                std::vector<float> L, R;
                render (*e, 0.5, L, R);
                return (double) e->getVoiceForKey (1)->getPlayers().ringTime();
            };
            const double openG = ringOf (55), stopped = ringOf (62);
            std::printf ("  a violin's strings against the ideal one, above the sixth overtone: C4 on the G string %+.1f dB, G5 on the E string %+.1f dB; the open G rings %.2f times as long as Release says, D4 high up that string %.2f times\n", low, high, openG, stopped);
            check (low < -0.5 && high > 0.3, "Strings: the thick ones are darker, the thin ones brighter");
            check (std::abs (openG - 2.5) < 0.05 && stopped > 0.6 && stopped < 0.85, "Strings: the open bottom string rings on, a note stopped high up a string rings shorter");
        }

        // f) The open strings ring along with the notes that suit them. An A4 leaves a violin's strings
        //    ringing, an E flat leaves them still. While a note is held the ring adds no more than 1 dB,
        //    it never grows once the note has stopped, and it is gone within four seconds. It is the
        //    same at every sample rate (the strings are in tune at all of them).
        {
            auto held = [&] (int inst, int note, float ringing, double rate, double& after)
            {
                auto p = steady (inst); p.layers.acStrings = (int) AcousticStringSet::steel; p.layers.acRinging = ringing; p.engineA.ampRelease = 0.1f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (rate); e->setParameters (p, true); e->noteOn (1, note, 0.8f);
                auto run = [&] (double seconds)
                {
                    const int n = (int) (seconds * rate); double sum = 0.0;
                    std::vector<float> l ((size_t) n), r ((size_t) n);
                    for (int pos = 0; pos < n; pos += 64) e->render (l.data() + pos, r.data() + pos, std::min (64, n - pos));
                    for (int i = 0; i < n; ++i) sum += 0.5 * ((double) l[(size_t) i] * l[(size_t) i] + (double) r[(size_t) i] * r[(size_t) i]);
                    return 10.0 * std::log10 (sum / n + 1e-24);
                };
                run (0.8);
                const double level = run (0.7);
                e->noteOff (1);
                run (0.6);
                after = run (0.1) - level;
                return level;
            };
            double most = 0.0, ignored;
            const std::pair<int, std::vector<int>> matching[] = { { kViolins, { 55, 62, 69, 74, 76, 81 } }, { (int) AcousticInstrument::violas, { 48, 55, 60, 62, 67, 69 } },
                                                                  { kCellos, { 36, 43, 48, 50, 55, 57, 62 } }, { kBasses, { 28, 33, 38, 40, 45, 52 } } };
            for (const auto& [inst, notes] : matching)
                for (int note : notes) most = std::max (most, held (inst, note, 1.0f, kSampleRate, ignored) - held (inst, note, 0.0f, kSampleRate, ignored));
            double ringA[4], ringEb = 0.0; int at = 0;
            for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) held (kViolins, 69, 1.0f, rate, ringA[at++]);
            held (kViolins, 75, 1.0f, kSampleRate, ringEb);
            const double loA = *std::min_element (ringA, ringA + 4), hiA = *std::max_element (ringA, ringA + 4);
            std::printf ("  the open strings: while a note is held they add %.2f dB at most; 0.6 s after it an A4 has left %.1f dB, an E flat %.1f dB (A4 at 44.1 / 48 / 96 / 192 kHz %.1f / %.1f / %.1f / %.1f)\n",
                         most, ringA[1], ringEb, ringA[0], ringA[1], ringA[2], ringA[3]);
            check (most > 0.2 && most <= 1.0, "Ringing: a held note gets no more than 1 dB from the open strings");
            check (ringA[1] > -55.0 && ringEb < ringA[1] - 25.0, "Ringing: they answer the notes that suit them and leave the others dry");
            check (hiA - loA < 3.0, "Ringing: the strings are in tune at every sample rate");

            // the longest of them all: the basses' open E on steel, with its Release short
            auto p = steady (kBasses); p.layers.acStrings = (int) AcousticStringSet::steel; p.engineA.ampRelease = 0.1f;
            std::vector<float> L, R;
            play (p, { 28 }, 6.0, L, R, 1.5);
            const double level = levelDb (L, R, 0.8, 1.5);
            bool grows = false;
            for (double t = 1.8; t < 5.6; t += 0.2) grows = grows || levelDb (L, R, t + 0.2, t + 0.4) > std::max (levelDb (L, R, t, t + 0.2) + 0.5, -120.0);
            std::printf ("  the basses' open E on steel: %.1f dB half a second after the key is up, %.1f dB after four seconds\n", levelDb (L, R, 2.0, 2.1) - level, levelDb (L, R, 5.4, 5.5) - level);
            check (! grows && levelDb (L, R, 5.4, 5.5) - level < -60.0, "Ringing: it only ever dies away, and is gone within four seconds");
        }

        // g) One player alone. With Solo up a held note blooms by 1.5 to 2 dB over its first second,
        //    two players have half of it, three a quarter, a desk of four nothing. (The same note with
        //    Solo and without: the same bows at the same moments, so what differs is the habit.)
        {
            double bloom[4];
            for (int players = 1; players <= 4; ++players)
            {
                auto p = bowed (kViolins);
                p.layers.acPlayers = players; p.layers.acRosin = 0.0f; p.layers.acVibrato = 0.0f;
                std::vector<float> L0, R0, L1, R1;
                play (p, { 69 }, 1.8, L0, R0);
                p.layers.acSolo = 1.0f;
                play (p, { 69 }, 1.8, L1, R1);
                bloom[players - 1] = (levelDb (L1, R1, 1.2, 1.4) - levelDb (L0, R0, 1.2, 1.4)) - (levelDb (L1, R1, 0.1, 0.2) - levelDb (L0, R0, 0.1, 0.2));
            }
            std::printf ("  Solo 100 %%: a note grows by %.2f dB with one player, %.2f with two, %.2f with three, %.2f with four\n", bloom[0], bloom[1], bloom[2], bloom[3]);
            check (bloom[0] > 1.4 && bloom[0] < 2.1, "Solo: a held note blooms by 1.5 to 2 dB");
            check (std::abs (bloom[1] / bloom[0] - 0.5) < 0.1 && std::abs (bloom[2] / bloom[0] - 0.25) < 0.1 && bloom[3] == 0.0, "Solo: two players have half of the habits, three a quarter, four none");
        }

        // h) Every one of these choices can change under a held chord: no click (a step between two
        //    samples larger than any in the steady sound) and no hole.
        {
            double worstStep = -1e9, deepest = 1e9; int recoveries = 0;
            const char* worstName = "";
            auto change = [&] (const char* name, int players, const std::function<void (LayerParams&)>& from, const std::function<void (LayerParams&)>& to, int instrument = 1)
            {
                auto p = bowed (instrument); p.expression.voiceSpread = 0.4f; p.layers.acPlayers = players;
                from (p.layers);
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                int key = 1;
                for (int n : { 55, 64, 71, 76 }) e->noteOn (key++, instrument == kViolins ? n : n - 12, 0.8f);
                std::vector<float> L, R; bool done = false;
                const double c = 2.0;
                render (*e, 3.6, L, R, [&] (double t) { if (! done && t >= c) { to (p.layers); e->setParameters (p); done = true; } });
                auto maxStep = [&] (double a, double b)
                {
                    float m = 0.0f;
                    for (size_t i = (size_t) (a * kSampleRate) + 1; i < (size_t) (b * kSampleRate); ++i) m = std::max ({ m, std::abs (L[i] - L[i - 1]), std::abs (R[i] - R[i - 1]) });
                    return m;
                };
                const double step = 20.0 * std::log10 (maxStep (c, c + 0.06) / std::max (maxStep (c - 1.0, c), maxStep (c + 0.3, c + 1.3)));
                if (step > worstStep) { worstStep = step; worstName = name; }
                for (double t = c; t < c + 0.1; t += 0.01) deepest = std::min (deepest, levelDb (L, R, t, t + 0.02) - std::min (levelDb (L, R, c - 1.0, c), levelDb (L, R, c + 0.3, c + 1.3)));
                recoveries += e->getRecoveryCount();
            };
            change ("Full to Bright",   4, [] (LayerParams& l) { l.acViolin = 0; },  [] (LayerParams& l) { l.acViolin = 2; });
            change ("Bright to Full",   4, [] (LayerParams& l) { l.acViolin = 2; },  [] (LayerParams& l) { l.acViolin = 0; });
            change ("Smooth to Full",   4, [] (LayerParams& l) { l.acViolin = 1; },  [] (LayerParams& l) { l.acViolin = 0; });
            change ("low strings, Smooth to Full", 4, [] (LayerParams& l) { l.acLowStrings = 0; }, [] (LayerParams& l) { l.acLowStrings = 1; }, kCellos);
            change ("low strings, Full to Smooth", 4, [] (LayerParams& l) { l.acLowStrings = 1; }, [] (LayerParams& l) { l.acLowStrings = 0; }, kViolas);
            change ("Even to Gut",      4, [] (LayerParams& l) { l.acStrings = 0; }, [] (LayerParams& l) { l.acStrings = 1; });
            change ("Gut to Steel",     4, [] (LayerParams& l) { l.acStrings = 1; }, [] (LayerParams& l) { l.acStrings = 3; });
            change ("Steel to Even",    4, [] (LayerParams& l) { l.acStrings = 3; }, [] (LayerParams& l) { l.acStrings = 0; });
            change ("Solo 0 to 100 %",  1, [] (LayerParams& l) { l.acSolo = 0.0f; }, [] (LayerParams& l) { l.acSolo = 1.0f; });
            change ("Solo 100 % to 0",  1, [] (LayerParams& l) { l.acSolo = 1.0f; }, [] (LayerParams& l) { l.acSolo = 0.0f; });
            std::printf ("  ten changes under a held chord: largest step %+.1f dB against the steady sound (%s), deepest hole %.1f dB\n", worstStep, worstName, deepest);
            check (recoveries == 0 && worstStep < 1.0 && deepest > -4.0, "Violin, Low strings, Strings and Solo change under a held chord without a click or a hole");
        }
    }

    // =========================================================================
    // 24. The controls: every one of them can be turned, switched or automated while notes are
    //     held, and the two bow destinations of the mod matrix move one note's bow, nobody else's.
    // =========================================================================
    if (section ("24", "The Acoustic engine: its controls under held notes"))
    {
        // a) Every control jumps from one end to the other under a held chord and later back again,
        //    harder than a hand or an automation curve moves it. A click would show as a step between
        //    two samples larger than the sound itself has, or as a burst above 12 kHz, where a bowed
        //    chord has next to nothing.
        {
            const std::vector<Control> controls = {
                { "Players",    1.0f, 6.0f, [] (EngineParameters& p, float v) { p.layers.acPlayers = (int) v; } },
                { "Bow",        0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acBow = v; } },
                { "Position",   0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acPosition = v; } },
                { "Vibrato",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acVibrato = v; } },
                { "Human",      0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acHuman = v; } },
                { "Size",      -1.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acSize = v; } },
                { "Mute",       0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acMute = v; } },
                { "Rosin",      0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acRosin = v; } },
                { "Machine",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acMachine = v; } },
                { "Instrument", 1.0f, 4.0f, [] (EngineParameters& p, float v) { p.layers.acInstrument = (int) v; } },
                { "Quality",    0.0f, 2.0f, [] (EngineParameters& p, float v) { p.layers.acPlayers = 6; p.layers.acQuality = (int) v; } },
                { "Movement",   0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acMovement = v; } },
                { "Texture",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acRosin = 1.0f; p.layers.acTexture = v; } },
                { "Strings",    0.0f, 3.0f, [] (EngineParameters& p, float v) { p.layers.acStrings = (int) v; } },
                { "Violin",     0.0f, 2.0f, [] (EngineParameters& p, float v) { p.layers.acViolin = (int) v; } },
                { "Low strings", 0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acInstrument = kCellos; p.layers.acLowStrings = (int) v; } },
                { "Solo",       0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acPlayers = 1; p.layers.acSolo = v; } },
                { "Length",     0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acArticulation = (int) AcousticArticulation::tremolo; p.layers.acLength = v; } },
                { "Knock",      0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acArticulation = (int) AcousticArticulation::tremolo; p.layers.acKnock = v; } },
                { "Section",    0.0f, 16.0f, [] (EngineParameters& p, float v) { p.layers.acSection = (int) v; } },
                { "Stage",      0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acStage = v; } },
                { "Legato",     0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acSection = 8; p.layers.acStage = 0.6f; p.layers.acLegato = v > 0.5f; } },
                { "Soft starts", 0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.acSoftStarts = v; } },
                { "Bow Pressure", -1.0f, 1.0f, [] (EngineParameters& p, float v) { p.modulation.matrix[0] = { ModSource::ampEnv, ModDest::bowPressure, v }; } },
                { "Bow Position", -1.0f, 1.0f, [] (EngineParameters& p, float v) { p.modulation.matrix[0] = { ModSource::ampEnv, ModDest::bowPosition, v }; } } };
            const auto worst = thrown (controls, [&] { auto p = bowed (0); p.expression.voiceSpread = 0.4f; p.layers.acRosin = 0.0f; return p; });
            std::printf ("  %d controls thrown from end to end and back: largest step %+.1f dB against the steady sound (%s), above 12 kHz %+.1f dB (%s)\n", (int) controls.size(), worst.step, worst.stepName, worst.burst, worst.burstName);
            check (worst.recoveries == 0 && worst.step < 1.0 && worst.burst < 8.0, "Acoustic: every control moves under held notes without a click");
        }

        // b) Bow Pressure and Bow Position in the mod matrix belong to one note: of two held notes the
        //    one that gets the modulation changes its overtones, the other keeps its own.
        for (const bool pressure : { true, false })
        {
            const int still = 57, moved = 63;           // (no overtone of the one lies near one of the other, up to the eleventh)
            auto p = steady (kCellos); p.expression.pressureToCutoffOct = 0.0f; p.expression.pressureToVibratoCents = 0.0f;
            double level[2][2] = {};                    // [routed][note]: the eighth to eleventh overtone against the first two
            for (int routed = 0; routed < 2; ++routed)
            {
                p.modulation.matrix[0] = { ModSource::pressure, pressure ? ModDest::bowPressure : ModDest::bowPosition, routed == 1 ? -0.6f : 0.0f };
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                e->noteOn (1, still, 0.8f); e->noteOn (2, moved, 0.8f); e->setNotePressure (2, 1.0f);
                std::vector<float> L, R;
                render (*e, 1.6, L, R);
                for (int n = 0; n < 2; ++n)
                {
                    const double f0 = hzOf (n == 0 ? still : moved);
                    double low = 0.0, high = 0.0;
                    for (int h : { 1, 2, 8, 9, 10, 11 }) (h <= 2 ? low : high) += power (L, 0.8, 0.7, h * f0);
                    level[routed][n] = 10.0 * std::log10 (high / low);
                }
            }
            const double other = level[1][0] - level[0][0], own = level[1][1] - level[0][1];
            std::printf ("  %s on one of two notes: its upper overtones %+.1f dB, the other note's %+.2f dB\n", pressure ? "Bow Pressure" : "Bow Position", own, other);
            check (own < -2.0 && std::abs (other) < 0.3, pressure ? "Mod matrix: Bow Pressure moves one note's bow and leaves the other's" : "Mod matrix: Bow Position moves one note's bow and leaves the other's");
        }

        // c) What the window draws: the newest note's players, their instrument and their bows, and
        //    nobody when nothing sounds or the string machine plays.
        {
            auto p = bowed (0); p.layers.acPlayers = 5; p.layers.acQuality = 2;
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            const auto& view = e->getPlayersView();
            std::vector<float> L, R;
            render (*e, 0.1, L, R);
            const int before = view.players.load();
            e->noteOn (1, 40, 0.8f);
            render (*e, 0.5, L, R);
            const int five = view.players.load(); const float cellos = view.instrument.load(), was = view.bow[0].load();
            render (*e, 0.5, L, R);
            const float moved = std::abs (view.bow[0].load() - was);
            e->noteOff (1);
            render (*e, 1.5, L, R);
            const int after = view.players.load();
            p.layers.stringEngine = 0; e->setParameters (p);
            e->noteOn (2, 40, 0.8f);
            render (*e, 0.5, L, R);
            check (before == 0 && five == 5 && std::abs (cellos - 1.0f) < 0.2f && moved > 0.05f && moved < 0.6f && after == 0 && view.players.load() == 0,
                   "Acoustic: the window is told who plays, on what, and where the bows are");
        }
    }

    if (section ("25", "The Acoustic Strings presets"))
    {
        const auto& bank = factoryBank();

        // a) They came after the 900, and the presets of 0.6.0 are what they were, value for value: whoever built a
        //    song on one of them gets the same sound. The exceptions are the 137 in which the choir of 0.7.0 sings,
        //    and forty of the weakest, which 0.8.0 made anew with the owner's yes (ANEW in tools/make_presets.py):
        //    those are held to what they became then. And fifteen of the Acoustic Strings, which 1.0 changed on the
        //    owner's notes from playing them (what was changed in each, and why: docs/V10_STRING_NOTES.md). Those are
        //    held to what they are now.
        //    (FNV-1a over their text in the bank's order. The descriptions are left out: they may be put in better words.)
        {
            static const std::set<std::string> madeAnew {
                "Shifting Unfold Pad", "Signature Snap Bass", "Lament Flutter Strings", "Sweet Plucked Strings", "Moving Warm Pad", "Mist Night Pad",
                "Rising Bedrock", "Eclipse Inhale", "Broken Reed Keys", "Tundra Phase Pad", "Starlet Square Pad", "Simple Angel Pad",
                "Downtown Ensemble Strings", "Pastel Arp Pluck", "Starlet String Machine", "Hidden Poly Strings", "Citadel String Machine",
                "Pale Step Filter", "Pulsar Adagio", "Grand Pluck Bass", "Anthem Synth Bass", "Glacier Machine Strings", "Zenith Anthem Lead",
                "Satin Chord Stab", "Soulful Faded Pad", "Lounge Breathing Pad", "Tension Double Bass", "Shuffle Bowed Section",
                "Postcard Round Bass", "Analog Night Pad", "Moonlight Short Strings", "Floating Sub Bass", "Dub Brass Stab", "Dub High Strings",
                "Sugar Snap Bass", "Grand Riff Brass", "Orbit String Section", "Kingdom Air Strings", "Smooth Soaring Lead", "Golden Violins" };
            static const std::set<std::string> changedSince {
                "Crushed String Pad", "Disco Falls", "Fortepiano Orchestra", "Ghost Violin", "Boundless Pizzicato Loop", "Marcato Orchestra",
                "Orchestral Pizzicato", "Orchestral Staccato", "Orchestral Tremolo", "Plucked Trance Arp", "Strolling Staccato",
                "Widescreen Strings", "Wood-Block Strings", "Diving Pizzicato", "Flicked Riff Strings" };
            uint64_t hash = 0xcbf29ce484222325ull, hashAnew = hash, hashChanged = hash;
            size_t first = 0, released = 1080, settled = 0, anew = 0, changed = 0;
            while (first < bank.size() && bank[first].category != kAcousticStrings) ++first;
            for (size_t i = 0; i < std::min (released, bank.size()); ++i)
            {
                if (bank[i].text.find ("id=\"voiceModel\" value=\"1\"") != std::string::npos) continue;
                const bool isAnew = i < first && madeAnew.count (bank[i].name) > 0;
                const bool isChanged = i >= first && changedSince.count (bank[i].name) > 0;
                ++(isAnew ? anew : isChanged ? changed : settled);
                auto text = bank[i].text;
                if (const auto from = text.find ("description=\""); from != std::string::npos)
                    text.erase (from, text.find ('"', from + 13) + 1 - from);
                auto& h = isAnew ? hashAnew : isChanged ? hashChanged : hash;
                for (const char c : text) h = (h ^ (uint64_t) (unsigned char) c) * 0x100000001b3ull;
            }
            check (first == 900 && settled == 888 && hash == 0x4ea369248bb58a1bull, "888 presets of 0.6.0 are what they were, value for value");
            check (changed == 15 && hashChanged == 0x2724736dda49da17ull, "The fifteen that 1.0 changed on the owner's notes are what they became, value for value");
            check (anew == 40 && hashAnew == 0x26c45f65af3f1d06ull, "The forty that 0.8.0 made anew are what the owner said yes to, value for value");

            std::map<std::string, int> genres, characters;
            bool all = true;
            const size_t end = std::min (released, bank.size());
            for (size_t i = first; i < end; ++i)
            {
                ++genres[bank[i].genre]; ++characters[bank[i].character];
                all = all && bank[i].category == kAcousticStrings && presets::parametersFrom (bank[i].text).layers.stringEngine == 1;
            }
            std::printf ("  %d presets:", (int) (end - first));
            for (const auto& g : genres) std::printf (" %s %d", g.first.c_str(), g.second);
            std::printf (";");
            for (const auto& c : characters) std::printf (" %s %d", c.first.c_str(), c.second);
            std::printf ("\n");
            check (all && end - first == 180 && genres["Trance"] == 36 && genres["House"] == 36 && genres["Ambient"] == 36 && genres["Cinematic"] == 36 && genres["Pop"] == 36
                     && characters["Classic"] == 60 && characters["Morphing"] == 60 && characters["Unique"] == 30 && characters["Experimental"] == 30,
                   "180 Acoustic Strings presets follow, all with the Acoustic engine on, spread evenly over genres and characters");

            // Some of them play a phrase by themselves (Bowshots): the phrase must be there and sound.
            int phrases = 0, playing = 0;
            for (size_t i = first; i < end; ++i)
            {
                auto p = presets::parametersFrom (bank[i].text);
                if (p.bowshots.on == 0) continue;
                ++phrases;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate);
                e->setParameters (p, true);
                std::vector<float> L, R;
                double beat = 0.0;
                e->setTransport (126.0, beat, true);
                e->noteOn (1, 48, 0.8f);
                render (*e, 3.8, L, R, [&] (double) { e->setTransport (126.0, beat, true); beat += (double) kControlBlock / kSampleRate * 126.0 / 60.0; });   // two bars
                playing += p.bowshots.phrase < kNumBowPhrases && rms (L, 0.0, 1.9) > 0.01 && rms (L, 1.9, 3.8) > 0.01 ? 1 : 0;
            }
            std::printf ("  %d of them play a Bowshots phrase\n", phrases);
            check (phrases >= 12 && playing == phrases, "at least a dozen of them play a Bowshots phrase from one held key, and it sounds");
        }

        // b) Each of them sounds, stays clear of clipping, and is as loud as the 900: by the measure the
        //    levelling tool uses, on every core.
        {
            std::vector<size_t> ours;
            for (size_t i = 0; i < bank.size(); ++i) if (bank[i].category == kAcousticStrings) ours.push_back (i);
            check (! ours.empty() && inLevel (ours) == (int) ours.size(), "every Acoustic Strings preset sounds, keeps clear of clipping and sits at -20 dB within 1 dB");
        }
    }

    // =========================================================================
    // 26. Short bows and plucked strings: notes with a length of their own.
    // =========================================================================
    if (section ("26", "The Acoustic engine: short bows and plucked strings"))
    {
        const int kStaccato = (int) AcousticArticulation::staccato, kSpiccato = (int) AcousticArticulation::spiccato, kMarcato = (int) AcousticArticulation::marcato;
        const int kPizzicato = (int) AcousticArticulation::pizzicato, kSnap = (int) AcousticArticulation::snapPizzicato;
        const char* const names[] = { "sustain", "staccato", "spiccato", "marcato", "pizzicato", "snap pizzicato" };
        struct Range { const char* name; int instrument, lowest, highest; };
        const Range ranges[4] = { { "basses", kBasses, 28, 60 }, { "cellos", kCellos, 36, 76 }, { "violas", (int) AcousticInstrument::violas, 48, 84 }, { "violins", kViolins, 55, 100 } };
        auto shortly = [&] (int instrument, int how, bool alone = true)
        {
            auto p = alone ? steady (instrument) : bowed (instrument);
            p.layers.acArticulation = how;
            p.engineA.ampAttack = 0.3f; p.engineA.ampRelease = 0.5f;      // (an attack that must not be heard: the bow or the finger is the start)
            return p;
        };
        // The loudest a sound gets over `window` seconds, and when, looked for between two times.
        auto loudest = [&] (const std::vector<float>& L, const std::vector<float>& R, double from, double to, double window, double* at = nullptr)
        {
            double best = -200.0;
            for (double t = from; t + window <= to; t += 0.25 * window)
            {
                const double db = levelDb (L, R, t, t + window);
                if (db > best) { best = db; if (at != nullptr) *at = t; }
            }
            return best;
        };
        // Seconds from the loudest 10 ms of a note until it has come down by `down` dB for good.
        auto fallTime = [&] (const std::vector<float>& L, const std::vector<float>& R, double from, double to, double down)
        {
            double top = from;
            const double peak = loudest (L, R, from, to, 0.01, &top);
            double last = top;
            for (double t = top; t + 0.01 <= to; t += 0.0025) if (levelDb (L, R, t, t + 0.01) > peak - down) last = t;
            return last - top;
        };

        // a) A short stroke and a pluck end by themselves, key or no key: their voices are free again
        //    while the key is still down. A stroke that has begun is finished when the key is let go;
        //    a bounced string, which rings for as long as the key is down, is then stopped by the finger
        //    that leaves it.
        {
            bool ends = true, whole = true, clean = true, rings = true;
            for (const int how : { kStaccato, kSpiccato, kPizzicato, kSnap })
            {
                std::printf ("  %-15s 40 dB down after", names[how]);
                for (const auto& r : ranges)
                {
                    const int note = r.lowest + 12;
                    auto p = shortly (r.instrument, how);
                    std::vector<float> L[2], R[2];
                    for (int tapped = 0; tapped < 2; ++tapped)
                    {
                        auto e = std::make_unique<JousimiesEngine>();
                        e->prepare (kSampleRate); e->setParameters (p, true);
                        render (*e, 0.05, L[tapped], R[tapped]);
                        e->noteOn (1, note, 0.8f);
                        if (tapped == 1) { render (*e, 0.02, L[1], R[1]); e->noteOff (1); }
                        render (*e, 5.0 - (double) L[tapped].size() / kSampleRate, L[tapped], R[tapped]);
                        clean = clean && e->getRecoveryCount() == 0 && loudest (L[tapped], R[tapped], 4.7, 5.0, 0.1) < -150.0;
                        ends  = ends && e->getNumActiveVoices() == 0;
                    }
                    const double held = fallTime (L[0], R[0], 0.05, 5.0, 40.0), let = fallTime (L[1], R[1], 0.05, 5.0, 40.0);
                    std::printf ("%s %s %.0f ms", r.instrument == kBasses ? "" : ",", r.name, 1000.0 * held);
                    if (how == kSpiccato) std::printf (" (%.0f)", 1000.0 * let);
                    if (isPlucked (how)) rings = rings && held > 0.5;
                    if (! isPlucked (how)) whole = whole && (how == kSpiccato ? let < 0.9 * held : std::abs (held - let) < 0.004) && std::abs (loudest (L[0], R[0], 0.05, 1.0, 0.02) - loudest (L[1], R[1], 0.05, 1.0, 0.02)) < 0.1;
                }
                std::printf ("\n");
            }
            check (ends && clean, "Acoustic: short strokes and plucks end on their own and free their voice while the key is still down");
            check (rings, "Acoustic: a pluck rings for more than half a second on every instrument, the violins too");
            check (whole, "Acoustic: a short stroke is played to its end however short the key is held");
        }

        // b) What the strokes are. Staccato: a tenth of a second of bow, then it comes to rest on the
        //    string, which stops; the box rings on for a moment, a bass's longest. Spiccato: half as much
        //    bow, then the string rings by itself, for a second on the low instruments and for half of one
        //    on the high ones. Marcato: a hard start some 6 dB over the note, which is then held as long as
        //    the key.
        {
            bool stacc = true, spicc = true, marc = true;
            for (const auto& r : ranges)
            {
                const int note = r.lowest + 12;
                const bool low = r.instrument == kBasses || r.instrument == kCellos;
                std::vector<float> L, R, L2, R2, L3, R3;
                play (shortly (r.instrument, kStaccato), { note }, 1.0, L, R);
                play (shortly (r.instrument, kSpiccato), { note }, 2.5, L2, R2);
                play (shortly (r.instrument, kMarcato),  { note }, 3.0, L3, R3);
                auto until = [&] (const std::vector<float>& l, const std::vector<float>& rr, double down)
                {
                    const double peak = loudest (l, rr, 0.0, 0.9, 0.01), all = (double) l.size() / kSampleRate - 0.05;
                    double last = 0.0;
                    for (double t = 0.0; t + 0.01 <= all; t += 0.0025) if (levelDb (l, rr, t, t + 0.01) > peak - down) last = t;
                    return last;
                };
                const double full = until (L, R, 12.0), gone = until (L, R, 40.0), bounce = until (L2, R2, 6.0), rung = until (L2, R2, 40.0);
                const double start = loudest (L3, R3, 0.0, 0.3, 0.03), after = levelDb (L3, R3, 0.5, 1.0), late = levelDb (L3, R3, 2.0, 2.9);
                std::printf ("  %-8s staccato: the bow stops after %3.0f ms, silence after %3.0f; spiccato: half as loud after %3.0f ms, silence after %4.0f; marcato %.1f dB over its held note\n",
                             r.name, 1000.0 * full, 1000.0 * gone, 1000.0 * bounce, 1000.0 * rung, start - after);
                stacc = stacc && full > 0.08 && full < 0.21 && gone < 0.33 && gone - full < 0.15;
                spicc = spicc && bounce > 0.06 && bounce < 0.2 && rung > (low ? 0.7 : 0.3) && rung < (low ? 1.5 : 0.8);
                marc  = marc && start - after > 3.5 && start - after < 7.5 && std::abs (late - after) < 1.5;
            }
            check (stacc, "Acoustic: a staccato is a tenth of a second of bow and a string that stops with it");
            check (spicc, "Acoustic: a spiccato bounces off the string and leaves it ringing");
            check (marc,  "Acoustic: a marcato starts hard and is then held as long as the key");
        }

        // c) A pluck is in tune: within 3 cents from E1 to C7, at every sample rate. (Read from how the
        //    phase of the fundamental moves between two moments of the ringing note.)
        {
            double worst = 0.0; bool ok = true;
            for (const double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (sr);
                auto p = shortly (0, kPizzicato); p.engineA.velocitySens = 0.0f;
                e->setParameters (p, true);
                NoteKey key = 1;
                for (int note = 28; note <= 96; note += 4)
                {
                    const int total = (int) (0.5 * sr);
                    std::vector<float> L ((size_t) total), R ((size_t) total);
                    e->noteOn (key, note, 0.5f);
                    for (int pos = 0; pos < total; pos += 64) e->render (L.data() + pos, R.data() + pos, std::min (64, total - pos));
                    e->noteOff (key++);
                    // (Two Hann windows, far enough from the start of the note. A low note's box rings along
                    // at a pitch of its own for the first tenths of a second, which is no fault of the string's;
                    // the highest note has gone down by 40 dB after one of them, so it is read before that.)
                    const bool low = note < 57, high = note > 92;
                    const double f = hzOf (note), begins = low ? 0.25 : high ? 0.05 : 0.1, apart = low ? 0.08 : high ? 0.03 : 0.06, window = low ? 0.15 : high ? 0.04 : 0.1;
                    auto phase = [&] (double from)
                    {
                        const int a = (int) (from * sr), n = (int) (window * sr);
                        std::complex<double> sum = 0.0;
                        for (int i = 0; i < n; ++i) sum += (double) (L[(size_t) (a + i)] + R[(size_t) (a + i)]) * (0.5 - 0.5 * std::cos (kTwoPi * i / (n - 1))) * std::polar (1.0, -(double) kTwoPi * f * (a + i) / sr);
                        return std::arg (sum);
                    };
                    double turn = phase (begins + apart) - phase (begins);
                    while (turn > 3.14159265358979) turn -= 2.0 * 3.14159265358979323846;
                    while (turn < -3.14159265358979) turn += 2.0 * 3.14159265358979323846;
                    worst = std::max (worst, std::abs (centsBetween (f + turn / (2.0 * 3.14159265358979323846 * apart), f)));
                }
                ok = ok && e->getRecoveryCount() == 0;
            }
            std::printf ("  plucked notes from E1 to C7 at 44.1 / 48 / 96 / 192 kHz: within %.2f cents\n", worst);
            check (ok && worst < 3.0, "Acoustic: a plucked note is in tune at every sample rate");
        }

        // d) Even along every instrument: its loudest 50 ms within 3 dB up and down over the range (a snap,
        //    which is half a noise, within 4), and the instruments as loud as each other. (No two strokes are
        //    alike: 1 dB of it is from one stroke to the next.)
        for (const int how : { kStaccato, kSpiccato, kMarcato, kPizzicato, kSnap })
        {
            double worst = 0.0, middle[4] = {};
            for (int i = 0; i < 4; ++i)
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (shortly (ranges[i].instrument, how), true);
                double lo = 1e9, hi = -1e9, sum = 0.0;
                NoteKey key = 1;
                for (int note = ranges[i].lowest; note <= ranges[i].highest; ++note)
                {
                    std::vector<float> L, R;
                    e->noteOn (key, note, 0.8f);
                    render (*e, 0.25, L, R);
                    e->noteOff (key++);
                    const double db = loudest (L, R, 0.0, 0.25, 0.05);
                    lo = std::min (lo, db); hi = std::max (hi, db); sum += db;
                    for (int wait = 0; wait < 60 && e->getNumActiveVoices() > 0; ++wait) { std::vector<float> l, r; render (*e, 0.05, l, r); }
                }
                worst = std::max (worst, hi - lo); middle[i] = sum / (ranges[i].highest - ranges[i].lowest + 1);
            }
            std::printf ("  %-15s every note of every instrument within %.1f dB up and down; around %.1f / %.1f / %.1f / %.1f dB\n", names[how], 0.5 * worst, middle[0], middle[1], middle[2], middle[3]);
            check (worst < (how == kSnap ? 8.0 : 6.0) && *std::max_element (middle, middle + 4) - *std::min_element (middle, middle + 4) < 2.0, std::string ("Acoustic: ") + names[how] + " is even along each instrument and from one to the next");
        }

        // e) Sixteen fast strokes on one pitch: down-bow and up-bow in turn, the up-bow softer, no two of
        //    them copies of each other, and none that sticks out.
        for (const int how : { kSpiccato, kStaccato, kPizzicato })
        {
            auto p = shortly (kViolins, how, false);
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            std::vector<float> L, R;
            const double apart = 0.125;
            int most = 0;
            for (int i = 0; i < 16; ++i)
            {
                e->noteOn ((NoteKey) (i + 1), 69, 0.8f);
                render (*e, 0.07, L, R);
                e->noteOff ((NoteKey) (i + 1));
                render (*e, apart - 0.07, L, R);
                most = std::max (most, e->getNumActiveVoices());
            }
            const size_t n = (size_t) (apart * kSampleRate);
            double level[16], alike = 0.0;
            for (int i = 0; i < 16; ++i) level[i] = levelDb (L, R, i * apart, (i + 1) * apart);
            for (int i = 0; i < 16; ++i)
                for (int j = i + 1; j < 16; ++j)
                {
                    double xy = 0.0, xx = 0.0, yy = 0.0;
                    for (size_t k = 0; k < n; ++k) { const double x = L[(size_t) i * n + k], y = L[(size_t) j * n + k]; xy += x * y; xx += x * x; yy += y * y; }
                    alike = std::max (alike, std::abs (xy) / std::sqrt (xx * yy + 1e-30));
                }
            double down = 0.0, up = 0.0;
            for (int i = 2; i < 16; ++i) ((i & 1) != 0 ? up : down) += level[i] / 7.0;
            const double lo = *std::min_element (level + 1, level + 16), hi = *std::max_element (level + 1, level + 16);
            std::printf ("  sixteen fast %s notes: levels within %.1f dB, every other one %+.1f dB, the two most alike %.0f %% the same, at most %d voices\n", names[how], hi - lo, up - down, 100.0 * alike, most);
            check (alike < 0.95 && hi - lo > 0.5 && hi - lo < 7.0 && most <= 4 && (how == kPizzicato || (up - down < -0.3 && up - down > -3.0)),
                   std::string ("Acoustic: a fast run of ") + names[how] + " on one note is played, not repeated");
        }

        // f) Velocity is force: 24 dB from the softest to the hardest with Velocity Sensitivity all the
        //    way up, and a hard stroke or pluck is a brighter one.
        {
            bool ok = true;
            for (const int how : { kStaccato, kSpiccato, kPizzicato })
            {
                double level[2], bright[2];
                for (int hard = 0; hard < 2; ++hard)
                {
                    auto p = shortly (kViolins, how); p.engineA.velocitySens = 1.0f;
                    auto e = std::make_unique<JousimiesEngine>();
                    e->prepare (kSampleRate); e->setParameters (p, true);
                    std::vector<float> L, R;
                    e->noteOn (1, 62, hard == 1 ? 1.0f : 0.25f);
                    render (*e, 0.8, L, R);
                    level[hard] = loudest (L, R, 0.0, 0.4, 0.05);
                    const auto lines = powerSpectrum (L, 0.0);
                    double low = 0.0, high = 0.0;
                    for (size_t i = 0; i < lines.size(); ++i) ((double) i * kSampleRate / 32768.0 < 1200.0 ? low : high) += lines[i];
                    bright[hard] = 10.0 * std::log10 (high / low);
                }
                std::printf ("  %-10s velocity 100 %% against 25 %%: %+.1f dB, everything over 1.2 kHz another %+.1f dB\n", names[how], level[1] - level[0], bright[1] - bright[0]);
                ok = ok && level[1] - level[0] > 14.0 && level[1] - level[0] < 26.0 && bright[1] - bright[0] > 2.0;
            }
            check (ok, "Acoustic: force is loudness and brightness");
        }

        // g) What the strings are made of is heard in a pluck: gut rings shortest, steel longest; and the
        //    snap is a click over the pluck, gone within a hundredth of a second.
        {
            double ring[3];
            for (int core = 0; core < 3; ++core)
            {
                auto p = shortly (kCellos, kPizzicato); p.layers.acStrings = core + 1;
                std::vector<float> L, R;
                play (p, { 48 }, 5.0, L, R);
                ring[core] = fallTime (L, R, 0.0, 5.0, 30.0);
            }
            std::vector<float> L[2], R[2];
            for (int snapped = 0; snapped < 2; ++snapped) play (shortly (kViolins, snapped == 1 ? kSnap : kPizzicato), { 62 }, 1.0, L[snapped], R[snapped]);
            auto peak = [] (const std::vector<float>& x, double from, double to) { float m = 1e-9f; for (size_t i = (size_t) (from * kSampleRate); i < (size_t) (to * kSampleRate); ++i) m = std::max (m, std::abs (x[i])); return 20.0 * std::log10 (m); };
            const double over = peak (L[1], 0.0, 0.03) - peak (L[0], 0.0, 0.03), later = levelDb (L[1], R[1], 0.05, 0.15) - levelDb (L[0], R[0], 0.05, 0.15);
            std::printf ("  a cello's C3 is 30 dB down after %.2f s on gut, %.2f on synthetic strings, %.2f on steel; the snap peaks %.1f dB over a pluck, 50 ms later it is %+.1f dB\n", ring[0], ring[1], ring[2], over, later);
            check (ring[0] < 0.8 * ring[1] && ring[2] > 1.3 * ring[1], "Acoustic: a plucked note rings as its strings say");
            check (over > 2.0 && over < 12.0 && std::abs (later) < 4.0, "Acoustic: the snap is a click at the start of a pluck");
        }

        // h) One plucked note slides, the other stays: per-note pitch holds for a string that only rings.
        //    And letting go of the key lays a finger on the string.
        {
            auto p = shortly (kCellos, kPizzicato); p.engineA.ampRelease = 0.08f;
            std::vector<float> L[2], R[2];
            for (int slides = 0; slides < 2; ++slides)
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                e->noteOn (1, 48, 0.7f); e->noteOn (2, 55, 0.7f);
                render (*e, 1.2, L[slides], R[slides], [&] (double t) { if (slides == 1) e->setNotePitchBend (2, (float) std::clamp ((t - 0.1) / 0.1, 0.0, 1.0) * 3.0f); });
            }
            const double still = 10.0 * std::log10 (power (L[1], 0.3, 0.8, hzOf (48)) / power (L[0], 0.3, 0.8, hzOf (48)));
            const double there = 10.0 * std::log10 (power (L[1], 0.3, 0.8, hzOf (58)) / power (L[1], 0.3, 0.8, hzOf (55)));
            std::vector<float> Lh, Rh, Ld, Rd;
            play (p, { 48 }, 1.0, Lh, Rh); play (p, { 48 }, 1.0, Ld, Rd, 0.2);
            const double damped = levelDb (Ld, Rd, 0.35, 0.5) - levelDb (Lh, Rh, 0.35, 0.5);
            std::printf ("  one of two plucked notes slides up a minor third: it is there (%.0f dB over where it was), the other moved by %.2f dB; a key let go damps the string by %.0f dB\n", there, still, -damped);
            check (std::abs (still) < 0.5 && there > 15.0, "Acoustic: one plucked note slides and the other does not move");
            check (damped < -20.0, "Acoustic: letting go of a plucked note damps it within its Release");

            // A violin's pluck is over so soon that nobody stops it, so a quick key does not cut it. On a
            // bass it does: there the key says how long a note is.
            auto cutBy = [&] (int instrument, int note, double from)      // how much is gone in the tenth of a second from there when the key was down for 60 ms
            {
                auto q = shortly (instrument, kPizzicato); q.engineA.ampRelease = 0.08f;
                std::vector<float> Lk, Rk, Lq, Rq;
                play (q, { note }, 0.5, Lk, Rk); play (q, { note }, 0.5, Lq, Rq, 0.06);
                return levelDb (Lk, Rk, from, from + 0.1) - levelDb (Lq, Rq, from, from + 0.1);
            };
            const double violin = cutBy (kViolins, 69, 0.1), bass = cutBy (kBasses, 33, 0.15);
            std::printf ("  a key of 60 ms takes %.1f dB off a violin's pluck and %.0f dB off a bass's\n", violin, bass);
            check (std::abs (violin) < 0.5 && bass > 10.0, "Acoustic: a quick key does not cut a violin's pluck, but it does stop a bass");
        }

        // i) Nothing clicks, piles up or gets stuck: the same key again and again, more notes than there
        //    are voices, keys that are down for no time at all, the articulation changed under held notes,
        //    the engine switched off while strings ring, and everything stopped.
        {
            bool ok = true;
            for (const int how : { kStaccato, kSpiccato, kMarcato, kPizzicato, kSnap })
            {
                auto p = shortly (0, how, false);
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L, R;
                for (int i = 0; i < 24; ++i) { e->noteOn (7, 60 + (i % 3), 0.7f); render (*e, 0.03 + 0.01 * (i % 4), L, R); }       // one key, played again while it sounds
                e->noteOff (7);
                for (int i = 0; i < 48; ++i) { e->noteOn ((NoteKey) (100 + i), 30 + i, 0.7f); render (*e, 0.012, L, R); }            // more notes than voices
                for (int i = 0; i < 48; ++i) e->noteOff ((NoteKey) (100 + i));
                for (int i = 0; i < 8; ++i) { e->noteOn ((NoteKey) (200 + i), 50 + 3 * i, 0.7f); e->noteOff ((NoteKey) (200 + i)); render (*e, 0.05, L, R); }   // no time at all
                const double tapped = levelDb (L, R, (double) L.size() / kSampleRate - 0.3, (double) L.size() / kSampleRate);
                for (int i = 0; i < 4; ++i) e->noteOn ((NoteKey) (300 + i), 48 + 5 * i, 0.7f);
                for (int next = 0; next < 6; ++next) { p.layers.acArticulation = next; e->setParameters (p); render (*e, 0.1, L, R); }
                p.layers.stringEngine = 0; e->setParameters (p); render (*e, 0.2, L, R);
                p.layers.stringEngine = 1; p.layers.acArticulation = how; e->setParameters (p); render (*e, 0.2, L, R);
                for (int i = 0; i < 4; ++i) e->noteOff ((NoteKey) (300 + i));
                render (*e, 4.0, L, R);
                const bool quiet = e->getNumActiveVoices() == 0 && levelDb (L, R, (double) L.size() / kSampleRate - 0.2, (double) L.size() / kSampleRate) < -150.0;
                bool finite = true; float top = 0.0f;
                for (size_t i = 0; i < L.size(); ++i) { finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]); top = std::max ({ top, std::abs (L[i]), std::abs (R[i]) }); }
                if (! (finite && quiet && e->getRecoveryCount() == 0 && tapped > -60.0 && top <= 1.0f)) { ok = false; std::printf ("  !! %s: finite %d, quiet %d (%d voices), recoveries %d, taps %.1f dB\n", names[how], finite, quiet, e->getNumActiveVoices(), e->getRecoveryCount(), tapped); }
            }
            check (ok, "Acoustic: short notes survive repeated keys, stolen voices, empty keys and switches in mid note");
        }

        // j) Under the short notes the string machine (Machine) keeps to the key, as it always did.
        {
            auto p = shortly (kViolins, kStaccato); p.layers.acMachine = 1.0f; p.engineA.ampAttack = 0.02f;
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            std::vector<float> L, R;
            e->noteOn (1, 69, 0.8f);
            render (*e, 1.5, L, R);
            const double held = levelDb (L, R, 1.0, 1.4); const int voices = e->getNumActiveVoices();
            e->noteOff (1);
            render (*e, 2.0, L, R);
            check (held > -45.0 && voices == 1 && e->getNumActiveVoices() == 0, "Acoustic: a string machine under short strokes holds as long as the key");
        }

        // k) What it costs: a chord that is struck again four times a second takes about a third more than the
        //    same chord held (every player has a string of their own that has to be kept ringing).
        {
            const auto fourTimesASecond = [] (JousimiesEngine& e, int block) { if (block % 24 == 0) eightKeys (e, 0); };
            const auto good = [] (const std::vector<double>& c) { return c[1] < 1.8 * c[0] && c[2] < 1.8 * c[0]; };
            const auto loads = costs ({ shortly (0, 0, false), shortly (0, kSpiccato, false), shortly (0, kPizzicato, false) }, 3.0, fourTimesASecond, good);
            const double sustained = loads[0], strokes = loads[1], plucks = loads[2];
            std::printf ("  a chord of 8 notes four times a second: sustained %.2f %%, spiccato %.2f %%, plucked %.2f %% of one core\n", sustained, strokes, plucks);
            check (good (loads), "Acoustic: a fast chord of short notes costs less than twice a held one");
        }
    }

    // =========================================================================
    // 27. The Acoustic engine: tremolo, harmonics, the wood of the bow, and the ornaments.
    // =========================================================================
    if (section ("27", "The Acoustic engine: tremolo, harmonics, col legno and the ornaments"))
    {
        using How = AcousticArticulation; using Frill = AcousticFrill;
        const int kViolas = (int) AcousticInstrument::violas;
        // A patch that plays every note like this, with this ornament.
        auto fancy = [&] (int instrument, How how, Frill frill = Frill::none, float amount = 0.5f, bool alone = true)
        {
            auto p = alone ? steady (instrument) : bowed (instrument);
            p.layers.acArticulation = (int) how; p.layers.acFrill = (int) frill; p.layers.acFrillAmount = amount;
            return p;
        };
        // One note, and once per control block (a third of a millisecond) where every player's finger is, in semitones from it.
        struct Fingers { std::vector<double> at; std::vector<float> off[AcousticNote::kMaxPlayers]; };
        auto follow = [&] (const EngineParameters& p, int note, double held, double seconds, std::vector<float>& L, std::vector<float>& R, double* silentAt = nullptr)
        {
            Fingers f;
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            e->noteOn (1, note, 0.8f);
            bool down = true; double silent = -1.0;
            render (*e, seconds, L, R, [&] (double t)
            {
                if (down && t >= held) { e->noteOff (1); down = false; }
                if (const auto* v = e->getVoiceForKey (1))
                {
                    f.at.push_back (t);
                    for (int i = 0; i < AcousticNote::kMaxPlayers; ++i) f.off[i].push_back (v->getPlayers().fingerOff (i));
                }
                else if (silent < 0.0 && t > 0.01) silent = t;
            });
            if (silentAt != nullptr) *silentAt = silent;
            return f;
        };
        auto offAt = [] (const Fingers& f, int player, double t)
        {
            size_t k = 0;
            while (k + 1 < f.at.size() && f.at[k + 1] <= t) ++k;
            return (double) f.off[player][k];
        };

        // a) Tremolo. Every player's bow goes to and fro 9 to 15 times a second, each at a speed of its
        //    own and never in step; every turn is a dip (deep where the string is soon still, shallow where
        //    string and box ring across it: 4 to 12 dB); the note is as loud as a held one.
        {
            bool speeds = true, apart = true, dips = true, loud = true;
            for (const auto& [name, instrument, note] : { std::tuple { "basses", kBasses, 38 }, std::tuple { "cellos", kCellos, 50 }, std::tuple { "violas", kViolas, 62 }, std::tuple { "violins", kViolins, 76 } })
            {
                std::vector<float> L, R; std::vector<Turn> turns;
                auto p = fancy (instrument, How::tremolo, Frill::none, 0.5f, false); p.layers.acVibrato = 0.0f;
                playBowed (p, note, 6.0, L, R, turns);
                double rate[4] = {}; int together = 0;
                for (const auto& t : turns) if (t.at >= 1.0) rate[t.player] += 1.0 / 5.0;
                for (size_t k = 1; k < turns.size(); ++k) if (turns[k].player != turns[k - 1].player && turns[k].at - turns[k - 1].at < 0.004) ++together;
                double sorted[4]; std::copy (rate, rate + 4, sorted); std::sort (sorted, sorted + 4);
                for (int i = 0; i < 4; ++i) speeds = speeds && rate[i] > 9.0 && rate[i] < 14.5;
                apart = apart && sorted[3] - sorted[0] > 0.3 && (double) together / (double) turns.size() < 0.25;

                // (one player: how far the tone goes down between two strokes, read in windows of two waves)
                std::vector<float> L1, R1, L0, R0;
                auto one = fancy (instrument, How::tremolo); one.layers.acMovement = 0.5f;
                play (one, { note + 12 }, 5.0, L1, R1); play (fancy (instrument, How::sustain), { note + 12 }, 5.0, L0, R0);
                const double window = 2.0 / hzOf (note + 12), step = 0.002;
                std::vector<double> level;
                for (double t = 0.5; t + window < 5.0; t += step) level.push_back (levelDb (L1, R1, t, t + window));
                double sum = 0.0; int count = 0;
                const int reach = 14;                                       // (28 ms: two strokes are never closer)
                for (int k = reach; k + reach < (int) level.size(); ++k)
                {
                    if (*std::min_element (level.begin() + k - reach, level.begin() + k + reach + 1) != level[(size_t) k]) continue;
                    sum += *std::max_element (level.begin() + std::max (0, k - 45), level.begin() + k) - level[(size_t) k]; ++count;
                }
                const double dip = sum / std::max (1, count), against = levelDb (L1, R1, 0.5, 4.9) - levelDb (L0, R0, 0.5, 4.9);
                dips = dips && dip > 3.0 && dip < 13.0; loud = loud && std::abs (against) < 2.0;
                std::printf ("  tremolo, %-8s %.1f / %.1f / %.1f / %.1f strokes a second, one in %.0f turns next to another player's; dips of %.1f dB; %+.1f dB against a held note\n",
                             name, rate[0], rate[1], rate[2], rate[3], (double) turns.size() / std::max (1, together), dip, against);
            }
            check (speeds && apart, "Acoustic: in a tremolo every player bows at a speed of their own, never in step");
            check (dips && loud, "Acoustic: every turn of the bow in a tremolo is a dip, and the note is as loud as a held one");
        }

        // b) Harmonics: a flute of a tone (the second overtone well under the first, the third further),
        //    some 18 dB over the air of the bow, 80 ms to speak, as loud as a held note.
        {
            bool flute = true, air = true, slow = true, loud = true;
            for (const auto& [name, instrument, note] : { std::tuple { "basses", kBasses, 45 }, std::tuple { "cellos", kCellos, 57 }, std::tuple { "violas", kViolas, 69 }, std::tuple { "violins", kViolins, 81 }, std::tuple { "by key", 0, 72 } })
            {
                std::vector<float> L, R, L0, R0;
                auto p = fancy (instrument, How::harmonics);
                play (p, { note }, 3.0, L, R); play (fancy (instrument, How::sustain), { note }, 3.0, L0, R0);
                const double one = power (L, 1.0, 1.0, hzOf (note)), two = 10.0 * std::log10 (power (L, 1.0, 1.0, 2.0 * hzOf (note)) / one), three = 10.0 * std::log10 (power (L, 1.0, 1.0, 3.0 * hzOf (note)) / one);
                p.layers.acRosin = 0.5f;
                const double under = noiseOf (p, note), against = levelDb (L, R, 0.5, 2.9) - levelDb (L0, R0, 0.5, 2.9), full = levelDb (L, R, 0.5, 1.5);
                double speaks = 0.0;
                while (speaks < 0.5 && levelDb (L, R, speaks, speaks + 0.01) < full - 3.0) speaks += 0.0025;
                flute = flute && two < -5.0 && two > -22.0 && three < -11.0; air = air && under > -26.0 && under < -13.0; slow = slow && speaks > 0.03 && speaks < 0.12; loud = loud && std::abs (against) < 3.0;
                std::printf ("  harmonics, %-8s overtones 2 and 3 at %.1f and %.1f dB, the bow's air at %.1f; 3 dB short after %.0f ms; %+.1f dB against a held note\n", name, two, three, under, 1000.0 * speaks, against);
            }
            check (flute && air, "Acoustic: a harmonic is a flute of a tone in the air of the bow");
            check (slow && loud, "Acoustic: a harmonic takes its time to speak and is then as loud as a held note");
        }

        // c) Col legno: the wood strikes and the string sings. What is heard of the string just after the
        //    stroke is hardly under the stroke itself, and it is 30 dB down after about a third of a second on
        //    every instrument. (How much of it is a note: section 28.)
        {
            bool ok = true, ends = true;
            for (const auto& [name, instrument, note] : { std::tuple { "basses", kBasses, 40 }, std::tuple { "cellos", kCellos, 50 }, std::tuple { "violas", kViolas, 62 }, std::tuple { "violins", kViolins, 74 } })
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (fancy (instrument, How::colLegno), true);
                std::vector<float> L, R;
                e->noteOn (1, note, 0.8f);
                render (*e, 2.5, L, R);
                ends = ends && e->getNumActiveVoices() == 0;
                auto peak = [&] (double from, double to) { float m = 1e-9f; for (size_t i = (size_t) (from * kSampleRate); i < (size_t) (to * kSampleRate); ++i) m = std::max (m, std::abs (L[i])); return 20.0 * std::log10 (m); };
                const double strikes = peak (0.0, 0.02), sings = peak (0.022, 0.045);
                double last = 0.0;
                for (double t = 0.0; t < 2.4; t += 0.005) if (peak (t, t + 0.005) > strikes - 30.0) last = t;
                std::printf ("  col legno, %-8s the string %.1f dB under the stroke, 30 dB down after %.0f ms\n", name, strikes - sings, 1000.0 * last);
                ok = ok && strikes - sings < 8.0 && last > 0.2 && last < 0.5;
            }
            check (ok && ends, "Acoustic: the wood of the bow strikes, the string sings, and the note is over");
        }

        // d) Scoops, slides and grace notes: how far off the note the finger starts, when it has arrived,
        //    that the players do not move as one, and that the note is then the note.
        {
            bool from = true, there = true, own = true, tuned = true;
            struct Case { Frill frill; const char* name; float amount; double off, early, late; };       // off: semitones at the start; early, late: when it is there (s)
            for (const auto& c : { Case { Frill::scoop, "scoop", 0.0f, -0.30, 0.035, 0.09 },       Case { Frill::scoop, "scoop", 1.0f, -0.80, 0.075, 0.18 },
                                   Case { Frill::slideUp, "slide up", 0.0f, -2.0, 0.10, 0.23 },    Case { Frill::slideUp, "slide up", 1.0f, -5.0, 0.20, 0.42 },
                                   Case { Frill::graceBelow, "grace below", 0.0f, -2.0, 0.05, 0.11 }, Case { Frill::graceAbove, "grace above", 1.0f, 2.0, 0.07, 0.15 } })
            {
                std::vector<float> L, R;
                const auto f = follow (fancy (kViolins, How::sustain, c.frill, c.amount, false), 76, 1.0, 1.4, L, R);
                double first = 1e9, last = 0.0;
                for (int i = 0; i < 4; ++i)
                {
                    const double start = offAt (f, i, 0.001), tolerance = c.frill == Frill::scoop ? 0.22 * std::abs (c.off) : 0.02;
                    from = from && std::abs (start - c.off) < tolerance + 0.01;
                    double arrived = 0.0;
                    for (size_t k = 0; k < f.at.size(); ++k) if (std::abs (f.off[i][k]) > 0.1 * std::abs (c.off)) arrived = f.at[k];
                    first = std::min (first, arrived); last = std::max (last, arrived);
                    there = there && offAt (f, i, 0.6) == 0.0;
                }
                there = there && first > c.early && last < c.late; own = own && last - first > 0.004;
                // (and what is heard: one player's pitch half a second later)
                std::vector<float> L1, R1;
                play (fancy (kViolins, How::sustain, c.frill, c.amount), { 76 }, 1.4, L1, R1);
                const double cents = centsBetween (estimateFrequency (lowpassed (L1, 900.0), (size_t) (0.5 * kSampleRate), (size_t) (1.3 * kSampleRate)), hzOf (76));
                tuned = tuned && std::abs (cents) < 1.0;
                std::printf ("  %-12s at %3.0f %%: from %+.2f semitones, the four players there after %.0f to %.0f ms, then %.2f cents off\n", c.name, 100.0 * c.amount, offAt (f, 0, 0.001), 1000.0 * first, 1000.0 * last, cents);
            }
            check (from && there, "Acoustic: scoops, slides and grace notes start where they should and arrive in time");
            check (own, "Acoustic: every player has their own way with an ornament");
            check (tuned, "Acoustic: a note with an ornament ends up in tune");
        }

        // e) Trills: the note first, then to its neighbour and back 6 to 8 times a second; let go, the
        //    note itself rings out. Read from the fingers, and from the sound: both notes are in it.
        {
            bool rate = true, starts = true, both = true;
            for (const auto frill : { Frill::trillHalf, Frill::trillWhole })
                for (const float amount : { 0.0f, 1.0f })
                {
                    const double step = frill == Frill::trillHalf ? 1.0 : 2.0;
                    std::vector<float> L, R;
                    const auto f = follow (fancy (kViolins, How::sustain, frill, amount, false), 76, 3.0, 3.4, L, R);
                    double speed[4] = {};
                    for (int i = 0; i < 4; ++i)
                    {
                        starts = starts && std::abs (offAt (f, i, 0.08)) < 0.01 && offAt (f, i, 3.1) < 0.01;
                        double begin = -1.0, end = -1.0; int ups = -1;
                        for (size_t k = 1; k < f.at.size(); ++k)
                            if (f.at[k] > 0.6 && f.at[k] < 3.0 && f.off[i][k - 1] < 0.5 * step && f.off[i][k] >= 0.5 * step) { if (begin < 0.0) begin = f.at[k]; end = f.at[k]; ++ups; }
                        speed[i] = ups / (end - begin);
                        rate = rate && speed[i] > 5.4 && speed[i] < 8.7;
                    }
                    const double lower = 10.0 * std::log10 (power (L, 1.0, 1.0, hzOf (76), 8)), upper = 10.0 * std::log10 (power (L, 1.0, 1.0, hzOf (76 + (int) step), 8)), beyond = 10.0 * std::log10 (power (L, 1.0, 1.0, hzOf (76 + (int) step + 3), 8));
                    both = both && std::abs (lower - upper) < 9.0 && beyond < std::min (lower, upper) - 10.0;
                    std::printf ("  a trill of %.0f, at %3.0f %%: %.1f / %.1f / %.1f / %.1f a second; the upper note %+.1f dB against the lower\n", step, 100.0 * amount, speed[0], speed[1], speed[2], speed[3], upper - lower);
                }
            check (starts && rate, "Acoustic: a trill starts on its note, goes 6 to 8 times a second, and ends when the key does");
            check (both, "Acoustic: both notes of a trill are heard");
        }

        // f) A fall: held, the note is just the note. Let go, it slides down by 2 to 7 semitones in 0.2 to
        //    0.4 s and is gone, however short or long Release is. A plucked string can fall too.
        {
            bool stays = true, falls = true, gone = true, heard = true;
            for (const float release : { 0.01f, 6.0f })
                for (const float amount : { 0.0f, 1.0f })
                {
                    auto p = fancy (kViolins, How::sustain, Frill::fall, amount, false); p.engineA.ampRelease = release;
                    std::vector<float> L, R; double silent = 0.0;
                    const auto f = follow (p, 76, 0.8, 2.5, L, R, &silent);
                    const double wanted = 2.0 + 5.0 * amount, held = levelDb (L, R, 0.5, 0.8);
                    double least = 0.0;
                    for (int i = 0; i < 4; ++i) { stays = stays && offAt (f, i, 0.7) == 0.0; least = std::min (least, (double) *std::min_element (f.off[i].begin(), f.off[i].end())); falls = falls && *std::min_element (f.off[i].begin(), f.off[i].end()) < -0.78 * wanted; }
                    falls = falls && least > -1.25 * wanted;
                    gone  = gone && silent > 0.8 + 0.15 + 0.15 * amount && silent < 0.8 + 0.4 + 0.3 * amount;
                    heard = heard && levelDb (L, R, 0.88, 0.94) > held - 9.0;
                    std::printf ("  a fall at %3.0f %% with Release at %.2f s: down %.1f semitones, %.1f dB after 0.1 s, silent after %.2f s\n", 100.0 * amount, release, -least, levelDb (L, R, 0.88, 0.94) - held, silent - 0.8);
                }
            std::vector<float> L, R;
            const auto f = follow (fancy (kCellos, How::pizzicato, Frill::fall, 1.0f), 48, 0.15, 1.5, L, R);
            check (stays && falls && offAt (f, 0, 0.55) < -4.0, "Acoustic: a fall begins when the key is let go and drops as far as it says");
            check (gone && heard, "Acoustic: a falling note is heard on its way down and then gone, whatever Release says");
        }

        // g) A swell comes from 18 dB down in 0.8 to 3 s; a fortepiano is loud for a moment, drops by
        //    some 10 dB and grows back. The tone opens as the note grows.
        {
            bool grows = true, drops = true, opens = true;
            std::vector<float> L0, R0;
            play (fancy (kCellos, How::sustain), { 57 }, 5.0, L0, R0);
            auto top = [&] (const std::vector<float>& x, double from) { const auto lines = powerSpectrum (x, from); double low = 0.0, high = 0.0; for (size_t i = 0; i < lines.size(); ++i) ((double) i * kSampleRate / 32768.0 < 900.0 ? low : high) += lines[i]; return 10.0 * std::log10 (high / low); };
            for (const float amount : { 0.0f, 0.5f, 1.0f })
            {
                const double lasts = 0.8 + 2.2 * amount;
                std::vector<float> L, R, L2, R2;
                play (fancy (kCellos, How::sustain, Frill::swell, amount), { 57 }, 5.0, L, R);
                play (fancy (kCellos, How::sustain, Frill::fortepiano, amount), { 57 }, 5.0, L2, R2);
                auto against = [&] (const std::vector<float>& l, const std::vector<float>& r, double t) { return levelDb (l, r, t, t + 0.05) - levelDb (L0, R0, t + 0.5, t + 0.55); };
                const double start = against (L, R, 0.04), half = against (L, R, 0.5 * lasts), full = against (L, R, lasts + 0.05);
                const double hit = against (L2, R2, 0.05), drop = against (L2, R2, 0.22), back = against (L2, R2, lasts + 0.4);
                grows = grows && start < -14.0 && half < -4.0 && half > -11.0 && std::abs (full) < 1.0;
                drops = drops && hit > 1.0 && hit - drop > 7.0 && drop < -3.0 && drop > -16.0 && std::abs (back) < 3.0;
                if (amount > 0.0f) opens = opens && top (L, 0.1) < top (L0, 0.6) - 3.0 && std::abs (top (L, lasts + 0.1) - top (L0, lasts + 0.6)) < 1.0;
                std::printf ("  at %3.0f %%: a swell from %.1f dB, %.1f half way, %+.1f after %.1f s; a fortepiano hits at %+.1f dB, drops to %.1f, is back at %+.1f after %.1f s\n", 100.0 * amount, start, half, full, lasts, hit, drop, back, lasts + 0.4);
            }
            check (grows, "Acoustic: a swell grows from 18 dB down to the whole note");
            check (drops, "Acoustic: a fortepiano starts hard, drops at once and grows back");
            check (opens, "Acoustic: a note that grows opens in tone as well");
        }

        // h) A slide asked for from outside (a bend of one note) is a finger slide: the bow goes on, no new
        //    start is heard, the players get there one after the other, and the other note stays.
        {
            auto p = steady (kViolins); p.layers.acRosin = 0.5f; p.layers.acMovement = 0.5f;
            std::vector<float> L[2], R[2];
            for (int slides = 0; slides < 2; ++slides)
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                e->noteOn (1, 74, 0.7f);
                render (*e, 2.0, L[slides], R[slides], [&] (double t) { if (slides == 1) e->setNotePitchBend (1, (float) std::clamp ((t - 1.0) / 0.12, 0.0, 1.0) * 4.0f); });
            }
            double least = 1e9, hiss = -1e9;
            const auto tone = lowpassed (L[1], 3500.0), before = lowpassed (L[0], 3500.0);
            auto noise = [&] (int which, double t) { double s = 0.0; for (int i = (int) (t * kSampleRate); i < (int) ((t + 0.02) * kSampleRate); ++i) { const double d = L[which][(size_t) i] - (which == 1 ? tone : before)[(size_t) i]; s += d * d; } return 10.0 * std::log10 (s + 1e-20); };
            for (double t = 1.0; t < 1.3; t += 0.01) { least = std::min (least, levelDb (L[1], R[1], t, t + 0.03) - levelDb (L[0], R[0], 0.7, 1.0)); hiss = std::max (hiss, noise (1, t) - noise (0, t)); }
            const double cents = centsBetween (estimateFrequency (lowpassed (L[1], 900.0), (size_t) (1.4 * kSampleRate), (size_t) (1.95 * kSampleRate)), hzOf (78));
            std::printf ("  a held note bent up four semitones: never more than %.1f dB softer on the way, everything over 3.5 kHz %.1f dB up at the most, then %.2f cents off\n", -least, hiss, cents);
            check (least > -4.0 && hiss < 8.0 && std::abs (cents) < 1.0, "Acoustic: a pitch slide of one note is a finger slide, with no new start of the bow");
        }

        // i) Every way of playing with every ornament: it sounds, stays a number and in bounds, and is over
        //    within two and a half seconds of the last key.
        {
            bool sounds = true, clean = true, ends = true;
            for (int how = 0; how < (int) How::count; ++how)
                for (int frill = 0; frill < (int) Frill::count; ++frill)
                {
                    auto p = bowed (0); p.layers.acArticulation = how; p.layers.acFrill = frill; p.layers.acFrillAmount = (float) ((how + frill) % 3) * 0.5f;
                    p.layers.acStrings = (how + frill) % 4; p.layers.acPlayers = 1 + (how * 3 + frill) % 5; p.layers.acSolo = (how + frill) % 2 == 0 ? 1.0f : 0.0f; p.layers.acMachine = frill % 3 == 2 ? 0.5f : 0.0f;
                    auto e = std::make_unique<JousimiesEngine>();
                    e->prepare (kSampleRate); e->setParameters (p, true);
                    std::vector<float> L, R;
                    for (int i = 0; i < 4; ++i) e->noteOn ((NoteKey) (i + 1), 36 + 13 * i, 0.8f);
                    render (*e, 0.6, L, R);
                    e->noteOn (2, 49, 0.6f);                                            // the same key again while it sounds
                    render (*e, 0.1, L, R);
                    for (int i = 0; i < 4; ++i) e->noteOff ((NoteKey) (i + 1));
                    render (*e, 0.1, L, R);
                    e->noteOn (9, 60, 0.7f); e->noteOff (9);                            // a key that was hardly down
                    render (*e, 2.4, L, R);
                    float top = 0.0f; bool finite = true;
                    for (size_t i = 0; i < L.size(); ++i) { finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]); top = std::max ({ top, std::abs (L[i]), std::abs (R[i]) }); }
                    const double level = levelDb (L, R, 0.0, 0.6), after = levelDb (L, R, (double) L.size() / kSampleRate - 0.2, (double) L.size() / kSampleRate);
                    const bool ok = finite && top <= 1.0f && e->getRecoveryCount() == 0, over = e->getNumActiveVoices() == 0 && after < -90.0;
                    if (! (ok && over && level > -45.0)) std::printf ("  !! %s with %s: level %.1f dB, top %.2f, %d voices left, %.0f dB at the end\n", kAcousticArticulationNames[how], kAcousticFrillNames[frill], level, top, e->getNumActiveVoices(), after);
                    sounds = sounds && level > -45.0; clean = clean && ok; ends = ends && over;
                }
            check (sounds, "Acoustic: every way of playing sounds with every ornament");
            check (clean && ends, "Acoustic: and all of them stay clean and come to an end");
        }

        // j) Very many notes at once: a chord that has faded by 12 dB under the next ones makes do with two
        //    players a note, without a step in its level. With few notes everybody plays to the end.
        {
            bool thins = false, stays = true; double step = 0.0;
            for (const int chord : { 3, 14 })
            {
                auto p = bowed (0); p.engineA.ampRelease = 4.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L, R;
                for (int i = 0; i < chord; ++i) e->noteOn ((NoteKey) (i + 1), 40 + 3 * i, 0.7f);
                render (*e, 0.5, L, R);
                for (int i = 0; i < chord; ++i) e->noteOff ((NoteKey) (i + 1));
                int fewest = 99;
                render (*e, 2.0, L, R, [&] (double) { if (const auto* v = e->getVoiceForKey (2)) fewest = std::min (fewest, v->getPlayers().playersNow()); });
                if (chord == 3) stays = fewest == 4; else thins = fewest == 2;
                // (level from one tenth of a second to the next: a release that falls evenly)
                double worst = 0.0;
                for (double t = 0.6; t < 2.3; t += 0.1) worst = std::max (worst, std::abs ((levelDb (L, R, t + 0.1, t + 0.2) - levelDb (L, R, t, t + 0.1)) + 1.75));
                if (chord == 14) step = worst;
            }
            std::printf ("  fourteen notes ring out: two players a note once they have faded; the level is never more than %.1f dB off an even fall\n", step);
            check (thins && stays, "Acoustic: faded notes make do with two players when very many sound, and only then");
            check (step < 2.5, "Acoustic: and nobody hears them leave");
        }

        // k) What it costs, against held notes in the same run.
        {
            const auto good = [] (const std::vector<double>& c) { return c[1] < 1.7 * c[0] && *std::max_element (c.begin() + 2, c.end()) < 1.3 * c[0]; };
            const auto loads = costs ({ fancy (0, How::sustain, Frill::none, 0.5f, false), fancy (0, How::tremolo, Frill::none, 0.5f, false), fancy (0, How::harmonics, Frill::none, 0.5f, false),
                                        fancy (0, How::sustain, Frill::trillHalf, 0.5f, false), fancy (0, How::sustain, Frill::swell, 0.5f, false) }, 1.5, eightKeys, good);
            std::printf ("  eight notes: held %.2f %%, tremolo %.2f %%, harmonics %.2f %%, trills %.2f %%, swells %.2f %% of one core\n", loads[0], loads[1], loads[2], loads[3], loads[4]);
            check (good (loads), "Acoustic: ornaments cost hardly more than a held note, a tremolo less than three quarters more");
        }
    }

    // =========================================================================
    // 28. The short strokes as notes: how much of one is a tone, how soon it speaks, and the two controls
    //     that are theirs, Length and Knock.
    // =========================================================================
    if (section ("28", "The Acoustic engine: short strokes as notes, Length and Knock"))
    {
        using How = AcousticArticulation;
        const int kViolas = (int) AcousticInstrument::violas;
        struct Player { const char* name; int instrument, note; };
        const Player low4[4]  = { { "basses", kBasses, 40 }, { "cellos", kCellos, 50 }, { "violas", kViolas, 62 }, { "violins", kViolins, 74 } };
        const char* const names[] = { "sustain", "staccato", "spiccato", "marcato", "pizzicato", "snap pizzicato", "tremolo", "harmonics", "col legno" };
        // One note of one player as a preset has them, struck at 50 ms.
        auto strike = [&] (int instrument, How how, int note, const std::function<void (EngineParameters&)>& change, double seconds, std::vector<float>& L, std::vector<float>& R, int players = 1)
        {
            auto p = bowed (instrument);
            p.layers.acArticulation = (int) how; p.layers.acPlayers = players;
            if (change) change (p);
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            L.clear(); R.clear();
            render (*e, 0.05, L, R);
            e->noteOn (1, note, 0.8f);
            render (*e, seconds, L, R);
        };
        // Where a sound has come within `under` dB of its loudest (over one wave, at least 3 ms).
        auto comesWithin = [&] (const std::vector<float>& L, const std::vector<float>& R, double under, double hz)
        {
            const double window = std::max (0.003, 1.0 / hz);
            double top = -200.0;
            for (double t = 0.05; t < 0.45; t += 0.0005) top = std::max (top, levelDb (L, R, t, t + window));
            double t = 0.05 - window;
            while (t < 0.45 && levelDb (L, R, t, t + window) < top - under) t += 0.0005;
            return t + 0.5 * window - 0.05;
        };
        // How far a tone of this pitch stands over everything else between two times, in dB: what the sound
        // has in common with itself one wave later is tone.
        auto toneOver = [] (const std::vector<float>& x, double from, double to, double hz)
        {
            const double wave = kSampleRate / hz;
            const int whole = (int) wave; const double f = wave - whole;
            const double w[4] = { -f * (f - 1.0) * (f - 2.0) / 6.0, (f + 1.0) * (f - 1.0) * (f - 2.0) / 2.0, -(f + 1.0) * f * (f - 2.0) / 2.0, (f + 1.0) * f * (f - 1.0) / 6.0 };
            double xy = 0.0, xx = 0.0, yy = 0.0;
            for (size_t i = (size_t) (from * kSampleRate); i < (size_t) (to * kSampleRate) && i + (size_t) whole + 2 < x.size(); ++i)
            {
                double later = 0.0;
                for (int k = 0; k < 4; ++k) later += w[k] * x[i + (size_t) (whole + k - 1)];
                xy += x[i] * later; xx += (double) x[i] * x[i]; yy += later * later;
            }
            const double alike = std::clamp (xy / std::sqrt (xx * yy + 1e-30), 1e-3, 1.0 - 1e-6);
            return 10.0 * std::log10 (alike / (1.0 - alike));
        };

        // a) A short stroke is a note and not a noise, in its first twentieth of a second as after it.
        //    (The middle of six strokes: a scratch is a matter of luck.)
        for (const auto how : { How::staccato, How::spiccato, How::pizzicato, How::colLegno })
        {
            bool sings = true;
            std::printf ("  %-10s tone over noise, first 50 ms / after:", names[(int) how]);
            for (const auto& i : low4)
            {
                std::vector<double> early, late;
                auto p = bowed (i.instrument); p.layers.acArticulation = (int) how; p.layers.acPlayers = 1;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                for (int go = 0; go < 6; ++go)
                {
                    std::vector<float> L, R;
                    e->noteOn ((NoteKey) (go + 1), i.note, 0.8f);
                    render (*e, 0.4, L, R);
                    e->noteOff ((NoteKey) (go + 1));
                    std::vector<float> rest, rest2;
                    render (*e, 1.6, rest, rest2);
                    size_t starts = 0; float top = 0.0f;
                    for (float v : L) top = std::max (top, std::abs (v));
                    while (starts < L.size() && std::abs (L[starts]) < 0.03f * top) ++starts;
                    const double at = (double) starts / kSampleRate;
                    early.push_back (toneOver (L, at, at + 0.05, hzOf (i.note)));
                    late.push_back  (toneOver (L, at + 0.05, at + 0.12, hzOf (i.note)));
                }
                std::sort (early.begin(), early.end()); std::sort (late.begin(), late.end());
                const double first = 0.5 * (early[2] + early[3]), then = 0.5 * (late[2] + late[3]);
                std::printf (" %s %.1f / %.1f dB%s", i.name, first, then, i.instrument == kViolins ? "\n" : ",");
                sings = sings && first > 2.0 && then > 6.0;
            }
            check (sings, std::string ("Acoustic: a ") + names[(int) how] + " is a note, not a noise");
        }

        // b) It speaks at once: a section of four is within 10 dB of its loudest a fiftieth of a second after the key.
        {
            bool soon = true;
            for (const auto how : { How::staccato, How::spiccato, How::marcato, How::pizzicato, How::snapPizzicato, How::colLegno })
            {
                std::printf ("  %-15s speaks after", names[(int) how]);
                for (const auto& i : low4)
                {
                    std::vector<float> L, R;
                    strike (i.instrument, how, i.note, {}, 0.5, L, R, 4);
                    const double after = comesWithin (L, R, 10.0, hzOf (i.note));
                    std::printf (" %.0f", 1000.0 * after);
                    soon = soon && after < 0.03;
                }
                std::printf (" ms on basses, cellos, violas, violins\n");
            }
            check (soon, "Acoustic: every short stroke speaks at once");
        }

        // c) Length: how long a stroke and what it leaves ringing last, over a range of 8 to 1 and more for what
        //    rings by itself, less for a bow, which has to have time for a wave; and the note stays as loud.
        {
            bool lasts = true, level = true;
            for (const auto how : { How::staccato, How::spiccato, How::pizzicato, How::snapPizzicato, How::colLegno })
            {
                double down[3], loud[3];
                for (int k = 0; k < 3; ++k)
                {
                    std::vector<float> L, R;
                    strike (kCellos, how, 50, [&] (EngineParameters& p) { p.layers.acLength = 0.5f * (float) k; }, 6.0, L, R);
                    double top = -200.0, last = 0.0;
                    for (double t = 0.05; t < 0.5; t += 0.005) top = std::max (top, levelDb (L, R, t, t + 0.03));
                    for (double t = 0.05; t < 6.0; t += 0.005) if (levelDb (L, R, t, t + 0.03) > top - 30.0) last = t - 0.05;
                    down[k] = last; loud[k] = top;
                }
                std::printf ("  %-15s Length at 0 / 50 / 100 %%: 30 dB down after %.2f / %.2f / %.2f s, level %+.1f and %+.1f dB\n", names[(int) how], down[0], down[1], down[2], loud[0] - loud[1], loud[2] - loud[1]);
                lasts = lasts && down[0] < 0.75 * down[1] && down[2] > 1.3 * down[1];
                level = level && std::abs (loud[0] - loud[1]) < 3.5 && std::abs (loud[2] - loud[1]) < 3.5;
            }
            check (lasts, "Acoustic: Length is how long a short stroke lasts and rings");
            check (level, "Acoustic: and a longer one is not another loudness");
        }

        // d) Knock: how much of the box is heard in the start of a stroke. It is under the note, where the string
        //    has nothing, and the note stays as loud.
        {
            bool knocks = true, level = true;
            for (const auto& [how, instrument, note, under] : { std::tuple { How::pizzicato, kViolins, 81, 600.0 }, std::tuple { How::spiccato, kViolins, 81, 600.0 }, std::tuple { How::pizzicato, kCellos, 69, 300.0 }, std::tuple { How::colLegno, kCellos, 69, 300.0 } })
            {
                double box[3], loud[3];
                for (int k = 0; k < 3; ++k)
                {
                    double sum = 0.0, all = 0.0;
                    for (int go = 0; go < 4; ++go)
                    {
                        std::vector<float> L, R;
                        strike (instrument, how, note, [&] (EngineParameters& p) { p.layers.acKnock = 0.5f * (float) k; p.engineA.ampSustain = 1.0f - 0.0001f * (float) go; }, 0.45, L, R);
                        const auto bottom = lowpassed (lowpassed (L, under), under);
                        sum += rms (bottom, 0.05, 0.11) * rms (bottom, 0.05, 0.11); all += std::pow (10.0, 0.1 * levelDb (L, R, 0.05, 0.11));
                    }
                    box[k] = 10.0 * std::log10 (sum); loud[k] = 10.0 * std::log10 (all);
                }
                std::printf ("  %-10s %-8s Knock from 0 to 50 to 100 %%: under %.0f Hz %+.1f and another %+.1f dB, the whole start %+.1f and %+.1f dB\n",
                             names[(int) how], instrument == kViolins ? "violins," : "cellos,", under, box[1] - box[0], box[2] - box[1], loud[1] - loud[0], loud[2] - loud[1]);
                knocks = knocks && box[1] - box[0] > 0.8 && box[2] - box[1] > 0.8; level = level && std::abs (loud[1] - loud[0]) < 2.0 && std::abs (loud[2] - loud[1]) < 3.0;
            }
            check (knocks, "Acoustic: Knock is how much of the box is heard in the start of a stroke");
            check (level, "Acoustic: and the note over it stays as loud");
        }

        // e) Both can be turned while strings ring: no click.
        {
            double worst = -1e9;
            for (const bool length : { true, false })
            {
                auto p = bowed (kCellos); p.layers.acArticulation = (int) How::pizzicato; p.layers.acRosin = 0.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L, R;
                int key = 1;
                for (int n : { 36, 43, 52, 60 }) e->noteOn (key++, n, 0.8f);
                int next = 0;
                render (*e, 1.2, L, R, [&] (double t) { if (next < 3 && t >= 0.3 + 0.2 * next) { (length ? p.layers.acLength : p.layers.acKnock) = next % 2 == 0 ? 1.0f : 0.0f; e->setParameters (p); ++next; } });
                auto step = [&] (double from, double to) { float m = 0.0f; for (size_t i = (size_t) (from * kSampleRate) + 1; i < (size_t) (to * kSampleRate); ++i) m = std::max ({ m, std::abs (L[i] - L[i - 1]), std::abs (R[i] - R[i - 1]) }); return (double) m; };
                for (const double at : { 0.3, 0.5, 0.7 }) worst = std::max (worst, 20.0 * std::log10 (step (at, at + 0.05) / step (at - 0.05, at)));
            }
            std::printf ("  Length and Knock turned from end to end while four strings ring: largest step %+.1f dB against the sound before it\n", worst);
            check (worst < 1.0, "Acoustic: Length and Knock can be turned while strings ring");
        }
    }

    // =========================================================================
    // 29. Who sits behind the players of a held note (Section), where all of them are heard from
    //     (Stage), one player alone who goes from note to note under one bow (Solo), and a desk
    //     that does the same (Legato).
    // =========================================================================
    if (section ("29", "The Acoustic engine: the section, the stage and a soloist's line"))
    {
        const int kViolas = (int) AcousticInstrument::violas;
        struct Family { const char* name; int instrument, note; };
        const Family families[4] = { { "basses", kBasses, 40 }, { "cellos", kCellos, 50 }, { "violas", kViolas, 62 }, { "violins", kViolins, 74 } };
        // a) More players are not louder, only more; the violins fill the space between the speakers, as recorded
        //    ones do, and the low strings keep to the middle, where a low note is not lost on one speaker.
        {
            double furthest = 0.0, wide[4] = {}, close[4] = {}; bool clean = true;
            for (int f = 0; f < 4; ++f)
            {
                double level[4];
                const int behind[4] = { 0, 4, 8, 16 };
                for (int k = 0; k < 4; ++k)
                {
                    auto p = bowed (families[f].instrument); p.expression.voiceSpread = 0.6f; p.engineA.ampAttack = 0.2f;
                    p.layers.acSection = behind[k]; p.layers.acStage = k == 0 ? 0.0f : 0.8f;
                    double sum = 0.0;
                    for (const int up : { 0, 3, 5, 8 })
                    {
                        std::vector<float> L, R;
                        clean = play (p, { families[f].note + up }, 3.0, L, R) == 0 && clean;
                        sum += std::pow (10.0, 0.1 * levelDb (L, R, 1.0, 2.9));
                        if (k == 0) close[f] += 0.25 * together (L, R, 1.0, 2.9);
                        if (k == 2) wide[f]  += 0.25 * together (L, R, 1.0, 2.9);
                    }
                    level[k] = 10.0 * std::log10 (0.25 * sum);
                    furthest = std::max (furthest, std::abs (level[k] - level[0]));
                }
                std::printf ("  %-8s 4 / 8 / 16 behind, on the stage: %+.1f / %+.1f / %+.1f dB; left and right have %.2f in common, close by %.2f\n",
                             families[f].name, level[1] - level[0], level[2] - level[0], level[3] - level[0], wide[f], close[f]);
            }
            check (clean && furthest < 2.5, "Section: more players are not louder, on any instrument");
            check (std::abs (wide[3]) < 0.35 && wide[3] < close[3] - 0.15, "Stage: the violins sit all over it");
            check (wide[0] > 0.3 && wide[1] > 0.1, "Stage: basses and cellos keep to the middle");
        }

        // b) Turned back to nothing, nothing of either is left: the next note is the one that an engine plays which
        //    has never had them. (Not bit for bit: some filter may still hold the last trace a number can.)
        {
            std::vector<float> L[2], R[2];
            for (int used = 0; used < 2; ++used)
            {
                auto p = bowed (0); p.expression.voiceSpread = 0.4f;
                if (used == 1) { p.layers.acSection = 16; p.layers.acStage = 0.8f; }
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> before[2];
                e->noteOn (1, 60, 0.8f); render (*e, 0.5, before[0], before[1]); e->noteOff (1);
                p.layers.acSection = 0; p.layers.acStage = 0.0f; e->setParameters (p);
                render (*e, 2.5, before[0], before[1]);
                e->noteOn (2, 67, 0.8f); render (*e, 1.5, L[used], R[used]);
            }
            float differ = 0.0f;
            for (size_t i = 0; i < L[0].size(); ++i) differ = std::max ({ differ, std::abs (L[0][i] - L[1][i]), std::abs (R[0][i] - R[1][i]) });
            check (differ < 1.0e-9f, "Section and Stage at nothing: nothing of them is left");
        }

        // c) One player alone has one bow. Notes that follow one another are joined: the level hardly moves where they
        //    meet, and the note before is gone at once, not ringing on for its Release. Two notes that begin together
        //    are two strings, and both sound.
        {
            double lowest = 1e9, highest = -1e9, left = -1e9, leftWithout = 1e9; int recoveries = 0;
            for (const auto& f : families)
            {
                for (const float solo : { 0.75f, 0.0f })
                {
                    auto p = bowed (f.instrument); p.layers.acPlayers = 1; p.layers.acSolo = solo; p.engineA.ampAttack = 0.12f; p.engineA.ampRelease = 1.5f;
                    auto e = std::make_unique<JousimiesEngine>();
                    e->prepare (kSampleRate); e->setParameters (p, true);
                    std::vector<float> L, R;
                    const int line[4] = { 0, 7, 2, 9 };                         // (a fifth up, a fourth down: neither is an overtone of the other's)
                    for (int k = 0; k < 4; ++k)
                    {
                        e->noteOn ((NoteKey) (k + 1), f.note + line[k], 0.75f);
                        if (k > 0) e->noteOff ((NoteKey) k);
                        render (*e, 0.8, L, R);
                    }
                    recoveries += e->getRecoveryCount();
                    for (int k = 1; k < 4; ++k)
                    {
                        const double at = 0.8 * k, usual = 0.5 * (levelDb (L, R, at - 0.3, at - 0.02) + levelDb (L, R, at + 0.3, at + 0.6)), hz = hzOf (f.note + line[k - 1]);
                        if (solo > 0.0f)
                            for (double t = at - 0.01; t < at + 0.12; t += 0.01) { const double db = levelDb (L, R, t, t + 0.03) - usual; lowest = std::min (lowest, db); highest = std::max (highest, db); }
                        const double rest = 10.0 * std::log10 (power (L, at + 0.1, 0.2, hz) / power (L, at - 0.3, 0.2, hz));
                        if (solo > 0.0f) left = std::max (left, rest); else leftWithout = std::min (leftWithout, rest);
                    }
                }
            }
            std::printf ("  where two notes of a soloist meet the level is %+.1f to %+.1f dB; a tenth of a second later %.0f dB are left of the first (a note that rings on: %.0f dB)\n", lowest, highest, left, leftWithout);
            check (recoveries == 0 && lowest > -9.0 && highest < 4.5, "Solo: notes that follow one another are joined under one bow");       // (where the bow turns with the note it has to set out again)
            check (left < -22.0 && leftWithout > left + 8.0, "Solo: and the note before does not ring on under the next");

            auto p = bowed (kViolins); p.layers.acPlayers = 1; p.layers.acSolo = 0.75f;
            std::vector<float> L, R;
            play (p, { 62, 71 }, 1.5, L, R);
            const double lower = 10.0 * std::log10 (power (L, 0.6, 0.8, hzOf (62))), upper = 10.0 * std::log10 (power (L, 0.6, 0.8, hzOf (71)));
            check (std::abs (lower - upper) < 12.0, "Solo: two notes that begin together both sound");
        }

        // c2) Legato: a desk does the same, however many sit at it, and the players behind go with it. The next note is
        //     there at once, where each player had to set in anew; the one before does not ring on under it for its
        //     Release; the level does not fall into a hole; and a vibrato that was there goes on. Soloists do not
        //     know whether the switch is on, and from chord to chord every note goes on to one of its own.
        //     (They follow the bow of their first player, as an orchestra bows together.)
        {
            struct Desk { const char* name; int instrument, note, players, behind; float stage; };
            const Desk desks[3] = { { "four violins close by", kViolins, 69, 4, 0, 0.0f }, { "twelve violins on the stage", kViolins, 69, 4, 8, 0.75f }, { "twelve cellos on the stage", kCellos, 57, 4, 8, 0.75f } };
            const int line[6] = { 0, 2, 5, 3, 11, 9 };                          // (steps after which the fourth overtone of neither note lies near an overtone of the other)
            auto playLine = [&] (EngineParameters p, int note, bool legato, std::vector<float>& L, std::vector<float>& R)
            {
                p.layers.acLegato = legato; p.engineA.ampAttack = 0.12f; p.engineA.ampRelease = 1.2f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                for (int k = 0; k < 6; ++k)
                {
                    e->noteOn ((NoteKey) (k + 1), note + line[k], 0.75f);
                    if (k > 0) e->noteOff ((NoteKey) k);
                    render (*e, 0.7, L, R);
                }
                return e->getRecoveryCount();
            };
            double early[2] = { 0.0, 0.0 }, rest[2] = { -1e9, -1e9 }, lowest = 1e9, highest = -1e9; int recoveries = 0;
            for (const auto& d : desks)
            {
                for (int legato = 0; legato < 2; ++legato)
                {
                    auto p = bowed (d.instrument); p.layers.acPlayers = d.players; p.layers.acSection = d.behind; p.layers.acStage = d.stage; p.expression.voiceSpread = 0.5f;
                    std::vector<float> L, R;
                    recoveries += playLine (p, d.note, legato == 1, L, R);
                    for (int k = 1; k < 6; ++k)
                    {
                        const double at = 0.7 * k, next = 4.0 * hzOf (d.note + line[k]), before = 4.0 * hzOf (d.note + line[k - 1]);
                        early[legato] += 10.0 * std::log10 (power (L, at, 0.06, next, 1) / power (L, at + 0.4, 0.06, next, 1)) / 15.0;
                        rest[legato] = std::max (rest[legato], 10.0 * std::log10 (power (L, at + 0.1, 0.2, before) / power (L, at - 0.3, 0.2, before)));
                        if (legato == 1)
                        {
                            const double usual = 0.5 * (levelDb (L, R, at - 0.3, at - 0.02) + levelDb (L, R, at + 0.3, at + 0.6));
                            for (double t = at - 0.01; t < at + 0.12; t += 0.01) { const double db = levelDb (L, R, t, t + 0.03) - usual; lowest = std::min (lowest, db); highest = std::max (highest, db); }
                        }
                    }
                }
            }
            std::printf ("  a desk that plays legato: in its first 60 ms the next note has %+.1f dB of its level (every key a new stroke: %+.1f); a tenth of a second on %.0f dB are left of the one before (%.0f); the level is %+.1f to %+.1f dB where they meet\n",
                         early[1], early[0], rest[1], rest[0], lowest, highest);
            check (recoveries == 0 && early[1] > -9.0 && early[1] > early[0] + 4.0, "Legato: the next note of a desk is there at once");
            check (rest[1] < -18.0 && rest[0] > rest[1] + 6.0, "Legato: and the note before does not ring on under it");
            check (lowest > -10.0 && highest < 6.0, "Legato: the level goes on where two notes of a desk meet");

            // (Under the same bow a desk player leans a little into every note, the more the more of the bow's travel is
            // heard: with Movement at nothing the line is flat, at all of it a note sets out 6 dB under the one before.)
            double leaning[2] = { 0.0, 0.0 };
            for (int restless = 0; restless < 2; ++restless)
            {
                auto p = bowed (kViolins); p.layers.acPlayers = 1; p.layers.acMovement = (float) restless;
                std::vector<float> L, R;
                playLine (p, 69, true, L, R);
                for (int k = 1; k < 6; ++k)
                {
                    const double at = 0.7 * k, usual = 0.5 * (levelDb (L, R, at - 0.3, at - 0.02) + levelDb (L, R, at + 0.3, at + 0.6));
                    double low = 1e9;
                    for (double t = at; t < at + 0.08; t += 0.01) low = std::min (low, levelDb (L, R, t, t + 0.03) - usual);
                    leaning[restless] += 0.2 * low;
                }
            }
            std::printf ("  one desk player: where two notes meet the level falls by %.1f dB with Movement at nothing, by %.1f at 100 %%\n", -leaning[0], -leaning[1]);
            check (leaning[1] < leaning[0] - 0.8 && leaning[1] > leaning[0] - 8.0, "Legato: a desk leans into every joined note, the more the more of its bow is heard");

            // (how far the pitch of an overtone moves between two moments, in cents: the spread of what it is from one
            // two-hundredth of a second to the next. A vibrato moves it; a player's own tuning does not.)
            auto swings = [] (const std::vector<float>& x, double from, double to, double hz)
            {
                const int n = (int) (0.03 * kSampleRate), hop = (int) (0.005 * kSampleRate);
                std::vector<double> cents;
                double last = 0.0;
                for (int at = (int) (from * kSampleRate); at + n < (int) (to * kSampleRate); at += hop)
                {
                    double re = 0.0, im = 0.0;
                    for (int i = 0; i < n; ++i)
                    {
                        const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / (n - 1)), angle = kTwoPi * hz * (at + i) / kSampleRate;
                        re += x[(size_t) (at + i)] * w * std::cos (angle); im -= x[(size_t) (at + i)] * w * std::sin (angle);
                    }
                    const double phase = std::atan2 (im, re);
                    if (at > (int) (from * kSampleRate)) cents.push_back (1200.0 * std::log2 (1.0 + std::remainder (phase - last, kTwoPi) / (kTwoPi * 0.005 * hz)));
                    last = phase;
                }
                double mean = 0.0, squares = 0.0;
                for (const double c : cents) mean += c / (double) cents.size();
                for (const double c : cents) squares += (c - mean) * (c - mean) / (double) cents.size();
                return std::sqrt (squares);
            };
            double moves[2] = { 0.0, 0.0 }, later = 0.0;
            for (int legato = 0; legato < 2; ++legato)
            {
                auto p = bowed (kViolins); p.layers.acPlayers = 1; p.layers.acVibrato = 0.6f;
                std::vector<float> L, R;
                playLine (p, 69, legato == 1, L, R);
                for (int k = 1; k < 6; ++k)
                {
                    const double hz = 4.0 * hzOf (69 + line[k]);
                    moves[legato] += 0.2 * swings (L, 0.7 * k + 0.05, 0.7 * k + 0.25, hz);
                    if (legato == 1) later += 0.2 * swings (L, 0.7 * k + 0.45, 0.7 * k + 0.65, hz);
                }
            }
            std::printf ("  one desk player: in its first quarter of a second the pitch of the next note moves by %.1f cents with Legato (later by %.1f), by %.1f without\n", moves[1], later, moves[0]);
            check (moves[1] > 0.4 * later && moves[1] > 2.0 * moves[0], "Legato: the vibrato goes on from note to note");

            bool same = true;
            for (int players = 1; players <= 3; ++players)
            {
                std::vector<float> L[2], R[2];
                for (int legato = 0; legato < 2; ++legato)
                {
                    auto p = bowed (players == 2 ? kViolas : kViolins); p.layers.acPlayers = players; p.layers.acSolo = 0.75f; p.expression.voiceSpread = 0.3f;
                    playLine (p, 67, legato == 1, L[legato], R[legato]);
                }
                same = same && L[0] == L[1] && R[0] == R[1];
            }
            check (same, "Legato: one, two or three soloists play the same whether it is on or off");

            auto p = bowed (kViolins); p.layers.acPlayers = 4; p.layers.acSection = 8; p.layers.acStage = 0.75f; p.layers.acLegato = true; p.engineA.ampAttack = 0.12f; p.engineA.ampRelease = 1.2f;
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            std::vector<float> L, R;
            const int chords[2][3] = { { 62, 67, 71 }, { 64, 69, 72 } };
            for (int n = 0; n < 3; ++n) e->noteOn ((NoteKey) (n + 1), chords[0][n], 0.75f);
            render (*e, 1.0, L, R);
            for (int n = 0; n < 3; ++n) { e->noteOn ((NoteKey) (n + 4), chords[1][n], 0.75f); e->noteOff ((NoteKey) (n + 1)); }
            render (*e, 1.0, L, R);
            double softest = 1e9, loudest = -1e9, leftOver = -1e9;
            for (int n = 0; n < 3; ++n)
            {
                const double now = 10.0 * std::log10 (power (L, 1.3, 0.6, hzOf (chords[1][n])));
                softest = std::min (softest, now); loudest = std::max (loudest, now);
                leftOver = std::max (leftOver, 10.0 * std::log10 (power (L, 1.15, 0.3, hzOf (chords[0][n])) / power (L, 0.6, 0.3, hzOf (chords[0][n]))));
            }
            std::printf ("  from chord to chord: the three notes of the second are within %.1f dB of each other, and %.0f dB are left of the first\n", loudest - softest, leftOver);
            check (loudest - softest < 12.0 && leftOver < -18.0 && e->getRecoveryCount() == 0, "Legato: from chord to chord every note goes on to one of its own");

            // A note that is held on beside the next one is a part of its own, a held note under a tune: it ends with its
            // Release, where one that is let go as the next begins is over at once.
            double rings[2] = {};
            for (int staysOn = 0; staysOn < 2; ++staysOn)
            {
                auto held = std::make_unique<JousimiesEngine>();
                held->prepare (kSampleRate); held->setParameters (p, true);
                std::vector<float> l, r;
                const double beside = staysOn == 1 ? 0.6 : 0.1;
                held->noteOn (1, 57, 0.75f); render (*held, 1.0, l, r);
                held->noteOn (2, 64, 0.75f); render (*held, beside, l, r);
                held->noteOff (1);           render (*held, 0.6, l, r);
                rings[staysOn] = 10.0 * std::log10 (power (l, 1.0 + beside + 0.15, 0.3, hzOf (57)) / power (l, 0.6, 0.3, hzOf (57)));
            }
            // Every colour of note is a part of its own (in FL Studio; elsewhere every MIDI channel): a tune goes on from its
            // own last note, though a note of the chords under it lies nearer.
            double leftOfTune[2] = {};
            for (int coloured = 0; coloured < 2; ++coloured)
            {
                auto parts = std::make_unique<JousimiesEngine>();
                parts->prepare (kSampleRate); parts->setParameters (p, true);
                NoteExpression chord, tune;
                chord.colour = 0; tune.colour = coloured == 1 ? 3 : 0;
                std::vector<float> l, r;
                parts->noteOn (1, 62, 0.75f, chord); parts->noteOn (2, 65, 0.75f, chord); render (*parts, 0.6, l, r);
                parts->noteOn (3, 76, 0.75f, tune);                                      render (*parts, 0.8, l, r);
                parts->noteOn (4, 68, 0.75f, tune); parts->noteOff (3);                  render (*parts, 0.6, l, r);
                leftOfTune[coloured] = 10.0 * std::log10 (power (l, 1.5, 0.3, hzOf (76)) / power (l, 1.0, 0.3, hzOf (76)));
            }
            std::printf ("  a note held on under the next: %.1f dB of it are left a third of a second after its key (let go as the next begins: %.0f); a tune over chords: %.0f dB are left of its last note where it has a colour of its own (%.0f where it has not)\n",
                         rings[1], rings[0], leftOfTune[1], leftOfTune[0]);
            check (rings[1] > -20.0 && rings[0] < rings[1] - 20.0, "Legato: a note that is held on under the next ends with its own Release");
            check (leftOfTune[1] < -18.0 && leftOfTune[0] > leftOfTune[1] + 15.0, "Legato: every colour of note is a part of its own");
        }

        // c3) Soft starts: a soft key swells in, as a quiet note is bowed (on recorded players it takes a soft note
        //     0.3 to 1.1 seconds to come within 6 dB of the level it holds, a loud one a twentieth of a second), and
        //     a loud key starts as it always did. The swell is a straight line, it is as bright on its way in as
        //     the held note (the bow gathers speed, its weight and its place stay), the softer the key the longer
        //     it takes, and a note that is its own start (a short stroke, a pluck) knows nothing of it.
        {
            struct Start { double within6 = 9.0, halfway = 0.0, topIn = 0.0; int recoveries = 0; std::vector<float> L, R; };
            // (how much of a stretch is its top: the overtones between 2 and 8 kHz against all of them up to there)
            auto top = [&] (const std::vector<float>& x, double from, double seconds, double f0)
            {
                double upper = 0.0, all = 0.0;
                for (int k = 1; k * f0 < 8000.0; ++k) { const double has = power (x, from, seconds, k * f0); all += has; if (k * f0 >= 2000.0) upper += has; }
                return 10.0 * std::log10 (std::max (1e-30, upper) / std::max (1e-30, all));
            };
            const int kHeld = (int) AcousticArticulation::sustain;
            // (one player and nothing that moves, for the times and the shape: four players beat against each other, by 3 dB
            // and more within a tenth of a second. bows: the same player with a bow that follows the loudness, as players
            // bow. four: four of them as they play.)
            enum Who { still, bows, four };
            auto start = [&] (float softStarts, float velocity, int articulation, int instrument, int note, Who who = still)
            {
                auto p = who == four ? bowed (instrument) : steady (instrument); p.layers.acSoftStarts = softStarts;
                if (who == bows) p.layers.acMovement = 0.5f; p.layers.acArticulation = articulation; p.engineA.ampAttack = 0.08f; p.engineA.ampRelease = 0.3f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                Start s;
                e->noteOn (1, note, velocity); render (*e, 4.0, s.L, s.R); e->noteOff (1); render (*e, 0.5, s.L, s.R);
                s.recoveries = e->getRecoveryCount();
                const double held = levelDb (s.L, s.R, 2.6, 3.9);
                for (double t = 0.0; t < 3.0; t += 0.005) if (levelDb (s.L, s.R, t, t + 0.04) > held - 6.0) { s.within6 = t + 0.02; break; }
                s.halfway = levelDb (s.L, s.R, 0.74, 0.84) - held;                                   // (a swell of 1.58 seconds is half way there after 0.79)
                if (who == bows) s.topIn = top (s.L, 0.2, 0.7, hzOf (note)) - top (s.L, 2.6, 0.7, hzOf (note));      // (from 18 to 5 dB under the held level, in a swell of a second and a half)
                return s;
            };
            auto violins = [&] (float softStarts, float velocity) { return start (softStarts, velocity, kHeld, kViolins, 69); };          // (one of them)
            const auto asBefore = violins (0.0f, 0.3f), soft = violins (1.0f, 0.3f), half = violins (0.5f, 0.3f), softer = violins (1.0f, 0.5f), middle = violins (1.0f, 0.65f);
            const auto loud = violins (1.0f, 1.0f), loudBefore = violins (0.0f, 1.0f), firm = violins (1.0f, 0.8f), firmBefore = violins (0.0f, 0.8f);
            const auto cellos = start (1.0f, 0.3f, kHeld, kCellos, 50), cellosBefore = start (0.0f, 0.3f, kHeld, kCellos, 50);
            double topIn = 0.0; int soloists = 0;
            for (const int note : { 62, 69, 76 }) { const auto one = start (1.0f, 0.3f, kHeld, kViolins, note, bows); topIn += one.topIn / 3.0; soloists += one.recoveries; }
            std::printf ("  a violin, a soft key: within 6 dB of its level after %.0f ms (Soft starts at nothing: %.0f ms), at half the control after %.0f ms; a key at 50 %%: %.0f ms, at 65 %%: %.0f ms; a cello %.0f ms (%.0f)\n",
                         1000.0 * soft.within6, 1000.0 * asBefore.within6, 1000.0 * half.within6, 1000.0 * softer.within6, 1000.0 * middle.within6, 1000.0 * cellos.within6, 1000.0 * cellosBefore.within6);
            std::printf ("  half way into the swell the note is %.1f dB under its level (a straight line: 6); with a bow that follows the loudness, as players bow, the note's top is %+.1f dB against the held note's on its way in\n", soft.halfway, topIn);
            const int recoveries = asBefore.recoveries + soft.recoveries + half.recoveries + softer.recoveries + middle.recoveries + loud.recoveries + cellos.recoveries + soloists;
            check (recoveries == 0 && soft.within6 > 0.6 && soft.within6 < 0.95 && asBefore.within6 < 0.15 && cellos.within6 > 0.6 && cellos.within6 < 0.95 && cellosBefore.within6 < 0.2, "Soft starts: a soft key swells in as a quiet note is bowed");
            check (loud.L == loudBefore.L && loud.R == loudBefore.R && firm.L == firmBefore.L && firm.R == firmBefore.R, "Soft starts: a firm key and a loud one start as they did, sample for sample");
            check (soft.within6 > 1.3 * softer.within6 && softer.within6 > 1.3 * middle.within6 && middle.within6 > asBefore.within6 + 0.02 && half.within6 > 0.4 * soft.within6 && half.within6 < 0.7 * soft.within6,
                   "Soft starts: the softer the key and the further the control, the longer it takes");
            check (soft.halfway > -7.5 && soft.halfway < -4.5, "Soft starts: the swell is a straight line");
            check (topIn > -1.5 && topIn < 2.0, "Soft starts: the bow keeps its weight and its place, and the note is as bright on its way in as when held");
            // (a pluck and a short stroke are their own start)
            bool same = true;
            for (const int how : { (int) AcousticArticulation::pizzicato, (int) AcousticArticulation::staccato, (int) AcousticArticulation::marcato })
            {
                const auto with = start (1.0f, 0.3f, how, kViolins, 69, four), without = start (0.0f, 0.3f, how, kViolins, 69, four);
                same = same && with.L == without.L && with.R == without.R;
            }
            check (same, "Soft starts: a pluck, a short stroke and a marcato know nothing of it");

            // (Under one bow, with Legato, a desk's next note goes on from the one before. It is at its level already
            // and only leans into the new note; where every key is a new stroke, each soft one swells in again.)
            double early[2] = { 0.0, 0.0 }; int joined = 0;
            const int line[4] = { 0, 2, 5, 3 };
            for (int legato = 0; legato < 2; ++legato)
            {
                auto p = bowed (kViolins); p.layers.acPlayers = 4; p.layers.acSoftStarts = 1.0f; p.layers.acLegato = legato == 1; p.engineA.ampAttack = 0.12f; p.engineA.ampRelease = 0.3f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L, R;
                for (int k = 0; k < 4; ++k)
                {
                    e->noteOn ((NoteKey) (k + 1), 69 + line[k], 0.3f);
                    if (k > 0) e->noteOff ((NoteKey) k);
                    render (*e, 2.4, L, R);
                }
                joined += e->getRecoveryCount();
                for (int k = 1; k < 4; ++k)
                {
                    const double at = 2.4 * k, next = 4.0 * hzOf (69 + line[k]);
                    early[legato] += 10.0 * std::log10 (power (L, at + 0.05, 0.2, next) / power (L, at + 2.0, 0.2, next)) / 3.0;
                }
            }
            std::printf ("  soft keys under one bow: a fifth of a second in, the next note has %+.1f dB of its level with Legato (every key a new stroke: %+.1f)\n", early[1], early[0]);
            check (joined == 0 && early[1] > -6.0 && early[0] < -12.0, "Soft starts: under one bow the next note goes on, and does not swell in anew");
        }

        // d) What a section of sixteen on the stage costs, against the string machine in the same run.
        {
            auto machine = solinaPreset(); machine.fx = {}; machine.gate.on = false;
            auto four = machine; four.layers.stringEngine = 1;
            auto many = four; many.layers.acSection = 16; many.layers.acStage = 0.8f;
            // (About four, by compiler and processor. It was three to four, and the limit four and a half, until the string
            // machine it is measured against became a tenth cheaper in 0.8.0: the limit went up as far as that brought the figure.)
            constexpr double kTimes = 5.0;
            const auto loads = costs ({ machine, four, many }, 4.0, eightKeys, [&] (const std::vector<double>& c) { return c[2] < kTimes * c[0]; });
            std::printf ("  8 notes on the string machine %.2f %%, with four players %.2f %%, with sixteen more on the stage %.2f %% of one core: %.2f times\n", loads[0], loads[1], loads[2], loads[2] / loads[0]);
            check (loads[2] < kTimes * loads[0], "Section: sixteen more players on the stage cost under five times the string machine");
        }
    }

    // =========================================================================
    // 30. The choir of the Voices engine (0.7.0): whole people beside each other, up to sixteen more of them
    //     behind a note (Section), heard from a stage (Stage), with a nose of their own (Nose); and one or two
    //     singers who take the notes of a line on one breath.
    // =========================================================================
    if (section ("30", "The choir of the Voices engine"))
    {
        auto choir = [] (Vowel v, int behind = 0, float stage = 0.0f)
        {
            EngineParameters p;
            auto& a = p.engineA;
            a.cutoffHz = 16000.0f; a.filterEnvOctaves = 0.0f; a.velocitySens = 0.0f; a.driftAmount = 0.0f;
            a.ampAttack = 0.05f; a.ampDecay = 0.3f; a.ampSustain = 1.0f; a.ampRelease = 0.3f;
            p.ensemble.mix = 0.0f; p.layers.granularMix = 0.0f; p.master.driveDb = 0.0f; p.expression.voiceSpread = 0.7f;
            p.layers.choirEngine = 1; p.layers.voiceModel = 1; p.layers.xyY = 1.0f; p.layers.xyX = 0.0f;
            p.layers.vowelA = v; p.layers.vowelB = v; p.layers.vowelMorph = 0.0f; p.layers.vowelLfoDepth = 0.0f; p.layers.choirAir = 0.0f;
            p.layers.voiceSection = behind; p.layers.voiceStage = stage;
            return p;
        };
        // One singer who holds quite still.
        auto alone = [&] (Vowel v)
        {
            auto p = choir (v);
            p.layers.voiceSingers = 1; p.layers.voiceHuman = 0.0f; p.layers.voiceVibVariation = 0.0f; p.expression.choirVibratoCents = 0.0f; p.layers.voiceBreath = 0.0f;
            return p;
        };
        const std::vector<int> chord = { 43, 55, 62, 71 };                      // a bass, a tenor, an alto, a soprano

        // a) A song of 0.6.0 names none of the four new parameters and gets the singers it was made with. Any one of
        //    the four brings the choir.
        {
            EngineParameters p; auto& l = p.layers;
            bool right = ! l.singsAsChoir();
            for (int k = 0; k < 4; ++k)
            {
                EngineParameters q; auto& m = q.layers;
                if (k == 0) m.voiceModel = 1; else if (k == 1) m.voiceSection = 1; else if (k == 2) m.voiceStage = 0.01f; else m.voiceNose = 0.01f;
                right = right && m.singsAsChoir();
            }
            check (right, "Voices: the choir sings where one of its four parameters asks for it, and nowhere else");
        }

        // b) More people are not louder, only more. On the stage a chord is as wide as recorded choirs are, its low
        //    notes near the middle, and played on one speaker no part of it is lost.
        {
            double furthest = 0.0, usual = 0.0, close = 0.0, wide = 0.0; bool clean = true;
            std::vector<float> L, R;
            for (const int behind : { -1, 0, 4, 8, 16 })                        // (-1: four singers close by)
            {
                L.clear(); R.clear();
                clean = play (choir (Vowel::A, std::max (0, behind), behind < 0 ? 0.0f : 0.9f), chord, 6.4, L, R) == 0 && clean;
                const double db = levelDb (L, R, 1.0, 6.3), common = together (L, R, 1.0, 6.3);
                if (behind < 0) { usual = db; close = common; } else { furthest = std::max (furthest, std::abs (db - usual)); wide = common; }
                std::printf ("  %-26s %+.1f dB, left and right have %.2f in common\n", behind < 0 ? "four singers close by" : ("on the stage, " + std::to_string (behind) + " more").c_str(), db - usual, common);
            }
            check (clean && furthest < 2.5, "Voices, Section: more singers are not louder");
            check (std::abs (wide) < 0.5 && wide < close - 0.1, "Voices, Stage: a large choir fills the space between the speakers");

            // (what one speaker loses, octave by octave from 125 Hz: 3 dB where left and right have nothing in common)
            std::vector<float> mono (L.size());
            for (size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (L[i] + R[i]);
            double most = 0.0, low = 0.0; std::string line;
            std::vector<double> both (7, 1e-20), one (7, 1e-20), cross (1, 0.0);
            for (double t = 1.0; t < 5.6; t += 0.34)
            {
                const auto l = powerSpectrum (L, t), r = powerSpectrum (R, t), m = powerSpectrum (mono, t);
                for (size_t i = 0; i < m.size(); ++i)
                {
                    const int octave = (int) std::floor (std::log2 (std::max (1.0, (double) i * kSampleRate / 32768.0) / 125.0) + 0.5);
                    if (octave >= 0 && octave < 7) { both[(size_t) octave] += 0.5 * (l[i] + r[i]); one[(size_t) octave] += m[i]; }
                }
            }
            for (int o = 0; o < 6; ++o)
            {
                const double lost = 10.0 * std::log10 (both[(size_t) o] / one[(size_t) o]);
                char text[32]; std::snprintf (text, sizeof text, " %.1f", lost); line += text;
                most = std::max (most, lost); if (o == 0) low = lost;
            }
            std::printf ("  lost on one speaker, by octave from 125 Hz:%s dB\n", line.c_str());
            check (most < 5.5 && low < 2.5, "Voices, Stage: nothing is lost on one speaker, the low notes least of all");
        }

        // c) Nothing hums under the voices: an octave below a note, and between its overtones, there is next to nothing.
        {
            double under = -200.0, between = -200.0;
            for (const int note : { 40, 48, 55, 64 })
            {
                std::vector<float> L, R;
                auto p = choir (Vowel::A, 8, 0.9f); p.layers.voiceBreath = 0.2f;
                play (p, { note }, 3.4, L, R);
                under = std::max (under, 10.0 * std::log10 (std::max (1e-30, power (L, 1.2, 2.0, 0.5 * hzOf (note))) / std::max (1e-30, power (L, 1.2, 2.0, hzOf (note)))));
                between = std::max (between, noiseOf (alone (Vowel::A), note));
            }
            std::printf ("  an octave under the note: %.0f dB; one still singer between the overtones: %.0f dB\n", under, between);
            check (under < -45.0 && between < -45.0, "Voices: nothing hums or hisses under the choir");
        }

        // d) A note begins on its pitch, with no slide into it, and speaks at once: with a D the first sound is there
        //    within a hundredth of a second and the voice within eight.
        {
            double furthest = 0.0;
            for (const int note : { 50, 57, 64, 71 })
            {
                auto p = choir (Vowel::U); p.layers.voiceSingers = 1; p.engineA.ampAttack = 0.01f;
                std::vector<float> L, R;
                play (p, { note }, 1.6, L, R);
                for (size_t i = 0; i < L.size(); ++i) L[i] = 0.5f * (L[i] + R[i]);
                const auto x = lowpassed (L, 1.45 * hzOf (note));
                auto hz = [&] (double a, double b) { return estimateFrequency (x, (size_t) (a * kSampleRate), (size_t) (b * kSampleRate)); };
                furthest = std::max (furthest, std::abs (centsBetween (hz (0.06, 0.16), hz (0.7, 1.5))));
            }
            auto p = choir (Vowel::O); p.layers.voiceConsonant = 1; p.layers.voiceConsonantStrength = 0.6f; p.engineA.ampAttack = 0.005f;
            std::vector<float> L, R;
            play (p, { 55, 62 }, 0.8, L, R);
            const double full = levelDb (L, R, 0.2, 0.7);
            double first = -1.0, voice = -1.0;
            for (double t = 0.0; t < 0.3; t += 0.001)
            {
                const double db = levelDb (L, R, t, t + 0.004) - full;
                if (first < 0.0 && db > -40.0) first = t + 0.002;
                if (voice < 0.0 && db > -10.0) voice = t + 0.002;
            }
            std::printf ("  a tenth of a second into a note one singer is %.0f cents off at most; with a D the first sound comes after %.0f ms, the voice after %.0f ms\n", furthest, 1000.0 * first, 1000.0 * voice);
            check (furthest < 45.0, "Voices: a note begins on its pitch");
            check (first >= 0.0 && first < 0.012 && voice > 0.0 && voice < 0.08, "Voices: a stab speaks at once");

            // (whatever the word, high notes too: on its way to the vowel a consonant must not make the note jump out)
            double loudest = -1e9; std::string word;
            for (const int note : { 48, 60, 72, 84 })
                for (const auto v : { Vowel::A, Vowel::U })
                    for (int c = 1; c < kNumConsonants; ++c)
                    {
                        auto q = choir (v); q.layers.voiceConsonant = c; q.layers.voiceConsonantStrength = 0.7f; q.engineA.ampAttack = 0.005f;
                        L.clear(); R.clear();
                        play (q, { note }, 1.0, L, R);
                        const double held = levelDb (L, R, 0.5, 0.95);
                        for (double t = 0.0; t < 0.4; t += 0.005)
                        {
                            const double over = levelDb (L, R, t, t + 0.02) - held;
                            if (over > loudest) { loudest = over; word = std::string (kConsonantNames[c]) + " " + kVowelNames[(int) v] + " on " + std::to_string (note); }
                        }
                    }
            std::printf ("  the loudest fiftieth of a second of any word: %+.1f dB against the held note (%s)\n", loudest, word.c_str());
            check (loudest < 7.5, "Voices: no word jumps out, on high notes neither");
        }

        // e) One singer has one breath: the notes of a line are joined, and the one before does not ring on. A chord
        //    needs a singer for each note, and four singers are a choir, whose notes overlap.
        {
            double lowest = 1e9, highest = -1e9, left = -1e9, leftWithout = 1e9; int recoveries = 0;
            for (const int singers : { 1, 4 })
                for (const int from : { 48, 60, 72 })
                {
                    auto p = alone (Vowel::A); p.layers.voiceSingers = singers; p.engineA.ampAttack = 0.12f; p.engineA.ampRelease = 1.5f;
                    auto e = std::make_unique<JousimiesEngine>();
                    e->prepare (kSampleRate); e->setParameters (p, true);
                    std::vector<float> L, R;
                    const int line[4] = { 0, 7, 2, 9 };
                    for (int k = 0; k < 4; ++k)
                    {
                        e->noteOn ((NoteKey) (k + 1), from + line[k], 0.75f);
                        if (k > 0) e->noteOff ((NoteKey) k);
                        render (*e, 0.8, L, R);
                    }
                    recoveries += e->getRecoveryCount();
                    for (int k = 1; k < 4; ++k)
                    {
                        const double at = 0.8 * k, before = levelDb (L, R, at - 0.3, at - 0.02), after = levelDb (L, R, at + 0.3, at + 0.6), hz = hzOf (from + line[k - 1]);
                        if (singers == 1)                                       // (against the softer and the louder of the two notes)
                            for (double t = at - 0.01; t < at + 0.15; t += 0.01) { const double db = levelDb (L, R, t, t + 0.03); lowest = std::min (lowest, db - std::min (before, after)); highest = std::max (highest, db - std::max (before, after)); }
                        const double rest = 10.0 * std::log10 (power (L, at + 0.2, 0.2, hz) / power (L, at - 0.3, 0.2, hz));
                        if (singers == 1) left = std::max (left, rest); else leftWithout = std::min (leftWithout, rest);
                    }
                }
            std::printf ("  where two notes of one singer meet the level is %+.1f to %+.1f dB; two tenths of a second later %.0f dB are left of the first (a choir's note that rings on: %.0f dB)\n", lowest, highest, left, leftWithout);
            check (recoveries == 0 && lowest > -6.0 && highest < 3.0, "Voices: one singer joins the notes of a line on one breath");
            check (left < -20.0 && leftWithout > left + 6.0, "Voices: and the note before does not ring on under the next");
            auto p = choir (Vowel::A); p.layers.voiceSingers = 1;
            std::vector<float> L, R;
            play (p, { 57, 66 }, 1.5, L, R);
            check (std::abs (10.0 * std::log10 (power (L, 0.6, 0.8, hzOf (57)) / power (L, 0.6, 0.8, hzOf (66)))) < 12.0, "Voices: two notes that begin together both sound");
        }

        // f) The nose. A hum is dark: with the lips shut hardly anything is left above 1 kHz. From the hum into an open
        //    vowel there is one movement and no seam: no step in the level from one hundredth of a second to the next.
        {
            auto bright = [&] (const std::vector<float>& x, double at)
            {
                const auto s = powerSpectrum (x, at);
                double above = 0.0, all = 1e-30;
                for (size_t i = 0; i < s.size(); ++i) { all += s[i]; if ((double) i * kSampleRate / 32768.0 > 1000.0) above += s[i]; }
                return 10.0 * std::log10 (above / all);
            };
            std::vector<float> L, R;
            auto p = alone (Vowel::MM); p.layers.vowelB = Vowel::A;
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            e->noteOn (1, 52, 0.8f);
            render (*e, 4.0, L, R, [&] (double t) { p.layers.vowelMorph = (float) std::clamp ((t - 1.6) / 0.7, 0.0, 1.0); e->setParameters (p); });
            const double shut = bright (L, 0.7), open = bright (L, 3.0), louder = levelDb (L, R, 3.0, 3.9) - levelDb (L, R, 0.8, 1.5);
            double step = 0.0;
            for (double t = 1.2; t < 3.0; t += 0.01) step = std::max (step, std::abs (levelDb (L, R, t + 0.01, t + 0.0344) - levelDb (L, R, t, t + 0.0244)));      // (four periods)
            std::printf ("  above 1 kHz: humming %.0f dB, open %.0f dB; opening makes it %.1f dB louder, by %.1f dB a hundredth of a second at most\n", shut, open, louder, step);
            check (shut < open - 8.0 && louder > 0.0 && louder < 12.0 && step < 1.5 && e->getRecoveryCount() == 0, "Voices, Nose: a hum opens into a vowel without a seam");
        }

        // g) Every control can be thrown under a held chord, the ones that call or send away the choir among them.
        {
            const std::vector<Control> controls = {
                { "Section",  0.0f, 16.0f, [] (EngineParameters& p, float v) { p.layers.voiceSection = (int) v; } },
                { "Stage",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceStage = v; } },
                { "Nose",     0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceNose = v; } },
                { "Singers",  1.0f, 6.0f, [] (EngineParameters& p, float v) { p.layers.voiceSingers = (int) v; } },
                { "Effort",   0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceEffort = v; } },
                { "Breath",   0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceBreath = v; } },
                { "Human",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceHuman = v; } },
                { "Variety",  0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceVibVariation = v; } },
                { "Size",    -1.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceSize = v; } },
                { "Mouth",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceMouth = v; } },
                { "Voices",   1.0f, 2.0f, [] (EngineParameters& p, float v) { p.layers.voiceGender = (int) v; } },
                { "Vowel",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.vowelB = Vowel::I; p.layers.vowelMorph = v; } } };
            const auto worst = thrown (controls, [&] { return choir (Vowel::A, 4, 0.6f); });
            std::printf ("  12 controls thrown from end to end and back: largest step %+.1f dB against the steady sound (%s), above 12 kHz %+.1f dB (%s)\n", worst.step, worst.stepName, worst.burst, worst.burstName);
            check (worst.recoveries == 0 && worst.step < 2.0 && worst.burst < 8.0, "Voices: every control of the choir moves under held notes without a click");
        }

        // h) The same choir at every sample rate.
        {
            double lo = 1e9, hi = -1e9; bool fine = true;
            for (const double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (rate); e->setParameters (choir (Vowel::A, 8, 0.9f), true);
                for (int i = 0; i < 4; ++i) e->noteOn ((NoteKey) (i + 1), chord[(size_t) i], 0.8f);
                std::vector<float> L ((size_t) (3.0 * rate)), R (L.size());
                for (size_t at = 0; at + 512 <= L.size(); at += 512) e->render (L.data() + at, R.data() + at, 512);
                double sum = 0.0;
                for (size_t i = L.size() / 3; i < L.size(); ++i) { fine = fine && std::isfinite (L[i]) && std::isfinite (R[i]); sum += (double) L[i] * L[i] + (double) R[i] * R[i]; }
                const double db = 10.0 * std::log10 (sum / (2.0 * (double) (L.size() - L.size() / 3)) + 1e-20);
                lo = std::min (lo, db); hi = std::max (hi, db); fine = fine && e->getRecoveryCount() == 0;
            }
            std::printf ("  from 44.1 to 192 kHz: %.1f to %.1f dB\n", lo, hi);
            check (fine && hi - lo < 2.0, "Voices: the choir sounds the same at every sample rate");
        }

        // i) The presets: the forty choirs of 0.7.0, eight for each genre, and with the ones that were voiced again for
        //    the choir (and the eighty-four that chant and the thirty held choirs of their voices, sections 31 and 32) each of
        //    them sounds and is as loud as all the others.
        {
            const auto& bank = factoryBank();
            std::map<std::string, int> genres;
            std::vector<size_t> ours; int late = 0; bool all = true;
            for (size_t i = 0; i < bank.size(); ++i)
            {
                const auto l = presets::parametersFrom (bank[i].text).layers;
                if (l.choirEngine == 1 && l.voiceModel == 1) ours.push_back (i);
                if (i >= 1080 && i < 1120) { ++late; ++genres[bank[i].genre]; all = all && bank[i].category == "Choirs" && l.voiceChant == 0 && ! ours.empty() && ours.back() == i; }
            }
            check (all && late == 40 && genres["Trance"] == 8 && genres["House"] == 8 && genres["Ambient"] == 8 && genres["Cinematic"] == 8 && genres["Pop"] == 8, "forty more choirs after the Acoustic Strings, eight for each genre");
            std::printf ("  the choir sings in %d presets\n", (int) ours.size());
            check (ours.size() == 291 && inLevel (ours) == (int) ours.size(), "every preset with the choir sounds, keeps clear of clipping and sits at -20 dB within 1 dB");
        }

        // j) What it costs, against the string machine in the same run.
        {
            auto machine = solinaPreset(); machine.fx = {}; machine.gate.on = false;
            auto four = machine; four.layers.choirEngine = 1; four.layers.xyY = 1.0f; four.layers.voiceSingers = 4;
            auto before = four; four.layers.voiceModel = 1;
            auto many = four; many.layers.voiceSection = 16; many.layers.voiceStage = 0.9f;
            constexpr double kTimes = 5.0;                                      // (about four)
            const auto loads = costs ({ machine, before, four, many }, 4.0, eightKeys, [&] (const std::vector<double>& c) { return c[3] < kTimes * c[0] && c[2] < 1.1 * c[1]; });
            std::printf ("  8 notes on the string machine %.2f %%, the four singers of 0.6.0 %.2f %%, four of today %.2f %%, with sixteen more on the stage %.2f %% of one core: %.2f times\n", loads[0], loads[1], loads[2], loads[3], loads[3] / loads[0]);
            check (loads[2] < 1.1 * loads[1], "Voices: four singers cost no more than they did");
            check (loads[3] < kTimes * loads[0], "Voices: sixteen more of them on the stage cost under five times the string machine");
        }
    }

    // =========================================================================
    // 31. The chants of that choir (0.8.0): short words, in Latin and in a language of our own, that everybody sings
    //     together and that are over by themselves: what is said, when, how loud and by whom, the verses that they
    //     make, and the robot that says them too.
    // =========================================================================
    if (section ("31", "The chants of the choir"))
    {
        auto choir = [] (int chant, int singers = 4, int behind = 0, float stage = 0.0f)
        {
            EngineParameters p;
            auto& a = p.engineA;
            a.cutoffHz = 16000.0f; a.filterEnvOctaves = 0.0f; a.velocitySens = 0.0f; a.driftAmount = 0.0f;
            a.ampAttack = 0.005f; a.ampDecay = 0.3f; a.ampSustain = 1.0f; a.ampRelease = 0.12f;
            p.ensemble.mix = 0.0f; p.layers.granularMix = 0.0f; p.master.driveDb = 0.0f; p.expression.voiceSpread = 0.6f;
            p.layers.choirEngine = 1; p.layers.voiceModel = 1; p.layers.xyY = 1.0f; p.layers.xyX = 0.0f; p.layers.choirAir = 0.0f; p.layers.voiceBreath = 0.2f;
            p.layers.voiceSingers = singers; p.layers.voiceSection = behind; p.layers.voiceStage = stage; p.layers.voiceChant = chant;
            return p;
        };
        auto numberOf = [] (const std::string& name) { int n = 0; while (n < kNumChants && name != kChants[n].name) ++n; return n + 1; };
        // What the newest note sings at this moment: its first syllable (0), its second one (1) or nothing (-1).
        auto syllableNow = [] (const JousimiesEngine& engine)
        {
            const PerNoteVoice* newest = nullptr;
            for (auto& v : engine.getVoices()) if (v.isActive() && (newest == nullptr || v.getAge() > newest->getAge())) newest = &v;
            return newest != nullptr ? newest->getSyllable() : -1;
        };
        // The words of a verse, in a row.
        auto verse = [&] (EngineParameters p, const std::vector<std::string>& words)
        {
            p.layers.voiceChant = numberOf (words[0]);
            for (size_t i = 1; i < words.size(); ++i) p.layers.voiceVerse[i - 1] = words[i].empty() ? 0 : numberOf (words[i]);
            return p;
        };
        // How loud a word is to the ear: its loudest fifth of a second, in dB (weighted as in ITU-R BS.1770, at 48 kHz).
        auto heard = [] (const std::vector<float>& L, const std::vector<float>& R, double from, double to)
        {
            const double b[2][3] = { { 1.53512485958697, -2.69169618940638, 1.19839281085285 }, { 1.0, -2.0, 1.0 } }, a[2][2] = { { -1.69065929318241, 0.73248077421585 }, { -1.99004745483398, 0.99007225036621 } };
            const size_t first = (size_t) (from * kSampleRate), n = std::min (L.size(), (size_t) (to * kSampleRate)) - first, window = (size_t) (0.2 * kSampleRate);
            std::vector<double> sum (n + 1, 0.0);
            double s[2][2][2] = {}, most = 1e-20;
            for (size_t i = 0; i < n; ++i)
            {
                sum[i + 1] = sum[i];
                for (int c = 0; c < 2; ++c)
                {
                    double v = (c == 0 ? L : R)[first + i];
                    for (int k = 0; k < 2; ++k) { const double y = b[k][0] * v + s[c][k][0]; s[c][k][0] = b[k][1] * v - a[k][0] * y + s[c][k][1]; s[c][k][1] = b[k][2] * v - a[k][1] * y; v = y; }
                    sum[i + 1] += v * v;
                }
                if (i + 1 >= window) most = std::max (most, sum[i + 1] - sum[i + 1 - window]);
            }
            return 10.0 * std::log10 (most / (double) window);
        };
        // When the level first rises over, and last falls below, so many dB under the loudest fiftieth of a second.
        auto rises = [&] (const std::vector<float>& L, const std::vector<float>& R, double under, double from = 0.0, double to = 10.0)
        {
            double top = -200.0, first = -1.0, last = -1.0;
            to = std::min (to, (double) L.size() / kSampleRate);
            for (double t = from; t + 0.02 <= to; t += 0.005) top = std::max (top, levelDb (L, R, t, t + 0.02));
            for (double t = from; t + 0.004 <= to; t += 0.001) if (levelDb (L, R, t, t + 0.004) > top - under) { if (first < 0.0) first = t + 0.002; last = t + 0.002; }
            return std::pair<double, double> (first, last);
        };
        // Keys that go down and up at their times, on one engine. (at, for so long, note, how hard)
        struct Key { double at, lasts; int note; float force = 0.8f; };
        auto tune = [] (JousimiesEngine& e, const std::vector<Key>& keys, double seconds, std::vector<float>& L, std::vector<float>& R, const std::function<void (double)>& also = {})
        {
            struct Event { double at; bool down; size_t key; };
            std::vector<Event> events;
            for (size_t k = 0; k < keys.size(); ++k) { events.push_back ({ keys[k].at, true, k }); events.push_back ({ keys[k].at + keys[k].lasts, false, k }); }
            // (keys that go down together do so in the order they stand in: who is the first note of a chord is theirs to say, not the sort's)
            std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.at < b.at || (a.at == b.at && ! a.down && b.down); });
            size_t next = 0; const double start = (double) L.size() / kSampleRate;
            render (e, seconds, L, R, [&] (double t)
            {
                for (; next < events.size() && events[next].at <= t - start + 1e-9; ++next)
                    if (events[next].down) e.noteOn ((NoteKey) (5000 + events[next].key), keys[events[next].key].note, keys[events[next].key].force); else e.noteOff ((NoteKey) (5000 + events[next].key));
                if (also) also (t - start);
            });
        };

        // How many consonants stand before the first vowel of a chant, or of one of its syllables.
        auto consonantsBefore = [] (int chant, int syllable = 0) { const auto& w = kChantWords[(size_t) (chant - 1)]; const int from = w.begins[syllable % w.syllables]; int n = from; while (n < w.count && ! isVowel (w.sound[n])) ++n; return n - from; };
        // Whether a rolled R is among them.
        auto rollsBefore = [] (int chant, int syllable = 0)
        {
            const auto& w = kChantWords[(size_t) (chant - 1)];
            for (int n = w.begins[syllable % w.syllables]; n < w.count && ! isVowel (w.sound[n]); ++n) if (w.sound[n] == Sound::R || w.sound[n] == Sound::Rr) return true;
            return false;
        };
        constexpr int kLatin = 48, kWords = 2 * kLatin, kAh = kWords + 1;       // (behind the words: the five vowels that are held)
        // Many short renders at a time, one on each core: job (which).
        auto together = [] (int jobs, const std::function<void (int)>& job)
        {
            std::atomic<int> next { 0 };
            std::vector<std::thread> pool;
            for (unsigned c = 0; c < std::max (1u, std::thread::hardware_concurrency()); ++c)
                pool.emplace_back ([&] { for (int k = next++; k < jobs; k = next++) job (k); });
            for (auto& thread : pool) thread.join();
        };

        // a) The list. 48 chants are the beginning of a Latin word, 48 are words of a language of our own, each with its
        //    meaning; those of two syllables are parted between them. The last five are vowels without a word. Whatever the
        //    settings and whoever plays, a mouth does one thing after the other, and comes to an end.
        {
            std::set<std::string> names; bool right = kNumChants == kWords + 5, ordered = true; int most = 0;
            for (int i = 0; i < kNumChants; ++i)
            {
                const std::string name = kChants[i].name, word = kChants[i].word;
                const int split = kChants[i].split;
                names.insert (name);
                right = right && isHeldVowel (i + 1) == (i >= kWords);
                if (i < kWords) right = right && (kChantWords[(size_t) i].syllables == 2) == (split > 0) && split < (int) name.size() && (split > 0) == (i % kLatin < 36) && (split == 0 || ((unsigned char) name[(size_t) split] & 0xc0) != 0x80) && ! word.empty();
                if (i < kLatin)
                {
                    right = right && word.size() >= name.size();
                    for (size_t k = 0; right && k < name.size(); ++k) right = std::tolower (name[k]) == std::tolower (word[k]);
                }
                Random chance;
                for (const int syllable : { -1, 0, 1 })
                    for (const float length : { 0.0f, 0.35f, 0.8f, 1.0f })
                        for (const float beat : { 0.0f, 0.03f, 0.25f, 1.0f })
                            for (const int how : { 0, 1, 2, 3 })                // nobody knows what comes; in time; from key to key; and right behind another word
                            {
                                const int before = consonantsBefore (i + 1, std::max (0, syllable));
                                const float rolls = rollsBefore (i + 1, std::max (0, syllable)) ? ChantPlan::kRollFirst : 0.0f;      // (a tongue that rolls before the first vowel takes that much longer, see t)
                                ChantCall call;
                                call.chant = i + 1; call.syllable = syllable; call.length = length; call.beat = beat;
                                call.next = how == 0 ? 0.0f : 0.6f; call.goesOn = how >= 2; call.joins = how == 3; call.phraseEnds = how == 1;
                                ChantPlan plan;
                                plan.make (call, 1.0f, [&] { return chance.nextBipolar(); });
                                const bool held = plan.holds();
                                plan.letGo (0.4f);
                                // (in a clipped Amen the nose opens for the N a hundredth of a second late: the breath comes first)
                                for (int g = 1; g < plan.size(); ++g) ordered = ordered && plan.moment (g) >= plan.moment (g - 1) - 0.015f;
                                ordered = ordered && held == (length > 0.99f) && plan.size() < ChantPlan::kMost && plan.over() > plan.moment (plan.size() - 1) && plan.over() < 3.0f && plan.firstVowelAt() <= ChantPlan::kFirstVowel + (float) std::max (0, before - 1) * ChantPlan::kFirstVowelMore + rolls + 0.001f;
                                most = std::max (most, plan.size());
                            }
            }
            std::printf ("  %d chants, at most %d things to do in one of them\n", kNumChants, most);
            check (right && names.size() == (size_t) kNumChants, "Chants: 48 beginnings of a Latin word, 48 words of a language of our own and five held vowels");
            check (ordered, "Chants: everything in them has its time, whatever the settings");
        }

        // b) A chant is there at once and over by itself, however long the key is held.
        {
            struct Said { double sound = 0.0, voice = 0.0, over = 0.0, rest = 0.0, thump = -200.0; int recoveries = 0; };
            std::vector<Said> said ((size_t) (2 * kWords));
            together ((int) said.size(), [&] (int k)
            {
                std::vector<float> L, R;
                auto& s = said[(size_t) k];
                s.recoveries = play ((k & 1) == 1 ? choir (1 + k / 2, 4, 8, 0.8f) : choir (1 + k / 2, 1), { 55 }, 1.2, L, R);
                s.sound = rises (L, R, 40.0).first;
                s.voice = rises (L, R, 10.0, 0.0, 0.25).first;             // (that of the first vowel: the second one may be louder)
                s.over  = rises (L, R, 30.0).second;
                s.rest  = levelDb (L, R, 1.0, 1.2) - levelDb (L, R, 0.02, 0.4);
                // (what a group does under its voices: the loudest hundredth of a second below 90 Hz, against the word while it sounds.
                //  Air that stands behind a tongue must not come out through neck and cheeks as that tongue lets go.)
                if ((k & 1) == 0) return;
                std::vector<float> x (L.size());
                for (size_t i = 0; i < x.size(); ++i) x[i] = 0.5f * (L[i] + R[i]);
                const auto low = lowpassed (x, 90.0);
                std::vector<double> sum (low.size() + 1, 0.0);
                for (size_t i = 0; i < low.size(); ++i) sum[i + 1] = sum[i] + (double) low[i] * (double) low[i];
                const size_t window = (size_t) (0.01 * kSampleRate);
                double most = 0.0;
                for (size_t i = 0; i + window < sum.size(); i += 48) most = std::max (most, (sum[i + window] - sum[i]) / (double) window);
                const auto sounds = rises (L, R, 30.0);
                s.thump = 10.0 * std::log10 (most + 1e-18) - levelDb (L, R, sounds.first, sounds.second);
            });
            double sound = 0.0, latest[3] = { 0.0, 0.0, 0.0 }, longest = 0.0, shortest = 1e9, rest = -200.0, thump = -200.0; int recoveries = 0; std::string mute, late[3], slow, thumps;      // latest: with no consonant before it (the voice grows out of the breath), after one, after two
            for (size_t k = 0; k < said.size(); ++k)
            {
                const auto& s = said[k]; const char* name = kChants[k / 2].name;
                const size_t stand = (size_t) std::min (2, consonantsBefore (1 + (int) k / 2));
                if (s.sound > sound)         { sound = s.sound; mute = name; }
                if (s.voice > latest[stand]) { latest[stand] = s.voice; late[stand] = name; }
                if (s.over > longest)      { longest = s.over; slow = name; }
                if (s.thump > thump)       { thump = s.thump; thumps = name; }
                shortest = std::min (shortest, s.over); rest = std::max (rest, s.rest); recoveries += s.recoveries;
            }
            std::printf ("  something is heard after %.0f ms at the latest (%s), the voice after %.0f ms (%s), with two consonants before it after %.0f ms (%s), with none after %.0f ms (%s); a chant is over after %.0f to %.0f ms (%s); what is left after a second: %.0f dB\n", 1000.0 * sound, mute.c_str(),
                         1000.0 * latest[1], late[1].c_str(), 1000.0 * latest[2], late[2].c_str(), 1000.0 * latest[0], late[0].c_str(), 1000.0 * shortest, 1000.0 * longest, slow.c_str(), rest);
            check (recoveries == 0 && sound < 0.06 && latest[1] < 0.13 && latest[2] < 0.165 && latest[0] < 0.15, "Chants: they are heard at once, and the voice is there as soon as the consonant is said");
            std::printf ("  under a group's voices, below 90 Hz: the loudest hundredth of a second is %+.1f dB against the word itself (%s)\n", thump, thumps.c_str());
            check (thump < 6.0, "Chants: nothing thumps under a word as a group lets go of a K or rolls an R");
            check (longest < 1.0 && shortest > 0.12 && rest < -45.0, "Chants: over by themselves in less than a second, though the key is held");
        }

        // c) All of them are equally loud, low and high.
        {
            constexpr int kNotes = 7;
            std::vector<double> level ((size_t) (kNumChants * kNotes)), mean ((size_t) kNumChants, 0.0);
            together ((int) level.size(), [&] (int k)
            {
                std::vector<float> L, R;
                play (choir (1 + k / kNotes, 4, 4, 0.6f), { 43 + 6 * (k % kNotes) }, 0.7, L, R);
                level[(size_t) k] = heard (L, R, 0.0, 0.7);
            });
            for (size_t k = 0; k < level.size(); ++k) mean[k / kNotes] += level[k] / kNotes;
            const size_t softest = (size_t) (std::min_element (level.begin(), level.end()) - level.begin()), loudest = (size_t) (std::max_element (level.begin(), level.end()) - level.begin());
            const double lo = level[softest], hi = level[loudest];
            std::vector<double> sorted = mean; std::sort (sorted.begin(), sorted.end());
            const double middle = sorted[sorted.size() / 2];
            std::printf ("  the 101 chants: %+.1f to %+.1f dB from the middle; single notes of them from G2 to G5 %+.1f (%s, key %d) to %+.1f dB (%s, key %d)\n", sorted.front() - middle, sorted.back() - middle,
                         lo - middle, kChants[softest / kNotes].name, 43 + 6 * (int) (softest % kNotes), hi - middle, kChants[loudest / kNotes].name, 43 + 6 * (int) (loudest % kNotes));
            check (sorted.back() - sorted.front() < 4.0 && hi - lo < 10.0, "Chants: all equally loud, low and high");
        }

        // d) Pace. On the beat the second vowel stands where the beat is, faster than anybody speaks it does not go; free
        //    it does not ask what time it is. (The chant is Pace: before its "che" there is a moment of silence.)
        {
            auto second = [&] (int pace, double bpm)
            {
                auto p = choir (numberOf ("Pace"), 1); p.layers.voiceHuman = 0.0f; p.layers.voiceBreath = 0.0f; p.layers.voiceChantPace = pace;
                double sum = 0.0;
                for (int k = 0; k < 6; ++k)
                {
                    auto e = std::make_unique<JousimiesEngine>();
                    e->prepare (kSampleRate); e->setParameters (p, true); e->setTransport (bpm, 0.0, true);
                    std::vector<float> L, R;
                    for (int j = 0; j < k; ++j) { e->noteOn (100 + j, 30, 0.01f); e->noteOff (100 + j); }        // (another throw of the dice each time)
                    render (*e, 5.0, L, R);
                    L.clear(); R.clear();
                    e->noteOn (1, 57, 0.8f);
                    render (*e, 1.2, L, R);
                    for (size_t i = 0; i < L.size(); ++i) L[i] = 0.5f * (L[i] + R[i]);
                    const auto x = lowpassed (L, 1200.0);                       // (the hiss of the "ch" is left out)
                    double top = -200.0, at = 0.0;
                    for (double t = 0.0; t < 1.0; t += 0.002) top = std::max (top, levelDb (x, x, t, t + 0.01));
                    for (double t = 0.12; t < 1.0 && at <= 0.0; t += 0.001) if (levelDb (x, x, t, t + 0.006) < top - 18.0) at = t;           // (the first vowel is over ...)
                    while (at < 1.0 && levelDb (x, x, at, at + 0.006) < top - 10.0) at += 0.001;                                               // (... and there is the second one)
                    sum += at + 0.003;
                }
                return sum / 6.0;
            };
            double off = 0.0; std::string line;
            for (const auto& [pace, bpm] : std::vector<std::pair<int, double>> { { 3, 80.0 }, { 4, 100.0 }, { 5, 120.0 }, { 6, 120.0 }, { 6, 90.0 }, { 2, 60.0 } })
            {
                const double beat = chantBeats (pace) * 60.0 / bpm, is = second (pace, bpm);
                off = std::max (off, std::abs (is - beat));
                char text[64]; std::snprintf (text, sizeof text, " %s at %.0f: %.0f of %.0f ms,", kChantPaceNames[pace], bpm, 1000.0 * is, 1000.0 * beat); line += text;
            }
            const double free = second (0, 120.0), again = second (0, 70.0), fastest = second (1, 174.0);
            std::printf ("  the second vowel comes on the beat:%s free after %.0f and %.0f ms, at the fastest %.0f ms\n", line.c_str(), 1000.0 * free, 1000.0 * again, 1000.0 * fastest);
            check (off < 0.035, "Chants, Pace: the second vowel stands on the beat");
            check (std::abs (free - again) < 0.012 && free > 0.24 && free < 0.55 && fastest > 0.11 && fastest < free, "Chants, Pace: free it does not hang on the tempo, and nobody has to speak faster than they can");
        }

        // e) Length: from clipped to long, and at the top the last syllable lasts as long as the key, its last consonants
        //    after that.
        {
            double before = 0.0; bool longer = true; std::string line;
            for (const float length : { 0.0f, 0.35f, 0.7f, 0.85f, 0.97f })
            {
                auto p = choir (numberOf ("Domi"), 4); p.layers.voiceChantLength = length;
                std::vector<float> L, R;
                play (p, { 52 }, 2.0, L, R);
                const double is = rises (L, R, 25.0).second;
                longer = longer && is > before + 0.015; before = is;
                char text[32]; std::snprintf (text, sizeof text, " %.0f", 1000.0 * is); line += text;
            }
            double end[2], sounding = 0.0;
            for (const bool two : { false, true })
            {
                auto p = choir (numberOf (two ? "Domi" : "Rex"), 4); p.layers.voiceChantLength = 1.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L, R; double falls = 0.0;
                tune (*e, { { 0.0, 2.0, 52 }, { 4.0, 2.0, 57 }, { 8.0, 2.0, 60 }, { 12.0, 2.0, 55 } }, 16.0, L, R);
                end[two ? 1 : 0] = rises (L, R, 30.0, 0.0, 4.0).second;
                for (int k = 0; k < 4; ++k) falls += (levelDb (L, R, 4.0 * k + 1.5, 4.0 * k + 1.9) - levelDb (L, R, 4.0 * k + (two ? 0.4 : 0.15), 4.0 * k + (two ? 0.8 : 0.55))) / 4.0;
                sounding = std::min (sounding, falls);
                check (e->getNumActiveVoices() == 0 && e->getRecoveryCount() == 0, two ? "Chants, Length: nothing is left after a held Domi" : "Chants, Length: nothing is left after a held Rex");
            }
            auto p = choir (numberOf ("Domi"), 4); p.layers.voiceChantLength = 1.0f;
            std::vector<float> L, R;
            play (p, { 52 }, 1.4, L, R, 0.05);
            const double tapped = rises (L, R, 25.0).second;
            std::printf ("  Domi lasts%s ms from clipped to long; held for 2 s with Length at the top it ends after %.2f s, Rex with its X after %.2f s (the vowel %.1f dB down by then); tapped it lasts %.0f ms\n", line.c_str(), end[1], end[0], sounding, 1000.0 * tapped);
            check (longer, "Chants, Length: a syllable lasts longer from clipped to long");
            check (end[1] > 1.98 && end[1] < 2.35 && end[0] > 2.05 && end[0] < 2.45 && sounding > -4.0, "Chants, Length: at the top the last syllable lasts as long as the key");
            check (tapped > 0.27 && tapped < 0.9, "Chants, Length: a key that is only tapped still sings the whole chant");
        }

        // f) Whose turn it is. A key sings the whole chant or, with One syllable, the next one of it: the keys of a chord the
        //    same, and after a second of rest the chant begins again. The notes of a Bowshots phrase always take turns.
        {
            auto p = choir (numberOf ("Resu"), 1);
            auto sung = [&] (JousimiesEngine& e, const std::vector<int>& notes, double seconds)       // what the newest note sings, as it is heard: "0", "1", "01"
            {
                std::string said; std::vector<float> L, R;
                NoteKey key = 1000;
                double next = 0.0; size_t n = 0;
                render (e, seconds, L, R, [&] (double t)
                {
                    if (n < notes.size() && t >= next) { e.noteOn (key++, notes[n++], 0.8f); next += 0.01; }       // (the keys of a chord, a hundredth of a second apart)
                    const int s = syllableNow (e);
                    if (s >= 0 && (said.empty() || said.back() != (char) ('0' + s))) said += (char) ('0' + s);
                });
                while (key > 1000) e.noteOff (--key);
                return said;
            };
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            auto whole = sung (*e, { 57 }, 0.9) + " ";
            whole += sung (*e, { 57, 61, 64 }, 0.9);
            p.layers.voiceChantKeys = 1; e->setParameters (p, true);
            std::vector<float> L, R;
            render (*e, 1.5, L, R);
            std::string turns;
            for (const auto& keys : std::vector<std::vector<int>> { { 57 }, { 59 }, { 60, 64, 67 }, { 62 }, { 64 } }) turns += sung (*e, keys, 0.4) + " ";
            render (*e, 1.5, L, R);
            turns += "rest " + sung (*e, { 57 }, 0.4);
            turns += " " + sung (*e, { 57 }, 0.4);
            // (every key of one chord, not only the last one)
            render (*e, 1.5, L, R);
            sung (*e, { 57 }, 0.4);
            bool same = true; int heardVoices = 0;
            for (int i = 0; i < 3; ++i) { e->noteOn (10 + i, 60 + 4 * i, 0.8f); render (*e, 0.01, L, R); }
            render (*e, 0.05, L, R);
            for (auto& v : e->getVoices()) if (v.isActive() && v.isHeld()) { ++heardVoices; same = same && v.getSyllable() == 1; }
            for (int i = 0; i < 3; ++i) e->noteOff (10 + i);
            std::printf ("  whole chants: %s; one syllable a key: %s\n", whole.c_str(), turns.c_str());
            check (whole == "01 01", "Chants, Each key: a key sings the whole chant");
            check (turns == "0 1 0 1 0 rest 0 1" && same && heardVoices == 3, "Chants, Each key: or one syllable after the other, a chord the same one, and anew after a rest");

            // (a phrase: every step of it has its syllable, the notes of one step the same)
            auto b = choir (numberOf ("Resu"), 1);
            b.bowshots.on = 1; b.bowshots.phrase = 749; b.bowshots.length = 0.25f;         // (Uptown Uplift: 24 chords and single notes in four bars)
            auto f = std::make_unique<JousimiesEngine>();
            f->prepare (kSampleRate); f->setParameters (b, true); f->setTransport (120.0, 0.0, false);
            std::string phrase; bool together = true; int lastOne = -1;
            L.clear(); R.clear();
            f->noteOn (1, 48, 0.9f);
            render (*f, 6.0, L, R, [&] (double)
            {
                const int s = syllableNow (*f);
                if (s >= 0 && s != lastOne) phrase += (char) ('0' + s);
                lastOne = s;
                std::set<int> now;
                for (auto& v : f->getVoices()) if (v.isActive() && v.isHeld() && v.getSyllable() >= 0) now.insert (v.getSyllable());
                together = together && now.size() <= 1;
            });
            bool alternates = ! phrase.empty() && phrase[0] == '0';
            for (size_t i = 1; i < phrase.size(); ++i) alternates = alternates && phrase[i] != phrase[i - 1];
            std::printf ("  a Bowshots phrase sings %s\n", phrase.c_str());
            check (alternates && together && phrase.size() > 14, "Chants: a Bowshots phrase sings the syllables in turn");
        }

        // g) A verse. Every key, or every chord, sings its next word; places that are left empty are passed over. After four
        //    seconds of rest it begins again, and so it does when a song starts and when another sound is chosen.
        {
            const auto p = verse (choir (1, 1), { "Kyri", "", "Domi", "", "Pace", "", "", "Amen" });        // (the places 0, 2, 4 and 7)
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true); e->setTransport (120.0, 0.0, false);
            std::vector<float> L, R;
            std::string said;
            auto chord = [&] (const std::vector<int>& notes, double seconds)      // what all of its keys sing
            {
                std::vector<Key> keys; std::set<int> now;
                for (size_t i = 0; i < notes.size(); ++i) keys.push_back ({ 0.01 * (double) i, 0.3, notes[i] });
                tune (*e, keys, seconds, L, R, [&] (double t) { if (t > 0.2 && t < 0.25) for (auto& v : e->getVoices()) if (v.isActive() && v.isHeld()) now.insert (v.getTurn()); });
                for (const int n : now) said += (char) ('0' + n);
                said += now.size() == 1 ? "" : "?";
            };
            chord ({ 57 }, 0.6); chord ({ 57 }, 0.6); chord ({ 57, 60, 64 }, 0.6); chord ({ 59 }, 2.0); chord ({ 55, 62 }, 0.6); chord ({ 55 }, 4.6);
            said += " rest "; chord ({ 57 }, 0.6); chord ({ 59 }, 0.6);
            said += " song "; e->setTransport (120.0, 0.0, true); chord ({ 57 }, 0.6); chord ({ 59 }, 0.6);
            said += " sound "; e->beginVerse(); chord ({ 57 }, 0.6); chord ({ 59 }, 0.6);
            std::printf ("  a verse of four words sings %s\n", said.c_str());
            check (said == "024702 rest 02 song 02 sound 02", "Chants, a verse: every key or chord sings the next word, and after a rest it begins again");

            // (no word is ever cut off: keys that are tapped quicker than anybody sings, and every word is sung to its end)
            auto q = verse (choir (1, 1), { "Kyri", "Domi", "Pace", "Amen", "Lumi", "Resu", "Incar", "Stella" });
            auto f = std::make_unique<JousimiesEngine>();
            f->prepare (kSampleRate); f->setParameters (q, true);
            std::vector<Key> keys;
            for (int i = 0; i < 16; ++i) keys.push_back ({ 0.25 * i, 0.06, 50 + (i * 5) % 12 });
            std::map<NoteKey, std::set<int>> syllables;
            L.clear(); R.clear();
            tune (*f, keys, 6.0, L, R, [&] (double) { for (auto& v : f->getVoices()) if (v.isActive() && v.getSyllable() >= 0) syllables[v.getKey()].insert (v.getSyllable()); });
            int complete = 0; for (const auto& [key, both] : syllables) complete += both.size() == 2 ? 1 : 0;
            std::printf ("  of sixteen words tapped a quarter of a second apart %d are sung to the end\n", complete);
            check (complete == 16 && f->getNumActiveVoices() == 0 && f->getRecoveryCount() == 0, "Chants, a verse: a word is sung to its end, however quickly the next one comes");
        }

        // h) A line. Whoever holds each key until the next one hears one line without holes; whoever lets go early hears the
        //    words apart. A single singer stands in the middle and stays there, the notes of a chord keep their sides.
        {
            const std::vector<std::string> words = { "Dona", "Lumi", "Stella", "Ave", "Glori", "Domi", "Regna", "Amen" };
            auto line = [&] (double lasts, int singers, std::vector<float>& L, std::vector<float>& R)
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (verse (choir (1, singers), words), true);
                std::vector<Key> keys;
                for (int i = 0; i < 8; ++i) keys.push_back ({ 0.8 * i, lasts, std::array<int, 8> { 57, 60, 59, 62, 60, 57, 55, 57 }[(size_t) i] });
                tune (*e, keys, 6.8, L, R);
            };
            // (the softest 40 ms around the second to the fourth key, against the words)
            auto hole = [&] (const std::vector<float>& L, const std::vector<float>& R)
            {
                double least = 200.0;
                for (int i = 2; i < 4; ++i) for (double t = 0.8 * i - 0.12; t < 0.8 * i + 0.06; t += 0.01) least = std::min (least, levelDb (L, R, t, t + 0.04));
                return least - levelDb (L, R, 0.8, 3.2);
            };
            std::vector<float> L, R, Ls, Rs; double sides = 0.0;
            line (0.81, 1, L, R); line (0.35, 1, Ls, Rs);
            for (int i = 0; i < 8; ++i) sides = std::max (sides, std::abs (20.0 * std::log10 (rms (L, 0.8 * i + 0.1, 0.8 * i + 0.6) / rms (R, 0.8 * i + 0.1, 0.8 * i + 0.6))));
            const double joined = hole (L, R), apart = hole (Ls, Rs);

            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (verse (choir (1, 1), words), true);
            std::vector<Key> keys; std::map<int, std::set<int>> places; std::vector<float> l, r;
            for (int i = 0; i < 6; ++i) for (int k = 0; k < 3; ++k) keys.push_back ({ 0.8 * i, 0.81, std::array<int, 3> { 52, 57, 64 }[(size_t) k] });
            double low = 0.0, lowest = 1e9, highest = -1e9;
            tune (*e, keys, 5.4, l, r);
            for (int i = 0; i < 6; ++i)
            {
                low = 10.0 * std::log10 (power (l, 0.8 * i + 0.15, 0.4, hzOf (57), 12) / power (r, 0.8 * i + 0.15, 0.4, hzOf (57), 12));      // (the second note of the chord, by its lowest overtone)
                lowest = std::min (lowest, low); highest = std::max (highest, low);
            }
            std::printf ("  between two words of a line the level falls by %.0f dB at most, of keys let go early by %.0f; one singer is never more than %.1f dB off the middle; the second note of a chord stands %+.1f to %+.1f dB to the left\n", -joined, -apart, sides, lowest, highest);
            check (joined > -26.0 && apart < -36.0, "Chants, a line: from key to key there is no hole, and keys that are let go early leave their gaps");
            check (sides < 1.5 && lowest > 0.4 && highest - lowest < 3.0, "Chants, a line: a single singer stands in the middle, and the notes of a chord keep their sides");
        }

        // i) A bend moves one note of a held chant, and only that note; nothing is spoken again.
        {
            auto p = choir (numberOf ("Domi"), 1); p.layers.voiceHuman = 0.0f; p.layers.voiceVibVariation = 0.0f; p.expression.choirVibratoCents = 0.0f; p.layers.voiceChantLength = 1.0f;
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true);
            e->noteOn (1, 52, 0.8f); e->noteOn (2, 59, 0.8f);
            std::vector<float> L, R; int changes = 0, was = -1;
            render (*e, 3.0, L, R, [&] (double t)
            {
                if (t > 1.0) e->setNotePitchBend (2, (float) std::min (4.0, 20.0 * (t - 1.0)));
                const int s = syllableNow (*e);
                if (t > 0.9 && s != was) ++changes;
                was = s;
            });
            const double stays = 10.0 * std::log10 (power (L, 2.0, 0.4, hzOf (52), 6) / power (L, 0.55, 0.4, hzOf (52), 6)), moved = 10.0 * std::log10 (power (L, 2.0, 0.4, hzOf (63), 6) / power (L, 2.0, 0.4, hzOf (59), 6));
            double dip = 1e9; const double held = levelDb (L, R, 0.55, 0.95);
            for (double t = 0.95; t < 2.5; t += 0.01) dip = std::min (dip, levelDb (L, R, t, t + 0.12) - held);       // (longer than two low overtones of the notes take to beat with each other)
            std::printf ("  a slide of a third on one of two notes: the other one %+.1f dB, the new pitch %.0f dB over the old one, the level never %.1f dB down\n", stays, moved, -dip);
            check (changes <= 1 && std::abs (stays) < 4.0 && moved > 20.0 && dip > -6.0, "Chants: a slide bends its note without a new syllable");
        }

        // j) Every chant is a performance of its own: no two repeats are the same, and none of them falls out of the row.
        //    And the first word of a pair of syllables is not sung like the second: where one of them leads, it is louder.
        {
            double alike = 0.0, spread = 0.0;
            for (const bool many : { false, true })
            {
                auto p = many ? choir (numberOf ("Lumi"), 4, 8, 0.8f) : choir (numberOf ("Lumi"), 1);
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L, R;
                std::vector<double> levels;
                for (int k = 0; k < 10; ++k)
                {
                    e->noteOn (k + 1, 55, 0.8f); render (*e, 0.1, L, R); e->noteOff (k + 1); render (*e, 0.7, L, R);
                    levels.push_back (heard (L, R, 0.8 * k, 0.8 * k + 0.8));
                }
                spread = std::max (spread, *std::max_element (levels.begin(), levels.end()) - *std::min_element (levels.begin(), levels.end()));
                const size_t n = (size_t) (0.45 * kSampleRate), step = (size_t) (0.8 * kSampleRate);
                for (int a = 0; a < 10; ++a)
                    for (int b = a + 1; b < 10; ++b)
                    {
                        double aa = 1e-20, bb = 1e-20, ab = 0.0;
                        for (size_t i = 0; i < n; ++i) { const double x = L[(size_t) a * step + i], y = L[(size_t) b * step + i]; aa += x * x; bb += y * y; ab += x * y; }
                        alike = std::max (alike, ab / std::sqrt (aa * bb));
                    }
            }
            std::printf ("  ten repeats: two of them have %.2f in common at most; from the softest to the loudest %.1f dB\n", alike, spread);
            check (alike < 0.93 && spread < 5.0, "Chants: no two repeats are the same, and they are equally loud");
        }

        // k) A vowel without a word lasts as long as its key, whatever Length says: it grows out of the breath, goes on evenly
        //    and is let go.
        {
            struct Held { double comes = 0.0, goes = 0.0, tapped = 0.0, range = 0.0; int left = 0; };
            constexpr int kNotes[] = { 45, 57, 69 };
            std::vector<Held> all (15);
            together ((int) all.size(), [&] (int k)
            {
                auto& h = all[(size_t) k];
                auto p = choir (kAh + k / 3, 1); p.layers.voiceChantLength = 0.0f;
                std::vector<float> L, R, l, r;
                h.left = play (p, { kNotes[k % 3] }, 3.2, L, R, 2.0) + play (p, { kNotes[k % 3] }, 1.4, l, r, 0.05);
                h.comes = rises (L, R, 15.0).first; h.goes = rises (L, R, 30.0).second; h.tapped = rises (l, r, 25.0).second;
                double lo = 1e9, hi = -1e9;
                for (double t = 0.4; t < 1.8; t += 0.05) { const double db = levelDb (L, R, t, t + 0.2); lo = std::min (lo, db); hi = std::max (hi, db); }
                h.range = hi - lo;
            });
            Held most, least { 1e9, 1e9, 1e9, 1e9, 0 }; int left = 0;
            for (const auto& h : all)
            {
                most  = { std::max (most.comes, h.comes), std::max (most.goes, h.goes), std::max (most.tapped, h.tapped), std::max (most.range, h.range), 0 };
                least = { std::min (least.comes, h.comes), std::min (least.goes, h.goes), std::min (least.tapped, h.tapped), 0.0, 0 };
                left += h.left;
            }
            std::printf ("  the held vowels: there after %.0f to %.0f ms, held for 2 s they end after %.2f to %.2f s, tapped after %.0f to %.0f ms; the level goes up and down by %.1f dB at most\n", 1000.0 * least.comes, 1000.0 * most.comes, least.goes, most.goes, 1000.0 * least.tapped, 1000.0 * most.tapped, most.range);
            check (left == 0 && most.comes < 0.14 && least.goes > 1.98 && most.goes < 2.4 && least.tapped > 0.1 && most.tapped < 0.6, "Chants, held vowels: they last as long as the key");
            check (most.range < 9.0, "Chants, held vowels: they go on evenly");

            // (the vibrato of somebody who sings alone: none where the setting is at nothing, that of the voice where it starts, and a wide one at its end)
            std::array<double, 3> swings {};
            together (3, [&] (int k)
            {
                auto p = choir (kAh + 4, 1); p.layers.voiceType = 7; p.expression.choirVibratoCents = k == 0 ? 0.0f : k == 1 ? 8.0f : 20.0f;
                std::vector<float> L, R; play (p, { 69 }, 2.4, L, R);
                const auto x = lowpassed (std::vector<float> (L.begin() + (long) (0.6 * kSampleRate), L.begin() + (long) (2.2 * kSampleRate)), 600.0);
                std::vector<double> times, cents;
                for (size_t n = 800; n + 800 < x.size(); ++n) if (x[n - 1] < 0.0f && x[n] >= 0.0f) times.push_back ((double) n - 1.0 + (double) x[n - 1] / ((double) x[n - 1] - (double) x[n]));
                for (size_t n = 0; n + 8 < times.size(); ++n) cents.push_back (1200.0 * std::log2 (8.0 * kSampleRate / (hzOf (69) * (times[n + 8] - times[n]))));
                std::sort (cents.begin(), cents.end());
                if (! cents.empty()) swings[(size_t) k] = 0.5 * (cents[cents.size() * 95 / 100] - cents[cents.size() * 5 / 100]);
            });
            std::printf ("  a soprano's vibrato: %.0f cents either way with the setting at nothing, %.0f where it starts, %.0f at its end\n", swings[0], swings[1], swings[2]);
            check (swings[0] < 30.0 && swings[1] > 40.0 && swings[2] > 1.3 * swings[1], "Chants, held vowels: the vibrato goes from a straight tone to a wide one");
        }

        // q) Voice type: By note every key is sung by a voice that is at home there, or one of the seven takes them all. Each of
        //    them is as loud on the keys it is at home on as whoever sings them by note, alone and in a choir; what it cannot
        //    reach the next one sings, so no key is silent; and two neighbours are further apart on the same notes than two
        //    performances of one of them. A choir that sings no chant does not know them.
        {
            const std::vector<std::string> words = { "Dona", "Lumi", "Stella", "Ave", "Glori", "Domi", "Regna", "Amen" };
            constexpr int kJobs = 4 * kNumChantVoices;
            std::array<double, kJobs> level {}; std::atomic<int> recoveries { 0 };
            together (kJobs, [&] (int k)
            {
                const int type = 1 + k / 4; const bool byNote = (k & 1) != 0, many = (k & 2) != 0;
                auto p = verse (many ? choir (1, 4, 4, 0.6f) : choir (1, 1), words);
                p.layers.voiceType = byNote ? 0 : type; p.layers.voiceGender = byNote ? (kChantVoices[type - 1].woman ? 2 : 1) : 0;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<Key> keys; std::vector<float> L, R;
                for (int i = 0; i < 12; ++i) keys.push_back ({ 0.8 * i, 0.4, (int) kChantVoices[type - 1].from + 4 + (i * 5) % 12 });
                tune (*e, keys, 9.6, L, R);
                for (int i = 0; i < 12; ++i) level[(size_t) k] += heard (L, R, 0.8 * i, 0.8 * i + 0.8) / 12.0;
                recoveries += e->getRecoveryCount();
            });
            double least = 1e9, most = -1e9;
            for (int k = 0; k < kJobs; k += 2) { least = std::min (least, level[(size_t) k] - level[(size_t) k + 1]); most = std::max (most, level[(size_t) k] - level[(size_t) k + 1]); }

            // (every third key from the lowest C to the highest, a held Ah)
            constexpr int kKeys = 21;
            std::array<std::array<double, kKeys>, kNumVoiceTypes> sung {};
            together (kNumVoiceTypes, [&] (int type)
            {
                auto p = choir (kAh, 1); p.layers.voiceType = type;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<Key> keys; std::vector<float> L, R;
                for (int i = 0; i < kKeys; ++i) keys.push_back ({ 0.8 * i, 0.5, 36 + 3 * i });
                tune (*e, keys, 0.8 * kKeys, L, R);
                for (int i = 0; i < kKeys; ++i) sung[(size_t) type][(size_t) i] = heard (L, R, 0.8 * i, 0.8 * i + 0.8);
                recoveries += e->getRecoveryCount();
            });
            double softest = 1e9;
            for (const auto& row : sung) for (int i = 0; i < kKeys; ++i) softest = std::min (softest, row[(size_t) i] - sung[0][(size_t) i]);

            // (what a throat sounds like: the level in fourteen bands from 300 Hz to 7 kHz, over eight words on four keys that both of
            //  two neighbours have. Another performance of the same voice: a few words of theirs came before)
            auto colour = [&] (int type, int key, int turn)
            {
                auto p = verse (choir (1, 1), words); p.layers.voiceType = type;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<Key> keys; std::vector<float> L, R;
                for (int i = 0; i < turn; ++i) keys.push_back ({ 0.7 * i, 0.4, key });
                if (turn > 0) { tune (*e, keys, 0.7 * turn, L, R); keys.clear(); L.clear(); R.clear(); }
                for (int i = 0; i < 16; ++i) keys.push_back ({ 0.7 * i, 0.4, key + (i * 5) % 4 });
                tune (*e, keys, 11.4, L, R);
                std::array<double, 14> bands {}; double all = 0.0;
                for (int i = 0; i < 16; ++i)
                {
                    const auto s = powerSpectrum (L, 0.7 * i);
                    for (size_t b = 0; b < bands.size(); ++b)
                        for (size_t bin = (size_t) (300.0 * std::pow (2.0, 0.325 * (double) b) / kSampleRate * 32768.0); bin < (size_t) (300.0 * std::pow (2.0, 0.325 * (double) (b + 1)) / kSampleRate * 32768.0); ++bin) { bands[b] += s[bin]; all += s[bin]; }
                }
                for (auto& b : bands) b = 10.0 * std::log10 (b / all);
                return bands;
            };
            std::array<std::array<double, 14>, 3 * (kNumChantVoices - 1)> colours {};
            together ((int) colours.size(), [&] (int k)
            {
                const int a = 1 + k / 3, key = (int) (0.5f * (kChantVoices[a].from + kChantVoices[a - 1].to)) - 2;
                colours[(size_t) k] = colour (k % 3 == 2 ? a + 1 : a, key, k % 3 == 1 ? 8 : 0);       // (eight words: the verse stands where it stood)
            });
            std::string line; double closest = 1e9, alike = 0.0;
            for (int a = 0; a + 1 < kNumChantVoices; ++a)
            {
                auto between = [&] (int x, int y) { double sum = 0.0; for (size_t b = 0; b < 14; ++b) sum += std::pow (colours[(size_t) (3 * a + x)][b] - colours[(size_t) (3 * a + y)][b], 2.0) / 14.0; return std::sqrt (sum); };
                const double other = between (0, 2), same = between (0, 1);
                closest = std::min (closest, other / same); alike = std::max (alike, same);
                char text[64]; std::snprintf (text, sizeof text, " %.1f (%.1f)", other, same); line += text;
            }
            auto held = [&] (int who) { auto p = choir (0, 4, 4, 0.6f); p.layers.voiceType = who; p.layers.voiceRegister = who % kNumChantRegisters; std::vector<float> L, R; play (p, { 48, 55, 64 }, 1.0, L, R); return L; };
            const bool untouched = held (0) == held (3) && held (0) == held (7);
            std::printf ("  the seven voices are %+.1f to %+.1f dB as loud as whoever sings by note; the softest key %+.1f dB against that; from one to the next%s dB (two performances of one)\n", least, most, softest, line.c_str());
            check (recoveries == 0 && least > -2.0 && most < 2.0, "Chants, Voice type: all of them are equally loud");
            check (softest > -9.0, "Chants, Voice type: no key is silent");
            check (closest > 1.3, "Chants, Voice type: neighbours sound different on the same notes");
            check (untouched, "Chants, Voice type: a choir on a vowel does not know it, nor a register");
        }

        // r) Register. From key to key no voice breaks: the level goes on, in every register. The chest voice has more overtones
        //    than the head voice, and falsetto fewer still; a whistle is next to nothing but its note; and vocal fry begins with
        //    single pulses, which turn into the voice.
        {
            struct Line { int type, from, to; ChantRegister with; };
            std::vector<Line> lines;
            for (const auto with : { ChantRegister::byNote, ChantRegister::chest, ChantRegister::mixed, ChantRegister::head, ChantRegister::falsetto })
                { lines.push_back ({ 3, 46, 74, with }); lines.push_back ({ 7, 58, 88, with }); }
            constexpr int kTimes = 5;                    // (no two performances of a note are equally loud)
            std::vector<std::vector<double>> level (lines.size());
            std::vector<double> ground (lines.size(), 0.0), top (lines.size(), 0.0);           // (over the middle keys of each voice: the ground tone against the first overtone, and all above 2 kHz against the whole)
            auto shares = [] (const std::vector<float>& x, double from, double hz)
            {
                const auto s = powerSpectrum (x, from);
                double one = 1e-20, two = 1e-20, high = 1e-20, all = 1e-20;
                for (size_t bin = 40; bin < s.size(); ++bin)
                {
                    const double f = (double) bin * kSampleRate / 32768.0;
                    all += s[bin]; high += f > 2000.0 ? s[bin] : 0.0; one += f < 1.5 * hz ? s[bin] : 0.0; two += f >= 1.5 * hz && f < 2.5 * hz ? s[bin] : 0.0;
                }
                return std::array<double, 3> { 10.0 * std::log10 (one / two), 10.0 * std::log10 (high / all), 10.0 * std::log10 (one / (all - one)) };
            };
            together ((int) lines.size(), [&] (int k)
            {
                const auto& line = lines[(size_t) k]; const int count = line.to - line.from + 1;
                auto p = choir (kAh, 1); p.layers.voiceType = line.type; p.layers.voiceRegister = (int) line.with; p.layers.voiceHuman = 0.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<Key> keys; std::vector<float> L, R;
                for (int i = 0; i < kTimes * count; ++i) keys.push_back ({ 1.0 * i, 0.85, line.from + i / kTimes });
                tune (*e, keys, (double) keys.size(), L, R);
                level[(size_t) k].assign ((size_t) count, 0.0);
                for (int i = 0; i < kTimes * count; ++i) level[(size_t) k][(size_t) (i / kTimes)] += heard (L, R, i + 0.15, i + 0.85) / kTimes;
                for (int i = 0; i < 8; ++i)
                {
                    const int key = i + (line.type == 3 ? 10 : 12);
                    const auto s = shares (L, kTimes * key + 0.15, hzOf (line.from + key));
                    ground[(size_t) k] += s[0] / 8.0; top[(size_t) k] += s[1] / 8.0;
                }
            });
            double step = 0.0; int where = 0; size_t which = 0;
            for (size_t k = 0; k < lines.size(); ++k)
                for (size_t i = 1; i < level[k].size(); ++i)
                    if (const double d = std::abs (level[k][i] - level[k][i - 1]); d > step) { step = d; where = lines[k].from + (int) i; which = k; }
            std::printf ("  from key to key the level changes by %.1f dB at most (%s, %s, key %d)\n", step, voiceTypeName (lines[which].type), kChantRegisterNames[(int) lines[which].with], where);
            for (int v = 0; v < 2; ++v)
            {
                const auto of = [&] (const std::vector<double>& x, ChantRegister r) { return x[(size_t) (2 * ((int) r == 0 ? 0 : (int) r) + v)]; };
                std::printf ("  the %s's ground tone over the first overtone, and what is above 2 kHz: chest %.1f and %.1f dB, mixed %.1f and %.1f, head %.1f and %.1f, falsetto %.1f and %.1f\n", v == 0 ? "tenor" : "soprano",
                             of (ground, ChantRegister::chest), of (top, ChantRegister::chest), of (ground, ChantRegister::mixed), of (top, ChantRegister::mixed), of (ground, ChantRegister::head), of (top, ChantRegister::head), of (ground, ChantRegister::falsetto), of (top, ChantRegister::falsetto));
                // (a soprano's vibrato is calmer than a tenor's, so her overtones sweep less far over the resonances: her chest voice stands 1.9 dB over her head voice up there, his 2.3)
                check (of (top, ChantRegister::chest) > of (top, ChantRegister::head) + (v == 0 ? 2.0 : 1.5) && of (top, ChantRegister::head) > of (top, ChantRegister::falsetto) + 3.0 && of (ground, ChantRegister::falsetto) > of (ground, ChantRegister::chest) + 5.0,
                       v == 0 ? "Chants, Register: a tenor's chest voice, head voice and falsetto are three voices" : "Chants, Register: a soprano's chest voice, head voice and falsetto are three voices");
            }
            check (step < 4.0, "Chants, Register: no voice breaks from one key to the next");

            auto w = choir (kAh, 1); w.layers.voiceType = 7; w.layers.voiceRegister = (int) ChantRegister::whistle;
            std::vector<float> L, R; int recoveries = play (w, { 89 }, 1.4, L, R);
            const double pure = shares (L, 0.4, hzOf (89))[2];
            // (how many pulses there are in the first eighth of a second of a low note: the places where what is heard under 1.5 kHz stands out from the 10 ms around it)
            auto pulses = [&] (ChantRegister with)
            {
                auto p = choir (numberOf ("Dona"), 1); p.layers.voiceType = 2; p.layers.voiceRegister = (int) with;
                std::vector<float> l, r; recoveries += play (p, { 48 }, 0.8, l, r);
                const auto x = lowpassed (l, 1500.0);
                float most = 0.0f; for (size_t i = 0; i < (size_t) (0.125 * kSampleRate); ++i) most = std::max (most, std::abs (x[i]));
                int count = 0; const int side = (int) (0.005 * kSampleRate);
                for (int i = side; i < (int) (0.125 * kSampleRate); ++i)
                {
                    const float here = std::abs (x[(size_t) i]); bool top = here > 0.12f * most;
                    for (int d = -side; top && d <= side; ++d) top = std::abs (x[(size_t) (i + d)]) <= here;
                    count += top ? 1 : 0;
                }
                return std::pair<int, double> (count, levelDb (l, r, 0.2, 0.7));
            };
            const auto fry = pulses (ChantRegister::fry), chest = pulses (ChantRegister::chest);
            std::printf ("  a whistled F6: the note is %.0f dB over all of its overtones and the breath; vocal fry on C3 begins with %d pulses in an eighth of a second, the chest voice with %d, and is %+.1f dB as loud later on\n", pure, fry.first, chest.first, fry.second - chest.second);
            check (recoveries == 0 && pure > 18.0, "Chants, Register: a whistle is next to nothing but its note");
            check (fry.first >= 3 && fry.first * 4 < chest.first * 3 && std::abs (fry.second - chest.second) < 3.0, "Chants, Register: vocal fry begins with single pulses and turns into the voice");
        }

        // s) What twenty recorded professionals do on the same vowels and notes (held without vibrato, A to U, men around D3 and B3,
        //    women around D4 and C5): the pitch is at rest, there is no buzz on an U, no fill between the resonances of an I, an A has
        //    its ground tone, and a man has a top. The figures of the recordings are written down here, in dB of the whole.
        {
            struct Figure { const char* what; bool woman; int vowels; double from, to, recorded, below, above; };      // (vowels: a bit for each, A E I O U. from 0: the ground tone)
            const Figure figures[] = { { "a man's U around 3 kHz",       false, 16, 2200.0, 3300.0, -21.7, 7.0, 3.5 },
                                       { "a woman's U around 3 kHz",     true,  16, 2600.0, 3900.0, -35.5, 7.0, 3.5 },
                                       { "the gap in a man's I",         false,  4,  700.0, 1500.0, -28.8, 3.0, 9.0 },
                                       { "the gap in a woman's I",       true,   4,  830.0, 1770.0, -26.5, 6.0, 4.5 },
                                       { "the ground tone of a man's A", false,  1,    0.0,    0.0, -11.0, 4.5, 3.0 },       // (it stands at -3.96: half a dB is left for other machines)
                                       { "of a woman's A",               true,   1,    0.0,    0.0,  -4.6, 7.0, 2.0 },
                                       { "a man's top above 4 kHz",      false, 31, 4200.0, 8000.0, -36.0, 4.0, 4.0 } };
            constexpr int kEach = 12;                    // (keys for every vowel of a man and of a woman)
            std::vector<std::array<double, std::size (figures)>> share (10);
            std::array<double, 2> trembles {};
            together (10, [&] (int k)
            {
                const bool woman = k >= 5; const int vowel = k % 5;
                auto p = choir (kAh + vowel, 1); p.layers.voiceGender = woman ? 2 : 1; p.layers.voiceEffort = 0.465f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<Key> keys; std::vector<float> L, R;
                for (int i = 0; i < kEach; ++i) keys.push_back ({ 1.5 * i, 1.4, (woman ? 62 : 50) + (i % 2) * (woman ? 10 : 9) });
                tune (*e, keys, 1.5 * kEach, L, R);
                double shakes = 0.0;
                for (int i = 0; i < kEach; ++i)
                {
                    const double hz = hzOf (keys[(size_t) i].note);
                    const auto s = powerSpectrum (L, 1.5 * i + 0.65);
                    for (size_t f = 0; f < std::size (figures); ++f)
                    {
                        const double from = figures[f].from > 0.0 ? figures[f].from : 0.55 * hz, to = figures[f].from > 0.0 ? figures[f].to : 1.45 * hz;
                        double part = 1e-20, all = 1e-20;
                        for (size_t bin = (size_t) (0.55 * hz / kSampleRate * 32768.0); bin < (size_t) (9000.0 / kSampleRate * 32768.0); ++bin)
                        {
                            const double at = (double) bin * kSampleRate / 32768.0;
                            all += s[bin]; part += at >= from && at < to ? s[bin] : 0.0;
                        }
                        share[(size_t) k][f] += 10.0 * std::log10 (part / all) / kEach;
                    }
                    // (how long the cycles of the ground tone are, against those of the fiftieth of a second around them)
                    if (vowel != 4) continue;
                    const std::vector<float> piece (L.begin() + (long) ((1.5 * i + 0.6) * kSampleRate), L.begin() + (long) ((1.5 * i + 1.35) * kSampleRate));
                    const auto x = lowpassed (piece, 1.4 * hz);
                    std::vector<double> times;
                    for (size_t n = 800; n + 800 < x.size(); ++n) if (x[n - 1] < 0.0f && x[n] >= 0.0f) times.push_back ((double) n - 1.0 + (double) x[n - 1] / ((double) x[n - 1] - (double) x[n]));
                    // (without what the vibrato does in that time: the mean of it is taken off twice)
                    const int around = std::max (2, (int) std::lround (0.01 * hz)), over = std::max (1, (int) std::lround (hz / 230.0));
                    std::vector<double> cents;
                    for (size_t n = 0; n + (size_t) over < times.size(); ++n) cents.push_back (1200.0 * std::log2 (over / (hz * (times[n + (size_t) over] - times[n]))));
                    for (int twice = 0; twice < 2; ++twice)
                    {
                        std::vector<double> rest;
                        for (int n = around; n + around < (int) cents.size(); ++n) { double mean = 0.0; for (int d = -around; d <= around; ++d) mean += cents[(size_t) (n + d)] / (2 * around + 1); rest.push_back (cents[(size_t) n] - mean); }
                        cents = rest;
                    }
                    double sum = 0.0; for (const double c : cents) sum += c * c;
                    shakes += std::sqrt (sum / (double) std::max ((size_t) 1, cents.size())) / kEach;
                }
                if (vowel == 4) trembles[woman ? 1 : 0] = shakes;
            });
            bool near = true; std::string line;
            for (size_t f = 0; f < std::size (figures); ++f)
            {
                double is = 0.0; int vowels = 0;
                for (int v = 0; v < 5; ++v) if ((figures[f].vowels >> v & 1) != 0) { is += share[(size_t) (v + (figures[f].woman ? 5 : 0))][f]; ++vowels; }
                const double off = is / vowels - figures[f].recorded;
                near = near && off > -figures[f].below && off < figures[f].above;
                char text[96]; std::snprintf (text, sizeof text, "%s %s %+.2f", f > 0 ? "," : "", figures[f].what, off); line += text;
            }
            std::printf ("  against twenty recorded singers, in dB:%s; the pitch trembles by %.1f cents (man) and %.1f (woman)\n", line.c_str(), trembles[0], trembles[1]);
            check (near, "Chants: buzz, gap, ground tone and top are those of recorded singers, within a few dB");
            // (it reads 2.3 and 1.7 cents: the air that goes with a voice alone moves the crossings a little, see y. Without it, 1.0 and 1.4)
            check (trembles[0] < 3.0 && trembles[1] < 3.0, "Chants: the pitch of a held vowel does not tremble");
        }

        // l) The robot says every word too: exactly the same one every time, exactly on its note and in time, as loud as the
        //    singers and for less.
        {
            auto p = choir (numberOf ("Domi"), 4); p.layers.voiceRobot = true;
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true); e->setTransport (120.0, 0.0, false);
            std::vector<float> L, R;
            for (int k = 0; k < 3; ++k) { e->noteOn (k + 1, 57, 0.8f); render (*e, 0.2, L, R); e->noteOff (k + 1); render (*e, 1.8, L, R); }
            const size_t step = (size_t) (2.0 * kSampleRate); double differs = 0.0, top = 0.0;
            for (size_t i = 0; i < step; ++i) { differs = std::max ({ differs, (double) std::abs (L[i] - L[step + i]), (double) std::abs (L[i] - L[2 * step + i]) }); top = std::max (top, (double) std::abs (L[i])); }

            // (held: the tenth overtone stands where it belongs, with nothing three hertz beside it)
            auto h = p; h.layers.voiceChantLength = 1.0f; h.layers.voiceSingers = 1;
            std::vector<float> l, r; const int left = play (h, { 57 }, 4.0, l, r, 3.0);
            const double exact = 10.0 * std::log10 (power (l, 1.2, 1.6, 10.0 * hzOf (57), 0) / std::max (power (l, 1.2, 1.6, 10.0 * hzOf (57) - 3.0, 0), power (l, 1.2, 1.6, 10.0 * hzOf (57) + 3.0, 0)));
            const double lasts = rises (l, r, 30.0).second;

            // (the loudness of every word on three notes, against the singers)
            std::vector<double> against ((size_t) kNumChants, 0.0); std::atomic<int> recoveries { 0 };
            together (kNumChants, [&] (int k)
            {
                for (const bool robot : { false, true })
                    for (const int note : { 48, 57, 66 })
                    {
                        auto q = choir (k + 1, 4); q.layers.voiceRobot = robot;
                        std::vector<float> a, b; recoveries += play (q, { note }, 0.9, a, b);
                        against[(size_t) k] += (robot ? 1.0 : -1.0) * heard (a, b, 0.0, 0.9) / 3.0;
                    }
            });
            double sum = 0.0; for (const double d : against) sum += d / kNumChants;
            const double lo = *std::min_element (against.begin(), against.end()), hi = *std::max_element (against.begin(), against.end());
            std::printf ("  the robot: the same word again differs by %.1g of %.2f; its tenth overtone stands %.0f dB over what is 3 Hz beside it; held for 3 s it ends after %.2f s; %+.1f dB against the singers in the middle, single words %+.1f to %+.1f dB\n", differs, top, exact, lasts, sum, lo, hi);
            check (top > 0.01 && differs < 1.0e-6, "Chants, Robot: the same word again is the same to the last sample");
            check (exact > 30.0 && left == 0 && lasts > 2.98 && lasts < 3.4, "Chants, Robot: exactly on its note, for as long as the key");
            check (recoveries == 0 && std::abs (sum) < 1.5 && lo > -5.0 && hi < 5.0, "Chants, Robot: as loud as the singers");
        }

        // m) Every control moves while the last syllable is held, and the chants change places under held notes.
        {
            const std::vector<Control> controls = {
                { "Chant",    1.0f, 30.0f, [] (EngineParameters& p, float v) { p.layers.voiceChant = (int) v; } },
                { "None",     1.0f, 0.0f, [] (EngineParameters& p, float v) { p.layers.voiceChant = (int) v; } },
                { "Verse",    0.0f, 60.0f, [] (EngineParameters& p, float v) { p.layers.voiceVerse[0] = (int) v; } },
                { "Length",   1.0f, 0.9f, [] (EngineParameters& p, float v) { p.layers.voiceChantLength = v; } },
                { "Pace",     0.0f, 6.0f, [] (EngineParameters& p, float v) { p.layers.voiceChantPace = (int) v; } },
                { "Each key", 0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceChantKeys = (int) v; } },
                { "Robot",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceRobot = v > 0.5f; } },
                { "Voice type", 0.0f, 7.0f, [] (EngineParameters& p, float v) { p.layers.voiceType = (int) v; } },
                { "Register", 0.0f, 6.0f, [] (EngineParameters& p, float v) { p.layers.voiceRegister = (int) v; } },
                { "Held vowel", 101.0f, 14.0f, [] (EngineParameters& p, float v) { p.layers.voiceChant = (int) v; } },
                { "Singers",  1.0f, 6.0f, [] (EngineParameters& p, float v) { p.layers.voiceSingers = (int) v; } },
                { "Section",  0.0f, 16.0f, [] (EngineParameters& p, float v) { p.layers.voiceSection = (int) v; } },
                { "Stage",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceStage = v; } },
                { "Mouth",    0.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceMouth = v; } },
                { "Size",    -1.0f, 1.0f, [] (EngineParameters& p, float v) { p.layers.voiceSize = v; } } };
            const auto worst = thrown (controls, [&] { auto p = choir (numberOf ("Domi"), 4, 4, 0.6f); p.layers.voiceChantLength = 1.0f; return p; });
            std::printf ("  %d controls thrown from end to end and back: largest step %+.1f dB against the steady sound (%s), above 12 kHz %+.1f dB (%s)\n", (int) controls.size(), worst.step, worst.stepName, worst.burst, worst.burstName);
            check (worst.recoveries == 0 && worst.step < 2.0 && worst.burst < 8.0, "Chants: every control moves under held notes without a click");
        }

        // n) The same chant at every sample rate, sung and by the robot, and for a host that asks for its sound in small or odd
        //    pieces.
        {
            double lo[2] = { 1e9, 1e9 }, hi[2] = { -1e9, -1e9 }, first[2] = { 1e9, 1e9 }, last[2] = { -1e9, -1e9 }; bool fine = true;
            for (const int robot : { 0, 1 })
                for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
                {
                    double sum = 0.0, when = 0.0;
                    auto p = choir (numberOf ("Domi"), 4, robot == 1 ? 0 : 8, robot == 1 ? 0.0f : 0.8f); p.layers.voiceRobot = robot == 1; p.layers.voiceChantLength = 0.35f;       // (the shorter a word, the less one repeat differs from the next)
                    auto e = std::make_unique<JousimiesEngine>();
                    e->prepare (rate); e->setParameters (p, true);
                    for (int k = 0; k < 10; ++k)
                    {
                        e->noteOn (k + 1, 55, 0.8f);
                        std::vector<float> L ((size_t) (0.8 * rate)), R (L.size());
                        for (size_t at = 0; at < L.size(); at += 512) e->render (L.data() + at, R.data() + at, (int) std::min ((size_t) 512, L.size() - at));
                        e->noteOff (k + 1);
                        const auto power = [&] (size_t i) { return (double) L[i] * L[i] + (double) R[i] * R[i]; };
                        double all = 0.0, gone = 0.0;
                        for (size_t i = 0; i < L.size(); ++i) { fine = fine && std::isfinite (L[i]) && std::isfinite (R[i]); all += power (i); }
                        size_t tenth = 0;
                        while (tenth + 1 < L.size() && gone < 0.1 * all) gone += power (tenth++);                    // (a tenth of the sound is over: a singer may lean on the one syllable or on the other, so the middle of it is no measure)
                        sum += all / rate; when += (double) tenth / rate / 10.0;
                    }
                    const double db = 10.0 * std::log10 (sum);
                    lo[robot] = std::min (lo[robot], db); hi[robot] = std::max (hi[robot], db); first[robot] = std::min (first[robot], when); last[robot] = std::max (last[robot], when); fine = fine && e->getRecoveryCount() == 0;
                }
            std::vector<std::vector<float>> pieces;
            for (const std::vector<int>& sizes : { std::vector<int> { 512 }, std::vector<int> { 16 }, std::vector<int> { 64, 7, 480, 33, 1 } })
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (choir (numberOf ("Domi"), 4, 4, 0.6f), true);
                std::vector<float> L ((size_t) (0.8 * kSampleRate)), R (L.size());
                e->noteOn (1, 55, 0.8f);
                size_t at = 0;
                for (size_t k = 0; at < L.size(); ++k) { const size_t n = std::min ((size_t) sizes[k % sizes.size()], L.size() - at); e->render (L.data() + at, R.data() + at, (int) n); at += n; }
                pieces.push_back (L);
            }
            double apart = 0.0;
            for (size_t i = 0; i < pieces[0].size(); ++i) apart = std::max ({ apart, (double) std::abs (pieces[0][i] - pieces[1][i]), (double) std::abs (pieces[0][i] - pieces[2][i]) });
            std::printf ("  from 44.1 to 192 kHz: singers within %.1f dB, a tenth of their sound after %.0f to %.0f ms; the robot within %.1f dB, after %.0f to %.0f ms; in pieces of any size they differ by %.1g\n", hi[0] - lo[0], 1000.0 * first[0], 1000.0 * last[0], hi[1] - lo[1], 1000.0 * first[1], 1000.0 * last[1], apart);
            check (fine && hi[0] - lo[0] < 3.0 && last[0] - first[0] < 0.035, "Chants: they sound the same at every sample rate");       // (every repeat is another one: 2 dB and 26 ms, standard deviation)
            check (hi[1] - lo[1] < 1.5 && last[1] - first[1] < 0.01, "Chants, Robot: it sounds the same at every sample rate");
            check (apart < 1.0e-6, "Chants: a host may ask for its sound in pieces of any size");
        }

        // o) What a chant costs, against the same choir on a vowel, and the robot. (Eight notes twice a second, for as long as
        //    they sound.)
        {
            auto vowel = choir (0, 4, 4, 0.6f), chant = choir (numberOf ("Credo"), 4, 4, 0.6f), robot = choir (numberOf ("Credo"), 4);
            chant.layers.voiceChantLength = robot.layers.voiceChantLength = 1.0f; robot.layers.voiceRobot = true;
            auto again = [] (JousimiesEngine& e, int block)
            {
                if (block % 47 == 0) for (int i = 0; i < 8; ++i) e.noteOn ((NoteKey) (i + 1), 48 + 3 * i, 0.8f);
            };
            const auto loads = costs ({ vowel, chant, robot }, 4.0, again, [] (const std::vector<double>& c) { return c[1] < 1.9 * c[0] && c[2] < c[1]; });
            std::printf ("  8 notes twice a second: on a vowel %.2f %%, chanting %.2f %% of one core: %.2f times; the robot %.2f %%\n", loads[0], loads[1], loads[1] / loads[0], loads[2]);
            check (loads[1] < 2.6 * loads[0], "Chants: a throat of its own for everybody costs under 2.6 times a vowel");
            check (loads[2] < loads[1], "Chants, Robot: it costs less than the singers");
        }

        // p) The presets: sixty in a category of their own, twelve for each genre, and no chant before them. Every voice type,
        //    every register and every held vowel has some of its own; twelve sing a Latin verse and eleven in our own language,
        //    and seven are the robot's. No Latin word stands alone twice, and nothing repeats a word or cuts it off: no echo, no
        //    gate, no phrase. (That each of them is in level is checked in section 30.) The 24 behind them, whose words go by
        //    colour, are looked at in section 32, and the thirty held choirs behind them in q).
        {
            const auto& bank = factoryBank();
            std::map<std::string, int> genres; std::map<int, int> types, registers, vowels; std::multiset<std::string> single;
            int early = 0, verses = 0, own = 0, robots = 0; bool all = bank.size() >= 1234, alone = true, named = true;
            for (size_t i = 0; i < std::min<size_t> (1180, bank.size()); ++i)
            {
                const auto p = presets::parametersFrom (bank[i].text);
                const auto& l = p.layers;
                if (i < 1120) { early += l.voiceChant > 0 || bank[i].category == "Chants" ? 1 : 0; continue; }
                std::vector<int> words { l.voiceChant };
                for (const int next : l.voiceVerse) if (next > 0) words.push_back (next);
                all = all && bank[i].category == "Chants" && l.voiceChant > 0 && l.voiceChantKeys == 0 && l.voiceWordsBy == 0 && l.choirEngine == 1 && l.voiceModel == 1 && (words.size() == 1 || (words.size() == 8 && std::set<int> (words.begin(), words.end()).size() == 8));
                alone = alone && p.bowshots.on == 0 && ! p.gate.on && bank[i].text.find ("\"fxDlOn\" value=\"1\"") == std::string::npos;
                ++genres[bank[i].genre];
                for (const int w : words) named = named && (words.size() > 1 || bank[i].text.find (std::string ("'") + kChants[w - 1].name + "'") != std::string::npos || bank[i].text.find (std::string ("&apos;") + kChants[w - 1].name + "&apos;") != std::string::npos);
                if (l.voiceRobot) { ++robots; continue; }
                if (l.voiceType > 0) ++types[l.voiceType];
                if (l.voiceRegister > 0) ++registers[l.voiceRegister];
                if (words[0] >= kAh) ++vowels[words[0]];
                else if (words[0] > kLatin) ++own;
                else if (words.size() > 1) ++verses;
                else single.insert (kChants[words[0] - 1].name);
            }
            const auto least = [] (const std::map<int, int>& m) { int n = 1000; for (const auto& [what, many] : m) n = std::min (n, many); return m.empty() ? 0 : n; };
            const std::set<std::string> different (single.begin(), single.end());
            std::printf ("  %d presets chant: %d of the voice types (at least %d each), %d of the registers (at least %d each), %d held vowels; %d a Latin word, %d a Latin verse, %d in our own language, %d are the robot's\n",
                         60, (int) types.size(), least (types), (int) registers.size(), least (registers), (int) vowels.size(), (int) single.size(), verses, own, robots);
            check (all && early == 0 && genres["Trance"] == 12 && genres["House"] == 12 && genres["Ambient"] == 12 && genres["Cinematic"] == 12 && genres["Pop"] == 12, "sixty presets that chant, twelve for each genre, and none before them");
            check (types.size() == (size_t) kNumChantVoices && least (types) >= 2 && registers.size() == (size_t) kNumChantRegisters - 1 && least (registers) >= 2 && vowels.size() == 5, "every voice type, every register and every held vowel has presets of its own");
            check (single.size() == 23 && different.size() == 23 && verses == 12 && own == 11 && robots == 7 && named, "twenty-three Latin words, twelve verses, eleven in our own language, seven robots");
            check (alone && different.count ("Resu") + different.count ("Domi") + different.count ("Incar") + different.count ("Lumi") == 4, "Resu, Domi, Incar and Lumi are among them, and nothing repeats a word or cuts it off");
        }

        // q) Thirty held choirs of the same voices, behind the chants (what came into the bank later stands behind them) and in
        //    the category Choirs, six for each genre.
        //    Each holds a vowel, or four of them, of which every chord sings the next, for as long as its keys are down. None is
        //    the robot's, and nothing says a vowel again or cuts it off: no echo, no gate, no phrase. (That each of them is in
        //    level is checked in section 30.)
        {
            const auto& bank = factoryBank();
            constexpr size_t kFirst = 1204, kMany = 30;
            std::map<std::string, int> genres; std::set<int> held; int four = 0; bool all = bank.size() >= kFirst + kMany, alone = true;
            std::vector<double> moves (kMany, 100.0); std::vector<std::string> said (kMany);
            for (size_t i = kFirst; i < std::min (kFirst + kMany, bank.size()); ++i)
            {
                const auto p = presets::parametersFrom (bank[i].text);
                const auto& l = p.layers;
                std::vector<int> words { l.voiceChant };
                for (const int next : l.voiceVerse) if (next > 0) words.push_back (next);
                for (const int w : words) all = all && w >= kAh;
                all = all && bank[i].category == "Choirs" && l.choirEngine == 1 && l.voiceModel == 1 && ! l.voiceRobot && l.voiceWordsBy == 0 && l.voiceChantKeys == 0
                          && (words.size() == 1 || (words.size() == 4 && std::set<int> (words.begin(), words.end()).size() == 4));
                alone = alone && p.bowshots.on == 0 && ! p.gate.on && bank[i].text.find ("\"fxDlOn\" value=\"1\"") == std::string::npos;
                ++genres[bank[i].genre]; held.insert (words.begin(), words.end()); four += words.size() == 4 ? 1 : 0;
            }
            together ((int) std::min (kMany, bank.size() - std::min (kFirst, bank.size())), [&] (int k)
            {
                const auto p = presets::parametersFrom (bank[kFirst + (size_t) k].text);
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true); e->setTransport (120.0, 0.0, false);
                // a chord that is held for four seconds: how far its level moves from the second second to the fourth
                std::vector<float> L, R;
                tune (*e, { { 0.0, 4.2, 55 }, { 0.01, 4.2, 64 } }, 4.0, L, R);
                const auto level = [&] (double from, double to)
                {
                    double sum = 0.0; const size_t a = (size_t) (from * kSampleRate), b = (size_t) (to * kSampleRate);
                    for (size_t i = a; i < b; ++i) sum += (double) L[i] * L[i] + (double) R[i] * R[i];
                    return 10.0 * std::log10 (sum / (2.0 * (double) (b - a)) + 1e-20);
                };
                moves[(size_t) k] = std::abs (level (3.4, 4.0) - level (1.4, 2.0));
                if (level (3.4, 4.0) < -60.0) moves[(size_t) k] = 100.0;
                // five chords one after the other: which of its vowels each of them sings
                auto f = std::make_unique<JousimiesEngine>();
                f->prepare (kSampleRate); f->setParameters (p, true); f->setTransport (120.0, 0.0, false);
                std::vector<float> l2, r2;
                for (int chord = 0; chord < 5; ++chord)
                {
                    std::set<int> now;
                    tune (*f, { { 0.0, 0.3, 55 + 2 * chord }, { 0.01, 0.3, 62 + 2 * chord } }, 0.6, l2, r2, [&] (double t) { if (t > 0.2 && t < 0.25) for (auto& v : f->getVoices()) if (v.isActive() && v.isHeld()) now.insert (v.getTurn()); });
                    said[(size_t) k] += now.size() == 1 ? (char) ('0' + *now.begin()) : '?';
                }
            });
            double most = 0.0; int turning = 0; bool turns = true;
            for (size_t k = 0; k < kMany; ++k)
            {
                most = std::max (most, moves[k]);
                if (said[k] == "01230") ++turning; else turns = turns && said[k] == "00000";
            }
            std::printf ("  %d held choirs behind the chants: a chord that is held moves by at most %.1f dB from its second second to its fourth; %d of them sing four vowels in turn\n", (int) std::min (kFirst + kMany, bank.size()) - (int) std::min (kFirst, bank.size()), most, turning);
            check (all && held.size() == 5 && genres["Trance"] == 6 && genres["House"] == 6 && genres["Ambient"] == 6 && genres["Cinematic"] == 6 && genres["Pop"] == 6, "thirty held choirs of the chants' voices behind the chants, six for each genre, on all five vowels");
            check (alone && most < 3.0, "Held choirs: a vowel sounds for as long as its keys are down, and nothing says it again or cuts it off");
            check (four == 5 && turning == 5 && turns, "Held choirs: five of them sing the next of four vowels with every chord, the others their one");
        }

        // The level of one band of a sound around every millisecond (dB, over so many seconds; 0 Hz: no limit on that side).
        auto levels = [&] (const std::vector<float>& L, const std::vector<float>& R, double lowHz, double highHz, double window)
        {
            // (the filter leaves the first and the last 8 ms empty: so that much silence stands before and behind the sound meanwhile)
            constexpr size_t kPad = 800;
            std::vector<float> x (L.size() + 2 * kPad, 0.0f);
            for (size_t i = 0; i < L.size(); ++i) x[i + kPad] = 0.5f * (L[i] + R[i]);
            if (highHz > 0.0) x = lowpassed (x, highHz);
            if (lowHz > 0.0) { const auto low = lowpassed (x, lowHz); for (size_t i = 0; i < x.size(); ++i) x[i] -= low[i]; }
            x.erase (x.begin(), x.begin() + (long) kPad); x.resize (L.size());
            std::vector<double> sum (x.size() + 1, 0.0), level;
            for (size_t i = 0; i < x.size(); ++i) sum[i + 1] = sum[i] + (double) x[i] * (double) x[i];
            const long each = (long) kSampleRate / 1000, half = (long) (0.5 * window * kSampleRate), n = (long) x.size();
            for (long at = 0; at < n; at += each)
            {
                const long a = std::max (0L, at - half), b = std::min (n, at + half);
                level.push_back (10.0 * std::log10 ((sum[(size_t) b] - sum[(size_t) a]) / (double) std::max (1L, b - a) + 1e-13));
            }
            return level;
        };
        // Its quick dips: where it is lowest within 6 ms either way and stands so many dB under what it reaches within 30 ms on
        // both sides, in the sound itself and not in its fading end. When, how deep, and how wide at half that depth.
        struct Dip { double at = 0.0, deep = 0.0, wide = 0.0; };
        auto dipsOf = [] (const std::vector<double>& level, double least)
        {
            std::vector<Dip> dips;
            const int n = (int) level.size();
            const double loud = *std::max_element (level.begin(), level.end()) - 22.0;
            for (int i = 30; i + 30 < n; ++i)
            {
                if (level[(size_t) i] > *std::min_element (level.begin() + i - 6, level.begin() + i + 7)) continue;
                const double left = *std::max_element (level.begin() + i - 30, level.begin() + i), right = *std::max_element (level.begin() + i + 1, level.begin() + i + 31);
                const double deep = std::min (left, right) - level[(size_t) i];
                if (deep < least || std::max (left, right) < loud) continue;
                const double half = level[(size_t) i] + 0.5 * deep;
                int a = i, b = i;
                while (a > 0 && level[(size_t) a] < half) --a;
                while (b < n - 1 && level[(size_t) b] < half) ++b;
                const Dip dip { 0.001 * i, deep, 0.001 * (b - a) };
                if (dips.empty() || dip.at - dips.back().at >= 0.014) dips.push_back (dip);
                else if (dip.deep > dips.back().deep) dips.back() = dip;
            }
            return dips;
        };
        // A man and a woman who sing alone, each on a note of their own.
        constexpr int kMan = 2, kWoman = 6, kManKey = 50, kWomanKey = 69;
        // What a singer is told to do for a word that stands alone: as the engine asks for it, with a director and a chance of its own.
        Random planChance; ChantDirector planDirector;
        auto planOf = [&] (int chant, ChantPlan& plan, float next = 0.0f)
        {
            ChantCall call;
            call.chant = chant; call.next = next; call.how = planDirector.next (chant, {}, false);
            plan.make (call, 1.0f, [&] { return planChance.nextBipolar(); });
        };

        // t) A rolled R (0.8.0). Where it stands says how often the tongue taps: twice between two vowels, three times beside a
        //    consonant and at the end of a word, four times where it is written twice and five times where the word ends with
        //    that. At the start of a word the tongue lies behind the teeth, the breath pushes it off, and it taps twice more
        //    in the voice; behind a K or a D it taps twice. That is so in every performance. The taps of a roll are about a
        //    twenty-fourth of a second apart and no two alike, and the voice goes on underneath: they are heard as quick dips
        //    of the level, from a man and from a woman. Where the next word is expected sooner than ChantPlan::kFast, a roll
        //    at the start of a word has one tap less, and its vowel is in time.
        {
            // (when the tip of the tongue comes down for an R, and when the first vowel is there)
            struct Roll { std::vector<double> taps; double vowel = 0.0; };
            auto rollOf = [&] (const std::string& name, float next = 0.0f)
            {
                ChantPlan plan; Roll roll;
                planOf (numberOf (name), plan, next);
                for (int g = 0; g < plan.size() && g < plan.breathFrom(); ++g)
                    if (plan[g].part == Part::tip && (plan[g].to == shapeOf (Sound::R).room || plan[g].to == shapeOf (Sound::Rr).room)) roll.taps.push_back (plan.moment (g));
                roll.vowel = plan.firstVowelAt();
                return roll;
            };
            // (whether each of these words has so many taps, in every one of forty performances)
            auto always = [&] (std::initializer_list<const char*> words, int taps, float next = 0.0f)
            {
                bool all = true;
                for (const char* word : words) for (int n = 0; n < 40; ++n) all = all && (int) rollOf (word, next).taps.size() == taps;
                return all;
            };
            const bool between = always ({ "Glori", "Kyri", "Irae" }, 2), beside = always ({ "Morti", "Fortu", "Mors", "Cor", "Incar", "Aeter" }, 3);
            const bool twice = always ({ "Torrak", "Aurrin", "Murrok" }, 4) && always ({ "Korr", "Murr", "Hyrr" }, 5), behind = always ({ "Credo", "Crux", "Drohkan" }, 2);
            const bool first = always ({ "Rex", "Regna", "Resu", "Requi", "Rahk" }, 3), fewer = always ({ "Rex", "Regna", "Resu", "Requi", "Rahk" }, 2, 0.3f) && always ({ "Glori", "Kyri" }, 2, 0.3f);
            double apart = 0.0, nearest = 1.0, furthest = 0.0, vowel = 0.0, vowelFast = 0.0, unlike = 0.0; int gaps = 0, longOnes = 0; bool pushedOff = true;
            for (const char* word : { "Glori", "Morti", "Fortu", "Cor", "Torrak", "Aurrin", "Korr", "Hyrr" })
                for (int n = 0; n < 40; ++n)
                {
                    const auto roll = rollOf (word);
                    double least = 1.0, most = 0.0;
                    for (size_t i = 1; i < roll.taps.size(); ++i)
                    {
                        const double gap = roll.taps[i] - roll.taps[i - 1];
                        apart += gap; ++gaps; least = std::min (least, gap); most = std::max (most, gap);
                    }
                    nearest = std::min (nearest, least); furthest = std::max (furthest, most);
                    if (roll.taps.size() > 3) { unlike += most - least; ++longOnes; }
                }
            unlike /= std::max (1, longOnes);
            for (const char* word : { "Rex", "Regna", "Resu", "Requi", "Rahk" })
                for (int n = 0; n < 40; ++n)
                {
                    const auto roll = rollOf (word), fast = rollOf (word, 0.3f);
                    pushedOff = pushedOff && ! roll.taps.empty() && roll.taps[0] == 0.0 && ! fast.taps.empty() && fast.taps[0] == 0.0;
                    vowel = std::max (vowel, roll.vowel); vowelFast = std::max (vowelFast, fast.vowel);
                }
            std::printf ("  the taps of a rolled R are %.0f ms apart (%.0f to %.0f), and in a long one the nearest and the furthest two differ by %.1f ms; behind a roll at the start of a word the vowel is there after %.0f ms, and after %.0f ms where the next word comes after 0.3 s\n",
                         1000.0 * apart / std::max (1, gaps), 1000.0 * nearest, 1000.0 * furthest, 1000.0 * unlike, 1000.0 * vowel, 1000.0 * vowelFast);
            check (between && beside && twice, "Chants, a rolled R: two taps between two vowels, three beside a consonant and at the end of a word, four or five where it is written twice");
            check (first && behind && pushedOff && vowel < ChantPlan::kFirstVowel + ChantPlan::kRollFirst + 0.001, "Chants, a rolled R: at the start of a word the breath pushes the tongue off and it taps twice more, behind a K or a D it taps twice");
            check (fewer && vowelFast < ChantPlan::kFirstVowel + 0.001, "Chants, a rolled R: in fast music it has one tap less at the start of a word, and the vowel is in time");
            check (apart / std::max (1, gaps) > 0.036 && apart / std::max (1, gaps) < 0.050 && nearest > 0.028 && furthest < 0.062 && unlike > 0.002, "Chants, a rolled R: about twenty-four taps a second, and no two alike");

            // (in the sound: quick dips of the level between 300 and 4000 Hz, 3 dB deep or more and no wider than 32 ms. Words whose other
            //  consonants make no such dips, and whose R does not stand between two I: most of an I lies below that band)
            struct Heard { int taps = 0; double deep = 0.0; };
            const std::vector<std::pair<std::string, int>> rolled = { { "Glori", 2 }, { "Torrak", 4 }, { "Aurrin", 4 }, { "Rex", 2 }, { "Cor", 3 }, { "Korr", 5 } };      // (and how often the tongue taps in the voice)
            std::vector<Heard> heardIn (2 * rolled.size());
            together ((int) heardIn.size(), [&] (int k)
            {
                auto p = choir (numberOf (rolled[(size_t) k / 2].first), 1); p.layers.voiceType = (k & 1) != 0 ? kWoman : kMan;
                std::vector<float> L, R; play (p, { (k & 1) != 0 ? kWomanKey : kManKey }, 1.4, L, R);
                auto& h = heardIn[(size_t) k];
                for (const auto& dip : dipsOf (levels (L, R, 300.0, 4000.0, 0.014), 3.0)) if (dip.wide <= 0.032) { ++h.taps; h.deep += dip.deep; }
                if (h.taps > 0) h.deep /= h.taps;
            });
            std::string line; bool heardAll = true; double deep = 0.0, deepest = 0.0;
            for (size_t k = 0; k < heardIn.size(); ++k)
            {
                const auto& h = heardIn[k]; const int planned = rolled[k / 2].second;
                char text[64];
                if ((k & 1) == 0) std::snprintf (text, sizeof text, " %s %d", rolled[k / 2].first.c_str(), h.taps); else std::snprintf (text, sizeof text, " and %d of %d,", h.taps, planned);
                line += text;
                heardAll = heardAll && h.taps >= std::max (2, planned - 1) && h.taps <= planned + 1;
                deep += h.deep / (double) heardIn.size(); deepest = std::max (deepest, h.deep);
            }
            std::printf ("  taps that are heard from a man and from a woman:%s on average %.1f dB deep (%.1f at most)\n", line.c_str(), deep, deepest);
            check (heardAll, "Chants, a rolled R: the taps are heard, from a man and from a woman");
            check (deep > 4.0 && deepest < 22.0, "Chants, a rolled R: the voice goes on underneath");
        }

        // u) A sound has a beginning (0.8.0). The lungs press, a little breath passes the folds, and then they begin to swing
        //    and grow over several swings; lips and tongue let go softly, and the people of a chord begin a few milliseconds
        //    apart. So no word clicks into existence: at its start the level never jumps as it did, by 15 to 21 dB in 5 ms.
        //    (Recorded choristers: 7 dB in 5 ms, the T of a trained singer 13.)
        {
            struct Start { const char* what; std::vector<std::string> words; double alone = 0.0, chord = 0.0, most = 0.0; };
            std::vector<Start> starts = { { "a vowel", { "Ave", "Amen", "Alle", "Omni", "Irae" } }, { "L, M and N", { "Lumi", "Libe", "Magni", "Mise", "Nox", "Lauda" } },
                                          { "D, B and G", { "Domi", "Dona", "Bene", "Glori", "Dies" } }, { "T, K and P", { "Tene", "Kyri", "Pace", "Cor", "Credo" } },
                                          { "the dry T and K of our own language", { "Torrak", "Tyrrek", "Tuivor", "Kaivre", "Kauhtor" } } };
            // (the fastest rise of the level in 5 ms within the first 150 ms, counted from 40 dB under the vowel)
            auto rise = [&] (const std::vector<float>& L, const std::vector<float>& R)
            {
                const auto level = levels (L, R, 0.0, 8000.0, 0.010);
                std::vector<double> vowel (level.begin() + 250, level.begin() + 420);
                std::sort (vowel.begin(), vowel.end());
                const double floor = vowel[vowel.size() / 2] - 40.0; double most = 0.0;
                for (size_t i = 0; i < 150; ++i) most = std::max (most, level[i + 5] - std::max (level[i], floor));
                return most;
            };
            std::vector<std::pair<size_t, std::string>> words;
            for (size_t s = 0; s < starts.size(); ++s) for (const auto& word : starts[s].words) words.push_back ({ s, word });
            std::vector<double> rose (3 * words.size());            // (a man, a woman, a chord of a group)
            together ((int) rose.size(), [&] (int k)
            {
                const int who = k % 3;
                auto p = who < 2 ? choir (numberOf (words[(size_t) k / 3].second), 1) : choir (numberOf (words[(size_t) k / 3].second), 4, 4, 0.6f);
                p.layers.voiceChantLength = 1.0f; if (who < 2) p.layers.voiceType = who == 1 ? kWoman : kMan;
                std::vector<float> L, R; play (p, who == 0 ? std::vector<int> { kManKey } : who == 1 ? std::vector<int> { kWomanKey } : std::vector<int> { 50, 57, 62 }, 0.9, L, R);
                rose[(size_t) k] = rise (L, R);
            });
            const auto median = [] (std::vector<double> x) { std::sort (x.begin(), x.end()); return x.empty() ? 0.0 : 0.5 * (x[(x.size() - 1) / 2] + x[x.size() / 2]); };
            std::string line;
            for (size_t s = 0; s < starts.size(); ++s)
            {
                std::vector<double> alone, chord;
                for (size_t w = 0; w < words.size(); ++w) if (words[w].first == s) { alone.push_back (rose[3 * w]); alone.push_back (rose[3 * w + 1]); chord.push_back (rose[3 * w + 2]); }
                starts[s].alone = median (alone); starts[s].chord = median (chord); starts[s].most = std::max (*std::max_element (alone.begin(), alone.end()), *std::max_element (chord.begin(), chord.end()));
                char text[96]; std::snprintf (text, sizeof text, "%s %s %.1f dB (a chord %.1f, at most %.1f)", line.empty() ? "" : ",", starts[s].what, starts[s].alone, starts[s].chord, starts[s].most); line += text;
            }
            std::printf ("  the fastest rise of the level in 5 ms as a word begins:%s\n", line.c_str());
            check (starts[0].alone < 8.0 && starts[1].alone < 10.0 && starts[2].alone < 12.0 && starts[3].alone < 13.0 && starts[4].alone < 14.5, "Chants, a beginning: no word of one singer clicks into existence");
            check (starts[0].chord < 8.0 && starts[1].chord < 10.0 && starts[2].chord < 12.0 && starts[3].chord < 13.0 && starts[4].chord < 14.5, "Chants, a beginning: a chord opens instead of knocking");
            double most = 0.0; for (const auto& s : starts) most = std::max (most, s.most);
            check (most < 26.0, "Chants, a beginning: nor does the sharpest of them");
        }

        // v) An eyeblink between two syllables (0.8.0). Wherever a consonant stands between two vowels, the voice dies away,
        //    rests and begins again: through an M, an N or an L it sinks and hums on, for a T it is silent for a moment, and
        //    two vowels that meet have no pause. In fast music the pause is shorter. The long T and K of our own language
        //    are silent for longer than a T.
        {
            // (between the two vowels of a word: how far the level sinks, and for how long it lies more than 25 dB under them)
            struct Gap { double deep = 0.0, silent = 0.0; };
            auto gapOf = [&] (const std::vector<float>& L, const std::vector<float>& R)
            {
                const auto level = levels (L, R, 0.0, 8000.0, 0.010);
                const double top = *std::max_element (level.begin(), level.end());
                long a = 0, b = (long) level.size() - 1;
                while (a < b && level[(size_t) a] < top - 6.0) ++a;
                while (b > a && level[(size_t) b] < top - 6.0) --b;
                const long m = std::min_element (level.begin() + a, level.begin() + b + 1) - level.begin();
                const double under = std::min (*std::max_element (level.begin() + a, level.begin() + m + 1), *std::max_element (level.begin() + m, level.begin() + b + 1));
                Gap gap; gap.deep = under - level[(size_t) m];
                for (long i = a; i <= b; ++i) gap.silent += level[(size_t) i] < under - 25.0 ? 0.001 : 0.0;
                return gap;
            };
            struct Word { const char* name; int kind; double bpm; };       // (kind: 0 it hums on, 1 a T, 2 two vowels meet, 3 a long T or K; bpm: the second vowel on the sixteenth of that tempo, 0 when nobody counts)
            const std::vector<Word> words = { { "Domi", 0, 0.0 }, { "Lumi", 0, 0.0 }, { "Amen", 0, 0.0 }, { "Tene", 0, 0.0 }, { "Dona", 0, 0.0 }, { "Caeli", 0, 0.0 },
                                              { "Aeter", 1, 0.0 }, { "Dies", 2, 0.0 }, { "Kettor", 3, 0.0 }, { "Rekkor", 3, 0.0 }, { "Aeter", 1, 90.0 } };
            std::vector<Gap> gaps (2 * words.size());
            together ((int) gaps.size(), [&] (int k)
            {
                const auto& word = words[(size_t) k / 2];
                auto p = choir (numberOf (word.name), 1); p.layers.voiceType = (k & 1) != 0 ? kWoman : kMan; p.layers.voiceChantPace = word.bpm > 0.0 ? 3 : 0;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                if (word.bpm > 0.0) e->setTransport (word.bpm, 0.0, true);
                e->noteOn (1, (k & 1) != 0 ? kWomanKey : kManKey, 0.8f);
                std::vector<float> L, R; render (*e, 1.3, L, R);
                gaps[(size_t) k] = gapOf (L, R);
            });
            double humsLeast = 100.0, humsMost = 0.0, humsSilent = 0.0, silent = 1.0, silentFast = 0.0, deepFast = 100.0, meet = 0.0, longer = 1.0;
            for (size_t k = 0; k < gaps.size(); ++k)
            {
                const auto& word = words[k / 2]; const auto& gap = gaps[k];
                if (word.kind == 0) { humsLeast = std::min (humsLeast, gap.deep); humsMost = std::max (humsMost, gap.deep); humsSilent = std::max (humsSilent, gap.silent); }
                if (word.kind == 1 && word.bpm == 0.0) silent = std::min (silent, gap.silent);
                if (word.kind == 1 && word.bpm > 0.0) { silentFast = std::max (silentFast, gap.silent); deepFast = std::min (deepFast, gap.deep); }
                if (word.kind == 2) meet = std::max (meet, gap.deep);
                if (word.kind == 3) longer = std::min (longer, gap.silent);
            }
            const double aT = std::max (gaps[12].silent, gaps[13].silent);            // (the T of Aeter, the longer of the two)
            std::printf ("  between two syllables: through an M, an N or an L the level sinks by %.0f to %.0f dB; for a T it lies 25 dB under the vowels for %.0f ms at least (in fast music for %.0f ms at most, and sinks by %.0f dB), for a long T or K for %.0f ms at least; two vowels that meet: %.1f dB\n",
                         humsLeast, humsMost, 1000.0 * silent, 1000.0 * silentFast, deepFast, 1000.0 * longer, meet);
            check (humsLeast > 3.0 && humsMost < 25.0 && humsSilent < 0.005, "Chants, an eyeblink: through an M, an N or an L the voice sinks and hums on");
            check (silent > 0.02 && silent < 0.12 && meet < 4.0, "Chants, an eyeblink: for a T the voice is silent for a moment, and two vowels that meet have no pause");
            check (silentFast < silent && deepFast > 6.0 && longer > 1.3 * aT, "Chants, an eyeblink: in fast music it is shorter, and a long T or K is silent for longer");
        }

        // w) Our own language has a Finnish accent (0.8.0). The first syllable leads every word. T, K and P are dry: the voice
        //    is back sooner behind them than in Latin, and the T stands at the teeth. A V has next to no hiss. An H is dark
        //    behind an A and light behind an I. Sielva, Nievra, Vierno and Ruohk begin on a real I or U, which the mouth leaves
        //    after less than a tenth of a second. And no single R has fewer than two taps.
        {
            // (the first thing a part of the mouth does with breath pressed through it)
            auto bites = [&] (const std::string& name, Part part)
            {
                ChantPlan plan; planOf (numberOf (name), plan);
                for (int g = 0; g < plan.size(); ++g) if (plan[g].part == part && plan[g].bite > 0.0f) return plan[g];
                return Gesture {};
            };
            auto voiceAfter = [&] (const std::string& name) { ChantPlan plan; planOf (numberOf (name), plan); return plan.firstVowelAt(); };
            int two = 0, second = 0, halves = 0, fewTaps = 0; bool rightOnes = true, leaves = true;
            for (int i = 1; i <= kNumChants; ++i)
            {
                const auto& w = kChantWords[(size_t) (i - 1)]; const std::string name = kChants[i - 1].name;
                ChantPlan plan; planOf (i, plan);
                const bool begins = name == "Sielva" || name == "Nievra" || name == "Vierno" || name == "Ruohk";
                rightOnes = rightOnes && (plan.half() >= 0) == begins; halves += plan.half() >= 0 ? 1 : 0;
                if (begins)
                {
                    float left = -1.0f;
                    for (int g = 0; g < plan.size() && left < 0.0f; ++g) if (plan[g].part == Part::tongue && plan[g].to == 0.0f && plan[g].at > plan.firstVowelAt()) left = plan[g].at - plan.firstVowelAt();
                    leaves = leaves && left > 0.02f && left < ChantPlan::kHalfHas + 0.001f;
                }
                if (i <= kLatin || i > kWords) continue;
                if (w.syllables == 2) { ++two; second += kChantDirections[(size_t) (i - 1)].leads != 0 ? 1 : 0; }
                int rs = 0, taps = 0;
                for (int k = 0; k < w.count; ++k) rs += w.sound[k] == Sound::R || w.sound[k] == Sound::Rr ? 1 : 0;
                for (int g = 0; g < plan.size() && g < plan.breathFrom(); ++g) taps += plan[g].part == Part::tip && (plan[g].to == shapeOf (Sound::R).room || plan[g].to == shapeOf (Sound::Rr).room) ? 1 : 0;
                fewTaps += taps < 2 * rs ? 1 : 0;
            }
            const float tLatin = voiceAfter ("Tene"), tOurs = voiceAfter ("Tahkur"), kLatinAt = voiceAfter ("Kyri"), kOurs = voiceAfter ("Kettor");
            const auto teethLatin = bites ("Tene", Part::tip), teeth = bites ("Tahkur", Part::tip), vLatin = bites ("Victo", Part::lips), v = bites ("Vihkar", Part::lips), dark = bites ("Rahk", Part::back), light = bites ("Vihkar", Part::back);
            std::printf ("  our own language: the first syllable leads %d of its %d words of two; behind a T the voice is back after %.0f ms (Latin %.0f), behind a K after %.0f (%.0f); its T stands %.1f cm behind the lips (%.1f); its V hisses %.2f (%.2f); its H lies at %.0f Hz behind an A and at %.0f Hz behind an I; %d words begin on a real I or U\n",
                         two - second, two, 1000.0 * tOurs, 1000.0 * tLatin, 1000.0 * kOurs, 1000.0 * kLatinAt, teeth.where, teethLatin.where, v.bite, vLatin.bite, dark.hz, light.hz, halves);
            check (two == 36 && second == 0 && fewTaps == 0, "Chants, the accent: the first syllable leads every word of our own language, and no R of it has fewer than two taps");
            check (tOurs < tLatin && kOurs < kLatinAt && teeth.where < 0.9f * teethLatin.where && v.bite < 0.25f * vLatin.bite, "Chants, the accent: T and K without a puff, the T at the teeth, a V with next to no hiss");
            check (dark.hz + 1000.0f < light.hz && halves == 4 && rightOnes && leaves, "Chants, the accent: an H as dark or light as the vowel before it, and Sielva, Nievra, Vierno and Ruohk begin on a real I or U");
        }

        // x) A woman who sings alone is calmer (0.8.0). Where the setting starts her vibrato is a third narrower than that of her
        //    kind of voice in an opera, and the level swings less with it than at the end of the setting, where the vibrato is
        //    as wide as ever. A man's is what it was.
        {
            struct Swing { double cents = 0.0, level = 0.0; };
            std::array<Swing, 4> swings {};              // (a woman where the setting starts and at its end, then a man)
            together (4, [&] (int k)
            {
                const int key = k < 2 ? kWomanKey : 57;         // (the man on a note whose ground tone a filter can tell from the overtone above it)
                auto p = choir (kAh + 4, 1); p.layers.voiceType = k < 2 ? kWoman : kMan; p.expression.choirVibratoCents = (k & 1) == 0 ? 8.0f : 20.0f;
                std::vector<float> L, R; play (p, { key }, 3.0, L, R);
                const auto x = lowpassed (std::vector<float> (L.begin() + (long) (1.0 * kSampleRate), L.begin() + (long) (2.8 * kSampleRate)), 1.4 * hzOf (key));
                std::vector<double> times, cents, level;
                for (size_t n = 800; n + 800 < x.size(); ++n) if (x[n - 1] < 0.0f && x[n] >= 0.0f) times.push_back ((double) n - 1.0 + (double) x[n - 1] / ((double) x[n - 1] - (double) x[n]));
                for (size_t n = 0; n + 8 < times.size(); ++n) cents.push_back (1200.0 * std::log2 (8.0 * kSampleRate / (hzOf (key) * (times[n + 8] - times[n]))));
                std::sort (cents.begin(), cents.end());
                if (! cents.empty()) swings[(size_t) k].cents = cents[cents.size() * 95 / 100] - cents[cents.size() * 5 / 100];
                for (double t = 1.0; t + 0.04 < 2.8; t += 0.01) level.push_back (levelDb (L, R, t, t + 0.04));
                std::sort (level.begin(), level.end());
                swings[(size_t) k].level = level[level.size() * 95 / 100] - level[level.size() * 5 / 100];
            });
            std::printf ("  a mezzo-soprano's vibrato: %.0f cents from top to bottom where the setting starts and %.0f at its end, the level swings by %.1f and %.1f dB; a baritone's: %.0f and %.0f cents, %.1f and %.1f dB\n",
                         swings[0].cents, swings[1].cents, swings[0].level, swings[1].level, swings[2].cents, swings[3].cents, swings[2].level, swings[3].level);
            check (swings[0].cents > 40.0 && swings[0].cents < 0.52 * swings[1].cents && swings[2].cents > 0.55 * swings[3].cents, "Chants, a calmer woman: her vibrato is a third narrower where the setting starts, and as wide as ever at its end");
            check (swings[0].level < 0.6 * swings[1].level, "Chants, a calmer woman: the level swings less with it");
        }

        // y) Whoever sings alone is heard swing by swing (0.8.0). No swing of a singer is the last one over again: air goes
        //    through the folds while they swing, and it lies between the overtones of every band. So one singer is not the
        //    machine that repeats itself exactly, and between the overtones there is what a recorded soloist has there. Next to
        //    none of it is at the ground tone or under it, the highest notes have next to none, with Breath at nothing it is
        //    gone, and with four on a note there is none of it: they hide all this in each other. (That those keep every sample:
        //    tools/bench/hash_presets.cpp on the bank shows it.)
        {
            // The ground tone of a quarter of a second, by its crossings: nobody is in tune to the Hertz.
            auto groundTone = [&] (const std::vector<float>& x, int key, double t)
            {
                const auto low = lowpassed (std::vector<float> (x.begin() + (long) ((t - 0.05) * kSampleRate), x.begin() + (long) ((t + 0.3) * kSampleRate)), 1.4 * hzOf (key));
                std::vector<double> times;
                for (size_t n = 800; n + 800 < low.size(); ++n) if (low[n - 1] < 0.0f && low[n] >= 0.0f) times.push_back ((double) n - 1.0 + (double) low[n - 1] / ((double) low[n - 1] - (double) low[n]));
                return times.size() < 9 ? 0.0 : kSampleRate * (double) (times.size() - 1) / (times.back() - times.front());
            };
            // How much there is half way between the overtones of a band, against what there is on them (dB).
            auto between = [&] (const std::vector<float>& x, int key, double fromHz, double toHz)
            {
                double on = 0.0, off = 0.0;
                for (double t = 1.0; t < 2.45; t += 0.25)
                {
                    const double hz = groundTone (x, key, t);
                    if (hz <= 0.0) continue;
                    for (int h = (int) std::ceil (fromHz / hz); hz * (h + 0.5) < toHz; ++h) { on += power (x, t, 0.25, hz * h, 5); off += power (x, t, 0.25, hz * (h + 0.5), 5); }
                }
                return 10.0 * std::log10 (std::max (1e-30, off) / std::max (1e-30, on));
            };
            // How much there is an octave under the ground tone, against the ground tone (dB).
            auto under = [&] (const std::vector<float>& x, int key)
            {
                double on = 0.0, off = 0.0;
                for (double t = 1.0; t < 2.45; t += 0.25)
                {
                    const double hz = groundTone (x, key, t);
                    if (hz > 0.0) { on += power (x, t, 0.25, hz, 5); off += power (x, t, 0.25, 0.5 * hz, 5); }
                }
                return 10.0 * std::log10 (std::max (1e-30, off) / std::max (1e-30, on));
            };
            // (between the overtones a wandering pitch counts as air: so all of this is read with Human at nothing and no vibrato)
            struct Alone { double low = 0.0, mid = 0.0, top = 0.0, under = 0.0; };
            std::array<Alone, 8> heard {};               // a baritone, then a mezzo-soprano: alone; alone with Breath at nothing; four on the note. Then a soprano on a high note: with Breath and without
            together (8, [&] (int k)
            {
                const int who = k < 3 ? kMan : k < 6 ? kWoman : 7, key = k < 3 ? kManKey : k < 6 ? kWomanKey : 81, how = k < 6 ? k % 3 : k - 6;
                auto p = choir (kAh, how == 2 ? 4 : 1); p.layers.voiceType = who; p.expression.choirVibratoCents = 0.0f; p.layers.voiceHuman = 0.0f;
                if (how == 1) p.layers.voiceBreath = 0.0f;
                std::vector<float> L, R; play (p, { key }, 3.0, L, R);
                heard[(size_t) k] = { between (L, key, 1000.0, 2000.0), between (L, key, 2000.0, 3500.0), between (L, key, 5000.0, 8000.0), under (L, key) };
            });
            std::printf ("  between the overtones at 1 to 2, 2 to 3.5 and 5 to 8 kHz, and an octave under the ground tone (dB):\n");
            const char* names[8] = { "a baritone", "  with Breath at nothing", "  four of them", "a mezzo-soprano", "  with Breath at nothing", "  four of them", "a soprano, high", "  with Breath at nothing" };
            for (size_t k = 0; k < 8; ++k) std::printf ("    %-26s %6.1f %6.1f %6.1f   %6.1f\n", names[k], heard[k].low, heard[k].mid, heard[k].top, heard[k].under);
            // (what a recorded soloist has there was measured overtone by overtone, docs/V08_CHANT_NOTES.md: these are the same voices by this test's measure)
            check (heard[0].low > -40.0 && heard[0].low < -29.0 && heard[0].mid > -28.0 && heard[0].mid < -17.0 && heard[0].top > -20.0 && heard[0].top < -9.0, "Chants, a man who sings alone: there is air between the overtones in every band");
            check (heard[3].low > -64.0 && heard[3].low < -52.0 && heard[3].mid > -40.0 && heard[3].mid < -29.0 && heard[3].top > -31.0 && heard[3].top < -20.0, "Chants, a woman who sings alone: there is air between the overtones in every band");
            check (heard[1].low < heard[0].low - 15.0 && heard[1].mid < heard[0].mid - 15.0 && heard[1].top < heard[0].top - 15.0
                   && heard[4].low < heard[3].low - 12.0 && heard[4].mid < heard[3].mid - 15.0 && heard[4].top < heard[3].top - 15.0, "Chants, who sings alone: with Breath at nothing that air is gone");
            check (heard[2].low < heard[0].low - 10.0 && heard[2].mid < heard[0].mid - 10.0 && heard[2].top < heard[0].top - 10.0 && heard[5].mid < heard[3].mid - 8.0, "Chants: four on a note have none of that air");
            check (heard[6].mid < heard[3].mid - 10.0 && heard[6].top < heard[3].top - 12.0, "Chants, who sings alone: an octave higher next to none of that air is left");
            check (heard[0].under < -55.0 && heard[3].under < -55.0, "Chants, who sings alone: an octave under the ground tone there is next to nothing");
        }
    }
    // =========================================================================
    // 32. Which of sixteen words a note sings (0.8.0): the next one, the one of its colour (in FL Studio; elsewhere of its
    //     MIDI channel) or the one a low key calls for; the word that is heard when it is chosen; the sets, and four bars
    //     for four voices.
    // =========================================================================
    if (section ("32", "Words by note colour and by low keys"))
    {
        auto numberOf = [] (const std::string& name) { int n = 0; while (n < kNumChants && name != kChants[n].name) ++n; return n + 1; };
        auto choir = [&] (const std::vector<std::string>& words, WordsBy by, bool oneSyllable = false, float length = 1.0f, int singers = 4)
        {
            EngineParameters p;
            auto& a = p.engineA;
            a.cutoffHz = 16000.0f; a.filterEnvOctaves = 0.0f; a.velocitySens = 0.0f; a.driftAmount = 0.0f;
            a.ampAttack = 0.005f; a.ampDecay = 0.3f; a.ampSustain = 1.0f; a.ampRelease = 0.12f;
            p.ensemble.mix = 0.0f; p.layers.granularMix = 0.0f; p.master.driveDb = 0.0f; p.expression.voiceSpread = 0.6f;
            p.layers.choirEngine = 1; p.layers.voiceModel = 1; p.layers.xyY = 1.0f; p.layers.xyX = 0.0f; p.layers.choirAir = 0.0f; p.layers.voiceBreath = 0.2f;
            p.layers.voiceSingers = singers; p.layers.voiceChantLength = length; p.layers.voiceChantKeys = oneSyllable ? 1 : 0; p.layers.voiceWordsBy = (int) by;
            p.layers.voiceChant = numberOf (words[0]);
            for (size_t i = 1; i < words.size(); ++i) p.layers.voiceVerse[i - 1] = words[i].empty() ? 0 : numberOf (words[i]);
            return p;
        };
        const std::vector<std::string> mass { "Sanctu", "Domi", "Caeli", "Glori", "Hosa", "Bene", "Alle", "Amen", "Kyri", "Pace", "Dona", "Lumi", "Ah", "Eh", "Oh", "Oo" };

        // Keys with a colour. What every place sings is written down at every moment: 0 nothing, 1 the first syllable, 2 the second, 3 both.
        struct Key { double at, lasts; int note, colour = -1; float tells = 0.0f; };        // (tells: how long it will be, as FL Studio says it)
        using Sung = std::vector<std::array<int, 16>>;
        auto engineFor = [] (const EngineParameters& p)
        {
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (kSampleRate); e->setParameters (p, true); e->setTransport (120.0, 0.0, false);
            return e;
        };
        auto play = [] (JousimiesEngine& e, const std::vector<Key>& keys, double seconds, std::vector<float>& L, std::vector<float>& R, bool upFirst = true)
        {
            struct Event { double at; bool down; size_t key; };
            std::vector<Event> events;
            for (size_t k = 0; k < keys.size(); ++k) { events.push_back ({ keys[k].at, true, k }); events.push_back ({ keys[k].at + keys[k].lasts, false, k }); }
            std::stable_sort (events.begin(), events.end(), [&] (const Event& a, const Event& b) { return std::abs (a.at - b.at) > 1e-6 ? a.at < b.at : a.down != b.down && a.down != upFirst; });
            size_t next = 0; const double start = (double) L.size() / kSampleRate;
            Sung sung;
            render (e, seconds, L, R, [&] (double t)
            {
                for (; next < events.size() && events[next].at <= t - start + 1e-9; ++next)
                {
                    const auto& k = keys[events[next].key]; const NoteKey id = (NoteKey) (7000 + events[next].key);
                    NoteExpression x; x.colour = k.colour; x.lasts = k.tells;
                    if (events[next].down) e.noteOn (id, k.note, 0.8f, x); else e.noteOff (id);
                }
                std::array<int, 16> now {};
                for (int i = 0; i < 16; ++i) now[(size_t) i] = e.getSungNow (i);
                sung.push_back (now);
            });
            return sung;
        };
        const auto at = [] (const Sung& s, double t) { return s[std::min (s.size() - 1, (size_t) (t * kSampleRate / kControlBlock) + 1)]; };
        const auto places = [&] (const Sung& s, double t) { std::set<int> which; const auto now = at (s, t); for (int i = 0; i < 16; ++i) if (now[(size_t) i] != 0) which.insert (i); return which; };
        const auto course = [] (const Sung& s, int place)          // (which syllables of a place begin, one after the other: "1212")
        {
            std::string c; int was = 0;
            for (const auto& now : s) { const int is = now[(size_t) place]; for (const int bit : { 1, 2 }) if ((is & bit) != 0 && (was & bit) == 0) c += (char) ('0' + bit); was = is; }
            return c;
        };
        using Set = std::set<int>;

        // a) A chord of four colours sings four words at once, one of one colour a single word, a colour without a word the first
        //    one. A note that has no colour is of the first.
        {
            std::vector<std::string> some { "Sanctu", "Domi", "Caeli", "Amen", "", "", "", "", "", "", "", "", "", "", "", "Lumi" };
            std::vector<float> L, R;
            auto e = engineFor (choir (some, WordsBy::colour));
            const auto s = play (*e, { { 0.0, 1.0, 50, 3 }, { 0.0, 1.0, 57, 2 }, { 0.0, 1.0, 62, 1 }, { 0.0, 1.0, 69, 0 }, { 2.0, 1.0, 62, 15 }, { 2.0, 1.0, 57, 15 }, { 4.0, 1.0, 60, 7 }, { 6.0, 1.0, 60, -1 } }, 8.0, L, R);
            check (places (s, 0.4) == Set { 0, 1, 2, 3 } && places (s, 2.4) == Set { 15 } && places (s, 4.4) == Set { 0 } && places (s, 6.4) == Set { 0 }, "Words by colour: four colours in a chord sing four words, a colour without a word the first one");
            check (course (s, 1) == "12" && course (s, 2) == "12" && course (s, 15) == "12" && places (s, 1.95).empty() && e->getNumActiveVoices() == 0, "Words by colour: every word is sung once, and to its end");
        }

        // b) With one syllable a key every colour goes through its own word, at its own pace, and begins it again after a rest.
        {
            std::vector<float> L, R;
            auto e = engineFor (choir ({ "Sanctu", "Domi" }, WordsBy::colour, true));
            const auto s = play (*e, { { 0.0, 0.5, 69, 0 }, { 0.5, 0.5, 67, 0 }, { 1.0, 0.5, 65, 0 }, { 0.0, 1.0, 57, 1 }, { 1.0, 1.0, 55, 1 }, { 4.0, 0.5, 57, 1 }, { 4.0, 0.5, 60, 1 } }, 5.0, L, R);
            std::printf ("  one syllable a key: the first colour sings %s, the second one %s\n", course (s, 0).c_str(), course (s, 1).c_str());
            check (course (s, 0) == "121" && course (s, 1) == "121", "Words by colour: one syllable a key, and every colour has its own turn");
        }

        // c) A colour that is held sings on while others move: the same word, as loud as it would be alone. And from note to note a
        //    colour goes on without a hole, whether the old key goes up first or the new one down.
        {
            double alone[4] = {}, among[4] = {};
            for (const bool others : { false, true })
            {
                std::vector<Key> keys { { 0.0, 4.0, 74, 0, 4.0f } };
                if (others) for (int i = 0; i < 7; ++i) keys.push_back ({ 0.5 * i, 0.5, i % 2 == 0 ? 54 : 56, 1 + i % 3 });
                std::vector<float> L, R;
                auto e = engineFor (choir ({ "Amen", "Domi", "Caeli", "Bene" }, WordsBy::colour));
                const auto s = play (*e, keys, 5.0, L, R);
                for (int k = 0; k < 4; ++k) (others ? among : alone)[k] = 10.0 * std::log10 (power (L, 0.6 + 0.8 * k, 0.6, hzOf (74), 12) + power (R, 0.6 + 0.8 * k, 0.6, hzOf (74), 12));
                if (others) check (course (s, 0) == "12", "Words by colour: a colour that is held is not hurried on by the others");
            }
            double most = 0.0;
            for (int k = 0; k < 4; ++k) most = std::max (most, std::abs (among[k] - alone[k]));
            std::printf ("  a soprano who holds her note while three others move: never more than %.1f dB off what she sings alone\n", most);
            check (most < 1.5, "Words by colour: a colour that is held sings on as if nobody else was there");

            // Two lines side by side. From key to key there is no hole, whichever key moves first. Inside a word the voices sink through
            // its N or its L for an eyeblink and hum on (0.8.0): that is no hole either, and it is measured apart from the keys. Keys
            // that are let go early leave their gaps.
            double joined[2], inside[2], apart = 0.0;
            for (int order = 0; order < 3; ++order)
            {
                std::vector<Key> keys;
                for (int i = 0; i < 6; ++i) { keys.push_back ({ 0.6 * i, order == 2 ? 0.35 : 0.6, std::array<int, 6> { 60, 62, 64, 62, 60, 59 }[(size_t) i], 0 }); keys.push_back ({ 0.6 * i, order == 2 ? 0.35 : 0.6, std::array<int, 6> { 55, 55, 57, 57, 55, 55 }[(size_t) i], 4 }); }
                std::vector<float> L, R;
                auto e = engineFor (choir ({ "Dona", "", "", "", "Alle" }, WordsBy::colour));
                play (*e, keys, 4.0, L, R, order == 0);
                double atKeys = 0.0, within = 0.0; const double loud = levelDb (L, R, 0.3, 3.3);
                for (double t = 0.4; t < 3.4; t += 0.005)
                {
                    const double middle = t + 0.015, fromKey = std::abs (middle - 0.6 * std::round (middle / 0.6));      // (how far the middle of this piece lies from the nearest key)
                    double& deepest = fromKey < 0.1 ? atKeys : within;
                    deepest = std::min (deepest, levelDb (L, R, t, t + 0.03) - loud);
                }
                if (order == 2) apart = std::min (atKeys, within); else { joined[order] = atKeys; inside[order] = within; }
            }
            std::printf ("  two lines side by side: from key to key the level falls by %.1f dB (up first) and %.1f (down first), inside a word by %.1f and %.1f, with gaps by %.0f\n", -joined[0], -joined[1], -inside[0], -inside[1], -apart);
            check (joined[0] > -10.0 && joined[1] > -10.0 && std::abs (joined[0] - joined[1]) < 3.0 && apart < -30.0, "Words by colour: a line goes on from note to note without a hole, whichever key moves first");
            check (inside[0] > -20.0 && inside[1] > -20.0 && std::abs (inside[0] - inside[1]) < 3.0, "Words by colour: inside a word the voices sink for an eyeblink and hum on");
        }

        // d) Low keys sound nothing. What is played after one of them sings its word until another one is played, and so does what
        //    has begun in the same moment.
        {
            std::vector<float> L, R;
            auto e = engineFor (choir (mass, WordsBy::lowKeys));
            constexpr int low = ChantVerse::kLowKeys;
            play (*e, { { 0.0, 0.5, low }, { 0.1, 0.5, low + 15 } }, 1.0, L, R);
            check (levelDb (L, R, 0.0, 1.0) < -120.0 && e->getNumActiveVoices() == 0 && e->getWordCalled() == 15, "Words by low keys: the keys that call for a word are silent");
            L.clear(); R.clear();
            const auto s = play (*e, { { 0.0, 0.2, low + 2 }, { 0.1, 0.7, 62 }, { 0.8, 0.7, 64 }, { 1.5, 0.2, low + 7 }, { 1.5, 0.7, 60 }, { 2.2, 0.7, 62 }, { 2.2, 0.2, low + 4 }, { 2.9, 0.7, 64 } }, 5.0, L, R);
            check (places (s, 0.5) == Set { 2 } && places (s, 1.2) == Set { 2 } && places (s, 1.9) == Set { 7 } && places (s, 2.6) == Set { 4 } && places (s, 3.4) == Set { 4 }, "Words by low keys: a key calls for a word until another one is played, and for the notes of its own moment");
            check (course (s, 1).empty() && course (s, 2).size() == 4 && course (s, 7) == "12", "Words by low keys: and for nothing else");
        }

        // e) FL Studio says how long a note will be. Then the first vowel of a word has its share of it, and a key that goes up sooner
        //    than that brings the second syllable at once.
        {
            const auto second = [&] (double lasts, float tells, double& ends)
            {
                std::vector<float> L, R;
                auto e = engineFor (choir ({ "Dona" }, WordsBy::colour));
                const auto s = play (*e, { { 0.0, lasts, 57, 0, tells } }, 5.0, L, R);
                double comes = -1.0; ends = -1.0;
                for (size_t i = 0; i < s.size(); ++i) { const double t = (double) i * kControlBlock / kSampleRate; if (s[i][0] == 2 && comes < 0.0) comes = t; if (s[i][0] != 0) ends = t; }
                return comes;
            };
            double end[4];
            const double unknown = second (3.0, 0.0f, end[0]), known = second (3.0, 3.0f, end[1]), sooner = second (0.8, 3.0f, end[2]), quick = second (0.5, 0.5f, end[3]);
            std::printf ("  Dona for 3 s: its second syllable comes after %.2f s, with its length known after %.2f; let go after 0.8 s after %.2f; for half a second after %.2f, and it ends after %.2f\n", unknown, known, sooner, quick, end[3]);
            check (known > 1.0 && known < 2.2 && unknown < 0.6, "Words by colour: where the length of a note is known, both syllables have their share of it");
            check (sooner > 0.8 && sooner < 1.0 && end[2] < 1.6, "Words by colour: and a key that goes up sooner brings the second one");
            check (quick < 0.35 && end[3] < 0.85, "Words by colour: and a word fits into a short note");
        }

        // f) In turn there may be sixteen words too, and then the verse begins again.
        {
            std::vector<Key> keys; std::vector<float> L, R;
            for (int i = 0; i < 18; ++i) keys.push_back ({ 0.6 * i, 0.6, 55 + i % 5 });
            auto e = engineFor (choir (mass, WordsBy::turn));
            const auto s = play (*e, keys, 12.0, L, R);
            bool right = true;
            for (int i = 0; i < 18; ++i) right = right && places (s, 0.6 * i + 0.45) == Set { i % 16 };
            check (right, "Words in turn: sixteen of them, and then the first one again");
        }

        // g) A word that is chosen in the window is heard once, on the key that was played last, and is over by itself. The verse goes on
        //    where it was, and so do the parts of the colours. It passes by Bowshots, and is silent where nobody chants.
        for (const WordsBy by : { WordsBy::turn, WordsBy::colour, WordsBy::lowKeys })
        {
            std::vector<float> L, R;
            auto e = engineFor (choir (mass, by, by == WordsBy::colour));
            auto s = play (*e, { { 0.0, 0.5, 62, 1 } }, 0.6, L, R);
            e->hearWord (12);
            const auto one = play (*e, {}, 0.5, L, R);
            int note = 0;
            for (auto& v : e->getVoices()) if (v.isActive() && v.isHeld()) note = v.getNote();
            e->hearWord (4);
            const auto two = play (*e, {}, 1.0, L, R);
            const auto after = play (*e, { { 2.0, 0.5, 62, 1 }, { 5.0, 0.1, 60, 1 } }, 7.0, L, R);
            const int next = by == WordsBy::turn ? 1 : by == WordsBy::colour ? 1 : 0;
            const std::string syllable = by == WordsBy::colour ? course (after, 1).substr (0, 1) : "1";
            check (note == 62 && places (one, 0.3) == Set { 12 } && places (two, 0.5) == Set { 4 } && places (after, 1.8).empty() && places (after, 2.3) == Set { next } && syllable == "1" && e->getNumActiveVoices() == 0,
                   std::string ("Words, ") + kWordsByNames[(int) by] + ": a chosen word is heard at once, and nothing else is changed by it");
        }
        {
            auto p = choir (mass, WordsBy::colour); p.bowshots.on = 1;
            std::vector<float> L, R;
            auto e = engineFor (p);
            e->hearWord (12);
            const auto s = play (*e, {}, 3.0, L, R);
            const bool once = places (s, 0.5) == Set { 12 } && places (s, 2.5).empty();
            p.layers.choirEngine = 0; p.layers.voiceChant = 0;
            e = engineFor (p); L.clear(); R.clear();
            e->hearWord (0);
            render (*e, 1.0, L, R);
            check (once && levelDb (L, R, 0.0, 1.0) < -120.0, "Words: with Bowshots on it is one word too, and where nobody chants there is none");
        }

        // h) The sets have sixteen different words. The last four, or the first five, are held vowels.
        {
            bool right = kNumReadySets == 7;
            for (const auto& set : kReadySets)
            {
                std::set<int> words; int vowels = 0;
                for (int i = 0; i < 16; ++i) { words.insert (chantIn (set.words, i)); vowels += isHeldVowel (chantIn (set.words, i)) ? 1 : 0; }
                right = right && words.size() == 16 && chantIn (set.words, 16) == 0 && (vowels == 4 ? isHeldVowel (chantIn (set.words, 12)) : vowels == 5 && isHeldVowel (chantIn (set.words, 0)));
            }
            check (right, "Words: seven sets of sixteen different words, each with its held vowels");
        }

        // i) Four bars for four voices. By colour they sing four words in four parts, otherwise one word after the other together; every word
        //    is there when its bar says so. The music leads by step, in four parts that never cross, and its last bar leaves room to breathe.
        {
            const auto bars = [&] (const std::vector<std::string>& words, WordsBy by, bool one)
            {
                const auto p = choir (words, by, one);
                std::vector<Key> keys; std::vector<float> L, R;
                for (const auto& n : chantScore (p.layers.verse(), by, one)) keys.push_back ({ 0.5 * n.at, 0.5 * n.len, n.note, n.colour, (float) (0.5 * n.len) });      // (120 beats a minute)
                auto e = engineFor (p);
                return play (*e, keys, 9.0, L, R);
            };
            for (const bool one : { false, true })
            {
                const auto colours = bars (mass, WordsBy::colour, one), low = bars (mass, WordsBy::lowKeys, one), turn = bars (mass, WordsBy::turn, one);
                const auto who = [&] (const Sung& s) { std::vector<Set> v; for (const double t : { 0.7, 2.7, 4.7, 5.7, 6.7 }) v.push_back (places (s, t)); return v; };
                check (who (colours) == std::vector<Set> { { 0 }, { 1, 15 }, { 2, 12, 15 }, { 2, 12, 15 }, { 7 } }, one ? "Four bars by colour, a syllable a key: every word is in its place" : "Four bars by colour: every word is in its place");
                check (who (low) == std::vector<Set> { { 0 }, { 1 }, { 2 }, { 2 }, { 7 } } && who (turn) == std::vector<Set> { { 0 }, { 1 }, { 2 }, { 3 }, { 4 } }, one ? "Four bars by low keys and in turn, a syllable a key: the same" : "Four bars by low keys and in turn: the same");
                check (course (colours, 0) == "12" && course (colours, 7) == "12" && course (colours, 2) == "1212" && course (colours, 15) == "1" && course (colours, 12) == "1", "Four bars: every word is sung to its end, and the vowels are held");
            }
            // (other words: a verse of eight without vowels, one word alone, the vowels first)
            const auto roles = [&] (const std::vector<std::string>& words)
            {
                std::set<int> colours; double last = 0.0;
                for (const auto& n : chantScore (choir (words, WordsBy::colour).layers.verse(), WordsBy::colour, false)) { colours.insert (n.colour); last = std::max (last, n.at + n.len); }
                return last == 15.5 ? colours : Set {};
            };
            check (roles ({ "Kyri", "Domi", "Mise", "Salve", "Libe", "Cor", "Pace", "Amen" }) == Set { 0, 1, 2, 3, 4, 7 } && roles ({ "Lux" }) == Set { 0 } && roles ({ "Ah", "Eh", "Ee", "Oh", "Oo", "Ave", "Alle", "Amen", "Dona" }) == Set { 0, 1, 2, 4, 7 }
                   && roles ({ "Rex", "", "", "Oo" }) == Set { 0, 3 } && chantScore ({}, WordsBy::colour, false).empty(), "Four bars: they are there for any words");

            std::array<std::map<double, int>, 4> part;         // (basses to sopranos: the note at every beat)
            for (double beat = 0.0; beat < 15.5; beat += 1.0)
            {
                std::vector<int> now;
                for (const auto& n : chantScore (choir (mass, WordsBy::colour).layers.verse(), WordsBy::colour, false)) if (n.at <= beat && beat < n.at + n.len) now.push_back (n.note);
                std::sort (now.begin(), now.end());
                if (now.size() == 4) for (size_t v = 0; v < 4; ++v) part[v][beat] = now[v];
            }
            bool full = true, apartToo = true, noFifths = true; int widest = 0;
            for (size_t v = 0; v < 4; ++v) full = full && part[v].size() == 16;
            for (double beat = 1.0; full && beat < 15.5; beat += 1.0)
                for (size_t v = 0; v < 4; ++v)
                {
                    const int step = part[v][beat] - part[v][beat - 1.0];
                    if (v > 0) widest = std::max (widest, std::abs (step));
                    for (size_t w = v + 1; w < 4; ++w)
                    {
                        apartToo = apartToo && part[w][beat] > part[v][beat];
                        const int was = part[w][beat - 1.0] - part[v][beat - 1.0], is = part[w][beat] - part[v][beat];
                        if (step != 0 && was == is) noFifths = noFifths && is % 12 != 7 && is % 12 != 0;      // (no two parts move side by side in fifths or octaves)
                    }
                }
            check (full && apartToo && noFifths && widest <= 4, "Four bars: four parts that never cross, go by small steps, and never side by side in fifths");

            const auto file = bowMidiFile (chantScore (choir (mass, WordsBy::colour).layers.verse(), WordsBy::colour, false), 120.0, "Sanctu for four voices");
            Set channels; int notes = 0;
            for (size_t i = 22; i + 3 < file.size(); ++i) if ((file[i] & 0xf0) == 0x90 && file[i + 1] >= 40 && file[i + 1] <= 74 && (file[i + 2] == 102 || file[i + 2] == 89)) { channels.insert (file[i] & 15); ++notes; }
            check (channels == Set { 0, 1, 2, 7, 12, 15 } && notes == 15, "Four bars: in the MIDI file every colour is a channel");
        }

        // j) Whatever is played and whatever is changed meanwhile: it stays in bounds, nothing hangs, and nothing had to be started anew.
        {
            uint32_t seed = 0x5EEDu;
            const auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) / 16777216.0f; };
            auto e = engineFor (choir (mass, WordsBy::colour));
            std::vector<float> L, R; std::vector<NoteKey> held; NoteKey id = 100; bool finite = true; double peak = 0.0;
            for (int step = 0; step < 240; ++step)
            {
                if (step % 24 == 0)
                {
                    auto p = choir (mass, (WordsBy) (int) (rnd() * 2.99f), rnd() < 0.4f, rnd(), 1 + (int) (rnd() * 5.0f));
                    p.layers.voiceSection = rnd() < 0.5f ? 0 : 6; p.layers.voiceStage = rnd() < 0.5f ? 0.0f : 0.8f; p.layers.voiceRobot = rnd() < 0.15f; p.layers.voiceType = (int) (rnd() * 7.99f); p.layers.voiceRegister = (int) (rnd() * 6.99f);
                    p.bowshots.on = rnd() < 0.15f ? 1 : 0;
                    e->setParameters (p);
                }
                for (int n = (int) (rnd() * 3.5f); n > 0; --n)
                {
                    NoteExpression x; x.colour = (int) (rnd() * 17.0f) - 1; x.lasts = rnd() < 0.5f ? 0.0f : 3.0f * rnd();
                    e->noteOn (++id, rnd() < 0.1f ? ChantVerse::kLowKeys + (int) (rnd() * 15.9f) : 43 + (int) (rnd() * 40.0f), 0.2f + 0.8f * rnd(), x);
                    held.push_back (id);
                }
                while (! held.empty() && (rnd() < 0.45f || held.size() > 9)) { const size_t k = (size_t) (rnd() * 0.999f * (float) held.size()); e->noteOff (held[k]); held.erase (held.begin() + (long) k); }
                if (rnd() < 0.05f) e->hearWord ((int) (rnd() * 15.9f));
                L.clear(); R.clear();
                render (*e, 0.02 + 0.2 * rnd(), L, R);
                for (size_t i = 0; i < L.size(); ++i) { finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]); peak = std::max (peak, (double) std::max (std::abs (L[i]), std::abs (R[i]))); }
            }
            for (const NoteKey k : held) e->noteOff (k);
            render (*e, 4.0, L, R);
            check (finite && peak < 1.01 && e->getNumActiveVoices() == 0 && e->getRecoveryCount() == 0, "Words: whatever is played and changed, it stays in bounds and nothing hangs");
        }

        // k) Eight notes in eight colours cost hardly more than eight notes of one word.
        {
            auto p = choir (mass, WordsBy::colour); p.layers.voiceSection = 4; p.layers.voiceStage = 0.6f;
            auto one = p; one.layers.voiceWordsBy = (int) WordsBy::turn; for (int& v : one.layers.voiceVerse) v = 0;
            auto again = [] (JousimiesEngine& e, int block)
            {
                if (block % 47 != 0) return;
                for (int i = 0; i < 8; ++i) { NoteExpression x; x.colour = i; e.noteOn ((NoteKey) (i + 1), 48 + 3 * i, 0.8f, x); }
            };
            const auto loads = costs ({ one, p }, 4.0, again, [] (const std::vector<double>& c) { return c[1] < 1.15 * c[0]; });
            std::printf ("  8 notes twice a second: of one word %.2f %%, in eight colours %.2f %% of one core\n", loads[0], loads[1]);
            check (loads[1] < 1.3 * loads[0], "Words by colour: eight words cost hardly more than one");
        }

        // l) The presets for it: 24 behind the sixty that chant, four or five for each genre. Each has sixteen different words that last
        //    as long as their notes, with the held vowels in the same places, so what is written for one of them can be sung by the next.
        //    Twelve are Latin, eight in our own language, and four are about vowels. Every colour sings the word that stands in its place.
        {
            const auto& bank = factoryBank();
            const std::vector<int> vowels { numberOf ("Ah"), numberOf ("Eh"), numberOf ("Ee"), numberOf ("Oh"), numberOf ("Oo") }, four { vowels[0], vowels[1], vowels[3], vowels[4] };
            std::map<std::string, int> genres; int latin = 0, own = 0, held = 0, robots = 0, syllables = 0; bool all = bank.size() >= 1234, sings = true;
            for (size_t i = 1180; i < std::min<size_t> (1204, bank.size()); ++i)
            {
                auto p = presets::parametersFrom (bank[i].text);
                const auto verse = p.layers.verse();
                const std::vector<int> words (verse.word, verse.word + verse.count);
                ++genres[bank[i].genre]; robots += p.layers.voiceRobot ? 1 : 0; syllables += p.layers.voiceChantKeys;
                all = all && bank[i].category == "Chants" && words.size() == 16 && std::set<int> (words.begin(), words.end()).size() == 16
                          && p.layers.voiceWordsBy == (int) WordsBy::colour && p.layers.voiceChantLength == 1.0f && p.bowshots.on == 0 && ! p.gate.on
                          && bank[i].text.find ("\"fxDlOn\" value=\"1\"") == std::string::npos && bank[i].text.find ("note colour") != std::string::npos;
                if (words[0] == vowels[0]) { ++held; all = all && std::equal (vowels.begin(), vowels.end(), words.begin()); }
                else
                {
                    ++(words[0] <= 48 ? latin : own);
                    all = all && std::equal (four.begin(), four.end(), words.begin() + 12);
                    for (int w = 0; w < 12; ++w) all = all && (words[(size_t) w] <= 48) == (words[0] <= 48) && ! isHeldVowel (words[(size_t) w]);
                }
                p.layers.voiceSection = 0; p.layers.voiceSingers = 1;                   // (who sings it is not what is looked at here)
                std::vector<Key> keys; std::vector<float> L, R;
                for (int c = 0; c < 16; ++c) keys.push_back ({ 0.25 * c, 0.2, 60, c });
                auto e = engineFor (p);
                const auto s = play (*e, keys, 4.2, L, R);
                for (int c = 0; c < 16; ++c) sings = sings && places (s, 0.25 * c + 0.15).count (c) == 1;
            }
            std::printf ("  %d presets by colour: %d Latin, %d in our own language, %d of vowels; %d are the robot's, %d sing a syllable a key\n", (int) std::min<size_t> (1204, bank.size()) - 1180, latin, own, held, robots, syllables);
            bool spread = genres.size() == 5;
            for (const auto& [genre, many] : genres) spread = spread && many >= 4 && many <= 5;
            check (all && latin == 12 && own == 8 && held == 4 && spread, "Presets by colour: twelve Latin, eight in our own language, four of vowels, sixteen words each, in every genre");
            check (sings, "Presets by colour: every colour sings the word that stands in its place");
        }
    }

    //==========================================================================
    if (section ("33", "What every instance does all the time, and the engine as the plugin runs it"))
    {
        auto sameBits = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            long different = a.size() == b.size() ? 0 : 1;
            for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) if (std::memcmp (&a[i], &b[i], sizeof (float)) != 0) ++different;
            return different;
        };

        // ---- The limiter keeps the least gain of its look-ahead from sample to sample. The plain way reads the whole
        //      window through for every sample (as it did up to 0.8.0): both must give the same samples, bit for bit.
        {
            struct Plain
            {
                std::vector<float> delayL, delayR, history;
                size_t pos = 0;
                float  gain = 1.0f, attack = 0.0f, release = 0.0f;
                void prepare (float sr)
                {
                    const int ahead = std::max (1, (int) std::lround (0.0015f * sr));
                    delayL.assign ((size_t) ahead + 1, 0.0f); delayR = delayL; history.assign ((size_t) ahead + 1, 1.0f);
                    attack = std::exp (-4.6f / (float) ahead); release = std::exp (-1.0f / (0.150f * sr));
                    pos = 0; gain = 1.0f;
                }
                void process (float* l, float* r, int n, float ceilingDb)
                {
                    const float  ceiling = dbToGain (ceilingDb);
                    const size_t len = delayL.size();
                    for (int i = 0; i < n; ++i)
                    {
                        const float peak = std::max (std::abs (l[i]), std::abs (r[i])), required = peak > ceiling ? ceiling / peak : 1.0f;
                        history[pos] = required; delayL[pos] = l[i]; delayR[pos] = r[i];
                        float target = 1.0f;
                        for (float h : history) target = std::min (target, h);
                        const float coef = target < gain ? attack : release;
                        gain = target + coef * (gain - target);
                        const size_t read = (pos + 1) % len;
                        l[i] = clampf (delayL[read] * gain, -ceiling, ceiling);
                        r[i] = clampf (delayR[read] * gain, -ceiling, ceiling);
                        pos = read;
                    }
                }
            };
            constexpr int kKinds = 8;
            const long total = (long) (6.0 * kSampleRate);
            long different = 0;
            double plainSeconds = 1.0e9, nowSeconds = 1.0e9;
            Random dice (33);
            for (const float sr : { 48000.0f, 44100.0f, 96000.0f })
                for (int kind = 0; kind < kKinds; ++kind)
                {
                    std::vector<float> l ((size_t) total), r ((size_t) total);
                    float phase = 0.0f;
                    for (long i = 0; i < total; ++i)
                    {
                        const double t = (double) i / (double) sr;
                        float level = 0.0f;
                        switch (kind)
                        {
                            case 0:  level = 0.3f; break;                                                // never over the ceiling
                            case 1:  level = 3.0f; break;                                                // always
                            case 2:  level = std::fmod (t, 1.0) < 0.5 ? 4.0f : 0.0f; break;                // bursts and silence
                            case 3:  level = 2.0f * (float) std::exp (-3.0 * std::fmod (t, 2.0)); break;  // falls through it
                            case 4:  level = 0.05f + 2.0f * (float) (std::fmod (t, 3.0) / 3.0); break;      // rises through it
                            case 5:  level = i % 97 == 0 ? 30.0f : 0.2f; break;                           // lone spikes
                            case 6:  level = 1.0f + 0.5f * dice.nextBipolar(); break;                     // around it
                            default: level = std::fmod (t, 2.0) < 1.0 ? 1.5f : 0.0f; break;
                        }
                        phase += 220.0f / sr; phase -= std::floor (phase);
                        l[(size_t) i] = level * (kind == 6 ? dice.nextBipolar() : std::sin (kTwoPi * phase));
                        r[(size_t) i] = level * (kind == 5 ? dice.nextBipolar() : std::sin (kTwoPi * phase * 1.5f + 0.3f));
                    }
                    if (kind == 7)      // (and what is no number at all, too large, too small, or nothing with a sign)
                    {
                        l[1000] = std::numeric_limits<float>::quiet_NaN(); r[2000] = std::numeric_limits<float>::infinity(); l[3000] = -std::numeric_limits<float>::infinity();
                        r[4000] = std::numeric_limits<float>::quiet_NaN(); l[5000] = 1.0e30f; r[6000] = 1.0e-30f; l[7000] = -0.0f;
                    }
                    const float ceilings[3] = { -0.1f, -6.0f, -0.5f };
                    for (int go = 0; go < 2; ++go)
                    {
                        SoftLimiter now;  now.prepare (sr);
                        Plain plain;      plain.prepare (sr);
                        auto a = l, b = r, c = l, d = r;
                        const auto t0 = std::chrono::steady_clock::now();
                        for (long at = 0; at + kControlBlock <= total; at += kControlBlock) plain.process (a.data() + at, b.data() + at, kControlBlock, ceilings[(at / 48000 / 2) % 3]);
                        const auto t1 = std::chrono::steady_clock::now();
                        for (long at = 0; at + kControlBlock <= total; at += kControlBlock) now.process (c.data() + at, d.data() + at, kControlBlock, ceilings[(at / 48000 / 2) % 3]);
                        const auto t2 = std::chrono::steady_clock::now();
                        if (go == 0)
                        {
                            different += sameBits (a, c) + sameBits (b, d);
                            // (and after a reset in the middle of its work)
                            now.reset(); plain.prepare (sr);
                            auto e = l, f = r, g = l, h = r;
                            plain.process (e.data(), f.data(), 4000, -0.1f); now.process (g.data(), h.data(), 4000, -0.1f);
                            different += sameBits (e, g) + sameBits (f, h);
                        }
                        if (sr == 48000.0f && kind < 2) { plainSeconds = std::min (plainSeconds, std::chrono::duration<double> (t1 - t0).count()); nowSeconds = std::min (nowSeconds, std::chrono::duration<double> (t2 - t1).count()); }
                    }
                }
            std::printf ("  the limiter: %ld samples different from the plain way; 6 s cost %.2f ms the plain way and %.2f ms now\n", different, 1000.0 * plainSeconds, 1000.0 * nowSeconds);
            check (different == 0, "The limiter: the same samples as reading its whole look-ahead through for every sample (never, always and now and then over the ceiling, spikes, no numbers; three sample rates; after a reset)");
            check (nowSeconds < 0.5 * plainSeconds, "The limiter: less than half the work of the plain way");
        }

        // ---- The string body keeps what its seven filters count with for as long as Body, Size and Brightness stand
        //      still. The plain way works them out before every block: the same samples, bit for bit.
        {
            struct Plain
            {
                float z1[StringBody::kNumSections][2] = {}, z2[StringBody::kNumSections][2] = {};
                void process (const StringBodyParams& p, float sr, float* l, float* r, int n)
                {
                    const auto sections = StringBody::design (p);
                    for (int i = 0; i < StringBody::kNumSections; ++i)
                    {
                        const auto& sec = sections[(size_t) i];
                        const float A = std::pow (10.0f, sec.gainDb / 40.0f);
                        float g = std::tan (kPi * clampf (sec.hz, 10.0f, sr * 0.45f) / sr), k = 1.0f / sec.q;
                        float m0 = 1.0f, m1 = 0.0f, m2 = 0.0f;
                        switch (sec.kind)
                        {
                            case StringBody::Kind::highpass:  m1 = -k; m2 = -1.0f; break;
                            case StringBody::Kind::bell:      k = 1.0f / (sec.q * A); m1 = k * (A * A - 1.0f); break;
                            case StringBody::Kind::lowShelf:  g /= std::sqrt (A); m1 = k * (A - 1.0f); m2 = A * A - 1.0f; break;
                            case StringBody::Kind::highShelf: g *= std::sqrt (A); m0 = A * A; m1 = k * (1.0f - A) * A; m2 = 1.0f - A * A; break;
                        }
                        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                        float* channel[2] = { l, r };
                        for (int c = 0; c < 2; ++c)
                        {
                            float s1 = z1[i][c], s2 = z2[i][c];
                            float* x = channel[c];
                            for (int j = 0; j < n; ++j)
                            {
                                const float v3 = x[j] - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
                                s1 = 2.0f * v1 - s1;
                                s2 = 2.0f * v2 - s2;
                                x[j] = m0 * x[j] + m1 * v1 + m2 * v2;
                            }
                            z1[i][c] = s1; z2[i][c] = s2;
                        }
                    }
                }
            };
            long different = 0;
            int  stood = 0, moved = 0;
            Random dice (34);
            for (const float sr : { 48000.0f, 44100.0f })
            {
                StringBody now;
                now.prepare (48000.0f);                        // (what it kept for another sample rate must not be used)
                { float l[kControlBlock] = {}, r[kControlBlock] = {}; now.process ({ 0.6f, 0.35f, 0.5f }, l, r, kControlBlock); }
                now.prepare (sr);
                Plain plain;
                const int blocks = (int) (8.0 * sr / kControlBlock);
                std::vector<float> a, b, c, d;
                StringBodyParams p { 0.6f, 0.35f, 0.5f }, before = p;
                float phase = 0.0f;
                for (int block = 0; block < blocks; ++block)
                {
                    const double t = block * kControlBlock / (double) sr;
                    // two seconds as they are, two with every setting on its way, then steps now and then, back to the first ones, and silence
                    if (t >= 2.0 && t < 4.0) { p.body = 0.6f + 0.2f * (float) (t - 2.0); p.size = 0.35f + 0.3f * (float) (t - 2.0); p.brightness = 0.5f - 0.2f * (float) (t - 2.0); }
                    else if (t >= 4.0 && t < 6.0 && block % 97 == 0) { p.body = dice.nextUnipolar(); p.size = dice.nextUnipolar(); p.brightness = dice.nextUnipolar(); }
                    else if (t >= 6.0) p = { 0.6f, 0.35f, 0.5f };
                    (p.body == before.body && p.size == before.size && p.brightness == before.brightness ? stood : moved) += 1;
                    before = p;
                    float l[kControlBlock], r[kControlBlock];
                    for (int j = 0; j < kControlBlock; ++j)
                    {
                        phase += 196.0f / sr; phase -= std::floor (phase);
                        const float loud = t < 7.0 ? 0.3f : 0.0f;                       // (the last second: nothing comes in, the filters ring out)
                        l[j] = loud * (2.0f * phase - 1.0f + 0.2f * dice.nextBipolar());
                        r[j] = loud * (1.0f - 2.0f * phase + 0.2f * dice.nextBipolar());
                    }
                    float l2[kControlBlock], r2[kControlBlock];
                    std::copy (l, l + kControlBlock, l2); std::copy (r, r + kControlBlock, r2);
                    now.process (p, l, r, kControlBlock);
                    plain.process (p, sr, l2, r2, kControlBlock);
                    a.insert (a.end(), l, l + kControlBlock);   b.insert (b.end(), r, r + kControlBlock);
                    c.insert (c.end(), l2, l2 + kControlBlock); d.insert (d.end(), r2, r2 + kControlBlock);
                }
                different += sameBits (a, c) + sameBits (b, d);
            }
            std::printf ("  the string body: %ld samples different from the plain way, over %d blocks whose settings stood and %d whose settings had moved\n", different, stood, moved);
            check (different == 0 && stood > 1000 && moved > 1000, "The string body: the same samples as working its filters out before every block, with the settings standing, moving and stepping, at two sample rates");
        }

        // ---- The grains: the layer reads only as far as its last grain that is under way. None may ever be beyond that.
        {
            GranularLayer layer;
            layer.prepare ((float) kSampleRate, 0x51u);
            GranularParams gp;
            Random dice (35);
            bool reads = true;
            int  most = 0, runsDry = 0, comesBack = 0;
            float phase = 0.0f;
            double heard = 0.0;
            const int blocks = (int) (40.0 * kSampleRate / kControlBlock);
            for (int block = 0; block < blocks; ++block)
            {
                const double t = block * kControlBlock / kSampleRate;
                // settings on the move: short and long grains, few and so many that the pool is full; every eight seconds two without new grains
                if (block % 300 == 0) { gp.grainSeconds = 0.02f + 0.5f * dice.nextUnipolar(); gp.overlap = 1.0f + 40.0f * dice.nextUnipolar(); gp.pitchSemis = -12.0f + 24.0f * dice.nextUnipolar(); gp.positionSeconds = 0.1f + dice.nextUnipolar(); }
                const bool spawns = std::fmod (t, 8.0) < 6.0;
                if (t > 20.0 && t < 20.01) layer.reset();                                          // (in the middle of its work)
                float l[kControlBlock], r[kControlBlock], outL[kControlBlock] = {}, outR[kControlBlock] = {};
                for (int j = 0; j < kControlBlock; ++j) { phase += 330.0f / (float) kSampleRate; phase -= std::floor (phase); l[j] = r[j] = 0.4f * std::sin (kTwoPi * phase); }
                layer.setParameters (gp);
                layer.process (l, r, outL, outR, kControlBlock, spawns);
                reads = reads && layer.readsEveryGrain();
                const int underWay = layer.grainsUnderWay();
                most = std::max (most, underWay);
                if (! spawns && underWay == 0) ++runsDry;
                if (spawns && underWay > 0 && std::fmod (t, 8.0) < 0.5) ++comesBack;
                for (int j = 0; j < kControlBlock; ++j) heard += (double) outL[j] * outL[j] + (double) outR[j] * outR[j];
            }
            std::printf ("  the grains: at most %d of %d under way; %d blocks with none, %d blocks in which they came back\n", most, GranularLayer::kMaxGrains, runsDry, comesBack);

            // The table a grain fades in and out by: whatever its length, it reads no place beyond the table's end.
            // (At its last sample a grain can come out at the very end of the table through rounding, and reads the
            // place after that as well: so the table has two places behind its end, and some lengths do get there.)
            int furthest = 0;
            long atTheEnd = 0;
            for (int n = 64; n <= 400000; ++n)
            {
                const float whole = (float) n;
                float below = whole, above = whole;
                for (int step = 0; step < 3; ++step)
                {
                    for (const float len : { below, above, whole + 0.25f * (float) (step + 1) })
                    {
                        const int place = GranularLayer::lastTablePlace (len);
                        furthest = std::max (furthest, place);
                        if (place == GranularLayer::kWindowSize + 1) ++atTheEnd;
                    }
                    below = std::nextafter (below, 0.0f);
                    above = std::nextafter (above, 1.0e9f);
                }
            }
            std::printf ("  the fade table of the grains: the furthest place read is %d of %d, and %ld of the lengths tried read that far\n", furthest, GranularLayer::kTablePlaces, atTheEnd);
            check (furthest == GranularLayer::kWindowSize + 1 && furthest < GranularLayer::kTablePlaces && atTheEnd > 0, "The grains: no length of a grain reads beyond the end of the table it fades by");
            check (reads && most == GranularLayer::kMaxGrains && runsDry > 100 && comesBack > 100 && heard > 1.0, "The grains: none is ever under way beyond the place the layer reads to, with a full pool, none at all, a reset, and when they come back");
        }

        // ---- The engine as the plugin runs it: denormal numbers off (Tests/DenormalsOff.h). Every other test plays it
        //      with them on. What there is to hear must be the same, sample for sample, and nothing may go wrong when
        //      a tail has died away to exactly nothing.
        if (jousimies::DenormalsOff::works)
        {
            struct Take { std::vector<float> l, r; int restarts = 0; };
            auto play = [] (const EngineParameters& patch, bool asThePlugin, double tail)
            {
                std::unique_ptr<jousimies::DenormalsOff> off;
                if (asThePlugin) off = std::make_unique<jousimies::DenormalsOff>();
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate);
                e->setParameters (patch, true);
                Take take;
                const int chord[] = { 48, 55, 60, 64, 72 };
                for (int k = 0; k < 5; ++k) e->noteOn ((NoteKey) (k + 1), chord[k], 0.5f + 0.1f * (float) k);
                render (*e, 1.5, take.l, take.r);
                for (int k = 0; k < 5; ++k) e->noteOff ((NoteKey) (k + 1));
                render (*e, tail, take.l, take.r);
                for (int k = 0; k < 3; ++k) e->noteOn ((NoteKey) (k + 11), chord[k] + 2, 0.7f);      // (and out of that silence)
                render (*e, 1.0, take.l, take.r);
                for (int k = 0; k < 3; ++k) e->noteOff ((NoteKey) (k + 11));
                render (*e, 2.0, take.l, take.r);
                take.restarts = e->getRecoveryCount();
                return take;
            };
            auto fromFactory = [] (const std::string& name)
            {
                for (const auto& p : factoryBank()) if (p.name == name) return presets::parametersFrom (p.text);
                std::printf ("  !! no factory preset called %s\n", name.c_str());
                ++failures;
                return EngineParameters {};
            };
            auto dry = measurementPreset();
            dry.engineA.ampRelease = 0.05f;
            struct Case { const char* name; EngineParameters patch; double tail; };
            const std::vector<Case> cases = { { "a dry string machine", dry, 4.0 }, { "Solina Strings 77", loadPreset ("Solina Strings 77"), 8.0 }, { "Pizzicato Machine", loadPreset ("Pizzicato Machine"), 6.0 },
                                              { "Frozen Cathedral", loadPreset ("Frozen Cathedral"), 6.0 }, { "TEST FX Chain", loadPreset ("TEST FX Chain"), 6.0 },
                                              { "Violins and Aahs", fromFactory ("Violins and Aahs"), 5.0 }, { "Full String Orchestra", fromFactory ("Full String Orchestra"), 5.0 },
                                              { "Elven Snow", fromFactory ("Elven Snow"), 5.0 }, { "Cathedral of Voices", fromFactory ("Cathedral of Voices"), 5.0 } };
            bool same = true, whole = true;
            long small = 0, silentAtTheEnd = 0;
            for (const auto& c : cases)
            {
                const Take tests = play (c.patch, false, c.tail), plugin = play (c.patch, true, c.tail);
                long loud = 0, tiny = 0, noNumber = 0;
                for (const auto* pair : { &tests.l, &tests.r })
                {
                    const auto& a = *pair; const auto& b = pair == &tests.l ? plugin.l : plugin.r;
                    for (size_t i = 0; i < a.size(); ++i)
                    {
                        if (! std::isfinite (b[i])) ++noNumber;
                        if (std::memcmp (&a[i], &b[i], sizeof (float)) == 0) continue;
                        (std::abs (a[i]) > 1.0e-30f || std::abs (b[i]) > 1.0e-30f ? loud : tiny) += 1;
                    }
                }
                // (the last tenth of a second of the first tail)
                const size_t endOfTail = (size_t) ((1.5 + c.tail) * kSampleRate);
                bool silent = true;
                for (size_t i = endOfTail - 4800; i < endOfTail; ++i) silent = silent && plugin.l[i] == 0.0f && plugin.r[i] == 0.0f;
                std::printf ("  %-22s %ld samples differ where there is something to hear, %ld where there is not; restarts %d and %d; %s at the end of its tail\n",
                             c.name, loud, tiny, tests.restarts, plugin.restarts, silent ? "exactly silent" : "not yet nothing");
                same  = same && loud == 0;
                whole = whole && noNumber == 0 && tests.restarts == 0 && plugin.restarts == 0;
                small += tiny;
                silentAtTheEnd += silent ? 1 : 0;
            }
            check (same, "As the plugin runs it: the same samples as in every other test, wherever there is something to hear (nine sounds, their tails, and notes out of the silence)");
            check (whole, "As the plugin runs it: no restart, and never a sample that is no number");
            check (small > 0 && silentAtTheEnd >= 2, "As the plugin runs it: a tail dies away to exactly nothing, where the tests go on counting with numbers too small to hear");

            // What an instance costs when nothing is played, and with eight keys held: the least of several goes, in turn.
            {
                const jousimies::DenormalsOff asThePlugin;
                const auto patch = loadPreset ("Solina Strings 77");
                const auto loads = costs ({ patch, patch }, 3.0, [n = 0] (JousimiesEngine& e, int block) mutable { if (block == 0) { if (n++ % 2 == 1) eightKeys (e, 0); } },
                                          [] (const std::vector<double>& least) { return least[0] < 3.0; });
                std::printf ("  Solina Strings 77 as the plugin runs it: silent %.2f %%, eight keys held %.2f %% of one core\n", loads[0], loads[1]);
                check (loads[0] < 5.0, "A silent instance costs under 5 % of one core on this machine");
                check (loads[0] < loads[1], "A silent instance costs less than one that plays");
            }
        }
        else std::printf ("  (this computer cannot switch denormal numbers off: the engine is not played as the plugin runs it)\n");
    }

    // =========================================================================
    // 34. Intelligent strings (1.0.0): the players of the Acoustic engine read the notes (AcousticReading.h). First what a
    //     note is read as, before anything sounds; then what is heard of it.
    // =========================================================================
    if (section ("34", "Intelligent strings: the players read the notes"))
    {
        using Stroke = AcousticArticulation;
        const auto called = [] (int stroke) { return stroke >= 0 && stroke < (int) Stroke::count ? kAcousticArticulationNames[stroke] : "nothing"; };
        const int kPizzicato = (int) Stroke::pizzicato, kSpiccato = (int) Stroke::spiccato, kStaccato = (int) Stroke::staccato, kSustain = (int) Stroke::sustain,
                  kTremolo = (int) Stroke::tremolo, kHarmonics = (int) Stroke::harmonics, kSnap = (int) Stroke::snapPizzicato;
        const auto within = [] (double value, double of, double by) { return std::abs (value - of) <= by; };

        // a) The colour that reads by itself, where the host says how long a note is: its length chooses the stroke, its
        //    velocity between a pluck and a bounced bow.
        {
            ReadingParams rp;
            const auto one = [&rp] (float lasts, float velocity127, int colour = 0, int midi = 69)
            {
                StringReader reader;
                return reader.down (rp, midi, velocity127 / 127.0f, colour, lasts);
            };
            struct Row { float lasts, velocity; int stroke; };
            const Row rows[] = { { 0.06f, 30, kPizzicato }, { 0.10f, 63, kPizzicato }, { 0.10f, 64, kSpiccato }, { 0.10f, 120, kSpiccato }, { 0.149f, 40, kPizzicato },
                                 { 0.151f, 40, kStaccato }, { 0.30f, 60, kStaccato }, { 0.399f, 110, kStaccato },
                                 { 0.401f, 60, kSustain }, { 0.8f, 20, kSustain }, { 1.19f, 90, kSustain }, { 1.2f, 60, kSustain }, { 4.0f, 127, kSustain } };
            bool right = true;
            for (const auto& row : rows)
            {
                const auto r = one (row.lasts, row.velocity);
                if (r.stroke != row.stroke) { right = false; std::printf ("  !! %.3f s at velocity %.0f is read as %s\n", row.lasts, row.velocity, called (r.stroke)); }
            }
            check (right, "Auto: under 150 ms a soft note is plucked and a hard one bounced, under 400 ms it is a staccato, from there on it is bowed");

            const auto medium = one (0.8f, 60), whole = one (2.0f, 60), softWhole = one (2.0f, 30), softMedium = one (0.8f, 30);
            check (medium.vibDelay == 0.3f && medium.vibGrows == 0.3f && medium.arc == 0.0f && whole.arc == StringReader::kArc && whole.vibGrows == 0.9f
                   && within (whole.vibDeep / medium.vibDeep, StringReader::kVibratoGrown / StringReader::kVibratoSlight, 1.0e-4),
                   "Auto: a note under 1.2 s has a slight vibrato after 300 ms, a longer one the whole bow and a vibrato that grows for 0.9 s");
            check (within (softWhole.attack, 2.0 * softMedium.attack, 1.0e-6) && one (2.0f, 80).attack == one (0.8f, 80).attack,
                   "Auto: a long note with a soft key swells in twice as slowly, one with a hard key does not");

            rp.sense = 0.25f; const int lower  = one (0.1f, 40).stroke;
            rp.sense = 0.75f; const int higher = one (0.1f, 90).stroke;
            rp.sense = 0.5f;
            check (lower == kSpiccato && higher == kPizzicato, "Stroke sensitivity: the velocity under which a very short note is plucked");

            rp.sixteenth = 15.0f / 70.0f;  const int slow = one (0.2f, 40).stroke;                                           // (70 beats a minute: a sixteenth lasts 214 ms)
            rp.sixteenth = 15.0f / 120.0f; const int usual = one (0.2f, 40).stroke;                                          // (120: 125 ms, and it stays at 150)
            rp.sixteenth = 15.0f / 40.0f;  const int slower = one (0.24f, 40).stroke, notOver = one (0.26f, 40).stroke;      // (40: 375 ms, and it stays at 250)
            rp.sixteenth = 0.0f;
            check (slow == kPizzicato && usual == kStaccato && slower == kPizzicato && notOver == kStaccato, "In a slow song a note under a sixteenth is very short too, up to 250 ms");

            const auto plain = one (0.3f, 60), hammered = one (0.3f, 90);
            std::printf ("  a staccato of 0.2 / 0.3 / 0.39 s has Length %.2f / %.2f / %.2f; hammered (velocity 90) %.2f, and the bow %.3f firmer\n",
                         one (0.2f, 60).length, plain.length, one (0.39f, 60).length, hammered.length, hammered.bow - Dynamics::at (Dynamics::kBow, 90.0f));
            check (within (plain.length, StringReader::staccatoLength (0.3f, 0.5f), 1.0e-6) && one (0.39f, 60).length > plain.length + 0.05f && plain.length > one (0.2f, 60).length + 0.1f,
                   "A staccato is as long as its note");
            check (within (hammered.length - plain.length, StringReader::kHammeredLonger, 1.0e-6) && within (hammered.bow - Dynamics::at (Dynamics::kBow, 90.0f), StringReader::kHammeredFirmer, 1.0e-6)
                   && one (0.3f, 75).length == plain.length && one (0.3f, 76).length > plain.length,
                   "From velocity 76 on a staccato is hammered: firmer, and a tenth longer (what stands in for a martele)");

            // (frills that are read off the note itself)
            const int touched = one (2.0f, 12, 0, 84).stroke, lowDown = one (2.0f, 12, 0, 72).stroke, notSoft = one (2.0f, 24, 0, 84).stroke, notLong = one (1.0f, 12, 0, 84).stroke;
            const auto slid = one (2.0f, 60), struck = one (2.0f, 90), shorter = one (0.8f, 60);
            rp.frills = 0.0f;
            const auto bare = one (2.0f, 60); const int untouched = one (2.0f, 20, 0, 84).stroke;
            rp.frills = 0.5f;
            check (touched == kHarmonics && lowDown == kSustain && notSoft == kSustain && notLong == kSustain && untouched == kSustain,
                   "Frills: a long note from G5 up with a very soft key is a harmonic, and no other one");
            check (slid.frill == (int) AcousticFrill::scoop && within (slid.frillAmount, 0.3, 1.0e-6) && struck.frill == 0 && shorter.frill == 0 && bare.frill == 0,
                   "Frills: a long note after a rest slides in from below, unless its key is struck hard");
            {
                StringReader reader;
                reader.down (rp, 67, 0.5f, 0, 0.5f); reader.advance (0.5f, 1u << 1); reader.advance (0.1f, 0);
                const auto next = reader.down (rp, 69, 0.5f, 0, 2.0f);
                check (next.frill == 0, "and not where the colour has only just played");
            }
            {
                const auto before = [&rp] (int grace, float graceLasts, int graceColour)
                {
                    StringReader reader;
                    reader.down (rp, grace, 0.45f, graceColour, graceLasts); reader.advance (0.0625f, 1u << (graceColour + 1));
                    return reader.down (rp, 69, 0.3f, 0, 1.4f).graceOf;
                };
                check (before (68, 0.06f, 0) == 68 && before (71, 0.06f, 0) == 71 && before (66, 0.06f, 0) == -1 && before (68, 0.3f, 0) == -1 && before (68, 0.06f, 1) == -1,
                       "Frills: a very short note a step away, just before a longer one of its colour, is its grace note");
            }
        }

        // b) The same pitch again, more than six times a second: a tremolo from the second note on. In one colour only.
        {
            ReadingParams rp;
            const auto run = [&rp] (float every, float lasts, int colours = 1)
            {
                StringReader reader; int tremolos = 0;
                for (int k = 0; k < 8; ++k)
                {
                    const auto r = reader.down (rp, 76, 0.6f, k % colours, lasts);
                    tremolos += r.stroke == kTremolo && r.again ? 1 : 0;
                    reader.advance (every, 0);
                }
                return tremolos;
            };
            std::printf ("  eight E5 in a row, of 0.1 s: every 125 ms %d are a tremolo, every 150 ms %d, every 180 ms %d; held notes %d; two colours in turn %d; where nobody knows their length %d\n",
                         run (0.125f, 0.1f), run (0.15f, 0.1f), run (0.18f, 0.1f), run (0.125f, 0.5f), run (0.125f, 0.1f, 2), run (0.125f, 0.0f));
            check (run (0.125f, 0.1f) == 7 && run (0.15f, 0.1f) == 7 && run (0.125f, 0.0f) == 7, "Auto: one pitch more than six times a second is a tremolo from the second note on");
            check (run (0.18f, 0.1f) == 0 && run (0.125f, 0.5f) == 0 && run (0.125f, 0.1f, 2) == 0, "and not when it is slower, when the notes are held, or when two colours play it in turn");
        }

        // c) Every other colour plays its stroke whatever the length of the note; velocity shapes it all the same.
        {
            ReadingParams rp; bool forced = true;
            for (int colour = 1; colour <= 9; ++colour)
                for (const float lasts : { 0.0f, 0.1f, 0.3f, 2.0f })
                    for (const float velocity : { 30.0f, 90.0f })
                    {
                        StringReader reader;
                        forced = forced && reader.down (rp, 69, velocity / 127.0f, colour, lasts).stroke == strokeOfLane (rp.lanes[colour]);
                    }
            check (forced, "A colour with a stroke of its own plays it, whatever the length of the note");

            StringReader reader;
            const auto softPluck = reader.down (rp, 69, 40.0f / 127.0f, 4, 0.5f),  hardPluck = reader.down (rp, 69, 110.0f / 127.0f, 4, 0.5f);
            const auto softBow   = reader.down (rp, 69, 20.0f / 127.0f, 1, 2.0f),  hardBow   = reader.down (rp, 69, 120.0f / 127.0f, 1, 2.0f);
            const auto softShort = reader.down (rp, 69, 30.0f / 127.0f, 2, 0.3f),  hardShort = reader.down (rp, 69, 100.0f / 127.0f, 2, 0.3f);
            std::printf ("  the colour that bows: velocity 20 puts the bow %+.2f of Position and brings it in over %.0f ms, velocity 120 %+.2f and %.1f ms\n",
                         softBow.position, 1000.0f * softBow.attack, hardBow.position, 1000.0f * hardBow.attack);
            check (softPluck.stroke == kPizzicato && hardPluck.stroke == kSnap, "there too: a pluck snaps from velocity 106 on");
            check (softBow.position < hardBow.position - 0.1f && hardBow.position > 0.15f && softBow.attack > 0.08f && hardBow.attack < 0.025f && softBow.rosin > 0.9f && hardBow.rosin < 0.5f,
                   "a soft bow is slow and further from the bridge, a hard one bites at the bridge and holds the string: less of its noise");
            check (hardShort.length > softShort.length && hardShort.bow > softShort.bow + 0.1f, "and a staccato is hammered by a hard key");

            // (the colours can be given other strokes; a note that has no colour reads by itself whatever they say)
            rp.lanes[0] = (int) StrokeLane::pizzicato; rp.lanes[4] = (int) StrokeLane::automatic;
            StringReader other;
            const auto first = other.down (rp, 69, 0.5f, 0, 2.0f), fifth = other.down (rp, 69, 0.5f, 4, 2.0f), none = other.down (rp, 69, 0.5f, -1, 2.0f);
            check (first.stroke == kPizzicato && fifth.stroke == kSustain && none.stroke == kSustain && none.part == 0 && first.part == 1 && fifth.part == 5,
                   "The colours can be given other strokes, and a note without a colour reads by itself");
        }

        // d) The four dynamics: what the velocity of a key does to the bow. One step harder is never another instrument.
        {
            const auto ms = [] (float v) { return Dynamics::at (Dynamics::kAttackMs, v); };
            bool falls = true; float widest = 0.0f;
            for (int v = 2; v <= 127; ++v)
            {
                falls  = falls && ms ((float) v) <= ms ((float) v - 1.0f);
                widest = std::max (widest, ms ((float) v - 1.0f) - ms ((float) v));
                for (const auto* row : { &Dynamics::kPosition, &Dynamics::kBow, &Dynamics::kVibDeep, &Dynamics::kStartHiss, &Dynamics::kLandsDb })
                    falls = falls && Dynamics::at (*row, (float) v) >= Dynamics::at (*row, (float) v - 1.0f);
                // (the bow's steady noise goes the other way: a firm bow holds the string)
                falls = falls && Dynamics::at (Dynamics::kRosin, (float) v) <= Dynamics::at (Dynamics::kRosin, (float) v - 1.0f);
            }
            std::printf ("  the bow comes in over %.0f / %.0f ms at velocity 1 / 32, %.1f / %.1f at 39 / 72, %.1f / %.1f at 79 / 102, %.1f / %.1f at 109 / 127; the most that one velocity changes: %.1f ms\n",
                         ms (1), ms (32), ms (39), ms (72), ms (79), ms (102), ms (109), ms (127), widest);
            check (ms (1) == 150.0f && ms (32) >= 90.0f && ms (39) <= 60.0f && ms (72) >= 45.0f && ms (79) <= 38.0f && ms (102) >= 28.0f && ms (109) <= 22.0f && ms (127) == 16.0f,
                   "The four dynamics: the bow comes in over 150 to 95 ms (pp), 60 to 45 (mp, mf), 38 to 28 (f) and 22 to 16 (ff)");
            check (falls && widest < 7.0f, "and from one velocity to the next nothing jumps: the dynamics go over into each other");
            check (Dynamics::at (Dynamics::kPosition, 20.0f) < 0.0f && Dynamics::at (Dynamics::kPosition, 60.0f) == 0.0f && Dynamics::at (Dynamics::kPosition, 120.0f) > 0.2f
                   && Dynamics::at (Dynamics::kVibDeep, 20.0f) < 0.3f && Dynamics::at (Dynamics::kRosin, 90.0f) < 0.8f,
                   "pp is over the fingerboard with hardly a vibrato, mf as the sound is set, f has less of the bow's noise, ff sits at the bridge");
        }

        // e) Notes that do not go on from one another: the bow goes down and up in turn, in every colour by itself, an up-bow
        //    1.5 dB softer. A chord is one stroke, and after a rest the bow begins down again.
        {
            ReadingParams rp; StringReader reader;
            const auto bowedNote = [&] (int colour, int midi, float lasts, float restAfter)
            {
                const auto r = reader.down (rp, midi, 0.5f, colour, lasts);
                reader.advance (lasts, 1u << (colour + 1)); reader.advance (restAfter, 0);
                return r;
            };
            int goes[6]; float levels[6];
            for (int k = 0; k < 3; ++k) { const auto r = bowedNote (0, 60 + 2 * k, 0.45f, 0.15f); goes[k] = r.bowGoes; levels[k] = r.level; }
            const auto other = reader.down (rp, 72, 0.5f, 1, 0.45f);                              // (another colour comes in: its bow is its own)
            for (int k = 3; k < 5; ++k) { const auto r = bowedNote (0, 60 + 2 * k, 0.45f, 0.15f); goes[k] = r.bowGoes; levels[k] = r.level; }
            reader.advance (1.0f, 0);
            const auto rested = bowedNote (0, 72, 0.45f, 0.15f);
            const auto low = reader.down (rp, 60, 0.5f, 0, 0.45f); reader.advance (0.01f, 1u << 1);
            const auto high = reader.down (rp, 64, 0.5f, 0, 0.45f);
            std::printf ("  five notes of one colour: bows %+d %+d %+d %+d %+d (an up-bow at %.2f of the level), another colour between them %+d, after a second of rest %+d, a chord %+d %+d\n",
                         goes[0], goes[1], goes[2], goes[3], goes[4], levels[1], other.bowGoes, rested.bowGoes, low.bowGoes, high.bowGoes);
            check (goes[0] == 1 && goes[1] == -1 && goes[2] == 1 && goes[3] == -1 && goes[4] == 1 && within (levels[1], dbToGain (StringReader::kUpBowDb), 1.0e-6) && levels[0] == 1.0f,
                   "Detached notes: down-bow and up-bow in turn, the up-bow 1.5 dB softer");
            check (other.bowGoes == 1 && rested.bowGoes == 1 && low.bowGoes == high.bowGoes && low.bowGoes == -1,
                   "every colour has a bow of its own, after a rest it begins down again, and a chord is one stroke");
        }

        // f) Intonation, in cents. Natural (50 %): the leading note and the major third of the key 8 high, a soloist 4 high,
        //    a fast run up to 7.5 either way, every colour with a middle of its own. Expressive (100 %): 16, 8, 15. Perfect: nothing.
        {
            ReadingParams rp;
            const auto after = [&rp] (std::initializer_list<int> scale, int midi, int colour = 0, int* key = nullptr)
            {
                StringReader reader;
                for (const int n : scale) { reader.down (rp, n, 0.5f, colour, 0.5f); reader.advance (0.5f, 0); }
                const auto r = reader.down (rp, midi, 0.5f, colour, 0.5f);
                if (key != nullptr) *key = reader.keyNow();
                return r;
            };
            const std::initializer_list<int> cMajor = { 60, 62, 64, 65, 67, 69, 71, 72 }, aMinor = { 57, 59, 60, 62, 64, 65, 68, 69 };
            float cents[3][6]; int keys[2] = { -1, -1 };
            for (int k = 0; k < 3; ++k)
            {
                rp.intonation = 0.5f * (float) k;
                cents[k][0] = after (cMajor, 71, 0, &keys[0]).cents;    // the leading note of C major
                cents[k][1] = after (cMajor, 64).cents;                 // its third
                cents[k][2] = after (cMajor, 67).cents;                 // its fifth
                cents[k][3] = after (cMajor, 60).cents;                 // the keynote
                cents[k][4] = after (aMinor, 68, 0, &keys[1]).cents;    // the leading note of A minor
                cents[k][5] = after (aMinor, 60).cents;                 // its third, a minor one
            }
            std::printf ("  after a scale of C major (key heard: %d) B / E / G / C are played %+.0f / %+.0f / %+.0f / %+.0f cents at Natural, %+.0f / %+.0f / %+.0f / %+.0f at Expressive; in A minor (%d) G# %+.0f and C %+.0f\n",
                         keys[0], cents[1][0], cents[1][1], cents[1][2], cents[1][3], cents[2][0], cents[2][1], cents[2][2], cents[2][3], keys[1], cents[1][4], cents[1][5]);
            check (keys[0] == 0 && keys[1] == 21, "The key of the music is heard from what is played: C major, A minor");
            check (cents[1][0] == 8.0f && cents[1][1] == 8.0f && cents[1][2] == 0.0f && cents[1][3] == 0.0f && cents[1][4] == 8.0f && cents[1][5] == 0.0f,
                   "Intonation, Natural: the leading note and the major third are 8 cents high, keynote, fifth and a minor third where they are");
            check (cents[2][0] == 16.0f && cents[2][1] == 16.0f && cents[2][2] == 0.0f && cents[2][4] == 16.0f, "Expressive: 16 cents");
            bool perfect = true;
            for (int i = 0; i < 6; ++i) perfect = perfect && cents[0][i] == 0.0f;

            // a soloist, the colours, and how a note begins
            rp.intonation = 0.5f; rp.alone = true;
            const float soloNatural = after ({}, 67).cents;
            rp.intonation = 1.0f;
            const float soloExpressive = after ({}, 67).cents;
            rp.alone = false;
            bool centres = true;
            for (int k = 1; k <= 2; ++k)
                for (int colour = 0; colour < 16; ++colour)
                {
                    rp.intonation = 0.5f * (float) k;
                    centres = centres && within (after ({}, 67, colour).cents, StringReader::kCentre[colour] * (k == 1 ? 1.0f : 1.5f), 1.0e-5);
                }
            rp.intonation = 0.5f; const auto natural    = after ({}, 67, 5);
            rp.intonation = 1.0f; const auto expressive = after ({}, 67, 5);
            rp.intonation = 0.0f; rp.alone = true;
            const auto exact = after (cMajor, 71, 5);
            rp.alone = false;
            std::printf ("  a soloist %+.0f and %+.0f cents; the sixth colour %+.1f and %+.1f; a note begins %.2f and %.2f of 10 to 25 cents off, a desk tunes %.1f and %.1f of 3 to 6 cents off its middle, the vibrato sits %.0f and %.0f cents under the note\n",
                         soloNatural, soloExpressive, natural.cents, expressive.cents, natural.settles, expressive.settles, natural.tuned, expressive.tuned, natural.vibUnder, expressive.vibUnder);
            check (soloNatural == 4.0f && soloExpressive == 8.0f && centres, "a soloist plays 4 and 8 cents over the others, and every colour has a middle of its own, up to 4 and 6 cents off");
            check (within (natural.settles, 0.7, 1.0e-6) && expressive.settles == 1.0f && natural.tuned == 1.0f && expressive.tuned == 2.0f && natural.vibUnder == 5.0f && expressive.vibUnder == 10.0f,
                   "a note begins 7 to 17 cents off and then 10 to 25, a desk tunes 3 to 6 cents off its middle and then 6 to 12, the vibrato sits 5 and then 10 cents under the note");
            check (perfect && exact.cents == 0.0f && exact.settles == 0.0f && exact.tuned == 0.0f && exact.vibUnder == 0.0f, "Perfect: every note where the keyboard has it, from its first moment");

            // a run (three pitches: no key is heard from them), ten notes a second and three
            float most[3] = {}, slowMost = 0.0f; bool same = true;
            for (int k = 1; k <= 2; ++k)
            {
                rp.intonation = 0.5f * (float) k;
                StringReader fast, again, slow;
                const int run[3] = { 60, 62, 67 };
                for (int i = 0; i < 90; ++i)
                {
                    const float c = fast.down (rp, run[i % 3], 0.5f, 0, 0.09f).cents;
                    same = same && c == again.down (rp, run[i % 3], 0.5f, 0, 0.09f).cents;
                    fast.advance (0.1f, 0); again.advance (0.1f, 0);
                    if (i >= 2) most[k] = std::max (most[k], std::abs (c));
                    slowMost = std::max (slowMost, std::abs (slow.down (rp, run[i % 3], 0.5f, 0, 0.25f).cents));
                    slow.advance (0.3f, 0);
                }
            }
            std::printf ("  a run of ten notes a second strays up to %.1f cents at Natural and %.1f at Expressive; one of three notes a second %.1f\n", most[1], most[2], slowMost);
            check (most[1] > 5.0f && most[1] <= 7.5f && most[2] > 10.0f && most[2] <= 15.0f && slowMost == 0.0f, "a fast run strays up to 7.5 and then 15 cents either way, a slow one not at all");
            check (same, "and the same notes are played the same way every time");
        }

        // g) Vibrato: when it begins and how deep it gets. Vibrato delay is the time at mp; a hard key begins sooner, a soft one
        //    later, within 250 to 600 ms. No vibrato gets wider than 36 cents, and a pluck has none.
        {
            ReadingParams rp;
            const auto one = [&rp] (float velocity127, float lasts = 2.0f, int colour = 0) { StringReader reader; return reader.down (rp, 69, velocity127 / 127.0f, colour, lasts); };
            const float depth = 15.0f;                                                             // (cents either way that Vibrato 50 % stands for)
            std::printf ("  a long note at Vibrato 50 %% and Vibrato delay 400 ms: velocity 20 begins after %.0f ms and gets %.1f cents deep, 60 %.0f ms and %.1f, 90 %.0f ms and %.1f, 120 %.0f ms and %.1f\n",
                         1000.0f * one (20).vibDelay, depth * one (20).vibDeep, 1000.0f * one (60).vibDelay, depth * one (60).vibDeep,
                         1000.0f * one (90).vibDelay, depth * one (90).vibDeep, 1000.0f * one (120).vibDelay, depth * one (120).vibDeep);
            check (within (one (56).vibDelay, 0.4, 0.005) && one (20).vibDelay > 0.55f && one (120).vibDelay < 0.3f && depth * one (20).vibDeep < 5.0f
                   && depth * one (60).vibDeep > 9.0f && depth * one (60).vibDeep < 13.0f && depth * one (120).vibDeep > 15.0f && depth * one (120).vibDeep < 20.0f,
                   "Vibrato: after 400 ms at mp, sooner and deeper for a hard key (11 to 18 cents), late and hardly there at pp");
            bool kept = true;
            for (const float delay : { 0.25f, 0.4f, 0.6f })
                for (const float knob : { 0.2f, 0.5f, 1.0f })
                    for (int v = 1; v <= 127; v += 7)
                    {
                        rp.vibDelay = delay; rp.vibrato = knob;
                        const auto r = one ((float) v);
                        const float cents = (knob <= 0.5f ? 30.0f * knob : 15.0f + 22.0f * (knob - 0.5f)) * r.vibDeep;
                        kept = kept && r.vibDelay >= 0.25f && r.vibDelay <= 0.6f && cents <= StringReader::kVibratoMost + 1.0e-3f;
                    }
            rp.vibDelay = 0.4f; rp.vibrato = 0.5f;
            check (kept, "it never begins before 250 ms or after 600, and never gets wider than 36 cents");
            check (one (60, 0.1f).vibDeep == 0.0f && one (60, 0.3f).vibDeep == 0.0f && one (60, 2.0f, 4).vibDeep == 0.0f && one (60, 2.0f, 9).vibDeep == 0.0f && one (60, 2.0f, 5).vibDeep > 0.0f,
                   "and a plucked string, a short bow or the wood of the bow has none");
        }

        // ---- What is heard ---------------------------------------------------------------------------------------------
        // What is played: keys with a colour and, where the host knows it, a length; bends; all at their times.
        struct Ev { double at; int type; int key; int note; float velocity; int colour; float lasts; float value; };       // type 0 a key down, 1 up, 2 its bend
        std::unique_ptr<JousimiesEngine> last;                                   // (the engine of the phrase that was played last, to ask it things)
        std::vector<NoteReading> readings;                                       // (what every key down was read as, in their order)
        int mostVoices = 0;                                                      // (and the most voices that sounded at once)
        const auto perform = [&] (const EngineParameters& p, std::vector<Ev> evs, double seconds, std::vector<float>& L, std::vector<float>& R,
                                  const std::function<void (JousimiesEngine&, double)>& tick = {})
        {
            last = std::make_unique<JousimiesEngine>();
            auto& e = *last;
            e.prepare (kSampleRate); e.setParameters (p, true);
            std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
            const size_t total = (size_t) (seconds * kSampleRate) / (size_t) kControlBlock * (size_t) kControlBlock;
            L.assign (total, 0.0f); R.assign (total, 0.0f);
            readings.clear(); mostVoices = 0;
            size_t next = 0;
            for (size_t at = 0; at < total; at += (size_t) kControlBlock)
            {
                const double t = (double) at / kSampleRate;
                for (; next < evs.size() && evs[next].at <= t + 1.0e-9; ++next)
                {
                    const auto& ev = evs[next];
                    if (ev.type == 0)
                    {
                        NoteExpression x; x.colour = ev.colour; x.lasts = ev.lasts; x.pitchBendSemis = ev.value;
                        e.noteOn ((NoteKey) ev.key, ev.note, ev.velocity, x);
                        const PerNoteVoice* newest = nullptr;
                        for (const auto& v : e.getVoices()) if (v.isActive() && (newest == nullptr || v.getAge() > newest->getAge())) newest = &v;
                        readings.push_back (newest != nullptr ? newest->getReading() : NoteReading {});
                    }
                    else if (ev.type == 1) e.noteOff ((NoteKey) ev.key);
                    else e.setNotePitchBend ((NoteKey) ev.key, ev.value);
                }
                if (tick) tick (e, t);
                e.render (L.data() + at, R.data() + at, kControlBlock);
                mostVoices = std::max (mostVoices, e.getNumActiveVoices());
            }
            return e.getRecoveryCount();
        };
        const auto keyDown = [] (double at, int key, int midi, float velocity, int colour = 0, float lasts = 0.0f) { return Ev { at, 0, key, midi, velocity, colour, lasts, 0.0f }; };
        const auto keyUp   = [] (double at, int key) { return Ev { at, 1, key, 0, 0.0f, 0, 0.0f, 0.0f }; };
        const auto bendTo  = [] (double at, int key, float semitones) { return Ev { at, 2, key, 0, 0.0f, 0, 0.0f, semitones }; };
        // a note of the piano roll: the host says how long it is when it begins, and lets it go when that is over
        const auto written = [&] (std::vector<Ev>& evs, double at, int key, int midi, float velocity, int colour, double lasts)
        {
            evs.push_back (keyDown (at, key, midi, velocity, colour, (float) lasts)); evs.push_back (keyUp (at + lasts, key));
        };
        // and one that is played: nobody knows how long the key will stay down
        const auto played = [&] (std::vector<Ev>& evs, double at, int key, int midi, float velocity, int colour, double held)
        {
            evs.push_back (keyDown (at, key, midi, velocity, colour)); evs.push_back (keyUp (at + held, key));
        };
        // The pitch around a moment, as a note of the keyboard with its cents: the lag at which the sound is most like itself
        // (the first such lag, not an octave under it).
        const auto pitchAt = [] (const std::vector<float>& x, double t, double lowestHz = 150.0, double highestHz = 1500.0, double window = 0.03)
        {
            const long from = (long) ((t - 0.5 * window) * kSampleRate), n = (long) (window * kSampleRate);
            const int first = (int) (kSampleRate / highestHz), lastLag = (int) (kSampleRate / lowestHz);
            if (from < 0 || from + n + lastLag + 2 >= (long) x.size()) return 0.0;
            std::vector<double> like ((size_t) lastLag + 2, 0.0);
            for (int lag = first - 1; lag <= lastLag + 1; ++lag)
            {
                double both = 0.0, a = 0.0, b = 0.0;
                for (long i = 0; i < n; ++i) { const double u = x[(size_t) (from + i)], v = x[(size_t) (from + i + lag)]; both += u * v; a += u * u; b += v * v; }
                like[(size_t) lag] = both / std::sqrt (a * b + 1.0e-30);
            }
            double best = -1.0, bestLag = 0.0;
            for (int lag = first; lag <= lastLag; ++lag)
                if (like[(size_t) lag] > like[(size_t) lag - 1] && like[(size_t) lag] >= like[(size_t) lag + 1] && like[(size_t) lag] > best + 0.02)
                {
                    const double y0 = like[(size_t) lag - 1], y1 = like[(size_t) lag], y2 = like[(size_t) lag + 1];
                    best = y1; bestLag = lag + 0.5 * (y0 - y2) / (y0 - 2.0 * y1 + y2);
                }
            return bestLag > 0.0 ? 69.0 + 12.0 * std::log2 (kSampleRate / bestLag / 440.0) : 0.0;
        };
        // The largest step from one sample to the next over a stretch: a click is a step that the tone itself never takes.
        const auto roughest = [] (const std::vector<float>& x, double from, double to)
        {
            double worst = 0.0;
            for (size_t i = (size_t) (from * kSampleRate) + 1; i < (size_t) (to * kSampleRate) && i < x.size(); ++i) worst = std::max (worst, (double) std::abs (x[i] - x[i - 1]));
            return worst;
        };
        // How long after a moment the sound is so many dB under what it was just before it, in seconds (20 ms at a time).
        const auto goneAfter = [&] (const std::vector<float>& L, const std::vector<float>& R, double at, double dB)
        {
            const double before = levelDb (L, R, at - 0.02, at);
            for (double t = at; t + 0.02 < (double) L.size() / kSampleRate; t += 0.005)
                if (levelDb (L, R, t, t + 0.02) < before - dB) return t - at;
            return 99.0;
        };
        const auto reads = [] (EngineParameters p) { p.layers.acIntelligent = true; return p; };
        const auto desk = reads (bowed (kViolins)), soloist = reads (steady (kViolins));

        // h) The colour that reads by itself, in sound. A4 on the violins, its length known: a pluck is loudest at once and
        //    rings on after its key; a staccato is over with its note; a long soft note takes its time to come in.
        {
            struct One { const char* name; float lasts, velocity; int stroke; };
            const One ones[] = { { "0.1 s, soft", 0.1f, 0.3f, kPizzicato }, { "0.1 s, hard", 0.1f, 0.8f, kSpiccato }, { "0.3 s", 0.3f, 0.5f, kStaccato },
                                 { "0.8 s", 0.8f, 0.5f, kSustain }, { "2 s, soft", 2.0f, 0.25f, kSustain }, { "2 s, hard", 2.0f, 0.9f, kSustain } };
            bool right = true; int recoveries = 0;
            double loudestAt[6], rings[6], comesIn[6];
            for (int k = 0; k < 6; ++k)
            {
                std::vector<Ev> evs; std::vector<float> L, R;
                written (evs, 0.1, 1, 69, ones[k].velocity, 0, ones[k].lasts);
                recoveries += perform (desk, evs, 3.6, L, R);
                right = right && readings.size() == 1 && readings[0].stroke == ones[k].stroke;
                double top = -200.0; loudestAt[k] = 0.0;
                for (double t = 0.1; t < 3.4; t += 0.005) { const double l = levelDb (L, R, t, t + 0.02); if (l > top) { top = l; loudestAt[k] = t - 0.1; } }
                rings[k]   = levelDb (L, R, 0.1 + ones[k].lasts + 0.15, 0.1 + ones[k].lasts + 0.17) - top;
                comesIn[k] = levelDb (L, R, 0.14, 0.18) - levelDb (L, R, 0.7, 0.9);
                std::printf ("  %-12s %-10s loudest %3.0f ms after its start (%.1f dB); 150 ms after its key is up %+.1f dB of that; 40 to 80 ms in, against 0.6 to 0.8 s: %+.1f dB\n",
                             ones[k].name, called (readings.empty() ? -1 : readings[0].stroke), 1000.0 * loudestAt[k], top, rings[k], comesIn[k]);
            }
            check (right && recoveries == 0, "Auto plays what it read: a pluck, a bounced bow, a staccato, a bow");
            check (loudestAt[0] < 0.03 && rings[0] > -30.0 && rings[2] < rings[0] - 10.0, "a pluck is loudest at once and rings on after its key, a staccato is over with its note");
            check (comesIn[4] < -8.0 && comesIn[5] > -6.0 && loudestAt[4] > 0.3, "a long soft note swells in, a long hard one is there at once");
        }

        // i) Where nobody knows how long a note will be (a keyboard that is played, a host that does not say), the note begins
        //    with the bow and the key going up decides what it was: let go within 150 ms the string rings on, as a plucked one
        //    after a soft key and as a bounced bow leaves it after a hard one; within 400 ms the bow stops on the string; later
        //    the sound has its Release.
        {
            struct Tap { const char* name; int instrument, note; float velocity; double held; };
            const Tap taps[] = { { "violins, a soft tap", kViolins, 69, 0.3f, 0.08 }, { "violins, a hard tap", kViolins, 69, 0.8f, 0.08 }, { "violins, a quarter second", kViolins, 69, 0.5f, 0.25 },
                                 { "violins, held", kViolins, 69, 0.5f, 0.8 }, { "basses, a soft tap", kBasses, 40, 0.3f, 0.08 } };
            double gone[5]; bool bowedFirst = true;
            for (int k = 0; k < 5; ++k)
            {
                auto p = reads (bowed (taps[k].instrument)); p.engineA.ampRelease = 0.3f;
                std::vector<Ev> evs; std::vector<float> L, R;
                played (evs, 0.1, 1, taps[k].note, taps[k].velocity, 0, taps[k].held);
                perform (p, evs, 3.5, L, R);
                bowedFirst = bowedFirst && readings[0].stroke == kSustain && readings[0].watched;
                gone[k] = goneAfter (L, R, 0.1 + taps[k].held, 40.0);
                std::printf ("  %-26s read as %s; 40 dB down %.2f s after the key is up\n", taps[k].name, called (readings[0].stroke), gone[k]);
            }
            check (bowedFirst, "A played note begins with the bow, whatever becomes of it");
            check (gone[0] > 0.2 && gone[0] > 1.5 * gone[1] && gone[1] > gone[2] && gone[2] < 0.1, "let go at once it rings on, longer after a soft key than after a hard one; let go a little later the bow stops on the string");
            check (gone[3] > 1.5 * gone[2] && gone[4] > 1.5 * gone[0], "a held note has the Release of the sound, and a bass string rings longer than a violin's");
        }

        // j) One colour is one line. A note that begins while the last one of its colour is still held goes on under the same
        //    bow, and the finger gets there: 28 ms for a tone, 60 for a fifth, 90 for an octave at Legato glide 50 %. Notes
        //    that touch have the same players and a turned bow; after a gap the note is a new one. A note of another colour is
        //    somebody else's: nothing slides, and nothing is stopped.
        {
            struct Two { const char* name; int to; double overlap; int colour; float glide; bool known; double firstLasts; };
            const Two twos[] = { { "a tone up, slurred",          71, 0.1, 0, 0.5f, true, 0.8 },  { "a fifth up, slurred",        76, 0.1, 0, 0.5f, true, 0.8 },
                                 { "an octave up, slurred",       81, 0.1, 0, 0.5f, true, 0.8 },  { "a fifth, Legato glide 0",     76, 0.1, 0, 0.0f, true, 0.8 },
                                 { "an octave, Legato glide 100", 81, 0.1, 0, 1.0f, true, 0.8 },  { "a fifth, played (no length)", 76, 0.1, 0, 0.5f, false, 0.8 },
                                 { "a fifth up, touching",        76, 0.0, 0, 0.5f, true, 0.8 },  { "a fifth up, after 0.2 s",     76, -0.2, 0, 0.5f, true, 0.8 },
                                 { "a fifth up, another colour",  76, 0.1, 10, 0.5f, true, 1.8 }, { "a fifth over a note that stays", 76, 0.1, 0, 0.5f, true, 1.8 } };
            constexpr int count = 10;
            double half[count], dip[count], before[count], rough[count]; float seconds[count], from[count], level[count]; int voices[count];
            for (int k = 0; k < count; ++k)
            {
                auto p = soloist; p.layers.acGlide = twos[k].glide;
                const double second = 0.1 + 0.8 - twos[k].overlap;
                std::vector<Ev> evs; std::vector<float> L, R;
                if (twos[k].known) { written (evs, 0.1, 1, 69, 0.6f, 0, twos[k].firstLasts); written (evs, second, 2, twos[k].to, 0.6f, twos[k].colour, 1.0); }
                else               { played  (evs, 0.1, 1, 69, 0.6f, 0, twos[k].firstLasts); played  (evs, second, 2, twos[k].to, 0.6f, twos[k].colour, 1.0); }
                perform (p, evs, 2.8, L, R);
                seconds[k] = readings[1].glideSeconds; from[k] = readings[1].glideFrom; level[k] = readings[1].level; voices[k] = mostVoices;
                // (when the finger has all but landed: every 2 ms, the first moment the pitch is within a third of a semitone of the new note)
                half[k] = 99.0;
                for (double dt = 0.0; dt < 0.5 && half[k] > 90.0; dt += 0.002) if (std::abs (pitchAt (L, second + dt, 300.0, 1200.0, 0.016) - (double) twos[k].to) < 0.33) half[k] = dt;
                double least = 0.0;
                for (double t = second - 0.03; t < second + 0.3; t += 0.005) least = std::min (least, levelDb (L, R, t, t + 0.02) - levelDb (L, R, second - 0.25, second - 0.05));
                dip[k]    = least;
                before[k] = 10.0 * std::log10 (power (L, second + 0.15, 0.2, hzOf (69)) / power (L, second - 0.3, 0.2, hzOf (69)));
                rough[k]  = roughest (L, second - 0.02, second + 0.3) / std::max (1.0e-9, roughest (L, 0.4, 0.75));
                std::printf ("  %-30s the finger is heard to slide %+5.1f semitones in %3.0f ms (heard: all but there after %3.0f ms); the level dips %+5.1f dB; of the A4 %+6.1f dB are left; voices %d; roughest step %.1f times the tone's own\n",
                             twos[k].name, from[k], 1000.0f * seconds[k], half[k] > 90.0 ? -1.0 : 1000.0 * half[k], dip[k], before[k], voices[k], rough[k]);
            }
            // (one player: a slur is a finger put down or another string taken, in 25 ms whatever the leap)
            check (within (seconds[0], 0.025, 1.0e-4) && within (seconds[1], 0.025, 1.0e-4) && within (seconds[2], 0.025, 1.0e-4) && seconds[3] == 0.0f && within (seconds[4], 0.05, 1.0e-4),
                   "Legato: the finger of a player alone is down in 25 ms for a tone, a fifth or an octave; Legato glide makes it fall at once or take twice as long");
            // (a hand that shifts is heard only as it lands: of a tone 1.3 semitones, of a fifth 1.7, of an octave 2)
            check (within (std::abs (from[0]), StringReader::kFingerFalls, 1.0e-4) && within (std::abs (from[1]), StringReader::kFingerFalls, 1.0e-4) && within (std::abs (from[2]), StringReader::kFingerFalls, 1.0e-4)
                   && half[0] < seconds[0] + 0.02 && half[1] < seconds[1] + 0.02 && half[2] < seconds[2] + 0.04 && half[3] < 0.03 && half[4] < seconds[4] + 0.03,
                   "and that is what is heard: nothing of the way but the finger arriving, a third of a semitone");
            // (the level where two notes of a soloist meet: see section 29 c, which allows 9 dB over 30 ms)
            check (dip[0] > -8.0 && dip[1] > -8.0 && dip[2] > -8.0 && dip[4] > -8.0 && before[0] < -15.0 && before[1] < -15.0 && voices[0] <= 2,
                   "a slur has no new start: the level does not fall into a hole, and the note before is gone");
            check (within (seconds[5], 0.025, 1.0e-4) && from[5] == -StringReader::kFingerFalls, "a played line is slurred the same way");
            check (seconds[6] == 0.0f && within (level[6], dbToGain (StringReader::kUpBowDb), 1.0e-6) && seconds[7] == 0.0f && dip[7] < -20.0,
                   "notes that touch turn the bow and do not slide; after a gap the note is a new one");
            check (seconds[8] == 0.0f && from[8] == 0.0f && level[8] == 1.0f && before[8] > -3.0 && voices[8] == 2,
                   "another colour is somebody else: nothing slides, and the first note sounds on to its end");
            check (seconds[9] == 0.0f && before[9] > -3.0 && voices[9] == 2, "and so is a note of the same colour that stays for long beside the next one: a chord, not a line");
            double worst = 0.0;
            for (int k = 0; k < count; ++k) if (k != 7) worst = std::max (worst, rough[k]);
            check (worst < 2.5, "none of it clicks");
        }

        // k) A bend is a finger that slides along the string (and a slide note of FL Studio is a bend of the note it slides).
        //    Thrown far, the finger lands a shade past the place and settles; a slow bend it follows; and a small slow one is
        //    no slide at all: the hand leans into the note, and its vibrato widens.
        {
            std::vector<Ev> evs; std::vector<float> L, R;
            written (evs, 0.1, 1, 64, 0.6f, 0, 2.0); evs.push_back (bendTo (0.8, 1, 12.0f));
            const int recoveries = perform (soloist, evs, 2.4, L, R);
            const double base = pitchAt (L, 0.7, 250.0, 1400.0);
            double highest = 0.0, highestAt = 0.0, there = 99.0;
            for (double dt = 0.004; dt < 0.3; dt += 0.004)
            {
                const double pitch = pitchAt (L, 0.8 + dt, 250.0, 1400.0, 0.012);
                if (pitch > highest) { highest = pitch; highestAt = dt; }
                if (there > 90.0 && pitch > base + 11.5) there = dt;
            }
            const double settled = pitchAt (L, 1.2, 250.0, 1400.0), over = 100.0 * (highest - base - 12.0);
            const double rough = roughest (L, 0.79, 1.1) / std::max (1.0e-9, roughest (L, 0.45, 0.75));
            std::printf ("  an octave at once: within half a semitone after %.0f ms, %.0f cents past it at %.0f ms, %+.1f cents off 0.4 s on; roughest step %.1f times the tone's own\n",
                         1000.0 * there, over, 1000.0 * highestAt, 100.0 * (settled - base - 12.0), rough);
            check (recoveries == 0 && there < 0.08 && over > 5.0 && over < 40.0 && highestAt < 0.15 && std::abs (settled - base - 12.0) < 0.06,
                   "A bend that is thrown far: there within 80 ms, a shade past the place, and settled");
            check (rough < 2.5, "and it does not click");

            // two semitones in half a second, told to the note every 16 samples as a host does
            evs.clear();
            written (evs, 0.1, 1, 64, 0.6f, 0, 2.0);
            for (int i = 0; i <= 1500; ++i) evs.push_back (bendTo (0.8 + i / 3000.0, 1, 2.0f * (float) i / 1500.0f));
            perform (soloist, evs, 2.4, L, R);
            const double middle = pitchAt (L, 1.05, 250.0, 1400.0, 0.02) - base, end = pitchAt (L, 1.6, 250.0, 1400.0) - base;
            // (the tone's own steps on the way: the largest of the same note held at every eighth of a tone between the two.
            // The box of a violin answers every pitch differently, so the steps of a tone are not the same along a slide.)
            double own = 0.0;
            for (int i = 0; i <= 8; ++i)
            {
                std::vector<Ev> still; std::vector<float> SL, SR;
                written (still, 0.1, 1, 64, 0.6f, 0, 1.0); still[0].value = 0.25f * (float) i;
                perform (soloist, still, 1.0, SL, SR);
                own = std::max (own, roughest (SL, 0.45, 0.95));
            }
            const double smooth = roughest (L, 0.8, 1.3) / std::max (1.0e-9, own);
            std::printf ("  two semitones in half a second: half way through the pitch is %.2f semitones up, at the end %.2f; roughest step %.2f times the largest of the tone held anywhere on the way\n", middle, end, smooth);
            check (within (middle, 0.92, 0.12) && within (end, 2.0, 0.05) && smooth < 1.3, "A slow bend is followed, a fiftieth of a second behind, and nothing zips");

            // a quarter tone, slowly: the vibrato is half as wide again (one player with a vibrato, and nothing else that moves)
            auto p = reads (bowed (kViolins)); p.layers.acPlayers = 1; p.layers.acHuman = 0.0f; p.layers.acMovement = 0.0f; p.layers.acTexture = 0.0f; p.layers.acRosin = 0.0f;
            double wide[2];
            for (int leant = 0; leant < 2; ++leant)
            {
                evs.clear();
                written (evs, 0.1, 1, 69, 0.5f, 0, 4.0);
                if (leant == 1) for (int i = 0; i <= 3000; ++i) evs.push_back (bendTo (1.0 + i / 3000.0, 1, 0.5f * (float) i / 3000.0f));
                perform (p, evs, 4.3, L, R);
                double sum = 0.0, squares = 0.0; int n = 0;
                for (double t = 2.6; t < 3.6; t += 0.004) { const double pitch = pitchAt (L, t, 300.0, 700.0, 0.012); sum += pitch; squares += pitch * pitch; ++n; }
                wide[leant] = 100.0 * 2.0 * std::sqrt (2.0) * std::sqrt (std::max (0.0, squares / n - (sum / n) * (sum / n)));        // (from top to bottom, for a vibrato that swings evenly)
            }
            std::printf ("  the vibrato of a held A4 is %.0f cents from top to bottom; with the note bent up a quarter tone, slowly, %.0f cents\n", wide[0], wide[1]);
            check (wide[0] > 20.0 && wide[0] < 40.0 && within (wide[1] / wide[0], 1.5, 0.2), "A small slow bend is no slide: the hand leans into the note, and the vibrato is half as wide again");
        }

        // l) One pitch more than six times a second, in sound: from the second note on the strokes are bowed on the string that
        //    still rings. One voice plays them all, the string never falls silent between them, and nothing clicks.
        {
            std::vector<Ev> evs; std::vector<float> L, R, HL, HR;
            for (int k = 0; k < 12; ++k) written (evs, 0.1 + 0.125 * k, 1 + k, 76, 0.6f, 0, 0.1);
            const int recoveries = perform (desk, evs, 4.0, L, R);
            int tremolos = 0;
            for (size_t k = 1; k < readings.size(); ++k) tremolos += readings[k].stroke == kTremolo && readings[k].again ? 1 : 0;
            const int voices = mostVoices, atTheEnd = last->getNumActiveVoices(), first = readings.empty() ? -1 : readings[0].stroke;
            const size_t count = readings.size();
            const auto spread = [&] (const std::vector<float>& l, const std::vector<float>& r)
            {
                double lowest = 0.0, highest = -200.0;
                for (double t = 0.4; t < 1.55; t += 0.005) { const double db = levelDb (l, r, t, t + 0.02); lowest = std::min (lowest, db); highest = std::max (highest, db); }
                return highest - lowest;
            };
            // (against a tremolo that the colour for it plays under one held key)
            evs.clear(); written (evs, 0.1, 1, 76, 0.6f, 5, 1.5);
            perform (desk, evs, 4.0, HL, HR);
            const double rough = roughest (L, 0.2, 1.7) / std::max (1.0e-9, roughest (HL, 0.2, 1.7));
            std::printf ("  twelve E5, eight a second: %d of them a tremolo on the ringing string, at most %d voices; from stroke to stroke the level moves by %.1f dB (a held tremolo: %.1f dB); roughest step %.2f times that of the held one; %d voices 2.4 s after the last\n",
                         tremolos, voices, spread (L, R), spread (HL, HR), rough, atTheEnd);
            check (recoveries == 0 && count == 12 && first == kSpiccato && tremolos == 11 && voices <= 2, "A tremolo that is played note by note stays on one string");
            check (spread (L, R) < 22.0 && rough < 2.0 && atTheEnd == 0, "it never falls silent between the strokes, does not click, and ends");
        }

        // m) Hands. In the colour that reads by itself the same players pluck and bow: a bowed note that comes 50 ms after a
        //    pluck comes in 50 ms later than it would, for the hand has to get back to the bow. A colour that plucks and a
        //    colour that bows are different players: on the same pitch at the same time they do not stop each other, where
        //    one colour that plucks a pitch twice stops its own string first.
        {
            std::vector<Ev> evs; std::vector<float> L, R;
            // (the rule by itself: with Human at nothing no note differs from the next, and no change of stroke is prepared)
            auto exact = desk; exact.layers.acHuman = 0.0f;
            written (evs, 0.1, 1, 62, 0.3f, 0, 0.05); written (evs, 0.15, 2, 69, 0.5f, 0, 1.0);
            perform (exact, evs, 1.5, L, R);
            const float after = readings[1].attack; const int pluck = readings[0].stroke;
            evs.clear(); written (evs, 0.15, 2, 69, 0.5f, 0, 1.0);
            perform (exact, evs, 1.5, L, R);
            std::printf ("  a bowed note comes in over %.0f ms; 50 ms after a pluck of its colour over %.0f ms\n", 1000.0f * readings[0].attack, 1000.0f * after);
            check (pluck == kPizzicato && within (after - readings[0].attack, 0.5 * (StringReader::kHandMoves - 0.05), 1.0e-4), "From a pluck to the bow a hand needs its time");

            const auto soundsOn = [&] (int colour)
            {
                evs.clear();
                written (evs, 0.1, 1, 69, 0.5f, colour, 0.9);                  // (a pluck that is let ring)
                written (evs, 0.5, 2, 69, 0.5f, 4, 0.9);                       // (and the same pitch plucked in the colour that plucks)
                perform (desk, evs, 0.75, L, R);
                int sounding = 0;
                for (const auto& v : last->getVoices()) sounding += v.isActive() && v.getLevel() > 1.0e-3f ? 1 : 0;
                return sounding;
            };
            const int own = soundsOn (4), others = soundsOn (8);
            std::printf ("  A4 plucked twice, 0.4 s apart, both keys held: a quarter second after the second pluck %d string is left to ring where both were of one colour, %d where they were of two\n", own, others);
            check (own == 1 && others == 2, "A colour stops its own string when it plays the pitch again, and never another colour's");

            evs.clear();
            written (evs, 0.1, 1, 69, 0.5f, 1, 2.2);
            for (int k = 0; k < 3; ++k) written (evs, 0.5 + 0.5 * k, 2 + k, 69, 0.6f, 4, 0.3);
            perform (soloist, evs, 2.6, L, R);
            std::vector<float> AL, AR;
            evs.clear(); written (evs, 0.1, 1, 69, 0.5f, 1, 2.2);
            perform (soloist, evs, 2.6, AL, AR);
            const double with = levelDb (L, R, 2.0, 2.25), alone = levelDb (AL, AR, 2.0, 2.25);
            std::printf ("  a bowed A4 with the same pitch plucked three times in another colour: %.1f dB at its end, alone %.1f dB\n", with, alone);
            check (within (with, alone, 1.5), "and a bowed note goes on under the plucks of another colour");
        }

        // n) Whatever is played and changed: notes in every colour and without one, lengths that are known and lengths that
        //    are not, bends, tremolos, chords, more notes than there are voices, while the colours get other strokes and the
        //    switch itself goes off and on. It stays in bounds, nothing restarts, and when the keys are up nothing hangs.
        {
            uint32_t seed = 0x1234567u;
            const auto dice = [&seed] { seed = seed * 1664525u + 1013904223u; return (double) (seed >> 8) * (1.0 / 16777216.0); };
            auto p = reads (bowed (kViolins)); p.layers.acSection = 2; p.layers.acStage = 0.6f; p.layers.acFrillAmount = 0.7f;
            std::vector<Ev> evs; std::vector<float> L, R;
            double t = 0.05; int key = 1, notes = 0;
            while (t < 5.0)
            {
                const int colour = (int) (dice() * 17.0) - 1;
                const int midi = 40 + (int) (dice() * 50.0);
                const float velocity = (float) (0.02 + 0.98 * dice());
                const double lasts = dice() < 0.5 ? 0.03 + 0.4 * dice() : 0.2 + 2.5 * dice() * dice();
                if (dice() < 0.6) written (evs, t, key, midi, velocity, colour, lasts); else played (evs, t, key, midi, velocity, colour, lasts);
                if (dice() < 0.25) evs.push_back (bendTo (t + 0.5 * lasts * dice(), key, (float) (24.0 * dice() - 12.0)));
                if (dice() < 0.1) for (int again = 1; again < 6; ++again) { written (evs, t + 0.11 * again, key + 1000 * again, midi, velocity, colour, 0.09); ++notes; }
                ++key; ++notes;
                t += dice() < 0.3 ? 0.0 : 0.02 + 0.12 * dice();
            }
            double changeAt = 0.4; int changes = 0;
            const auto changing = [&] (JousimiesEngine& e, double now)
            {
                if (now < changeAt || now > 5.5) return;
                changeAt += 0.35;
                auto q = p;
                for (int& lane : q.layers.acLanes) lane = (int) (dice() * (double) StrokeLane::count);
                q.layers.acIntelligent  = ++changes % 4 != 0;
                q.layers.acGlide        = (float) dice(); q.layers.acIntonation = (float) dice(); q.layers.acStrokeSense = (float) dice();
                q.layers.acVibratoDelay = 0.25f + 0.35f * (float) dice(); q.layers.acFrillAmount = (float) dice();
                e.setParameters (q);
            };
            const int recoveries = perform (p, evs, 11.0, L, R, changing);
            bool finite = true; double peak = 0.0;
            for (size_t i = 0; i < L.size(); ++i) { finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]); peak = std::max (peak, (double) std::max (std::abs (L[i]), std::abs (R[i]))); }
            std::printf ("  %d notes in five seconds, %d changes of the settings under them: at most %d voices, peak %.2f, %d restarts, %d voices six seconds after the last key\n",
                         notes, changes, mostVoices, peak, recoveries, last->getNumActiveVoices());
            check (finite && peak < 1.01 && recoveries == 0, "Whatever is played and changed, it stays in bounds and never restarts");
            check (last->getNumActiveVoices() == 0 && levelDb (L, R, 10.5, 11.0) < -100.0, "and no note hangs");
        }

        // o) Switched off, nothing of it is left: the colours, the four controls and what the notes carry change no sample.
        {
            auto a = bowed (kViolins); a.layers.acSection = 2; a.layers.acStage = 0.5f;
            auto b = a;
            for (int& lane : b.layers.acLanes) lane = (int) StrokeLane::pizzicato;
            b.layers.acStrokeSense = 0.1f; b.layers.acGlide = 1.0f; b.layers.acVibratoDelay = 0.6f; b.layers.acIntonation = 1.0f;
            std::vector<Ev> evs; std::vector<float> L[2], R[2];
            written (evs, 0.1, 1, 60, 0.3f, 0, 0.1); written (evs, 0.3, 2, 67, 0.9f, 4, 0.3); written (evs, 0.5, 3, 72, 0.5f, 1, 1.0); written (evs, 1.4, 4, 76, 0.5f, 1, 0.8);
            played (evs, 0.6, 5, 55, 0.7f, 9, 1.2); evs.push_back (bendTo (1.0, 3, 2.0f));
            perform (a, evs, 3.0, L[0], R[0]);
            const bool readNothing = readings.size() == 5 && ! readings[0].reads && ! readings[4].reads;
            perform (b, evs, 3.0, L[1], R[1]);
            size_t differ = 0;
            for (size_t i = 0; i < L[0].size(); ++i) differ += L[0][i] != L[1][i] || R[0][i] != R[1][i] ? 1 : 0;
            check (readNothing && differ == 0 && levelDb (L[0], R[0], 0.5, 2.0) > -60.0, "Intelligent off: the colours and the new controls change no sample");
        }

        // p) What reading costs: sixteen held notes in four colours and short ones over them, with the sound that comes with
        //    it, as the plugin runs it. Against the same sound and the same keys with the switch off.
        {
            const auto& bank = factoryBank();
            EngineParameters sound; bool found = false;
            for (const auto& preset : bank) if (preset.name == "Intelligent Strings") { sound = presets::parametersFrom (preset.text); found = true; }
            auto plain = sound; plain.layers.acIntelligent = false;
            const auto phrase = [] (JousimiesEngine& e, int block)
            {
                if (block == 0)
                    for (int i = 0; i < 16; ++i)
                    {
                        NoteExpression x; x.colour = (i % 4 == 0) ? 0 : (i % 4 == 1) ? 1 : (i % 4 == 2) ? 10 : 11;
                        e.noteOn ((NoteKey) (i + 1), 36 + 3 * i, 0.4f + 0.03f * (float) i, x);
                    }
                if (block % 24 == 12)                                      // (four times a second: a pluck, and a very short note for Auto to read)
                {
                    const int n = block / 24;
                    NoteExpression pluck, quick; pluck.colour = 4; pluck.lasts = 0.2f; quick.colour = 12; quick.lasts = 0.1f;
                    e.noteOn ((NoteKey) (100 + n % 4), 60 + 2 * (n % 5), 0.6f, pluck);
                    e.noteOn ((NoteKey) (200 + n % 4), 72 + 2 * (n % 5), 0.3f + 0.1f * (float) (n % 5), quick);
                }
                if (block % 24 == 20) { const int n = block / 24; e.noteOff ((NoteKey) (100 + n % 4)); e.noteOff ((NoteKey) (200 + n % 4)); }
            };
            std::unique_ptr<jousimies::DenormalsOff> asThePlugin;
            if (jousimies::DenormalsOff::works) asThePlugin = std::make_unique<jousimies::DenormalsOff>();
            const auto loads = costs ({ plain, sound }, 4.0, phrase, [] (const std::vector<double>& c) { return c[1] < 1.2 * c[0]; });
            std::printf ("  sixteen held notes and eight short ones a second with \"Intelligent Strings\": %.1f %% of one core, with the switch off %.1f %%\n", loads[1], loads[0]);
            check (found && loads[1] < 1.3 * loads[0], "Reading the notes costs little: sixteen notes and more cost under 1.3 times what they cost with the switch off");
        }

        // q) The sound that comes with it, and the seventeen bars of test phrases.
        {
            const auto& bank = factoryBank();
            int reading = 0; bool asItShould = false;
            for (size_t i = 0; i < bank.size(); ++i)
            {
                const auto p = presets::parametersFrom (bank[i].text);
                if (! p.layers.acIntelligent) continue;
                ++reading;
                bool lanes = true;
                for (int c = 0; c < ReadingParams::kColours; ++c) lanes = lanes && p.layers.acLanes[c] == kLaneOfColour[c];
                if (reading == 1)
                    asItShould = i == 1234 && bank[i].name == "Intelligent Strings" && bank[i].category == kAcousticStrings && p.layers.stringEngine == 1 && lanes
                                 && p.layers.acArticulation == kSustain && ! p.layers.choirOn && p.layers.acIntonation == 0.5f && p.layers.acGlide == 0.5f;
            }
            check (reading >= 1 && asItShould, "The bank: \"Intelligent Strings\" is its 1,235th sound and the first that reads, with the colours as they come");

            const auto score = strokeScore (kLaneOfColour);
            std::set<int> colours; double ends = 0.0; bool inOrder = true;
            for (size_t i = 0; i < score.size(); ++i) { colours.insert (score[i].colour); ends = std::max (ends, score[i].at + score[i].len); }
            std::printf ("  the test phrases: %d notes in %d colours, %.1f beats\n", (int) score.size(), (int) colours.size(), ends);
            check (score.size() == 64 && colours.size() == 11 && *colours.begin() == 0 && *colours.rbegin() == 10 && within (ends, 67.9, 1.0e-6) && ends <= 4.0 * kStrokeScoreBars && inOrder,
                   "\"To piano roll\": seventeen bars, 64 notes, every stroke in its colour");
            int allAuto[16] = {}, onlyOne[16];
            for (int& lane : onlyOne) lane = (int) StrokeLane::bowed;
            onlyOne[3] = (int) StrokeLane::automatic;
            const auto bare = strokeScore (allAuto), single = strokeScore (onlyOne);
            bool third = true; int bowedNotes = 0;
            for (const auto& n : single) { third = third && (n.colour == 3 || n.colour == 0); bowedNotes += n.colour == 0 ? 1 : 0; }
            check (bare.size() == 64 - 18 && single.size() == 64 - 16 - 3 && third && bowedNotes == 2, "a stroke that no colour plays is left out of them, and they follow the colours as they are set");

            // played, at 120 beats a minute (one violin): every stroke is there, and the phrases are read as they are meant
            std::vector<Ev> evs; std::vector<float> L, R;
            for (size_t i = 0; i < score.size(); ++i) written (evs, 0.1 + 0.5 * score[i].at, (int) i + 1, score[i].note, score[i].vel, score[i].colour, 0.5 * score[i].len);
            const int recoveries = perform (soloist, evs, 0.1 + 0.5 * ends + 3.0, L, R);
            std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
            std::map<int, std::set<int>> strokes; int slurs = 0, graces = 0, slideIns = 0, wrong = 0; size_t k = 0;
            for (const auto& ev : evs)
            {
                if (ev.type != 0) continue;
                const auto& r = readings[k++];
                strokes[ev.colour].insert (r.stroke);
                slurs += r.glideSeconds > 0.0f && r.graceOf < 0 ? 1 : 0; graces += r.graceOf >= 0 ? 1 : 0; slideIns += r.frill == (int) AcousticFrill::scoop ? 1 : 0;
                if (ev.colour >= 1 && ev.colour <= 9 && r.stroke != strokeOfLane (kLaneOfColour[ev.colour]) && ! (ev.colour == 4 && r.stroke == kSnap)) ++wrong;
            }
            std::printf ("  played: the first colour reads %d different strokes, %d slurs, %d grace note, %d slides into a note; %d restarts, %d voices at the end\n",
                         (int) strokes[0].size(), slurs, graces, slideIns, recoveries, last->getNumActiveVoices());
            check (recoveries == 0 && wrong == 0 && strokes[0].count (kSustain) && strokes[0].count (kStaccato) && strokes[0].count (kPizzicato) && strokes[0].count (kSpiccato) && strokes[0].count (kTremolo),
                   "played, the first colour plucks, bounces, plays staccato, tremolo and bowed, and the others play their strokes");
            check (slurs >= 8 && graces == 1 && slideIns >= 2 && last->getNumActiveVoices() == 0, "its slurs, its grace note and its slides into a note are found, and it ends");
        }
    }

    // =========================================================================
    // 35. Performance Strings (1.0.0): the reading of the notes made into sounds for one job each. First what a sound
    //     can settle about Auto (what a very short note is, where short and long begin, whether a repeated pitch
    //     shakes, which velocity is plain), then the forty sounds of the bank, each with the phrase it is made for
    //     (PerformancePhrases.h).
    // =========================================================================
    if (section ("35", "Performance strings: sounds made for one job, each with its phrase"))
    {
        using Stroke = AcousticArticulation;
        const int kPizzicato = (int) Stroke::pizzicato, kSpiccato = (int) Stroke::spiccato, kStaccato = (int) Stroke::staccato, kSustain = (int) Stroke::sustain,
                  kTremolo = (int) Stroke::tremolo;
        const auto within = [] (double value, double of, double by) { return std::abs (value - of) <= by; };
        const auto strokeOf = [] (const ReadingParams& rp, float velocity, float lasts) { StringReader reader; return reader.down (rp, 67, velocity, 0, lasts).stroke; };
        const auto dbOf = [] (const std::vector<float>& x, size_t from, size_t to) { return 20.0 * std::log10 (std::max (rms (x, (double) from / kSampleRate, (double) to / kSampleRate), 1.0e-10)); };
        // (one violin that reads its notes, from the bank)
        const auto oneViolin = []
        {
            // (with the limits between short and long notes as they are written, whatever the sound has settled about them)
            for (const auto& b : factoryBank()) if (b.name == "All-Round Solo Violin") { auto p = presets::parametersFrom (b.text); p.layers.acAutoLengths = 0.5f; return p; }
            return EngineParameters {};
        };

        // a) What a very short note is. As the key says, always a pluck, always a bounced bow, a staccato, or the bow as
        //    for any note. A note that is merely short is a staccato, but where everything is bowed.
        {
            ReadingParams rp;
            const int wantSoft[] = { kPizzicato, kPizzicato, kSpiccato, kStaccato, kSustain, kStaccato }, wantHard[] = { kSpiccato, kPizzicato, kSpiccato, kStaccato, kSustain, kStaccato },
                      wantShort[] = { kStaccato, kStaccato, kStaccato, kStaccato, kSustain, kStaccato };
            bool right = true, ends = true;
            for (int k = 0; k < (int) ShortPlays::count; ++k)
            {
                rp.shortPlays = k;
                right = right && strokeOf (rp, 0.3f, 0.1f) == wantSoft[k] && strokeOf (rp, 0.7f, 0.1f) == wantHard[k] && strokeOf (rp, 0.5f, 0.3f) == wantShort[k]
                              && strokeOf (rp, 0.5f, 0.8f) == kSustain && strokeOf (rp, 0.7f, 0.8f) == (k == (int) ShortPlays::marked ? (int) Stroke::marcato : kSustain) && strokeOf (rp, 0.5f, 2.5f) == kSustain;
                // (a key of which nobody knows the length, let go after a tenth of a second: how long the string is heard)
                StringReader reader;
                const auto r = reader.down (rp, 67, 0.3f, 0, 0.0f);
                const float soft = r.endsAfter (0.1f, 0.3f, 3.0f), hard = r.endsAfter (0.1f, 0.7f, 3.0f), later = r.endsAfter (0.3f, 0.3f, 3.0f);
                const bool rung = soft > 0.2f, stopped = soft > 0.0f && soft <= 0.1f;
                ends = ends && (k == 0 ? soft > hard && hard > 0.2f : k == 1 ? within (soft, hard, 1.0e-6) && soft > 0.4f : k == 2 ? within (soft, hard, 1.0e-6) && rung && soft < 0.3f
                                       : k == 3 || k == 5 ? stopped && within (later, soft, 1.0e-6) : soft < 0.0f && later < 0.0f);
            }
            check (right, "Short notes: a very short note is plucked or bounced by its key, always plucked, always bounced, a staccato, bowed as any note, or a staccato with the longer notes marked");
            check (ends, "and a key let go at once rings as that stroke would, is stopped by the bow, or has the Release of the sound");
            check (std::size (kShortPlaysNames) == (size_t) ShortPlays::count, "every one of them has a name");
        }

        // b) Where short and long begin: half as long as written, as written, three times. And a pitch that is repeated
        //    is a tremolo only where the sound says so.
        {
            ReadingParams rp;
            check (within (ReadingParams::lengthsTimes (0.0f), 0.5, 1.0e-6) && ReadingParams::lengthsTimes (0.5f) == 1.0f && within (ReadingParams::lengthsTimes (1.0f), 3.0, 1.0e-6)
                   && within (ReadingParams::lengthsTimes (0.75f), 2.0, 1.0e-6), "Note lengths: half, once, twice and three times the written limits");
            rp.lengths = 1.0f;
            const bool longer = strokeOf (rp, 0.3f, 0.4f) == kPizzicato && strokeOf (rp, 0.5f, 0.9f) == kStaccato && strokeOf (rp, 0.5f, 1.3f) == kSustain;
            rp.lengths = 0.0f;
            const bool shorter = strokeOf (rp, 0.3f, 0.06f) == kPizzicato && strokeOf (rp, 0.3f, 0.1f) == kStaccato && strokeOf (rp, 0.5f, 0.25f) == kSustain;
            check (longer && shorter, "at three times a note of 0.4 s is still plucked and one of 0.9 s a staccato; at half, 0.1 s is a staccato and 0.25 s is bowed");

            int with = 0, without = 0;
            for (const bool tremolo : { true, false })
            {
                ReadingParams q; q.tremolo = tremolo;
                StringReader reader;
                for (int i = 0; i < 8; ++i)
                {
                    const auto r = reader.down (q, 67, 0.6f, 0, 0.09f);
                    (tremolo ? with : without) += r.stroke == kTremolo ? 1 : 0;
                    for (int block = 0; block < 6; ++block) reader.advance (0.02f, block < 4 ? 2u : 0u);
                }
            }
            check (with == 7 && without == 0, "one pitch eight times a second: a tremolo from the second note on, and none of it where the sound has it off");
        }

        // c) Plain at: the velocity that is read as the middle of the plain dynamic. The softest and the hardest key stay
        //    what they are, and a note is as loud as its key was struck.
        {
            const float fl = 0.78f;
            bool rises = true; float before = -1.0f;
            for (int v = 0; v <= 127; ++v) { const float as = ReadingParams::readAs ((float) v / 127.0f, fl); rises = rises && as > before; before = as; }
            bool same = true;
            for (int v = 0; v <= 127; ++v) same = same && ReadingParams::readAs ((float) v / 127.0f, ReadingParams::kPlainKey) == (float) v / 127.0f;
            check (within (ReadingParams::readAs (fl, fl), 56.0 / 127.0, 1.0e-6) && ReadingParams::readAs (0.0f, fl) == 0.0f && within (ReadingParams::readAs (1.0f, fl), 1.0, 1.0e-6) && rises && same,
                   "Plain at: that velocity is read as 56, nothing and everything stay, it rises all the way, and at 56 no key is read as another");

            // heard: FL Studio's usual key (78 %), with the sound as it comes and with Plain at 78 %
            EngineParameters p = oneViolin();
            double level[2] = {}, attack[2] = {}; int reads[2] = {};
            for (int k = 0; k < 2; ++k)
            {
                p.layers.acPlainAt = k == 0 ? ReadingParams::kPlainKey : fl;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                NoteExpression x; x.colour = 0; x.lasts = 2.0f;
                e->noteOn (1, 69, fl, x);
                std::vector<float> L ((size_t) (1.6 * kSampleRate)), R (L.size());
                for (size_t at = 0; at + 64 <= L.size(); at += 64) e->render (L.data() + at, R.data() + at, 64);
                level[k] = dbOf (L, (size_t) (0.8 * kSampleRate), (size_t) (1.5 * kSampleRate));
                const double full = std::pow (10.0, level[k] / 20.0);
                for (size_t i = 0; i + 480 < L.size(); i += 48)
                    if (std::pow (10.0, dbOf (L, i, i + 480) / 20.0) >= 0.5 * full) { attack[k] = (double) i / kSampleRate; break; }
                reads[k] = e->getRecoveryCount();
            }
            std::printf ("  a key at 78 %%: %.1f dB and half its level after %.0f ms as the sound comes; %.1f dB after %.0f ms with Plain at 78 %%\n",
                         level[0], 1000.0 * attack[0], level[1], 1000.0 * attack[1]);
            check (within (level[1], level[0], 4.0) && attack[1] > attack[0] + 0.004 && reads[0] + reads[1] == 0,
                   "with Plain at 78 % that key is as loud as before within 4 dB, and it comes in as a plain note does, not as an accent");
        }

        // d) The switch off: none of the four changes a sample.
        {
            EngineParameters p = oneViolin();
            p.layers.acIntelligent = false;
            std::vector<float> first;
            bool same = true;
            for (int k = 0; k < 2; ++k)
            {
                if (k == 1) { p.layers.acAutoShort = 4; p.layers.acAutoLengths = 1.0f; p.layers.acAutoTremolo = false; p.layers.acPlainAt = 0.9f; }
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                NoteExpression x; x.colour = 3; x.lasts = 0.1f;
                std::vector<float> L ((size_t) kSampleRate), R (L.size());
                for (size_t at = 0; at + 64 <= L.size(); at += 64)
                {
                    if (at == 0) e->noteOn (1, 64, 0.78f, x);
                    if (at == 4800) e->noteOff (1);
                    if (at == 9600) e->noteOn (2, 64, 0.5f, x);
                    e->render (L.data() + at, R.data() + at, 64);
                }
                if (k == 0) first = L; else same = L == first;
            }
            check (same, "With Intelligent off none of them changes a sample");
        }

        // e) The bank: forty sounds of the category Performance Strings after "Intelligent Strings", one for every
        //    job. Each reads, plays FL Studio's usual velocity plainly, names at most three more colours, and has
        //    every colour after those play as the first.
        const auto& bank = factoryBank();
        const size_t jobs = std::size (jousimies::phrases::kJobs);
        {
            bool inOrder = bank.size() >= 1234 + jobs, made = true; int most = 0; std::set<std::string> genres, found;
            for (size_t j = 0; inOrder && j + 1 < jobs; ++j)
            {
                const auto& b = bank[1235 + j];
                bool hasJob = false;
                for (size_t k = 0; k + 1 < jobs; ++k) hasJob = hasJob || b.name == jousimies::phrases::kJobs[k].preset;
                inOrder = inOrder && hasJob && b.category == "Performance Strings";
                found.insert (b.name);
                const auto p = presets::parametersFrom (b.text);
                int named = 0;
                for (int c = 1; c < ReadingParams::kColours; ++c) if (p.layers.acLanes[c] != p.layers.acLanes[0]) named = c;
                bool rest = true;
                for (int c = named + 1; c < ReadingParams::kColours; ++c) rest = rest && p.layers.acLanes[c] == p.layers.acLanes[0];
                most = std::max (most, named);
                made = made && p.layers.stringEngine == 1 && p.layers.acIntelligent && p.layers.acPlainAt >= 0.78f - 1.0e-4f && rest && ! p.layers.choirOn && b.description.size() > 20;
                if (! (p.layers.acIntelligent && rest)) std::printf ("      %s is not made as the others\n", b.name.c_str());
                genres.insert (b.genre);
            }
            inOrder = inOrder && std::string (jousimies::phrases::kJobs[jobs - 1].preset) == "Intelligent Strings" && bank.size() == 1234 + jobs && found.size() + 1 == jobs;
            std::printf ("  %d sounds for %d genres; the most colours one of them names besides the first: %d\n", (int) jobs - 1, (int) genres.size(), most);
            check (inOrder && jobs == 41, "The bank ends with forty Performance Strings, one for every job, and each has a phrase");
            check (made && most <= 3 && genres.size() == 7, "each reads its notes, plays a key at 78 % plainly, names at most three more colours and gives the rest to the first");
        }

        // f) Every one of them with its phrase, as a piano roll plays it: no restart, nothing over full level, no jump from
        //    one sample to the next that would click, a level a mix can take, and silence three seconds after the last key
        //    (but for what a long hall still holds).
        {
            int restarts = 0, clipped = 0, clicks = 0, offLevel = 0, hanging = 0, silent = 0;
            double quietest = 0.0, loudestOfAll = -200.0, largest = 0.0;
            for (const auto& job : jousimies::phrases::kJobs)
            {
                const presets::BankPreset* found = nullptr;
                for (const auto& b : bank) if (b.name == job.preset) found = &b;
                if (found == nullptr) { ++silent; continue; }
                const auto sound = presets::parametersFrom (found->text);
                const auto phrase = jousimies::phrases::phraseOf (job);
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (sound, true);
                struct Ev { double at; int type, index; float v; };
                std::vector<Ev> evs; double lastUp = 0.0;
                for (size_t i = 0; i < phrase.notes.size(); ++i)
                {
                    evs.push_back ({ phrase.notes[i].at, 0, (int) i, 0.0f }); evs.push_back ({ phrase.notes[i].at + phrase.notes[i].len, 1, (int) i, 0.0f });
                    lastUp = std::max (lastUp, phrase.notes[i].at + phrase.notes[i].len);
                }
                for (const auto& b : phrase.bends) evs.push_back ({ b.at, 2, b.index, b.semis });
                for (const auto& l : phrase.levels) evs.push_back ({ l.at, 3, l.colour, l.level });
                std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
                const double spb = 60.0 / job.bpm, start = 0.2;
                const size_t total = (size_t) ((start + lastUp * spb + 3.5) * kSampleRate) / 16 * 16, second = (size_t) kSampleRate, upAt = (size_t) ((start + lastUp * spb) * kSampleRate);
                std::vector<float> L (total), R (total);
                size_t next = 0;
                for (size_t at = 0; at < total; at += 16)
                {
                    const double beat = ((double) at / kSampleRate - start) / spb;
                    e->setTransport (job.bpm, std::max (0.0, beat), beat >= 0.0 && beat < lastUp);
                    for (; next < evs.size() && evs[next].at <= beat + 1e-9; ++next)
                    {
                        const auto& ev = evs[next];
                        if (ev.type == 3) { e->setPartExpression (ev.index, ev.v); continue; }
                        const auto& n = phrase.notes[(size_t) ev.index];
                        if (ev.type == 0) { NoteExpression x; x.colour = n.colour; x.lasts = (float) (n.len * spb); e->noteOn ((NoteKey) (ev.index + 1), n.note, n.vel, x); }
                        else if (ev.type == 1) e->noteOff ((NoteKey) (ev.index + 1));
                        else e->setNotePitchBend ((NoteKey) (ev.index + 1), ev.v);
                    }
                    e->render (L.data() + at, R.data() + at, 16);
                }
                double peak = 0.0, step = 0.0, loudest = -200.0;
                for (size_t i = 0; i < total; ++i) peak = std::max (peak, (double) std::max (std::abs (L[i]), std::abs (R[i])));
                for (size_t i = 1; i < total; ++i) step = std::max (step, (double) std::abs (L[i] - L[i - 1]));
                for (size_t from = 0; from + second <= std::min (total, upAt + second / 2); from += second / 4) loudest = std::max (loudest, 0.5 * (dbOf (L, from, from + second) + dbOf (R, from, from + second)));
                const double left = 0.5 * (dbOf (L, upAt + 3 * second, total) + dbOf (R, upAt + 3 * second, total)) - loudest;
                const bool bad = e->getRecoveryCount() != 0 || peak > 1.0 || step > 0.3 || loudest < -32.0 || loudest > -12.0 || left > -24.0 || ! std::isfinite (peak);
                if (bad) std::printf ("      %s: %d restarts, peak %.2f, largest step %.3f, loudest second %.1f dB, %.1f dB left\n", job.preset, e->getRecoveryCount(), peak, step, loudest, left);
                restarts += e->getRecoveryCount(); clipped += peak > 1.0 ? 1 : 0; clicks += step > 0.3 ? 1 : 0;
                offLevel += loudest < -32.0 || loudest > -12.0 ? 1 : 0; hanging += left > -24.0 ? 1 : 0;
                quietest = std::min (quietest, loudest); loudestOfAll = std::max (loudestOfAll, loudest); largest = std::max (largest, step);
            }
            std::printf ("  %d phrases: the loudest second of each lies between %.1f and %.1f dB, the largest step from one sample to the next is %.3f\n", (int) jobs, quietest, loudestOfAll, largest);
            check (silent == 0 && restarts == 0 && clipped == 0, "Every sound plays its phrase: no restart, nothing over full level");
            check (clicks == 0, "no step from one sample to the next that would click (0.3 of full level)");
            check (offLevel == 0 && hanging == 0, "the loudest second of each lies between -32 and -12 dB, and three seconds after the last key 24 dB or more are gone");
        }

        // g) No two notes alike. With Human a player's bow is a hair heavier or lighter from note to note, nearer the bridge
        //    or further, the vibrato a moment sooner: never by more than the written most (kNuance), a desk by half of what
        //    a soloist does, nothing at Human 0, and the same song from its start the same way every time.
        {
            const auto played = [] (float human, int players, std::vector<NoteReading>& out)
            {
                ReadingParams rp; rp.human = human; rp.players = players; rp.alone = players == 1;
                StringReader reader;
                out.clear();
                for (int i = 0; i < 40; ++i)
                {
                    out.push_back (reader.down (rp, 67, 0.5f, 0, 0.7f));
                    for (int block = 0; block < 50; ++block) reader.advance (0.02f, block < 35 ? 1u : 0u);
                }
            };
            const auto widest = [] (const std::vector<NoteReading>& n, float NoteReading::* what)
            {
                float low = 1.0e9f, high = -1.0e9f;
                for (size_t i = 2; i < n.size(); ++i) { low = std::min (low, n[i].*what); high = std::max (high, n[i].*what); }      // (from the third on: none of them is the first of a line)
                return high - low;
            };
            std::vector<NoteReading> none, solo, again, desk12;
            played (0.0f, 1, none); played (0.5f, 1, solo); played (0.5f, 1, again); played (0.5f, 12, desk12);
            std::set<float> bows, places, levels;
            for (const auto& n : solo) { bows.insert (n.bow); places.insert (n.position); levels.insert (n.level); }
            bool same = true, kept = true;
            for (size_t i = 0; i < solo.size(); ++i)
            {
                same = same && solo[i].bow == again[i].bow && solo[i].level == again[i].level && solo[i].cents == again[i].cents;
                kept = kept && std::abs (solo[i].bow - none[i].bow) <= 1.5f * StringReader::kNuance.bow + 1.0e-6f
                            && std::abs (solo[i].position - none[i].position) <= 1.5f * StringReader::kNuance.position + 1.0e-6f
                            && std::abs (20.0f * std::log10 (solo[i].level / none[i].level)) <= StringReader::kNuance.levelDb + 1.0e-4f
                            && std::abs (solo[i].cents - none[i].cents) <= StringReader::kNuance.cents + 1.0e-4f
                            && solo[i].vibDelay >= 0.25f && solo[i].vibDelay <= 0.6f && solo[i].stroke == none[i].stroke;
            }
            std::printf ("  forty G4 of a soloist: the bow's weight moves over %.3f, its place over %.3f, the level over %.2f dB, the pitch over %.1f cents; a desk: %.3f, %.3f\n",
                         widest (solo, &NoteReading::bow), widest (solo, &NoteReading::position), 20.0 * std::log10 (1.0 + widest (solo, &NoteReading::level)), widest (solo, &NoteReading::cents),
                         widest (desk12, &NoteReading::bow), widest (desk12, &NoteReading::position));
            check (widest (none, &NoteReading::bow) == 0.0f && widest (none, &NoteReading::level) == 0.0f && widest (none, &NoteReading::cents) == 0.0f,
                   "No two notes alike: at Human 0 forty notes are forty times the same");
            check (bows.size() >= 38 && places.size() >= 38 && levels.size() >= 38 && kept, "at Human 50 % every one differs, by no more than the written most, and none becomes another stroke");
            check (same && within (widest (desk12, &NoteReading::bow), 0.5 * widest (solo, &NoteReading::bow), 1.0e-4), "the same song is played the same way again, and a desk differs half as much as a soloist");
        }

        // h) A change of stroke is prepared. In one colour: the first staccato after a bowed note is softer and longer, the
        //    next one is not; the first bowed note after them takes longer to come in. The notes of a chord are one
        //    stroke. A colour that comes in with another kind of stroke gets half of it, a colour that was playing all
        //    along none. Nothing of it at Human 0.
        {
            ReadingParams rp; rp.human = 0.5f; rp.players = 1; rp.alone = true; rp.lanes[1] = (int) StrokeLane::tremolo; rp.lanes[2] = (int) StrokeLane::bowed;
            StringReader reader;
            const auto wait = [&] (float seconds, uint32_t held = 0u) { for (float t = 0.0f; t < seconds; t += 0.01f) reader.advance (0.01f, held); };
            const auto bowedFirst = reader.down (rp, 60, 0.5f, 0, 0.8f); wait (0.8f, 1u);
            const auto shortFirst = reader.down (rp, 62, 0.5f, 0, 0.3f); wait (0.3f, 1u);
            const auto shortNext  = reader.down (rp, 64, 0.5f, 0, 0.3f); wait (0.3f, 1u);
            const auto bowedAgain = reader.down (rp, 65, 0.5f, 0, 0.8f); wait (0.005f, 1u);
            const auto inItsChord = reader.down (rp, 69, 0.5f, 0, 0.8f); wait (0.3f, 1u);
            const auto shakes     = reader.down (rp, 72, 0.5f, 1, 0.8f); wait (0.2f, 3u);       // (colour 2 comes in with a tremolo: it had rested)
            const auto goesOn     = reader.down (rp, 67, 0.5f, 0, 0.8f); wait (0.3f, 3u);       // (colour 1 was playing all along)
            ReadingParams still = rp; still.human = 0.0f;
            StringReader other;
            other.down (still, 60, 0.5f, 0, 0.8f); for (int i = 0; i < 80; ++i) other.advance (0.01f, 1u);
            const auto unprepared = other.down (still, 62, 0.5f, 0, 0.3f);
            std::printf ("  a staccato after a bowed note: %.0f %% of a prepared change, the next one %.0f %%, the bowed note after them %.0f %%, a colour that comes in shaking %.0f %%\n",
                         100.0f * shortFirst.poise, 100.0f * shortNext.poise, 100.0f * bowedAgain.poise, 100.0f * shakes.poise);
            check (bowedFirst.poise == 0.0f && shortFirst.poise == 1.0f && shortNext.poise == 0.0f && bowedAgain.poise == 1.0f && inItsChord.poise == 1.0f,
                   "A change of stroke is prepared: the first note of another kind in its colour, all the notes of its chord, and not the ones after");
            check (shakes.poise == 0.5f && goesOn.poise == 0.0f && unprepared.poise == 0.0f && unprepared.stroke == shortFirst.stroke,
                   "a colour that comes in with another kind of stroke gets half of it, one that was playing none, and at Human 0 there is none");
            // (what it is: against the same notes at Human 0, give or take what no two notes have alike)
            check (shortFirst.level < 0.92f * shortNext.level && shortFirst.length > shortNext.length && bowedAgain.attack > bowedFirst.attack + 0.015f
                   && shakes.attack > 0.03f, "the short stroke is softer and longer than the next, the bowed note and the tremolo take longer to come in");
        }

        // i) Heard: one violin plays the same note eight times. Against the same eight at Human 0 every one is a little
        //    louder or softer, and none by as much as three decibels.
        {
            EngineParameters p = oneViolin();
            double level[2][8] = {};
            for (int k = 0; k < 2; ++k)
            {
                p.layers.acHuman = k == 0 ? 0.5f : 0.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                const size_t note = (size_t) (0.8 * kSampleRate) / 16 * 16;
                std::vector<float> L (8 * note), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    const size_t in = at % note; const NoteKey key = (NoteKey) (1 + at / note);
                    if (in == 0) { NoteExpression x; x.colour = 0; x.lasts = 0.6f; e->noteOn (key, 67, 0.78f, x); }
                    if (in == (size_t) (0.6 * kSampleRate) / 16 * 16) e->noteOff (key);
                    e->render (L.data() + at, R.data() + at, 16);
                }
                for (size_t i = 0; i < 8; ++i) level[k][i] = dbOf (L, i * note + (size_t) (0.25 * kSampleRate), i * note + (size_t) (0.55 * kSampleRate));
            }
            double least = 100.0, most = 0.0;
            for (int i = 1; i < 8; ++i) { const double off = std::abs (level[0][i] - level[1][i]); least = std::min (least, off); most = std::max (most, off); }
            std::printf ("  one violin, G4 eight times: against Human 0 its notes are between %.2f and %.2f dB louder or softer\n", least, most);
            check (least > 0.01 && most < 3.0, "Heard: every note of a soloist differs a little from what it would be, and none by three decibels");
        }

        // j) Slides. At Human 0 every slur of a fifth takes the 60 ms that are written. With Human no two take the same
        //    time, most are over before they are a bend, and now and then one is carried over: longer, leaving late. A
        //    desk slides for a shorter time than a soloist. And of the long notes after a rest only some slide in.
        {
            ReadingParams rp; rp.players = 1; rp.alone = true;
            const auto slurs = [] (ReadingParams q, int count, std::vector<NoteReading>& out)
            {
                StringReader reader;
                for (int i = 0; i < count; ++i)
                {
                    auto r = reader.down (q, i % 2 == 0 ? 67 : 74, 0.5f, 0, 0.7f);
                    reader.glides (r, i % 2 == 0 ? 7.0f : -7.0f, q);
                    out.push_back (r);
                    for (int k = 0; k < 60; ++k) reader.advance (0.01f, 1u << 1);
                }
            };
            std::vector<NoteReading> exact, alive, again, desk;
            slurs (rp, 60, exact);
            rp.human = 0.5f; slurs (rp, 60, alive); slurs (rp, 60, again);
            auto many = rp; many.players = 12; many.alone = false; slurs (many, 60, desk);
            bool written = true, same = true, lateOnlyCarried = true;
            int carried = 0, different = 0; float shortest = 1.0f, longestQuick = 0.0f, quickSum = 0.0f, deskSum = 0.0f; int deskQuick = 0;
            for (size_t i = 0; i < exact.size(); ++i)
            {
                written = written && std::abs (exact[i].glideSeconds - 0.025f) < 1.0e-5f && exact[i].glideLate == 0.0f;
                same    = same && alive[i].glideSeconds == again[i].glideSeconds && alive[i].glideLate == again[i].glideLate;
                const bool isCarried = alive[i].glideLate > 0.0f;
                carried += isCarried ? 1 : 0;
                if (i > 0 && alive[i].glideSeconds != alive[i - 1].glideSeconds) ++different;
                if (! isCarried) { shortest = std::min (shortest, alive[i].glideSeconds); longestQuick = std::max (longestQuick, alive[i].glideSeconds); quickSum += alive[i].glideSeconds; }
                else lateOnlyCarried = lateOnlyCarried && alive[i].glideSeconds > 0.06f && std::abs (alive[i].glideFrom) > 2.0f;
                if (desk[i].glideLate == 0.0f) { deskSum += desk[i].glideSeconds; ++deskQuick; }
            }
            const float quickMean = quickSum / (float) std::max (1, 60 - carried), deskMean = deskSum / (float) std::max (1, deskQuick);
            std::printf ("  sixty slurs of a fifth by a soloist at Human 50 %%: %d carried over, the others take %.0f to %.0f ms (%.0f on average); a desk of twelve %.0f ms on average\n",
                         carried, 1000.0f * shortest, 1000.0f * longestQuick, 1000.0f * quickMean, 1000.0f * deskMean);
            check (written, "Slides: at Human 0 every one takes the time that is written");
            check (same && different >= 55 && shortest > 0.015f && longestQuick < 0.035f && carried >= 2 && carried <= 14 && lateOnlyCarried,
                   "with Human no two are alike, most are a finger put down, a few are carried over and heard, and the same song is played the same way");
            check (deskMean > 1.2f * quickMean && deskMean < 0.05f, "a desk, whose fingers do not land together, takes longer than a player alone");
            // (long notes after a rest)
            int slideIns[2] = {};
            for (int k = 0; k < 2; ++k)
            {
                ReadingParams q; q.human = k == 0 ? 0.0f : 0.5f; q.players = 1;
                StringReader reader;
                for (int i = 0; i < 40; ++i)
                {
                    slideIns[k] += reader.down (q, 67, 0.4f, 0, 1.5f).frill == (int) AcousticFrill::scoop ? 1 : 0;
                    for (int t = 0; t < 150; ++t) reader.advance (0.01f, 1u << 1);
                    for (int t = 0; t < 80; ++t)  reader.advance (0.01f, 0u);
                }
            }
            std::printf ("  forty long notes after a rest: %d slide in at Human 0, %d at Human 50 %%\n", slideIns[0], slideIns[1]);
            check (slideIns[0] == 40 && slideIns[1] >= 4 && slideIns[1] <= 18, "of the long notes after a rest only some slide in");
        }

        // k) A held note is not held still. A down-bow leans from the heavy end of the bow to its tip and an up-bow the
        //    other way, the arm wanders, and a line is louder toward its high notes. Nothing of it at Human 0, and a
        //    short stroke has no arm that wanders. Heard: one violin holds a note for four seconds, and its level moves
        //    more than at Human 0, without ever leaving the note.
        {
            ReadingParams rp; rp.human = 0.5f; rp.players = 1; rp.alone = true;
            StringReader reader;
            const auto wait = [&] (float seconds, uint32_t held = 0u) { for (float t = 0.0f; t < seconds; t += 0.01f) reader.advance (0.01f, held); };
            const auto down = reader.down (rp, 67, 0.5f, 0, 0.8f); wait (0.8f, 2u); wait (0.2f);
            const auto up   = reader.down (rp, 67, 0.5f, 0, 0.8f); wait (0.8f, 2u); wait (0.2f);
            const auto high = reader.down (rp, 74, 0.5f, 0, 0.8f); wait (0.8f, 2u); wait (0.2f);
            const auto tap  = reader.down (rp, 67, 0.5f, 0, 0.3f);
            ReadingParams still = rp; still.human = 0.0f;
            StringReader other;
            const auto plain = other.down (still, 67, 0.5f, 0, 0.8f);
            check (down.bowGoes == 1 && down.lean > 0.0f && up.bowGoes == -1 && up.lean < 0.0f && down.moves == StringReader::kMovesAlone && down.leanAt (0.0f) == 1.0f && down.leanAt (0.8f) == -1.0f,
                   "A held note is not held still: a down-bow leans from its heavy end to its tip, an up-bow the other way, and the arm wanders");
            check (plain.lean == 0.0f && plain.moves == 0.0f && tap.moves == 0.0f && tap.lean == 0.0f, "nothing of it at Human 0, and not on a short stroke");
            check (high.level > 1.05f * (high.bowGoes < 0 ? up.level : down.level), "a note above where its line has been is louder");

            EngineParameters p = oneViolin();
            double spread[2] = {}, least[2] = {};
            for (int k = 0; k < 2; ++k)
            {
                p.layers.acHuman = k == 0 ? 0.5f : 0.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L ((size_t) (4.6 * kSampleRate) / 16 * 16), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    if (at == 0) { NoteExpression x; x.colour = 0; x.lasts = 4.0f; e->noteOn (1, 67, 0.78f, x); }
                    if (at == (size_t) (4.0 * kSampleRate) / 16 * 16) e->noteOff (1);
                    e->render (L.data() + at, R.data() + at, 16);
                }
                // (the level of every tenth of a second from 0.8 to 3.6 s, with the vibrato evened out)
                double sum = 0.0, squares = 0.0; int count = 0; least[k] = 100.0;
                std::vector<double> levels;
                for (double t = 0.8; t < 3.6; t += 0.1) levels.push_back (dbOf (L, (size_t) (t * kSampleRate), (size_t) ((t + 0.33) * kSampleRate)));
                for (const double l : levels) { sum += l; ++count; }
                for (const double l : levels) { squares += (l - sum / count) * (l - sum / count); least[k] = std::min (least[k], l - sum / count); }
                spread[k] = std::sqrt (squares / count);
            }
            std::printf ("  one violin holds a G4 for four seconds: its level moves by %.2f dB (at Human 0: %.2f dB), and is never more than %.1f dB under its middle\n",
                         spread[0], spread[1], -least[0]);
            check (spread[0] > spread[1] + 0.1 && spread[0] < 2.0 && least[0] > -4.0, "Heard: the level of a held note moves more than at Human 0, and the note never drops out");
        }

        // l) A part that comes in among others is as loud as its notes are drawn: a tremolo that gets another pitch, a
        //    long note added to a chord and a colour that has rested take no longer to be there than a note alone.
        //    How softly a part enters is said by the velocity of its notes.
        {
            ReadingParams rp; rp.human = 0.5f; rp.players = 6; rp.lanes[1] = (int) StrokeLane::tremolo;
            const auto comes = [] (ReadingParams q, int colour, float lasts, float after, int secondColour)
            {
                StringReader reader;
                const auto first = reader.down (q, 62, 0.5f, colour, 4.0f);
                for (float t = 0.0f; t < after; t += 0.005f) reader.advance (0.005f, 1u << (colour + 1));
                return reader.down (q, 69, 0.5f, secondColour, lasts).attack - first.attack;
            };
            const float tremolo = comes (rp, 1, 3.0f, 1.5f, 1), longNote = comes (rp, 0, 3.0f, 1.5f, 0), otherColour = comes (rp, 0, 3.0f, 1.5f, 10);
            std::printf ("  a note that comes in among others takes this much longer than the first: a tremolo %.0f ms, a long bowed note %.0f ms, another colour %.0f ms\n",
                         1000.0f * tremolo, 1000.0f * longNote, 1000.0f * otherColour);
            check (std::abs (tremolo) < 0.25f && std::abs (longNote) < 0.25f && std::abs (otherColour) < 0.25f,
                   "A part that comes in among others is there as soon as a note alone: its entry is drawn, not decided for it");
        }

        // m) How a short stroke begins. At Human 0 every staccato begins as the stroke is written. With Human no two
        //    begin alike (the bow bites sooner or later, leans in more or less, scratches and knocks more or less), on
        //    average a shade more gently than written, and a held note has nothing of it. Heard: the approved way of
        //    playing them is untouched where nothing is read (the proof of the older sounds), and with the reading
        //    eight staccatos of one violin take longer to reach their loudest moment than at Human 0.
        {
            ReadingParams rp; rp.players = 1; rp.alone = true;
            const auto strokes = [] (ReadingParams q, float lasts, std::vector<NoteReading>& out)
            {
                StringReader reader;
                for (int i = 0; i < 40; ++i) { out.push_back (reader.down (q, 67, 0.6f, 0, lasts)); for (int k = 0; k < 50; ++k) reader.advance (0.01f, k < 20 ? 2u : 0u); }
            };
            std::vector<NoteReading> written, alive, again, held;
            strokes (rp, 0.2f, written);
            rp.human = 0.5f; strokes (rp, 0.2f, alive); strokes (rp, 0.2f, again); strokes (rp, 0.8f, held);
            bool plain = true, same = true, heldPlain = true, within = true; int different = 0; float rise = 0.0f, accent = 0.0f, knock = 0.0f;
            const auto& k = StringReader::kLands;
            for (size_t i = 0; i < written.size(); ++i)
            {
                const auto& b = alive[i].begins;
                plain     = plain && written[i].begins.rise == 1.0f && written[i].begins.accent == 1.0f && written[i].begins.scratch == 1.0f && written[i].begins.rubs == 1.0f && written[i].begins.knock == 1.0f;
                heldPlain = heldPlain && held[i].begins.rise == 1.0f && held[i].begins.knock == 1.0f;
                same      = same && b.rise == again[i].begins.rise && b.knock == again[i].begins.knock;
                within    = within && b.rise > k.riseSlower * std::exp2 (-k.rise) - 0.01f && b.rise < k.riseSlower * std::exp2 (k.rise) + 0.01f
                                   && std::abs (b.scratch - 1.0f) <= k.scratch + 1.0e-4f && std::abs (b.rubs - 1.0f) <= k.rubs + 1.0e-4f && b.accent > 0.7f && b.accent < 1.0f;
                if (i > 0 && b.rise != alive[i - 1].begins.rise) ++different;
                rise += b.rise / 40.0f; accent += b.accent / 40.0f; knock += b.knock / 40.0f;
            }
            std::printf ("  forty staccatos of a soloist at Human 50 %%: the bow takes %.2f times as long to bite on average, leans in %.2f times as hard, the box knocks %.2f times as much\n", rise, accent, knock);
            check (plain && heldPlain, "How a short stroke begins: as written at Human 0, and a held note has nothing of it");
            check (same && different == 39 && within && rise > 1.1f && accent < 0.95f && knock < 0.95f,
                   "with Human no two begin alike, on average a shade more gently, and the same song is played the same way");

            EngineParameters p = oneViolin();
            double takes[2] = {};
            for (int kind = 0; kind < 2; ++kind)
            {
                p.layers.acHuman = kind == 0 ? 0.5f : 0.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                const size_t note = (size_t) (0.5 * kSampleRate) / 16 * 16;
                std::vector<float> L (8 * note), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    const size_t in = at % note; const NoteKey key = (NoteKey) (1 + at / note);
                    if (in == 0) { NoteExpression x; x.colour = 0; x.lasts = 0.2f; e->noteOn (key, 67, 0.78f, x); }
                    if (in == (size_t) (0.2 * kSampleRate) / 16 * 16) e->noteOff (key);
                    e->render (L.data() + at, R.data() + at, 16);
                }
                // (when each stroke is loudest, in windows of 5 ms)
                for (size_t i = 0; i < 8; ++i)
                {
                    double top = -200.0; size_t when = 0;
                    for (size_t w = 0; w + 240 <= note / 2; w += 48) { const double l = dbOf (L, i * note + w, i * note + w + 240); if (l > top) { top = l; when = w; } }
                    takes[kind] += 1000.0 * (double) when / kSampleRate / 8.0;
                }
            }
            std::printf ("  eight staccatos of one violin are loudest %.1f ms after their start on average (at Human 0: %.1f ms)\n", takes[0], takes[1]);
            check (takes[0] > takes[1] && takes[0] < takes[1] + 40.0, "Heard: the bow is set down, not dropped: a stroke takes a little longer to be at its loudest");
        }

        // n) How the bow catches the string of a bowed note. At Human 0 every catch is the same clean one. With Human
        //    more than every second one is clean, in a third the string slips under a light bow, in one of nine it creaks
        //    under a heavy one, for a few hundredths of a second; a short stroke has a beginning of its own and none of this.
        {
            ReadingParams rp; rp.players = 1; rp.alone = true;
            const auto bowed = [] (ReadingParams q, float lasts, std::vector<NoteReading>& out)
            {
                StringReader reader;
                for (int i = 0; i < 200; ++i) { out.push_back (reader.down (q, 60 + i % 12, 0.6f, 0, lasts)); for (int k = 0; k < 100; ++k) reader.advance (0.01f, k < 70 ? 2u : 0u); }
            };
            std::vector<NoteReading> written, alive, again, shorts;
            bowed (rp, 0.8f, written);
            rp.human = 0.5f; bowed (rp, 0.8f, alive); bowed (rp, 0.8f, again); bowed (rp, 0.15f, shorts);
            int clean = 0, slips = 0, creaks = 0; bool plain = true, same = true, none = true, brief = true;
            for (size_t i = 0; i < alive.size(); ++i)
            {
                plain = plain && written[i].bite == 0.0f && written[i].biteBow == 0.0f;
                none  = none && shorts[i].bite == 0.0f && shorts[i].biteBow == 0.0f;
                same  = same && alive[i].bite == again[i].bite && alive[i].biteBow == again[i].biteBow;
                brief = brief && alive[i].biteFor >= StringReader::kBite.least && alive[i].biteFor <= StringReader::kBite.most && alive[i].biteAt (1.0f) == 0.0f;
                (alive[i].biteBow == 0.0f ? clean : alive[i].biteBow < 0.0f ? slips : creaks) += 1;
            }
            std::printf ("  two hundred bowed notes of a soloist at Human 50 %%: %d clean catches, %d where the string slips, %d where it creaks\n", clean, slips, creaks);
            check (plain && none, "How the bow catches the string: the same clean catch at Human 0, and a short stroke has none of it");
            check (same && brief && clean > 90 && clean < 130 && slips > 45 && slips < 85 && creaks > 10 && creaks < 40,
                   "with Human more than every second catch is clean, in a third the string slips, in one of nine it creaks for a moment, and the same song is played the same way");
        }

        // o) Every player a person. A line by itself stays with one player; four parts written in one colour keep
        //    their four players through a song; what a person is like is the same every time, differs from the next
        //    person, and is heard: two players do not play the same note alike, and each plays it like before.
        {
            ReadingParams rp; rp.players = 1; rp.alone = true; rp.human = 0.5f;
            StringReader line;
            bool one = true; int first = -1;
            const int tune[] = { 76, 62, 81, 55, 67, 88, 60, 72 };
            for (int i = 0; i < 8; ++i)
            {
                const auto r = line.down (rp, tune[i], 0.6f, 0, 0.45f);
                if (first < 0) first = r.person;
                one = one && r.person == first && r.persons == 1.0f;
                for (int k = 0; k < 50; ++k) line.advance (0.01f, k < 45 ? 2u : 0u);
            }
            StringReader four;
            const int chords[4][4] = { { 48, 55, 64, 72 }, { 53, 57, 65, 72 }, { 43, 59, 62, 74 }, { 48, 60, 64, 76 } };
            bool kept = true, apart = true; int chairs[4] = { -1, -1, -1, -1 };
            for (int c = 0; c < 8; ++c)
            {
                const int order[4] = { c % 4, (c + 1) % 4, (c + 2) % 4, (c + 3) % 4 };          // (the keys of a chord come in any order)
                for (int k = 0; k < 4; ++k)
                {
                    const int voice = order[k];
                    const auto r = four.down (rp, chords[c % 4][voice], 0.6f, 0, 0.95f);
                    if (c == 0) chairs[voice] = r.person;
                    else kept = kept && r.person == chairs[voice];
                }
                for (int k = 0; k < 100; ++k) four.advance (0.01f, k < 95 ? 2u : 0u);
            }
            for (int a = 0; a < 4; ++a) for (int b = a + 1; b < 4; ++b) apart = apart && chairs[a] != chairs[b];
            auto still = rp; still.human = 0.0f;
            StringReader plain;
            check (one, "Every player a person: a line by itself stays with one player, whatever it leaps");
            check (kept && apart, "four parts in one colour keep their four players from chord to chord");
            check (plain.down (still, 60, 0.6f, 0, 1.0f).persons == 0.0f, "and at Human 0 nobody is anybody");

            bool bounded = true; float furthest = 0.0f; int alike = 0;
            for (int who = 0; who < 40; ++who)
                for (int which = 0; which < 13; ++which)
                {
                    const float t = personTrait (who, which);
                    bounded = bounded && t >= -1.0f && t <= 1.0f && t == personTrait (who, which);
                    furthest = std::max (furthest, std::abs (t));
                    if (who > 0 && std::abs (t - personTrait (who - 1, which)) < 0.02f) ++alike;
                }
            check (bounded && furthest > 0.9f && alike < 20, "what a person is like is the same every time, within bounds, and not what the next person is like");

            EngineParameters p = oneViolin();
            p.layers.acHuman = 0.5f;
            std::vector<float> takes[3];
            double level[3] = {};
            for (int k = 0; k < 3; ++k)
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L ((size_t) (2.0 * kSampleRate) / 16 * 16), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    if (at == 0) { NoteExpression x; x.colour = k == 2 ? 5 : 0; x.lasts = 1.5f; e->noteOn (1, 67, 0.7f, x); }
                    if (at == (size_t) (1.5 * kSampleRate) / 16 * 16) e->noteOff (1);
                    e->render (L.data() + at, R.data() + at, 16);
                }
                level[k] = dbOf (L, (size_t) (0.6 * kSampleRate), (size_t) (1.4 * kSampleRate));
                takes[k] = L;
            }
            std::printf ("  the same G4 by the player of colour 1 twice, and by the player of colour 6: %.2f, %.2f and %.2f dB\n", level[0], level[1], level[2]);
            check (takes[0] == takes[1] && takes[0] != takes[2] && std::abs (level[0] - level[2]) < 4.0,
                   "Heard: a player plays the note as before, another player plays it another way, and no more than 4 dB apart");
        }

        // p) A slur is two notes that overlap, however short they are. A short note that begins while the note before
        //    it in its colour is nearly over is bowed on, and so is one that follows a short stroke; the notes of a
        //    chord, which begin together, stay the strokes they are; and so do short notes that only touch.
        {
            using Stroke = AcousticArticulation;
            ReadingParams rp; rp.players = 1; rp.alone = true; rp.shortPlays = (int) ShortPlays::staccato;
            StringReader reader;
            const auto alone = reader.down (rp, 67, 0.6f, 0, 0.12f), under = reader.down (rp, 69, 0.6f, 0, 0.12f, true);
            check (alone.stroke == (int) Stroke::staccato && under.stroke == (int) Stroke::sustain,
                   "the reader: a short note is a short stroke, and the same note under the end of the one before it is bowed");

            EngineParameters p = oneViolin();
            p.layers.acAutoShort = (int) ShortPlays::staccato;
            // (what is drawn: at seconds, for seconds, key; the stroke the last note of each must get)
            struct Drawn { double at, lasts; int key; };
            const Drawn slurred[]  = { { 0.0, 0.60, 67 }, { 0.55, 0.20, 69 }, { 0.70, 0.20, 71 } };      // long, then two short ones under it
            const Drawn fromShort[] = { { 0.0, 0.20, 67 }, { 0.15, 0.20, 69 } };                           // a short stroke, and a note under its end
            const Drawn chord[]    = { { 0.0, 0.15, 67 }, { 0.0, 0.15, 71 }, { 0.0, 0.15, 74 } };          // three that begin together
            const Drawn touching[] = { { 0.0, 0.15, 67 }, { 0.15, 0.15, 69 } };                            // one ends where the next begins
            int got[4] = {}, restarts = 0; double step = 0.0;
            const auto play = [&] (const Drawn* notes, int count, int which)
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L ((size_t) (1.2 * kSampleRate) / 16 * 16), R (L.size());
                bool last = false;
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    const double now = (double) at / kSampleRate, next = (double) (at + 16) / kSampleRate;
                    for (int i = 0; i < count; ++i)
                    {
                        if (notes[i].at >= now && notes[i].at < next)
                        {
                            NoteExpression x; x.colour = 0; x.lasts = (float) notes[i].lasts;
                            e->noteOn (i + 1, notes[i].key, 0.6f, x);
                            last = i == count - 1;
                        }
                        const double ends = notes[i].at + notes[i].lasts;
                        if (ends >= now && ends < next) e->noteOff (i + 1);
                    }
                    e->render (L.data() + at, R.data() + at, 16);
                    if (last) { got[which] = e->getStrokeNow (0); last = false; }
                }
                restarts += e->getRecoveryCount();
                for (size_t i = 1; i < L.size(); ++i) step = std::max (step, (double) std::abs (L[i] - L[i - 1]));
            };
            play (slurred, 3, 0); play (fromShort, 2, 1); play (chord, 3, 2); play (touching, 2, 3);
            std::printf ("  short notes drawn under the one before: stroke %d; under a short stroke: %d; a chord: %d; touching: %d (0 is the bow, 1 staccato); largest step %.3f\n",
                         got[0], got[1], got[2], got[3], step);
            check (got[0] == (int) Stroke::sustain && got[1] == (int) Stroke::sustain && got[2] == (int) Stroke::staccato && got[3] == (int) Stroke::staccato
                   && restarts == 0 && step < 0.2,
                   "Heard: overlapping short notes are bowed on, also after a short stroke; a chord and touching notes are short strokes; no click");
        }

        // q) How a bowed note lands, and what a player alone does with the fingers. A loud held note begins with the
        //    noise of the hair and a shade over its level, a soft one hardly, a note inside a slur not at all, and a
        //    quick note has less of it than a long one; the bow's steady noise falls as the note gets louder. A slur
        //    of a player alone is a finger put down: a third of a semitone of the way at most, unless the slide is
        //    carried. A fiddle cuts a repeated note and rolls a long one. A tremolo that is read
        //    begins under itself with strokes less deep.
        {
            using Stroke = AcousticArticulation;
            ReadingParams rp; rp.players = 1; rp.alone = true; rp.human = 0.5f;
            float hiss[4] = {}, lands[4] = {}, rosin[2] = {};
            auto bows = rp; bows.shortPlays = (int) ShortPlays::bowed;       // (a quick note that is bowed, not a short stroke)
            {
                StringReader reader;
                for (int i = 0; i < 40; ++i)
                {
                    const auto loud = reader.down (rp, 67, 0.95f, 0, 1.0f), soft = reader.down (rp, 67, 0.3f, 0, 1.0f),
                               quick = reader.down (bows, 67, 0.95f, 0, 0.27f), slurred = reader.down (rp, 69, 0.95f, 0, 1.0f, true);
                    const NoteReading* all[4] = { &loud, &soft, &quick, &slurred };
                    for (int k = 0; k < 4; ++k) { hiss[k] += all[k]->begins.hiss / 40.0f; lands[k] += all[k]->lands / 40.0f; }
                    rosin[0] = loud.rosin; rosin[1] = soft.rosin;
                    for (int t = 0; t < 100; ++t) reader.advance (0.01f, 0u);
                }
            }
            std::printf ("  a bow lands: a loud note with %.1f times the noise of its start and %.1f dB over, a soft one %.1f and %.1f, a quick loud one %.1f and %.1f, a slurred one %.1f and %.1f\n",
                         hiss[0], lands[0], hiss[1], lands[1], hiss[2], lands[2], hiss[3], lands[3]);
            check (hiss[0] > 4.0f && lands[0] > 2.5f && hiss[1] < 2.2f && lands[1] < 0.3f, "A loud held note lands with the noise of the hair and over its level, a soft one hardly");
            check (hiss[2] > 1.5f && hiss[2] < 0.85f * hiss[0] && lands[2] < 0.85f * lands[0] && std::abs (hiss[3] - 1.0f) < 1.0e-3f && lands[3] == 0.0f, "a quick note has less of it than a long one, and a note inside a slur none");
            check (rosin[0] < 0.5f * rosin[1], "the steady noise of the bow falls as the note gets louder");

            // Heard: the first 40 ms of a loud note of one violin are noisier, against their level, than the held note
            EngineParameters p = oneViolin();
            double startNoise = 0.0, heldNoise = 0.0; int restarts = 0;
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L ((size_t) (1.2 * kSampleRate) / 16 * 16), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    if (at == 0) { NoteExpression x; x.colour = 0; x.lasts = 1.0f; e->noteOn (1, 69, 0.95f, x); }
                    e->render (L.data() + at, R.data() + at, 16);
                }
                restarts = e->getRecoveryCount();
                // (noise: what is left above 6 kHz of the second difference, against the level of the stretch)
                const auto share = [&] (double from, double to)
                {
                    double all = 0.0, high = 0.0;
                    for (size_t i = (size_t) (from * kSampleRate) + 2; i < (size_t) (to * kSampleRate); ++i)
                    {
                        const double d = (double) L[i] - 2.0 * L[i - 1] + L[i - 2];
                        all += (double) L[i] * L[i]; high += d * d;
                    }
                    return 10.0 * std::log10 ((high + 1.0e-20) / (all + 1.0e-20));
                };
                startNoise = share (0.0, 0.04); heldNoise = share (0.6, 1.0);
                bool finite = true;
                for (const float v : L) finite = finite && std::isfinite (v);
                check (finite && restarts == 0, "a note that lands is sound all the way, and nothing starts anew");
            }
            std::printf ("  one violin, a loud A4: the top of its first 40 ms is %.1f dB against their level, of the held note %.1f dB\n", startNoise, heldNoise);
            check (startNoise > heldNoise + 4.0, "Heard: the start of a loud note has the noise of the hair, the held note has not");

            // the fingers of a player alone
            {
                StringReader reader;
                float most = 0.0f, longest = 0.0f; int carried = 0;
                for (int i = 0; i < 200; ++i)
                {
                    auto r = reader.down (rp, 74, 0.6f, 0, 0.6f);
                    reader.glides (r, 7.0f, rp);
                    if (r.glideLate > 0.0f) { ++carried; continue; }
                    most = std::max (most, std::abs (r.glideFrom)); longest = std::max (longest, r.glideSeconds);
                }
                auto desk = rp; desk.players = 6; desk.alone = false;
                auto d = reader.down (desk, 74, 0.6f, 0, 0.6f);
                reader.glides (d, 7.0f, desk);
                std::printf ("  a fifth slurred by one player: %.2f semitones of the way are heard at most, in %.0f ms at most; %d of 200 were carried; a desk: %.2f semitones\n",
                             most, 1000.0f * longest, carried, std::abs (d.glideFrom));
                check (most <= 0.34f && longest <= 0.034f && carried > 0 && carried < 100, "A slur of a player alone is a finger put down, and only a slide that is carried is heard");
                check (std::abs (d.glideFrom) > 1.0f, "a desk slides as it did");
            }
            {
                auto fiddle = rp; fiddle.frills = 1.0f; fiddle.shortPlays = (int) ShortPlays::bowed;
                auto plain = rp; plain.frills = 0.5f;
                StringReader reader, other;
                int cuts = 0, rolls = 0, none = 0; bool within = true;
                for (int i = 0; i < 60; ++i)
                {
                    const auto before = reader.down (fiddle, 67, 0.6f, 0, 0.25f), again = reader.down (fiddle, 67, 0.6f, 0, 0.25f), longNote = reader.down (fiddle, 71, 0.6f, 0, 0.6f);
                    (void) before;
                    const auto asWritten = other.down (plain, 67, 0.6f, 0, 0.6f);
                    if (again.flicks[0].lasts > 0.0f && again.flicks[0].at == 0.0f) ++cuts;
                    if (longNote.flicks[0].lasts > 0.0f && longNote.flicks[1].lasts > 0.0f && longNote.flicks[1].semis < 0.0f) ++rolls;
                    if (asWritten.flicks[0].lasts == 0.0f && asWritten.flicks[1].lasts == 0.0f) ++none;
                    for (const auto& f : longNote.flicks) within = within && f.lasts < 0.04f && std::abs (f.semis) <= 2.0f && (f.lasts == 0.0f || longNote.flicksAt (f.at + 0.5f * f.lasts) == f.semis);
                    for (int t = 0; t < 30; ++t) { reader.advance (0.01f, 0u); other.advance (0.01f, 0u); }
                }
                std::printf ("  a fiddle, sixty times a short note and a long one: %d cuts, %d rolls; with Frills halfway %d of 60 notes have neither\n", cuts, rolls, none);
                // (a fiddle's upslide: from a half step under, quicker on a quick note, never in a straight line; some long notes fall)
                int slides = 0, falls = 0; float quickFor = 0.0f, slowFor = 0.0f; bool halfStep = true, bent = true;
                for (int i = 0; i < 200; ++i)
                {
                    const auto leant = reader.down (fiddle, 62 + i % 5, 0.9f, 0, i % 2 == 0 ? 0.18f : 0.7f);
                    if (leant.slideFor > 0.0f)
                    {
                        ++slides; (i % 2 == 0 ? quickFor : slowFor) = std::max (i % 2 == 0 ? quickFor : slowFor, leant.slideFor);
                        halfStep = halfStep && leant.slideFrom <= -0.8f && leant.slideFrom >= -1.0f && leant.flicksAt (0.0f) == leant.slideFrom && leant.flicksAt (leant.slideFor) == 0.0f;
                        bent     = bent && std::abs (leant.flicksAt (0.5f * leant.slideFor) - 0.5f * leant.slideFrom) > 0.08f;
                    }
                    if (leant.fallFor > 0.0f) { ++falls; bent = bent && std::abs (leant.flicksAt (leant.fallAt + leant.fallFor) + 1.0f) < 0.01f; }
                    for (int t = 0; t < 30; ++t) reader.advance (0.01f, 0u);
                }
                std::printf ("  a fiddle, 200 leant-on notes: %d slide up from a half step (a quick note in %.0f ms at most, a long one in %.0f), %d fall at their end\n", slides, 1000.0f * quickFor, 1000.0f * slowFor, falls);
                check (slides > 80 && halfStep && bent && quickFor < 0.08f && slowFor > 0.1f && falls > 3, "a fiddle slides up from a half step, quickly on a quick note and never in a straight line, and some long notes fall");
                check (cuts >= 40 && rolls >= 2 && rolls <= 50 && none == 60 && within, "A fiddle cuts notes and rolls long ones with a flick of a finger, and only a fiddle");
            }
            {
                auto desk = rp; desk.players = 6; desk.alone = false; desk.lanes[1] = (int) StrokeLane::tremolo;
                auto still = desk; still.human = 0.0f;
                StringReader reader, other;
                (void) reader.down (desk, 62, 0.5f, 0, 4.0f);
                for (int t = 0; t < 300; ++t) reader.advance (0.005f, 2u);
                (void) reader.down (desk, 69, 0.5f, 0, 3.0f);
                const auto shakes = reader.down (desk, 62, 0.5f, 1, 2.0f), written = other.down (still, 62, 0.5f, 1, 2.0f);
                std::printf ("  a tremolo that is read: stroke %d, its strokes %.2f as deep, %.1f dB at first; at Human 0 %.2f and %.1f dB\n", shakes.stroke, shakes.begins.shake, shakes.lands, written.begins.shake, written.lands);
                check (shakes.stroke == (int) Stroke::tremolo && shakes.begins.shake < 0.8f && shakes.lands < -4.0f && written.begins.shake == 1.0f && written.lands == 0.0f,
                       "A tremolo that is read begins under itself with strokes less deep, and at Human 0 as it is written");
            }
            {
                // What was heard on the phrases and is measured there: a soft held note
                // keeps its bow weight, a low note of a player alone has little of the bow's noise and does not overshoot,
                // a quick note is played together and at once, a read tremolo is bright, a fiddle slides into long notes.
                auto desk = rp; desk.players = 6; desk.alone = false;
                StringReader reader;
                (void) reader.down (desk, 60, 0.7f, 0, 0.15f);
                for (int t = 0; t < 100; ++t) reader.advance (0.005f, 0u);                  // (the pluck is let go: nothing is held)
                const auto comes = reader.down (desk, 72, 0.5f, 1, 4.0f);
                for (int t = 0; t < 800; ++t) reader.advance (0.005f, 0u);
                const auto alone = reader.down (desk, 72, 0.5f, 1, 4.0f);                   // (nobody has played for four seconds)
                check (std::abs (comes.attack - alone.attack) < 0.25f, "A part that comes in after plucks is there as soon as one that begins alone");
                StringReader a, b, c;
                auto still = desk; still.human = 0.0f;
                const auto soft = a.down (still, 69, 0.3f, 0, 2.0f), loud = a.down (still, 69, 1.0f, 0, 2.0f), softStroke = a.down (still, 69, 0.3f, 0, 0.1f);
                std::printf ("  a held A4 of a desk: Bow %+.2f soft and %+.2f loud; a short stroke %+.2f\n", soft.bow, loud.bow, softStroke.bow);
                check (soft.bow > loud.bow + 0.15f && softStroke.bow < 0.0f, "A soft held note keeps its bow weight, a soft short stroke is as it was");
                auto one = rp; one.human = 0.0f;
                const auto low = b.down (one, 48, 0.95f, 0, 2.0f), high = b.down (one, 76, 0.95f, 0, 2.0f);
                std::printf ("  one player, loud: C3 has %.2f of the noise and begins %+.1f dB, E5 %.2f and %+.1f dB\n", low.rosin, low.lands, high.rosin, high.lands);
                check (low.rosin < 0.5f * high.rosin && low.lands < 0.0f && high.lands > 0.0f && low.attack > high.attack + 0.02f, "The lowest notes of a player alone have little of the bow's noise, do not overshoot and take their time");
                auto bows = desk; bows.shortPlays = (int) ShortPlays::bowed;
                const auto quick = c.down (bows, 67, 0.7f, 0, 0.12f), slow = c.down (bows, 69, 0.7f, 0, 0.8f);
                std::printf ("  a quick bowed note of a desk: the players %.2f as far apart, in %.0f ms; a long one %.2f\n", quick.apart, 1000.0f * quick.attack, slow.apart);
                check (quick.apart < 0.3f && slow.apart == 1.0f && quick.attack < 0.005f && quick.late == 0.0f, "A quick bowed note is played together and at once");
                auto shaking = desk; shaking.lanes[1] = (int) StrokeLane::tremolo;
                const auto softShake = c.down (shaking, 62, 0.3f, 1, 2.0f), loudShake = c.down (shaking, 64, 0.95f, 1, 2.0f);
                check (loudShake.begins.bright > 2.0f && softShake.begins.bright > 1.5f * loudShake.begins.bright && softShake.lands < loudShake.lands - 3.0f && softShake.level < 1.0f,
                       "A tremolo that is read is bright, and a soft one more so and longer on its way in");
                auto fiddle = rp; fiddle.frills = 1.0f; fiddle.shortPlays = (int) ShortPlays::bowed;
                StringReader f;
                int longSlides = 0, shortSlides = 0;
                for (int i = 0; i < 100; ++i)
                {
                    if (f.down (fiddle, 62 + i % 7, 0.6f, 0, 1.2f).slideFor > 0.0f) ++longSlides;
                    for (int t = 0; t < 30; ++t) f.advance (0.01f, 0u);
                    if (f.down (fiddle, 64 + i % 5, 0.6f, 0, 0.15f).slideFor > 0.0f) ++shortSlides;
                    for (int t = 0; t < 30; ++t) f.advance (0.01f, 0u);
                }
                std::printf ("  a fiddle at a plain velocity: %d of 100 long notes are slid into, %d of 100 short ones\n", longSlides, shortSlides);
                check (longSlides > 50 && shortSlides < 25, "A fiddle slides into the notes that have room for it, whatever the velocity");
                // Staccato, marked: short notes as Staccato has them, a longer one is marked, a slurred or a very long one is bowed.
                {
                    auto fast = desk; fast.shortPlays = (int) ShortPlays::marked;
                    auto plainly = desk; plainly.shortPlays = (int) ShortPlays::staccato;
                    StringReader k, l;
                    const auto eighth = k.down (fast, 67, 0.7f, 0, 0.2f), quarter = k.down (fast, 69, 0.7f, 0, 0.6f), whole = k.down (fast, 71, 0.7f, 0, 2.5f);
                    const auto softly = k.down (fast, 72, 0.45f, 0, 0.6f);
                    const auto before = l.down (plainly, 69, 0.7f, 0, 0.6f);
                    check (eighth.stroke == (int) Stroke::staccato && quarter.stroke == (int) Stroke::marcato && whole.stroke == (int) Stroke::sustain && softly.stroke == (int) Stroke::sustain && before.stroke == (int) Stroke::sustain,
                           "Staccato, marked: a short note is a staccato, a longer one is marked, a long one and a soft one are bowed; Staccato alone marks nothing");
                }
                // A section whose Legato glide is over three quarters means its slides; below that, and alone, players slur as before.
                {
                    auto soul = desk; soul.glide = 0.85f; soul.human = 0.5f;
                    auto plain = soul; plain.glide = 0.75f;
                    int slid = 0, plainly = 0; float longest = 0.0f;
                    StringReader k, l;
                    for (int i = 0; i < 40; ++i)
                    {
                        auto a = k.down (soul, 60, 0.7f, 0, 1.0f);  k.glides (a, 4.0f, soul);
                        auto b = l.down (plain, 60, 0.7f, 0, 1.0f); l.glides (b, 4.0f, plain);
                        slid += a.glideOwn && a.glideFrom == 4.0f && a.glideSeconds > 0.08f ? 1 : 0; plainly += b.glideOwn || b.glideSeconds > 0.12f ? 1 : 0; longest = std::max (longest, a.glideSeconds);
                        for (int t = 0; t < 30; ++t) { k.advance (0.01f, 0u); l.advance (0.01f, 0u); }
                    }
                    std::printf ("  a desk, forty slurs of a third: at Legato glide 85 %% %d are slides that every player makes alone, all the way and in more than 80 ms (the longest %.0f ms), at 75 %% %d\n", slid, 1000.0f * longest, plainly);
                    check (slid >= 36 && plainly < 12 && longest < 0.4f, "A section with Legato glide over three quarters slides into every slurred note, and below that as players slur");
                }
                // The bowed string (BowedString.h): it speaks on every key at every sample rate, under a light, a plain and a heavy
                // bow, near the bridge and far from it, and after a turn of the bow it swings evenly again.
                {
                    auto string = std::make_unique<BowedStrings>();
                    const auto square = [] (double v) { return v * v; };
                    const auto inDb   = [] (float v) { return 20.0f * std::log10 (v + 1.0e-9f); };
                    float softest = 9.0f, loudest = 0.0f, roughest = 0.0f; bool finite = true; int tried = 0, usual = 0, thin = 0;
                    for (const float rate : { 88200.0f, 96000.0f, 192000.0f })
                        for (int key = 28; key <= 100; key += 6)
                            for (const float place : { 0.06f, 0.08f, 0.1f, BowedStrings::kFarthest })
                                for (const float weight : { BowedStrings::lightest (place), std::max (BowedStrings::kWeight, BowedStrings::lightest (place)), BowedStrings::kMostWeight })
                                {
                                    const int period = (int) std::lround (rate / midiNoteToHz ((float) key));       // (whole steps, so that one swing can be laid over the next)
                                    string->setRate (rate); string->start (0, (float) period); string->aim (0, (float) period, place);
                                    float speed = 0.0f; const float gains = 1.0f / (0.014f * rate);
                                    std::vector<float> y ((size_t) (0.6f * rate));
                                    for (size_t i = 0; i < y.size(); ++i)
                                    {
                                        speed += clampf ((i < y.size() / 2 ? 1.0f : -1.0f) - speed, -gains, gains);
                                        y[i] = 2.0f * place * string->step (1, speed, weight * (0.32f + 0.68f * std::abs (speed))).sum();
                                        finite = finite && std::isfinite (y[i]);
                                    }
                                    double sum = 0.0, all = 0.0, off = 0.0; const size_t from = y.size() - (size_t) (0.1f * rate), count = y.size() - from;
                                    for (size_t i = from; i < y.size(); ++i) sum += y[i];
                                    for (size_t i = from; i < y.size(); ++i) { all += square (y[i] - sum / (double) count); off += square (y[i] - y[i - (size_t) period]); }
                                    const float level = (float) std::sqrt (all / (double) count);
                                    softest = std::min (softest, level); loudest = std::max (loudest, level); ++tried; if (place > 0.075f) { ++usual; thin += level < 0.36f ? 1 : 0; }
                                    if (weight == BowedStrings::kWeight && place > 0.08f && key >= 40) roughest = std::max (roughest, (float) std::sqrt (0.5 * off / std::max (1.0e-12, all)));
                                }
                    std::printf ("  the bowed string, %d ways: from %.1f to %.1f dB; 0.2 s after a turn of the bow one swing differs from the next by at most %.1f dB; %d of %d away from the bridge slip twice a swing\n", tried, inDb (softest), inDb (loudest), inDb (roughest), thin, usual);
                    check (finite && softest > 0.2f && loudest < 1.2f && 50 * thin <= usual && roughest < 0.4f, "The bowed string speaks on every key, under every bow, at every sample rate, and swings evenly after a turn");
                }
                // Tremolo: how hard a tremolo shakes is the player's to set. Body: at nothing a box is as it was built,
                // turned up its wide dip and hill stand where the recorded instrument has them.
                auto gently = shaking; gently.shakes = 0.0f;
                auto hard = shaking;   hard.shakes = 2.0f;
                StringReader g, h, m;
                const auto shimmer = g.down (gently, 64, 0.95f, 1, 2.0f), apart = h.down (hard, 64, 0.95f, 1, 2.0f), usual = m.down (shaking, 64, 0.95f, 1, 2.0f);
                check (shimmer.begins.bright == 0.0f && apart.begins.bright > 1.9f * usual.begins.bright && usual.begins.bright > 2.0f, "Tremolo: a shimmer has none of the brightness of the strokes, at the most it is twice as much");
                const int cellos = 1, dipAt = 2 + AcousticBodies::kPeaks;
                const auto built = AcousticBodies::design (cellos, 0, 0.0f, 0.0f, 1.0f), same = AcousticBodies::design (cellos, 0, 0.0f, 0.0f, 1.0f, 0.0f), more = AcousticBodies::design (cellos, 0, 0.0f, 0.0f, 1.0f, 1.0f);
                bool asBuilt = true;
                for (size_t i = 0; i < built.size(); ++i) asBuilt = asBuilt && built[i].hz == same[i].hz && built[i].gainDb == same[i].gainDb && built[i].q == same[i].q;
                std::printf ("  the cello's box: its dip at %.0f Hz %+.1f dB and its hill at %.0f Hz %+.1f dB; with Body %.0f Hz %+.1f dB and %.0f Hz %+.1f dB\n",
                             built[(size_t) dipAt].hz, built[(size_t) dipAt].gainDb, built[(size_t) dipAt + 1].hz, built[(size_t) dipAt + 1].gainDb,
                             more[(size_t) dipAt].hz, more[(size_t) dipAt].gainDb, more[(size_t) dipAt + 1].hz, more[(size_t) dipAt + 1].gainDb);
                check (asBuilt && more[(size_t) dipAt].hz > 1.3f * built[(size_t) dipAt].hz && more[(size_t) dipAt + 1].gainDb > built[(size_t) dipAt + 1].gainDb + 3.0f,
                       "Body: at nothing a box is as it was built; turned up, the cello's dip and hill stand higher");
            }
        }
    }

    //==========================================================================
    if (section ("33", "What every instance does all the time, and the engine as the plugin runs it"))
    {
        auto sameBits = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            long different = a.size() == b.size() ? 0 : 1;
            for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) if (std::memcmp (&a[i], &b[i], sizeof (float)) != 0) ++different;
            return different;
        };

        // ---- The limiter keeps the least gain of its look-ahead from sample to sample. The plain way reads the whole
        //      window through for every sample (as it did up to 0.8.0): both must give the same samples, bit for bit.
        {
            struct Plain
            {
                std::vector<float> delayL, delayR, history;
                size_t pos = 0;
                float  gain = 1.0f, attack = 0.0f, release = 0.0f;
                void prepare (float sr)
                {
                    const int ahead = std::max (1, (int) std::lround (0.0015f * sr));
                    delayL.assign ((size_t) ahead + 1, 0.0f); delayR = delayL; history.assign ((size_t) ahead + 1, 1.0f);
                    attack = std::exp (-4.6f / (float) ahead); release = std::exp (-1.0f / (0.150f * sr));
                    pos = 0; gain = 1.0f;
                }
                void process (float* l, float* r, int n, float ceilingDb)
                {
                    const float  ceiling = dbToGain (ceilingDb);
                    const size_t len = delayL.size();
                    for (int i = 0; i < n; ++i)
                    {
                        const float peak = std::max (std::abs (l[i]), std::abs (r[i])), required = peak > ceiling ? ceiling / peak : 1.0f;
                        history[pos] = required; delayL[pos] = l[i]; delayR[pos] = r[i];
                        float target = 1.0f;
                        for (float h : history) target = std::min (target, h);
                        const float coef = target < gain ? attack : release;
                        gain = target + coef * (gain - target);
                        const size_t read = (pos + 1) % len;
                        l[i] = clampf (delayL[read] * gain, -ceiling, ceiling);
                        r[i] = clampf (delayR[read] * gain, -ceiling, ceiling);
                        pos = read;
                    }
                }
            };
            constexpr int kKinds = 8;
            const long total = (long) (6.0 * kSampleRate);
            long different = 0;
            double plainSeconds = 1.0e9, nowSeconds = 1.0e9;
            Random dice (33);
            for (const float sr : { 48000.0f, 44100.0f, 96000.0f })
                for (int kind = 0; kind < kKinds; ++kind)
                {
                    std::vector<float> l ((size_t) total), r ((size_t) total);
                    float phase = 0.0f;
                    for (long i = 0; i < total; ++i)
                    {
                        const double t = (double) i / (double) sr;
                        float level = 0.0f;
                        switch (kind)
                        {
                            case 0:  level = 0.3f; break;                                                // never over the ceiling
                            case 1:  level = 3.0f; break;                                                // always
                            case 2:  level = std::fmod (t, 1.0) < 0.5 ? 4.0f : 0.0f; break;                // bursts and silence
                            case 3:  level = 2.0f * (float) std::exp (-3.0 * std::fmod (t, 2.0)); break;  // falls through it
                            case 4:  level = 0.05f + 2.0f * (float) (std::fmod (t, 3.0) / 3.0); break;      // rises through it
                            case 5:  level = i % 97 == 0 ? 30.0f : 0.2f; break;                           // lone spikes
                            case 6:  level = 1.0f + 0.5f * dice.nextBipolar(); break;                     // around it
                            default: level = std::fmod (t, 2.0) < 1.0 ? 1.5f : 0.0f; break;
                        }
                        phase += 220.0f / sr; phase -= std::floor (phase);
                        l[(size_t) i] = level * (kind == 6 ? dice.nextBipolar() : std::sin (kTwoPi * phase));
                        r[(size_t) i] = level * (kind == 5 ? dice.nextBipolar() : std::sin (kTwoPi * phase * 1.5f + 0.3f));
                    }
                    if (kind == 7)      // (and what is no number at all, too large, too small, or nothing with a sign)
                    {
                        l[1000] = std::numeric_limits<float>::quiet_NaN(); r[2000] = std::numeric_limits<float>::infinity(); l[3000] = -std::numeric_limits<float>::infinity();
                        r[4000] = std::numeric_limits<float>::quiet_NaN(); l[5000] = 1.0e30f; r[6000] = 1.0e-30f; l[7000] = -0.0f;
                    }
                    const float ceilings[3] = { -0.1f, -6.0f, -0.5f };
                    for (int go = 0; go < 2; ++go)
                    {
                        SoftLimiter now;  now.prepare (sr);
                        Plain plain;      plain.prepare (sr);
                        auto a = l, b = r, c = l, d = r;
                        const auto t0 = std::chrono::steady_clock::now();
                        for (long at = 0; at + kControlBlock <= total; at += kControlBlock) plain.process (a.data() + at, b.data() + at, kControlBlock, ceilings[(at / 48000 / 2) % 3]);
                        const auto t1 = std::chrono::steady_clock::now();
                        for (long at = 0; at + kControlBlock <= total; at += kControlBlock) now.process (c.data() + at, d.data() + at, kControlBlock, ceilings[(at / 48000 / 2) % 3]);
                        const auto t2 = std::chrono::steady_clock::now();
                        if (go == 0)
                        {
                            different += sameBits (a, c) + sameBits (b, d);
                            // (and after a reset in the middle of its work)
                            now.reset(); plain.prepare (sr);
                            auto e = l, f = r, g = l, h = r;
                            plain.process (e.data(), f.data(), 4000, -0.1f); now.process (g.data(), h.data(), 4000, -0.1f);
                            different += sameBits (e, g) + sameBits (f, h);
                        }
                        if (sr == 48000.0f && kind < 2) { plainSeconds = std::min (plainSeconds, std::chrono::duration<double> (t1 - t0).count()); nowSeconds = std::min (nowSeconds, std::chrono::duration<double> (t2 - t1).count()); }
                    }
                }
            std::printf ("  the limiter: %ld samples different from the plain way; 6 s cost %.2f ms the plain way and %.2f ms now\n", different, 1000.0 * plainSeconds, 1000.0 * nowSeconds);
            check (different == 0, "The limiter: the same samples as reading its whole look-ahead through for every sample (never, always and now and then over the ceiling, spikes, no numbers; three sample rates; after a reset)");
            check (nowSeconds < 0.5 * plainSeconds, "The limiter: less than half the work of the plain way");
        }

        // ---- The string body keeps what its seven filters count with for as long as Body, Size and Brightness stand
        //      still. The plain way works them out before every block: the same samples, bit for bit.
        {
            struct Plain
            {
                float z1[StringBody::kNumSections][2] = {}, z2[StringBody::kNumSections][2] = {};
                void process (const StringBodyParams& p, float sr, float* l, float* r, int n)
                {
                    const auto sections = StringBody::design (p);
                    for (int i = 0; i < StringBody::kNumSections; ++i)
                    {
                        const auto& sec = sections[(size_t) i];
                        const float A = std::pow (10.0f, sec.gainDb / 40.0f);
                        float g = std::tan (kPi * clampf (sec.hz, 10.0f, sr * 0.45f) / sr), k = 1.0f / sec.q;
                        float m0 = 1.0f, m1 = 0.0f, m2 = 0.0f;
                        switch (sec.kind)
                        {
                            case StringBody::Kind::highpass:  m1 = -k; m2 = -1.0f; break;
                            case StringBody::Kind::bell:      k = 1.0f / (sec.q * A); m1 = k * (A * A - 1.0f); break;
                            case StringBody::Kind::lowShelf:  g /= std::sqrt (A); m1 = k * (A - 1.0f); m2 = A * A - 1.0f; break;
                            case StringBody::Kind::highShelf: g *= std::sqrt (A); m0 = A * A; m1 = k * (1.0f - A) * A; m2 = 1.0f - A * A; break;
                        }
                        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                        float* channel[2] = { l, r };
                        for (int c = 0; c < 2; ++c)
                        {
                            float s1 = z1[i][c], s2 = z2[i][c];
                            float* x = channel[c];
                            for (int j = 0; j < n; ++j)
                            {
                                const float v3 = x[j] - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
                                s1 = 2.0f * v1 - s1;
                                s2 = 2.0f * v2 - s2;
                                x[j] = m0 * x[j] + m1 * v1 + m2 * v2;
                            }
                            z1[i][c] = s1; z2[i][c] = s2;
                        }
                    }
                }
            };
            long different = 0;
            int  stood = 0, moved = 0;
            Random dice (34);
            for (const float sr : { 48000.0f, 44100.0f })
            {
                StringBody now;
                now.prepare (48000.0f);                        // (what it kept for another sample rate must not be used)
                { float l[kControlBlock] = {}, r[kControlBlock] = {}; now.process ({ 0.6f, 0.35f, 0.5f }, l, r, kControlBlock); }
                now.prepare (sr);
                Plain plain;
                const int blocks = (int) (8.0 * sr / kControlBlock);
                std::vector<float> a, b, c, d;
                StringBodyParams p { 0.6f, 0.35f, 0.5f }, before = p;
                float phase = 0.0f;
                for (int block = 0; block < blocks; ++block)
                {
                    const double t = block * kControlBlock / (double) sr;
                    // two seconds as they are, two with every setting on its way, then steps now and then, back to the first ones, and silence
                    if (t >= 2.0 && t < 4.0) { p.body = 0.6f + 0.2f * (float) (t - 2.0); p.size = 0.35f + 0.3f * (float) (t - 2.0); p.brightness = 0.5f - 0.2f * (float) (t - 2.0); }
                    else if (t >= 4.0 && t < 6.0 && block % 97 == 0) { p.body = dice.nextUnipolar(); p.size = dice.nextUnipolar(); p.brightness = dice.nextUnipolar(); }
                    else if (t >= 6.0) p = { 0.6f, 0.35f, 0.5f };
                    (p.body == before.body && p.size == before.size && p.brightness == before.brightness ? stood : moved) += 1;
                    before = p;
                    float l[kControlBlock], r[kControlBlock];
                    for (int j = 0; j < kControlBlock; ++j)
                    {
                        phase += 196.0f / sr; phase -= std::floor (phase);
                        const float loud = t < 7.0 ? 0.3f : 0.0f;                       // (the last second: nothing comes in, the filters ring out)
                        l[j] = loud * (2.0f * phase - 1.0f + 0.2f * dice.nextBipolar());
                        r[j] = loud * (1.0f - 2.0f * phase + 0.2f * dice.nextBipolar());
                    }
                    float l2[kControlBlock], r2[kControlBlock];
                    std::copy (l, l + kControlBlock, l2); std::copy (r, r + kControlBlock, r2);
                    now.process (p, l, r, kControlBlock);
                    plain.process (p, sr, l2, r2, kControlBlock);
                    a.insert (a.end(), l, l + kControlBlock);   b.insert (b.end(), r, r + kControlBlock);
                    c.insert (c.end(), l2, l2 + kControlBlock); d.insert (d.end(), r2, r2 + kControlBlock);
                }
                different += sameBits (a, c) + sameBits (b, d);
            }
            std::printf ("  the string body: %ld samples different from the plain way, over %d blocks whose settings stood and %d whose settings had moved\n", different, stood, moved);
            check (different == 0 && stood > 1000 && moved > 1000, "The string body: the same samples as working its filters out before every block, with the settings standing, moving and stepping, at two sample rates");
        }

        // ---- The grains: the layer reads only as far as its last grain that is under way. None may ever be beyond that.
        {
            GranularLayer layer;
            layer.prepare ((float) kSampleRate, 0x51u);
            GranularParams gp;
            Random dice (35);
            bool reads = true;
            int  most = 0, runsDry = 0, comesBack = 0;
            float phase = 0.0f;
            double heard = 0.0;
            const int blocks = (int) (40.0 * kSampleRate / kControlBlock);
            for (int block = 0; block < blocks; ++block)
            {
                const double t = block * kControlBlock / kSampleRate;
                // settings on the move: short and long grains, few and so many that the pool is full; every eight seconds two without new grains
                if (block % 300 == 0) { gp.grainSeconds = 0.02f + 0.5f * dice.nextUnipolar(); gp.overlap = 1.0f + 40.0f * dice.nextUnipolar(); gp.pitchSemis = -12.0f + 24.0f * dice.nextUnipolar(); gp.positionSeconds = 0.1f + dice.nextUnipolar(); }
                const bool spawns = std::fmod (t, 8.0) < 6.0;
                if (t > 20.0 && t < 20.01) layer.reset();                                          // (in the middle of its work)
                float l[kControlBlock], r[kControlBlock], outL[kControlBlock] = {}, outR[kControlBlock] = {};
                for (int j = 0; j < kControlBlock; ++j) { phase += 330.0f / (float) kSampleRate; phase -= std::floor (phase); l[j] = r[j] = 0.4f * std::sin (kTwoPi * phase); }
                layer.setParameters (gp);
                layer.process (l, r, outL, outR, kControlBlock, spawns);
                reads = reads && layer.readsEveryGrain();
                const int underWay = layer.grainsUnderWay();
                most = std::max (most, underWay);
                if (! spawns && underWay == 0) ++runsDry;
                if (spawns && underWay > 0 && std::fmod (t, 8.0) < 0.5) ++comesBack;
                for (int j = 0; j < kControlBlock; ++j) heard += (double) outL[j] * outL[j] + (double) outR[j] * outR[j];
            }
            std::printf ("  the grains: at most %d of %d under way; %d blocks with none, %d blocks in which they came back\n", most, GranularLayer::kMaxGrains, runsDry, comesBack);

            // The table a grain fades in and out by: whatever its length, it reads no place beyond the table's end.
            // (At its last sample a grain can come out at the very end of the table through rounding, and reads the
            // place after that as well: so the table has two places behind its end, and some lengths do get there.)
            int furthest = 0;
            long atTheEnd = 0;
            for (int n = 64; n <= 400000; ++n)
            {
                const float whole = (float) n;
                float below = whole, above = whole;
                for (int step = 0; step < 3; ++step)
                {
                    for (const float len : { below, above, whole + 0.25f * (float) (step + 1) })
                    {
                        const int place = GranularLayer::lastTablePlace (len);
                        furthest = std::max (furthest, place);
                        if (place == GranularLayer::kWindowSize + 1) ++atTheEnd;
                    }
                    below = std::nextafter (below, 0.0f);
                    above = std::nextafter (above, 1.0e9f);
                }
            }
            std::printf ("  the fade table of the grains: the furthest place read is %d of %d, and %ld of the lengths tried read that far\n", furthest, GranularLayer::kTablePlaces, atTheEnd);
            check (furthest == GranularLayer::kWindowSize + 1 && furthest < GranularLayer::kTablePlaces && atTheEnd > 0, "The grains: no length of a grain reads beyond the end of the table it fades by");
            check (reads && most == GranularLayer::kMaxGrains && runsDry > 100 && comesBack > 100 && heard > 1.0, "The grains: none is ever under way beyond the place the layer reads to, with a full pool, none at all, a reset, and when they come back");
        }

        // ---- The engine as the plugin runs it: denormal numbers off (Tests/DenormalsOff.h). Every other test plays it
        //      with them on. What there is to hear must be the same, sample for sample, and nothing may go wrong when
        //      a tail has died away to exactly nothing.
        if (jousimies::DenormalsOff::works)
        {
            struct Take { std::vector<float> l, r; int restarts = 0; };
            auto play = [] (const EngineParameters& patch, bool asThePlugin, double tail)
            {
                std::unique_ptr<jousimies::DenormalsOff> off;
                if (asThePlugin) off = std::make_unique<jousimies::DenormalsOff>();
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate);
                e->setParameters (patch, true);
                Take take;
                const int chord[] = { 48, 55, 60, 64, 72 };
                for (int k = 0; k < 5; ++k) e->noteOn ((NoteKey) (k + 1), chord[k], 0.5f + 0.1f * (float) k);
                render (*e, 1.5, take.l, take.r);
                for (int k = 0; k < 5; ++k) e->noteOff ((NoteKey) (k + 1));
                render (*e, tail, take.l, take.r);
                for (int k = 0; k < 3; ++k) e->noteOn ((NoteKey) (k + 11), chord[k] + 2, 0.7f);      // (and out of that silence)
                render (*e, 1.0, take.l, take.r);
                for (int k = 0; k < 3; ++k) e->noteOff ((NoteKey) (k + 11));
                render (*e, 2.0, take.l, take.r);
                take.restarts = e->getRecoveryCount();
                return take;
            };
            auto fromFactory = [] (const std::string& name)
            {
                for (const auto& p : factoryBank()) if (p.name == name) return presets::parametersFrom (p.text);
                std::printf ("  !! no factory preset called %s\n", name.c_str());
                ++failures;
                return EngineParameters {};
            };
            auto dry = measurementPreset();
            dry.engineA.ampRelease = 0.05f;
            struct Case { const char* name; EngineParameters patch; double tail; };
            const std::vector<Case> cases = { { "a dry string machine", dry, 4.0 }, { "Solina Strings 77", loadPreset ("Solina Strings 77"), 8.0 }, { "Pizzicato Machine", loadPreset ("Pizzicato Machine"), 6.0 },
                                              { "Frozen Cathedral", loadPreset ("Frozen Cathedral"), 6.0 }, { "TEST FX Chain", loadPreset ("TEST FX Chain"), 6.0 },
                                              { "Violins and Aahs", fromFactory ("Violins and Aahs"), 5.0 }, { "Full String Orchestra", fromFactory ("Full String Orchestra"), 5.0 },
                                              { "Elven Snow", fromFactory ("Elven Snow"), 5.0 }, { "Cathedral of Voices", fromFactory ("Cathedral of Voices"), 5.0 } };
            bool same = true, whole = true;
            long small = 0, silentAtTheEnd = 0;
            for (const auto& c : cases)
            {
                const Take tests = play (c.patch, false, c.tail), plugin = play (c.patch, true, c.tail);
                long loud = 0, tiny = 0, noNumber = 0;
                for (const auto* pair : { &tests.l, &tests.r })
                {
                    const auto& a = *pair; const auto& b = pair == &tests.l ? plugin.l : plugin.r;
                    for (size_t i = 0; i < a.size(); ++i)
                    {
                        if (! std::isfinite (b[i])) ++noNumber;
                        if (std::memcmp (&a[i], &b[i], sizeof (float)) == 0) continue;
                        (std::abs (a[i]) > 1.0e-30f || std::abs (b[i]) > 1.0e-30f ? loud : tiny) += 1;
                    }
                }
                // (the last tenth of a second of the first tail)
                const size_t endOfTail = (size_t) ((1.5 + c.tail) * kSampleRate);
                bool silent = true;
                for (size_t i = endOfTail - 4800; i < endOfTail; ++i) silent = silent && plugin.l[i] == 0.0f && plugin.r[i] == 0.0f;
                std::printf ("  %-22s %ld samples differ where there is something to hear, %ld where there is not; restarts %d and %d; %s at the end of its tail\n",
                             c.name, loud, tiny, tests.restarts, plugin.restarts, silent ? "exactly silent" : "not yet nothing");
                same  = same && loud == 0;
                whole = whole && noNumber == 0 && tests.restarts == 0 && plugin.restarts == 0;
                small += tiny;
                silentAtTheEnd += silent ? 1 : 0;
            }
            check (same, "As the plugin runs it: the same samples as in every other test, wherever there is something to hear (nine sounds, their tails, and notes out of the silence)");
            check (whole, "As the plugin runs it: no restart, and never a sample that is no number");
            check (small > 0 && silentAtTheEnd >= 2, "As the plugin runs it: a tail dies away to exactly nothing, where the tests go on counting with numbers too small to hear");

            // What an instance costs when nothing is played, and with eight keys held: the least of several goes, in turn.
            {
                const jousimies::DenormalsOff asThePlugin;
                const auto patch = loadPreset ("Solina Strings 77");
                const auto loads = costs ({ patch, patch }, 3.0, [n = 0] (JousimiesEngine& e, int block) mutable { if (block == 0) { if (n++ % 2 == 1) eightKeys (e, 0); } },
                                          [] (const std::vector<double>& least) { return least[0] < 3.0; });
                std::printf ("  Solina Strings 77 as the plugin runs it: silent %.2f %%, eight keys held %.2f %% of one core\n", loads[0], loads[1]);
                check (loads[0] < 5.0, "A silent instance costs under 5 % of one core on this machine");
                check (loads[0] < loads[1], "A silent instance costs less than one that plays");
            }
        }
        else std::printf ("  (this computer cannot switch denormal numbers off: the engine is not played as the plugin runs it)\n");
    }

    // =========================================================================
    // 34. Intelligent strings (1.0.0): the players of the Acoustic engine read the notes (AcousticReading.h). First what a
    //     note is read as, before anything sounds; then what is heard of it.
    // =========================================================================
    if (section ("34", "Intelligent strings: the players read the notes"))
    {
        using Stroke = AcousticArticulation;
        const auto called = [] (int stroke) { return stroke >= 0 && stroke < (int) Stroke::count ? kAcousticArticulationNames[stroke] : "nothing"; };
        const int kPizzicato = (int) Stroke::pizzicato, kSpiccato = (int) Stroke::spiccato, kStaccato = (int) Stroke::staccato, kSustain = (int) Stroke::sustain,
                  kTremolo = (int) Stroke::tremolo, kHarmonics = (int) Stroke::harmonics, kSnap = (int) Stroke::snapPizzicato;
        const auto within = [] (double value, double of, double by) { return std::abs (value - of) <= by; };

        // a) The colour that reads by itself, where the host says how long a note is: its length chooses the stroke, its
        //    velocity between a pluck and a bounced bow.
        {
            ReadingParams rp;
            const auto one = [&rp] (float lasts, float velocity127, int colour = 0, int midi = 69)
            {
                StringReader reader;
                return reader.down (rp, midi, velocity127 / 127.0f, colour, lasts);
            };
            struct Row { float lasts, velocity; int stroke; };
            const Row rows[] = { { 0.06f, 30, kPizzicato }, { 0.10f, 63, kPizzicato }, { 0.10f, 64, kSpiccato }, { 0.10f, 120, kSpiccato }, { 0.149f, 40, kPizzicato },
                                 { 0.151f, 40, kStaccato }, { 0.30f, 60, kStaccato }, { 0.399f, 110, kStaccato },
                                 { 0.401f, 60, kSustain }, { 0.8f, 20, kSustain }, { 1.19f, 90, kSustain }, { 1.2f, 60, kSustain }, { 4.0f, 127, kSustain } };
            bool right = true;
            for (const auto& row : rows)
            {
                const auto r = one (row.lasts, row.velocity);
                if (r.stroke != row.stroke) { right = false; std::printf ("  !! %.3f s at velocity %.0f is read as %s\n", row.lasts, row.velocity, called (r.stroke)); }
            }
            check (right, "Auto: under 150 ms a soft note is plucked and a hard one bounced, under 400 ms it is a staccato, from there on it is bowed");

            const auto medium = one (0.8f, 60), whole = one (2.0f, 60), softWhole = one (2.0f, 30), softMedium = one (0.8f, 30);
            check (medium.vibDelay == 0.3f && medium.vibGrows == 0.3f && medium.arc == 0.0f && whole.arc == StringReader::kArc && whole.vibGrows == 0.9f
                   && within (whole.vibDeep / medium.vibDeep, StringReader::kVibratoGrown / StringReader::kVibratoSlight, 1.0e-4),
                   "Auto: a note under 1.2 s has a slight vibrato after 300 ms, a longer one the whole bow and a vibrato that grows for 0.9 s");
            check (within (softWhole.attack, 2.0 * softMedium.attack, 1.0e-6) && one (2.0f, 80).attack == one (0.8f, 80).attack,
                   "Auto: a long note with a soft key swells in twice as slowly, one with a hard key does not");

            rp.sense = 0.25f; const int lower  = one (0.1f, 40).stroke;
            rp.sense = 0.75f; const int higher = one (0.1f, 90).stroke;
            rp.sense = 0.5f;
            check (lower == kSpiccato && higher == kPizzicato, "Stroke sensitivity: the velocity under which a very short note is plucked");

            rp.sixteenth = 15.0f / 70.0f;  const int slow = one (0.2f, 40).stroke;                                           // (70 beats a minute: a sixteenth lasts 214 ms)
            rp.sixteenth = 15.0f / 120.0f; const int usual = one (0.2f, 40).stroke;                                          // (120: 125 ms, and it stays at 150)
            rp.sixteenth = 15.0f / 40.0f;  const int slower = one (0.24f, 40).stroke, notOver = one (0.26f, 40).stroke;      // (40: 375 ms, and it stays at 250)
            rp.sixteenth = 0.0f;
            check (slow == kPizzicato && usual == kStaccato && slower == kPizzicato && notOver == kStaccato, "In a slow song a note under a sixteenth is very short too, up to 250 ms");

            const auto plain = one (0.3f, 60), hammered = one (0.3f, 90);
            std::printf ("  a staccato of 0.2 / 0.3 / 0.39 s has Length %.2f / %.2f / %.2f; hammered (velocity 90) %.2f, and the bow %.3f firmer\n",
                         one (0.2f, 60).length, plain.length, one (0.39f, 60).length, hammered.length, hammered.bow - Dynamics::at (Dynamics::kBow, 90.0f));
            check (within (plain.length, StringReader::staccatoLength (0.3f, 0.5f), 1.0e-6) && one (0.39f, 60).length > plain.length + 0.05f && plain.length > one (0.2f, 60).length + 0.1f,
                   "A staccato is as long as its note");
            check (within (hammered.length - plain.length, StringReader::kHammeredLonger, 1.0e-6) && within (hammered.bow - Dynamics::at (Dynamics::kBow, 90.0f), StringReader::kHammeredFirmer, 1.0e-6)
                   && one (0.3f, 75).length == plain.length && one (0.3f, 76).length > plain.length,
                   "From velocity 76 on a staccato is hammered: firmer, and a tenth longer (what stands in for a martele)");

            // (frills that are read off the note itself)
            const int touched = one (2.0f, 12, 0, 84).stroke, lowDown = one (2.0f, 12, 0, 72).stroke, notSoft = one (2.0f, 24, 0, 84).stroke, notLong = one (1.0f, 12, 0, 84).stroke;
            const auto slid = one (2.0f, 60), struck = one (2.0f, 90), shorter = one (0.8f, 60);
            rp.frills = 0.0f;
            const auto bare = one (2.0f, 60); const int untouched = one (2.0f, 20, 0, 84).stroke;
            rp.frills = 0.5f;
            check (touched == kHarmonics && lowDown == kSustain && notSoft == kSustain && notLong == kSustain && untouched == kSustain,
                   "Frills: a long note from G5 up with a very soft key is a harmonic, and no other one");
            check (slid.frill == (int) AcousticFrill::scoop && within (slid.frillAmount, 0.3, 1.0e-6) && struck.frill == 0 && shorter.frill == 0 && bare.frill == 0,
                   "Frills: a long note after a rest slides in from below, unless its key is struck hard");
            {
                StringReader reader;
                reader.down (rp, 67, 0.5f, 0, 0.5f); reader.advance (0.5f, 1u << 1); reader.advance (0.1f, 0);
                const auto next = reader.down (rp, 69, 0.5f, 0, 2.0f);
                check (next.frill == 0, "and not where the colour has only just played");
            }
            {
                const auto before = [&rp] (int grace, float graceLasts, int graceColour)
                {
                    StringReader reader;
                    reader.down (rp, grace, 0.45f, graceColour, graceLasts); reader.advance (0.0625f, 1u << (graceColour + 1));
                    return reader.down (rp, 69, 0.3f, 0, 1.4f).graceOf;
                };
                check (before (68, 0.06f, 0) == 68 && before (71, 0.06f, 0) == 71 && before (66, 0.06f, 0) == -1 && before (68, 0.3f, 0) == -1 && before (68, 0.06f, 1) == -1,
                       "Frills: a very short note a step away, just before a longer one of its colour, is its grace note");
            }
        }

        // b) The same pitch again, more than six times a second: a tremolo from the second note on. In one colour only.
        {
            ReadingParams rp;
            const auto run = [&rp] (float every, float lasts, int colours = 1)
            {
                StringReader reader; int tremolos = 0;
                for (int k = 0; k < 8; ++k)
                {
                    const auto r = reader.down (rp, 76, 0.6f, k % colours, lasts);
                    tremolos += r.stroke == kTremolo && r.again ? 1 : 0;
                    reader.advance (every, 0);
                }
                return tremolos;
            };
            std::printf ("  eight E5 in a row, of 0.1 s: every 125 ms %d are a tremolo, every 150 ms %d, every 180 ms %d; held notes %d; two colours in turn %d; where nobody knows their length %d\n",
                         run (0.125f, 0.1f), run (0.15f, 0.1f), run (0.18f, 0.1f), run (0.125f, 0.5f), run (0.125f, 0.1f, 2), run (0.125f, 0.0f));
            check (run (0.125f, 0.1f) == 7 && run (0.15f, 0.1f) == 7 && run (0.125f, 0.0f) == 7, "Auto: one pitch more than six times a second is a tremolo from the second note on");
            check (run (0.18f, 0.1f) == 0 && run (0.125f, 0.5f) == 0 && run (0.125f, 0.1f, 2) == 0, "and not when it is slower, when the notes are held, or when two colours play it in turn");
        }

        // c) Every other colour plays its stroke whatever the length of the note; velocity shapes it all the same.
        {
            ReadingParams rp; bool forced = true;
            for (int colour = 1; colour <= 9; ++colour)
                for (const float lasts : { 0.0f, 0.1f, 0.3f, 2.0f })
                    for (const float velocity : { 30.0f, 90.0f })
                    {
                        StringReader reader;
                        forced = forced && reader.down (rp, 69, velocity / 127.0f, colour, lasts).stroke == strokeOfLane (rp.lanes[colour]);
                    }
            check (forced, "A colour with a stroke of its own plays it, whatever the length of the note");

            StringReader reader;
            const auto softPluck = reader.down (rp, 69, 40.0f / 127.0f, 4, 0.5f),  hardPluck = reader.down (rp, 69, 110.0f / 127.0f, 4, 0.5f);
            const auto softBow   = reader.down (rp, 69, 20.0f / 127.0f, 1, 2.0f),  hardBow   = reader.down (rp, 69, 120.0f / 127.0f, 1, 2.0f);
            const auto softShort = reader.down (rp, 69, 30.0f / 127.0f, 2, 0.3f),  hardShort = reader.down (rp, 69, 100.0f / 127.0f, 2, 0.3f);
            std::printf ("  the colour that bows: velocity 20 puts the bow %+.2f of Position and brings it in over %.0f ms, velocity 120 %+.2f and %.1f ms\n",
                         softBow.position, 1000.0f * softBow.attack, hardBow.position, 1000.0f * hardBow.attack);
            check (softPluck.stroke == kPizzicato && hardPluck.stroke == kSnap, "there too: a pluck snaps from velocity 106 on");
            check (softBow.position < hardBow.position - 0.1f && hardBow.position > 0.15f && softBow.attack > 0.08f && hardBow.attack < 0.025f && softBow.rosin > 0.9f && hardBow.rosin < 0.5f,
                   "a soft bow is slow and further from the bridge, a hard one bites at the bridge and holds the string: less of its noise");
            check (hardShort.length > softShort.length && hardShort.bow > softShort.bow + 0.1f, "and a staccato is hammered by a hard key");

            // (the colours can be given other strokes; a note that has no colour reads by itself whatever they say)
            rp.lanes[0] = (int) StrokeLane::pizzicato; rp.lanes[4] = (int) StrokeLane::automatic;
            StringReader other;
            const auto first = other.down (rp, 69, 0.5f, 0, 2.0f), fifth = other.down (rp, 69, 0.5f, 4, 2.0f), none = other.down (rp, 69, 0.5f, -1, 2.0f);
            check (first.stroke == kPizzicato && fifth.stroke == kSustain && none.stroke == kSustain && none.part == 0 && first.part == 1 && fifth.part == 5,
                   "The colours can be given other strokes, and a note without a colour reads by itself");
        }

        // d) The four dynamics: what the velocity of a key does to the bow. One step harder is never another instrument.
        {
            const auto ms = [] (float v) { return Dynamics::at (Dynamics::kAttackMs, v); };
            bool falls = true; float widest = 0.0f;
            for (int v = 2; v <= 127; ++v)
            {
                falls  = falls && ms ((float) v) <= ms ((float) v - 1.0f);
                widest = std::max (widest, ms ((float) v - 1.0f) - ms ((float) v));
                for (const auto* row : { &Dynamics::kPosition, &Dynamics::kBow, &Dynamics::kVibDeep, &Dynamics::kStartHiss, &Dynamics::kLandsDb })
                    falls = falls && Dynamics::at (*row, (float) v) >= Dynamics::at (*row, (float) v - 1.0f);
                // (the bow's steady noise goes the other way: a firm bow holds the string)
                falls = falls && Dynamics::at (Dynamics::kRosin, (float) v) <= Dynamics::at (Dynamics::kRosin, (float) v - 1.0f);
            }
            std::printf ("  the bow comes in over %.0f / %.0f ms at velocity 1 / 32, %.1f / %.1f at 39 / 72, %.1f / %.1f at 79 / 102, %.1f / %.1f at 109 / 127; the most that one velocity changes: %.1f ms\n",
                         ms (1), ms (32), ms (39), ms (72), ms (79), ms (102), ms (109), ms (127), widest);
            check (ms (1) == 150.0f && ms (32) >= 90.0f && ms (39) <= 60.0f && ms (72) >= 45.0f && ms (79) <= 38.0f && ms (102) >= 28.0f && ms (109) <= 22.0f && ms (127) == 16.0f,
                   "The four dynamics: the bow comes in over 150 to 95 ms (pp), 60 to 45 (mp, mf), 38 to 28 (f) and 22 to 16 (ff)");
            check (falls && widest < 7.0f, "and from one velocity to the next nothing jumps: the dynamics go over into each other");
            check (Dynamics::at (Dynamics::kPosition, 20.0f) < 0.0f && Dynamics::at (Dynamics::kPosition, 60.0f) == 0.0f && Dynamics::at (Dynamics::kPosition, 120.0f) > 0.2f
                   && Dynamics::at (Dynamics::kVibDeep, 20.0f) < 0.3f && Dynamics::at (Dynamics::kRosin, 90.0f) < 0.8f,
                   "pp is over the fingerboard with hardly a vibrato, mf as the sound is set, f has less of the bow's noise, ff sits at the bridge");
        }

        // e) Notes that do not go on from one another: the bow goes down and up in turn, in every colour by itself, an up-bow
        //    1.5 dB softer. A chord is one stroke, and after a rest the bow begins down again.
        {
            ReadingParams rp; StringReader reader;
            const auto bowedNote = [&] (int colour, int midi, float lasts, float restAfter)
            {
                const auto r = reader.down (rp, midi, 0.5f, colour, lasts);
                reader.advance (lasts, 1u << (colour + 1)); reader.advance (restAfter, 0);
                return r;
            };
            int goes[6]; float levels[6];
            for (int k = 0; k < 3; ++k) { const auto r = bowedNote (0, 60 + 2 * k, 0.45f, 0.15f); goes[k] = r.bowGoes; levels[k] = r.level; }
            const auto other = reader.down (rp, 72, 0.5f, 1, 0.45f);                              // (another colour comes in: its bow is its own)
            for (int k = 3; k < 5; ++k) { const auto r = bowedNote (0, 60 + 2 * k, 0.45f, 0.15f); goes[k] = r.bowGoes; levels[k] = r.level; }
            reader.advance (1.0f, 0);
            const auto rested = bowedNote (0, 72, 0.45f, 0.15f);
            const auto low = reader.down (rp, 60, 0.5f, 0, 0.45f); reader.advance (0.01f, 1u << 1);
            const auto high = reader.down (rp, 64, 0.5f, 0, 0.45f);
            std::printf ("  five notes of one colour: bows %+d %+d %+d %+d %+d (an up-bow at %.2f of the level), another colour between them %+d, after a second of rest %+d, a chord %+d %+d\n",
                         goes[0], goes[1], goes[2], goes[3], goes[4], levels[1], other.bowGoes, rested.bowGoes, low.bowGoes, high.bowGoes);
            check (goes[0] == 1 && goes[1] == -1 && goes[2] == 1 && goes[3] == -1 && goes[4] == 1 && within (levels[1], dbToGain (StringReader::kUpBowDb), 1.0e-6) && levels[0] == 1.0f,
                   "Detached notes: down-bow and up-bow in turn, the up-bow 1.5 dB softer");
            check (other.bowGoes == 1 && rested.bowGoes == 1 && low.bowGoes == high.bowGoes && low.bowGoes == -1,
                   "every colour has a bow of its own, after a rest it begins down again, and a chord is one stroke");
        }

        // f) Intonation, in cents. Natural (50 %): the leading note and the major third of the key 8 high, a soloist 4 high,
        //    a fast run up to 7.5 either way, every colour with a middle of its own. Expressive (100 %): 16, 8, 15. Perfect: nothing.
        {
            ReadingParams rp;
            const auto after = [&rp] (std::initializer_list<int> scale, int midi, int colour = 0, int* key = nullptr)
            {
                StringReader reader;
                for (const int n : scale) { reader.down (rp, n, 0.5f, colour, 0.5f); reader.advance (0.5f, 0); }
                const auto r = reader.down (rp, midi, 0.5f, colour, 0.5f);
                if (key != nullptr) *key = reader.keyNow();
                return r;
            };
            const std::initializer_list<int> cMajor = { 60, 62, 64, 65, 67, 69, 71, 72 }, aMinor = { 57, 59, 60, 62, 64, 65, 68, 69 };
            float cents[3][6]; int keys[2] = { -1, -1 };
            for (int k = 0; k < 3; ++k)
            {
                rp.intonation = 0.5f * (float) k;
                cents[k][0] = after (cMajor, 71, 0, &keys[0]).cents;    // the leading note of C major
                cents[k][1] = after (cMajor, 64).cents;                 // its third
                cents[k][2] = after (cMajor, 67).cents;                 // its fifth
                cents[k][3] = after (cMajor, 60).cents;                 // the keynote
                cents[k][4] = after (aMinor, 68, 0, &keys[1]).cents;    // the leading note of A minor
                cents[k][5] = after (aMinor, 60).cents;                 // its third, a minor one
            }
            std::printf ("  after a scale of C major (key heard: %d) B / E / G / C are played %+.0f / %+.0f / %+.0f / %+.0f cents at Natural, %+.0f / %+.0f / %+.0f / %+.0f at Expressive; in A minor (%d) G# %+.0f and C %+.0f\n",
                         keys[0], cents[1][0], cents[1][1], cents[1][2], cents[1][3], cents[2][0], cents[2][1], cents[2][2], cents[2][3], keys[1], cents[1][4], cents[1][5]);
            check (keys[0] == 0 && keys[1] == 21, "The key of the music is heard from what is played: C major, A minor");
            check (cents[1][0] == 8.0f && cents[1][1] == 8.0f && cents[1][2] == 0.0f && cents[1][3] == 0.0f && cents[1][4] == 8.0f && cents[1][5] == 0.0f,
                   "Intonation, Natural: the leading note and the major third are 8 cents high, keynote, fifth and a minor third where they are");
            check (cents[2][0] == 16.0f && cents[2][1] == 16.0f && cents[2][2] == 0.0f && cents[2][4] == 16.0f, "Expressive: 16 cents");
            bool perfect = true;
            for (int i = 0; i < 6; ++i) perfect = perfect && cents[0][i] == 0.0f;

            // a soloist, the colours, and how a note begins
            rp.intonation = 0.5f; rp.alone = true;
            const float soloNatural = after ({}, 67).cents;
            rp.intonation = 1.0f;
            const float soloExpressive = after ({}, 67).cents;
            rp.alone = false;
            bool centres = true;
            for (int k = 1; k <= 2; ++k)
                for (int colour = 0; colour < 16; ++colour)
                {
                    rp.intonation = 0.5f * (float) k;
                    centres = centres && within (after ({}, 67, colour).cents, StringReader::kCentre[colour] * (k == 1 ? 1.0f : 1.5f), 1.0e-5);
                }
            rp.intonation = 0.5f; const auto natural    = after ({}, 67, 5);
            rp.intonation = 1.0f; const auto expressive = after ({}, 67, 5);
            rp.intonation = 0.0f; rp.alone = true;
            const auto exact = after (cMajor, 71, 5);
            rp.alone = false;
            std::printf ("  a soloist %+.0f and %+.0f cents; the sixth colour %+.1f and %+.1f; a note begins %.2f and %.2f of 10 to 25 cents off, a desk tunes %.1f and %.1f of 3 to 6 cents off its middle, the vibrato sits %.0f and %.0f cents under the note\n",
                         soloNatural, soloExpressive, natural.cents, expressive.cents, natural.settles, expressive.settles, natural.tuned, expressive.tuned, natural.vibUnder, expressive.vibUnder);
            check (soloNatural == 4.0f && soloExpressive == 8.0f && centres, "a soloist plays 4 and 8 cents over the others, and every colour has a middle of its own, up to 4 and 6 cents off");
            check (within (natural.settles, 0.7, 1.0e-6) && expressive.settles == 1.0f && natural.tuned == 1.0f && expressive.tuned == 2.0f && natural.vibUnder == 5.0f && expressive.vibUnder == 10.0f,
                   "a note begins 7 to 17 cents off and then 10 to 25, a desk tunes 3 to 6 cents off its middle and then 6 to 12, the vibrato sits 5 and then 10 cents under the note");
            check (perfect && exact.cents == 0.0f && exact.settles == 0.0f && exact.tuned == 0.0f && exact.vibUnder == 0.0f, "Perfect: every note where the keyboard has it, from its first moment");

            // a run (three pitches: no key is heard from them), ten notes a second and three
            float most[3] = {}, slowMost = 0.0f; bool same = true;
            for (int k = 1; k <= 2; ++k)
            {
                rp.intonation = 0.5f * (float) k;
                StringReader fast, again, slow;
                const int run[3] = { 60, 62, 67 };
                for (int i = 0; i < 90; ++i)
                {
                    const float c = fast.down (rp, run[i % 3], 0.5f, 0, 0.09f).cents;
                    same = same && c == again.down (rp, run[i % 3], 0.5f, 0, 0.09f).cents;
                    fast.advance (0.1f, 0); again.advance (0.1f, 0);
                    if (i >= 2) most[k] = std::max (most[k], std::abs (c));
                    slowMost = std::max (slowMost, std::abs (slow.down (rp, run[i % 3], 0.5f, 0, 0.25f).cents));
                    slow.advance (0.3f, 0);
                }
            }
            std::printf ("  a run of ten notes a second strays up to %.1f cents at Natural and %.1f at Expressive; one of three notes a second %.1f\n", most[1], most[2], slowMost);
            check (most[1] > 5.0f && most[1] <= 7.5f && most[2] > 10.0f && most[2] <= 15.0f && slowMost == 0.0f, "a fast run strays up to 7.5 and then 15 cents either way, a slow one not at all");
            check (same, "and the same notes are played the same way every time");
        }

        // g) Vibrato: when it begins and how deep it gets. Vibrato delay is the time at mp; a hard key begins sooner, a soft one
        //    later, within 250 to 600 ms. No vibrato gets wider than 36 cents, and a pluck has none.
        {
            ReadingParams rp;
            const auto one = [&rp] (float velocity127, float lasts = 2.0f, int colour = 0) { StringReader reader; return reader.down (rp, 69, velocity127 / 127.0f, colour, lasts); };
            const float depth = 15.0f;                                                             // (cents either way that Vibrato 50 % stands for)
            std::printf ("  a long note at Vibrato 50 %% and Vibrato delay 400 ms: velocity 20 begins after %.0f ms and gets %.1f cents deep, 60 %.0f ms and %.1f, 90 %.0f ms and %.1f, 120 %.0f ms and %.1f\n",
                         1000.0f * one (20).vibDelay, depth * one (20).vibDeep, 1000.0f * one (60).vibDelay, depth * one (60).vibDeep,
                         1000.0f * one (90).vibDelay, depth * one (90).vibDeep, 1000.0f * one (120).vibDelay, depth * one (120).vibDeep);
            check (within (one (56).vibDelay, 0.4, 0.005) && one (20).vibDelay > 0.55f && one (120).vibDelay < 0.3f && depth * one (20).vibDeep < 5.0f
                   && depth * one (60).vibDeep > 9.0f && depth * one (60).vibDeep < 13.0f && depth * one (120).vibDeep > 15.0f && depth * one (120).vibDeep < 20.0f,
                   "Vibrato: after 400 ms at mp, sooner and deeper for a hard key (11 to 18 cents), late and hardly there at pp");
            bool kept = true;
            for (const float delay : { 0.25f, 0.4f, 0.6f })
                for (const float knob : { 0.2f, 0.5f, 1.0f })
                    for (int v = 1; v <= 127; v += 7)
                    {
                        rp.vibDelay = delay; rp.vibrato = knob;
                        const auto r = one ((float) v);
                        const float cents = (knob <= 0.5f ? 30.0f * knob : 15.0f + 22.0f * (knob - 0.5f)) * r.vibDeep;
                        kept = kept && r.vibDelay >= 0.25f && r.vibDelay <= 0.6f && cents <= StringReader::kVibratoMost + 1.0e-3f;
                    }
            rp.vibDelay = 0.4f; rp.vibrato = 0.5f;
            check (kept, "it never begins before 250 ms or after 600, and never gets wider than 36 cents");
            check (one (60, 0.1f).vibDeep == 0.0f && one (60, 0.3f).vibDeep == 0.0f && one (60, 2.0f, 4).vibDeep == 0.0f && one (60, 2.0f, 9).vibDeep == 0.0f && one (60, 2.0f, 5).vibDeep > 0.0f,
                   "and a plucked string, a short bow or the wood of the bow has none");
        }

        // ---- What is heard ---------------------------------------------------------------------------------------------
        // What is played: keys with a colour and, where the host knows it, a length; bends; all at their times.
        struct Ev { double at; int type; int key; int note; float velocity; int colour; float lasts; float value; };       // type 0 a key down, 1 up, 2 its bend
        std::unique_ptr<JousimiesEngine> last;                                   // (the engine of the phrase that was played last, to ask it things)
        std::vector<NoteReading> readings;                                       // (what every key down was read as, in their order)
        int mostVoices = 0;                                                      // (and the most voices that sounded at once)
        const auto perform = [&] (const EngineParameters& p, std::vector<Ev> evs, double seconds, std::vector<float>& L, std::vector<float>& R,
                                  const std::function<void (JousimiesEngine&, double)>& tick = {})
        {
            last = std::make_unique<JousimiesEngine>();
            auto& e = *last;
            e.prepare (kSampleRate); e.setParameters (p, true);
            std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
            const size_t total = (size_t) (seconds * kSampleRate) / (size_t) kControlBlock * (size_t) kControlBlock;
            L.assign (total, 0.0f); R.assign (total, 0.0f);
            readings.clear(); mostVoices = 0;
            size_t next = 0;
            for (size_t at = 0; at < total; at += (size_t) kControlBlock)
            {
                const double t = (double) at / kSampleRate;
                for (; next < evs.size() && evs[next].at <= t + 1.0e-9; ++next)
                {
                    const auto& ev = evs[next];
                    if (ev.type == 0)
                    {
                        NoteExpression x; x.colour = ev.colour; x.lasts = ev.lasts; x.pitchBendSemis = ev.value;
                        e.noteOn ((NoteKey) ev.key, ev.note, ev.velocity, x);
                        const PerNoteVoice* newest = nullptr;
                        for (const auto& v : e.getVoices()) if (v.isActive() && (newest == nullptr || v.getAge() > newest->getAge())) newest = &v;
                        readings.push_back (newest != nullptr ? newest->getReading() : NoteReading {});
                    }
                    else if (ev.type == 1) e.noteOff ((NoteKey) ev.key);
                    else e.setNotePitchBend ((NoteKey) ev.key, ev.value);
                }
                if (tick) tick (e, t);
                e.render (L.data() + at, R.data() + at, kControlBlock);
                mostVoices = std::max (mostVoices, e.getNumActiveVoices());
            }
            return e.getRecoveryCount();
        };
        const auto keyDown = [] (double at, int key, int midi, float velocity, int colour = 0, float lasts = 0.0f) { return Ev { at, 0, key, midi, velocity, colour, lasts, 0.0f }; };
        const auto keyUp   = [] (double at, int key) { return Ev { at, 1, key, 0, 0.0f, 0, 0.0f, 0.0f }; };
        const auto bendTo  = [] (double at, int key, float semitones) { return Ev { at, 2, key, 0, 0.0f, 0, 0.0f, semitones }; };
        // a note of the piano roll: the host says how long it is when it begins, and lets it go when that is over
        const auto written = [&] (std::vector<Ev>& evs, double at, int key, int midi, float velocity, int colour, double lasts)
        {
            evs.push_back (keyDown (at, key, midi, velocity, colour, (float) lasts)); evs.push_back (keyUp (at + lasts, key));
        };
        // and one that is played: nobody knows how long the key will stay down
        const auto played = [&] (std::vector<Ev>& evs, double at, int key, int midi, float velocity, int colour, double held)
        {
            evs.push_back (keyDown (at, key, midi, velocity, colour)); evs.push_back (keyUp (at + held, key));
        };
        // The pitch around a moment, as a note of the keyboard with its cents: the lag at which the sound is most like itself
        // (the first such lag, not an octave under it).
        const auto pitchAt = [] (const std::vector<float>& x, double t, double lowestHz = 150.0, double highestHz = 1500.0, double window = 0.03)
        {
            const long from = (long) ((t - 0.5 * window) * kSampleRate), n = (long) (window * kSampleRate);
            const int first = (int) (kSampleRate / highestHz), lastLag = (int) (kSampleRate / lowestHz);
            if (from < 0 || from + n + lastLag + 2 >= (long) x.size()) return 0.0;
            std::vector<double> like ((size_t) lastLag + 2, 0.0);
            for (int lag = first - 1; lag <= lastLag + 1; ++lag)
            {
                double both = 0.0, a = 0.0, b = 0.0;
                for (long i = 0; i < n; ++i) { const double u = x[(size_t) (from + i)], v = x[(size_t) (from + i + lag)]; both += u * v; a += u * u; b += v * v; }
                like[(size_t) lag] = both / std::sqrt (a * b + 1.0e-30);
            }
            double best = -1.0, bestLag = 0.0;
            for (int lag = first; lag <= lastLag; ++lag)
                if (like[(size_t) lag] > like[(size_t) lag - 1] && like[(size_t) lag] >= like[(size_t) lag + 1] && like[(size_t) lag] > best + 0.02)
                {
                    const double y0 = like[(size_t) lag - 1], y1 = like[(size_t) lag], y2 = like[(size_t) lag + 1];
                    best = y1; bestLag = lag + 0.5 * (y0 - y2) / (y0 - 2.0 * y1 + y2);
                }
            return bestLag > 0.0 ? 69.0 + 12.0 * std::log2 (kSampleRate / bestLag / 440.0) : 0.0;
        };
        // The largest step from one sample to the next over a stretch: a click is a step that the tone itself never takes.
        const auto roughest = [] (const std::vector<float>& x, double from, double to)
        {
            double worst = 0.0;
            for (size_t i = (size_t) (from * kSampleRate) + 1; i < (size_t) (to * kSampleRate) && i < x.size(); ++i) worst = std::max (worst, (double) std::abs (x[i] - x[i - 1]));
            return worst;
        };
        // How long after a moment the sound is so many dB under what it was just before it, in seconds (20 ms at a time).
        const auto goneAfter = [&] (const std::vector<float>& L, const std::vector<float>& R, double at, double dB)
        {
            const double before = levelDb (L, R, at - 0.02, at);
            for (double t = at; t + 0.02 < (double) L.size() / kSampleRate; t += 0.005)
                if (levelDb (L, R, t, t + 0.02) < before - dB) return t - at;
            return 99.0;
        };
        const auto reads = [] (EngineParameters p) { p.layers.acIntelligent = true; return p; };
        const auto desk = reads (bowed (kViolins)), soloist = reads (steady (kViolins));

        // h) The colour that reads by itself, in sound. A4 on the violins, its length known: a pluck is loudest at once and
        //    rings on after its key; a staccato is over with its note; a long soft note takes its time to come in.
        {
            struct One { const char* name; float lasts, velocity; int stroke; };
            const One ones[] = { { "0.1 s, soft", 0.1f, 0.3f, kPizzicato }, { "0.1 s, hard", 0.1f, 0.8f, kSpiccato }, { "0.3 s", 0.3f, 0.5f, kStaccato },
                                 { "0.8 s", 0.8f, 0.5f, kSustain }, { "2 s, soft", 2.0f, 0.25f, kSustain }, { "2 s, hard", 2.0f, 0.9f, kSustain } };
            bool right = true; int recoveries = 0;
            double loudestAt[6], rings[6], comesIn[6];
            for (int k = 0; k < 6; ++k)
            {
                std::vector<Ev> evs; std::vector<float> L, R;
                written (evs, 0.1, 1, 69, ones[k].velocity, 0, ones[k].lasts);
                recoveries += perform (desk, evs, 3.6, L, R);
                right = right && readings.size() == 1 && readings[0].stroke == ones[k].stroke;
                double top = -200.0; loudestAt[k] = 0.0;
                for (double t = 0.1; t < 3.4; t += 0.005) { const double l = levelDb (L, R, t, t + 0.02); if (l > top) { top = l; loudestAt[k] = t - 0.1; } }
                rings[k]   = levelDb (L, R, 0.1 + ones[k].lasts + 0.15, 0.1 + ones[k].lasts + 0.17) - top;
                comesIn[k] = levelDb (L, R, 0.14, 0.18) - levelDb (L, R, 0.7, 0.9);
                std::printf ("  %-12s %-10s loudest %3.0f ms after its start (%.1f dB); 150 ms after its key is up %+.1f dB of that; 40 to 80 ms in, against 0.6 to 0.8 s: %+.1f dB\n",
                             ones[k].name, called (readings.empty() ? -1 : readings[0].stroke), 1000.0 * loudestAt[k], top, rings[k], comesIn[k]);
            }
            check (right && recoveries == 0, "Auto plays what it read: a pluck, a bounced bow, a staccato, a bow");
            check (loudestAt[0] < 0.03 && rings[0] > -30.0 && rings[2] < rings[0] - 10.0, "a pluck is loudest at once and rings on after its key, a staccato is over with its note");
            check (comesIn[4] < -8.0 && comesIn[5] > -6.0 && loudestAt[4] > 0.3, "a long soft note swells in, a long hard one is there at once");
        }

        // i) Where nobody knows how long a note will be (a keyboard that is played, a host that does not say), the note begins
        //    with the bow and the key going up decides what it was: let go within 150 ms the string rings on, as a plucked one
        //    after a soft key and as a bounced bow leaves it after a hard one; within 400 ms the bow stops on the string; later
        //    the sound has its Release.
        {
            struct Tap { const char* name; int instrument, note; float velocity; double held; };
            const Tap taps[] = { { "violins, a soft tap", kViolins, 69, 0.3f, 0.08 }, { "violins, a hard tap", kViolins, 69, 0.8f, 0.08 }, { "violins, a quarter second", kViolins, 69, 0.5f, 0.25 },
                                 { "violins, held", kViolins, 69, 0.5f, 0.8 }, { "basses, a soft tap", kBasses, 40, 0.3f, 0.08 } };
            double gone[5]; bool bowedFirst = true;
            for (int k = 0; k < 5; ++k)
            {
                auto p = reads (bowed (taps[k].instrument)); p.engineA.ampRelease = 0.3f;
                std::vector<Ev> evs; std::vector<float> L, R;
                played (evs, 0.1, 1, taps[k].note, taps[k].velocity, 0, taps[k].held);
                perform (p, evs, 3.5, L, R);
                bowedFirst = bowedFirst && readings[0].stroke == kSustain && readings[0].watched;
                gone[k] = goneAfter (L, R, 0.1 + taps[k].held, 40.0);
                std::printf ("  %-26s read as %s; 40 dB down %.2f s after the key is up\n", taps[k].name, called (readings[0].stroke), gone[k]);
            }
            check (bowedFirst, "A played note begins with the bow, whatever becomes of it");
            check (gone[0] > 0.2 && gone[0] > 1.5 * gone[1] && gone[1] > gone[2] && gone[2] < 0.1, "let go at once it rings on, longer after a soft key than after a hard one; let go a little later the bow stops on the string");
            check (gone[3] > 1.5 * gone[2] && gone[4] > 1.5 * gone[0], "a held note has the Release of the sound, and a bass string rings longer than a violin's");
        }

        // j) One colour is one line. A note that begins while the last one of its colour is still held goes on under the same
        //    bow, and the finger gets there: 28 ms for a tone, 60 for a fifth, 90 for an octave at Legato glide 50 %. Notes
        //    that touch have the same players and a turned bow; after a gap the note is a new one. A note of another colour is
        //    somebody else's: nothing slides, and nothing is stopped.
        {
            struct Two { const char* name; int to; double overlap; int colour; float glide; bool known; double firstLasts; };
            const Two twos[] = { { "a tone up, slurred",          71, 0.1, 0, 0.5f, true, 0.8 },  { "a fifth up, slurred",        76, 0.1, 0, 0.5f, true, 0.8 },
                                 { "an octave up, slurred",       81, 0.1, 0, 0.5f, true, 0.8 },  { "a fifth, Legato glide 0",     76, 0.1, 0, 0.0f, true, 0.8 },
                                 { "an octave, Legato glide 100", 81, 0.1, 0, 1.0f, true, 0.8 },  { "a fifth, played (no length)", 76, 0.1, 0, 0.5f, false, 0.8 },
                                 { "a fifth up, touching",        76, 0.0, 0, 0.5f, true, 0.8 },  { "a fifth up, after 0.2 s",     76, -0.2, 0, 0.5f, true, 0.8 },
                                 { "a fifth up, another colour",  76, 0.1, 10, 0.5f, true, 1.8 }, { "a fifth over a note that stays", 76, 0.1, 0, 0.5f, true, 1.8 } };
            constexpr int count = 10;
            double half[count], dip[count], before[count], rough[count]; float seconds[count], from[count], level[count]; int voices[count];
            for (int k = 0; k < count; ++k)
            {
                auto p = soloist; p.layers.acGlide = twos[k].glide;
                const double second = 0.1 + 0.8 - twos[k].overlap;
                std::vector<Ev> evs; std::vector<float> L, R;
                if (twos[k].known) { written (evs, 0.1, 1, 69, 0.6f, 0, twos[k].firstLasts); written (evs, second, 2, twos[k].to, 0.6f, twos[k].colour, 1.0); }
                else               { played  (evs, 0.1, 1, 69, 0.6f, 0, twos[k].firstLasts); played  (evs, second, 2, twos[k].to, 0.6f, twos[k].colour, 1.0); }
                perform (p, evs, 2.8, L, R);
                seconds[k] = readings[1].glideSeconds; from[k] = readings[1].glideFrom; level[k] = readings[1].level; voices[k] = mostVoices;
                // (when the finger has all but landed: every 2 ms, the first moment the pitch is within a third of a semitone of the new note)
                half[k] = 99.0;
                for (double dt = 0.0; dt < 0.5 && half[k] > 90.0; dt += 0.002) if (std::abs (pitchAt (L, second + dt, 300.0, 1200.0, 0.016) - (double) twos[k].to) < 0.33) half[k] = dt;
                double least = 0.0;
                for (double t = second - 0.03; t < second + 0.3; t += 0.005) least = std::min (least, levelDb (L, R, t, t + 0.02) - levelDb (L, R, second - 0.25, second - 0.05));
                dip[k]    = least;
                before[k] = 10.0 * std::log10 (power (L, second + 0.15, 0.2, hzOf (69)) / power (L, second - 0.3, 0.2, hzOf (69)));
                rough[k]  = roughest (L, second - 0.02, second + 0.3) / std::max (1.0e-9, roughest (L, 0.4, 0.75));
                std::printf ("  %-30s the finger is heard to slide %+5.1f semitones in %3.0f ms (heard: all but there after %3.0f ms); the level dips %+5.1f dB; of the A4 %+6.1f dB are left; voices %d; roughest step %.1f times the tone's own\n",
                             twos[k].name, from[k], 1000.0f * seconds[k], half[k] > 90.0 ? -1.0 : 1000.0 * half[k], dip[k], before[k], voices[k], rough[k]);
            }
            // (one player: a slur is a finger put down or another string taken, in 25 ms whatever the leap)
            check (within (seconds[0], 0.025, 1.0e-4) && within (seconds[1], 0.025, 1.0e-4) && within (seconds[2], 0.025, 1.0e-4) && seconds[3] == 0.0f && within (seconds[4], 0.05, 1.0e-4),
                   "Legato: the finger of a player alone is down in 25 ms for a tone, a fifth or an octave; Legato glide makes it fall at once or take twice as long");
            // (a hand that shifts is heard only as it lands: of a tone 1.3 semitones, of a fifth 1.7, of an octave 2)
            check (within (std::abs (from[0]), StringReader::kFingerFalls, 1.0e-4) && within (std::abs (from[1]), StringReader::kFingerFalls, 1.0e-4) && within (std::abs (from[2]), StringReader::kFingerFalls, 1.0e-4)
                   && half[0] < seconds[0] + 0.02 && half[1] < seconds[1] + 0.02 && half[2] < seconds[2] + 0.04 && half[3] < 0.03 && half[4] < seconds[4] + 0.03,
                   "and that is what is heard: nothing of the way but the finger arriving, a third of a semitone");
            // (the level where two notes of a soloist meet: see section 29 c, which allows 9 dB over 30 ms)
            check (dip[0] > -8.0 && dip[1] > -8.0 && dip[2] > -8.0 && dip[4] > -8.0 && before[0] < -15.0 && before[1] < -15.0 && voices[0] <= 2,
                   "a slur has no new start: the level does not fall into a hole, and the note before is gone");
            check (within (seconds[5], 0.025, 1.0e-4) && from[5] == -StringReader::kFingerFalls, "a played line is slurred the same way");
            check (seconds[6] == 0.0f && within (level[6], dbToGain (StringReader::kUpBowDb), 1.0e-6) && seconds[7] == 0.0f && dip[7] < -20.0,
                   "notes that touch turn the bow and do not slide; after a gap the note is a new one");
            check (seconds[8] == 0.0f && from[8] == 0.0f && level[8] == 1.0f && before[8] > -3.0 && voices[8] == 2,
                   "another colour is somebody else: nothing slides, and the first note sounds on to its end");
            check (seconds[9] == 0.0f && before[9] > -3.0 && voices[9] == 2, "and so is a note of the same colour that stays for long beside the next one: a chord, not a line");
            double worst = 0.0;
            for (int k = 0; k < count; ++k) if (k != 7) worst = std::max (worst, rough[k]);
            check (worst < 2.5, "none of it clicks");
        }

        // k) A bend is a finger that slides along the string (and a slide note of FL Studio is a bend of the note it slides).
        //    Thrown far, the finger lands a shade past the place and settles; a slow bend it follows; and a small slow one is
        //    no slide at all: the hand leans into the note, and its vibrato widens.
        {
            std::vector<Ev> evs; std::vector<float> L, R;
            written (evs, 0.1, 1, 64, 0.6f, 0, 2.0); evs.push_back (bendTo (0.8, 1, 12.0f));
            const int recoveries = perform (soloist, evs, 2.4, L, R);
            const double base = pitchAt (L, 0.7, 250.0, 1400.0);
            double highest = 0.0, highestAt = 0.0, there = 99.0;
            for (double dt = 0.004; dt < 0.3; dt += 0.004)
            {
                const double pitch = pitchAt (L, 0.8 + dt, 250.0, 1400.0, 0.012);
                if (pitch > highest) { highest = pitch; highestAt = dt; }
                if (there > 90.0 && pitch > base + 11.5) there = dt;
            }
            const double settled = pitchAt (L, 1.2, 250.0, 1400.0), over = 100.0 * (highest - base - 12.0);
            const double rough = roughest (L, 0.79, 1.1) / std::max (1.0e-9, roughest (L, 0.45, 0.75));
            std::printf ("  an octave at once: within half a semitone after %.0f ms, %.0f cents past it at %.0f ms, %+.1f cents off 0.4 s on; roughest step %.1f times the tone's own\n",
                         1000.0 * there, over, 1000.0 * highestAt, 100.0 * (settled - base - 12.0), rough);
            check (recoveries == 0 && there < 0.08 && over > 5.0 && over < 40.0 && highestAt < 0.15 && std::abs (settled - base - 12.0) < 0.06,
                   "A bend that is thrown far: there within 80 ms, a shade past the place, and settled");
            check (rough < 2.5, "and it does not click");

            // two semitones in half a second, told to the note every 16 samples as a host does
            evs.clear();
            written (evs, 0.1, 1, 64, 0.6f, 0, 2.0);
            for (int i = 0; i <= 1500; ++i) evs.push_back (bendTo (0.8 + i / 3000.0, 1, 2.0f * (float) i / 1500.0f));
            perform (soloist, evs, 2.4, L, R);
            const double middle = pitchAt (L, 1.05, 250.0, 1400.0, 0.02) - base, end = pitchAt (L, 1.6, 250.0, 1400.0) - base;
            // (the tone's own steps on the way: the largest of the same note held at every eighth of a tone between the two.
            // The box of a violin answers every pitch differently, so the steps of a tone are not the same along a slide.)
            double own = 0.0;
            for (int i = 0; i <= 8; ++i)
            {
                std::vector<Ev> still; std::vector<float> SL, SR;
                written (still, 0.1, 1, 64, 0.6f, 0, 1.0); still[0].value = 0.25f * (float) i;
                perform (soloist, still, 1.0, SL, SR);
                own = std::max (own, roughest (SL, 0.45, 0.95));
            }
            const double smooth = roughest (L, 0.8, 1.3) / std::max (1.0e-9, own);
            std::printf ("  two semitones in half a second: half way through the pitch is %.2f semitones up, at the end %.2f; roughest step %.2f times the largest of the tone held anywhere on the way\n", middle, end, smooth);
            check (within (middle, 0.92, 0.12) && within (end, 2.0, 0.05) && smooth < 1.3, "A slow bend is followed, a fiftieth of a second behind, and nothing zips");

            // a quarter tone, slowly: the vibrato is half as wide again (one player with a vibrato, and nothing else that moves)
            auto p = reads (bowed (kViolins)); p.layers.acPlayers = 1; p.layers.acHuman = 0.0f; p.layers.acMovement = 0.0f; p.layers.acTexture = 0.0f; p.layers.acRosin = 0.0f;
            double wide[2];
            for (int leant = 0; leant < 2; ++leant)
            {
                evs.clear();
                written (evs, 0.1, 1, 69, 0.5f, 0, 4.0);
                if (leant == 1) for (int i = 0; i <= 3000; ++i) evs.push_back (bendTo (1.0 + i / 3000.0, 1, 0.5f * (float) i / 3000.0f));
                perform (p, evs, 4.3, L, R);
                double sum = 0.0, squares = 0.0; int n = 0;
                for (double t = 2.6; t < 3.6; t += 0.004) { const double pitch = pitchAt (L, t, 300.0, 700.0, 0.012); sum += pitch; squares += pitch * pitch; ++n; }
                wide[leant] = 100.0 * 2.0 * std::sqrt (2.0) * std::sqrt (std::max (0.0, squares / n - (sum / n) * (sum / n)));        // (from top to bottom, for a vibrato that swings evenly)
            }
            std::printf ("  the vibrato of a held A4 is %.0f cents from top to bottom; with the note bent up a quarter tone, slowly, %.0f cents\n", wide[0], wide[1]);
            check (wide[0] > 20.0 && wide[0] < 40.0 && within (wide[1] / wide[0], 1.5, 0.2), "A small slow bend is no slide: the hand leans into the note, and the vibrato is half as wide again");
        }

        // l) One pitch more than six times a second, in sound: from the second note on the strokes are bowed on the string that
        //    still rings. One voice plays them all, the string never falls silent between them, and nothing clicks.
        {
            std::vector<Ev> evs; std::vector<float> L, R, HL, HR;
            for (int k = 0; k < 12; ++k) written (evs, 0.1 + 0.125 * k, 1 + k, 76, 0.6f, 0, 0.1);
            const int recoveries = perform (desk, evs, 4.0, L, R);
            int tremolos = 0;
            for (size_t k = 1; k < readings.size(); ++k) tremolos += readings[k].stroke == kTremolo && readings[k].again ? 1 : 0;
            const int voices = mostVoices, atTheEnd = last->getNumActiveVoices(), first = readings.empty() ? -1 : readings[0].stroke;
            const size_t count = readings.size();
            const auto spread = [&] (const std::vector<float>& l, const std::vector<float>& r)
            {
                double lowest = 0.0, highest = -200.0;
                for (double t = 0.4; t < 1.55; t += 0.005) { const double db = levelDb (l, r, t, t + 0.02); lowest = std::min (lowest, db); highest = std::max (highest, db); }
                return highest - lowest;
            };
            // (against a tremolo that the colour for it plays under one held key)
            evs.clear(); written (evs, 0.1, 1, 76, 0.6f, 5, 1.5);
            perform (desk, evs, 4.0, HL, HR);
            const double rough = roughest (L, 0.2, 1.7) / std::max (1.0e-9, roughest (HL, 0.2, 1.7));
            std::printf ("  twelve E5, eight a second: %d of them a tremolo on the ringing string, at most %d voices; from stroke to stroke the level moves by %.1f dB (a held tremolo: %.1f dB); roughest step %.2f times that of the held one; %d voices 2.4 s after the last\n",
                         tremolos, voices, spread (L, R), spread (HL, HR), rough, atTheEnd);
            check (recoveries == 0 && count == 12 && first == kSpiccato && tremolos == 11 && voices <= 2, "A tremolo that is played note by note stays on one string");
            check (spread (L, R) < 22.0 && rough < 2.0 && atTheEnd == 0, "it never falls silent between the strokes, does not click, and ends");
        }

        // m) Hands. In the colour that reads by itself the same players pluck and bow: a bowed note that comes 50 ms after a
        //    pluck comes in 50 ms later than it would, for the hand has to get back to the bow. A colour that plucks and a
        //    colour that bows are different players: on the same pitch at the same time they do not stop each other, where
        //    one colour that plucks a pitch twice stops its own string first.
        {
            std::vector<Ev> evs; std::vector<float> L, R;
            // (the rule by itself: with Human at nothing no note differs from the next, and no change of stroke is prepared)
            auto exact = desk; exact.layers.acHuman = 0.0f;
            written (evs, 0.1, 1, 62, 0.3f, 0, 0.05); written (evs, 0.15, 2, 69, 0.5f, 0, 1.0);
            perform (exact, evs, 1.5, L, R);
            const float after = readings[1].attack; const int pluck = readings[0].stroke;
            evs.clear(); written (evs, 0.15, 2, 69, 0.5f, 0, 1.0);
            perform (exact, evs, 1.5, L, R);
            std::printf ("  a bowed note comes in over %.0f ms; 50 ms after a pluck of its colour over %.0f ms\n", 1000.0f * readings[0].attack, 1000.0f * after);
            check (pluck == kPizzicato && within (after - readings[0].attack, 0.5 * (StringReader::kHandMoves - 0.05), 1.0e-4), "From a pluck to the bow a hand needs its time");

            const auto soundsOn = [&] (int colour)
            {
                evs.clear();
                written (evs, 0.1, 1, 69, 0.5f, colour, 0.9);                  // (a pluck that is let ring)
                written (evs, 0.5, 2, 69, 0.5f, 4, 0.9);                       // (and the same pitch plucked in the colour that plucks)
                perform (desk, evs, 0.75, L, R);
                int sounding = 0;
                for (const auto& v : last->getVoices()) sounding += v.isActive() && v.getLevel() > 1.0e-3f ? 1 : 0;
                return sounding;
            };
            const int own = soundsOn (4), others = soundsOn (8);
            std::printf ("  A4 plucked twice, 0.4 s apart, both keys held: a quarter second after the second pluck %d string is left to ring where both were of one colour, %d where they were of two\n", own, others);
            check (own == 1 && others == 2, "A colour stops its own string when it plays the pitch again, and never another colour's");

            evs.clear();
            written (evs, 0.1, 1, 69, 0.5f, 1, 2.2);
            for (int k = 0; k < 3; ++k) written (evs, 0.5 + 0.5 * k, 2 + k, 69, 0.6f, 4, 0.3);
            perform (soloist, evs, 2.6, L, R);
            std::vector<float> AL, AR;
            evs.clear(); written (evs, 0.1, 1, 69, 0.5f, 1, 2.2);
            perform (soloist, evs, 2.6, AL, AR);
            const double with = levelDb (L, R, 2.0, 2.25), alone = levelDb (AL, AR, 2.0, 2.25);
            std::printf ("  a bowed A4 with the same pitch plucked three times in another colour: %.1f dB at its end, alone %.1f dB\n", with, alone);
            check (within (with, alone, 1.5), "and a bowed note goes on under the plucks of another colour");
        }

        // n) Whatever is played and changed: notes in every colour and without one, lengths that are known and lengths that
        //    are not, bends, tremolos, chords, more notes than there are voices, while the colours get other strokes and the
        //    switch itself goes off and on. It stays in bounds, nothing restarts, and when the keys are up nothing hangs.
        {
            uint32_t seed = 0x1234567u;
            const auto dice = [&seed] { seed = seed * 1664525u + 1013904223u; return (double) (seed >> 8) * (1.0 / 16777216.0); };
            auto p = reads (bowed (kViolins)); p.layers.acSection = 2; p.layers.acStage = 0.6f; p.layers.acFrillAmount = 0.7f;
            std::vector<Ev> evs; std::vector<float> L, R;
            double t = 0.05; int key = 1, notes = 0;
            while (t < 5.0)
            {
                const int colour = (int) (dice() * 17.0) - 1;
                const int midi = 40 + (int) (dice() * 50.0);
                const float velocity = (float) (0.02 + 0.98 * dice());
                const double lasts = dice() < 0.5 ? 0.03 + 0.4 * dice() : 0.2 + 2.5 * dice() * dice();
                if (dice() < 0.6) written (evs, t, key, midi, velocity, colour, lasts); else played (evs, t, key, midi, velocity, colour, lasts);
                if (dice() < 0.25) evs.push_back (bendTo (t + 0.5 * lasts * dice(), key, (float) (24.0 * dice() - 12.0)));
                if (dice() < 0.1) for (int again = 1; again < 6; ++again) { written (evs, t + 0.11 * again, key + 1000 * again, midi, velocity, colour, 0.09); ++notes; }
                ++key; ++notes;
                t += dice() < 0.3 ? 0.0 : 0.02 + 0.12 * dice();
            }
            double changeAt = 0.4; int changes = 0;
            const auto changing = [&] (JousimiesEngine& e, double now)
            {
                if (now < changeAt || now > 5.5) return;
                changeAt += 0.35;
                auto q = p;
                for (int& lane : q.layers.acLanes) lane = (int) (dice() * (double) StrokeLane::count);
                q.layers.acIntelligent  = ++changes % 4 != 0;
                q.layers.acGlide        = (float) dice(); q.layers.acIntonation = (float) dice(); q.layers.acStrokeSense = (float) dice();
                q.layers.acVibratoDelay = 0.25f + 0.35f * (float) dice(); q.layers.acFrillAmount = (float) dice();
                e.setParameters (q);
            };
            const int recoveries = perform (p, evs, 11.0, L, R, changing);
            bool finite = true; double peak = 0.0;
            for (size_t i = 0; i < L.size(); ++i) { finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]); peak = std::max (peak, (double) std::max (std::abs (L[i]), std::abs (R[i]))); }
            std::printf ("  %d notes in five seconds, %d changes of the settings under them: at most %d voices, peak %.2f, %d restarts, %d voices six seconds after the last key\n",
                         notes, changes, mostVoices, peak, recoveries, last->getNumActiveVoices());
            check (finite && peak < 1.01 && recoveries == 0, "Whatever is played and changed, it stays in bounds and never restarts");
            check (last->getNumActiveVoices() == 0 && levelDb (L, R, 10.5, 11.0) < -100.0, "and no note hangs");
        }

        // o) Switched off, nothing of it is left: the colours, the four controls and what the notes carry change no sample.
        {
            auto a = bowed (kViolins); a.layers.acSection = 2; a.layers.acStage = 0.5f;
            auto b = a;
            for (int& lane : b.layers.acLanes) lane = (int) StrokeLane::pizzicato;
            b.layers.acStrokeSense = 0.1f; b.layers.acGlide = 1.0f; b.layers.acVibratoDelay = 0.6f; b.layers.acIntonation = 1.0f;
            std::vector<Ev> evs; std::vector<float> L[2], R[2];
            written (evs, 0.1, 1, 60, 0.3f, 0, 0.1); written (evs, 0.3, 2, 67, 0.9f, 4, 0.3); written (evs, 0.5, 3, 72, 0.5f, 1, 1.0); written (evs, 1.4, 4, 76, 0.5f, 1, 0.8);
            played (evs, 0.6, 5, 55, 0.7f, 9, 1.2); evs.push_back (bendTo (1.0, 3, 2.0f));
            perform (a, evs, 3.0, L[0], R[0]);
            const bool readNothing = readings.size() == 5 && ! readings[0].reads && ! readings[4].reads;
            perform (b, evs, 3.0, L[1], R[1]);
            size_t differ = 0;
            for (size_t i = 0; i < L[0].size(); ++i) differ += L[0][i] != L[1][i] || R[0][i] != R[1][i] ? 1 : 0;
            check (readNothing && differ == 0 && levelDb (L[0], R[0], 0.5, 2.0) > -60.0, "Intelligent off: the colours and the new controls change no sample");
        }

        // p) What reading costs: sixteen held notes in four colours and short ones over them, with the sound that comes with
        //    it, as the plugin runs it. Against the same sound and the same keys with the switch off.
        {
            const auto& bank = factoryBank();
            EngineParameters sound; bool found = false;
            for (const auto& preset : bank) if (preset.name == "Intelligent Strings") { sound = presets::parametersFrom (preset.text); found = true; }
            auto plain = sound; plain.layers.acIntelligent = false;
            const auto phrase = [] (JousimiesEngine& e, int block)
            {
                if (block == 0)
                    for (int i = 0; i < 16; ++i)
                    {
                        NoteExpression x; x.colour = (i % 4 == 0) ? 0 : (i % 4 == 1) ? 1 : (i % 4 == 2) ? 10 : 11;
                        e.noteOn ((NoteKey) (i + 1), 36 + 3 * i, 0.4f + 0.03f * (float) i, x);
                    }
                if (block % 24 == 12)                                      // (four times a second: a pluck, and a very short note for Auto to read)
                {
                    const int n = block / 24;
                    NoteExpression pluck, quick; pluck.colour = 4; pluck.lasts = 0.2f; quick.colour = 12; quick.lasts = 0.1f;
                    e.noteOn ((NoteKey) (100 + n % 4), 60 + 2 * (n % 5), 0.6f, pluck);
                    e.noteOn ((NoteKey) (200 + n % 4), 72 + 2 * (n % 5), 0.3f + 0.1f * (float) (n % 5), quick);
                }
                if (block % 24 == 20) { const int n = block / 24; e.noteOff ((NoteKey) (100 + n % 4)); e.noteOff ((NoteKey) (200 + n % 4)); }
            };
            std::unique_ptr<jousimies::DenormalsOff> asThePlugin;
            if (jousimies::DenormalsOff::works) asThePlugin = std::make_unique<jousimies::DenormalsOff>();
            const auto loads = costs ({ plain, sound }, 4.0, phrase, [] (const std::vector<double>& c) { return c[1] < 1.2 * c[0]; });
            std::printf ("  sixteen held notes and eight short ones a second with \"Intelligent Strings\": %.1f %% of one core, with the switch off %.1f %%\n", loads[1], loads[0]);
            check (found && loads[1] < 1.3 * loads[0], "Reading the notes costs little: sixteen notes and more cost under 1.3 times what they cost with the switch off");
        }

        // q) The sound that comes with it, and the seventeen bars of test phrases.
        {
            const auto& bank = factoryBank();
            int reading = 0; bool asItShould = false;
            for (size_t i = 0; i < bank.size(); ++i)
            {
                const auto p = presets::parametersFrom (bank[i].text);
                if (! p.layers.acIntelligent) continue;
                ++reading;
                bool lanes = true;
                for (int c = 0; c < ReadingParams::kColours; ++c) lanes = lanes && p.layers.acLanes[c] == kLaneOfColour[c];
                if (reading == 1)
                    asItShould = i == 1234 && bank[i].name == "Intelligent Strings" && bank[i].category == kAcousticStrings && p.layers.stringEngine == 1 && lanes
                                 && p.layers.acArticulation == kSustain && ! p.layers.choirOn && p.layers.acIntonation == 0.5f && p.layers.acGlide == 0.5f;
            }
            check (reading >= 1 && asItShould, "The bank: \"Intelligent Strings\" is its 1,235th sound and the first that reads, with the colours as they come");

            const auto score = strokeScore (kLaneOfColour);
            std::set<int> colours; double ends = 0.0; bool inOrder = true;
            for (size_t i = 0; i < score.size(); ++i) { colours.insert (score[i].colour); ends = std::max (ends, score[i].at + score[i].len); }
            std::printf ("  the test phrases: %d notes in %d colours, %.1f beats\n", (int) score.size(), (int) colours.size(), ends);
            check (score.size() == 64 && colours.size() == 11 && *colours.begin() == 0 && *colours.rbegin() == 10 && within (ends, 67.9, 1.0e-6) && ends <= 4.0 * kStrokeScoreBars && inOrder,
                   "\"To piano roll\": seventeen bars, 64 notes, every stroke in its colour");
            int allAuto[16] = {}, onlyOne[16];
            for (int& lane : onlyOne) lane = (int) StrokeLane::bowed;
            onlyOne[3] = (int) StrokeLane::automatic;
            const auto bare = strokeScore (allAuto), single = strokeScore (onlyOne);
            bool third = true; int bowedNotes = 0;
            for (const auto& n : single) { third = third && (n.colour == 3 || n.colour == 0); bowedNotes += n.colour == 0 ? 1 : 0; }
            check (bare.size() == 64 - 18 && single.size() == 64 - 16 - 3 && third && bowedNotes == 2, "a stroke that no colour plays is left out of them, and they follow the colours as they are set");

            // played, at 120 beats a minute (one violin): every stroke is there, and the phrases are read as they are meant
            std::vector<Ev> evs; std::vector<float> L, R;
            for (size_t i = 0; i < score.size(); ++i) written (evs, 0.1 + 0.5 * score[i].at, (int) i + 1, score[i].note, score[i].vel, score[i].colour, 0.5 * score[i].len);
            const int recoveries = perform (soloist, evs, 0.1 + 0.5 * ends + 3.0, L, R);
            std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
            std::map<int, std::set<int>> strokes; int slurs = 0, graces = 0, slideIns = 0, wrong = 0; size_t k = 0;
            for (const auto& ev : evs)
            {
                if (ev.type != 0) continue;
                const auto& r = readings[k++];
                strokes[ev.colour].insert (r.stroke);
                slurs += r.glideSeconds > 0.0f && r.graceOf < 0 ? 1 : 0; graces += r.graceOf >= 0 ? 1 : 0; slideIns += r.frill == (int) AcousticFrill::scoop ? 1 : 0;
                if (ev.colour >= 1 && ev.colour <= 9 && r.stroke != strokeOfLane (kLaneOfColour[ev.colour]) && ! (ev.colour == 4 && r.stroke == kSnap)) ++wrong;
            }
            std::printf ("  played: the first colour reads %d different strokes, %d slurs, %d grace note, %d slides into a note; %d restarts, %d voices at the end\n",
                         (int) strokes[0].size(), slurs, graces, slideIns, recoveries, last->getNumActiveVoices());
            check (recoveries == 0 && wrong == 0 && strokes[0].count (kSustain) && strokes[0].count (kStaccato) && strokes[0].count (kPizzicato) && strokes[0].count (kSpiccato) && strokes[0].count (kTremolo),
                   "played, the first colour plucks, bounces, plays staccato, tremolo and bowed, and the others play their strokes");
            check (slurs >= 8 && graces == 1 && slideIns >= 2 && last->getNumActiveVoices() == 0, "its slurs, its grace note and its slides into a note are found, and it ends");
        }
    }

    // =========================================================================
    // 35. Performance Strings (1.0.0): the reading of the notes made into sounds for one job each. First what a sound
    //     can settle about Auto (what a very short note is, where short and long begin, whether a repeated pitch
    //     shakes, which velocity is plain), then the forty sounds of the bank, each with the phrase it is made for
    //     (PerformancePhrases.h).
    // =========================================================================
    if (section ("35", "Performance strings: sounds made for one job, each with its phrase"))
    {
        using Stroke = AcousticArticulation;
        const int kPizzicato = (int) Stroke::pizzicato, kSpiccato = (int) Stroke::spiccato, kStaccato = (int) Stroke::staccato, kSustain = (int) Stroke::sustain,
                  kTremolo = (int) Stroke::tremolo;
        const auto within = [] (double value, double of, double by) { return std::abs (value - of) <= by; };
        const auto strokeOf = [] (const ReadingParams& rp, float velocity, float lasts) { StringReader reader; return reader.down (rp, 67, velocity, 0, lasts).stroke; };
        const auto dbOf = [] (const std::vector<float>& x, size_t from, size_t to) { return 20.0 * std::log10 (std::max (rms (x, (double) from / kSampleRate, (double) to / kSampleRate), 1.0e-10)); };
        // (one violin that reads its notes, from the bank)
        const auto oneViolin = []
        {
            // (with the limits between short and long notes as they are written, whatever the sound has settled about them)
            for (const auto& b : factoryBank()) if (b.name == "All-Round Solo Violin") { auto p = presets::parametersFrom (b.text); p.layers.acAutoLengths = 0.5f; return p; }
            return EngineParameters {};
        };

        // a) What a very short note is. As the key says, always a pluck, always a bounced bow, a staccato, or the bow as
        //    for any note. A note that is merely short is a staccato, but where everything is bowed.
        {
            ReadingParams rp;
            const int wantSoft[] = { kPizzicato, kPizzicato, kSpiccato, kStaccato, kSustain, kStaccato }, wantHard[] = { kSpiccato, kPizzicato, kSpiccato, kStaccato, kSustain, kStaccato },
                      wantShort[] = { kStaccato, kStaccato, kStaccato, kStaccato, kSustain, kStaccato };
            bool right = true, ends = true;
            for (int k = 0; k < (int) ShortPlays::count; ++k)
            {
                rp.shortPlays = k;
                right = right && strokeOf (rp, 0.3f, 0.1f) == wantSoft[k] && strokeOf (rp, 0.7f, 0.1f) == wantHard[k] && strokeOf (rp, 0.5f, 0.3f) == wantShort[k]
                              && strokeOf (rp, 0.5f, 0.8f) == kSustain && strokeOf (rp, 0.7f, 0.8f) == (k == (int) ShortPlays::marked ? (int) Stroke::marcato : kSustain) && strokeOf (rp, 0.5f, 2.5f) == kSustain;
                // (a key of which nobody knows the length, let go after a tenth of a second: how long the string is heard)
                StringReader reader;
                const auto r = reader.down (rp, 67, 0.3f, 0, 0.0f);
                const float soft = r.endsAfter (0.1f, 0.3f, 3.0f), hard = r.endsAfter (0.1f, 0.7f, 3.0f), later = r.endsAfter (0.3f, 0.3f, 3.0f);
                const bool rung = soft > 0.2f, stopped = soft > 0.0f && soft <= 0.1f;
                ends = ends && (k == 0 ? soft > hard && hard > 0.2f : k == 1 ? within (soft, hard, 1.0e-6) && soft > 0.4f : k == 2 ? within (soft, hard, 1.0e-6) && rung && soft < 0.3f
                                       : k == 3 || k == 5 ? stopped && within (later, soft, 1.0e-6) : soft < 0.0f && later < 0.0f);
            }
            check (right, "Short notes: a very short note is plucked or bounced by its key, always plucked, always bounced, a staccato, bowed as any note, or a staccato with the longer notes marked");
            check (ends, "and a key let go at once rings as that stroke would, is stopped by the bow, or has the Release of the sound");
            check (std::size (kShortPlaysNames) == (size_t) ShortPlays::count, "every one of them has a name");
        }

        // b) Where short and long begin: half as long as written, as written, three times. And a pitch that is repeated
        //    is a tremolo only where the sound says so.
        {
            ReadingParams rp;
            check (within (ReadingParams::lengthsTimes (0.0f), 0.5, 1.0e-6) && ReadingParams::lengthsTimes (0.5f) == 1.0f && within (ReadingParams::lengthsTimes (1.0f), 3.0, 1.0e-6)
                   && within (ReadingParams::lengthsTimes (0.75f), 2.0, 1.0e-6), "Note lengths: half, once, twice and three times the written limits");
            rp.lengths = 1.0f;
            const bool longer = strokeOf (rp, 0.3f, 0.4f) == kPizzicato && strokeOf (rp, 0.5f, 0.9f) == kStaccato && strokeOf (rp, 0.5f, 1.3f) == kSustain;
            rp.lengths = 0.0f;
            const bool shorter = strokeOf (rp, 0.3f, 0.06f) == kPizzicato && strokeOf (rp, 0.3f, 0.1f) == kStaccato && strokeOf (rp, 0.5f, 0.25f) == kSustain;
            check (longer && shorter, "at three times a note of 0.4 s is still plucked and one of 0.9 s a staccato; at half, 0.1 s is a staccato and 0.25 s is bowed");

            int with = 0, without = 0;
            for (const bool tremolo : { true, false })
            {
                ReadingParams q; q.tremolo = tremolo;
                StringReader reader;
                for (int i = 0; i < 8; ++i)
                {
                    const auto r = reader.down (q, 67, 0.6f, 0, 0.09f);
                    (tremolo ? with : without) += r.stroke == kTremolo ? 1 : 0;
                    for (int block = 0; block < 6; ++block) reader.advance (0.02f, block < 4 ? 2u : 0u);
                }
            }
            check (with == 7 && without == 0, "one pitch eight times a second: a tremolo from the second note on, and none of it where the sound has it off");
        }

        // c) Plain at: the velocity that is read as the middle of the plain dynamic. The softest and the hardest key stay
        //    what they are, and a note is as loud as its key was struck.
        {
            const float fl = 0.78f;
            bool rises = true; float before = -1.0f;
            for (int v = 0; v <= 127; ++v) { const float as = ReadingParams::readAs ((float) v / 127.0f, fl); rises = rises && as > before; before = as; }
            bool same = true;
            for (int v = 0; v <= 127; ++v) same = same && ReadingParams::readAs ((float) v / 127.0f, ReadingParams::kPlainKey) == (float) v / 127.0f;
            check (within (ReadingParams::readAs (fl, fl), 56.0 / 127.0, 1.0e-6) && ReadingParams::readAs (0.0f, fl) == 0.0f && within (ReadingParams::readAs (1.0f, fl), 1.0, 1.0e-6) && rises && same,
                   "Plain at: that velocity is read as 56, nothing and everything stay, it rises all the way, and at 56 no key is read as another");

            // heard: FL Studio's usual key (78 %), with the sound as it comes and with Plain at 78 %
            EngineParameters p = oneViolin();
            double level[2] = {}, attack[2] = {}; int reads[2] = {};
            for (int k = 0; k < 2; ++k)
            {
                p.layers.acPlainAt = k == 0 ? ReadingParams::kPlainKey : fl;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                NoteExpression x; x.colour = 0; x.lasts = 2.0f;
                e->noteOn (1, 69, fl, x);
                std::vector<float> L ((size_t) (1.6 * kSampleRate)), R (L.size());
                for (size_t at = 0; at + 64 <= L.size(); at += 64) e->render (L.data() + at, R.data() + at, 64);
                level[k] = dbOf (L, (size_t) (0.8 * kSampleRate), (size_t) (1.5 * kSampleRate));
                const double full = std::pow (10.0, level[k] / 20.0);
                for (size_t i = 0; i + 480 < L.size(); i += 48)
                    if (std::pow (10.0, dbOf (L, i, i + 480) / 20.0) >= 0.5 * full) { attack[k] = (double) i / kSampleRate; break; }
                reads[k] = e->getRecoveryCount();
            }
            std::printf ("  a key at 78 %%: %.1f dB and half its level after %.0f ms as the sound comes; %.1f dB after %.0f ms with Plain at 78 %%\n",
                         level[0], 1000.0 * attack[0], level[1], 1000.0 * attack[1]);
            check (within (level[1], level[0], 4.0) && attack[1] > attack[0] + 0.004 && reads[0] + reads[1] == 0,
                   "with Plain at 78 % that key is as loud as before within 4 dB, and it comes in as a plain note does, not as an accent");
        }

        // d) The switch off: none of the four changes a sample.
        {
            EngineParameters p = oneViolin();
            p.layers.acIntelligent = false;
            std::vector<float> first;
            bool same = true;
            for (int k = 0; k < 2; ++k)
            {
                if (k == 1) { p.layers.acAutoShort = 4; p.layers.acAutoLengths = 1.0f; p.layers.acAutoTremolo = false; p.layers.acPlainAt = 0.9f; }
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                NoteExpression x; x.colour = 3; x.lasts = 0.1f;
                std::vector<float> L ((size_t) kSampleRate), R (L.size());
                for (size_t at = 0; at + 64 <= L.size(); at += 64)
                {
                    if (at == 0) e->noteOn (1, 64, 0.78f, x);
                    if (at == 4800) e->noteOff (1);
                    if (at == 9600) e->noteOn (2, 64, 0.5f, x);
                    e->render (L.data() + at, R.data() + at, 64);
                }
                if (k == 0) first = L; else same = L == first;
            }
            check (same, "With Intelligent off none of them changes a sample");
        }

        // e) The bank: forty sounds of the category Performance Strings after "Intelligent Strings", one for every
        //    job. Each reads, plays FL Studio's usual velocity plainly, names at most three more colours, and has
        //    every colour after those play as the first.
        const auto& bank = factoryBank();
        const size_t jobs = std::size (jousimies::phrases::kJobs);
        {
            bool inOrder = bank.size() >= 1234 + jobs, made = true; int most = 0; std::set<std::string> genres, found;
            for (size_t j = 0; inOrder && j + 1 < jobs; ++j)
            {
                const auto& b = bank[1235 + j];
                bool hasJob = false;
                for (size_t k = 0; k + 1 < jobs; ++k) hasJob = hasJob || b.name == jousimies::phrases::kJobs[k].preset;
                inOrder = inOrder && hasJob && b.category == "Performance Strings";
                found.insert (b.name);
                const auto p = presets::parametersFrom (b.text);
                int named = 0;
                for (int c = 1; c < ReadingParams::kColours; ++c) if (p.layers.acLanes[c] != p.layers.acLanes[0]) named = c;
                bool rest = true;
                for (int c = named + 1; c < ReadingParams::kColours; ++c) rest = rest && p.layers.acLanes[c] == p.layers.acLanes[0];
                most = std::max (most, named);
                made = made && p.layers.stringEngine == 1 && p.layers.acIntelligent && p.layers.acPlainAt >= 0.78f - 1.0e-4f && rest && ! p.layers.choirOn && b.description.size() > 20;
                if (! (p.layers.acIntelligent && rest)) std::printf ("      %s is not made as the others\n", b.name.c_str());
                genres.insert (b.genre);
            }
            inOrder = inOrder && std::string (jousimies::phrases::kJobs[jobs - 1].preset) == "Intelligent Strings" && bank.size() == 1234 + jobs && found.size() + 1 == jobs;
            std::printf ("  %d sounds for %d genres; the most colours one of them names besides the first: %d\n", (int) jobs - 1, (int) genres.size(), most);
            check (inOrder && jobs == 41, "The bank ends with forty Performance Strings, one for every job, and each has a phrase");
            check (made && most <= 3 && genres.size() == 7, "each reads its notes, plays a key at 78 % plainly, names at most three more colours and gives the rest to the first");
        }

        // f) Every one of them with its phrase, as a piano roll plays it: no restart, nothing over full level, no jump from
        //    one sample to the next that would click, a level a mix can take, and silence three seconds after the last key
        //    (but for what a long hall still holds).
        {
            int restarts = 0, clipped = 0, clicks = 0, offLevel = 0, hanging = 0, silent = 0;
            double quietest = 0.0, loudestOfAll = -200.0, largest = 0.0;
            for (const auto& job : jousimies::phrases::kJobs)
            {
                const presets::BankPreset* found = nullptr;
                for (const auto& b : bank) if (b.name == job.preset) found = &b;
                if (found == nullptr) { ++silent; continue; }
                const auto sound = presets::parametersFrom (found->text);
                const auto phrase = jousimies::phrases::phraseOf (job);
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (sound, true);
                struct Ev { double at; int type, index; float v; };
                std::vector<Ev> evs; double lastUp = 0.0;
                for (size_t i = 0; i < phrase.notes.size(); ++i)
                {
                    evs.push_back ({ phrase.notes[i].at, 0, (int) i, 0.0f }); evs.push_back ({ phrase.notes[i].at + phrase.notes[i].len, 1, (int) i, 0.0f });
                    lastUp = std::max (lastUp, phrase.notes[i].at + phrase.notes[i].len);
                }
                for (const auto& b : phrase.bends) evs.push_back ({ b.at, 2, b.index, b.semis });
                for (const auto& l : phrase.levels) evs.push_back ({ l.at, 3, l.colour, l.level });
                std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
                const double spb = 60.0 / job.bpm, start = 0.2;
                const size_t total = (size_t) ((start + lastUp * spb + 3.5) * kSampleRate) / 16 * 16, second = (size_t) kSampleRate, upAt = (size_t) ((start + lastUp * spb) * kSampleRate);
                std::vector<float> L (total), R (total);
                size_t next = 0;
                for (size_t at = 0; at < total; at += 16)
                {
                    const double beat = ((double) at / kSampleRate - start) / spb;
                    e->setTransport (job.bpm, std::max (0.0, beat), beat >= 0.0 && beat < lastUp);
                    for (; next < evs.size() && evs[next].at <= beat + 1e-9; ++next)
                    {
                        const auto& ev = evs[next];
                        if (ev.type == 3) { e->setPartExpression (ev.index, ev.v); continue; }
                        const auto& n = phrase.notes[(size_t) ev.index];
                        if (ev.type == 0) { NoteExpression x; x.colour = n.colour; x.lasts = (float) (n.len * spb); e->noteOn ((NoteKey) (ev.index + 1), n.note, n.vel, x); }
                        else if (ev.type == 1) e->noteOff ((NoteKey) (ev.index + 1));
                        else e->setNotePitchBend ((NoteKey) (ev.index + 1), ev.v);
                    }
                    e->render (L.data() + at, R.data() + at, 16);
                }
                double peak = 0.0, step = 0.0, loudest = -200.0;
                for (size_t i = 0; i < total; ++i) peak = std::max (peak, (double) std::max (std::abs (L[i]), std::abs (R[i])));
                for (size_t i = 1; i < total; ++i) step = std::max (step, (double) std::abs (L[i] - L[i - 1]));
                for (size_t from = 0; from + second <= std::min (total, upAt + second / 2); from += second / 4) loudest = std::max (loudest, 0.5 * (dbOf (L, from, from + second) + dbOf (R, from, from + second)));
                const double left = 0.5 * (dbOf (L, upAt + 3 * second, total) + dbOf (R, upAt + 3 * second, total)) - loudest;
                const bool bad = e->getRecoveryCount() != 0 || peak > 1.0 || step > 0.3 || loudest < -32.0 || loudest > -12.0 || left > -24.0 || ! std::isfinite (peak);
                if (bad) std::printf ("      %s: %d restarts, peak %.2f, largest step %.3f, loudest second %.1f dB, %.1f dB left\n", job.preset, e->getRecoveryCount(), peak, step, loudest, left);
                restarts += e->getRecoveryCount(); clipped += peak > 1.0 ? 1 : 0; clicks += step > 0.3 ? 1 : 0;
                offLevel += loudest < -32.0 || loudest > -12.0 ? 1 : 0; hanging += left > -24.0 ? 1 : 0;
                quietest = std::min (quietest, loudest); loudestOfAll = std::max (loudestOfAll, loudest); largest = std::max (largest, step);
            }
            std::printf ("  %d phrases: the loudest second of each lies between %.1f and %.1f dB, the largest step from one sample to the next is %.3f\n", (int) jobs, quietest, loudestOfAll, largest);
            check (silent == 0 && restarts == 0 && clipped == 0, "Every sound plays its phrase: no restart, nothing over full level");
            check (clicks == 0, "no step from one sample to the next that would click (0.3 of full level)");
            check (offLevel == 0 && hanging == 0, "the loudest second of each lies between -32 and -12 dB, and three seconds after the last key 24 dB or more are gone");
        }

        // g) No two notes alike. With Human a player's bow is a hair heavier or lighter from note to note, nearer the bridge
        //    or further, the vibrato a moment sooner: never by more than the written most (kNuance), a desk by half of what
        //    a soloist does, nothing at Human 0, and the same song from its start the same way every time.
        {
            const auto played = [] (float human, int players, std::vector<NoteReading>& out)
            {
                ReadingParams rp; rp.human = human; rp.players = players; rp.alone = players == 1;
                StringReader reader;
                out.clear();
                for (int i = 0; i < 40; ++i)
                {
                    out.push_back (reader.down (rp, 67, 0.5f, 0, 0.7f));
                    for (int block = 0; block < 50; ++block) reader.advance (0.02f, block < 35 ? 1u : 0u);
                }
            };
            const auto widest = [] (const std::vector<NoteReading>& n, float NoteReading::* what)
            {
                float low = 1.0e9f, high = -1.0e9f;
                for (size_t i = 2; i < n.size(); ++i) { low = std::min (low, n[i].*what); high = std::max (high, n[i].*what); }      // (from the third on: none of them is the first of a line)
                return high - low;
            };
            std::vector<NoteReading> none, solo, again, desk12;
            played (0.0f, 1, none); played (0.5f, 1, solo); played (0.5f, 1, again); played (0.5f, 12, desk12);
            std::set<float> bows, places, levels;
            for (const auto& n : solo) { bows.insert (n.bow); places.insert (n.position); levels.insert (n.level); }
            bool same = true, kept = true;
            for (size_t i = 0; i < solo.size(); ++i)
            {
                same = same && solo[i].bow == again[i].bow && solo[i].level == again[i].level && solo[i].cents == again[i].cents;
                kept = kept && std::abs (solo[i].bow - none[i].bow) <= 1.5f * StringReader::kNuance.bow + 1.0e-6f
                            && std::abs (solo[i].position - none[i].position) <= 1.5f * StringReader::kNuance.position + 1.0e-6f
                            && std::abs (20.0f * std::log10 (solo[i].level / none[i].level)) <= StringReader::kNuance.levelDb + 1.0e-4f
                            && std::abs (solo[i].cents - none[i].cents) <= StringReader::kNuance.cents + 1.0e-4f
                            && solo[i].vibDelay >= 0.25f && solo[i].vibDelay <= 0.6f && solo[i].stroke == none[i].stroke;
            }
            std::printf ("  forty G4 of a soloist: the bow's weight moves over %.3f, its place over %.3f, the level over %.2f dB, the pitch over %.1f cents; a desk: %.3f, %.3f\n",
                         widest (solo, &NoteReading::bow), widest (solo, &NoteReading::position), 20.0 * std::log10 (1.0 + widest (solo, &NoteReading::level)), widest (solo, &NoteReading::cents),
                         widest (desk12, &NoteReading::bow), widest (desk12, &NoteReading::position));
            check (widest (none, &NoteReading::bow) == 0.0f && widest (none, &NoteReading::level) == 0.0f && widest (none, &NoteReading::cents) == 0.0f,
                   "No two notes alike: at Human 0 forty notes are forty times the same");
            check (bows.size() >= 38 && places.size() >= 38 && levels.size() >= 38 && kept, "at Human 50 % every one differs, by no more than the written most, and none becomes another stroke");
            check (same && within (widest (desk12, &NoteReading::bow), 0.5 * widest (solo, &NoteReading::bow), 1.0e-4), "the same song is played the same way again, and a desk differs half as much as a soloist");
        }

        // h) A change of stroke is prepared. In one colour: the first staccato after a bowed note is softer and longer, the
        //    next one is not; the first bowed note after them takes longer to come in. The notes of a chord are one
        //    stroke. A colour that comes in with another kind of stroke gets half of it, a colour that was playing all
        //    along none. Nothing of it at Human 0.
        {
            ReadingParams rp; rp.human = 0.5f; rp.players = 1; rp.alone = true; rp.lanes[1] = (int) StrokeLane::tremolo; rp.lanes[2] = (int) StrokeLane::bowed;
            StringReader reader;
            const auto wait = [&] (float seconds, uint32_t held = 0u) { for (float t = 0.0f; t < seconds; t += 0.01f) reader.advance (0.01f, held); };
            const auto bowedFirst = reader.down (rp, 60, 0.5f, 0, 0.8f); wait (0.8f, 1u);
            const auto shortFirst = reader.down (rp, 62, 0.5f, 0, 0.3f); wait (0.3f, 1u);
            const auto shortNext  = reader.down (rp, 64, 0.5f, 0, 0.3f); wait (0.3f, 1u);
            const auto bowedAgain = reader.down (rp, 65, 0.5f, 0, 0.8f); wait (0.005f, 1u);
            const auto inItsChord = reader.down (rp, 69, 0.5f, 0, 0.8f); wait (0.3f, 1u);
            const auto shakes     = reader.down (rp, 72, 0.5f, 1, 0.8f); wait (0.2f, 3u);       // (colour 2 comes in with a tremolo: it had rested)
            const auto goesOn     = reader.down (rp, 67, 0.5f, 0, 0.8f); wait (0.3f, 3u);       // (colour 1 was playing all along)
            ReadingParams still = rp; still.human = 0.0f;
            StringReader other;
            other.down (still, 60, 0.5f, 0, 0.8f); for (int i = 0; i < 80; ++i) other.advance (0.01f, 1u);
            const auto unprepared = other.down (still, 62, 0.5f, 0, 0.3f);
            std::printf ("  a staccato after a bowed note: %.0f %% of a prepared change, the next one %.0f %%, the bowed note after them %.0f %%, a colour that comes in shaking %.0f %%\n",
                         100.0f * shortFirst.poise, 100.0f * shortNext.poise, 100.0f * bowedAgain.poise, 100.0f * shakes.poise);
            check (bowedFirst.poise == 0.0f && shortFirst.poise == 1.0f && shortNext.poise == 0.0f && bowedAgain.poise == 1.0f && inItsChord.poise == 1.0f,
                   "A change of stroke is prepared: the first note of another kind in its colour, all the notes of its chord, and not the ones after");
            check (shakes.poise == 0.5f && goesOn.poise == 0.0f && unprepared.poise == 0.0f && unprepared.stroke == shortFirst.stroke,
                   "a colour that comes in with another kind of stroke gets half of it, one that was playing none, and at Human 0 there is none");
            // (what it is: against the same notes at Human 0, give or take what no two notes have alike)
            check (shortFirst.level < 0.92f * shortNext.level && shortFirst.length > shortNext.length && bowedAgain.attack > bowedFirst.attack + 0.015f
                   && shakes.attack > 0.03f, "the short stroke is softer and longer than the next, the bowed note and the tremolo take longer to come in");
        }

        // i) Heard: one violin plays the same note eight times. Against the same eight at Human 0 every one is a little
        //    louder or softer, and none by as much as three decibels.
        {
            EngineParameters p = oneViolin();
            double level[2][8] = {};
            for (int k = 0; k < 2; ++k)
            {
                p.layers.acHuman = k == 0 ? 0.5f : 0.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                const size_t note = (size_t) (0.8 * kSampleRate) / 16 * 16;
                std::vector<float> L (8 * note), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    const size_t in = at % note; const NoteKey key = (NoteKey) (1 + at / note);
                    if (in == 0) { NoteExpression x; x.colour = 0; x.lasts = 0.6f; e->noteOn (key, 67, 0.78f, x); }
                    if (in == (size_t) (0.6 * kSampleRate) / 16 * 16) e->noteOff (key);
                    e->render (L.data() + at, R.data() + at, 16);
                }
                for (size_t i = 0; i < 8; ++i) level[k][i] = dbOf (L, i * note + (size_t) (0.25 * kSampleRate), i * note + (size_t) (0.55 * kSampleRate));
            }
            double least = 100.0, most = 0.0;
            for (int i = 1; i < 8; ++i) { const double off = std::abs (level[0][i] - level[1][i]); least = std::min (least, off); most = std::max (most, off); }
            std::printf ("  one violin, G4 eight times: against Human 0 its notes are between %.2f and %.2f dB louder or softer\n", least, most);
            check (least > 0.01 && most < 3.0, "Heard: every note of a soloist differs a little from what it would be, and none by three decibels");
        }

        // j) Slides. At Human 0 every slur of a fifth takes the 60 ms that are written. With Human no two take the same
        //    time, most are over before they are a bend, and now and then one is carried over: longer, leaving late. A
        //    desk slides for a shorter time than a soloist. And of the long notes after a rest only some slide in.
        {
            ReadingParams rp; rp.players = 1; rp.alone = true;
            const auto slurs = [] (ReadingParams q, int count, std::vector<NoteReading>& out)
            {
                StringReader reader;
                for (int i = 0; i < count; ++i)
                {
                    auto r = reader.down (q, i % 2 == 0 ? 67 : 74, 0.5f, 0, 0.7f);
                    reader.glides (r, i % 2 == 0 ? 7.0f : -7.0f, q);
                    out.push_back (r);
                    for (int k = 0; k < 60; ++k) reader.advance (0.01f, 1u << 1);
                }
            };
            std::vector<NoteReading> exact, alive, again, desk;
            slurs (rp, 60, exact);
            rp.human = 0.5f; slurs (rp, 60, alive); slurs (rp, 60, again);
            auto many = rp; many.players = 12; many.alone = false; slurs (many, 60, desk);
            bool written = true, same = true, lateOnlyCarried = true;
            int carried = 0, different = 0; float shortest = 1.0f, longestQuick = 0.0f, quickSum = 0.0f, deskSum = 0.0f; int deskQuick = 0;
            for (size_t i = 0; i < exact.size(); ++i)
            {
                written = written && std::abs (exact[i].glideSeconds - 0.025f) < 1.0e-5f && exact[i].glideLate == 0.0f;
                same    = same && alive[i].glideSeconds == again[i].glideSeconds && alive[i].glideLate == again[i].glideLate;
                const bool isCarried = alive[i].glideLate > 0.0f;
                carried += isCarried ? 1 : 0;
                if (i > 0 && alive[i].glideSeconds != alive[i - 1].glideSeconds) ++different;
                if (! isCarried) { shortest = std::min (shortest, alive[i].glideSeconds); longestQuick = std::max (longestQuick, alive[i].glideSeconds); quickSum += alive[i].glideSeconds; }
                else lateOnlyCarried = lateOnlyCarried && alive[i].glideSeconds > 0.06f && std::abs (alive[i].glideFrom) > 2.0f;
                if (desk[i].glideLate == 0.0f) { deskSum += desk[i].glideSeconds; ++deskQuick; }
            }
            const float quickMean = quickSum / (float) std::max (1, 60 - carried), deskMean = deskSum / (float) std::max (1, deskQuick);
            std::printf ("  sixty slurs of a fifth by a soloist at Human 50 %%: %d carried over, the others take %.0f to %.0f ms (%.0f on average); a desk of twelve %.0f ms on average\n",
                         carried, 1000.0f * shortest, 1000.0f * longestQuick, 1000.0f * quickMean, 1000.0f * deskMean);
            check (written, "Slides: at Human 0 every one takes the time that is written");
            check (same && different >= 55 && shortest > 0.015f && longestQuick < 0.035f && carried >= 2 && carried <= 14 && lateOnlyCarried,
                   "with Human no two are alike, most are a finger put down, a few are carried over and heard, and the same song is played the same way");
            check (deskMean > 1.2f * quickMean && deskMean < 0.05f, "a desk, whose fingers do not land together, takes longer than a player alone");
            // (long notes after a rest)
            int slideIns[2] = {};
            for (int k = 0; k < 2; ++k)
            {
                ReadingParams q; q.human = k == 0 ? 0.0f : 0.5f; q.players = 1;
                StringReader reader;
                for (int i = 0; i < 40; ++i)
                {
                    slideIns[k] += reader.down (q, 67, 0.4f, 0, 1.5f).frill == (int) AcousticFrill::scoop ? 1 : 0;
                    for (int t = 0; t < 150; ++t) reader.advance (0.01f, 1u << 1);
                    for (int t = 0; t < 80; ++t)  reader.advance (0.01f, 0u);
                }
            }
            std::printf ("  forty long notes after a rest: %d slide in at Human 0, %d at Human 50 %%\n", slideIns[0], slideIns[1]);
            check (slideIns[0] == 40 && slideIns[1] >= 4 && slideIns[1] <= 18, "of the long notes after a rest only some slide in");
        }

        // k) A held note is not held still. A down-bow leans from the heavy end of the bow to its tip and an up-bow the
        //    other way, the arm wanders, and a line is louder toward its high notes. Nothing of it at Human 0, and a
        //    short stroke has no arm that wanders. Heard: one violin holds a note for four seconds, and its level moves
        //    more than at Human 0, without ever leaving the note.
        {
            ReadingParams rp; rp.human = 0.5f; rp.players = 1; rp.alone = true;
            StringReader reader;
            const auto wait = [&] (float seconds, uint32_t held = 0u) { for (float t = 0.0f; t < seconds; t += 0.01f) reader.advance (0.01f, held); };
            const auto down = reader.down (rp, 67, 0.5f, 0, 0.8f); wait (0.8f, 2u); wait (0.2f);
            const auto up   = reader.down (rp, 67, 0.5f, 0, 0.8f); wait (0.8f, 2u); wait (0.2f);
            const auto high = reader.down (rp, 74, 0.5f, 0, 0.8f); wait (0.8f, 2u); wait (0.2f);
            const auto tap  = reader.down (rp, 67, 0.5f, 0, 0.3f);
            ReadingParams still = rp; still.human = 0.0f;
            StringReader other;
            const auto plain = other.down (still, 67, 0.5f, 0, 0.8f);
            check (down.bowGoes == 1 && down.lean > 0.0f && up.bowGoes == -1 && up.lean < 0.0f && down.moves == StringReader::kMovesAlone && down.leanAt (0.0f) == 1.0f && down.leanAt (0.8f) == -1.0f,
                   "A held note is not held still: a down-bow leans from its heavy end to its tip, an up-bow the other way, and the arm wanders");
            check (plain.lean == 0.0f && plain.moves == 0.0f && tap.moves == 0.0f && tap.lean == 0.0f, "nothing of it at Human 0, and not on a short stroke");
            check (high.level > 1.05f * (high.bowGoes < 0 ? up.level : down.level), "a note above where its line has been is louder");

            EngineParameters p = oneViolin();
            double spread[2] = {}, least[2] = {};
            for (int k = 0; k < 2; ++k)
            {
                p.layers.acHuman = k == 0 ? 0.5f : 0.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L ((size_t) (4.6 * kSampleRate) / 16 * 16), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    if (at == 0) { NoteExpression x; x.colour = 0; x.lasts = 4.0f; e->noteOn (1, 67, 0.78f, x); }
                    if (at == (size_t) (4.0 * kSampleRate) / 16 * 16) e->noteOff (1);
                    e->render (L.data() + at, R.data() + at, 16);
                }
                // (the level of every tenth of a second from 0.8 to 3.6 s, with the vibrato evened out)
                double sum = 0.0, squares = 0.0; int count = 0; least[k] = 100.0;
                std::vector<double> levels;
                for (double t = 0.8; t < 3.6; t += 0.1) levels.push_back (dbOf (L, (size_t) (t * kSampleRate), (size_t) ((t + 0.33) * kSampleRate)));
                for (const double l : levels) { sum += l; ++count; }
                for (const double l : levels) { squares += (l - sum / count) * (l - sum / count); least[k] = std::min (least[k], l - sum / count); }
                spread[k] = std::sqrt (squares / count);
            }
            std::printf ("  one violin holds a G4 for four seconds: its level moves by %.2f dB (at Human 0: %.2f dB), and is never more than %.1f dB under its middle\n",
                         spread[0], spread[1], -least[0]);
            check (spread[0] > spread[1] + 0.1 && spread[0] < 2.0 && least[0] > -4.0, "Heard: the level of a held note moves more than at Human 0, and the note never drops out");
        }

        // l) A part that comes in among others is as loud as its notes are drawn: a tremolo that gets another pitch, a
        //    long note added to a chord and a colour that has rested take no longer to be there than a note alone.
        //    How softly a part enters is said by the velocity of its notes.
        {
            ReadingParams rp; rp.human = 0.5f; rp.players = 6; rp.lanes[1] = (int) StrokeLane::tremolo;
            const auto comes = [] (ReadingParams q, int colour, float lasts, float after, int secondColour)
            {
                StringReader reader;
                const auto first = reader.down (q, 62, 0.5f, colour, 4.0f);
                for (float t = 0.0f; t < after; t += 0.005f) reader.advance (0.005f, 1u << (colour + 1));
                return reader.down (q, 69, 0.5f, secondColour, lasts).attack - first.attack;
            };
            const float tremolo = comes (rp, 1, 3.0f, 1.5f, 1), longNote = comes (rp, 0, 3.0f, 1.5f, 0), otherColour = comes (rp, 0, 3.0f, 1.5f, 10);
            std::printf ("  a note that comes in among others takes this much longer than the first: a tremolo %.0f ms, a long bowed note %.0f ms, another colour %.0f ms\n",
                         1000.0f * tremolo, 1000.0f * longNote, 1000.0f * otherColour);
            check (std::abs (tremolo) < 0.25f && std::abs (longNote) < 0.25f && std::abs (otherColour) < 0.25f,
                   "A part that comes in among others is there as soon as a note alone: its entry is drawn, not decided for it");
        }

        // m) How a short stroke begins. At Human 0 every staccato begins as the stroke is written. With Human no two
        //    begin alike (the bow bites sooner or later, leans in more or less, scratches and knocks more or less), on
        //    average a shade more gently than written, and a held note has nothing of it. Heard: the approved way of
        //    playing them is untouched where nothing is read (the proof of the older sounds), and with the reading
        //    eight staccatos of one violin take longer to reach their loudest moment than at Human 0.
        {
            ReadingParams rp; rp.players = 1; rp.alone = true;
            const auto strokes = [] (ReadingParams q, float lasts, std::vector<NoteReading>& out)
            {
                StringReader reader;
                for (int i = 0; i < 40; ++i) { out.push_back (reader.down (q, 67, 0.6f, 0, lasts)); for (int k = 0; k < 50; ++k) reader.advance (0.01f, k < 20 ? 2u : 0u); }
            };
            std::vector<NoteReading> written, alive, again, held;
            strokes (rp, 0.2f, written);
            rp.human = 0.5f; strokes (rp, 0.2f, alive); strokes (rp, 0.2f, again); strokes (rp, 0.8f, held);
            bool plain = true, same = true, heldPlain = true, within = true; int different = 0; float rise = 0.0f, accent = 0.0f, knock = 0.0f;
            const auto& k = StringReader::kLands;
            for (size_t i = 0; i < written.size(); ++i)
            {
                const auto& b = alive[i].begins;
                plain     = plain && written[i].begins.rise == 1.0f && written[i].begins.accent == 1.0f && written[i].begins.scratch == 1.0f && written[i].begins.rubs == 1.0f && written[i].begins.knock == 1.0f;
                heldPlain = heldPlain && held[i].begins.rise == 1.0f && held[i].begins.knock == 1.0f;
                same      = same && b.rise == again[i].begins.rise && b.knock == again[i].begins.knock;
                within    = within && b.rise > k.riseSlower * std::exp2 (-k.rise) - 0.01f && b.rise < k.riseSlower * std::exp2 (k.rise) + 0.01f
                                   && std::abs (b.scratch - 1.0f) <= k.scratch + 1.0e-4f && std::abs (b.rubs - 1.0f) <= k.rubs + 1.0e-4f && b.accent > 0.7f && b.accent < 1.0f;
                if (i > 0 && b.rise != alive[i - 1].begins.rise) ++different;
                rise += b.rise / 40.0f; accent += b.accent / 40.0f; knock += b.knock / 40.0f;
            }
            std::printf ("  forty staccatos of a soloist at Human 50 %%: the bow takes %.2f times as long to bite on average, leans in %.2f times as hard, the box knocks %.2f times as much\n", rise, accent, knock);
            check (plain && heldPlain, "How a short stroke begins: as written at Human 0, and a held note has nothing of it");
            check (same && different == 39 && within && rise > 1.1f && accent < 0.95f && knock < 0.95f,
                   "with Human no two begin alike, on average a shade more gently, and the same song is played the same way");

            EngineParameters p = oneViolin();
            double takes[2] = {};
            for (int kind = 0; kind < 2; ++kind)
            {
                p.layers.acHuman = kind == 0 ? 0.5f : 0.0f;
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                const size_t note = (size_t) (0.5 * kSampleRate) / 16 * 16;
                std::vector<float> L (8 * note), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    const size_t in = at % note; const NoteKey key = (NoteKey) (1 + at / note);
                    if (in == 0) { NoteExpression x; x.colour = 0; x.lasts = 0.2f; e->noteOn (key, 67, 0.78f, x); }
                    if (in == (size_t) (0.2 * kSampleRate) / 16 * 16) e->noteOff (key);
                    e->render (L.data() + at, R.data() + at, 16);
                }
                // (when each stroke is loudest, in windows of 5 ms)
                for (size_t i = 0; i < 8; ++i)
                {
                    double top = -200.0; size_t when = 0;
                    for (size_t w = 0; w + 240 <= note / 2; w += 48) { const double l = dbOf (L, i * note + w, i * note + w + 240); if (l > top) { top = l; when = w; } }
                    takes[kind] += 1000.0 * (double) when / kSampleRate / 8.0;
                }
            }
            std::printf ("  eight staccatos of one violin are loudest %.1f ms after their start on average (at Human 0: %.1f ms)\n", takes[0], takes[1]);
            check (takes[0] > takes[1] && takes[0] < takes[1] + 40.0, "Heard: the bow is set down, not dropped: a stroke takes a little longer to be at its loudest");
        }

        // n) How the bow catches the string of a bowed note. At Human 0 every catch is the same clean one. With Human
        //    more than every second one is clean, in a third the string slips under a light bow, in one of nine it creaks
        //    under a heavy one, for a few hundredths of a second; a short stroke has a beginning of its own and none of this.
        {
            ReadingParams rp; rp.players = 1; rp.alone = true;
            const auto bowed = [] (ReadingParams q, float lasts, std::vector<NoteReading>& out)
            {
                StringReader reader;
                for (int i = 0; i < 200; ++i) { out.push_back (reader.down (q, 60 + i % 12, 0.6f, 0, lasts)); for (int k = 0; k < 100; ++k) reader.advance (0.01f, k < 70 ? 2u : 0u); }
            };
            std::vector<NoteReading> written, alive, again, shorts;
            bowed (rp, 0.8f, written);
            rp.human = 0.5f; bowed (rp, 0.8f, alive); bowed (rp, 0.8f, again); bowed (rp, 0.15f, shorts);
            int clean = 0, slips = 0, creaks = 0; bool plain = true, same = true, none = true, brief = true;
            for (size_t i = 0; i < alive.size(); ++i)
            {
                plain = plain && written[i].bite == 0.0f && written[i].biteBow == 0.0f;
                none  = none && shorts[i].bite == 0.0f && shorts[i].biteBow == 0.0f;
                same  = same && alive[i].bite == again[i].bite && alive[i].biteBow == again[i].biteBow;
                brief = brief && alive[i].biteFor >= StringReader::kBite.least && alive[i].biteFor <= StringReader::kBite.most && alive[i].biteAt (1.0f) == 0.0f;
                (alive[i].biteBow == 0.0f ? clean : alive[i].biteBow < 0.0f ? slips : creaks) += 1;
            }
            std::printf ("  two hundred bowed notes of a soloist at Human 50 %%: %d clean catches, %d where the string slips, %d where it creaks\n", clean, slips, creaks);
            check (plain && none, "How the bow catches the string: the same clean catch at Human 0, and a short stroke has none of it");
            check (same && brief && clean > 90 && clean < 130 && slips > 45 && slips < 85 && creaks > 10 && creaks < 40,
                   "with Human more than every second catch is clean, in a third the string slips, in one of nine it creaks for a moment, and the same song is played the same way");
        }

        // o) Every player a person. A line by itself stays with one player; four parts written in one colour keep
        //    their four players through a song; what a person is like is the same every time, differs from the next
        //    person, and is heard: two players do not play the same note alike, and each plays it like before.
        {
            ReadingParams rp; rp.players = 1; rp.alone = true; rp.human = 0.5f;
            StringReader line;
            bool one = true; int first = -1;
            const int tune[] = { 76, 62, 81, 55, 67, 88, 60, 72 };
            for (int i = 0; i < 8; ++i)
            {
                const auto r = line.down (rp, tune[i], 0.6f, 0, 0.45f);
                if (first < 0) first = r.person;
                one = one && r.person == first && r.persons == 1.0f;
                for (int k = 0; k < 50; ++k) line.advance (0.01f, k < 45 ? 2u : 0u);
            }
            StringReader four;
            const int chords[4][4] = { { 48, 55, 64, 72 }, { 53, 57, 65, 72 }, { 43, 59, 62, 74 }, { 48, 60, 64, 76 } };
            bool kept = true, apart = true; int chairs[4] = { -1, -1, -1, -1 };
            for (int c = 0; c < 8; ++c)
            {
                const int order[4] = { c % 4, (c + 1) % 4, (c + 2) % 4, (c + 3) % 4 };          // (the keys of a chord come in any order)
                for (int k = 0; k < 4; ++k)
                {
                    const int voice = order[k];
                    const auto r = four.down (rp, chords[c % 4][voice], 0.6f, 0, 0.95f);
                    if (c == 0) chairs[voice] = r.person;
                    else kept = kept && r.person == chairs[voice];
                }
                for (int k = 0; k < 100; ++k) four.advance (0.01f, k < 95 ? 2u : 0u);
            }
            for (int a = 0; a < 4; ++a) for (int b = a + 1; b < 4; ++b) apart = apart && chairs[a] != chairs[b];
            auto still = rp; still.human = 0.0f;
            StringReader plain;
            check (one, "Every player a person: a line by itself stays with one player, whatever it leaps");
            check (kept && apart, "four parts in one colour keep their four players from chord to chord");
            check (plain.down (still, 60, 0.6f, 0, 1.0f).persons == 0.0f, "and at Human 0 nobody is anybody");

            bool bounded = true; float furthest = 0.0f; int alike = 0;
            for (int who = 0; who < 40; ++who)
                for (int which = 0; which < 13; ++which)
                {
                    const float t = personTrait (who, which);
                    bounded = bounded && t >= -1.0f && t <= 1.0f && t == personTrait (who, which);
                    furthest = std::max (furthest, std::abs (t));
                    if (who > 0 && std::abs (t - personTrait (who - 1, which)) < 0.02f) ++alike;
                }
            check (bounded && furthest > 0.9f && alike < 20, "what a person is like is the same every time, within bounds, and not what the next person is like");

            EngineParameters p = oneViolin();
            p.layers.acHuman = 0.5f;
            std::vector<float> takes[3];
            double level[3] = {};
            for (int k = 0; k < 3; ++k)
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L ((size_t) (2.0 * kSampleRate) / 16 * 16), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    if (at == 0) { NoteExpression x; x.colour = k == 2 ? 5 : 0; x.lasts = 1.5f; e->noteOn (1, 67, 0.7f, x); }
                    if (at == (size_t) (1.5 * kSampleRate) / 16 * 16) e->noteOff (1);
                    e->render (L.data() + at, R.data() + at, 16);
                }
                level[k] = dbOf (L, (size_t) (0.6 * kSampleRate), (size_t) (1.4 * kSampleRate));
                takes[k] = L;
            }
            std::printf ("  the same G4 by the player of colour 1 twice, and by the player of colour 6: %.2f, %.2f and %.2f dB\n", level[0], level[1], level[2]);
            check (takes[0] == takes[1] && takes[0] != takes[2] && std::abs (level[0] - level[2]) < 4.0,
                   "Heard: a player plays the note as before, another player plays it another way, and no more than 4 dB apart");
        }

        // p) A slur is two notes that overlap, however short they are. A short note that begins while the note before
        //    it in its colour is nearly over is bowed on, and so is one that follows a short stroke; the notes of a
        //    chord, which begin together, stay the strokes they are; and so do short notes that only touch.
        {
            using Stroke = AcousticArticulation;
            ReadingParams rp; rp.players = 1; rp.alone = true; rp.shortPlays = (int) ShortPlays::staccato;
            StringReader reader;
            const auto alone = reader.down (rp, 67, 0.6f, 0, 0.12f), under = reader.down (rp, 69, 0.6f, 0, 0.12f, true);
            check (alone.stroke == (int) Stroke::staccato && under.stroke == (int) Stroke::sustain,
                   "the reader: a short note is a short stroke, and the same note under the end of the one before it is bowed");

            EngineParameters p = oneViolin();
            p.layers.acAutoShort = (int) ShortPlays::staccato;
            // (what is drawn: at seconds, for seconds, key; the stroke the last note of each must get)
            struct Drawn { double at, lasts; int key; };
            const Drawn slurred[]  = { { 0.0, 0.60, 67 }, { 0.55, 0.20, 69 }, { 0.70, 0.20, 71 } };      // long, then two short ones under it
            const Drawn fromShort[] = { { 0.0, 0.20, 67 }, { 0.15, 0.20, 69 } };                           // a short stroke, and a note under its end
            const Drawn chord[]    = { { 0.0, 0.15, 67 }, { 0.0, 0.15, 71 }, { 0.0, 0.15, 74 } };          // three that begin together
            const Drawn touching[] = { { 0.0, 0.15, 67 }, { 0.15, 0.15, 69 } };                            // one ends where the next begins
            int got[4] = {}, restarts = 0; double step = 0.0;
            const auto play = [&] (const Drawn* notes, int count, int which)
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L ((size_t) (1.2 * kSampleRate) / 16 * 16), R (L.size());
                bool last = false;
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    const double now = (double) at / kSampleRate, next = (double) (at + 16) / kSampleRate;
                    for (int i = 0; i < count; ++i)
                    {
                        if (notes[i].at >= now && notes[i].at < next)
                        {
                            NoteExpression x; x.colour = 0; x.lasts = (float) notes[i].lasts;
                            e->noteOn (i + 1, notes[i].key, 0.6f, x);
                            last = i == count - 1;
                        }
                        const double ends = notes[i].at + notes[i].lasts;
                        if (ends >= now && ends < next) e->noteOff (i + 1);
                    }
                    e->render (L.data() + at, R.data() + at, 16);
                    if (last) { got[which] = e->getStrokeNow (0); last = false; }
                }
                restarts += e->getRecoveryCount();
                for (size_t i = 1; i < L.size(); ++i) step = std::max (step, (double) std::abs (L[i] - L[i - 1]));
            };
            play (slurred, 3, 0); play (fromShort, 2, 1); play (chord, 3, 2); play (touching, 2, 3);
            std::printf ("  short notes drawn under the one before: stroke %d; under a short stroke: %d; a chord: %d; touching: %d (0 is the bow, 1 staccato); largest step %.3f\n",
                         got[0], got[1], got[2], got[3], step);
            check (got[0] == (int) Stroke::sustain && got[1] == (int) Stroke::sustain && got[2] == (int) Stroke::staccato && got[3] == (int) Stroke::staccato
                   && restarts == 0 && step < 0.2,
                   "Heard: overlapping short notes are bowed on, also after a short stroke; a chord and touching notes are short strokes; no click");
        }

        // q) How a bowed note lands, and what a player alone does with the fingers. A loud held note begins with the
        //    noise of the hair and a shade over its level, a soft one hardly, a note inside a slur not at all, and a
        //    quick note has less of it than a long one; the bow's steady noise falls as the note gets louder. A slur
        //    of a player alone is a finger put down: a third of a semitone of the way at most, unless the slide is
        //    carried. A fiddle cuts a repeated note and rolls a long one. A tremolo that is read
        //    begins under itself with strokes less deep.
        {
            using Stroke = AcousticArticulation;
            ReadingParams rp; rp.players = 1; rp.alone = true; rp.human = 0.5f;
            float hiss[4] = {}, lands[4] = {}, rosin[2] = {};
            auto bows = rp; bows.shortPlays = (int) ShortPlays::bowed;       // (a quick note that is bowed, not a short stroke)
            {
                StringReader reader;
                for (int i = 0; i < 40; ++i)
                {
                    const auto loud = reader.down (rp, 67, 0.95f, 0, 1.0f), soft = reader.down (rp, 67, 0.3f, 0, 1.0f),
                               quick = reader.down (bows, 67, 0.95f, 0, 0.27f), slurred = reader.down (rp, 69, 0.95f, 0, 1.0f, true);
                    const NoteReading* all[4] = { &loud, &soft, &quick, &slurred };
                    for (int k = 0; k < 4; ++k) { hiss[k] += all[k]->begins.hiss / 40.0f; lands[k] += all[k]->lands / 40.0f; }
                    rosin[0] = loud.rosin; rosin[1] = soft.rosin;
                    for (int t = 0; t < 100; ++t) reader.advance (0.01f, 0u);
                }
            }
            std::printf ("  a bow lands: a loud note with %.1f times the noise of its start and %.1f dB over, a soft one %.1f and %.1f, a quick loud one %.1f and %.1f, a slurred one %.1f and %.1f\n",
                         hiss[0], lands[0], hiss[1], lands[1], hiss[2], lands[2], hiss[3], lands[3]);
            check (hiss[0] > 4.0f && lands[0] > 2.5f && hiss[1] < 2.2f && lands[1] < 0.3f, "A loud held note lands with the noise of the hair and over its level, a soft one hardly");
            check (hiss[2] > 1.5f && hiss[2] < 0.85f * hiss[0] && lands[2] < 0.85f * lands[0] && std::abs (hiss[3] - 1.0f) < 1.0e-3f && lands[3] == 0.0f, "a quick note has less of it than a long one, and a note inside a slur none");
            check (rosin[0] < 0.5f * rosin[1], "the steady noise of the bow falls as the note gets louder");

            // Heard: the first 40 ms of a loud note of one violin are noisier, against their level, than the held note
            EngineParameters p = oneViolin();
            double startNoise = 0.0, heldNoise = 0.0; int restarts = 0;
            {
                auto e = std::make_unique<JousimiesEngine>();
                e->prepare (kSampleRate); e->setParameters (p, true);
                std::vector<float> L ((size_t) (1.2 * kSampleRate) / 16 * 16), R (L.size());
                for (size_t at = 0; at < L.size(); at += 16)
                {
                    if (at == 0) { NoteExpression x; x.colour = 0; x.lasts = 1.0f; e->noteOn (1, 69, 0.95f, x); }
                    e->render (L.data() + at, R.data() + at, 16);
                }
                restarts = e->getRecoveryCount();
                // (noise: what is left above 6 kHz of the second difference, against the level of the stretch)
                const auto share = [&] (double from, double to)
                {
                    double all = 0.0, high = 0.0;
                    for (size_t i = (size_t) (from * kSampleRate) + 2; i < (size_t) (to * kSampleRate); ++i)
                    {
                        const double d = (double) L[i] - 2.0 * L[i - 1] + L[i - 2];
                        all += (double) L[i] * L[i]; high += d * d;
                    }
                    return 10.0 * std::log10 ((high + 1.0e-20) / (all + 1.0e-20));
                };
                startNoise = share (0.0, 0.04); heldNoise = share (0.6, 1.0);
                bool finite = true;
                for (const float v : L) finite = finite && std::isfinite (v);
                check (finite && restarts == 0, "a note that lands is sound all the way, and nothing starts anew");
            }
            std::printf ("  one violin, a loud A4: the top of its first 40 ms is %.1f dB against their level, of the held note %.1f dB\n", startNoise, heldNoise);
            check (startNoise > heldNoise + 4.0, "Heard: the start of a loud note has the noise of the hair, the held note has not");

            // the fingers of a player alone
            {
                StringReader reader;
                float most = 0.0f, longest = 0.0f; int carried = 0;
                for (int i = 0; i < 200; ++i)
                {
                    auto r = reader.down (rp, 74, 0.6f, 0, 0.6f);
                    reader.glides (r, 7.0f, rp);
                    if (r.glideLate > 0.0f) { ++carried; continue; }
                    most = std::max (most, std::abs (r.glideFrom)); longest = std::max (longest, r.glideSeconds);
                }
                auto desk = rp; desk.players = 6; desk.alone = false;
                auto d = reader.down (desk, 74, 0.6f, 0, 0.6f);
                reader.glides (d, 7.0f, desk);
                std::printf ("  a fifth slurred by one player: %.2f semitones of the way are heard at most, in %.0f ms at most; %d of 200 were carried; a desk: %.2f semitones\n",
                             most, 1000.0f * longest, carried, std::abs (d.glideFrom));
                check (most <= 0.34f && longest <= 0.034f && carried > 0 && carried < 100, "A slur of a player alone is a finger put down, and only a slide that is carried is heard");
                check (std::abs (d.glideFrom) > 1.0f, "a desk slides as it did");
            }
            {
                auto fiddle = rp; fiddle.frills = 1.0f; fiddle.shortPlays = (int) ShortPlays::bowed;
                auto plain = rp; plain.frills = 0.5f;
                StringReader reader, other;
                int cuts = 0, rolls = 0, none = 0; bool within = true;
                for (int i = 0; i < 60; ++i)
                {
                    const auto before = reader.down (fiddle, 67, 0.6f, 0, 0.25f), again = reader.down (fiddle, 67, 0.6f, 0, 0.25f), longNote = reader.down (fiddle, 71, 0.6f, 0, 0.6f);
                    (void) before;
                    const auto asWritten = other.down (plain, 67, 0.6f, 0, 0.6f);
                    if (again.flicks[0].lasts > 0.0f && again.flicks[0].at == 0.0f) ++cuts;
                    if (longNote.flicks[0].lasts > 0.0f && longNote.flicks[1].lasts > 0.0f && longNote.flicks[1].semis < 0.0f) ++rolls;
                    if (asWritten.flicks[0].lasts == 0.0f && asWritten.flicks[1].lasts == 0.0f) ++none;
                    for (const auto& f : longNote.flicks) within = within && f.lasts < 0.04f && std::abs (f.semis) <= 2.0f && (f.lasts == 0.0f || longNote.flicksAt (f.at + 0.5f * f.lasts) == f.semis);
                    for (int t = 0; t < 30; ++t) { reader.advance (0.01f, 0u); other.advance (0.01f, 0u); }
                }
                std::printf ("  a fiddle, sixty times a short note and a long one: %d cuts, %d rolls; with Frills halfway %d of 60 notes have neither\n", cuts, rolls, none);
                // (a fiddle's upslide: from a half step under, quicker on a quick note, never in a straight line; some long notes fall)
                int slides = 0, falls = 0; float quickFor = 0.0f, slowFor = 0.0f; bool halfStep = true, bent = true;
                for (int i = 0; i < 200; ++i)
                {
                    const auto leant = reader.down (fiddle, 62 + i % 5, 0.9f, 0, i % 2 == 0 ? 0.18f : 0.7f);
                    if (leant.slideFor > 0.0f)
                    {
                        ++slides; (i % 2 == 0 ? quickFor : slowFor) = std::max (i % 2 == 0 ? quickFor : slowFor, leant.slideFor);
                        halfStep = halfStep && leant.slideFrom <= -0.8f && leant.slideFrom >= -1.0f && leant.flicksAt (0.0f) == leant.slideFrom && leant.flicksAt (leant.slideFor) == 0.0f;
                        bent     = bent && std::abs (leant.flicksAt (0.5f * leant.slideFor) - 0.5f * leant.slideFrom) > 0.08f;
                    }
                    if (leant.fallFor > 0.0f) { ++falls; bent = bent && std::abs (leant.flicksAt (leant.fallAt + leant.fallFor) + 1.0f) < 0.01f; }
                    for (int t = 0; t < 30; ++t) reader.advance (0.01f, 0u);
                }
                std::printf ("  a fiddle, 200 leant-on notes: %d slide up from a half step (a quick note in %.0f ms at most, a long one in %.0f), %d fall at their end\n", slides, 1000.0f * quickFor, 1000.0f * slowFor, falls);
                check (slides > 80 && halfStep && bent && quickFor < 0.08f && slowFor > 0.1f && falls > 3, "a fiddle slides up from a half step, quickly on a quick note and never in a straight line, and some long notes fall");
                check (cuts >= 40 && rolls >= 2 && rolls <= 50 && none == 60 && within, "A fiddle cuts notes and rolls long ones with a flick of a finger, and only a fiddle");
            }
            {
                auto desk = rp; desk.players = 6; desk.alone = false; desk.lanes[1] = (int) StrokeLane::tremolo;
                auto still = desk; still.human = 0.0f;
                StringReader reader, other;
                (void) reader.down (desk, 62, 0.5f, 0, 4.0f);
                for (int t = 0; t < 300; ++t) reader.advance (0.005f, 2u);
                (void) reader.down (desk, 69, 0.5f, 0, 3.0f);
                const auto shakes = reader.down (desk, 62, 0.5f, 1, 2.0f), written = other.down (still, 62, 0.5f, 1, 2.0f);
                std::printf ("  a tremolo that is read: stroke %d, its strokes %.2f as deep, %.1f dB at first; at Human 0 %.2f and %.1f dB\n", shakes.stroke, shakes.begins.shake, shakes.lands, written.begins.shake, written.lands);
                check (shakes.stroke == (int) Stroke::tremolo && shakes.begins.shake < 0.8f && shakes.lands < -4.0f && written.begins.shake == 1.0f && written.lands == 0.0f,
                       "A tremolo that is read begins under itself with strokes less deep, and at Human 0 as it is written");
            }
            {
                // What was heard on the phrases and is measured there: a soft held note
                // keeps its bow weight, a low note of a player alone has little of the bow's noise and does not overshoot,
                // a quick note is played together and at once, a read tremolo is bright, a fiddle slides into long notes.
                auto desk = rp; desk.players = 6; desk.alone = false;
                StringReader reader;
                (void) reader.down (desk, 60, 0.7f, 0, 0.15f);
                for (int t = 0; t < 100; ++t) reader.advance (0.005f, 0u);                  // (the pluck is let go: nothing is held)
                const auto comes = reader.down (desk, 72, 0.5f, 1, 4.0f);
                for (int t = 0; t < 800; ++t) reader.advance (0.005f, 0u);
                const auto alone = reader.down (desk, 72, 0.5f, 1, 4.0f);                   // (nobody has played for four seconds)
                check (std::abs (comes.attack - alone.attack) < 0.25f, "A part that comes in after plucks is there as soon as one that begins alone");
                StringReader a, b, c;
                auto still = desk; still.human = 0.0f;
                const auto soft = a.down (still, 69, 0.3f, 0, 2.0f), loud = a.down (still, 69, 1.0f, 0, 2.0f), softStroke = a.down (still, 69, 0.3f, 0, 0.1f);
                std::printf ("  a held A4 of a desk: Bow %+.2f soft and %+.2f loud; a short stroke %+.2f\n", soft.bow, loud.bow, softStroke.bow);
                check (soft.bow > loud.bow + 0.15f && softStroke.bow < 0.0f, "A soft held note keeps its bow weight, a soft short stroke is as it was");
                auto one = rp; one.human = 0.0f;
                const auto low = b.down (one, 48, 0.95f, 0, 2.0f), high = b.down (one, 76, 0.95f, 0, 2.0f);
                std::printf ("  one player, loud: C3 has %.2f of the noise and begins %+.1f dB, E5 %.2f and %+.1f dB\n", low.rosin, low.lands, high.rosin, high.lands);
                check (low.rosin < 0.5f * high.rosin && low.lands < 0.0f && high.lands > 0.0f && low.attack > high.attack + 0.02f, "The lowest notes of a player alone have little of the bow's noise, do not overshoot and take their time");
                auto bows = desk; bows.shortPlays = (int) ShortPlays::bowed;
                const auto quick = c.down (bows, 67, 0.7f, 0, 0.12f), slow = c.down (bows, 69, 0.7f, 0, 0.8f);
                std::printf ("  a quick bowed note of a desk: the players %.2f as far apart, in %.0f ms; a long one %.2f\n", quick.apart, 1000.0f * quick.attack, slow.apart);
                check (quick.apart < 0.3f && slow.apart == 1.0f && quick.attack < 0.005f && quick.late == 0.0f, "A quick bowed note is played together and at once");
                auto shaking = desk; shaking.lanes[1] = (int) StrokeLane::tremolo;
                const auto softShake = c.down (shaking, 62, 0.3f, 1, 2.0f), loudShake = c.down (shaking, 64, 0.95f, 1, 2.0f);
                check (loudShake.begins.bright > 2.0f && softShake.begins.bright > 1.5f * loudShake.begins.bright && softShake.lands < loudShake.lands - 3.0f && softShake.level < 1.0f,
                       "A tremolo that is read is bright, and a soft one more so and longer on its way in");
                auto fiddle = rp; fiddle.frills = 1.0f; fiddle.shortPlays = (int) ShortPlays::bowed;
                StringReader f;
                int longSlides = 0, shortSlides = 0;
                for (int i = 0; i < 100; ++i)
                {
                    if (f.down (fiddle, 62 + i % 7, 0.6f, 0, 1.2f).slideFor > 0.0f) ++longSlides;
                    for (int t = 0; t < 30; ++t) f.advance (0.01f, 0u);
                    if (f.down (fiddle, 64 + i % 5, 0.6f, 0, 0.15f).slideFor > 0.0f) ++shortSlides;
                    for (int t = 0; t < 30; ++t) f.advance (0.01f, 0u);
                }
                std::printf ("  a fiddle at a plain velocity: %d of 100 long notes are slid into, %d of 100 short ones\n", longSlides, shortSlides);
                check (longSlides > 50 && shortSlides < 25, "A fiddle slides into the notes that have room for it, whatever the velocity");
                // Staccato, marked: short notes as Staccato has them, a longer one is marked, a slurred or a very long one is bowed.
                {
                    auto fast = desk; fast.shortPlays = (int) ShortPlays::marked;
                    auto plainly = desk; plainly.shortPlays = (int) ShortPlays::staccato;
                    StringReader k, l;
                    const auto eighth = k.down (fast, 67, 0.7f, 0, 0.2f), quarter = k.down (fast, 69, 0.7f, 0, 0.6f), whole = k.down (fast, 71, 0.7f, 0, 2.5f);
                    const auto softly = k.down (fast, 72, 0.45f, 0, 0.6f);
                    const auto before = l.down (plainly, 69, 0.7f, 0, 0.6f);
                    check (eighth.stroke == (int) Stroke::staccato && quarter.stroke == (int) Stroke::marcato && whole.stroke == (int) Stroke::sustain && softly.stroke == (int) Stroke::sustain && before.stroke == (int) Stroke::sustain,
                           "Staccato, marked: a short note is a staccato, a longer one is marked, a long one and a soft one are bowed; Staccato alone marks nothing");
                }
                // A section whose Legato glide is over three quarters means its slides; below that, and alone, players slur as before.
                {
                    auto soul = desk; soul.glide = 0.85f; soul.human = 0.5f;
                    auto plain = soul; plain.glide = 0.75f;
                    int slid = 0, plainly = 0; float longest = 0.0f;
                    StringReader k, l;
                    for (int i = 0; i < 40; ++i)
                    {
                        auto a = k.down (soul, 60, 0.7f, 0, 1.0f);  k.glides (a, 4.0f, soul);
                        auto b = l.down (plain, 60, 0.7f, 0, 1.0f); l.glides (b, 4.0f, plain);
                        slid += a.glideOwn && a.glideFrom == 4.0f && a.glideSeconds > 0.08f ? 1 : 0; plainly += b.glideOwn || b.glideSeconds > 0.12f ? 1 : 0; longest = std::max (longest, a.glideSeconds);
                        for (int t = 0; t < 30; ++t) { k.advance (0.01f, 0u); l.advance (0.01f, 0u); }
                    }
                    std::printf ("  a desk, forty slurs of a third: at Legato glide 85 %% %d are slides that every player makes alone, all the way and in more than 80 ms (the longest %.0f ms), at 75 %% %d\n", slid, 1000.0f * longest, plainly);
                    check (slid >= 36 && plainly < 12 && longest < 0.4f, "A section with Legato glide over three quarters slides into every slurred note, and below that as players slur");
                }
                // The bowed string (BowedString.h): it speaks on every key at every sample rate, under a light, a plain and a heavy
                // bow, near the bridge and far from it, and after a turn of the bow it swings evenly again.
                {
                    auto string = std::make_unique<BowedStrings>();
                    const auto square = [] (double v) { return v * v; };
                    const auto inDb   = [] (float v) { return 20.0f * std::log10 (v + 1.0e-9f); };
                    float softest = 9.0f, loudest = 0.0f, roughest = 0.0f; bool finite = true; int tried = 0, usual = 0, thin = 0;
                    for (const float rate : { 88200.0f, 96000.0f, 192000.0f })
                        for (int key = 28; key <= 100; key += 6)
                            for (const float place : { 0.06f, 0.08f, 0.1f, BowedStrings::kFarthest })
                                for (const float weight : { BowedStrings::lightest (place), std::max (BowedStrings::kWeight, BowedStrings::lightest (place)), BowedStrings::kMostWeight })
                                {
                                    const int period = (int) std::lround (rate / midiNoteToHz ((float) key));       // (whole steps, so that one swing can be laid over the next)
                                    string->setRate (rate); string->start (0, (float) period); string->aim (0, (float) period, place);
                                    float speed = 0.0f; const float gains = 1.0f / (0.014f * rate);
                                    std::vector<float> y ((size_t) (0.6f * rate));
                                    for (size_t i = 0; i < y.size(); ++i)
                                    {
                                        speed += clampf ((i < y.size() / 2 ? 1.0f : -1.0f) - speed, -gains, gains);
                                        y[i] = 2.0f * place * string->step (1, speed, weight * (0.32f + 0.68f * std::abs (speed))).sum();
                                        finite = finite && std::isfinite (y[i]);
                                    }
                                    double sum = 0.0, all = 0.0, off = 0.0; const size_t from = y.size() - (size_t) (0.1f * rate), count = y.size() - from;
                                    for (size_t i = from; i < y.size(); ++i) sum += y[i];
                                    for (size_t i = from; i < y.size(); ++i) { all += square (y[i] - sum / (double) count); off += square (y[i] - y[i - (size_t) period]); }
                                    const float level = (float) std::sqrt (all / (double) count);
                                    softest = std::min (softest, level); loudest = std::max (loudest, level); ++tried; if (place > 0.075f) { ++usual; thin += level < 0.36f ? 1 : 0; }
                                    if (weight == BowedStrings::kWeight && place > 0.08f && key >= 40) roughest = std::max (roughest, (float) std::sqrt (0.5 * off / std::max (1.0e-12, all)));
                                }
                    std::printf ("  the bowed string, %d ways: from %.1f to %.1f dB; 0.2 s after a turn of the bow one swing differs from the next by at most %.1f dB; %d of %d away from the bridge slip twice a swing\n", tried, inDb (softest), inDb (loudest), inDb (roughest), thin, usual);
                    check (finite && softest > 0.2f && loudest < 1.2f && 50 * thin <= usual && roughest < 0.4f, "The bowed string speaks on every key, under every bow, at every sample rate, and swings evenly after a turn");
                }
                // Tremolo: how hard a tremolo shakes is the player's to set. Body: at nothing a box is as it was built,
                // turned up its wide dip and hill stand where the recorded instrument has them.
                auto gently = shaking; gently.shakes = 0.0f;
                auto hard = shaking;   hard.shakes = 2.0f;
                StringReader g, h, m;
                const auto shimmer = g.down (gently, 64, 0.95f, 1, 2.0f), apart = h.down (hard, 64, 0.95f, 1, 2.0f), usual = m.down (shaking, 64, 0.95f, 1, 2.0f);
                check (shimmer.begins.bright == 0.0f && apart.begins.bright > 1.9f * usual.begins.bright && usual.begins.bright > 2.0f, "Tremolo: a shimmer has none of the brightness of the strokes, at the most it is twice as much");
                const int cellos = 1, dipAt = 2 + AcousticBodies::kPeaks;
                const auto built = AcousticBodies::design (cellos, 0, 0.0f, 0.0f, 1.0f), same = AcousticBodies::design (cellos, 0, 0.0f, 0.0f, 1.0f, 0.0f), more = AcousticBodies::design (cellos, 0, 0.0f, 0.0f, 1.0f, 1.0f);
                bool asBuilt = true;
                for (size_t i = 0; i < built.size(); ++i) asBuilt = asBuilt && built[i].hz == same[i].hz && built[i].gainDb == same[i].gainDb && built[i].q == same[i].q;
                std::printf ("  the cello's box: its dip at %.0f Hz %+.1f dB and its hill at %.0f Hz %+.1f dB; with Body %.0f Hz %+.1f dB and %.0f Hz %+.1f dB\n",
                             built[(size_t) dipAt].hz, built[(size_t) dipAt].gainDb, built[(size_t) dipAt + 1].hz, built[(size_t) dipAt + 1].gainDb,
                             more[(size_t) dipAt].hz, more[(size_t) dipAt].gainDb, more[(size_t) dipAt + 1].hz, more[(size_t) dipAt + 1].gainDb);
                check (asBuilt && more[(size_t) dipAt].hz > 1.3f * built[(size_t) dipAt].hz && more[(size_t) dipAt + 1].gainDb > built[(size_t) dipAt + 1].gainDb + 3.0f,
                       "Body: at nothing a box is as it was built; turned up, the cello's dip and hill stand higher");
            }
        }
    }

    if (section ("36", "A singer who sings no note twice, and a choir that is alive (voiceAlive)"))
    {
        auto withAlive = [] (const std::string& name, float alive)
        {
            for (const auto& p : factoryBank())
                if (p.name == name) { auto e = presets::parametersFrom (p.text); e.layers.voiceAlive = alive; return e; }
            std::printf ("  !! no factory preset called %s\n", name.c_str());
            ++failures;
            return EngineParameters {};
        };
        // A line, legato and struck, with overlapping keys, at any sample rate: rendered in blocks of 64.
        struct Heard { bool finite = true; float peak = 0.0f, jump = 0.0f; double level = 0.0; };
        auto sings = [] (const EngineParameters& p, double rate, int middle, double overlap, int chord)
        {
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (rate);
            e->setParameters (p, true);
            const int steps[] = { 0, 2, 4, 7, 4, -3, 0 }, count = 7;
            std::vector<float> L (64), R (64);
            Heard h;
            double sum = 0.0;
            long   counted = 0;
            float  was = 0.0f;
            int    on = 0, off = 0;
            const int blocks = (int) (count * 0.7 * rate / 64) + (int) (rate / 64);
            for (int b = 0; b < blocks; ++b)
            {
                const double now = b * 64 / rate;
                while (on < count && now >= 0.7 * on)               { for (int c = 0; c < chord; ++c) e->noteOn ((NoteKey) (10 * on + c + 1), middle + steps[on] + 5 * c, 0.75f); ++on; }
                while (off < count && now >= 0.7 * (off + 1) + overlap) { for (int c = 0; c < chord; ++c) e->noteOff ((NoteKey) (10 * off + c + 1)); ++off; }
                e->render (L.data(), R.data(), 64);
                for (int i = 0; i < 64; ++i)
                {
                    const float x = 0.5f * (L[(size_t) i] + R[(size_t) i]);
                    h.finite = h.finite && std::isfinite (L[(size_t) i]) && std::isfinite (R[(size_t) i]);
                    h.peak = std::max (h.peak, std::abs (x));
                    h.jump = std::max (h.jump, std::abs (x - was));
                    was = x;
                    if (now > 0.3 && now < 0.7 * count) { sum += (double) x * x; ++counted; }
                }
            }
            h.level = 10.0 * std::log10 (sum / (double) std::max (1L, counted) + 1.0e-12);
            return h;
        };
        const struct { const char* name; int middle; } singers[] = { { "Tenor Lament", 57 }, { "Alto Lead", 64 }, { "Soprano over the Break", 72 }, { "Dona Solo", 69 }, { "Baritone Mise", 52 },
                                                                      { "Latin Duet", 67 }, { "Studio Ahs", 60 }, { "Sopranos of the Sunrise", 69 }, { "Cathedral of Voices", 57 }, { "Lone Soprano", 69 } };
        bool   finite = true;
        double furthest = 0.0, sharpest = 0.0;
        for (const auto& s : singers)
        {
            const auto before = withAlive (s.name, 0.0f), after = withAlive (s.name, 1.0f);
            for (const double overlap : { -0.1, 0.0, 0.09 })
            {
                const auto a = sings (before, 48000.0, s.middle, overlap, 1), b = sings (after, 48000.0, s.middle, overlap, 1);
                finite = finite && a.finite && b.finite;
                furthest = std::max (furthest, std::abs (b.level - a.level));
                // (a click is a step between two samples that is large for how loud it is)
                sharpest = std::max (sharpest, 20.0 * std::log10 ((b.jump / std::pow (10.0, b.level / 20.0)) / (a.jump / std::pow (10.0, a.level / 20.0))));
                if (std::abs (b.level - a.level) > 4.5) std::printf ("  %s, overlap %.2f s: %.1f dB, was %.1f\n", s.name, overlap, b.level, a.level);
            }
        }
        std::printf ("  ten singers and choirs on a line of seven notes, detached, joined and overlapped: at most %.1f dB from the level without it, the sharpest step %+.1f dB against without it\n", furthest, sharpest);
        check (finite, "Alive: no sample that is not a number");
        // (somebody alone gets louder where a line goes up, as recorded singers do: kClimbs, and this line goes up most of the time)
        check (furthest < 4.5, "Alive: as loud as without it, give or take what a line does");
        check (sharpest < 9.0, "Alive: nothing clicks, however the keys are joined");
        double apart = 0.0;
        for (const char* name : { "Tenor Lament", "Studio Ahs", "Cathedral of Voices" })
        {
            const auto p = withAlive (name, 1.0f);
            const double at48 = sings (p, 48000.0, 57, 0.0, 3).level;
            for (const double rate : { 44100.0, 88200.0, 96000.0, 192000.0 })
            {
                const auto h = sings (p, rate, 57, 0.0, 3);
                finite = finite && h.finite && h.peak <= 1.0f;
                apart = std::max (apart, std::abs (h.level - at48));
            }
        }
        std::printf ("  chords of three from 44.1 to 192 kHz: at most %.1f dB from the level at 48 kHz\n", apart);
        check (finite && apart < 3.0, "Alive: the same at every sample rate, chords too");

        // One key after a rest: the voice comes in within milliseconds, not from one sample to the next. How far the first two of them are
        // under the note's loudest sample of its first 50 ms.
        auto oneLine = [] (const EngineParameters& p, const std::vector<std::array<double, 3>>& keys, double seconds, bool known)
        {
            auto e = std::make_unique<JousimiesEngine>();
            e->prepare (48000.0);
            e->setParameters (p, true);
            std::vector<float> all, L (16), R (16);
            size_t on = 0, off = 0;
            for (int b = 0; b < (int) (seconds * 3000.0); ++b)
            {
                const double now = b * 16 / 48000.0;
                while (off < on && now >= keys[off][0] + keys[off][1])  { e->noteOff ((NoteKey) (off + 1)); ++off; }
                while (on < keys.size() && now >= keys[on][0]) { NoteExpression x; if (known) x.lasts = (float) keys[on][1]; e->noteOn ((NoteKey) (on + 1), (int) keys[on][2], 0.75f, x); ++on; }
                e->render (L.data(), R.data(), 16);
                for (int i = 0; i < 16; ++i) all.push_back (0.5f * (L[(size_t) i] + R[(size_t) i]));
            }
            return all;
        };
        auto dry = [] (const std::string& name, float alive)
        {
            for (const auto& p : factoryBank())
                if (p.name == name)
                {
                    auto values = presets::valuesOf (p.text);
                    values["fxRvOn"] = values["fxDlOn"] = 0.0f;
                    values["voiceAlive"] = alive;
                    return presets::parametersFromValues (values, presets::fxOrderOf (p.text));
                }
            ++failures;
            return EngineParameters {};
        };
        double steepest = -100.0;
        for (const char* name : { "Tenor Lament", "Soprano over the Break" })
        {
            const int key = name[0] == 'T' ? 57 : 72;
            const auto x = oneLine (dry (name, 1.0f), { { 0.2, 0.5, (double) key }, { 1.6, 0.5, (double) key + 2 }, { 3.0, 0.5, (double) key - 1 } }, 4.0, false);
            for (const double at : { 1.6, 3.0 })
            {
                float jump = 0.0f, loud = 1.0e-9f;
                const size_t from = (size_t) (at * 48000.0) + 1;
                for (size_t i = from; i < from + 96; ++i)   jump = std::max (jump, std::abs (x[i] - x[i - 1]));
                for (size_t i = from; i < from + 2400; ++i) loud = std::max (loud, std::abs (x[i]));
                steepest = std::max (steepest, 20.0 * std::log10 (jump / loud + 1.0e-9));
            }
        }
        std::printf ("  a note after a rest: in its first 2 ms the largest step is %.1f dB under its loudest sample\n", -steepest);
        check (steepest < -50.0, "Alive: a voice that comes in after a rest does not click");

        // A word on a key that is held sounds until the key goes up, and quick notes share one: no hole under a held key.
        auto words = dry ("Dona Solo", 1.0f);
        words.layers.voiceChantLength = 1.0f;
        for (const bool known : { true, false })
        {
            const std::vector<std::array<double, 3>> line { { 0.2, 1.4, 69 }, { 1.6, 0.35, 70 }, { 1.95, 0.35, 69 }, { 2.3, 0.3, 67 }, { 2.6, 0.4, 65 }, { 3.0, 1.5, 67 } };
            const auto x = oneLine (words, line, 5.0, known);
            double whole = 0.0; for (size_t i = 9600; i < 216000; ++i) whole += (double) x[i] * x[i];
            whole /= 206400.0;
            double longest = 0.0, hole = 0.0;
            for (size_t i = 14400; i + 480 < 214000; i += 480)
            {
                double e = 0.0; for (size_t k = i; k < i + 480; ++k) e += (double) x[k] * x[k];
                hole = e / 480.0 < whole * 0.01 ? hole + 0.01 : 0.0;                          // (20 dB under the line)
                longest = std::max (longest, hole);
            }
            std::printf ("  words on quick and long keys, %s: the longest hole is %.0f ms\n", known ? "their lengths known" : "played", 1000.0 * longest);
            check (longest < 0.1, "Alive: no word is cut off under a held key");
        }

        // A D shuts the mouth, with the voice humming behind it: neither an L, which sings on, nor a T, which is silent. And a quick run is one breath on one vowel.
        {
            auto level = [] (const std::vector<float>& x, double from, double to)
            {
                double e = 0.0; const size_t a = (size_t) (from * 48000.0), b = (size_t) (to * 48000.0);
                for (size_t i = a; i < b; ++i) e += (double) x[i] * x[i];
                return 10.0 * std::log10 (e / (double) (b - a) + 1.0e-12);
            };
            const auto x = oneLine (words, { { 0.2, 1.4, 66 }, { 1.6, 0.6, 69 }, { 2.2, 0.16, 71 }, { 2.375, 0.16, 69 }, { 2.55, 0.16, 67 }, { 2.725, 0.16, 66 }, { 2.9, 0.8, 64 } }, 4.0, false);
            const double vowel = level (x, 0.4, 0.8), behind = level (x, 0.225, 0.25) - vowel;
            std::printf ("  the first D: the voice behind it is %.0f dB under the vowel\n", -behind);
            check (behind < -8.0 && behind > -36.0, "Alive: a D shuts the mouth and hums");
            const double run = level (x, 2.42, 2.88); double least = 0.0;                 // (the first quick key is still a word: nobody knows yet that it is a run)
            for (double at = 2.37; at < 2.88; at += 0.005) least = std::min (least, level (x, at, at + 0.02) - run);
            std::printf ("  a quick run with 15 ms between its keys: nowhere more than %.0f dB under itself\n", -least);
            check (least > -14.0, "Alive: a quick run is not cut into pieces");
        }

        // The vibrato of a note builds: narrow at first, all of it later. Told by how far the zero crossings of a single voice are apart.
        auto swing = [&] (float builds, double from, double to)
        {
            auto p = dry ("Tenor Lament", 1.0f);
            p.layers.voiceVibBuild = builds;
            const auto x = oneLine (p, { { 0.2, 2.6, 57 } }, 3.0, false);
            std::vector<double> cents;
            int   odd = 0;                                                                      // (a crossing too many: an overtone was stronger for a moment)
            float low = 0.0f, lower = 0.0f, was = 0.0f; double last = -1.0;
            for (size_t i = 1; i < x.size(); ++i)
            {
                low += 0.02f * (x[i] - low);                                         // (mostly the ground tone)
                was = lower; lower += 0.02f * (low - lower);
                if (was < 0.0f && lower >= 0.0f)
                {
                    const double at = (double) i - lower / (lower - was);
                    if (last > 0.0 && i > (size_t) ((0.2 + from) * 48000.0) && i < (size_t) ((0.2 + to) * 48000.0)) { const double c = 1200.0 * std::log2 (48000.0 / (at - last) / 220.0); if (std::abs (c) < 250.0) cents.push_back (c); else ++odd; }
                    last = at;
                }
            }
            double mean = 0.0, sq = 0.0; for (double c : cents) mean += c; mean /= (double) std::max<size_t> (1, cents.size());
            for (double c : cents) sq += (c - mean) * (c - mean);
            if (odd > (int) cents.size() / 4) { std::printf ("  %d of %d swings could not be read\n", odd, odd + (int) cents.size()); return 0.0; }
            return std::sqrt (sq / (double) std::max<size_t> (1, cents.size()));
        };
        const double early = swing (0.8f, 0.1, 0.4), late = swing (0.8f, 1.2, 2.4), usual = swing (0.0f, 0.1, 0.4);
        std::printf ("  a vibrato that builds over 0.8 s: %.0f cents (standard deviation) from 0.1 to 0.4 s, %.0f from 1.2 s on; by itself it has %.0f from the start\n", early, late, usual);
        check (early < 0.6 * late && early < 0.8 * usual, "Voices: a vibrato that builds comes after the note");
    }

    //==========================================================================
    if (section ("37", "Bowshots for players and singers: every note with its colour and its length"))
    {
        const auto phraseNamed = [] (const std::string& name) { for (int i = 0; i < kNumBowPhrases; ++i) if (name == kBowPhrases[i].name) return i; return -1; };
        const auto soundNamed = [] (const std::string& name) { for (const auto& b : factoryBank()) if (b.name == name) return presets::parametersFrom (b.text); return EngineParameters {}; };
        int players = 0, singers = 0;

        // a) As it is written: a colour for every note, somebody leads, and what is slurred reaches into the next note of its
        //    colour, whatever Length and Swing say. Flair varies the part that leads and leaves the others alone.
        {
            bool coloured = true, leads = true, slursStay = true, othersStay = true, varies = true; int slurs = 0;
            static BowNote plain[kBowMost], pass[kBowMost];
            for (int i = 1200; i < kNumBowPhrases; ++i)
            {
                const auto& info = kBowPhrases[i];
                ++(info.role == kRoleSingers ? singers : players);
                BowSettings s; s.on = 1; s.phrase = i;
                int count = buildBowPass (s, 0, plain, kBowMost), leading = 0;
                for (int k = 0; k < count; ++k) { coloured = coloured && bowColour (plain[k]) >= 0 && bowColour (plain[k]) < 16; leading += (plain[k].colour & kBowLeads) != 0 ? 1 : 0; }
                leads = leads && leading > 0;
                for (const int swing : { -1, 60 })
                {
                    s.swing = swing; s.length = 0.6f;
                    count = buildBowPass (s, 0, pass, kBowMost);
                    for (int k = 0; k < count; ++k)
                    {
                        if (! pass[k].slurs) continue;
                        const double up = pass[k].at + bowHeld (pass[k], s.length); bool reached = false;
                        for (int j = k + 1; j < count; ++j) reached = reached || (bowColour (pass[j]) == bowColour (pass[k]) && pass[j].at > pass[k].at + 0.04f && pass[j].at < up);
                        slursStay = slursStay && reached; ++slurs;
                    }
                }
                s.swing = -1; s.flair = 1; for (auto& f : s.part) f.amount = 90;
                bool moved = false;
                for (long p = 0; p < 6; ++p)
                {
                    count = buildBowPass (s, p, pass, kBowMost);
                    const auto others = [] (const BowNote* n, int many) { std::multiset<std::tuple<float, float, int, int, float>> found; for (int k = 0; k < many; ++k) if ((n[k].colour & kBowLeads) == 0) found.insert ({ n[k].at, n[k].len, n[k].deg, n[k].colour, n[k].vel }); return found; };
                    s.flair = 0; const int written = buildBowPass (s, p, plain, kBowMost); s.flair = 1;
                    othersStay = othersStay && others (pass, count) == others (plain, written);
                    moved = moved || count != written;
                    for (int k = 0; ! moved && k < count; ++k) moved = pass[k].deg != plain[k].deg || pass[k].len != plain[k].len;
                }
                varies = varies && moved;
            }
            std::printf ("  %d phrases for players, %d for singers\n", players, singers);
            check (players >= 41 && singers >= 24 && coloured && leads, "every note has a colour, and one part of every phrase leads");
            check (slurs > 400 && slursStay, "what is slurred stays slurred at any Length and with Swing (" + std::to_string (slurs) + " slurs)");
            check (othersStay && varies, "Flair varies the part that leads, and the others play what is written");
        }

        // b) The sounds: every one that reads its notes has a phrase for players, every choir with its words by colour one for
        //    singers. It is off: the keys play the sound. And it blooms nowhere, for that would take a stroke its beginning.
        {
            int strings = 0, choirs = 0; bool right = true; std::set<int> used;
            for (const auto& b : factoryBank())
            {
                const auto p = presets::parametersFrom (b.text);
                const bool reads = p.layers.stringEngine == 1 && p.layers.acIntelligent, sings = p.layers.chants() && p.layers.voiceWordsBy == (int) WordsBy::colour;
                if (! reads && ! sings) { right = right && ! bowInParts (kBowPhrases[std::clamp ((int) p.bowshots.phrase, 0, kNumBowPhrases - 1)].role); continue; }
                ++(reads ? strings : choirs);
                right = right && kBowPhrases[p.bowshots.phrase].role == (reads ? kRolePlayers : kRoleSingers) && p.bowshots.on == 0 && p.bowshots.swell == 0.0f && p.bowshots.length == 1.0f && used.insert (p.bowshots.phrase).second;
            }
            check (right && strings == 41 && choirs == 24, "each of the 41 sounds that read their notes and the 24 choirs with words by colour has a phrase of its own, and it is off");
        }

        // c) Played by Bowshots and drawn in a piano roll, it is the same music: every colour plays the same strokes (or sings
        //    the same words, whole), and it is as loud. A tenth of a second at a time, over eight sounds. (Not
        //    sample for sample: every note draws its own chances by its key, so a moment may be a decibel or two apart.)
        {
            bool same = true, whole = true; double furthest = 0.0;
            const std::pair<const char*, const char*> tried[] = { { "Intelligent Strings", "First Rehearsal" }, { "Intelligent Strings", "Chase in Color" }, { "Disco Stabs", "Mirrorball Steps" },
                { "Film Ostinato Low", "Engine Below" }, { "Pop Vocal Pad Strings", "Under the Vocal" }, { "Mass in Colour", "Sanctus at the Gate" }, { "Sisters in Colour", "One Microphone" }, { "Hunt in Colour", "Horns in the Valley" } };
            for (const auto& [sound, name] : tried)
            {
                auto p = soundNamed (sound); p.bowshots.phrase = phraseNamed (name); p.bowshots.automation = 1;     // (the notes alone: a swell inside a note is not in a piano roll)
                const double bpm = 110.0, seconds = std::min (9.0, bowPassBeats (p.bowshots) * 60.0 / bpm);
                std::vector<float> level[2]; std::vector<std::vector<int>> told[2];
                for (const int drawn : { 0, 1 })
                {
                    p.bowshots.on = drawn ? 0 : 1;
                    auto e = std::make_unique<JousimiesEngine>();
                    e->prepare (kSampleRate); e->setParameters (p, true); e->setTransport (bpm, 0.0, false);
                    const auto notes = bowNotes (p.bowshots, 9);
                    if (! drawn) e->noteOn (1, 57, 0.78f);
                    std::vector<float> L (64), R (64); double sum = 0.0; int blocks = 0;
                    for (size_t at = 0; at < (size_t) (seconds * kSampleRate); at += 64)
                    {
                        const double beat = (double) at / kSampleRate * bpm / 60.0;
                        for (size_t i = 0; drawn && i < notes.size(); ++i)
                        {
                            const double step = 64.0 / kSampleRate * bpm / 60.0; const auto& n = notes[i];
                            if (n.at + n.len > beat - step && n.at + n.len <= beat) e->noteOff ((NoteKey) (i + 1));
                        }
                        for (size_t i = 0; drawn && i < notes.size(); ++i)
                        {
                            const double step = 64.0 / kSampleRate * bpm / 60.0; const auto& n = notes[i];
                            if (n.at > beat - step && n.at <= beat) { NoteExpression x; x.colour = n.colour; x.lasts = (float) (n.len * 60.0 / bpm); e->noteOn ((NoteKey) (i + 1), n.note, n.vel, x); }
                        }
                        e->render (L.data(), R.data(), 64);
                        for (int i = 0; i < 64; ++i) sum += (double) L[(size_t) i] * L[(size_t) i] + (double) R[(size_t) i] * R[(size_t) i];
                        if (++blocks == 75)
                        {
                            std::vector<int> now;
                            for (int c = 0; c < 16; ++c) now.push_back (100 * e->getStrokeNow (c) + e->getSungNow (c));
                            told[drawn].push_back (now); level[drawn].push_back ((float) (10.0 * std::log10 (sum / (2.0 * 64.0 * blocks) + 1.0e-9))); sum = 0.0; blocks = 0;
                        }
                        if (! drawn) for (auto& v : e->getVoices()) if (v.isActive() && v.isHeld() && p.layers.chants()) whole = whole && v.getChantCall().syllable < 0;
                    }
                }
                size_t alike = 0; double off = 0.0, whole0 = 0.0, whole1 = 0.0;
                for (size_t k = 0; k < told[0].size(); ++k) { alike += told[0][k] == told[1][k] ? 1 : 0; off += std::pow ((double) level[0][k] - level[1][k], 2.0); whole0 += std::pow (10.0, 0.1 * level[0][k]); whole1 += std::pow (10.0, 0.1 * level[1][k]); }
                off = std::sqrt (off / (double) std::max<size_t> (1, told[0].size())); const double overall = 10.0 * std::log10 (whole0 / whole1); furthest = std::max ({ furthest, 2.0 * std::abs (overall), 0.5 * off });
                std::printf ("  %-24s %-20s %zu of %zu moments alike, %.2f dB apart from moment to moment, %+.2f dB as a whole\n", sound, name, alike, told[0].size(), off, overall);
                same = same && 100 * alike >= 95 * told[0].size();
            }
            check (same && furthest < 1.0, "a phrase in parts plays the strokes and sings the words it does when its notes are drawn in a piano roll, as loud");
            check (whole, "and every note of it sings a whole word");
        }

        // d) The older phrases sing a syllable a note, as ever, and their notes say how long they last only to players who read.
        {
            auto p = soundNamed ("Mass in Colour"); p.bowshots.on = 1; p.bowshots.phrase = 0;
            auto e = std::make_unique<JousimiesEngine>(); e->prepare (kSampleRate); e->setParameters (p, true); e->setTransport (110.0, 0.0, false);
            e->noteOn (1, 57, 0.78f); std::vector<float> L (4800), R (4800); e->render (L.data(), R.data(), 4800);
            bool split = true, untold = true; int sounding = 0;
            for (auto& v : e->getVoices()) if (v.isActive() && v.isHeld()) { ++sounding; split = split && v.getChantCall().syllable >= 0; untold = untold && v.getChantCall().lasts == 0.0f; }
            check (sounding > 0 && split && untold, "an older phrase sings the syllables in turn, as before");
        }
    }

    //==========================================================================
    if (section ("38", "Bowshots automation: few phrases have any, it moves what it says, and nothing where there is none"))
    {
        const auto phraseNamed = [] (const std::string& name) { for (int i = 0; i < kNumBowPhrases; ++i) if (name == kBowPhrases[i].name) return i; return -1; };
        const auto soundNamed = [] (const std::string& name) { for (const auto& b : factoryBank()) if (b.name == name) return presets::parametersFrom (b.text); return EngineParameters {}; };
        const auto play = [] (EngineParameters p, double seconds, std::vector<float>& L, std::vector<float>& R)
        {
            p.bowshots.on = 1;
            auto e = std::make_unique<JousimiesEngine>(); e->prepare (kSampleRate); e->setParameters (p, true); e->setTransport (120.0, 0.0, false);
            e->noteOn (1, 57, 0.78f); L.assign ((size_t) (seconds * kSampleRate) / 64 * 64, 0.0f); R = L;
            for (size_t at = 0; at < L.size(); at += 64) e->render (L.data() + at, R.data() + at, 64);
        };
        const auto power = [] (const std::vector<float>& x, double from, double to) { double s = 0.0; for (auto i = (size_t) (from * kSampleRate); i < (size_t) (to * kSampleRate); ++i) s += (double) x[i] * x[i]; return s + 1.0e-12; };
        const auto bright = [&] (const std::vector<float>& x, double from, double to) { double s = 0.0; for (auto i = (size_t) (from * kSampleRate) + 1; i < (size_t) (to * kSampleRate); ++i) s += std::pow ((double) x[i] - x[i - 1], 2.0); return 10.0 * std::log10 (s / power (x, from, to)); };

        // a) The phrases that have some: a handful, none of the first 1,200, and every lane of theirs moves something.
        {
            int count = 0; bool fine = true;
            for (const auto& a : kBowAutomation)
            {
                ++count; fine = fine && a.phrase >= 1200 && a.phrase < kNumBowPhrases && a.lane[0].moves();
                for (const auto& l : a.lane) fine = fine && l.shape < (int) BowShape::count && l.over < (int) BowOver::count && std::abs (l.amount) <= 1.0f;
            }
            check (fine && count >= 1 && count <= kNumBowPhrases / 50, std::to_string (count) + " phrases have automation written into them, no older one among them");
        }

        std::vector<float> L, R, L2, R2;
        // b) Off, or lanes that move nothing, are a phrase without any, sample for sample; a phrase that has some is changed by it.
        {
            auto p = soundNamed ("Trance Pluck Arp"); p.bowshots.phrase = phraseNamed ("Glass Staircase");
            play (p, 3.0, L, R);
            p.bowshots.automation = 1; play (p, 3.0, L2, R2);
            const bool changed = L != L2;
            p.bowshots.automation = 2; play (p, 3.0, L, R);
            check (changed && L == L2 && R == R2, "as written it is heard, and switched off or with empty lanes not a sample is different from none");
        }
        // c) What it says: cutoff opens over the phrase, pan goes to and fro, volume falls over each note, and the one for the whole sound (the ensemble) gets there.
        {
            auto p = soundNamed ("Solina Strings 77"); if (p.bowshots.length <= 0.0f) p = EngineParameters {};
            p.layers.choirEngine = 0; p.engineA.cutoffHz = 1500.0f; p.engineA.filterEnvOctaves = 0.0f;
            p.modulation.matrix = {}; p.bowshots.phrase = 0; p.bowshots.swell = 0.0f; p.bowshots.length = 1.0f; p.bowshots.automation = 2;
            const double pass = bowPassBeats (p.bowshots) * 0.5;
            const auto lane = [&] (BowMove to, BowShape shape, BowOver over, float amount) { p.bowshots.lane[0] = { (int) to, (int) shape, (int) over, amount }; play (p, pass, L, R); };
            p.bowshots.automation = 1; play (p, pass, L2, R2); p.bowshots.automation = 2;
            lane (BowMove::cutoff, BowShape::fall, BowOver::phrase, -0.8f);
            const double early = bright (L, 0.5, 2.0) - bright (L2, 0.5, 2.0), late = bright (L, pass - 0.6, pass - 0.1) - bright (L2, pass - 0.6, pass - 0.1);
            std::printf ("  cutoff 2.4 octaves under and up over the phrase: %.1f dB duller at its beginning, %.1f at its end\n", -early, -late);
            check (early < -4.0 && std::abs (late) < 2.0, "a cutoff that opens over the phrase starts dull and ends where the sound is");
            lane (BowMove::pan, BowShape::step, BowOver::bar, 0.8f);
            const auto side = [&] (double from) { return 10.0 * std::log10 (power (R, from + 0.4, from + 1.9) / power (L, from + 0.4, from + 1.9)); };
            std::printf ("  pan a bar to each side: %+.1f dB, then %+.1f dB\n", side (0.0), side (2.0));
            check (side (0.0) < -5.0 && side (2.0) > 5.0, "pan by step goes a bar to the left and a bar to the right");
            lane (BowMove::ensemble, BowShape::fall, BowOver::phrase, -1.0f);
            check (L != L2, "what is one for the whole sound is moved too");
        }
        // d) To and from the host: nothing is written where nothing moves; brightness and pressure go along as Mod X and Mod Y, cutoff where the sound lets Mod X move it.
        {
            BowSettings s; s.phrase = phraseNamed ("Glass Staircase"); s.on = 1;
            const auto notes = bowNotes (s, 9); bool left = false, right = false;
            for (auto& n : notes) { left = left || n.pan < -0.3f; right = right || n.pan > 0.3f; }
            const auto moves = [] (const std::vector<BowMidiMove>& all) { size_t n = 0; for (auto& m : all) n += m.expression ? 0 : 1; return n; };      // (not the swells of the notes)
            check (left && right && moves (bowCurves (s, 1, 1.5f)) == 0, "the notes of a phrase that goes from side to side have their pan with them in the piano roll");
            s.phrase = phraseNamed ("Lights Down");
            const auto with = bowNotes (s, 9, -1, 1, 2.1f), without = bowNotes (s, 9, -1, 1, 0.0f);
            const auto curve = bowCurves (s, 1, 2.1f);
            const auto file = bowMidiFile (with, 120.0, "x", curve); int controllers = 0;
            for (size_t i = 0; i + 1 < file.size(); ++i) controllers += (file[i] & 0xF0) == 0xB0 && file[i + 1] == 74 ? 1 : 0;
            check (with.front().modX < -0.7f && with.back().modX > with.front().modX + 0.5f && without.front().modX == 0.0f && moves (bowCurves (s, 1, 0.0f)) == 0 && moves (curve) > 100 && controllers > 100,
                   "a cutoff goes along as Mod X, note by note in the piano roll and as a curve in the MIDI file");
        }
        // e) How a phrase in parts is played: a held note begins under its level and gives way at its end, a note on the same bow goes
        //    on from where the one before it was, and nothing is so far off the grid that it changes places. The older phrases have none.
        {
            bool joined = true, near = true, plain = true; int swells = 0, slurs = 0;
            std::vector<BowNote> pass ((size_t) kBowMost), written ((size_t) kBowMost);
            for (int i = 0; i < kNumBowPhrases; ++i)
            {
                BowSettings s; s.phrase = i; s.swing = 0;
                const int n = decodeBow (i, written.data(), kBowMost);
                for (int k = 0; k < n; ++k)
                {
                    const auto& t = written[(size_t) k].touch;
                    if (! bowInParts (kBowPhrases[i].role)) { plain = plain && t.late == 0 && t.tail == 0 && t.arm == 0 && t.pan == 0 && ! s.isPlayed(); continue; }
                    near = near && std::abs (t.late) <= 110; swells += t.arm != 0 ? 1 : 0;
                }
                if (! bowInParts (kBowPhrases[i].role)) continue;
                const int m = buildBowPass (s, 0, pass.data(), kBowMost);
                for (int k = 0; k < m; ++k)
                {
                    if (! pass[(size_t) k].slurs || pass[(size_t) k].touch.arm == 0) continue;
                    bool one = false;
                    for (int j = 0; j < m; ++j)
                        if (j != k && ((pass[(size_t) j].colour ^ pass[(size_t) k].colour) & kBowColour) == 0 && std::abs (pass[(size_t) j].at - (pass[(size_t) k].at + pass[(size_t) k].len - 1.0f / 12.0f)) < 0.05f)
                            one = one || pass[(size_t) j].touch.arm == 0 || (pass[(size_t) j].touch.arm >> 4) == (pass[(size_t) k].touch.arm & 15);
                    joined = joined && one; ++slurs;
                }
            }
            std::printf ("  %d notes swell, %d of them go on into the next under one bow\n", swells, slurs);
            check (plain && near && joined && swells > 1500 && slurs > 300, "held notes swell and give way, slurred ones without a step between them, and no older phrase is touched");
            check (bowArmAt (0x93, 0.0f) == -9.0f && bowArmAt (0x93, 1.0f) == -3.0f && bowArmAt (0x93, 0.6f) == 0.0f && bowArmAt (0, 0.3f) == 0.0f, "an arm begins and ends where it says, and comes to its full level between");
            auto p = soundNamed ("Pop Vocal Pad Strings"); p.bowshots.phrase = phraseNamed ("Under the Vocal"); p.bowshots.swell = 0.0f;
            play (p, 2.0, L, R); p.bowshots.automation = 1; play (p, 2.0, L2, R2);
            const double begins = 10.0 * std::log10 (power (L, 0.1, 0.4) / power (L2, 0.1, 0.4)), full = 10.0 * std::log10 (power (L, 1.2, 1.7) / power (L2, 1.2, 1.7));
            std::printf ("  a held chord as it is played, against its notes alone: %+.1f dB at its beginning, %+.1f dB in the middle\n", begins, full);
            check (begins < -2.5 && std::abs (full) < 1.5, "and it is heard: a soft beginning, and the level of the note in the middle");
            BowSettings s; s.phrase = p.bowshots.phrase; bool drawn = false; for (const auto& m : bowCurves (s, 1, 0.0f)) drawn = drawn || (m.expression && m.value < 0.8f);
            check (drawn, "a MIDI file has the swells as expression");
        }
    }

    std::printf ("\n%s (%d failure%s)\n", failures > 0 ? "TESTS FAILED" : chosen.empty() ? "ALL TESTS PASSED" : "THE CHOSEN SECTIONS PASSED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
