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
    float raw (APVTS& s, const char* id) { auto* v = s.getRawParameterValue (id); return v != nullptr ? v->load() : 0.0f; }

    bool effectIsOn (APVTS& s, int f) { return raw (s, fx::kFxOnIds[f]) > 0.5f; }

    void toggleEffect (APVTS& s, int f) { setParameterValue (s, fx::kFxOnIds[f], effectIsOn (s, f) ? 0.0f : 1.0f); }

    /** Lays widgets out in a grid of `cols` columns inside r. */
    void grid (const std::vector<juce::Component*>& w, size_t from, size_t to, juce::Rectangle<int> r, int cols, int rowH)
    {
        const int cw = r.getWidth() / std::max (1, cols);
        for (size_t i = from; i < to; ++i)
        {
            const int k = (int) (i - from), col = k % cols, row = k / cols;
            w[i]->setBounds (r.getX() + col * cw, r.getY() + row * rowH, cw, rowH);
        }
    }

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
// Tiles: the signal path. Click = on / off, drag sideways = change the order.
class FxPage::OrderStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit OrderStrip (JousimiesProcessor& p) : proc (p), state (p.getState())
    {
        setTooltip ("Click an effect to switch it on or off. Drag it sideways to change the order: sound runs from left to right");
    }

    void paint (juce::Graphics& g) override
    {
        const auto order = fx::unpackOrder (proc.getFxOrder());
        g.setFont (captionFont (12.0f, true));
        for (int i = 0; i < fx::kNumFx; ++i)
        {
            const int f = order[(size_t) i];
            const auto r = tile (i);
            const bool lit = effectIsOn (state, f), grabbed = grab == f;
            g.setColour (grabbed ? Colours::knobTop : Colours::panel);
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (grabbed ? Colours::gold : Colours::panelEdge);
            g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, grabbed ? 2.0f : 1.0f);
            const auto lamp = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ r.getX() + 16.0f, r.getCentreY() });
            g.setColour (lit ? Colours::gold : Colours::panelEdge);
            g.fillEllipse (lamp);
            g.setColour (lit ? Colours::text : Colours::dimText);
            g.drawText (juce::String (fx::kFxNames[f]).toUpperCase(), r.withTrimmedLeft (28.0f).toNearestInt(), juce::Justification::centredLeft);
            if (i < fx::kNumFx - 1)
            {
                g.setColour (Colours::dimText);
                const float ax = r.getRight() + gap * 0.5f, ay = r.getCentreY();
                juce::Path arrow;
                arrow.addTriangle (ax - 3.0f, ay - 4.0f, ax - 3.0f, ay + 4.0f, ax + 3.0f, ay);
                g.fillPath (arrow);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto order = fx::unpackOrder (proc.getFxOrder());
        grab = -1;
        for (int i = 0; i < fx::kNumFx; ++i)
            if (tile (i).contains (e.position)) grab = order[(size_t) i];
        downX = e.position.x;
        moved = false;
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (grab < 0) return;
        if (std::abs (e.position.x - downX) > 4.0f) moved = true;
        if (! moved) return;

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

    void mouseUp (const juce::MouseEvent&) override
    {
        if (grab >= 0 && ! moved) toggleEffect (state, grab);
        grab = -1;
        repaint();
    }

private:
    juce::Rectangle<float> tile (int i) const
    {
        const float w = ((float) getWidth() - gap * (fx::kNumFx - 1)) / (float) fx::kNumFx;
        return { (float) i * (w + gap), 0.0f, w, (float) getHeight() };
    }

    static constexpr float gap = 14.0f;
    JousimiesProcessor& proc;
    APVTS& state;
    int grab = -1;
    float downX = 0.0f;
    bool moved = false;
};

//==============================================================================
// What the distortion does to a level, -1..1 in.
class FxPage::DistCurve : public juce::Component
{
public:
    explicit DistCurve (APVTS& s) : state (s) {}

    bool needsRepaint()
    {
        const float t = raw (state, fx::kFxParams[fx::DistType].id), d = raw (state, fx::kFxParams[fx::DistDrive].id);
        if (std::abs (t - lastType) < 0.01f && std::abs (d - lastDrive) < 0.001f) return false;
        lastType = t; lastDrive = d;
        return true;
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Colours::background);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (Colours::panelEdge);
        g.drawLine (r.getX(), r.getCentreY(), r.getRight(), r.getCentreY(), 0.6f);
        g.drawLine (r.getCentreX(), r.getY(), r.getCentreX(), r.getBottom(), 0.6f);

