/*
  ==============================================================================
    Jousimies - EnvelopeEditor.cpp
  ==============================================================================
*/
#include "EnvelopeEditor.h"
#include "../DSP/StringBody.h"

namespace jousimies
{

using dsp::AdsrEnvelope;

namespace
{
    const char* const kEnvIds[3][4] = { { ParamIDs::ampAttack, ParamIDs::ampDecay, ParamIDs::ampSustain, ParamIDs::ampRelease },
                                        { ParamIDs::fAttack,   ParamIDs::fDecay,   ParamIDs::fSustain,   ParamIDs::fRelease },
                                        { ParamIDs::modEnvA,   ParamIDs::modEnvD,  ParamIDs::modEnvS,    ParamIDs::modEnvR } };
    const char* const kSegmentNames[3] = { "Attack", "Decay", "Release" };

    void setNormalised (juce::RangedAudioParameter* p, float norm)
    {
        if (p != nullptr) p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm));
    }
    float real (const juce::RangedAudioParameter* p) { return p != nullptr ? p->convertFrom0to1 (p->getValue()) : 0.0f; }
}

//==============================================================================
class EnvelopeEditor::Graph : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Graph (JousimiesProcessor& p) : processor (p), state (p.getState())
    {
        setTooltip ("Drag a point to set a time or the sustain level. Drag a line up or down to bend it. Double-click sets it back, right-click opens the menu");
        vowelA = state.getParameter (ParamIDs::vowelA);
        vowelB = state.getParameter (ParamIDs::vowelB);
        morph  = state.getParameter (ParamIDs::vowelMorph);
        amount = state.getParameter (ParamIDs::vowelEnvAmt);
    }

    /** envelope: 0 amp, 1 filter, 2 mod, -1 nothing to show. vowel: draw it as the vowel's path. */
    void show (int envelope, bool vowel)
    {
        if (envelope == shown && vowel == vowelView) return;
        endDrag();
        shown = envelope;
        vowelView = vowel;
        for (auto& p : par) p = nullptr;
        if (shown >= 0)
        {
            for (int i = 0; i < 4; ++i) par[(size_t) i] = state.getParameter (kEnvIds[shown][i]);
            for (int i = 0; i < 3; ++i) par[(size_t) (4 + i)] = state.getParameter (ParamIDs::envCurve (shown, i));
        }
        hover = none;
        repaint();
    }

    /** Timer: repaint when a value or the playhead has moved. */
    void tick()
    {
        float sum = 0.0f;
        for (auto* p : par) if (p != nullptr) sum = sum * 1.618f + p->getValue();
        if (vowelView) sum += morph->getValue() * 3.0f + amount->getValue() * 5.0f + vowelA->getValue() * 7.0f + vowelB->getValue() * 11.0f;

        int stage = 0;
        float level = 0.0f, releaseStart = 0.0f;
        if (shown >= 0)
        {
            const auto& view = processor.getEngine().getEnvelopeView (shown);
            stage = view.stage.load (std::memory_order_relaxed);
            level = view.level.load (std::memory_order_relaxed);
            releaseStart = view.releaseStart.load (std::memory_order_relaxed);
        }
        const bool moved = std::abs (sum - lastSum) > 1.0e-7f || stage != headStage || std::abs (level - headLevel) > 1.0e-4f;
        lastSum = sum;
        headStage = stage;
        headLevel = level;
        headReleaseStart = releaseStart;
        if (moved) repaint();
    }

    //==============================================================================
    void paint (juce::Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat();
        g.setColour (Colours::background);
        g.fillRoundedRectangle (all, 4.0f);
        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (all.reduced (0.5f), 4.0f, 1.0f);

        if (shown < 0)
        {
            g.setColour (Colours::dimText);
            g.setFont (Fonts::text (14.0f));
            g.drawFittedText ("The vowel envelope is off.\nChoose what the vowel follows below.", getLocalBounds().reduced (20), juce::Justification::centred, 3);
            return;
        }

        const auto L = layout();
        const auto plot = L.plot;

        // Level lines and segment borders
        g.setColour (Colours::panelEdge.withAlpha (0.55f));
        for (int i = 0; i <= 4; ++i)
            g.drawHorizontalLine (juce::roundToInt (plot.getY() + plot.getHeight() * (float) i / 4.0f), plot.getX(), plot.getRight());
        for (float x : { L.xA, L.xD, L.xH })
            g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());

        if (vowelView)   // the vowels the path runs between
        {
            g.setFont (captionFont (11.0f, true));
            g.setColour (Colours::gold.withAlpha (0.75f));
            g.drawText (vowelB->getCurrentValueAsText(), plot.withHeight (14.0f).translated (2.0f, 1.0f).toNearestInt(), juce::Justification::topRight);
            g.drawText (vowelA->getCurrentValueAsText(), plot.withTop (plot.getBottom() - 14.0f).translated (-2.0f, -1.0f).toNearestInt(), juce::Justification::bottomRight);
        }

        // The curve
        juce::Path curve;
        const int steps = 40;
        curve.startNewSubPath (L.x0, yOf (plot, 0.0f));
        for (int i = 1; i <= steps; ++i)
        {
            const float u = (float) i / (float) steps;
            curve.lineTo (L.x0 + (L.xA - L.x0) * u, yOf (plot, AdsrEnvelope::attackShape (u, L.cA)));
        }
        for (int i = 1; i <= steps; ++i)
        {
            const float u = (float) i / (float) steps;
            curve.lineTo (L.xA + (L.xD - L.xA) * u, yOf (plot, L.sustain + (1.0f - L.sustain) * AdsrEnvelope::fallShape (u, AdsrEnvelope::kDecaySharpness, L.cD)));
        }
        curve.lineTo (L.xH, yOf (plot, L.sustain));
        for (int i = 1; i <= steps; ++i)
        {
            const float u = (float) i / (float) steps;
            curve.lineTo (L.xH + (L.xR - L.xH) * u, yOf (plot, L.sustain * AdsrEnvelope::fallShape (u, AdsrEnvelope::kReleaseSharpness, L.cR)));
        }

        juce::Path fill (curve);
        const float baseY = yOf (plot, 0.0f);
        fill.lineTo (L.xR, juce::jmax (baseY, plot.getBottom()));
        fill.lineTo (L.x0, juce::jmax (baseY, plot.getBottom()));
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (Colours::gold.withAlpha (0.28f), 0.0f, plot.getY(), Colours::gold.withAlpha (0.03f), 0.0f, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (Colours::gold);
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // The key is held between the decay and the release: a dotted stretch says so.
        g.setColour (Colours::dimText);
        g.setFont (captionFont (10.0f));
        g.drawText ("KEY HELD", juce::Rectangle<float> (L.xD, plot.getBottom() - 13.0f, L.xH - L.xD, 12.0f).toNearestInt(), juce::Justification::centred);

        // Segment values under the picture
        const auto label = [&] (float a, float b, const char* name)
        {
            g.setColour (Colours::dimText);
            g.setFont (captionFont (11.0f, true));
            g.drawText (name, juce::Rectangle<float> (a - 10.0f, plot.getBottom() + 3.0f, b - a + 20.0f, 13.0f).toNearestInt(), juce::Justification::centred);
        };
        label (L.x0, L.xA, "A");
        label (L.xA, L.xD, "D");
        label (L.xD, L.xH, "S");
        label (L.xH, L.xR, "R");

        // Handles: round for points, diamonds for the bends
        for (int h = attackPoint; h <= releaseLine; ++h)
        {
            const auto c = handlePosition (L, (Handle) h);
            const bool hot = h == hover || h == dragged;
            if (h >= attackLine)
            {
                juce::Path d;
                const float s = hot ? 5.5f : 4.0f;
                d.addQuadrilateral (c.x, c.y - s, c.x + s, c.y, c.x, c.y + s, c.x - s, c.y);
                g.setColour (Colours::background);
                g.fillPath (d);
                g.setColour (hot ? Colours::text : Colours::gold.withAlpha (0.8f));
                g.strokePath (d, juce::PathStrokeType (1.4f));
            }
            else
            {
                const float rad = hot ? 7.0f : 5.5f;
                g.setColour (Colours::background);
                g.fillEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
                g.setColour (hot ? Colours::text : Colours::gold);
                g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 2.0f);
            }
        }

        // The newest note's place on the curve
        if (const auto head = playhead (L))
        {
            g.setColour (Colours::red.withAlpha (0.35f));
            g.fillEllipse (head->x - 8.0f, head->y - 8.0f, 16.0f, 16.0f);
            g.setColour (Colours::red);
            g.fillEllipse (head->x - 4.0f, head->y - 4.0f, 8.0f, 8.0f);
            g.setColour (Colours::text);
            g.drawEllipse (head->x - 4.0f, head->y - 4.0f, 8.0f, 8.0f, 1.0f);
        }

        // The value at the mouse
        const int shownHandle = dragged != none ? dragged : hover;
        if (shownHandle != none)
        {
            const auto text = describe ((Handle) shownHandle);
            g.setFont (Fonts::text (12.5f, true));
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 16.0f;
            const auto c = handlePosition (L, (Handle) shownHandle);
            auto box = juce::Rectangle<float> (c.x - w * 0.5f, c.y - 30.0f, w, 20.0f);
            if (box.getY() < 2.0f) box.setY (c.y + 12.0f);
            box.setX (juce::jlimit (2.0f, juce::jmax (2.0f, all.getWidth() - w - 2.0f), box.getX()));
            g.setColour (Colours::header);
            g.fillRoundedRectangle (box, 4.0f);
            g.setColour (Colours::gold.withAlpha (0.7f));
            g.drawRoundedRectangle (box, 4.0f, 1.0f);
            g.setColour (Colours::text);
            g.drawText (text, box.toNearestInt(), juce::Justification::centred);
        }
    }

    //==============================================================================
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = shown >= 0 ? hit (e.position) : none;
        if (h != hover) { hover = h; repaint(); }
        setMouseCursor (h == none ? juce::MouseCursor::NormalCursor
                        : h >= attackLine || h == holdPoint ? juce::MouseCursor::UpDownResizeCursor
                        : h == decayPoint ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::LeftRightResizeCursor);
    }

    void mouseExit (const juce::MouseEvent&) override { if (hover != none && dragged == none) { hover = none; repaint(); } }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (shown < 0) return;
        const int h = hit (e.position);
        if (h == none) return;
        if (e.mods.isPopupMenu())
        {
            if (auto* p = mainParameter ((Handle) h)) showParameterMenu (*this, *p);
            return;
        }
        dragged = h;
        for (size_t i = 0; i < par.size(); ++i) startNorm[i] = par[i]->getValue();
        for (auto* p : touched ((Handle) h)) p->beginChangeGesture();
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged == none) return;
        const auto L = layout();
        const float dx = (float) e.getDistanceFromDragStartX(), dy = (float) e.getDistanceFromDragStartY();
        const float fine = e.mods.isShiftDown() ? 0.25f : 1.0f;
        const float travel = juce::jmax (20.0f, L.segment - kMinSegment);
        const auto levelAtMouse = [&]
        {
            const float v = juce::jlimit (0.0f, 1.0f, (L.plot.getBottom() - e.position.y) / L.plot.getHeight());
            if (! vowelView) return v;
            const float amt = real (amount), base = real (morph);
            return std::abs (amt) < 0.05f ? par[2]->getValue() : juce::jlimit (0.0f, 1.0f, (v - base) / amt);
        };

        switch (dragged)
        {
            case attackPoint:   setNormalised (par[0], startNorm[0] + fine * dx / travel); break;
            case decayPoint:    setNormalised (par[1], startNorm[1] + fine * dx / travel);
                                setNormalised (par[2], par[2]->convertTo0to1 (levelAtMouse())); break;
            case holdPoint:     setNormalised (par[2], par[2]->convertTo0to1 (levelAtMouse())); break;
            case releasePoint:  setNormalised (par[3], startNorm[3] + fine * dx / travel); break;
            case attackLine:    setNormalised (par[4], startNorm[4] - fine * dy / 180.0f); break;   // up: earlier
            case decayLine:     setNormalised (par[5], startNorm[5] + fine * dy / 180.0f); break;   // down: earlier
            case releaseLine:   setNormalised (par[6], startNorm[6] + fine * dy / 180.0f); break;
            default: break;
        }
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { endDrag(); }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (shown < 0 || e.mods.isPopupMenu()) return;
        const int h = hit (e.position);
        for (auto* p : touched ((Handle) h))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
        repaint();
    }

