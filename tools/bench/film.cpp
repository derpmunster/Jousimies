/*
  ==============================================================================
    Jousimies - tools/bench/film.cpp

    Films the plugin's own window while a reel plays: every knob that moves, every
    word and level in the picture is the plugin's, frame by frame and not in real
    time. tools/make_reel_video.py calls it once for every part of the reel.

      python3 tools/bench/build_window.py build/film         (with film.cpp, see FILM there)
      build/film <reel.txt> <shots.txt> <part> [<from> <to>]  > frames     (needs an X server, as window.cpp does)

    reel.txt is the script of tools/render_reel.cpp. What starts together is one
    part, counted from 0. shots.txt says how each part is filmed; times are seconds
    from the start of the part, places those of the 1840 x 880 design:
      part                                  the next part
      name <text>, says <text>              the two lines under the window
      click <x> <y>                         before it starts
      cam <t> <x> <y> <width>               where the camera is; it moves gently from one to the next
      spot <t0> <t1> <x> <y> <w> <h>        what to look at: the rest of the window steps back (several at a time will do)
      end <t>                               the closing card
      first                                 only the first sound's window is filmed; the others are heard, and seen on the keyboard
    A part of several sounds is filmed as one strip of each window, side by side.

    Frames: 1920 x 1080, RGB, 8 bits, 30 a second. <from> and <to> (seconds) give a
    piece of the part; what comes before is played, not drawn.
  ==============================================================================
*/
#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"
#include "Plugin/KeyboardView.h"
#include <dlfcn.h>
#include <fstream>
#include <set>
#include <sstream>
#include <sys/syscall.h>
#include <unistd.h>

/** What moves by the clock would run too fast, since a frame takes longer to draw than it lasts: while the window is drawn, the clock is that of the film. */
static thread_local double filmClock = -1.0;
extern "C" int clock_gettime (clockid_t which, timespec* t) noexcept
{
    if (filmClock < 0.0 || which != CLOCK_MONOTONIC) return (int) syscall (SYS_clock_gettime, which, t);
    t->tv_sec = (time_t) filmClock; t->tv_nsec = (long) ((filmClock - (double) t->tv_sec) * 1.0e9);
    return 0;
}

using namespace juce;
using namespace jousimies;
using Processor = JousimiesProcessor;