        const int type = juce::roundToInt (lastType);
        juce::Path p;
        for (int i = 0; i <= 120; ++i)
        {
            const float x = -1.0f + 2.0f * (float) i / 120.0f;
            const float y = juce::jlimit (-1.25f, 1.25f, fx::Effects::curveAt (type, lastDrive, x));
            const juce::Point<float> pt (r.getX() + r.getWidth() * (float) i / 120.0f, r.getCentreY() - y / 1.3f * r.getHeight() * 0.5f);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (Colours::gold);
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }

private:
    APVTS& state;
    float lastType = -1.0f, lastDrive = -1.0f;
};

//==============================================================================
// EQ: its curve over a live spectrum of the output. Drag the points; add and remove bells.
class FxPage::EqDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    // The points: low cut, low shelf, six bells (each can be removed), high shelf, high cut.
    static constexpr int kNodes = 4 + fx::kNumEqBells, kFirstBell = 2;
    static bool isBell (int node) noexcept { return node >= kFirstBell && node < kFirstBell + fx::kNumEqBells; }

    struct Node { int freq, gain, width, on; const char* label; const char* name; };
    static Node node (int k) noexcept
    {
        static const char* const bellLabels[fx::kNumEqBells] = { "1", "2", "3", "4", "5", "6" };
        static const char* const bellNames[fx::kNumEqBells]  = { "BELL 1", "BELL 2", "BELL 3", "BELL 4", "BELL 5", "BELL 6" };
        if (k == 0)          return { fx::ELoCut, -1, -1, -1, "LC", "LOW CUT" };
        if (k == 1)          return { fx::ELoF, fx::ELoG, -1, -1, "L", "LOW SHELF" };
        if (k == kNodes - 2) return { fx::EHiF, fx::EHiG, -1, -1, "H", "HIGH SHELF" };
        if (k == kNodes - 1) return { fx::EHiCut, -1, -1, -1, "HC", "HIGH CUT" };
        const int b = k - kFirstBell;
        return { fx::eqBellF (b), fx::eqBellG (b), fx::eqBellQ (b), fx::eqBellOn (b), bellLabels[b], bellNames[b] };
    }

    EqDisplay (JousimiesProcessor& p) : proc (p), state (p.getState()), window ((size_t) kFft), smooth ((size_t) kCols, -100.0f)
    {
        for (int i = 0; i < kFft; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (kFft - 1));
        setTooltip ("Drag a point to set its frequency and gain. Double-click empty space to add a bell (up to six); "
                    "double-click or right-click a bell to remove it. Mouse wheel on a bell sets its width");
    }

    std::function<void()> onSelectionChanged;

    int  getSelected() const noexcept { return selected; }
    bool isOn (int k) const           { const auto nd = node (k); return nd.on < 0 || value (nd.on) > 0.5f; }
    int  countBells() const           { int n = 0; for (int b = 0; b < fx::kNumEqBells; ++b) n += isOn (kFirstBell + b) ? 1 : 0; return n; }

    /** Adds a bell (the first one that is off) at a frequency and gain, and selects it. */
    bool addBell (float hz, float gainDb)
    {
        for (int b = 0; b < fx::kNumEqBells; ++b)
        {
            const int k = kFirstBell + b;
            if (isOn (k)) continue;
            const auto nd = node (k);
            setParameterValue (state, id (nd.freq), juce::jlimit (30.0f, 18000.0f, hz));
            setParameterValue (state, id (nd.gain), juce::jlimit (-18.0f, 18.0f, gainDb));
            setParameterValue (state, id (nd.width), 1.0f);
            setParameterValue (state, id (nd.on), 1.0f);
            select (k);
            return true;
        }
        return false;
    }

    /** Removes a bell (switches it off). Shelves and cuts are set flat instead. */
    void removeNode (int k)
    {
        if (k < 0 || k >= kNodes) return;
        const auto nd = node (k);
        if (isBell (k))               { setParameterValue (state, id (nd.on), 0.0f); if (selected == k) select (-1); }
        else if (k == 0)              setParameterValue (state, id (nd.freq), 10.0f);      // low cut off
        else if (k == kNodes - 1)     setParameterValue (state, id (nd.freq), 20000.0f);   // high cut off
        else                          setParameterValue (state, id (nd.gain), 0.0f);
        repaint();
    }

    void updateSpectrum()
    {
        std::vector<float> in ((size_t) kFft);
        proc.copySpectrumInput (in.data(), kFft);
        std::vector<std::complex<float>> a ((size_t) kFft);
        for (int i = 0; i < kFft; ++i) a[(size_t) i] = { in[(size_t) i] * window[(size_t) i], 0.0f };
        fft (a);

        const double sr = std::max (8000.0, proc.getSampleRate());
        for (int c = 0; c < kCols; ++c)
        {
            const double f0 = xToHz ((float) c / kCols), f1 = xToHz ((float) (c + 1) / kCols);
            int b0 = (int) (f0 / sr * kFft), b1 = std::max (b0 + 1, (int) (f1 / sr * kFft));
            b0 = juce::jlimit (1, kFft / 2 - 1, b0); b1 = juce::jlimit (b0 + 1, kFft / 2, b1);
            float m = 0.0f;
            for (int b = b0; b < b1; ++b) m = std::max (m, std::abs (a[(size_t) b]));
            const float db = 20.0f * std::log10 (std::max (1.0e-7f, m * 4.0f / (float) kFft));
            auto& s = smooth[(size_t) c];
            s = db > s ? db : s + (db - s) * 0.18f;   // fast up, slow down
        }
        if (selected >= 0 && ! isOn (selected)) select (-1);   // its bell was removed elsewhere (a preset, the host)
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (Colours::background);
        g.fillRoundedRectangle (r, 5.0f);

        // grid: decades and +-6 dB lines
        g.setFont (captionFont (9.0f));
        for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = hzToX (hz) * r.getWidth();
            g.setColour (Colours::panelEdge.withAlpha (0.7f));
            g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
            g.setColour (Colours::dimText.withAlpha (0.7f));
            g.drawText (hz >= 1000.0f ? juce::String (hz / 1000.0f, 0) + "k" : juce::String ((int) hz), (int) x + 2, (int) r.getBottom() - 12, 30, 11, juce::Justification::left);
        }
        for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
        {
            g.setColour (Colours::panelEdge.withAlpha (std::abs (db) < 0.1f ? 1.0f : 0.5f));
            g.drawHorizontalLine ((int) dbToY (db), r.getX(), r.getRight());
            if (std::abs (db) > 0.1f)
            {
                g.setColour (Colours::dimText.withAlpha (0.7f));
                g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), (int) r.getRight() - 26, (int) dbToY (db) - 11, 22, 10, juce::Justification::right);
            }
        }

        // spectrum
        {
            juce::Path s;
            s.startNewSubPath (0.0f, r.getBottom());
            for (int c = 0; c < kCols; ++c)
            {
                const float level = juce::jlimit (0.0f, 1.0f, (smooth[(size_t) c] + 90.0f) / 90.0f);
                s.lineTo ((float) (c + 0.5f) / kCols * r.getWidth(), r.getBottom() - level * r.getHeight() * 0.9f);
            }
            s.lineTo (r.getRight(), r.getBottom());
            s.closeSubPath();
            g.setColour (Colours::red.withAlpha (0.22f));
            g.fillPath (s);
        }

        // curve: the suite's stages (cuts, shelves, bells 1 and 2), then bells 3 to 6
        float v[fx::kNumFxParams];
        for (int i = 0; i < fx::kNumFxParams; ++i) v[i] = value (i);
        for (int b = 0; b < 2; ++b) if (v[fx::eqBellOn (b)] < 0.5f) v[fx::eqBellG (b)] = 0.0f;
        const float sr = (float) std::max (8000.0, proc.getSampleRate());
        fx::EqBand bands[fx::kEqBands]; int slots[fx::kEqBands];
        const int n = fx::eqStages (v, sr, bands, slots);
        const bool on = v[fx::EOn] > 0.5f;
        juce::Path curve;
        for (int px = 0; px <= (int) r.getWidth(); px += 2)
        {
            const float hz = (float) xToHz ((float) px / r.getWidth());
            float mag = 1.0f;
            for (int s = 0; s < n; ++s) mag *= bands[s].gainAt (hz, sr);
            float db = 20.0f * std::log10 (std::max (1.0e-6f, mag));
            for (int b = 2; b < fx::kNumEqBells; ++b)
                if (v[fx::eqBellOn (b)] > 0.5f)
                    db += dsp::FxExtras::bellDbAt (hz, v[fx::eqBellF (b)], v[fx::eqBellG (b)], v[fx::eqBellQ (b)]);
            const float y = dbToY (juce::jlimit (-24.0f, 24.0f, db));
            if (px == 0) curve.startNewSubPath ((float) px, y); else curve.lineTo ((float) px, y);
        }
        juce::Path fill (curve);
        fill.lineTo (r.getRight(), dbToY (0.0f));
        fill.lineTo (r.getX(), dbToY (0.0f));
        fill.closeSubPath();
        g.setColour ((on ? Colours::gold : Colours::dimText).withAlpha (0.10f));
        g.fillPath (fill);
        g.setColour (on ? Colours::gold : Colours::dimText);
        g.strokePath (curve, juce::PathStrokeType (2.0f));

        // points
        g.setFont (captionFont (10.0f, true));
        for (int k = 0; k < kNodes; ++k)
        {
            if (! isOn (k)) continue;
            const auto c = nodePos (k);
            const bool lit = k == selected;
            const auto dot = juce::Rectangle<float> (lit ? 20.0f : 17.0f, lit ? 20.0f : 17.0f).withCentre (c);
            g.setColour (lit ? Colours::gold : Colours::knobTop);
            g.fillEllipse (dot);
            g.setColour (Colours::gold.withAlpha (0.9f));
            g.drawEllipse (dot, 1.0f);
            g.setColour (lit ? Colours::background : Colours::text);
            g.drawText (node (k).label, dot.toNearestInt(), juce::Justification::centred);
        }

        // the value of the point being dragged, next to it
        if (dragging && selected >= 0)
        {
            const auto nd = node (selected);
            juce::String text = hzText (value (nd.freq));
            if (nd.gain >= 0) text << "   " << juce::String (value (nd.gain), 1) << " dB";
            const auto c = nodePos (selected);
            auto box = juce::Rectangle<float> (118.0f, 18.0f).withCentre ({ c.x, c.y - 24.0f });
            if (box.getY() < 2.0f) box.setY (c.y + 14.0f);
            box.setX (juce::jlimit (2.0f, r.getRight() - box.getWidth() - 2.0f, box.getX()));
            g.setColour (Colours::panel.withAlpha (0.95f));
            g.fillRoundedRectangle (box, 4.0f);
            g.setColour (Colours::gold);
            g.drawRoundedRectangle (box, 4.0f, 1.0f);
            g.setColour (Colours::text);
            g.setFont (captionFont (11.0f, true));
            g.drawText (text, box.toNearestInt(), juce::Justification::centred);
        }

        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int hit = nodeAt (e.position, 14.0f);
        if (e.mods.isPopupMenu())   // right-click: remove a bell
        {
            if (hit >= 0 && isBell (hit)) removeNode (hit);
            return;
        }
        select (hit);
        dragging = hit >= 0;
        if (dragging)
        {
            const auto nd = node (hit);
            for (int q : { nd.freq, nd.gain })
                if (q >= 0) if (auto* p = state.getParameter (id (q))) p->beginChangeGesture();
        }
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging || selected < 0) return;
        const auto nd = node (selected);
        setRaw (nd.freq, (float) xToHz (juce::jlimit (0.0f, 1.0f, e.position.x / (float) getWidth())));
        if (nd.gain >= 0)
            setRaw (nd.gain, juce::jlimit (-18.0f, 18.0f, yToDb (e.position.y)));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging && selected >= 0)
        {
            const auto nd = node (selected);
            for (int q : { nd.freq, nd.gain })
                if (q >= 0) if (auto* p = state.getParameter (id (q))) p->endChangeGesture();
        }
        dragging = false;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        const int hit = nodeAt (e.position, 14.0f);
        if (hit >= 0) removeNode (hit);
        else          addBell ((float) xToHz (juce::jlimit (0.0f, 1.0f, e.position.x / (float) getWidth())), yToDb (e.position.y));
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int hit = nodeAt (e.position, 30.0f, true);
        if (hit < 0) return;
        const char* q = id (node (hit).width);
        setParameterValue (state, q, juce::jlimit (0.3f, 12.0f, raw (state, q) * std::exp (w.deltaY * 1.5f)));
        select (hit);
        repaint();
    }