private:
    enum Handle { none, attackPoint, decayPoint, holdPoint, releasePoint, attackLine, decayLine, releaseLine };
    static constexpr float kMinSegment = 18.0f;

    struct Layout
    {
        juce::Rectangle<float> plot;
        float x0, xA, xD, xH, xR, segment, sustain, cA, cD, cR;
    };

    Layout layout() const
    {
        Layout L {};
        L.plot = getLocalBounds().toFloat().reduced (12.0f, 0.0f).withTrimmedTop (14.0f).withTrimmedBottom (20.0f);
        const float hold = L.plot.getWidth() * 0.13f;
        L.segment = (L.plot.getWidth() - hold) / 3.0f;
        const auto width = [&] (const juce::RangedAudioParameter* p) { return kMinSegment + (L.segment - kMinSegment) * p->getValue(); };
        L.x0 = L.plot.getX();
        L.xA = L.x0 + width (par[0]);
        L.xD = L.xA + width (par[1]);
        L.xH = L.xD + hold;
        L.xR = L.xH + width (par[3]);
        L.sustain = juce::jlimit (0.0f, 1.0f, real (par[2]));
        L.cA = real (par[4]);
        L.cD = real (par[5]);
        L.cR = real (par[6]);
        return L;
    }

    /** Height of an envelope level. In the vowel view the level is shown as the vowel it gives. */
    float yOf (juce::Rectangle<float> plot, float level) const
    {
        const float v = vowelView ? juce::jlimit (0.0f, 1.0f, real (morph) + real (amount) * level) : level;
        return plot.getBottom() - v * plot.getHeight();
    }

    juce::Point<float> handlePosition (const Layout& L, Handle h) const
    {
        const auto& p = L.plot;
        switch (h)
        {
            case attackPoint:  return { L.xA, yOf (p, 1.0f) };
            case decayPoint:   return { L.xD, yOf (p, L.sustain) };
            case holdPoint:    return { L.xH, yOf (p, L.sustain) };
            case releasePoint: return { L.xR, yOf (p, 0.0f) };
            case attackLine:   return { (L.x0 + L.xA) * 0.5f, yOf (p, AdsrEnvelope::attackShape (0.5f, L.cA)) };
            case decayLine:    return { (L.xA + L.xD) * 0.5f, yOf (p, L.sustain + (1.0f - L.sustain) * AdsrEnvelope::fallShape (0.5f, AdsrEnvelope::kDecaySharpness, L.cD)) };
            case releaseLine:  return { (L.xH + L.xR) * 0.5f, yOf (p, L.sustain * AdsrEnvelope::fallShape (0.5f, AdsrEnvelope::kReleaseSharpness, L.cR)) };
            case none: break;
        }
        return {};
    }

    int hit (juce::Point<float> at) const
    {
        const auto L = layout();
        int best = none;
        float bestDistance = 13.0f;
        for (int h = attackPoint; h <= releaseLine; ++h)
        {
            const float d = handlePosition (L, (Handle) h).getDistanceFrom (at) + (h >= attackLine ? 2.0f : 0.0f);   // points win a tie
            if (d < bestDistance) { bestDistance = d; best = h; }
        }
        if (best != none) return best;
        if (! L.plot.expanded (0.0f, 6.0f).contains (at)) return none;
        if (at.x < L.xA) return attackLine;                 // anywhere on a segment bends it
        if (at.x < L.xD) return decayLine;
        if (at.x < L.xH) return holdPoint;
        if (at.x < L.xR + 6.0f) return releaseLine;
        return none;
    }

    juce::RangedAudioParameter* mainParameter (Handle h) const
    {
        switch (h)
        {
            case attackPoint:  return par[0];
            case decayPoint:   return par[1];
            case holdPoint:    return par[2];
            case releasePoint: return par[3];
            case attackLine:   return par[4];
            case decayLine:    return par[5];
            case releaseLine:  return par[6];
            case none: break;
        }
        return nullptr;
    }

    std::vector<juce::RangedAudioParameter*> touched (Handle h) const
    {
        if (h == none) return {};
        if (h == decayPoint) return { par[1], par[2] };
        return { mainParameter (h) };
    }

    juce::String describe (Handle h) const
    {
        const auto bend = [this] (int segment) { return juce::String (kSegmentNames[segment]) + " bend " + par[(size_t) (4 + segment)]->getCurrentValueAsText(); };
        switch (h)
        {
            case attackPoint:  return "Attack " + par[0]->getCurrentValueAsText();
            case decayPoint:   return "Decay " + par[1]->getCurrentValueAsText() + "   Sustain " + par[2]->getCurrentValueAsText();
            case holdPoint:    return "Sustain " + par[2]->getCurrentValueAsText();
            case releasePoint: return "Release " + par[3]->getCurrentValueAsText();
            case attackLine:   return bend (0);
            case decayLine:    return bend (1);
            case releaseLine:  return bend (2);
            case none: break;
        }
        return {};
    }

    std::optional<juce::Point<float>> playhead (const Layout& L) const
    {
        using Stage = AdsrEnvelope::Stage;
        const auto stage = (Stage) headStage;
        const float level = juce::jlimit (0.0f, 1.0f, headLevel);
        float x = 0.0f;
        switch (stage)
        {
            case Stage::attack:  x = L.x0 + (L.xA - L.x0) * AdsrEnvelope::attackPosition (level, L.cA); break;
            case Stage::decay:   x = L.xA + (L.xD - L.xA) * (L.sustain < 0.999f ? AdsrEnvelope::fallPosition ((level - L.sustain) / (1.0f - L.sustain), AdsrEnvelope::kDecaySharpness, L.cD) : 1.0f); break;
            case Stage::sustain: x = (L.xD + L.xH) * 0.5f; break;
            case Stage::release: x = L.xH + (L.xR - L.xH) * AdsrEnvelope::fallPosition (headReleaseStart > 1.0e-6f ? level / headReleaseStart : 0.0f, AdsrEnvelope::kReleaseSharpness, L.cR); break;
            case Stage::idle:
            case Stage::fastKill: return {};
        }
        return juce::Point<float> (x, yOf (L.plot, level));
    }

    void endDrag()
    {
        if (dragged != none)
            for (auto* p : touched ((Handle) dragged)) p->endChangeGesture();
        dragged = none;
        repaint();
    }

    JousimiesProcessor& processor;
    APVTS& state;
    std::array<juce::RangedAudioParameter*, 7> par {};   // A D S R, bend A, bend D, bend R
    std::array<float, 7> startNorm {};
    juce::RangedAudioParameter *vowelA = nullptr, *vowelB = nullptr, *morph = nullptr, *amount = nullptr;
    int shown = -2, hover = none, dragged = none, headStage = 0;
    bool vowelView = false;
    float lastSum = -1.0f, headLevel = 0.0f, headReleaseStart = 0.0f;
};

