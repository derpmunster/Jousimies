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
            g.setColour (grabbed ? Colours::amber : Colours::panelEdge);
            g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, grabbed ? 2.0f : 1.0f);
            const auto lamp = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ r.getX() + 16.0f, r.getCentreY() });
            g.setColour (lit ? Colours::amber : Colours::panelEdge);
            g.fillEllipse (lamp);
            g.setColour (lit ? Colours::cream : Colours::dimText);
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
        g.setColour (Colours::amber);
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }

private:
    APVTS& state;
    float lastType = -1.0f, lastDrive = -1.0f;
};

//==============================================================================
// EQ: its curve over a live spectrum of the output. Drag the points.
class FxPage::EqDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    EqDisplay (JousimiesProcessor& p) : proc (p), state (p.getState()), window ((size_t) kFft), smooth ((size_t) kCols, -100.0f)
    {
        for (int i = 0; i < kFft; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (kFft - 1));
        setTooltip ("Drag a point to set its frequency and gain. Mouse wheel on a bell sets its width. Double-click resets a point");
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
            g.setColour (Colours::copper.withAlpha (0.22f));
            g.fillPath (s);
        }

        // curve
        float v[fx::kNumFxParams];
        for (int i = 0; i < fx::kNumFxParams; ++i) v[i] = raw (state, fx::kFxParams[i].id);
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
            const float y = dbToY (juce::jlimit (-24.0f, 24.0f, 20.0f * std::log10 (std::max (1.0e-6f, mag))));
            if (px == 0) curve.startNewSubPath ((float) px, y); else curve.lineTo ((float) px, y);
        }
        g.setColour (on ? Colours::amber : Colours::dimText);
        g.strokePath (curve, juce::PathStrokeType (2.0f));

        // points
        g.setFont (captionFont (9.0f, true));
        for (int k = 0; k < kNodes; ++k)
        {
            const auto c = nodePos (k);
            const auto dot = juce::Rectangle<float> (16.0f, 16.0f).withCentre (c);
            g.setColour (k == picked ? Colours::amber : Colours::knobTop);
            g.fillEllipse (dot);
            g.setColour (Colours::amber.withAlpha (0.9f));
            g.drawEllipse (dot, 1.0f);
            g.setColour (k == picked ? Colours::background : Colours::cream);
            g.drawText (kLabels[k], dot.toNearestInt(), juce::Justification::centred);
        }

        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        picked = -1;
        float best = 14.0f;
        for (int k = 0; k < kNodes; ++k)
        {
            const float d = nodePos (k).getDistanceFrom (e.position);
            if (d < best) { best = d; picked = k; }
        }
        if (picked >= 0)
            for (auto* id : { kNodes_[picked].freq, kNodes_[picked].gain })
                if (id != nullptr) if (auto* p = state.getParameter (id)) p->beginChangeGesture();
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (picked < 0) return;
        const auto& nd = kNodes_[picked];
        setRaw (nd.freq, (float) xToHz (juce::jlimit (0.0f, 1.0f, e.position.x / (float) getWidth())));
        if (nd.gain != nullptr)
            setRaw (nd.gain, juce::jlimit (-18.0f, 18.0f, yToDb (e.position.y)));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (picked >= 0)
            for (auto* id : { kNodes_[picked].freq, kNodes_[picked].gain })
                if (id != nullptr) if (auto* p = state.getParameter (id)) p->endChangeGesture();
        picked = -1;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        for (int k = 0; k < kNodes; ++k)
            if (nodePos (k).getDistanceFrom (e.position) < 14.0f)
            {
                if (k == 0)      setParameterValue (state, kNodes_[k].freq, 10.0f);      // low cut off
                else if (k == 5) setParameterValue (state, kNodes_[k].freq, 20000.0f);   // high cut off
                else             setParameterValue (state, kNodes_[k].gain, 0.0f);
            }
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        for (int k = 2; k <= 3; ++k)
            if (nodePos (k).getDistanceFrom (e.position) < 30.0f)
            {
                const char* id = k == 2 ? fx::kFxParams[fx::E1Q].id : fx::kFxParams[fx::E2Q].id;
                setParameterValue (state, id, juce::jlimit (0.3f, 12.0f, raw (state, id) * std::exp (w.deltaY * 1.5f)));
                repaint();
                return;
            }
    }

