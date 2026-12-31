/*
  ==============================================================================
    Jousimies - FxPage.cpp
  ==============================================================================
*/
#include "FxPage.h"

namespace jousimies
{

namespace fx = dsp::fx;

namespace
{
    const char* idOf (int param)              { return fx::kFxParams[param].id; }
    float raw (APVTS& s, const char* id)      { return s.getRawParameterValue (id)->load(); }
    bool  effectIsOn (APVTS& s, int f)        { return raw (s, fx::kFxOnIds[f]) > 0.5f; }

    // Small in-place radix-2 FFT for the spectrum (n = power of two).
    void fft (std::vector<std::complex<float>>& a)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const float ang = -2.0f * juce::MathConstants<float>::pi / (float) len;
            const std::complex<float> wl (std::cos (ang), std::sin (ang));
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<float> w (1.0f, 0.0f);
                for (size_t j = 0; j < len / 2; ++j)
                {
                    const auto u = a[i + j], v = a[i + j + len / 2] * w;
                    a[i + j] = u + v;
                    a[i + j + len / 2] = u - v;
                    w *= wl;
                }
            }
        }
    }
}

//==============================================================================
/** The way of the sound. A click switches an effect on or off, dragging sideways changes the order. */
class FxPage::OrderStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit OrderStrip (JousimiesProcessor& p) : proc (p), state (p.getState())
    {
        setTitle ("Order of the effects");
        setTooltip ("The way of the sound, from left to right. A click switches an effect on or off, dragging it sideways changes the order");
    }

    void tick()
    {
        uint32_t now = proc.getFxOrder() * 128u;
        for (int f = 0; f < fx::kNumFx; ++f) now += effectIsOn (state, f) ? 1u << f : 0u;
        if (now != last) { last = now; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto order = fx::unpackOrder (proc.getFxOrder());
        const auto font = letters (Size::body, Weight::medium);
        for (int i = 0; i < fx::kNumFx; ++i)
        {
            const int f = order[(size_t) i];
            const auto r = tile (i);
            const bool on = effectIsOn (state, f), active = grab == f || (grab < 0 && pointedAt == f);
            g.setColour (active ? Colours::raised : Colours::well);
            g.fillRect (r);
            jousimies::lamp (g, { r.getX() + 20.0f, r.getCentreY() }, on, active);
            print (g, fx::kFxNames[f], r.getX() + 38.0f, r.getCentreY() + 6.0f, font, on || active ? Colours::print : Colours::soft);
            if (i < fx::kNumFx - 1) chevron (g, { r.getRight() + gap * 0.5f, r.getCentreY() }, 5.0f, Towards::right, Colours::soft);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override    { pointAt (effectAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override      { pointAt (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        grab = effectAt (e.position);
        moved = false;
        if (grab >= 0 && e.mods.isPopupMenu())
        {
            const int f = std::exchange (grab, -1);
            showParameterMenu (*this, *state.getParameter (fx::kFxOnIds[f]));
        }
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        moved = moved || std::abs (e.getDistanceFromDragStartX()) > 4;
        if (grab < 0 || ! moved) return;
        auto order = fx::unpackOrder (proc.getFxOrder());
        int at = 0;
        while (order[(size_t) at] != grab) ++at;
        // Once the mouse passes the middle of a neighbour, the two swap.
        if (at > 0 && e.position.x < tile (at - 1).getCentreX())                   std::swap (order[(size_t) at], order[(size_t) at - 1]);
        else if (at < fx::kNumFx - 1 && e.position.x > tile (at + 1).getCentreX()) std::swap (order[(size_t) at], order[(size_t) at + 1]);
        else return;
        proc.setFxOrder (fx::packOrder (order));
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (grab >= 0 && ! moved) setParameterValue (state, fx::kFxOnIds[grab], effectIsOn (state, grab) ? 0.0f : 1.0f);
        grab = -1;
        pointedAt = effectAt (e.position);
        repaint();
    }

private:
    juce::Rectangle<float> tile (int i) const
    {
        const float w = ((float) getWidth() - gap * (fx::kNumFx - 1)) / (float) fx::kNumFx;
        return { (float) i * (w + gap), 0.0f, w, (float) getHeight() };
    }
    int effectAt (juce::Point<float> at) const
    {
        const auto order = fx::unpackOrder (proc.getFxOrder());
        for (int i = 0; i < fx::kNumFx; ++i) if (tile (i).contains (at)) return order[(size_t) i];
        return -1;
    }
    void pointAt (int f) { if (f != pointedAt) { pointedAt = f; repaint(); } }

    static constexpr float gap = 32.0f;
    JousimiesProcessor& proc;
    APVTS& state;
    uint32_t last = 0;
    int grab = -1, pointedAt = -1;
    bool moved = false;
};

//==============================================================================
/** What the distortion makes of a level: from left to right what goes in, from bottom to top what comes out. */
class FxPage::DistCurve : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DistCurve (APVTS& s) : state (s) { setTooltip ("What the distortion does to a wave: from left to right what goes in, from bottom to top what comes out"); }

    void tick()
    {
        const float t = raw (state, idOf (fx::DistType)), d = raw (state, idOf (fx::DistDrive));
        if (std::abs (t - type) < 0.01f && std::abs (d - drive) < 0.001f) return;
        type = t;
        drive = d;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.fillAll (Colours::well);
        g.setColour (Colours::grid);
        g.fillRect (0.0f, r.getCentreY() - 0.5f, r.getWidth(), 1.0f);
        g.fillRect (r.getCentreX() - 0.5f, 0.0f, 1.0f, r.getHeight());
        juce::Path p;
        for (int i = 0; i <= 160; ++i)
        {
            const float x = -1.0f + 2.0f * (float) i / 160.0f;
            const float y = juce::jlimit (-1.25f, 1.25f, fx::Effects::curveAt (juce::roundToInt (type), drive, x));
            const juce::Point<float> at (r.getWidth() * (float) i / 160.0f, r.getCentreY() - y / 1.4f * r.getHeight() * 0.5f);
            if (i == 0) p.startNewSubPath (at); else p.lineTo (at);
        }
        g.setColour (Colours::print);
        g.strokePath (p, juce::PathStrokeType (2.0f));
    }

private:
    APVTS& state;
    float type = -1.0f, drive = -1.0f;
};

//==============================================================================
/** The EQ's curve over a live spectrum of the output: a low cut, a low shelf, up to six bells, a high shelf, a high cut.
    One of them is always chosen; its numbers stand under the picture. */
class FxPage::EqDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int kPoints = 4 + fx::kNumEqBells, kFirstBell = 2;
    static bool isBell (int k) noexcept { return k >= kFirstBell && k < kFirstBell + fx::kNumEqBells; }

    struct Point { int freq, gain, width, on; juce::String name; };
    static Point point (int k)
    {
        if (k == 0)           return { fx::ELoCut, -1, -1, -1, "Low cut" };
        if (k == 1)           return { fx::ELoF, fx::ELoG, -1, -1, "Low shelf" };
        if (k == kPoints - 2) return { fx::EHiF, fx::EHiG, -1, -1, "High shelf" };
        if (k == kPoints - 1) return { fx::EHiCut, -1, -1, -1, "High cut" };
        const int b = k - kFirstBell;
        return { fx::eqBellF (b), fx::eqBellG (b), fx::eqBellQ (b), fx::eqBellOn (b), "Bell " + juce::String (b + 1) };
    }

    explicit EqDisplay (JousimiesProcessor& p) : proc (p), state (p.getState()), window ((size_t) kFft), smooth ((size_t) kCols, -100.0f)
    {
        for (int i = 0; i < kFft; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (kFft - 1));
        setTitle ("EQ");
        setTooltip ("Drag a point to set its frequency and gain, turn the mouse wheel on a bell for its width. A double-click on an empty place adds a bell, one on a bell removes it");
        chosen = nearestOn (kFirstBell);
    }

    std::function<void()> onChosen;                            // another point is chosen, or bells have come or gone

    int  getChosen() const noexcept  { return chosen; }
    bool isOn (int k) const          { const int on = point (k).on; return on < 0 || value (on) > 0.5f; }
    int  countBells() const          { int n = 0; for (int b = 0; b < fx::kNumEqBells; ++b) n += isOn (kFirstBell + b) ? 1 : 0; return n; }

    /** Adds a bell (the first one that is off) at a frequency and gain, and chooses it. */
    void addBell (float hz, float gainDb)
    {
        for (int k = kFirstBell; k < kFirstBell + fx::kNumEqBells; ++k)
        {
            if (isOn (k)) continue;
            const auto pt = point (k);
            setParameterValue (state, idOf (pt.freq), juce::jlimit (30.0f, 18000.0f, hz));
            setParameterValue (state, idOf (pt.gain), juce::jlimit (-18.0f, 18.0f, gainDb));
            setParameterValue (state, idOf (pt.width), 1.0f);
            setParameterValue (state, idOf (pt.on), 1.0f);
            choose (k);
            return;
        }
    }

    /** Removes a bell (switches it off). Shelves and cuts are set flat instead. */
    void remove (int k)
    {
        const auto pt = point (k);
        if (isBell (k))               { setParameterValue (state, idOf (pt.on), 0.0f); if (chosen == k) choose (nearestOn (k)); }
        else if (k == 0)              setParameterValue (state, idOf (pt.freq), 10.0f);      // low cut off
        else if (k == kPoints - 1)    setParameterValue (state, idOf (pt.freq), 20000.0f);   // high cut off
        else                          setParameterValue (state, idOf (pt.gain), 0.0f);
        pointedAt = -1;
        label.hide();
        repaint();
    }

    /** The spectrum of the last moment, fast up and slow down, and whatever the host has changed. */
    void tick()
    {
        std::vector<float> in ((size_t) kFft);
        proc.copySpectrumInput (in.data(), kFft);
        std::vector<std::complex<float>> a ((size_t) kFft);
        for (int i = 0; i < kFft; ++i) a[(size_t) i] = { in[(size_t) i] * window[(size_t) i], 0.0f };
        fft (a);
        const double sr = std::max (8000.0, proc.getSampleRate());
        float moved = 0.0f;
        for (int c = 0; c < kCols; ++c)
        {
            const double f0 = xToHz ((float) c / kCols), f1 = xToHz ((float) (c + 1) / kCols);
            const int b0 = juce::jlimit (1, kFft / 2 - 1, (int) (f0 / sr * kFft)), b1 = juce::jlimit (b0 + 1, kFft / 2, (int) (f1 / sr * kFft));
            float m = 0.0f;
            for (int b = b0; b < b1; ++b) m = std::max (m, std::abs (a[(size_t) b]));
            const float db = 20.0f * std::log10 (std::max (1.0e-7f, m * 4.0f / (float) kFft));
            auto& s = smooth[(size_t) c];
            const float next = std::max (kFloor, db > s ? db : s + (db - s) * 0.18f);
            moved = std::max (moved, std::abs (next - s));
            s = next;
        }

        float sum = 0.0f;
        int bells = 0;
        for (int i = fx::EOn; i <= fx::EHiCut; ++i)      sum = sum * 1.3f + state.getParameter (idOf (i))->getValue();
        for (int i = fx::E1On; i < fx::kNumFxParams; ++i) sum = sum * 1.1f + state.getParameter (idOf (i))->getValue();
        for (int b = 0; b < fx::kNumEqBells; ++b)        bells += isOn (kFirstBell + b) ? 1 << b : 0;
        if (! dragging && ! isOn (chosen)) choose (nearestOn (chosen));   // a preset or the host has taken it away
        if (bells != lastBells)
        {
            lastBells = bells;
            if (onChosen) onChosen();
        }
        if (moved < 0.05f && std::abs (sum - lastSum) < 1.0e-6f) return;
        lastSum = sum;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight();
        const auto small = letters (Size::small);
        if (! scenic()) g.fillAll (Colours::well);              // (in the Scene its ground is in the picture: it is drawn often)

        juce::Path sound;                                      // the spectrum
        sound.startNewSubPath (0.0f, h);
        for (int c = 0; c < kCols; ++c)
            sound.lineTo (((float) c + 0.5f) / kCols * w, h - (smooth[(size_t) c] - kFloor) / -kFloor * h * 0.9f);
        sound.lineTo (w, h);
        sound.closeSubPath();
        g.setColour (Colours::area);
        g.fillPath (sound);

        for (const float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = std::round (hzToX (hz) * w);
            g.setColour (Colours::grid);
            g.fillRect (x, 0.0f, 1.0f, h);
            print (g, hz < 1000.0f ? juce::String ((int) hz) : juce::String ((int) (hz / 1000.0f)) + " k", x + 6.0f, h - 8.0f, small, Colours::soft);
        }
        for (const int db : { -12, -6, 0, 6, 12 })
        {
            const float y = std::round (dbToY ((float) db));
            g.setColour (db == 0 ? Colours::line : Colours::grid);
            g.fillRect (0.0f, y, w, 1.0f);
            if (db != 0) print (g, (db > 0 ? "+" : "") + printed (juce::String (db)), w - 8.0f, y - 5.0f, small, Colours::soft, Align::right);
        }

        g.setColour (Colours::print);
        g.strokePath (curve(), juce::PathStrokeType (2.2f));

        for (int k = 0; k < kPoints; ++k)
        {
            if (! isOn (k)) continue;
            const bool held = dragging && k == chosen;
            const auto dot = juce::Rectangle<float> (14.0f, 14.0f).withCentre (placeOf (k));
            g.setColour (held ? Colours::gold : k == chosen ? Colours::print : k == pointedAt ? Colours::raised : Colours::well);
            g.fillEllipse (dot);
            g.setColour (Colours::print);
            g.drawEllipse (dot, 2.2f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override    { pointAt (pointAtPlace (e.position, 14.0f)); }
    void mouseExit (const juce::MouseEvent&) override      { pointAt (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int hit = pointAtPlace (e.position, 14.0f);
        if (hit < 0) return;
        if (e.mods.isPopupMenu()) { if (isBell (hit)) remove (hit); return; }
        choose (hit);
        dragging = true;
        for (auto* p : touched()) p->beginChangeGesture();
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const auto pt = point (chosen);
        setPart (pt.freq, (float) xToHz (juce::jlimit (0.0f, 1.0f, e.position.x / (float) getWidth())));
        if (pt.gain >= 0) setPart (pt.gain, juce::jlimit (-18.0f, 18.0f, yToDb (e.position.y)));
        showLabel (chosen);
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        for (auto* p : touched()) p->endChangeGesture();
        dragging = false;
        pointedAt = -2;
        pointAt (pointAtPlace (e.position, 14.0f));
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        const int hit = pointAtPlace (e.position, 14.0f);
        if (hit >= 0) remove (hit);
        else          addBell ((float) xToHz (juce::jlimit (0.0f, 1.0f, e.position.x / (float) getWidth())), yToDb (e.position.y));
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const int hit = pointAtPlace (e.position, 30.0f, true);
        if (hit < 0) return;
        const char* id = idOf (point (hit).width);
        choose (hit);
        setParameterValue (state, id, juce::jlimit (0.3f, 12.0f, raw (state, id) * std::exp (wheel.deltaY * 1.5f)));
    }

private:
    static constexpr int kFft = 4096, kCols = 176;
    static constexpr float kFloor = -90.0f;                    // dB at the bottom of the spectrum

    float value (int param) const { return raw (state, idOf (param)); }
    static double xToHz (float x) { return 20.0 * std::pow (1000.0, (double) x); }
    static float  hzToX (float hz) { return (float) (std::log (hz / 20.0) / std::log (1000.0)); }
    float dbToY (float db) const { const float h = (float) getHeight(); return h * 0.5f - db / 24.0f * (h * 0.5f - 10.0f); }
    float yToDb (float y) const  { const float h = (float) getHeight(); return (h * 0.5f - y) / (h * 0.5f - 10.0f) * 24.0f; }

    /** The cuts, the shelves and bells 1 and 2 are the suite's own stages; bells 3 to 6 come after them. */
    juce::Path curve() const
    {
        float v[fx::kNumFxParams];
        for (int i = 0; i < fx::kNumFxParams; ++i) v[i] = value (i);
        for (int b = 0; b < 2; ++b) if (v[fx::eqBellOn (b)] < 0.5f) v[fx::eqBellG (b)] = 0.0f;
        const float sr = (float) std::max (8000.0, proc.getSampleRate());
        fx::EqBand bands[fx::kEqBands]; int slots[fx::kEqBands];
        const int n = fx::eqStages (v, sr, bands, slots);
        juce::Path p;
        for (int x = 0; x <= getWidth(); x += 2)
        {
            const float hz = (float) xToHz ((float) x / (float) getWidth());
            float mag = 1.0f;
            for (int s = 0; s < n; ++s) mag *= bands[s].gainAt (hz, sr);
            float db = 20.0f * std::log10 (std::max (1.0e-6f, mag));
            for (int b = 2; b < fx::kNumEqBells; ++b)
                if (v[fx::eqBellOn (b)] > 0.5f)
                    db += dsp::FxExtras::bellDbAt (hz, v[fx::eqBellF (b)], v[fx::eqBellG (b)], v[fx::eqBellQ (b)]);
            const float y = dbToY (juce::jlimit (-24.0f, 24.0f, db));
            if (x == 0) p.startNewSubPath (0.0f, y); else p.lineTo ((float) x, y);
        }
        return p;
    }

    juce::Point<float> placeOf (int k) const
    {
        const auto pt = point (k);
        return { juce::jlimit (9.0f, (float) getWidth() - 9.0f, hzToX (value (pt.freq)) * (float) getWidth()), dbToY (pt.gain >= 0 ? value (pt.gain) : 0.0f) };
    }

    /** The nearest point that is on, within reach (-1: none). The chosen one wins where two lie on each other. */
    int pointAtPlace (juce::Point<float> at, float reach, bool bellsOnly = false) const
    {
        int hit = -1;
        float best = reach;
        for (int k = 0; k < kPoints; ++k)
        {
            if (! isOn (k) || (bellsOnly && ! isBell (k))) continue;
            const float d = placeOf (k).getDistanceFrom (at) - (k == chosen ? 0.5f : 0.0f);
            if (d < best) { best = d; hit = k; }
        }
        return hit;
    }

    /** The point next to k that is on (k itself, if it is). */
    int nearestOn (int k) const
    {
        for (int away = 0; away < kPoints; ++away)
            for (const int i : { k - away, k + away })
                if (i >= 0 && i < kPoints && isOn (i)) return i;
        return 1;
    }

    void choose (int k)
    {
        if (chosen == k) return;
        chosen = k;
        if (onChosen) onChosen();
        repaint();
    }

    void pointAt (int k)
    {
        if (k == pointedAt) return;
        pointedAt = k;
        setMouseCursor (k >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        if (k >= 0) showLabel (k); else label.hide();
        repaint();
    }

    void showLabel (int k)
    {
        const auto pt = point (k);
        auto text = state.getParameter (idOf (pt.freq))->getCurrentValueAsText();
        if (pt.gain >= 0) text << ", " << printed (state.getParameter (idOf (pt.gain))->getCurrentValueAsText());
        const auto at = placeOf (k);
        label.show (*this, at.translated (0.0f, at.y < 46.0f ? 32.0f : -32.0f), text, pt.name);
    }

    std::vector<juce::RangedAudioParameter*> touched() const
    {
        const auto pt = point (chosen);
        std::vector<juce::RangedAudioParameter*> out { state.getParameter (idOf (pt.freq)) };
        if (pt.gain >= 0) out.push_back (state.getParameter (idOf (pt.gain)));
        return out;
    }
    void setPart (int param, float v) { if (auto* p = state.getParameter (idOf (param)); p != nullptr && std::isfinite (v)) p->setValueNotifyingHost (p->convertTo0to1 (v)); }

    JousimiesProcessor& proc;
    APVTS& state;
    std::vector<float> window, smooth;
    ValueLabel label;
    float lastSum = -1.0f;
    int chosen = 1, pointedAt = -1, lastBells = -1;
    bool dragging = false;
};

//==============================================================================
/** The first two rows of the compressor's table: how loud each band is, and how far the compressor moves it (to the left of
    the middle down, to the right up). */
class FxPage::CompMeters : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit CompMeters (JousimiesProcessor& p) : proc (p)
    {
        setTooltip ("How loud each band is, and how far the compressor turns it down (to the left) or lifts it (to the right)");
    }

    void tick()
    {
        const auto& comp = proc.getCompressor();
        const bool sounds = proc.getNumActiveVoices() > 0 || effectIsOn (proc.getState(), fx::FxComp);
        float moved = 0.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float l = sounds ? juce::jlimit (-60.0f, 0.0f, comp.level[k].load (std::memory_order_relaxed)) : -60.0f;
            const float c = sounds ? juce::jlimit (-24.0f, 24.0f, comp.moved[k].load (std::memory_order_relaxed)) : 0.0f;
            moved = std::max ({ moved, std::abs (l - level[k]), std::abs (c - change[k]) });
            level[k] = l;
            change[k] = c;
        }
        if (moved > 0.05f) repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto font = letters (Size::small, Weight::medium);
        for (int k = 0; k < 3; ++k)
        {
            const float x = (float) (250 * k), w = 146.0f, end = x + 220.0f, middle = x + w * 0.5f, reach = w * 0.5f * change[k] / 24.0f;
            g.setColour (Colours::line);
            g.fillRect (x, 8.0f, w, 6.0f);
            g.fillRect (x, 32.0f, w, 1.5f);
            g.setColour (Colours::gold);
            g.fillRect (x, 8.0f, w * (level[k] + 60.0f) / 60.0f, 6.0f);
            g.setColour (Colours::soft);
            g.fillRect (middle - 0.75f, 28.0f, 1.5f, 10.0f);
            g.setColour (Colours::print);
            g.fillRect (std::min (middle, middle + reach), 30.0f, std::abs (reach), 5.0f);
            if (level[k] > -59.9f) print (g, printed (juce::String (juce::roundToInt (level[k]))) + " dB", end, 16.0f, font, Colours::print, Align::right);
            print (g, printed (juce::String (change[k], 1)) + " dB", end, 38.0f, font, Colours::print, Align::right);
        }
    }

private:
    JousimiesProcessor& proc;
    float level[3] = { -60.0f, -60.0f, -60.0f }, change[3] = {};
};

//==============================================================================
FxPage::FxPage (JousimiesProcessor& p) : processor (p), state (p.getState())
{
    using Style = FineSetting::Style;
    strip = &add<OrderStrip> ({ 40, 88, 1760, 40 }, processor);
    constexpr int upper = 232, lower = 344;                    // the middles of the two rows of knobs

    // ---- Distortion -------------------------------------------------------------------------
    auto& dist = effect (fx::FxDistort, 40, 152, 320, "Overdrive, fuzz, tape, bits: eighteen ways to make it rougher");
    dist.choice (state, 240, 157, 120, idOf (fx::DistType), {}, "The kind of distortion");
    distCurve = &dist.add<DistCurve> ({ 40, 196, 320, 92 }, state);
    dist.knob (state,  80, lower, idOf (fx::DistDrive), "Drive", "How hard the sound is pushed into it");
    dist.knob (state, 160, lower, idOf (fx::DistTone),  "Tone",  "How bright the distorted sound is");
    dist.knob (state, 240, lower, idOf (fx::DistMix),   "Mix",   "How much of it is heard beside the clean sound");
    dist.knob (state, 320, lower, idOf (fx::DistGain),  "Level", "How loud the distorted sound is, so that more drive need not be louder");

    // ---- Phaser -----------------------------------------------------------------------------
    auto& phaser = effect (fx::FxPhaser, 400, 152, 240, "Notches that sweep up and down through the sound");
    phaser.knob (state, 440, upper, idOf (fx::PhRate),  "Speed",    "How fast it sweeps");
    phaser.knob (state, 520, upper, idOf (fx::PhDepth), "Depth",    "How far it sweeps");
    phaser.knob (state, 600, upper, idOf (fx::PhFeed),  "Feedback", "How sharply it rings");
    phaser.knob (state, 440, lower, idOf (fx::PhPan),   "Pan",      "The side it works on. The other side stays clean");
    phaser.knob (state, 520, lower, idOf (fx::PhMix),   "Mix",      "How much of it is heard beside the clean sound");

    // ---- Chorus -----------------------------------------------------------------------------
    auto& chorus = effect (fx::FxChorus, 680, 152, 240, "Copies that drift in time, for width");
    chorus.choice (state, 800, 157, 120, idOf (fx::ChType), {}, "Wide, or the character of a classic unit");
    chorus.knob (state, 720, upper, idOf (fx::ChRate),  "Speed", "How fast the copies drift");
    chorus.knob (state, 800, upper, idOf (fx::ChDepth), "Depth", "How far they drift");
    chorus.knob (state, 880, upper, idOf (fx::ChMix),   "Mix",   "How much of them is heard beside the clean sound");
    chorus.knob (state, 720, lower, idOf (fx::ChNoise), "Noise", "The hiss of the bucket-brigade chips in the old units");
    chorus.lamp (state, 776, lower - 14, idOf (fx::ChGate), "Noise gate", "The hiss stops when the sound does");

    // ---- Delay ------------------------------------------------------------------------------
    auto& delay = effect (fx::FxDelay, 960, 152, 480, "Echoes, in time with the song or free");
    delay.choice (state,  960, 208, 148, idOf (fx::DlTime),   "Time",    "The time from one echo to the next, in the song's time. Free: as long as Free time says");
    delay.choice (state, 1126, 208, 148, idOf (fx::DlRoute),  "Routing", "Ping-pong: the echoes jump from side to side. Stereo: each side has its own. Mono: one for both");
    delay.choice (state, 1292, 208, 148, idOf (fx::DlFilter), "Filter",  "What every echo passes through once more. Soft: Tone takes the top off. The others: Cutoff and Resonance",
                  { "Soft", "Low-pass 12 dB", "Low-pass 24 dB", "High-pass 12 dB", "High-pass 24 dB", "Band-pass", "Notch" });
    echoFree      = &delay.knob (state, 1000, lower, idOf (fx::DlFree), "Free time", "The time between the echoes while Time says Free");
    delay.knob (state, 1080, lower, idOf (fx::DlFeed), "Feedback", "How long the echoes go on");
    echoTone      = &delay.knob (state, 1160, lower, idOf (fx::DlTone), "Tone",      "How bright the echoes are while Filter says Soft");
    echoCutoff    = &delay.knob (state, 1240, lower, idOf (fx::DlCut),  "Cutoff",    "Where the filter of the echoes begins");
    echoResonance = &delay.knob (state, 1320, lower, idOf (fx::DlRes),  "Resonance", "How much that filter rings");
    delay.knob (state, 1400, lower, idOf (fx::DlMix),  "Mix",      "How loud the echoes are");

    // ---- Reverb -----------------------------------------------------------------------------
    auto& reverb = effect (fx::FxReverb, 1480, 152, 320, "A room around the sound");
    reverb.knob (state, 1520, upper, idOf (fx::RvSize),  "Size",    "How large the room is");
    reverb.knob (state, 1600, upper, idOf (fx::RvDecay), "Decay",   "How long it rings");
    reverb.knob (state, 1680, upper, idOf (fx::RvDamp),  "Damping", "How fast the top of it fades");
    reverb.knob (state, 1760, upper, idOf (fx::RvAir),   "Air",     "Takes the lows out of the reverb, so that it floats over the sound");
    reverb.knob (state, 1520, lower, idOf (fx::RvMix),   "Mix",     "How much of the room is heard");

    // ---- EQ ---------------------------------------------------------------------------------
    auto& eq = effect (fx::FxEq, 40, 432, 880, "Up to six bells, two shelves and two cuts");
    eqAdd    = &eq.add<WordButton> ({ 690, 437, 100, Grid::field }, "Add bell");
    eqRemove = &eq.add<WordButton> ({ 798, 437, 122, Grid::field }, "Remove bell");
    eqAdd->setTooltip ("Adds a bell at 1 kHz, up to six. A double-click in the picture adds one right there");
    eqRemove->setTooltip ("Removes the bell that is chosen. A double-click on it does the same");
    eqDisplay = &eq.add<EqDisplay> ({ 40, 476, 880, 320 }, processor);
    eqAdd->onClick    = [this] { eqDisplay->addBell (1000.0f, 0.0f); };
    eqRemove->onClick = [this] { eqDisplay->remove (eqDisplay->getChosen()); };
    eqDisplay->onChosen = [this] { showEqPoint(); };
    for (int k = 0; k < EqDisplay::kPoints; ++k)
    {
        const auto pt = EqDisplay::point (k);
        auto& numbers = eq.add<Page> (kWindow);
        numbers.word (40, 834, pt.name, Align::left, letters (Size::title, Weight::semibold), Colours::print);
        numbers.fine (state, { 200, 818, 220, FineSetting::rowHeight }, idOf (pt.freq), "Frequency", "Where it stands", Style::row);
        if (pt.gain >= 0)  numbers.fine (state, { 450, 818, 220, FineSetting::rowHeight }, idOf (pt.gain),  "Gain",  "How far it lifts or lowers the sound", Style::row);
        if (pt.width >= 0) numbers.fine (state, { 700, 818, 220, FineSetting::rowHeight }, idOf (pt.width), "Width", "How narrow the bell is: the higher the number, the narrower", Style::row);
        eqPoints.push_back (&numbers);
    }
    showEqPoint();

    // ---- Compressor -------------------------------------------------------------------------
    auto& comp = effect (fx::FxComp, 960, 432, 840, "Evens out the level in three bands, each by itself");
    comp.knob (state, 1000, 508, idOf (fx::CPush), "Push",   "How loud the sound goes into it: the louder, the more it works");
    comp.knob (state, 1080, 508, idOf (fx::CMix),  "Mix",    "How much of it is heard beside the untouched sound");
    comp.knob (state, 1160, 508, idOf (fx::COut),  "Output", "The level after it");
    comp.fine (state, { 1290, 480, 220, FineSetting::rowHeight }, idOf (fx::CLow),  "Low to mid",  "The frequency where the low band ends and the mid band begins", Style::row);
    comp.fine (state, { 1290, 514, 220, FineSetting::rowHeight }, idOf (fx::CHigh), "Mid to high", "The frequency where the mid band ends and the high band begins", Style::row);
    comp.fine (state, { 1290, 548, 220, FineSetting::rowHeight }, idOf (fx::CKnee), "Knee",        "How gently it sets in around the threshold", Style::row);
    juce::StringArray styles;
    for (auto& s : fx::kCompStyles) styles.add (s.name);
    auto& style = comp.add<Choice> ({ 1580, 480, 220, Grid::named }, "Style", styles);
    style.setTooltip ("Ready-made settings to start from. It says Custom as soon as one of them is changed");
    compStyle = &style.getBox();
    compStyle->setTextWhenNothingSelected ("Custom");
    compStyle->onChange = [this] { if (const int id = compStyle->getSelectedId(); id > 0) setCompStyle (id - 1); };

    const char* const rows[] = { "Level", "Change", "Threshold", "Ratio", "Attack", "Release", "Upward", "Gain" };
    const char* const tips[] = { "The level from which this band is turned down", "How much it is turned down over the threshold", "How fast it is turned down", "How fast it is let go again",
                                 "How far the quiet parts of this band are lifted", "The level of this band after it" };
    const char* const bands[] = { "Low", "Mid", "High" };
    compMeters = &comp.add<CompMeters> ({ 1080, 620, 720, 44 }, processor);
    for (int i = 0; i < 8; ++i) comp.word (960, i < 2 ? 636 + 22 * i : 684 + 32 * (i - 2), rows[i]);
    for (int b = 0; b < 3; ++b)
    {
        const int x = 1080 + 250 * b;
        comp.word (x, 610, bands[b], Align::left, letters (Size::body, Weight::semibold), Colours::print);
        auto& only = comp.add<Lamp> ({ x, 590, 10, 28 }, "Solo");
        only.setBounds (x + 220 - only.bestWidth(), 590, only.bestWidth(), 28);
        only.setTooltip ("Only this band is heard, until you switch it off or leave this page");
        only.onClick = [this, b, &only]
        {
            for (int i = 0; i < 3; ++i) if (i != b) solo[(size_t) i]->setToggleState (false, juce::dontSendNotification);
            processor.setCompressorSolo (only.getToggleState() ? b : -1);
        };
        solo[(size_t) b] = &only;
        for (int i = 0; i < 6; ++i)
            comp.fine (state, { x, 668 + 32 * i, 220, FineSetting::cellHeight }, idOf (fx::C1Thr + 6 * b + i), juce::String (bands[b]) + " " + juce::String (rows[i + 2]).toLowerCase(), tips[i], Style::cell);
    }
}

FxPage::~FxPage() = default;

Page& FxPage::effect (int which, int x, int y, int width, const juce::String& tip)
{
    section (x, y, width);
    lamp (state, x, y + 4, fx::kFxOnIds[which], fx::kFxNames[which], tip, Size::title);
    effects[(size_t) which] = &add<Page> (kWindow);
    return *effects[(size_t) which];
}

void FxPage::setCompStyle (int index)
{
    for (int k = 0; k < 24; ++k) setParameterValue (state, idOf (fx::CPush + k), fx::kCompStyles[index].v[k]);
    setParameterValue (state, fx::kFxOnIds[fx::FxComp], 1.0f);
}

/** The style whose 24 settings are the ones in use now, or -1 (Custom). */
int FxPage::currentCompStyle() const
{
    for (int i = 0; i < (int) std::size (fx::kCompStyles); ++i)
    {
        bool same = true;
        for (int k = 0; k < 24 && same; ++k)
        {
            const auto& info = fx::kFxParams[fx::CPush + k];
            same = std::abs (raw (state, info.id) - fx::kCompStyles[i].v[k]) <= 0.004f * (info.hi - info.lo);
        }
        if (same) return i;
    }
    return -1;
}

/** The numbers under the picture are those of the point that is chosen in it. */
void FxPage::showEqPoint()
{
    const int chosen = eqDisplay->getChosen();
    for (int k = 0; k < (int) eqPoints.size(); ++k) eqPoints[(size_t) k]->setVisible (k == chosen);
    eqAdd->setEnabled (eqDisplay->countBells() < fx::kNumEqBells);
    eqRemove->setEnabled (EqDisplay::isBell (chosen));
}

void FxPage::visibilityChanged()
{
    if (isVisible()) { timerCallback(); startTimerHz (30); return; }
    stopTimer();
    for (auto* s : solo) if (s != nullptr) s->setToggleState (false, juce::dontSendNotification);   // solo is for listening, never left on by accident
    processor.setCompressorSolo (-1);
}

void FxPage::timerCallback()
{
    for (int f = 0; f < fx::kNumFx; ++f) effects[(size_t) f]->setDimmed (! effectIsOn (state, f));
    const bool delayOn = effectIsOn (state, fx::FxDelay), soft = raw (state, idOf (fx::DlFilter)) < 0.5f;
    echoFree->setDimmed (! delayOn || juce::roundToInt (raw (state, idOf (fx::DlTime))) != fx::kFreeTime);
    echoTone->setDimmed (! delayOn || ! soft);
    echoCutoff->setDimmed (! delayOn || soft);
    echoResonance->setDimmed (! delayOn || soft);

    strip->tick();
    distCurve->tick();
    eqDisplay->tick();
    compMeters->tick();
    if (! compStyle->isPopupActive())                          // the box names the style in use
        if (const int style = currentCompStyle(); compStyle->getSelectedId() != style + 1)
            compStyle->setSelectedId (style + 1, juce::dontSendNotification);
}

} // namespace jousimies