//==============================================================================
EnvelopeEditor::EnvelopeEditor (JousimiesProcessor& p) : processor (p), state (p.getState())
{
    const char* const names[] = { "AMP", "FILTER", "VOWEL", "MOD" };
    const char* const tips[] = { "The volume envelope: how a note fades in, settles and dies away",
                                 "The filter envelope: how the brightness of a note moves (Env Amt sets how far)",
                                 "The vowel envelope: how the choir's vowel moves from A towards B over a note",
                                 "The mod envelope: free to route in the Mod Matrix (source Mod Env)" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = tabs[(size_t) i];
        b.setButtonText (names[i]);
        b.setTooltip (tips[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (0xE2F0);
        b.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 3 ? juce::Button::ConnectedOnRight : 0));
        b.onClick = [this, i] { if (tabs[(size_t) i].getToggleState()) setTab (i); };
        addAndMakeVisible (b);
    }

    graph = std::make_unique<Graph> (processor);
    addAndMakeVisible (*graph);

    const char* const adsr[] = { "Attack", "Decay", "Sustain", "Release" };
    const char* const bend[] = { "Bend A", "Bend D", "Bend R" };
    for (int e = 0; e < 3; ++e)
    {
        for (int i = 0; i < 4; ++i)
            fields[(size_t) e][(size_t) i] = std::make_unique<NumberField> (state, kEnvIds[e][i], adsr[i]);
        for (int i = 0; i < 3; ++i)
            fields[(size_t) e][(size_t) (4 + i)] = std::make_unique<NumberField> (state, ParamIDs::envCurve (e, i), bend[i]);
        for (auto& f : fields[(size_t) e]) addChildComponent (*f);
    }
    filterAmount = std::make_unique<NumberField> (state, ParamIDs::filterEnvAmt, "Env Amt");
    velocity     = std::make_unique<NumberField> (state, ParamIDs::velSens, "Velocity");
    vowelAmount  = std::make_unique<NumberField> (state, ParamIDs::vowelEnvAmt, "Amount");
    vowelMorph   = std::make_unique<NumberField> (state, ParamIDs::vowelMorph, "Starts at");
    vowelSource  = std::make_unique<ChoiceBox> (state, ParamIDs::vowelEnvSrc, "Vowel follows");
    vowelSource->setTooltip ("Which envelope moves the vowel. The picture above edits that envelope, so the filter or the volume changes with it");
    for (auto* c : std::initializer_list<juce::Component*> { filterAmount.get(), velocity.get(), vowelAmount.get(), vowelMorph.get(), vowelSource.get() })
        addChildComponent (*c);

    hint.setJustificationType (juce::Justification::centredLeft);
    hint.setColour (juce::Label::textColourId, Colours::dimText);
    hint.setFont (Fonts::text (12.0f));
    hint.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (hint);

    tabs[0].setToggleState (true, juce::dontSendNotification);
    setTab (0);
    startTimerHz (30);   // cheap: it only repaints when a value or the playhead has moved
}

