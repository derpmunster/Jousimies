/*
  ==============================================================================
    Jousimies - EnvelopeEditor.cpp
  ==============================================================================
*/
#include "EnvelopeEditor.h"

namespace jousimies
{

using dsp::AdsrEnvelope;

namespace
{
    const char* const kEnvIds[3][4] = { { ParamIDs::ampAttack, ParamIDs::ampDecay, ParamIDs::ampSustain, ParamIDs::ampRelease },
                                        { ParamIDs::fAttack,   ParamIDs::fDecay,   ParamIDs::fSustain,   ParamIDs::fRelease },
                                        { ParamIDs::modEnvA,   ParamIDs::modEnvD,  ParamIDs::modEnvS,    ParamIDs::modEnvR } };
    const char* const kParts[4] = { "Attack", "Decay", "Sustain", "Release" };

    void setNormalised (juce::RangedAudioParameter* p, float norm)
    {
        if (p != nullptr && std::isfinite (norm)) p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm));
    }
    float real (const juce::RangedAudioParameter* p) { return p != nullptr ? p->convertFrom0to1 (p->getValue()) : 0.0f; }
}

//==============================================================================
class EnvelopeEditor::Graph : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Graph (JousimiesProcessor& p) : processor (p), state (p.getState())
    {
        setTitle ("Envelope");
        setTooltip ("Drag a point to set a time or the sustain level, drag a line up or down to change its curve. Double-click sets it back");
        vowelA = state.getParameter (ParamIDs::vowelA);
        vowelB = state.getParameter (ParamIDs::vowelB);
        morph  = state.getParameter (ParamIDs::vowelMorph);
        amount = state.getParameter (ParamIDs::vowelEnvAmt);
    }

    /** envelope: 0 amp, 1 filter, 2 mod, -1 nothing to show. asVowel: drawn as the vowel's path. */
    void show (int envelope, bool asVowel)
    {
        if (envelope == shown && asVowel == vowelView) return;
        endDrag();
        shown = envelope;
        vowelView = asVowel;
        for (auto& p : par) p = nullptr;
        if (shown >= 0)
        {
            for (int i = 0; i < 4; ++i) par[(size_t) i] = state.getParameter (kEnvIds[shown][i]);
            for (int i = 0; i < 3; ++i) par[(size_t) (4 + i)] = state.getParameter (ParamIDs::envCurve (shown, i));
        }
        hover = none;
        repaint();
    }

    /** Repaints when a value or the newest note has moved. */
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
        if (! scenic()) g.fillAll (Colours::well);              // (in the Scene its ground is in the picture: it is drawn often)
        const auto small = letters (Size::small);
        if (shown < 0)
        {
            print (g, "The vowel follows no envelope", (float) getWidth() * 0.5f, (float) getHeight() * 0.5f, letters (Size::body), Colours::soft, Align::centre);
            return;
        }

        const auto L = layout();
        const auto plot = L.plot;
        g.setColour (Colours::grid);
        for (int i = 1; i <= 3; ++i) g.fillRect (0.0f, (float) (getHeight() * i / 4), (float) getWidth(), 1.0f);

        // The curve
        juce::Path curve;
        const int steps = 40;
        curve.startNewSubPath (L.x0, yOf (plot, 0.0f));
        const auto part = [&] (float from, float to, const std::function<float (float)>& level)
        {
            for (int i = 1; i <= steps; ++i)
            {
                const float u = (float) i / (float) steps;
                curve.lineTo (from + (to - from) * u, yOf (plot, level (u)));
            }
        };
        part (L.x0, L.xA, [&] (float u) { return AdsrEnvelope::attackShape (u, L.cA); });
        part (L.xA, L.xD, [&] (float u) { return L.sustain + (1.0f - L.sustain) * AdsrEnvelope::fallShape (u, AdsrEnvelope::kDecaySharpness, L.cD); });
        curve.lineTo (L.xH, yOf (plot, L.sustain));
        part (L.xH, L.xR, [&] (float u) { return L.sustain * AdsrEnvelope::fallShape (u, AdsrEnvelope::kReleaseSharpness, L.cR); });

        juce::Path under (curve);
        under.lineTo (L.xR, plot.getBottom());
        under.lineTo (L.x0, plot.getBottom());
        under.closeSubPath();
        g.setColour (Colours::area);
        g.fillPath (under);
        g.setColour (Colours::print);
        g.strokePath (curve, juce::PathStrokeType (2.2f));

        // The names of its parts, each under its own as far as they fit beside each other
        const float middles[] = { (L.x0 + L.xA) * 0.5f, (L.xA + L.xD) * 0.5f, (L.xD + L.xH) * 0.5f, (L.xH + L.xR) * 0.5f };
        float free = L.x0 - 6.0f;
        for (int i = 0; i < 4; ++i)
        {
            const float w = widthOf (kParts[i], small), x = juce::jmax (free, middles[i] - w * 0.5f);
            print (g, kParts[i], x, (float) getHeight() - 7.0f, small, Colours::soft);
            free = x + w + 12.0f;
        }
        if (vowelView)                                         // the vowels the curve runs between
        {
            print (g, vowelB->getCurrentValueAsText(), plot.getRight(), plot.getY() + 12.0f, letters (Size::body, Weight::semibold), Colours::soft, Align::right);
            print (g, vowelA->getCurrentValueAsText(), plot.getRight(), plot.getBottom() - 4.0f, letters (Size::body, Weight::semibold), Colours::soft, Align::right);
        }

        // What can be taken hold of: the points, and the marks of the bends while the mouse is here
        const auto dot = [&] (juce::Point<float> at, float radius, juce::Colour fill, bool ring)
        {
            const auto r = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (at);
            g.setColour (fill);
            g.fillEllipse (r);
            if (ring) { g.setColour (Colours::print); g.drawEllipse (r, 2.2f); }
        };
        if (isMouseOver() || dragged != none)
            for (int h = attackLine; h <= releaseLine; ++h)
                dot (handlePosition (L, (Handle) h), h == hover || h == dragged ? 5.0f : 3.5f, h == dragged ? Colours::gold : Colours::print, false);
        for (int h = attackPoint; h <= releasePoint; ++h)
            dot (handlePosition (L, (Handle) h), 6.0f, h == dragged ? Colours::gold : h == hover ? Colours::print : Colours::well, true);

        if (const auto head = playhead (L)) dot (*head, 5.0f, Colours::gold, false);
    }

    //==============================================================================
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = shown >= 0 ? hit (e.position) : none;
        if (h != hover) { hover = h; showValue(); repaint(); }
        setMouseCursor (h == none ? juce::MouseCursor::NormalCursor
                        : h >= attackLine || h == holdPoint ? juce::MouseCursor::UpDownResizeCursor
                        : h == decayPoint ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::LeftRightResizeCursor);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { if (dragged == none) { hover = none; showValue(); } repaint(); }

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
        showValue();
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
        showValue();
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
        L.plot = getLocalBounds().toFloat().reduced (16.0f, 0.0f).withTrimmedTop (14.0f).withTrimmedBottom (24.0f);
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

    /** The value of the point that is pointed at, or of whatever is held, on a label over it. */
    void showValue()
    {
        const auto h = (Handle) (dragged != none ? dragged : hover <= releasePoint ? hover : none);
        if (h == none) { label.hide(); return; }
        const auto at = handlePosition (layout(), h);
        const auto value = printed (mainParameter (h)->getCurrentValueAsText());
        const juce::String word = h == attackPoint ? "Attack" : h == decayPoint ? "Decay, sustain " + par[2]->getCurrentValueAsText() : h == holdPoint ? "Sustain" : h == releasePoint ? "Release" : "Curve";
        label.show (*this, at.translated (0.0f, at.y < 46.0f ? 32.0f : -32.0f), value, word);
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
        showValue();
        repaint();
    }

    JousimiesProcessor& processor;
    APVTS& state;
    std::array<juce::RangedAudioParameter*, 7> par {};   // A D S R, bend A, bend D, bend R
    std::array<float, 7> startNorm {};
    juce::RangedAudioParameter *vowelA = nullptr, *vowelB = nullptr, *morph = nullptr, *amount = nullptr;
    ValueLabel label;
    int shown = -2, hover = none, dragged = none, headStage = 0;
    bool vowelView = false;
    float lastSum = -1.0f, headLevel = 0.0f, headReleaseStart = 0.0f;
};