namespace
{
namespace Colours = jousimies::Colours;             // (JUCE has some of its own)

constexpr int kWidth = 1920, kHeight = 1080, kFps = 30, kRate = 48000, kFrame = kRate / kFps, kBlock = 100, kWarmUp = 20;
constexpr float kView = 640.0f, kRolls = 778.0f, kKeys = 944.0f;       // the window above, two lines of text, the notes, the keyboard
constexpr float kRollSeconds = 2.0f;

struct Note { double t, len; int key; float vel; int colour, arm; float pan; };
struct Move { std::string id; double t0, t1; float v0, v1; bool ratio; int note; };
struct Segment
{
    double start = 0, length = 0, ring = 0, bpm = 120;
    String preset;
    std::vector<std::pair<std::string, float>> sets;
    std::vector<Note> notes;
    std::vector<Move> moves;
};
struct Cam  { double t; float x, y, w; };
struct Spot { double t0, t1; Rectangle<float> area; };
struct Shot
{
    String name, says;
    std::vector<Point<float>> clicks;
    std::vector<Cam> cams;
    std::vector<Spot> spots;
    double end = 1.0e9;
    bool first = false;
};

/** The sounds of one part, by colours that are far from each other. */
Colour apart (size_t i) { const Colour c[5] { Colours::gold, Colours::print, Colours::note (3), Colours::note (11), Colours::note (7) }; return c[i % 5]; }

float gently (double x) { x = jlimit (0.0, 1.0, x); return (float) (x * x * x * (x * (6 * x - 15) + 10)); }

float valueAt (const Move& m, double t)
{
    const double x = m.t1 > m.t0 ? jlimit (0.0, 1.0, (t - m.t0) / (m.t1 - m.t0)) : 1.0;
    return m.ratio && m.v0 > 0 && m.v1 > 0 ? (float) (m.v0 * std::pow ((double) m.v1 / m.v0, x)) : (float) (m.v0 + (m.v1 - m.v0) * x);
}

std::vector<Segment> readReel (const char* path)
{
    std::vector<Segment> all;
    std::ifstream f (path);
    for (std::string line; std::getline (f, line);)
    {
        std::istringstream in (line);
        std::string word; in >> word;
        if (word == "seg") { Segment s; in >> s.start >> s.length >> s.ring >> s.bpm; s.preset = String::fromUTF8 (line.substr (line.find ('|') + 1).c_str()); all.push_back (s); continue; }
        if (all.empty()) continue;
        auto& s = all.back();
        if (word == "set")        { std::string id; float v; in >> id >> v; s.sets.emplace_back (id, v); }
        else if (word == "note")  { Note n; in >> n.t >> n.len >> n.key >> n.vel; if (! (in >> n.colour)) n.colour = -1; if (! (in >> n.arm >> n.pan)) { n.arm = 0; n.pan = 0; } s.notes.push_back (n); }
        else if (word == "ramp")  { Move m; int r; in >> m.id >> m.t0 >> m.t1 >> m.v0 >> m.v1 >> r; m.ratio = r != 0; m.note = -1; s.moves.push_back (m); }
        else if (word == "wheel") { Move m { "wheel" }; in >> m.t0 >> m.t1 >> m.v0 >> m.v1; m.ratio = false; m.note = -1; s.moves.push_back (m); }
        else if (word == "bend" || word == "press") { Move m { word }; in >> m.note >> m.t0 >> m.t1 >> m.v0 >> m.v1; m.ratio = false; s.moves.push_back (m); }
    }
    return all;
}

std::vector<Shot> readShots (const char* path)
{
    std::vector<Shot> all;
    std::ifstream f (path);
    for (std::string line; std::getline (f, line);)
    {
        std::istringstream in (line);
        std::string word; in >> word;
        const auto rest = [&] { return String::fromUTF8 (line.c_str() + jmin (line.size(), word.size() + 1)); };
        if (word == "part") { all.emplace_back(); continue; }
        if (all.empty()) continue;
        auto& s = all.back();
        if (word == "name")       s.name = rest();
        else if (word == "says")  s.says = rest();
        else if (word == "click") { float x, y; in >> x >> y; s.clicks.push_back ({ x, y }); }
        else if (word == "cam")   { Cam c; in >> c.t >> c.x >> c.y >> c.w; s.cams.push_back (c); }
        else if (word == "spot")  { Spot p; float x, y, w, h; in >> p.t0 >> p.t1 >> x >> y >> w >> h; p.area = { x, y, w, h }; s.spots.push_back (p); }
        else if (word == "end")   in >> s.end;
        else if (word == "first") s.first = true;
    }
    return all;
}

/** The notes of a segment, played into a plugin as FL Studio's wrapper plays them: every note by itself, with its colour and length. */
struct Player
{
    explicit Player (const Segment& s) : seg (s), state (s.notes.size(), 0)
    {
        proc.setPlayConfigDetails (0, 2, kRate, kBlock);
        proc.sendToPianoRoll = [] (const std::vector<dsp::BowMidiEvent>&) { return true; };
        proc.prepareToPlay (kRate, kBlock);
        auto& pm = proc.getPresetManager();
        bool found = false;
        for (int i = 0; i < pm.getPresets().size() && ! found; ++i) if (pm.getPresets().getReference (i).name == seg.preset) { pm.loadPreset (i); found = true; }
        if (! found) { std::fprintf (stderr, "no preset called %s\n", seg.preset.toRawUTF8()); std::exit (1); }
        for (auto& p : seg.sets) set (p.first, p.second);
        for (auto it = seg.moves.rbegin(); it != seg.moves.rend(); ++it) if (ofKnob (*it)) set (it->id, it->v0);
    }