private:
    static constexpr int kFft = 4096, kCols = 140;

    static const char* id (int param) noexcept { return fx::kFxParams[param].id; }
    float value (int param) const              { return raw (state, id (param)); }

    static double xToHz (float x) { return 20.0 * std::pow (1000.0, (double) x); }
    static float  hzToX (float hz) { return (float) (std::log (hz / 20.0) / std::log (1000.0)); }
    float dbToY (float db) const { const float h = (float) getHeight(); return h * 0.5f - db / 24.0f * (h * 0.5f - 10.0f); }
    float yToDb (float y) const  { const float h = (float) getHeight(); return (h * 0.5f - y) / (h * 0.5f - 10.0f) * 24.0f; }
    static juce::String hzText (float hz) { return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String ((int) std::lround (hz)) + " Hz"; }

    juce::Point<float> nodePos (int k) const
    {
        const auto nd = node (k);
        const float x = juce::jlimit (8.0f, (float) getWidth() - 8.0f, hzToX (value (nd.freq)) * (float) getWidth());
        const float y = nd.gain >= 0 ? dbToY (value (nd.gain)) : dbToY (0.0f);
        return { x, y };
    }

    /** The nearest point that is on, within `reach` pixels (-1 = none). */
    int nodeAt (juce::Point<float> at, float reach, bool bellsOnly = false) const
    {
        int hit = -1;
        float best = reach;
        for (int k = 0; k < kNodes; ++k)
        {
            if (! isOn (k) || (bellsOnly && ! isBell (k))) continue;
            const float d = nodePos (k).getDistanceFrom (at);
            if (d < best || (k == selected && d < reach && d <= best + 0.5f)) { best = d; hit = k; }
        }
        return hit;
    }

    void select (int k)
    {
        if (selected == k) return;
        selected = k;
        if (onSelectionChanged) onSelectionChanged();
        repaint();
    }

    void setRaw (int param, float v)
    {
        if (auto* p = state.getParameter (id (param)))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    }

    JousimiesProcessor& proc;
    APVTS& state;
    std::vector<float> window, smooth;
    int selected = -1;
    bool dragging = false;
};