//==============================================================================
EnvelopeEditor::EnvelopeEditor (JousimiesProcessor& p) : state (p.getState())
{
    const std::pair<const char*, const char*> words[] = {
        { "Volume",     "How a note fades in, settles and dies away" },
        { "Filter",     "How the brightness of a note moves. Amount says how far" },
        { "Vowel",      "How the vowel of the voices moves from A toward B over a note" },
        { "Modulation", "An envelope for anything: it is the source Mod envelope in the Modulation table" },
        { "Hits",       "One key as a hit: a chord on it, an end by itself, and the hall behind it" } };
    for (int i = 0; i < 5; ++i)
    {
        auto& b = add<WordButton> ({ 840, 280 + 31 * i, 112, 28 }, words[i].first, WordButton::Kind::page);
        b.setAlign (Align::left);
        b.setTooltip (words[i].second);
        b.setRadioGroupId (0xE2F0);
        b.onClick = [this, i] { if (tabs[(size_t) i]->getToggleState()) showTab (i); };
        tabs[(size_t) i] = &b;
    }
    graph = &add<Graph> ({ 968, 280, 472, 200 }, p);

    // The table: a row for every part of the envelope, its time (or level), and a slider for its curve
    const auto cell = FineSetting::Style::cell;
    const auto time = [] (int row) { return juce::Rectangle<int> (1530, 296 + 30 * row, 76, FineSetting::cellHeight); };
    const auto bend = [] (int row) { return juce::Rectangle<int> (1630, 296 + 30 * row, 170, FineSetting::cellHeight); };
    const char* const tips[] = { "How long the rise takes", "How long the fall to the sustain level takes", "The level while the key is held", "How long the fall after the key takes" };
    for (int e = 0; e < 3; ++e)
    {
        auto& table = add<Page> (kWindow);
        table.word (1606, 291, "Time", Align::right);
        table.word (1630, 291, "Curve");
        for (int i = 0; i < 4; ++i) table.word (1464, 312 + 30 * i, kParts[i]);
        for (int i = 0; i < 4; ++i) table.fine (state, time (i), kEnvIds[e][i], kParts[i], tips[i], cell);
        for (int i = 0; i < 3; ++i) table.fine (state, bend (i < 2 ? i : 3), ParamIDs::envCurve (e, i), juce::String (kParts[i < 2 ? i : 3]) + " curve", "The curve of that part: right of the middle it moves early, left of it late. Double-click sets it back", FineSetting::Style::swing);
        tables[(size_t) e] = &table;
    }
    const char* const fifth[] = { "Velocity", "Amount", "Amount", "", "" };
    for (int i = 0; i < 5; ++i)
    {
        extras[(size_t) i] = &add<Page> (kWindow);
        extras[(size_t) i]->word (1464, 432, fifth[i]);
    }
    extras[vowel]->word (1464, 462, "Starts at");
    extras[volume]->fine (state, time (4), ParamIDs::velSens, "Velocity", "How much softer a note sounds when its key is played softly", cell);
    extras[filter]->fine (state, time (4), ParamIDs::filterEnvAmt, "Amount", "How many octaves the envelope opens the filter", cell);
    extras[vowel]->fine (state, time (4), ParamIDs::vowelEnvAmt, "Amount", "How far the envelope moves the vowel. Below zero it goes from B back toward A", cell);
    extras[vowel]->fine (state, time (5), ParamIDs::vowelMorph, "Starts at", "Where the vowel stands before the envelope moves it", cell);
    extras[vowel]->choice (state, 840, 436, 112, ParamIDs::vowelEnvSrc, "Vowel follows", "Which envelope moves the vowel. The picture edits that envelope, so the filter or the volume changes with it",
                           { "Nothing", "Filter", "Volume", "Modulation" });

    auto& strikes = *extras[hits];
    strikes.choice (state, 984, 288, 240, ParamIDs::hitChord, "One key strikes", "The notes that sound with every key. The bend of the key moves all of them");
    strikes.lamp (state, 984, 352, ParamIDs::hitOneShot, "One shot", "On: the key only strikes. The sound ends by itself, after Attack and Decay of the volume. Off: it lasts as long as the key");
    strikes.fine (state, { 984, 392, 240, FineSetting::rowHeight }, ParamIDs::hitTail, "Tail", "A hall of its own behind the hit: how much of it there is, and how long it rings", FineSetting::Style::row);
    const auto cry = [&strikes, this] (int column, int row, const char* id, const char* name, const char* tip, int half = 0)       // (half: the left or the right half of a row)
    { strikes.fine (state, { (column == 0 ? 1264 : 1544) + (half == 2 ? 128 : 0), 352 + 40 * row, half ? 112 : 240, FineSetting::rowHeight }, id, name, tip, FineSetting::Style::row); };
    strikes.choice (state, 1264, 288, 240, ParamIDs::voiceCry, "Voices that cry out", "Someone who belts, screams, growls, shrieks or gasps on the note of the key, in place of the singers. The lamp of Voices has to be on. Effort, Breath and Size on the Voices page are theirs too");
    strikes.choice (state, 1544, 288, 240, ParamIDs::voiceCrySays, "They cry", "The vowel, and whether an H comes before it");
    cry (0, 0, ParamIDs::voiceCryPeople, "People", "How many cry out on every note, from one to a crowd of 24");
    cry (0, 1, ParamIDs::voiceCryWomen,  "Women",  "How many of them are women. In the middle it is half of them");
    cry (0, 2, ParamIDs::voiceCrySinger, "Singer", "Who it is. Every number is another person with a throat of their own");
    cry (1, 0, ParamIDs::voiceCryGrit,   "Grit",   "How torn the voice is. A belt becomes a scream, step by step", 1);
    cry (1, 0, ParamIDs::voiceCryFierce, "Fierce", "How angry it is: the same voice with more edge, harder from its first moment. What tears it is Grit", 2);
    cry (1, 1, ParamIDs::voiceCryScoop,  "Scoop",  "From how far below they slide up into the note", 1);
    cry (1, 1, ParamIDs::voiceCryFall,   "Fall",   "How far the voice falls when the key comes up", 2);
    cry (1, 2, ParamIDs::voiceCrySteady, "Steady", "How still they hold the pitch. The vibrato goes over into the loudness, and several voices come closer together", 1);
    cry (1, 2, ParamIDs::voiceCryDiction, "Diction", "How clearly the word begins: a Y that is spoken, an H with a push of breath behind it, a vowel that breaks out of a shut throat", 2);

    tabs[volume]->setToggleState (true, juce::dontSendNotification);
    showTab (volume);
}