EnvelopeEditor::~EnvelopeEditor() { stopTimer(); }

int EnvelopeEditor::shownEnvelope() const
{
    if (tab == 0) return 0;
    if (tab == 1) return 1;
    if (tab == 3) return 2;
    const int source = juce::roundToInt (state.getRawParameterValue (ParamIDs::vowelEnvSrc)->load());   // 0 off, 1 filter, 2 volume, 3 mod
    return source == 1 ? 1 : source == 2 ? 0 : source == 3 ? 2 : -1;
}

void EnvelopeEditor::setTab (int t)
{
    tab = juce::jlimit (0, 3, t);
    tabs[(size_t) tab].setToggleState (true, juce::dontSendNotification);
    const int env = shownEnvelope();
    graph->show (env, tab == 2);

    for (int e = 0; e < 3; ++e)
        for (auto& f : fields[(size_t) e]) f->setVisible (e == env);
    filterAmount->setVisible (tab == 1);
    velocity->setVisible (tab == 0);
    vowelAmount->setVisible (tab == 2);
    vowelMorph->setVisible (tab == 2);
    vowelSource->setVisible (tab == 2);

    const char* const sharing[] = { "This is the volume envelope: the volume changes with it.", "This is the filter envelope: the filter changes with it.",
                                    "This is the mod envelope." };
    hint.setText (tab == 2 ? (env >= 0 ? juce::String (sharing[env]) : juce::String())
                  : tab == 3 ? "Route it in the Mod Matrix: source Mod Env."
                  : "Drag points and lines. Double-click sets one back.", juce::dontSendNotification);
    resized();
}