    static bool ofKnob (const Move& m)      { return m.id != "wheel" && m.id != "bend" && m.id != "press"; }
    void set (const std::string& id, float v)
    {
        if (auto* p = proc.getState().getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
        else std::fprintf (stderr, "no parameter %s\n", id.c_str());
    }

    /** One block; t is counted from the start of the segment. */
    void play (double t)
    {
        ScopedNoDenormals fast;
        auto& e = proc.getEngine();
        for (auto& m : seg.moves) if (ofKnob (m) && t >= m.t0 && t <= m.t1 + 0.05) set (m.id, valueAt (m, t));
        proc.beginExternalBlock (seg.bpm, t * seg.bpm / 60.0, t >= 0);
        for (auto& m : seg.moves)
        {
            if (ofKnob (m) || t < m.t0 || t > m.t1 + 0.05) continue;
            if (m.id == "wheel") e.setModWheel (valueAt (m, t));
            else if (state[(size_t) m.note] == 1) { if (m.id == "bend") e.setNotePitchBend ((dsp::NoteKey) (1 + m.note), valueAt (m, t)); else e.setNotePressure ((dsp::NoteKey) (1 + m.note), valueAt (m, t)); }
        }
        for (size_t i = 0; i < seg.notes.size(); ++i)
        {
            const auto& n = seg.notes[i];
            if (state[i] == 0 && t >= n.t)
            {
                dsp::NoteExpression x;
                if (n.colour >= 0) { x.colour = n.colour; x.lasts = (float) n.len; }
                x.pan = 0.01f * n.pan;
                e.noteOn ((dsp::NoteKey) (1 + i), n.key, n.vel, x);
                state[i] = 1;
            }
            else if (state[i] == 1 && t >= n.t + n.len) { e.noteOff ((dsp::NoteKey) (1 + i)); state[i] = 2; }
            if (state[i] == 1 && n.arm != 0)
            {
                const float at = (float) jlimit (0.0, 1.0, (t - n.t) / n.len);
                e.setNoteBowed ((dsp::NoteKey) (1 + i), dsp::bowArmAt ((uint8_t) n.arm, at), 0.45f + 0.85f * jmin (1.0f, 1.25f * at));
            }
        }
        float l[kBlock], r[kBlock];
        e.render (l, r, kBlock);
        proc.endExternalBlock (l, r, kBlock);
    }

    Processor proc;
    const Segment& seg;
    std::vector<int> state;
};

/** A note in the picture. Its pitch may move. */
struct Ribbon
{
    double from, to;
    int key;
    Colour colour;
    std::vector<Move> bends;
    float pitchAt (double t) const
    {
        float p = (float) key;
        for (auto& b : bends) if (t >= b.t0) p = (float) key + valueAt (b, t);
        return p;
    }
};

std::vector<Ribbon> ribbonsOf (const std::vector<Segment>& segs)
{
    std::vector<Ribbon> all;
    for (size_t i = 0; i < segs.size(); ++i)
    {
        const auto& s = segs[i];
        size_t first = i, last = i;
        while (first > 0 && segs[first - 1].start == s.start) --first;
        while (last + 1 < segs.size() && segs[last + 1].start == s.start) ++last;
        std::set<int> kinds; for (auto& n : s.notes) if (n.colour > 0 && n.colour < 15) kinds.insert (n.colour);
        const bool byColour = kinds.size() > 2;                 // (the swatches of the Colors tab, where the colors are the point)
        const auto plain = first == last ? Colours::gold : apart (i - first);

        auto p = std::make_unique<Player> (s);
        if (p->proc.getState().getRawParameterValue (ParamIDs::bowOn)->load() > 0.5f)       // a phrase: what sounds, not what is held
        {
            std::array<double, 128> since; since.fill (-1.0);
            for (double t = 0; t < s.length + 1.0; t += (double) kBlock / kRate)
            {
                p->play (t);
                for (int k = 0; k < 128; ++k)
                {
                    bool on = p->proc.isKeySounding (k);
                    for (size_t n = 0; n < s.notes.size(); ++n) if (s.notes[n].key == k && p->state[n] == 1 && t < 0.02) on = false;
                    if (on && since[(size_t) k] < 0) since[(size_t) k] = t;
                    if (! on && since[(size_t) k] >= 0) { all.push_back ({ s.start + since[(size_t) k], s.start + t, k, plain, {} }); since[(size_t) k] = -1; }
                }
            }
            continue;
        }
        for (size_t n = 0; n < s.notes.size(); ++n)
        {
            const auto& e = s.notes[n];
            Ribbon r { s.start + e.t, s.start + e.t + e.len, e.key, e.colour > 0 && e.colour < 15 && byColour ? Colours::note (e.colour) : plain, {} };
            for (auto m : s.moves) if (m.id == "bend" && m.note == (int) n) { m.t0 += s.start; m.t1 += s.start; r.bends.push_back (m); }
            all.push_back (r);
        }
    }
    return all;
}

struct Film final : Timer
{
    Film (std::vector<Segment> reel, Shot s, double begins, double from, double to)
        : segs (std::move (reel)), shot (std::move (s)), start (begins), drawFrom (from), drawTo (to), ribbons (ribbonsOf (segs)), keyboard (keys)
    {
        keyboard.setBounds (0, 0, 1840, KeyboardView::height);
        for (auto& seg : segs)
        {
            if (seg.start != start || (shot.first && ! windows.empty())) continue;
            auto w = std::make_unique<Window>();
            w->player = std::make_unique<Player> (seg);
            w->player->proc.setWindowPage (0);                       // the Synth page: a new window opens on the Browser
            w->editor.reset (w->player->proc.createEditor());
            w->editor->setBounds (0, 0, 1840, 880);
            w->editor->setVisible (true);
            w->editor->addToDesktop (0);
            windows.push_back (std::move (w));
        }
        Desktop::setMousePosition ({ 1990, 1190 });
        frame = -kWarmUp;
        startTimer (1000 / kFps + 1);                       // (the window's own clocks, 30 a second, tick once between two frames)
    }

