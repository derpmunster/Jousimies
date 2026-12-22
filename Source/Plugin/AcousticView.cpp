/*
  ==============================================================================
    Jousimies - AcousticView.cpp
  ==============================================================================
*/
#include "AcousticView.h"

namespace jousimies
{

namespace
{
    int choiceOf (const APVTS& state, const char* id)  { return juce::roundToInt (state.getRawParameterValue (id)->load()); }
    float valueOf (const APVTS& state, const char* id) { return state.getRawParameterValue (id)->load(); }
}

//==============================================================================
/** Left: the body of the instrument that plays, from 40 Hz to 10 kHz. Right: the bows. Each
    player's bow lies across the string and slides over it as that player bows. (Plucked strings
    have fingers on them instead.) */
class AcousticView::Picture : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Picture (JousimiesProcessor& p) : processor (p), state (p.getState())
    {
        setTooltip ("Left: the wooden body as Size, Mute and Violin shape it; the humps are its resonances. By key it shows the instrument of the last note. "
                    "Right: the players' bows on the string, frog to tip, as they travel, or their fingers when they pluck it");
        for (auto* id : { ParamIDs::stringEngine, ParamIDs::acArticulation, ParamIDs::acInstrument, ParamIDs::acSize, ParamIDs::acMute, ParamIDs::acViolin, ParamIDs::acPlayers, ParamIDs::acQuality })
            watched.push_back (state.getParameter (id));
        for (auto& b : bows) b = 0.5f;
    }

    void tick()
    {
        const auto& view = processor.getEngine().getPlayersView();
        const int sounding = view.players.load (std::memory_order_relaxed);
        if (sounding > 0)
        {
            lastFamily = juce::jlimit (0, dsp::AcousticBus::kFamilies - 1, juce::roundToInt (view.instrument.load (std::memory_order_relaxed)));
            for (size_t i = 0; i < bows.size(); ++i) bows[i] = juce::jlimit (0.0f, 1.0f, view.bow[i].load (std::memory_order_relaxed));
        }
        float sum = (float) (family() + 10 * sounding);
        for (auto* p : watched) sum = sum * 1.618f + p->getValue();
        if (std::abs (sum - lastSum) > 1.0e-6f) { lastSum = sum; playersNow = sounding; repaint(); }
        else if (sounding > 0) repaint (bowArea().getSmallestIntegerContainer());
    }

    void paint (juce::Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat();
        g.setColour (Colours::background);
        g.fillRoundedRectangle (all, 4.0f);
        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (all.reduced (0.5f), 4.0f, 1.0f);

        const bool on = choiceOf (state, ParamIDs::stringEngine) == 1;
        const auto colour = on ? Colours::gold : Colours::dimText;
        paintBody (g, colour);
        paintBows (g, colour, on);
    }

private:
    int family() const                                    // 0 basses .. 3 violins: the one chosen, or by key the last note's
    {
        const int chosen = choiceOf (state, ParamIDs::acInstrument);
        return chosen > 0 ? juce::roundToInt (dsp::AcousticNote::placeOf (chosen, 60.0f)) : lastFamily;
    }

    juce::Rectangle<float> bodyArea() const { return getLocalBounds().toFloat().reduced (8.0f, 5.0f).withTrimmedRight (134.0f); }
    juce::Rectangle<float> bowArea() const  { return getLocalBounds().toFloat().reduced (8.0f, 5.0f).removeFromRight (118.0f); }