//==============================================================================
// Compressor: each band's level and how far it moves, with solo.
class FxPage::CompMeters : public juce::Component
{
public:
    explicit CompMeters (JousimiesProcessor& p) : proc (p)
    {
        static const char* const names[3] = { "SOLO LOW", "SOLO MID", "SOLO HIGH" };
        for (int k = 0; k < 3; ++k)
        {
            auto& b = solo[(size_t) k];
            b.setButtonText (names[k]);
            b.setClickingTogglesState (true);
            b.setTooltip ("Hear only this band");
            b.onClick = [this, k] { setSolo (solo[(size_t) k].getToggleState() ? k : -1); };
            addAndMakeVisible (b);
        }
    }

    void setSolo (int band)
    {
        for (int k = 0; k < 3; ++k) solo[(size_t) k].setToggleState (k == band, juce::dontSendNotification);
        proc.setCompressorSolo (band);
    }

    void resized() override
    {
        const int w = getWidth() / 3;
        for (int k = 0; k < 3; ++k)
            solo[(size_t) k].setBounds (k * w + 6, getHeight() - 22, w - 12, 20);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& comp = proc.getCompressor();
        const int w = getWidth() / 3, h = getHeight() - 28;
        for (int k = 0; k < 3; ++k)
        {
            const auto r = juce::Rectangle<float> ((float) (k * w + 6), 0.0f, (float) (w - 12), (float) h);
            g.setColour (Colours::background);
            g.fillRoundedRectangle (r, 4.0f);

            const float level = juce::jlimit (0.0f, 1.0f, (comp.level[k].load() + 60.0f) / 60.0f);
            const float moved = juce::jlimit (-24.0f, 24.0f, comp.moved[k].load());
            auto lr = r.reduced (4.0f).withHeight ((r.getHeight() - 8.0f) * 0.5f - 2.0f);
            g.setColour (Colours::panelEdge);
            g.fillRect (lr);
            g.setColour (Colours::gold.withAlpha (0.8f));
            g.fillRect (lr.withWidth (lr.getWidth() * level));

            auto mr = lr.translated (0.0f, lr.getHeight() + 4.0f);
            g.setColour (Colours::panelEdge);
            g.fillRect (mr);
            const float cx = mr.getCentreX(), len = mr.getWidth() * 0.5f * std::abs (moved) / 24.0f;
            g.setColour (moved < 0 ? Colours::red : Colours::text.withAlpha (0.8f));
            g.fillRect (moved < 0 ? juce::Rectangle<float> (cx - len, mr.getY(), len, mr.getHeight())
                                  : juce::Rectangle<float> (cx, mr.getY(), len, mr.getHeight()));
            g.setColour (Colours::text.withAlpha (0.85f));
            g.setFont (captionFont (9.0f));
            g.drawText (juce::String (moved, 1) + " dB", mr.toNearestInt(), juce::Justification::centred);
        }
    }

private:
    JousimiesProcessor& proc;
    std::array<juce::TextButton, 3> solo;
};