void EnvelopeEditor::resized()
{
    auto r = getLocalBounds();
    auto tabRow = r.removeFromTop (24);
    const int tw = tabRow.getWidth() / 4;
    for (int i = 0; i < 4; ++i)
        tabs[(size_t) i].setBounds (i < 3 ? tabRow.removeFromLeft (tw) : tabRow);
    r.removeFromTop (6);

    hint.setBounds (r.removeFromBottom (18));
    const int env = shownEnvelope();
    const int rowH = 40, w = r.getWidth() / 4;

    if (tab == 2)   // Vowel: what it follows, how far, from where
    {
        auto row = r.removeFromBottom (rowH);
        vowelSource->setBounds (row.removeFromLeft (w * 2).reduced (3, 0));
        vowelAmount->setBounds (row.removeFromLeft (w).reduced (3, 0));
        vowelMorph->setBounds (row.reduced (3, 0));
        r.removeFromBottom (4);
    }
    if (env >= 0)
    {
        auto bends = r.removeFromBottom (rowH);
        r.removeFromBottom (4);
        auto times = r.removeFromBottom (rowH);
        r.removeFromBottom (6);
        auto& f = fields[(size_t) env];
        for (int i = 0; i < 4; ++i) f[(size_t) i]->setBounds (times.removeFromLeft (w).reduced (3, 0));
        for (int i = 0; i < 3; ++i) f[(size_t) (4 + i)]->setBounds (bends.removeFromLeft (w).reduced (3, 0));
        if (tab == 0) velocity->setBounds (bends.reduced (3, 0));
        if (tab == 1) filterAmount->setBounds (bends.reduced (3, 0));
    }
    graph->setBounds (r);
}

void EnvelopeEditor::timerCallback()
{
    if (tab == 2)   // the vowel may follow another envelope now
    {
        const int env = shownEnvelope();
        bool shownNow = false;
        for (int e = 0; e < 3; ++e) shownNow = shownNow || (fields[(size_t) e][0]->isVisible() && e == env);
        if (! shownNow && env >= 0) setTab (2);
        if (env < 0 && (fields[0][0]->isVisible() || fields[1][0]->isVisible() || fields[2][0]->isVisible())) setTab (2);
    }
    graph->tick();
}

//==============================================================================
/** What the Strings controls do to the tone: the body's curve from 50 Hz to 12 kHz. */
class StringsPanel::Picture : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Picture (APVTS& s) : state (s)
    {
        setTooltip ("The instrument's body as Body, Size and Brightness shape it: the humps are its resonances, and the left edge is its lowest note");
        for (auto* id : { ParamIDs::strBody, ParamIDs::strSize, ParamIDs::strBright, ParamIDs::strSection, ParamIDs::strBow, ParamIDs::strVibrato })
            watched.push_back (state.getParameter (id));
    }

    /** False: the Acoustic engine plays in place of the string machine, and nothing of this is heard. */
    void setHeard (bool shouldBeHeard) { if (shouldBeHeard != heard) { heard = shouldBeHeard; repaint(); } }

    void tick()
    {
        float sum = 0.0f;
        for (auto* p : watched) sum = sum * 1.618f + p->getValue();
        if (std::abs (sum - lastSum) > 1.0e-7f) { lastSum = sum; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat();
        g.setColour (Colours::background);
        g.fillRoundedRectangle (all, 4.0f);
        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (all.reduced (0.5f), 4.0f, 1.0f);

        const auto plot = all.reduced (8.0f, 6.0f).withTrimmedBottom (12.0f);
        const float lo = 50.0f, hi = 12000.0f, range = 12.0f;   // +/- dB
        const auto xOf = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / lo) / std::log (hi / lo); };
        const auto yOf = [&] (float db) { return plot.getCentreY() - juce::jlimit (-range, range, db) / range * plot.getHeight() * 0.5f; };

        g.setFont (Fonts::text (10.0f));
        for (float hz : { 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            g.setColour (Colours::panelEdge.withAlpha (0.5f));
            g.drawVerticalLine (juce::roundToInt (xOf (hz)), plot.getY(), plot.getBottom());
            g.setColour (Colours::dimText.withAlpha (0.8f));
            g.drawText (hz < 1000.0f ? juce::String ((int) hz) : juce::String ((int) (hz / 1000.0f)) + "k",
                        juce::Rectangle<float> (xOf (hz) - 16.0f, plot.getBottom() + 1.0f, 32.0f, 11.0f).toNearestInt(), juce::Justification::centred);
        }
        g.setColour (Colours::panelEdge);
        g.drawHorizontalLine (juce::roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());

        dsp::StringBodyParams p;
        p.body       = state.getRawParameterValue (ParamIDs::strBody)->load();
        p.size       = state.getRawParameterValue (ParamIDs::strSize)->load();
        p.brightness = state.getRawParameterValue (ParamIDs::strBright)->load();

        juce::Path curve;
        const int steps = (int) plot.getWidth() / 2;
        for (int i = 0; i <= steps; ++i)
        {
            const float hz = lo * std::pow (hi / lo, (float) i / (float) steps);
            const float y = yOf (dsp::StringBody::responseDb (p, hz));
            if (i == 0) curve.startNewSubPath (plot.getX(), y); else curve.lineTo (xOf (hz), y);
        }
        const auto colour = heard ? Colours::gold : Colours::dimText;
        juce::Path fill (curve);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.25f), 0.0f, plot.getY(), colour.withAlpha (0.02f), 0.0f, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // The players: one mark per voice of the Section, spread as far as they are out of tune
        const float section = state.getRawParameterValue (ParamIDs::strSection)->load();
        const int players = section < 0.08f ? 1 : section <= 0.5f ? 2 : 4;
        g.setFont (captionFont (10.0f, true));
        g.setColour (Colours::text.withAlpha (0.85f));
        g.drawText (juce::String (players) + (players == 1 ? " PLAYER" : " PLAYERS"), plot.withHeight (12.0f).toNearestInt(), juce::Justification::topRight);
        if (! heard)
            g.drawText ("ACOUSTIC PLAYS (MACHINE AT 0 %)", plot.withHeight (12.0f).toNearestInt(), juce::Justification::topLeft);
    }