    void timerCallback() override
    {
        const double t = (double) frame / kFps + late;
        if (t >= drawTo - 1.0e-6) { stopTimer(); windows.clear(); MessageManager::getInstance()->stopDispatchLoop(); return; }
        if (frame == -kWarmUp + 4) for (auto p : shot.clicks) for (auto& w : windows) click (*w->editor, p);
        if (t >= drawFrom) draw (t);
        for (auto& w : windows) for (int i = 0; i < kFrame / kBlock; ++i) w->player->play (t + (double) (i * kBlock) / kRate);
        ++frame;
    }

    static void click (Component& editor, Point<float> p)
    {
        auto* peer = editor.getPeer();
        for (int flags : { 0, (int) ModifierKeys::leftButtonModifier, 0 })
        {
            ModifierKeys::currentModifiers = ModifierKeys::currentModifiers.withoutMouseButtons().withFlags (flags);
            peer->handleMouseEvent (MouseInputSource::InputSourceType::mouse, p, ModifierKeys::currentModifiers, MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, Time::currentTimeMillis());
        }
        peer->handleMouseEvent (MouseInputSource::InputSourceType::mouse, { 1838.0f, 878.0f }, ModifierKeys::currentModifiers, MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, Time::currentTimeMillis() + 5000);
    }

    // ---- The picture ---------------------------------------------------------------------------------------
    /** The name, 212 units wide at scale 1. */
    static void name (Graphics& g, Point<float> at, float scale) { Graphics::ScopedSaveState keep (g); g.addTransform (AffineTransform::scale (scale).translated (at)); drawName (g, {}); }
    static Font uncial (float em) { return letters (Size::name, Weight::semibold).withPointHeight (em); }
    static Font big (Size size, Weight weight, float em)    { return letters (size, weight).withPointHeight (em); }

    Cam camera (double t) const
    {
        if (shot.cams.empty()) return { 0, 0, 0, 1840 };
        size_t i = 0;
        while (i + 1 < shot.cams.size() && shot.cams[i + 1].t <= t) ++i;
        auto c = shot.cams[i];
        if (i + 1 == shot.cams.size()) return c;
        const auto& n = shot.cams[i + 1];
        const float x = gently ((t - c.t) / (n.t - c.t));
        const float w = c.w * std::pow (n.w / c.w, x), way = std::abs (n.w - c.w) > 1.0f ? (w - c.w) / (n.w - c.w) : x;       // (a point stays in the middle of the way in)
        return { t, c.x + (n.x - c.x) * way, c.y + (n.y - c.y) * way, w };
    }