//==============================================================================
FxPage::FxPage (JousimiesProcessor& p) : processor (p), state (p.getState())
{
    setInterceptsMouseClicks (false, true);

    strip = std::make_unique<OrderStrip> (processor);
    addAndMakeVisible (*strip);

    auto knob = [this] (Panel& panel, int param)
    {
        items[&panel].push_back (&panel.add<Knob> (state, fx::kFxParams[param].id, fx::kFxParams[param].caption, false));
    };
    auto box = [this] (Panel& panel, int param, const char* caption)
    {
        items[&panel].push_back (&panel.add<ChoiceBox> (state, fx::kFxParams[param].id, caption));
    };
    auto onToggle = [this] (Panel& panel, int effect)
    {
        onSwitch[&panel] = &panel.add<Toggle> (state, fx::kFxOnIds[effect], "ON");
    };

    distPanel = &makePanel ("Distortion");
    onToggle (*distPanel, fx::FxDistort);
    box (*distPanel, fx::DistType, "");
    distCurve = &distPanel->add<DistCurve> (state);
    for (int q : { fx::DistDrive, fx::DistTone, fx::DistMix, fx::DistGain }) knob (*distPanel, q);   // Level: so more drive need not mean more volume

    phPanel = &makePanel ("Phaser");
    onToggle (*phPanel, fx::FxPhaser);
    for (int q : { fx::PhRate, fx::PhDepth, fx::PhFeed, fx::PhPan, fx::PhMix }) knob (*phPanel, q);

    chPanel = &makePanel ("Chorus");
    onToggle (*chPanel, fx::FxChorus);
    box (*chPanel, fx::ChType, "");
    for (int q : { fx::ChRate, fx::ChDepth, fx::ChMix, fx::ChNoise }) knob (*chPanel, q);
    {
        auto& gate = chPanel->add<Toggle> (state, fx::kFxParams[fx::ChGate].id, "NOISE GATE");
        gate.setTooltip ("Noise: the hiss of the bucket-brigade chips in the old chorus units. With the gate on, the hiss stops when the sound does");
        items[chPanel].push_back (&gate);
    }

    dlPanel = &makePanel ("Delay");
    onToggle (*dlPanel, fx::FxDelay);
    box (*dlPanel, fx::DlTime, "Time");
    box (*dlPanel, fx::DlRoute, "Routing");
    box (*dlPanel, fx::DlFilter, "Filter");
    for (int q : { fx::DlFree, fx::DlFeed, fx::DlTone, fx::DlCut, fx::DlRes, fx::DlMix }) knob (*dlPanel, q);

    rvPanel = &makePanel ("Reverb");
    onToggle (*rvPanel, fx::FxReverb);
    for (int q : { fx::RvSize, fx::RvDecay, fx::RvDamp, fx::RvAir, fx::RvMix }) knob (*rvPanel, q);

    eqPanel = &makePanel ("EQ");
    onToggle (*eqPanel, fx::FxEq);
    eqDisplay = &eqPanel->add<EqDisplay> (processor);
    eqDisplay->onSelectionChanged = [this] { showEqPoint(); };
    eqPointName.setFont (captionFont (15.0f, true));
    eqPointName.setColour (juce::Label::textColourId, Colours::gold);
    eqHint.setFont (captionFont (12.0f));
    eqHint.setColour (juce::Label::textColourId, Colours::dimText);
    eqHint.setJustificationType (juce::Justification::topLeft);
    eqAdd.setTooltip ("Add a bell at 1 kHz (up to six). Double-clicking empty space in the picture adds one right there");
    eqRemove.setTooltip ("Remove the selected bell. Double-clicking or right-clicking a bell in the picture does the same");
    eqAdd.onClick    = [this] { eqDisplay->addBell (1000.0f, 0.0f); };
    eqRemove.onClick = [this] { eqDisplay->removeNode (eqDisplay->getSelected()); };
    for (auto* c : std::initializer_list<juce::Component*> { &eqPointName, &eqHint, &eqAdd, &eqRemove })
        eqPanel->addAndMakeVisible (*c);
    showEqPoint();

    compPanel = &makePanel ("Compressor  (3 bands)");
    onToggle (*compPanel, fx::FxComp);
    compStyleBox = &compPanel->add<juce::ComboBox>();
    styleCombo (*compStyleBox);
    for (int i = 0; i < (int) std::size (fx::kCompStyles); ++i)
        compStyleBox->addItem (fx::kCompStyles[i].name, i + 1);
    compStyleBox->setTextWhenNothingSelected ("Custom");
    compStyleBox->setTooltip ("Ready-made compressor settings. The box shows the style in use, or Custom once you change a knob");
    compStyleBox->onChange = [this]
    {
        const int id = compStyleBox->getSelectedId();
        if (id > 0) applyCompStyle (id - 1);
    };
    for (int q : { fx::CPush, fx::CMix, fx::CLow, fx::CHigh, fx::CKnee, fx::COut })
        compGlobal.push_back (&compPanel->add<Knob> (state, fx::kFxParams[q].id, fx::kFxParams[q].caption, false));
    compMeters = &compPanel->add<CompMeters> (processor);
    for (int b = 0; b < 3; ++b)
        for (int k = 0; k < 6; ++k)
        {
            const int q = fx::C1Thr + b * 6 + k;
            bandKnobs[(size_t) b].push_back (&compPanel->add<Knob> (state, fx::kFxParams[q].id, fx::kFxParams[q].caption, false));
        }
}