private:
    APVTS& state;
    std::vector<juce::RangedAudioParameter*> watched;
    float lastSum = -1.0f;
    bool heard = true;
};

/** The vowel as the Voices engine's throats shape it: the formants from 100 Hz to 6 kHz. */
class StringsPanel::VoicePicture : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit VoicePicture (APVTS& s) : state (s)
    {
        setTooltip ("The singers' throats: the humps are the formants of the vowel (Vowel A, Vowel B and Vowel Morph in the Choir panel), and Size moves them all");
        for (auto* id : { ParamIDs::vowelA, ParamIDs::vowelB, ParamIDs::vowelMorph, ParamIDs::voiceSize, ParamIDs::voiceSingers, ParamIDs::choirEngine, ParamIDs::voiceConsonant, ParamIDs::voiceGender, ParamIDs::voiceMouth, ParamIDs::voiceQuality })
            watched.push_back (state.getParameter (id));
    }

    void tick()
    {
        float sum = 0.0f;
        for (auto* p : watched) sum = sum * 1.618f + p->getValue();
        if (std::abs (sum - lastSum) > 1.0e-7f) { lastSum = sum; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat();
        g.setColour (Colours::background);
        g.fillRoundedRectangle (all, 4.0f);
        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (all.reduced (0.5f), 4.0f, 1.0f);

        const auto plot = all.reduced (8.0f, 6.0f).withTrimmedBottom (12.0f);
        const float lo = 100.0f, hi = 6000.0f, top = 24.0f, bottom = -48.0f;   // dB
        const auto xOf = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / lo) / std::log (hi / lo); };
        const auto yOf = [&] (float db) { return plot.getY() + (top - juce::jlimit (bottom, top, db)) / (top - bottom) * plot.getHeight(); };

        g.setFont (Fonts::text (10.0f));
        for (float hz : { 200.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f })
        {
            g.setColour (Colours::panelEdge.withAlpha (0.5f));
            g.drawVerticalLine (juce::roundToInt (xOf (hz)), plot.getY(), plot.getBottom());
            g.setColour (Colours::dimText.withAlpha (0.8f));
            g.drawText (hz < 1000.0f ? juce::String ((int) hz) : juce::String ((int) (hz / 1000.0f)) + "k",
                        juce::Rectangle<float> (xOf (hz) - 16.0f, plot.getBottom() + 1.0f, 32.0f, 11.0f).toNearestInt(), juce::Justification::centred);
        }

        const auto choice = [&] (const char* id) { return juce::roundToInt (state.getRawParameterValue (id)->load()); };
        const auto a = (dsp::Vowel) choice (ParamIDs::vowelA), b = (dsp::Vowel) choice (ParamIDs::vowelB);
        const float morph = state.getRawParameterValue (ParamIDs::vowelMorph)->load();
        const float size  = state.getRawParameterValue (ParamIDs::voiceSize)->load();
        const bool  on    = choice (ParamIDs::choirEngine) == 1;
        const auto colour = on ? Colours::gold : Colours::dimText;

        juce::Path curve;
        const int steps = (int) plot.getWidth() / 2;
        for (int i = 0; i <= steps; ++i)
        {
            const float hz = lo * std::pow (hi / lo, (float) i / (float) steps);
            const int who = choice (ParamIDs::voiceGender);   // 1 male, 2 female; by key and mixed: in between
            const float womanly = who == 1 ? 0.0f : who == 2 ? 1.0f : 0.5f;
            const float y = yOf (dsp::throatResponseDb (a, b, morph, womanly + 0.5f * size, std::exp2 (size * 0.2f + (womanly - 0.5f) * 0.16f), hz));
            if (i == 0) curve.startNewSubPath (plot.getX(), y); else curve.lineTo (xOf (hz), y);
        }
        juce::Path fill (curve);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.25f), 0.0f, plot.getY(), colour.withAlpha (0.02f), 0.0f, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const int quality = choice (ParamIDs::voiceQuality), con = choice (ParamIDs::voiceConsonant);
        const int singers = juce::jmin (choice (ParamIDs::voiceSingers), quality <= 0 ? 3 : quality == 1 ? 4 : 6);   // what the quality mode lets through
        juce::String word = con > 0 ? juce::String (dsp::kConsonantNames[juce::jlimit (0, dsp::kNumConsonants - 1, con)]).toUpperCase() + " + " : juce::String();
        word << dsp::kVowelNames[juce::jlimit (0, dsp::kNumVowels - 1, (int) a)];
        if (a != b) word << " > " << dsp::kVowelNames[juce::jlimit (0, dsp::kNumVowels - 1, (int) b)];
        g.setFont (captionFont (10.0f, true));
        g.setColour (Colours::text.withAlpha (0.85f));
        g.drawText (word, plot.withHeight (12.0f).toNearestInt(), juce::Justification::topLeft);
        g.drawText (juce::String (singers) + (singers == 1 ? " SINGER A NOTE" : " SINGERS A NOTE"), plot.withHeight (12.0f).toNearestInt(), juce::Justification::topRight);
    }