    void paintBody (juce::Graphics& g, juce::Colour colour)
    {
        const auto plot = bodyArea().withTrimmedTop (12.0f).withTrimmedBottom (11.0f);
        const float lo = 40.0f, hi = 10000.0f, top = 10.0f, bottom = -26.0f;   // dB
        const auto xOf = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / lo) / std::log (hi / lo); };
        const auto yOf = [&] (float db) { return plot.getY() + (top - juce::jlimit (bottom, top, db)) / (top - bottom) * plot.getHeight(); };

        g.setFont (Fonts::text (10.0f));
        for (float hz : { 100.0f, 300.0f, 1000.0f, 3000.0f })
        {
            g.setColour (Colours::panelEdge.withAlpha (0.5f));
            g.drawVerticalLine (juce::roundToInt (xOf (hz)), plot.getY(), plot.getBottom());
            g.setColour (Colours::dimText.withAlpha (0.8f));
            g.drawText (hz < 1000.0f ? juce::String ((int) hz) : juce::String ((int) (hz / 1000.0f)) + "k",
                        juce::Rectangle<float> (xOf (hz) - 16.0f, plot.getBottom() + 1.0f, 32.0f, 11.0f).toNearestInt(), juce::Justification::centred);
        }

        // The curve is worked out anew only when what it shows has changed.
        const int   who    = family();
        const float size   = valueOf (state, ParamIDs::acSize), mute = valueOf (state, ParamIDs::acMute);
        const float bright = choiceOf (state, ParamIDs::acViolin) == (int) dsp::AcousticViolin::bright ? 1.0f : 0.0f;
        const std::array<float, 6> key { (float) who, size, mute, bright, plot.getWidth(), plot.getHeight() };
        if (key != drawnFor)
        {
            drawnFor = key;
            curve.clear();
            const int steps = (int) plot.getWidth() / 2;
            bool started = false;
            for (int i = 0; i <= steps; ++i)
            {
                const float hz = lo * std::pow (hi / lo, (float) i / (float) steps);
                const float db = 0.5f * (dsp::AcousticBodies::sectionsDb (who, 0, size, mute, hz, bright) + dsp::AcousticBodies::sectionsDb (who, 1, size, mute, hz, bright));
                if (started) curve.lineTo (xOf (hz), yOf (db));
                else if (db > bottom) { curve.startNewSubPath (xOf (hz), yOf (db)); started = true; }   // far below its air resonance a box gives out nothing,
                if (started && db < bottom) break;                                                        // nor far over its top
            }
        }
        juce::Path fill (curve);
        fill.lineTo (curve.getBounds().getRight(), plot.getBottom());
        fill.lineTo (curve.getBounds().getX(), plot.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.25f), 0.0f, plot.getY(), colour.withAlpha (0.02f), 0.0f, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        static const char* const names[] = { "BASSES", "CELLOS", "VIOLAS", "VIOLINS" };
        const bool byKey = choiceOf (state, ParamIDs::acInstrument) == 0;
        g.setFont (captionFont (10.0f, true));
        g.setColour (Colours::text.withAlpha (0.85f));
        g.drawText ((byKey ? "BY KEY: " : "") + juce::String (names[who]), bodyArea().withHeight (12.0f).toNearestInt(), juce::Justification::topLeft);
    }

    void paintBows (juce::Graphics& g, juce::Colour colour, bool on)
    {
        auto area = bowArea();
        const int quality = choiceOf (state, ParamIDs::acQuality);
        const int players = juce::jmin (choiceOf (state, ParamIDs::acPlayers), quality <= 0 ? 3 : quality == 1 ? 4 : dsp::AcousticNote::kMaxPlayers);   // what the quality mode lets through
        g.setFont (captionFont (10.0f, true));
        g.setColour (Colours::text.withAlpha (0.85f));
        g.drawText (juce::String (players) + (players == 1 ? " PLAYER A NOTE" : " PLAYERS A NOTE"), area.withHeight (12.0f).toNearestInt(), juce::Justification::topRight);

        area = area.withTrimmedTop (15.0f).withTrimmedBottom (1.0f);
        const bool sounds = on && playersNow > 0;
        const float string = area.getCentreX(), length = area.getWidth() * 0.5f - 1.0f, gap = area.getHeight() / (float) players;
        const int  how     = choiceOf (state, ParamIDs::acArticulation);
        const bool plucked = dsp::isPlucked (how) && how != (int) dsp::AcousticArticulation::colLegno;      // (the wood of a bow is still a bow)
        g.setColour (Colours::dimText.withAlpha (0.55f));
        g.drawLine (string, area.getY(), string, area.getBottom(), 1.2f);
        for (int i = 0; i < players; ++i)
        {
            const float at = sounds && i < playersNow ? bows[(size_t) i] : 0.5f;     // at rest the bows lie by their middle
            const float frog = string - at * length, y = area.getY() + gap * ((float) i + 0.5f);
            if (plucked)
            {
                g.setColour (colour.withAlpha (sounds ? 1.0f : 0.45f));
                g.fillEllipse (string - 4.0f, y - 4.0f, 8.0f, 8.0f);
                continue;
            }
            g.setColour (colour.withAlpha (sounds ? 1.0f : 0.45f));
            g.drawLine (frog, y, frog + length, y, 2.0f);
            g.setColour ((on ? Colours::red : Colours::dimText).withAlpha (sounds ? 1.0f : 0.6f));
            g.fillRoundedRectangle (frog, y - 2.5f, 7.0f, 5.0f, 1.0f);        // the frog, where the hand holds it
        }
    }

    JousimiesProcessor& processor;
    APVTS& state;
    std::vector<juce::RangedAudioParameter*> watched;
    std::array<float, (size_t) dsp::AcousticNote::kMaxPlayers> bows {};
    std::array<float, 6> drawnFor {};
    juce::Path curve;
    float lastSum = -1.0f;
    int lastFamily = dsp::AcousticBus::kFamilies - 1, playersNow = 0;
};