FxPage::~FxPage() = default;

Panel& FxPage::makePanel (const juce::String& title)
{
    panels.push_back (std::make_unique<Panel> (title));
    addAndMakeVisible (*panels.back());
    return *panels.back();
}

void FxPage::applyCompStyle (int index)
{
    const auto& s = fx::kCompStyles[index];
    for (int k = 0; k < 24; ++k)
        setParameterValue (state, fx::kFxParams[fx::CPush + k].id, s.v[k]);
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

/** The knobs under the EQ picture belong to the point that is selected there. */
void FxPage::showEqPoint()
{
    eqPointKnobs.clear();
    const int k = eqDisplay->getSelected();
    if (k >= 0)
    {
        const auto nd = EqDisplay::node (k);
        auto add = [this] (int param, const char* caption)
        {
            if (param < 0) return;
            eqPointKnobs.push_back (std::make_unique<Knob> (state, fx::kFxParams[param].id, caption, false));
            eqPanel->addAndMakeVisible (*eqPointKnobs.back());
        };
        add (nd.freq, "Frequency");
        add (nd.gain, "Gain");
        add (nd.width, "Width");
        eqPointName.setText (nd.name, juce::dontSendNotification);
    }
    eqPointName.setVisible (k >= 0);
    eqHint.setVisible (k < 0);
    updateEqButtons();
    if (compMeters != nullptr) resized();   // not while the page is still being built
}

void FxPage::updateEqButtons()
{
    const int k = eqDisplay->getSelected(), bells = eqDisplay->countBells();
    eqAdd.setEnabled (bells < fx::kNumEqBells);
    eqRemove.setEnabled (k >= 0 && EqDisplay::isBell (k));
    const juce::String hint = "Click a point to set it exactly with knobs.\nDouble-click empty space to add a bell: " + juce::String (bells) + " of " + juce::String (fx::kNumEqBells) + " in use.";
    if (eqHint.getText() != hint) eqHint.setText (hint, juce::dontSendNotification);
}

void FxPage::visibilityChanged()
{
    if (isVisible()) startTimerHz (30);
    else
    {
        stopTimer();
        if (compMeters != nullptr) compMeters->setSolo (-1);   // solo is for listening, never left on by accident
    }
}

void FxPage::timerCallback()
{
    strip->repaint();
    if (distCurve->needsRepaint()) distCurve->repaint();
    eqDisplay->updateSpectrum();
    updateEqButtons();
    compMeters->repaint();
    if (! compStyleBox->isPopupActive())   // the box names the style in use
    {
        const int style = currentCompStyle();
        if (compStyleBox->getSelectedId() != style + 1) compStyleBox->setSelectedId (style + 1, juce::dontSendNotification);
    }
}

void FxPage::resized()
{
    const int margin = 20, gap = 10, W = getWidth();
    strip->setBounds (margin, 92, W - 2 * margin, 34);

    auto placeOn = [this] (Panel* pnl)
    {
        if (auto* t = onSwitch[pnl]) t->setBounds (pnl->getWidth() - 62, 2, 56, 20);
    };

    // ---- Row 1 -------------------------------------------------------------------
    const int y1 = 136, h1 = 300;
    distPanel->setBounds (margin, y1, 330, h1);
    phPanel  ->setBounds (margin + 330 + gap, y1, 250, h1);
    chPanel  ->setBounds (margin + 330 + 250 + 2 * gap, y1, 250, h1);
    dlPanel  ->setBounds (margin + 330 + 500 + 3 * gap, y1, 520, h1);
    rvPanel  ->setBounds (margin + 830 + 520 + 4 * gap, y1, W - margin - (margin + 1350 + 4 * gap), h1);

    {
        auto c = distPanel->content();
        auto& it = items[distPanel];
        it[0]->setBounds (c.removeFromTop (30).removeFromLeft (180));
        c.removeFromTop (6);
        distCurve->setBounds (c.removeFromTop (130));
        c.removeFromTop (6);
        grid (it, 1, it.size(), c, 4, c.getHeight());
    }
    {
        auto c = phPanel->content().withTrimmedTop (6);
        auto& it = items[phPanel];
        grid (it, 0, 3, c.removeFromTop (c.getHeight() / 2), 3, c.getHeight() / 2);
        grid (it, 3, 5, c.reduced (c.getWidth() / 6, 0), 2, c.getHeight());
    }
    {
        auto c = chPanel->content();
        auto& it = items[chPanel];
        it[0]->setBounds (c.removeFromTop (30));
        c.removeFromTop (6);
        grid (it, 1, 4, c.removeFromTop (108), 3, 108);          // Rate, Depth, Mix
        c.removeFromTop (4);
        auto noise = c.removeFromTop (108);
        it[4]->setBounds (noise.removeFromLeft (noise.getWidth() / 3));   // Noise
        it[5]->setBounds (noise.withSizeKeepingCentre (noise.getWidth() - 16, 24));   // Noise gate
    }
    {
        auto c = dlPanel->content();
        auto& it = items[dlPanel];
        grid (it, 0, 3, c.removeFromTop (44).reduced (4, 0), 3, 44);
        c.removeFromTop (16);
        grid (it, 3, it.size(), c.removeFromTop (110), 6, 110);
    }

    // ---- Row 2 -------------------------------------------------------------------
    const int y2 = y1 + h1 + gap, h2 = 880 - 16 - y2;
    const int compW = 740;
    eqPanel  ->setBounds (margin, y2, W - 2 * margin - compW - gap, h2);     // the EQ is edited by drawing: it gets the room
    compPanel->setBounds (W - margin - compW, y2, compW, h2);

    {
        auto c = rvPanel->content().withTrimmedTop (6);
        auto& it = items[rvPanel];
        grid (it, 0, 3, c.removeFromTop (118).reduced (20, 0), 3, 118);
        c.removeFromTop (12);
        grid (it, 3, 5, c.removeFromTop (118).reduced (c.getWidth() / 6 + 14, 0), 2, 118);
    }
    {
        auto c = eqPanel->content();
        auto& it = items[eqPanel];
        juce::ignoreUnused (it);
        eqDisplay->setBounds (c.removeFromTop (c.getHeight() - 128));
        c.removeFromTop (8);
        auto side = c.removeFromLeft (104);
        eqPointName.setBounds (side.removeFromTop (26));
        eqHint.setBounds (side.withY (side.getY() - 26).withHeight (60).withWidth (c.getRight() - side.getX() - 150));
        auto buttons = c.removeFromRight (140).withSizeKeepingCentre (136, 64);
        eqAdd.setBounds (buttons.removeFromTop (28));
        buttons.removeFromTop (8);
        eqRemove.setBounds (buttons);
        int x = c.getX();
        for (auto& kn : eqPointKnobs) { kn->setBounds (x, c.getY(), 96, c.getHeight()); x += 100; }
    }
    {
        auto c = compPanel->content();
        auto top = c.removeFromTop (30);
        compStyleBox->setBounds (top.removeFromLeft (160));
        c.removeFromTop (4);
        auto knobsRow = c.removeFromTop (92);
        grid (compGlobal, 0, compGlobal.size(), knobsRow, 6, 92);
        c.removeFromTop (6);
        compMeters->setBounds (c.removeFromTop (80));
        c.removeFromTop (4);
        const int bw = c.getWidth() / 3;
        for (size_t b = 0; b < 3; ++b)
        {
            auto col = juce::Rectangle<int> (c.getX() + (int) b * bw, c.getY(), bw, c.getHeight());
            grid (bandKnobs[b], 0, 6, col, 3, col.getHeight() / 2);
        }
    }

    for (auto& pnl : panels) placeOn (pnl.get());
}

} // namespace jousimies