EnvelopeEditor::~EnvelopeEditor() = default;

void EnvelopeEditor::paint (juce::Graphics& g)
{
    // (In the Scene the ground of the envelope's picture is in the room's picture. Hits has three columns there: it goes on under all of them.)
    if (tab == hits && scenic()) { g.setColour (Colours::well); g.fillRect (1440, 280, 360, 200); }
    Page::paint (g);
}

int EnvelopeEditor::shownEnvelope() const
{
    if (tab == volume)     return 0;
    if (tab == filter)     return 1;
    if (tab == modulation) return 2;
    if (tab == hits)       return -1;
    const int source = juce::roundToInt (state.getRawParameterValue (ParamIDs::vowelEnvSrc)->load());   // 0 none, 1 filter, 2 volume, 3 modulation
    return source == 1 ? 1 : source == 2 ? 0 : source == 3 ? 2 : -1;
}

void EnvelopeEditor::showTab (int t)
{
    tab = t;
    lastShown = shownEnvelope();
    graph->show (lastShown, tab == vowel);
    for (int e = 0; e < 3; ++e) tables[(size_t) e]->setVisible (e == lastShown);
    for (int i = 0; i < 5; ++i) extras[(size_t) i]->setVisible (i == tab);
    graph->setVisible (tab != hits);
}

void EnvelopeEditor::tick()
{
    if (tab == vowel && shownEnvelope() != lastShown) showTab (vowel);   // the vowel follows another envelope now
    graph->tick();
}

} // namespace jousimies