//==============================================================================
AcousticView::AcousticView (JousimiesProcessor& p) : state (p.getState())
{
    engineButton.setTooltip ("Acoustic engine on: bowed players on wooden instruments play every note, in place of the string machine (Machine brings it back in under them). Off: the string machine of the STRINGS side");
    engineButton.onClick = [this] { switchEngine(); };
    addAndMakeVisible (engineButton);

    articulation = std::make_unique<ChoiceBox> (state, ParamIDs::acArticulation, "Articulation");
    articulation->setTooltip ("How the players play a note. Sustain, Marcato, Tremolo and Harmonics last as long as the key. Staccato, Spiccato, the plucked notes and Col legno (the wood of the bow) "
                              "have a length of their own, however long the key is down; there Bow is the force of the hand, and Position where it meets the string");
    addAndMakeVisible (*articulation);

    frill = std::make_unique<ChoiceBox> (state, ParamIDs::acFrill, "Frill");
    frill->setTooltip ("What decorates every note: a scoop or a slide into it, a grace note, a trill, a swell, a fortepiano, or a fall when the key is let go. Each player does it a little differently. "
                       "Short strokes and plucks leave out what they are too short for");
    addAndMakeVisible (*frill);

    frillAmount = std::make_unique<NumberField> (state, ParamIDs::acFrillAmount, "Amount");
    frillAmount->setTooltip ("How far the frill goes: how deep the scoop, how wide the slide or the fall, how fast the trill, how long the grace note or the swell (drag, or double-click to type)");
    addAndMakeVisible (*frillAmount);

    picture = std::make_unique<Picture> (p);
    addAndMakeVisible (*picture);

    const char* const pageNames[] = { "PLAYING", "INSTRUMENT" };
    const char* const pageTips[]  = { "What the players do: how many, how they bow, their vibrato", "What they play: the instrument, its strings and its body" };
    for (int i = 0; i < 2; ++i)
    {
        auto& b = pages[(size_t) i];
        b.setButtonText (pageNames[i]);
        b.setTooltip (pageTips[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (0xE2F3);
        b.setConnectedEdges (i == 0 ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
        b.onClick = [this, i] { if (pages[(size_t) i].getToggleState()) showPage (i); };
        addAndMakeVisible (b);
    }

    struct Control { const char* id; const char* name; const char* tip; };
    const Control hands[] = {
        { ParamIDs::acPlayers,  "Players",  "How many players share a note, from one to six. Each has their own bow, tuning, vibrato and timing (Quality sets how many are allowed)" },
        { ParamIDs::acBow,      "Bow",      "How hard the bow presses: airy, natural, or hard and bright with a bite at the start. Playing harder adds to it" },
        { ParamIDs::acPosition, "Position", "Where the bow sits on the string: over the fingerboard (soft and flutey) to near the bridge (thin and glassy)" },
        { ParamIDs::acVibrato,  "Vibrato",  "How wide the players' vibrato is. Each starts it a moment after the note, at their own speed (Vib Rate sets the average)" },
        { ParamIDs::acMovement, "Movement", "How much of the bow's travel is heard: the rise into a turn, the tremble after it, the thinner tone at the tip. At zero the bow only turns" },
        { ParamIDs::acTexture,  "Texture",  "What the bow's noise is made of: a smooth hiss, the grain of hair and rosin, or a gritty bow close by. Rosin sets how loud it is" },
        { ParamIDs::acRosin,    "Rosin",    "How loud the noise of the bow is" },
        { ParamIDs::acHuman,    "Human",    "How loose the group is: tuning between the players, who comes in early or late, and how steady their hands are" } };
    const Control brief[] = {
        { ParamIDs::acLength,   "Length",   "Short strokes and plucks: how long a note sounds. Clipped, as players play it, or left to ring" },
        { ParamIDs::acKnock,    "Knock",    "Short strokes and plucks: how much of the wooden box is heard in the start of a note, from the string alone to a knock on the front" } };
    const Control wood[] = {
        { ParamIDs::acSize,     "Size",     "The size of the wooden bodies: smaller and tighter, or larger and deeper. The pitch stays where it is" },
        { ParamIDs::acMute,     "Mute",     "The mute on the bridge: it takes the edge off and lays a veil over the top" },
        { ParamIDs::acMachine,  "Machine",  "Brings the string machine back in under the players, as the STRINGS side has it: a wide, warm bed. At zero only the players are heard" },
        { ParamIDs::acSolo,     "Solo",     "The habits of a soloist, on notes with one or two players: a note that blooms after its start, a livelier vibrato, joined bows. A full desk has none of it" } };
    auto build = [this] (std::vector<std::unique_ptr<Knob>>& into, const Control& c)
    {
        into.push_back (std::make_unique<Knob> (state, c.id, c.name, true));
        into.back()->setTooltip (c.tip);
        addChildComponent (*into.back());
    };
    for (auto& c : hands) build (playing, c);
    for (auto& c : brief) build (strokes, c);
    for (auto& c : wood)  build (instrument, c);

    const Control lists[] = {
        { ParamIDs::acInstrument, "Instrument", "Who plays. By key: basses at the bottom of the keyboard, then cellos, violas and violins. Or one of them over the whole keyboard" },
        { ParamIDs::acStrings,    "Strings",    "Even: one ideal string for every note. Gut, Synthetic and Steel: every instrument gets its four strings, each with a colour of its own, and the open ones ring along" },
        { ParamIDs::acViolin,     "Violin",     "The violins' body. Full: a strong middle and overtones that move with the vibrato. Smooth: the same, calmer. Bright: less middle and more top, cuts through a mix" },
        { ParamIDs::acQuality,    "Quality",    "How much of the computer the players may use: Eco has up to three players a note, Normal up to four, High up to six" } };
    for (auto& c : lists)
    {
        choices.push_back (std::make_unique<ChoiceBox> (state, c.id, c.name));
        choices.back()->setTooltip (c.tip);
        addChildComponent (*choices.back());
    }

    pages[0].setToggleState (true, juce::dontSendNotification);
    showPage (0);
    tick();
}

AcousticView::~AcousticView() = default;

void AcousticView::switchEngine()
{
    const bool turnOn = choiceOf (state, ParamIDs::stringEngine) == 0;
    // With the XY pad all the way up at the choir or the voices nothing would be heard of the players: to the middle.
    const bool choirLayer = choiceOf (state, ParamIDs::choirOn) == 1 || choiceOf (state, ParamIDs::choirEngine) == 1;
    if (turnOn && choirLayer && valueOf (state, ParamIDs::xyY) > 0.9f) setParameterValue (state, ParamIDs::xyY, 0.5f);
    setParameterValue (state, ParamIDs::stringEngine, turnOn ? 1.0f : 0.0f);
}

void AcousticView::showPage (int page)
{
    for (auto& k : playing)    k->setVisible (page == 0);
    for (auto& k : strokes)    k->setVisible (page == 0 && playsStrokes());
    for (auto& k : instrument) k->setVisible (page == 1);
    for (auto& c : choices)    c->setVisible (page == 1);
}

bool AcousticView::playsStrokes() const
{
    const int how = choiceOf (state, ParamIDs::acArticulation);
    return how != (int) dsp::AcousticArticulation::sustain && how != (int) dsp::AcousticArticulation::harmonics;
}

/** Two rows of four; of five while a short stroke is chosen, its own two first in the second row. */
void AcousticView::placeHands()
{
    std::vector<Knob*> all;
    for (auto& k : playing) all.push_back (k.get());
    if (playsStrokes()) for (auto& k : strokes) all.push_back (k.get());
    if (all.size() > playing.size()) std::rotate (all.begin() + 5, all.begin() + 8, all.end());
    const int across = (int) all.size() / 2, w = handArea.getWidth() / across, h = handArea.getHeight() / 2;
    for (size_t i = 0; i < all.size(); ++i)
        all[i]->setBounds (handArea.getX() + (int) i % across * w, handArea.getY() + (int) i / across * h, w, h);
}

void AcousticView::resized()
{
    auto r = getLocalBounds();
    {
        auto row = r.removeFromTop (38);
        engineButton.setBounds (row.removeFromLeft (100).withSizeKeepingCentre (100, 26));
        row.removeFromLeft (8);
        frillAmount->setBounds (row.removeFromRight (54));
        row.removeFromRight (4);
        articulation->setBounds (row.removeFromLeft (row.getWidth() / 2 - 2));
        frill->setBounds (row.withTrimmedLeft (4));
        r.removeFromTop (4);
    }
    constexpr int rowH = 94;
    auto knobArea = r.removeFromBottom (2 * rowH);
    r.removeFromBottom (4);
    {
        auto row = r.removeFromBottom (20);
        pages[0].setBounds (row.removeFromLeft (row.getWidth() / 2));
        pages[1].setBounds (row);
        r.removeFromBottom (4);
    }
    picture->setBounds (r);

    handArea = knobArea;
    placeHands();

    const int w = knobArea.getWidth() / 4;
    auto lists = knobArea.removeFromTop (38);
    const int widths[] = { 126, 86, 74, 0 };
    for (size_t i = 0; i < choices.size(); ++i)
    {
        choices[i]->setBounds (widths[i] > 0 ? lists.removeFromLeft (widths[i]) : lists);
        lists.removeFromLeft (4);
    }
    knobArea.removeFromTop (22);
    for (size_t i = 0; i < instrument.size(); ++i)
        instrument[i]->setBounds (knobArea.getX() + (int) i * w, knobArea.getY(), w, 104);
}

void AcousticView::tick()
{
    const int engine = choiceOf (state, ParamIDs::stringEngine);
    if (engine != lastEngine)
    {
        lastEngine = engine;
        engineButton.setButtonText (engine == 1 ? "ENGINE: ON" : "ENGINE: OFF");
        engineButton.setToggleState (engine == 1, juce::dontSendNotification);
    }
    if (const bool now = playsStrokes(); now != lastStrokes)
    {
        lastStrokes = now;
        placeHands();
        for (auto& k : strokes) k->setVisible (now && pages[0].getToggleState());
    }
    picture->tick();
}

} // namespace jousimies