private:
    struct Node { const char* freq; const char* gain; };
    static constexpr int kNodes = 6, kFft = 4096, kCols = 140;
    inline static const char* const kLabels[kNodes] = { "LC", "L", "1", "2", "H", "HC" };
    inline static const Node kNodes_[kNodes] = {
        { fx::kFxParams[fx::ELoCut].id, nullptr },
        { fx::kFxParams[fx::ELoF].id,   fx::kFxParams[fx::ELoG].id },
        { fx::kFxParams[fx::E1F].id,    fx::kFxParams[fx::E1G].id },
        { fx::kFxParams[fx::E2F].id,    fx::kFxParams[fx::E2G].id },
        { fx::kFxParams[fx::EHiF].id,   fx::kFxParams[fx::EHiG].id },
        { fx::kFxParams[fx::EHiCut].id, nullptr },
    };

    static double xToHz (float x) { return 20.0 * std::pow (1000.0, (double) x); }
    static float  hzToX (float hz) { return (float) (std::log (hz / 20.0) / std::log (1000.0)); }
    float dbToY (float db) const { const float h = (float) getHeight(); return h * 0.5f - db / 24.0f * (h * 0.5f - 10.0f); }
    float yToDb (float y) const  { const float h = (float) getHeight(); return (h * 0.5f - y) / (h * 0.5f - 10.0f) * 24.0f; }

    juce::Point<float> nodePos (int k) const
    {
        const auto& nd = kNodes_[k];
        const float x = juce::jlimit (8.0f, (float) getWidth() - 8.0f, hzToX (raw (state, nd.freq)) * (float) getWidth());
        const float y = nd.gain != nullptr ? dbToY (raw (state, nd.gain)) : dbToY (0.0f);
        return { x, y };
    }

    void setRaw (const char* id, float value)
    {
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    JousimiesProcessor& proc;
    APVTS& state;
    std::vector<float> window, smooth;
    int picked = -1;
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
            g.setColour (Colours::amber.withAlpha (0.8f));
            g.fillRect (lr.withWidth (lr.getWidth() * level));

            auto mr = lr.translated (0.0f, lr.getHeight() + 4.0f);
            g.setColour (Colours::panelEdge);
            g.fillRect (mr);
            const float cx = mr.getCentreX(), len = mr.getWidth() * 0.5f * std::abs (moved) / 24.0f;
            g.setColour (moved < 0 ? Colours::copper : Colours::cream.withAlpha (0.8f));
            g.fillRect (moved < 0 ? juce::Rectangle<float> (cx - len, mr.getY(), len, mr.getHeight())
                                  : juce::Rectangle<float> (cx, mr.getY(), len, mr.getHeight()));
            g.setColour (Colours::cream.withAlpha (0.85f));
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
    for (int q : { fx::DistDrive, fx::DistTone, fx::DistMix }) knob (*distPanel, q);

    phPanel = &makePanel ("Phaser");
    onToggle (*phPanel, fx::FxPhaser);
    for (int q : { fx::PhRate, fx::PhDepth, fx::PhFeed, fx::PhPan, fx::PhMix }) knob (*phPanel, q);

    chPanel = &makePanel ("Chorus");
    onToggle (*chPanel, fx::FxChorus);
    box (*chPanel, fx::ChType, "");
    for (int q : { fx::ChRate, fx::ChDepth, fx::ChMix }) knob (*chPanel, q);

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
    for (int q : { fx::ELoCut, fx::ELoF, fx::ELoG, fx::E1F, fx::E1G, fx::E1Q, fx::E2F, fx::E2G, fx::E2Q, fx::EHiF, fx::EHiG, fx::EHiCut })
        knob (*eqPanel, q);

    compPanel = &makePanel ("Compressor  (3 bands)");
    onToggle (*compPanel, fx::FxComp);
    compStyleBox = &compPanel->add<juce::ComboBox>();
    styleCombo (*compStyleBox);
    for (int i = 0; i < (int) std::size (fx::kCompStyles); ++i)
        compStyleBox->addItem (fx::kCompStyles[i].name, i + 1);
    compStyleBox->setTextWhenNothingSelected ("Style...");
    compStyleBox->setTooltip ("Ready-made compressor settings");
    compStyleBox->onChange = [this]
    {
        const int id = compStyleBox->getSelectedId();
        if (id > 0) applyCompStyle (id - 1);
        compStyleBox->setSelectedId (0, juce::dontSendNotification);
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
    compMeters->repaint();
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
    dlPanel  ->setBounds (margin + 330 + 500 + 3 * gap, y1, W - margin - (margin + 830 + 3 * gap), h1);

    {
        auto c = distPanel->content();
        auto& it = items[distPanel];
        it[0]->setBounds (c.removeFromTop (30).removeFromLeft (180));
        c.removeFromTop (6);
        distCurve->setBounds (c.removeFromTop (130));
        c.removeFromTop (6);
        grid (it, 1, it.size(), c, 3, c.getHeight());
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
        c.removeFromTop (10);
        grid (it, 1, it.size(), c.removeFromTop (110), 3, 110);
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
    rvPanel  ->setBounds (margin, y2, 250, h2);
    eqPanel  ->setBounds (margin + 250 + gap, y2, 590, h2);
    compPanel->setBounds (margin + 840 + 2 * gap, y2, W - margin - (margin + 840 + 2 * gap), h2);

    {
        auto c = rvPanel->content().withTrimmedTop (6);
        auto& it = items[rvPanel];
        grid (it, 0, 3, c.removeFromTop (110), 3, 110);
        c.removeFromTop (12);
        grid (it, 3, 5, c.removeFromTop (110).reduced (c.getWidth() / 6, 0), 2, 110);
    }
    {
        auto c = eqPanel->content();
        auto& it = items[eqPanel];
        eqDisplay->setBounds (c.removeFromTop (184));
        c.removeFromTop (6);
        const int rh = c.getHeight() / 2;
        grid (it, 0, 6, c.removeFromTop (rh), 6, rh);
        grid (it, 6, 12, c, 6, rh);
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