    void paint (AudioProcessorEditor& e, Graphics& g, double t) { filmClock = 100.0 + start + t; e.paintEntireComponent (g, true); filmClock = -1.0; }

    void drawWindow (Graphics& g, double t)
    {
        const auto cam = camera (t);
        const float scale = (float) kWidth / cam.w;
        Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (0, 0, kWidth, (int) kView);
        const auto put = AffineTransform::translation (-cam.x, -cam.y).scaled (scale);
        // The rooms of the Scene are pictures, sized anew for every new scale: so the window is drawn at one, that of the closest view, and the camera moves over that.
        float closest = 1840.0f; for (auto& c : shot.cams) closest = jmin (closest, c.w);
        const float at = (float) kWidth / closest;
        const auto seen = Rectangle<float> (cam.x, cam.y, cam.w, kView / scale).getSmallestIntegerContainer().expanded (2).getIntersection ({ 0, 0, 1840, 880 });
        Image view (Image::RGB, roundToInt ((float) seen.getWidth() * at), roundToInt ((float) seen.getHeight() * at), false, SoftwareImageType());
        {
            Graphics v (view);
            v.addTransform (AffineTransform::translation ((float) -seen.getX(), (float) -seen.getY()).scaled (at));
            paint (*windows[0]->editor, v, t);
        }
        {
            Graphics::ScopedSaveState inside (g);
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            g.setOpacity (1.0f);
            g.drawImageTransformed (view, AffineTransform::scale (1.0f / at).translated (seen.getPosition().toFloat()).followedBy (put));
        }
        float much = 0.0f;                                  // (spots at the same time are one)
        Path rest;
        rest.setUsingNonZeroWinding (false);
        rest.addRectangle (0.0f, 0.0f, (float) kWidth, kView);
        for (auto& s : shot.spots)
        {
            const float here = gently ((t - s.t0) / 0.5) * gently ((s.t1 - t) / 0.5);
            if (here <= 0) continue;
            much = jmax (much, here);
            rest.addRectangle (s.area.transformedBy (put));
        }
        if (much <= 0) return;
        g.setColour (Colours::disc.withAlpha (0.54f * much));
        g.fillPath (rest);
    }

    void drawStrips (Graphics& g, double t)
    {
        const float gap = 24.0f, high = 548.0f, wide = ((float) kWidth - 84.0f - gap * (float) (windows.size() - 1)) / (float) windows.size();
        const float scale = wide / (windows.size() == 2 ? 812.0f : 416.0f);
        const Rectangle<float> part (24, 84, wide / scale, high / scale);
        for (size_t i = 0; i < windows.size(); ++i)
        {
            auto& w = *windows[i];
            const auto place = Rectangle<float> (42.0f + (float) i * (wide + gap), 74.0f, wide, high);
            const bool plays = std::any_of (w.player->state.begin(), w.player->state.end(), [] (int s) { return s > 0; });
            w.lit = jlimit (0.0f, 1.0f, w.lit + (plays ? 0.12f : -0.12f));
            {
                Graphics::ScopedSaveState keep (g);
                g.reduceClipRegion (place.toNearestInt());
                g.addTransform (AffineTransform::translation (-part.getX(), -part.getY()).scaled (scale).translated (place.getPosition()));
                paint (*w.editor, g, t);
            }
            g.setColour (Colours::panel.withAlpha (0.6f * (1.0f - w.lit)));
            g.fillRect (place.expanded (1.0f));
            const float shown = 0.35f + 0.65f * w.lit;
            g.setColour (apart (i).withAlpha (shown));
            g.fillRect (place.getX(), 60.0f, wide, 4.0f);
            print (g, w.player->seg.preset, place.getX(), 46.0f, uncial (windows.size() > 3 ? 23.0f : 30.0f), Colours::print.withAlpha (shown), Align::left, wide);
        }
    }