private:
    APVTS& state;
    std::vector<juce::RangedAudioParameter*> watched;
    float lastSum = -1.0f;
};

StringsPanel::StringsPanel (JousimiesProcessor& p) : state (p.getState())
{
    const char* const tabNames[] = { "STRINGS", "ACOUSTIC", "VOICES" };
    const char* const tabTips[] = { "The string machine: players, bow, body",
                                    "The Acoustic engine: bowed players on wooden instruments, in place of the string machine",
                                    "The Voices engine: singers on every note, in place of the classic choir" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = tabs[(size_t) i];
        b.setButtonText (tabNames[i]);
        b.setTooltip (tabTips[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (0xE2F1);
        b.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 2 ? juce::Button::ConnectedOnRight : 0));
        b.onClick = [this, i] { if (tabs[(size_t) i].getToggleState()) showSide (i); };
        addAndMakeVisible (b);
    }

    picture = std::make_unique<Picture> (state);
    addAndMakeVisible (*picture);

    const std::tuple<const char*, const char*, const char*> controls[] = {
        { ParamIDs::strSection, "Section",    "How many players share a note: one instrument, a desk of two, or a full section of four that never quite agree" },
        { ParamIDs::strBow,     "Bow",        "How hard the bow bites: rosin noise on the string, and a start that is a little flat, bright and rough before it settles" },
        { ParamIDs::strBody,    "Body",       "How much of the wooden body is heard. At zero it is the bare string machine; turned up, every note lights up a different part of the box and the low end clears" },
        { ParamIDs::strBright,  "Brightness", "Where the bow sits: over the fingerboard (soft and flutey) to near the bridge (thin and bright)" },
        { ParamIDs::strSize,    "Size",       "The size of the instruments: violins, violas, cellos, basses. It moves the body's resonances and its lowest note" },
        { ParamIDs::strVibrato, "Vibrato",    "Vibrato that every player starts a moment after the note, each at their own speed and depth (the speed is Vib Rate)" } };
    for (auto& [id, name, tip] : controls)
    {
        knobs.push_back (std::make_unique<Knob> (state, id, name, true));
        knobs.back()->setTooltip (tip);
        addAndMakeVisible (*knobs.back());
    }

    // ---- Acoustic ------------------------------------------------------------------
    acousticView = std::make_unique<AcousticView> (p);
    addChildComponent (*acousticView);

    // ---- Voices --------------------------------------------------------------------
    engineButton.setTooltip ("Voices engine on: every note is sung by its own singers, and the XY pad goes from strings (bottom) to voices (top). Off: the classic string-machine choir");
    engineButton.onClick = [this]
    {
        auto set = [this] (const char* id, float value01)
        {
            if (auto* prm = state.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (value01); prm->endChangeGesture(); }
        };
        const bool turnOn = state.getRawParameterValue (ParamIDs::choirEngine)->load() < 0.5f;
        // From a sound without a choir, the voices take over from the strings: the pad goes to the top.
        if (turnOn && state.getRawParameterValue (ParamIDs::choirOn)->load() < 0.5f) set (ParamIDs::xyY, 1.0f);
        set (ParamIDs::choirEngine, turnOn ? 1.0f : 0.0f);
    };
    addChildComponent (engineButton);
    consonant = std::make_unique<ChoiceBox> (state, ParamIDs::voiceConsonant, "Starts with");
    consonant->setTooltip ("A consonant at the start of every note: D and a short O make \"Doh\", H and E to I \"Hey\". Strength sets how hard it is spoken");
    addChildComponent (*consonant);
    gender = std::make_unique<ChoiceBox> (state, ParamIDs::voiceGender, "Voices");
    gender->setTooltip ("Who sings: men, women, both on every note (Mixed), or By key: men at the bottom of the keyboard and women higher up");
    addChildComponent (*gender);
    quality = std::make_unique<ChoiceBox> (state, ParamIDs::voiceQuality, "Quality");
    quality->setTooltip ("How much of the computer the voices may use: Eco has up to three singers a note and no air grains, Normal up to four, High up to six and denser air");
    addChildComponent (*quality);
    voicePicture = std::make_unique<VoicePicture> (state);
    addChildComponent (*voicePicture);

    const std::tuple<const char*, const char*, const char*> voiceControls[] = {
        { ParamIDs::voiceSingers, "Singers",  "How many singers share a note, from a solo voice to six. Each has their own tuning, vibrato and timing" },
        { ParamIDs::voiceEffort,  "Effort",   "How hard they sing: from a breathy whisper to a pressed, bright shout. Playing harder adds effort too" },
        { ParamIDs::voiceBreath,  "Breath",   "Air in the voice, and a little more of it at the start of every note" },
        { ParamIDs::voiceHuman,   "Human",    "How loose the group is: tuning between the singers, who comes in early or late, and the scoop up into a note" },
        { ParamIDs::voiceVibVar,  "Vib Vary", "How unlike each other the singers' vibratos are: speed, depth and the moment each sets in. At zero they all share one vibrato" },
        { ParamIDs::voiceSize,    "Size",     "The size of the singers' throats: large and dark, men, mixed, women, children. The voices also change by themselves along the keyboard" },
        { ParamIDs::voiceMouth,   "Mouth",    "How far the mouths are open: nearly closed and covered, natural, or wide open, louder and clearer. Every note also opens and closes the mouth a little by itself" },
        { ParamIDs::voiceConStrength, "Strength", "How hard the consonant chosen under \"Starts with\" is spoken" } };
    for (auto& [id, name, tip] : voiceControls)
    {
        voiceKnobs.push_back (std::make_unique<Knob> (state, id, name, true));
        voiceKnobs.back()->setTooltip (tip);
        addChildComponent (*voiceKnobs.back());
    }

    tabs[0].setToggleState (true, juce::dontSendNotification);
    timerCallback();
    startTimerHz (20);
}