    static float keyWidth()             { return (float) (1840 - 2 * Grid::margin) / 52.0f; }
    /** The middle of a key, as KeyboardView draws it; between two keys for a pitch between them. */
    static float middleOf (float pitch)
    {
        static constexpr float at[12] = { 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.5f, 4.0f, 4.5f, 5.0f, 5.5f, 6.0f, 6.5f };
        const auto key = [] (int n) { return (float) (n / 12 * 7) + at[n % 12] - 12.0f; };          // (12 white keys below A0)
        const int low = (int) std::floor (pitch);
        const float x = key (low) + (key (low + 1) - key (low)) * (pitch - (float) low);
        return ((float) Grid::margin + x * keyWidth() - 1.0f) * (float) kWidth / 1840.0f;
    }

    void drawNotes (Graphics& g, double now)
    {
        const float speed = (kKeys - kRolls) / kRollSeconds;
        Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (0, (int) kRolls, kWidth, (int) (kKeys - kRolls));
        for (auto& r : ribbons)
        {
            if (r.from > now || r.to < now - kRollSeconds) continue;
            const double a = jmax (r.from, now - kRollSeconds), b = jmin (r.to, now);
            const bool black = ((0x54A >> (r.key % 12)) & 1) != 0;
            const float half = keyWidth() * (black ? 0.26f : 0.36f);
            const auto y = [&] (double t) { return kKeys - (float) (now - t) * speed; };
            Path p;
            if (r.bends.empty()) p.addRectangle (Rectangle<float>::leftTopRightBottom (middleOf ((float) r.key) - half, y (a) , middleOf ((float) r.key) + half, jmax (y (a) + 2.0f, y (b) - (r.to < now ? 2.0f : 0.0f))));
            else
            {
                const int pieces = jmax (2, (int) ((b - a) * 60.0));
                for (int i = 0; i <= pieces; ++i) { const double t = a + (b - a) * i / pieces; const Point<float> at (middleOf (r.pitchAt (t)) - half, y (t)); if (i == 0) p.startNewSubPath (at); else p.lineTo (at); }
                for (int i = pieces; i >= 0; --i) { const double t = a + (b - a) * i / pieces; p.lineTo (middleOf (r.pitchAt (t)) + half, y (t)); }
                p.closeSubPath();
            }
            g.setColour (r.colour);
            g.fillPath (p);
        }
        g.setGradientFill (ColourGradient::vertical (Colours::panel, kRolls, Colours::panel.withAlpha (0.0f), kKeys - 20.0f));
        g.fillRect (0.0f, kRolls, (float) kWidth, kKeys - kRolls);
    }

    void drawKeyboard (Graphics& g, double now)
    {
        std::array<bool, 128> down {};
        for (auto& r : ribbons) if (now >= r.from && now < r.to) down[(size_t) jlimit (0, 127, roundToInt (r.pitchAt (now)))] = true;
        for (int k = 0; k < 128; ++k) keys.showKey (k, down[(size_t) k]);
        keyboard.tick();
        Graphics::ScopedSaveState keep (g);
        g.addTransform (AffineTransform::scale ((float) kWidth / 1840.0f).translated (0.0f, kKeys - 14.0f * (float) kWidth / 1840.0f));
        g.reduceClipRegion (0, 13, 1840, KeyboardView::height);
        keyboard.paintEntireComponent (g, true);
    }

    void drawEnd (Graphics& g, double since)
    {
        const float much = gently (since / 0.8);                // (the window goes first, then the card comes)
        g.setColour (Colours::panel.withAlpha (much));
        g.fillRect (0.0f, 0.0f, (float) kWidth, kRolls);
        const float card = gently ((since - 0.7) / 0.9);
        if (card < 0.01f) return;
        g.beginTransparencyLayer (card);
        const float middle = (float) kWidth * 0.5f;
        name (g, { middle - 212.0f * 3.8f * 0.5f, 400.0f }, 3.8f);
        print (g, "Strings, pads and choirs. Freeware for Windows and Mac.", middle, 510.0f, big (Size::title, Weight::semibold, 44.0f), Colours::print, Align::centre);
        print (g, "Native FL Studio plugin on Windows, VST3, Audio Unit and standalone app", middle, 568.0f, big (Size::body, Weight::medium, 32.0f), Colours::soft, Align::centre);
        print (g, Processor::kWebsite, middle, 650.0f, big (Size::body, Weight::semibold, 36.0f), Colours::gold, Align::centre);
        g.endTransparencyLayer();
    }

    void draw (double t)
    {
        Image image (Image::ARGB, kWidth, kHeight, false, SoftwareImageType());
        {
            Graphics g (image);
            g.fillAll (Colours::panel);
            if (windows.size() == 1) drawWindow (g, t); else drawStrips (g, t);
            const float shown = gently ((t + 0.1) / 0.3);
            if (windows.size() == 1) { g.setColour (Colours::line); g.fillRect (0.0f, kView, (float) kWidth, 2.0f); }
            print (g, shot.name, 42.0f, kView + 66.0f, uncial (54.0f), Colours::print.withAlpha (shown));
            print (g, shot.says, 42.0f, kView + 112.0f, big (Size::body, Weight::medium, 32.0f), Colours::soft.withAlpha (shown));
            name (g, { (float) kWidth - 42.0f - 214.0f * 0.95f, kView + 66.0f }, 0.95f);
            if (t > shot.end) drawEnd (g, t - shot.end);
            drawNotes (g, start + t);
            drawKeyboard (g, start + t);
        }
        const Image::BitmapData data (image, Image::BitmapData::readOnly);
        for (int y = 0; y < kHeight; ++y)
        {
            const auto* from = reinterpret_cast<const PixelARGB*> (data.getLinePointer (y));
            for (int x = 0; x < kWidth; ++x) { row[(size_t) x * 3] = from[x].getRed(); row[(size_t) x * 3 + 1] = from[x].getGreen(); row[(size_t) x * 3 + 2] = from[x].getBlue(); }
            std::fwrite (row.data(), 1, row.size(), stdout);
        }
    }

    struct Window { std::unique_ptr<Player> player; std::unique_ptr<AudioProcessorEditor> editor; float lit = 0.0f; };
    const std::vector<Segment> segs;
    const Shot shot;
    const double start, drawFrom, drawTo;
    const double late = std::ceil (start * kFps - 1.0e-6) / kFps - start;      // (a part need not begin on a frame of the whole film: its first one is this much after it)
    int frame = 0;
    SharedResourcePointer<Looks> looks;
    SharedResourcePointer<JousimiesLookAndFeel> look;
    std::vector<Ribbon> ribbons;
    std::vector<std::unique_ptr<Window>> windows;
    Processor keys;                                        // (only for the keyboard: it plays nothing)
    KeyboardView keyboard;
    std::vector<uint8> row = std::vector<uint8> ((size_t) kWidth * 3);
};
}

int main (int argc, char** argv)
{
    if (argc < 4) { std::fprintf (stderr, "usage: film <reel.txt> <shots.txt> <part> [<from> <to>]\n"); return 2; }
    ScopedJuceInitialiser_GUI gui;
    // Without a window manager some requests of JUCE's fail; Xlib would end the program for that.
    if (auto* xlib = dlopen ("libX11.so.6", RTLD_NOW))
        if (auto* set = (void* (*) (void*)) dlsym (xlib, "XSetErrorHandler"))
            set ((void*) +[] (void*, void*) { return 0; });

    const auto reel = readReel (argv[1]);
    const auto shots = readShots (argv[2]);
    std::vector<double> starts;
    for (auto& s : reel) if (starts.empty() || s.start != starts.back()) starts.push_back (s.start);
    const auto part = (size_t) std::atoi (argv[3]);
    if (part >= starts.size() || part >= shots.size()) { std::fprintf (stderr, "no such part\n"); return 1; }

    double lasts = 0;
    for (auto& s : reel) if (s.start == starts[part]) lasts = jmax (lasts, s.length + (part + 1 == starts.size() ? s.ring : 0.0));
    // Only what can be in the picture: this part and what still rises from the ones before.
    std::vector<Segment> near;
    for (auto& s : reel) if (s.start <= starts[part] && s.start + s.length + 1.0 > starts[part] - kRollSeconds) near.push_back (s);
    const double from = argc > 5 ? std::atof (argv[4]) : 0.0, to = argc > 5 ? std::atof (argv[5]) : lasts;
    { const auto film = std::make_unique<Film> (near, shots[part], starts[part], from, jmin (to, lasts)); MessageManager::getInstance()->runDispatchLoop(); }
    return 0;
}