StringsPanel::~StringsPanel() { stopTimer(); }

void StringsPanel::showSide (int side)
{
    shown = side;
    tabs[(size_t) side].setToggleState (true, juce::dontSendNotification);
    picture->setVisible (side == strings);
    for (auto& k : knobs) k->setVisible (side == strings);
    acousticView->setVisible (side == acoustic);
    engineButton.setVisible (side == voices);
    consonant->setVisible (side == voices);
    gender->setVisible (side == voices);
    quality->setVisible (side == voices);
    voicePicture->setVisible (side == voices);
    for (auto& k : voiceKnobs) k->setVisible (side == voices);
}

int StringsPanel::sideThatPlays() const
{
    const bool players = state.getRawParameterValue (ParamIDs::stringEngine)->load() > 0.5f;
    const bool singers = state.getRawParameterValue (ParamIDs::choirEngine)->load() > 0.5f;
    if (players && singers) return state.getRawParameterValue (ParamIDs::xyY)->load() < 0.5f ? acoustic : voices;
    return players ? acoustic : singers ? voices : strings;
}

void StringsPanel::resized()
{
    auto r = getLocalBounds();
    {
        auto row = r.removeFromTop (22);
        tabs[0].setBounds (row.removeFromLeft (row.getWidth() / 3));
        tabs[1].setBounds (row.removeFromLeft (row.getWidth() / 2));
        tabs[2].setBounds (row);
        r.removeFromTop (6);
    }
    acousticView->setBounds (r);
    auto knobArea = r.removeFromBottom (2 * 104);
    r.removeFromBottom (6);

    picture->setBounds (r);
    {
        auto v = r;
        auto row = v.removeFromTop (38);
        consonant->setBounds (row.removeFromRight (84));
        row.removeFromRight (4);
        gender->setBounds (row.removeFromRight (84));
        row.removeFromRight (4);
        quality->setBounds (row.removeFromRight (84));
        row.removeFromRight (4);
        engineButton.setBounds (row.withSizeKeepingCentre (row.getWidth(), 26));
        v.removeFromTop (6);
        voicePicture->setBounds (v);
    }

    const int rowH = knobArea.getHeight() / 2, w = knobArea.getWidth() / 3;
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const juce::Rectangle<int> cell (knobArea.getX() + (int) (i % 3) * w, knobArea.getY() + (int) (i / 3) * rowH, w, rowH);
        knobs[i]->setBounds (cell);
    }
    const int vw = knobArea.getWidth() / 4;   // eight Voices controls: two rows of four
    for (size_t i = 0; i < voiceKnobs.size(); ++i)
        voiceKnobs[i]->setBounds (knobArea.getX() + (int) (i % 4) * vw, knobArea.getY() + (int) (i / 4) * rowH, vw, rowH);
}

void StringsPanel::timerCallback()
{
    const int choir = juce::roundToInt (state.getRawParameterValue (ParamIDs::choirEngine)->load());
    const int bowed = juce::roundToInt (state.getRawParameterValue (ParamIDs::stringEngine)->load());
    if (choir != lastChoir || bowed != lastStrings)   // a preset, the host or a button changed an engine: show the side that plays
    {
        // (whoever has just switched an engine on in front of them stays where they are)
        const bool stay = (shown == acoustic && bowed == 1 && lastStrings == 0) || (shown == voices && choir == 1 && lastChoir == 0);
        lastChoir = choir;
        lastStrings = bowed;
        engineButton.setButtonText (choir == 1 ? "ENGINE: ON" : "ENGINE: OFF");
        engineButton.setToggleState (choir == 1, juce::dontSendNotification);
        if (! stay) showSide (sideThatPlays());
    }
    // The string machine is silent under the players unless Machine brings it back (the classic choir sings with its saws).
    const bool heard = bowed == 0 || state.getRawParameterValue (ParamIDs::acMachine)->load() > 0.005f
                       || (choir == 0 && state.getRawParameterValue (ParamIDs::choirOn)->load() > 0.5f);
    if (heard != machineHeard)
    {
        machineHeard = heard;
        picture->setHeard (heard);
        for (auto& k : knobs) k->setAlpha (heard ? 1.0f : 0.4f);
    }
    picture->tick();
    acousticView->tick();
    voicePicture->tick();
}

} // namespace jousimies
