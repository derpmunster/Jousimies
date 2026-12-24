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
    int   choiceOf (const APVTS& state, const char* id) { return juce::roundToInt (state.getRawParameterValue (id)->load()); }
    float valueOf (const APVTS& state, const char* id)  { return state.getRawParameterValue (id)->load(); }
    bool  isHeld (int articulation)                     { return ! dsp::hasItsString (articulation); }
}

//==============================================================================
/** A picture that is also the way to a half of the controls. */
class AcousticView::PictureTab : public juce::Component, public juce::SettableTooltipClient
{
public:
    PictureTab (JousimiesProcessor& p, const juce::String& printedName, std::initializer_list<const char*> ids)
        : processor (p), state (p.getState()), name (printedName)
    {
        for (auto* id : ids) watched.push_back (state.getParameter (id));
        setTitle (name);
    }

    void setShown (bool shouldBeShown)                      { shown = shouldBeShown; repaint(); }
    void mouseEnter (const juce::MouseEvent&) override      { repaint(); }
    void mouseExit (const juce::MouseEvent&) override       { repaint(); }
    void mouseDown (const juce::MouseEvent&) override       { onClick(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::radioButton,
                                                             juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { onClick(); }));
    }
    std::function<void()> onClick;

protected:
    /** True when anything it shows has changed. */
    bool changed (float more)
    {
        float sum = more;
        for (auto* p : watched) sum = sum * 1.618f + p->getValue();
        if (std::abs (sum - lastSum) < 1.0e-6f) return false;
        lastSum = sum;
        return true;
    }

    void paintFrame (juce::Graphics& g, const juce::String& second) const
    {
        g.fillAll (shown ? Colours::raised : isMouseOver() ? Colours::bar.withAlpha (0.5f) : Colours::well);
        print (g, name, 10.0f, 20.0f, letters (Size::body, shown ? Weight::semibold : Weight::medium), shown ? Colours::print : Colours::soft);
        print (g, second, (float) getWidth() - 10.0f, 20.0f, letters (Size::small), shown ? Colours::print : Colours::soft, Align::right);
    }

    juce::Rectangle<float> field() const   { return getLocalBounds().toFloat().withTrimmedTop (27.0f).withTrimmedBottom (6.0f).reduced (10.0f, 0.0f); }
    juce::Colour pen() const               { return shown ? Colours::print : Colours::soft; }

    JousimiesProcessor& processor;
    APVTS& state;

private:
    const juce::String name;
    std::vector<juce::RangedAudioParameter*> watched;
    float lastSum = -1.0f;
    bool shown = false;
};

/** Each player's bow lies across the string and slides over it as that player bows. A plucked string has fingers on it. */
class AcousticView::Bows : public PictureTab
{
public:
    explicit Bows (JousimiesProcessor& p) : PictureTab (p, "Playing", { ParamIDs::stringEngine, ParamIDs::acArticulation, ParamIDs::acPlayers, ParamIDs::acQuality, ParamIDs::acSection })
    {
        setTooltip ("What the players do. The picture shows their bows on the string as they travel, or their fingers when they pluck it");
        places.fill (0.5f);
    }

    void tick()
    {
        const auto& view = processor.getEngine().getPlayersView();
        const int now = view.players.load (std::memory_order_relaxed);
        if (now > 0)
            for (size_t i = 0; i < places.size(); ++i) places[i] = juce::jlimit (0.0f, 1.0f, view.bow[i].load (std::memory_order_relaxed));
        const bool other = now != sounding;
        sounding = now;
        if (changed (0.0f) || other) repaint();
        else if (now > 0) repaint (field().getSmallestIntegerContainer());
    }

    void paint (juce::Graphics& g) override
    {
        const int quality = choiceOf (state, ParamIDs::acQuality);
        const int players = juce::jmin (choiceOf (state, ParamIDs::acPlayers), quality <= 0 ? 3 : quality == 1 ? 4 : dsp::AcousticNote::kMaxPlayers);   // what the quality lets through
        const int behind  = isHeld (choiceOf (state, ParamIDs::acArticulation)) ? choiceOf (state, ParamIDs::acSection) : 0;                             // they have no bows in the picture
        paintFrame (g, juce::String (players) + (behind > 0 ? " + " + juce::String (behind) : juce::String()) + (players + behind == 1 ? " player" : " players"));

        const auto r = field();
        const bool sounds = sounding > 0 && choiceOf (state, ParamIDs::stringEngine) == 1;
        const float string = r.getCentreX(), length = 80.0f, gap = r.getHeight() / (float) players;
        const int  how     = choiceOf (state, ParamIDs::acArticulation);
        const bool plucked = dsp::isPlucked (how) && how != (int) dsp::AcousticArticulation::colLegno;      // (the wood of a bow is still a bow)
        g.setColour (Colours::soft);
        g.fillRect (string - 0.6f, r.getY(), 1.2f, r.getHeight());
        for (int i = 0; i < players; ++i)
        {
            const bool plays = sounds && i < sounding;
            const float y = r.getY() + gap * ((float) i + 0.5f), frog = string - (plays ? places[(size_t) i] : 0.5f) * length;    // at rest the bows lie by their middle
            g.setColour (plays ? Colours::gold : pen());
            if (plucked) g.fillEllipse (string - 3.5f, y - 3.5f, 7.0f, 7.0f);
            else         { g.fillRect (frog, y - 1.0f, length, 2.0f); g.fillRect (frog, y - 2.0f, 6.0f, 4.0f); }          // the frog is where the hand holds it
        }
    }

private:
    std::array<float, (size_t) dsp::AcousticNote::kMaxPlayers> places {};
    int sounding = 0;
};

/** The body of the instrument that plays, from 40 Hz to 10 kHz: by key, that of the last note. */
class AcousticView::Wood : public PictureTab
{
public:
    explicit Wood (JousimiesProcessor& p) : PictureTab (p, "Instrument", { ParamIDs::acInstrument, ParamIDs::acSize, ParamIDs::acMute, ParamIDs::acViolin, ParamIDs::acLowStrings })
    {
        setTooltip ("What they play. The picture shows the wooden body as Size, Mute, Violin and Low strings shape it: the humps are its resonances");
    }

    void tick()
    {
        const auto& view = processor.getEngine().getPlayersView();
        if (view.players.load (std::memory_order_relaxed) > 0)
            lastFamily = juce::jlimit (0, dsp::AcousticBus::kFamilies - 1, juce::roundToInt (view.instrument.load (std::memory_order_relaxed)));
        if (changed ((float) family())) { curve.clear(); repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        static const char* const names[] = { "Basses", "Cellos", "Violas", "Violins" };
        paintFrame (g, names[family()]);
        const auto r = field();
        if (curve.isEmpty())                                   // worked out anew only when what it shows has changed
        {
            const float lo = 40.0f, hi = 10000.0f, top = 10.0f, bottom = -26.0f;   // dB
            const float size = valueOf (state, ParamIDs::acSize), mute = valueOf (state, ParamIDs::acMute);
            // (which of its two boxes, see AcousticBodies::isFull)
            const bool  other  = family() == dsp::AcousticBodies::kViolins ? choiceOf (state, ParamIDs::acViolin) == (int) dsp::AcousticViolin::bright
                                                                           : choiceOf (state, ParamIDs::acLowStrings) == (int) dsp::AcousticLowStrings::full;
            const float second = other ? 1.0f : 0.0f;
            const int steps = (int) r.getWidth() / 2;
            bool started = false;
            for (int i = 0; i <= steps; ++i)
            {
                const float u = (float) i / (float) steps, hz = lo * std::pow (hi / lo, u), x = r.getX() + r.getWidth() * u;
                const float db = 0.5f * (dsp::AcousticBodies::sectionsDb (family(), 0, size, mute, hz, second) + dsp::AcousticBodies::sectionsDb (family(), 1, size, mute, hz, second));
                const float y = r.getY() + (top - juce::jlimit (bottom, top, db)) / (top - bottom) * r.getHeight();
                if (started) curve.lineTo (x, y);
                else if (db > bottom) { curve.startNewSubPath (x, y); started = true; }     // far below its air resonance a box gives out nothing,
                if (started && db < bottom) break;                                             // nor far over its top
            }
        }
        g.setColour (pen());
        g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
    }

private:
    int family() const                                         // 0 basses .. 3 violins: the one chosen, or by key the last note's
    {
        const int chosen = choiceOf (state, ParamIDs::acInstrument);
        return chosen > 0 ? juce::roundToInt (dsp::AcousticNote::placeOf (chosen, 60.0f)) : lastFamily;
    }
    juce::Path curve;
    int lastFamily = dsp::AcousticBus::kFamilies - 1;
};

//==============================================================================
AcousticView::AcousticView (JousimiesProcessor& p) : processor (p), state (p.getState())
{
    using namespace ParamIDs;
    choice (state, 40, 136, 128, acArticulation, "Articulation", "How a note is played. Sustain, Marcato, Tremolo and Harmonics last as long as the key. The others have a length of their own: "
                                                                 "there Bow is the force of the hand, and Position where it meets the string");
    choice (state, 176, 136, 144, acFrill, "Frill", "What decorates every note. Each player does it a little differently. Short strokes and plucks leave out what they are too short for");
    fine (state, { 336, 136, 104, Grid::named }, acFrillAmount, "Amount", "How far the frill goes: how deep the scoop, how wide the slide, how fast the trill, how long the swell");

    bows = &add<Bows> ({ 40, 192, 196, 72 }, processor);
    wood = &add<Wood> ({ 244, 192, 196, 72 }, processor);
    bows->onClick = [this] { showHalf (0); };
    wood->onClick = [this] { showHalf (1); };

    playing = &add<Page> (kWindow);
    playing->knob (state,  80, 304, acPlayers,  "Players",  "How many share a note, from one to six. Each has a bow, a tuning, a vibrato and a timing of their own. Quality sets how many are allowed");
    bow      = &playing->knob (state, 160, 304, acBow,      "Bow",      "How hard the bow presses: airy, natural, or hard and bright with a bite at the start. Playing harder adds to it");
    position = &playing->knob (state, 240, 304, acPosition, "Position", "Where the bow sits on the string: soft and flutey over the fingerboard, thin and glassy near the bridge");
    playing->knob (state, 320, 304, acVibrato,  "Vibrato",  "How wide the vibrato is. Each player starts it a moment after the note, at a speed of their own");
    playing->knob (state,  80, 408, acMovement, "Movement", "How much of the travel of the bow is heard: the rise into a turn, the tremble after it, the thinner tone at the tip");
    playing->knob (state, 160, 408, acTexture,  "Texture",  "What the noise of the bow is made of: a smooth hiss, the grain of hair and rosin, or a gritty bow close by");
    playing->knob (state, 240, 408, acRosin,    "Rosin",    "How loud the noise of the bow is");
    playing->knob (state, 320, 408, acHuman,    "Human",    "How loose the group is: its tuning, who comes in early or late, how steady the hands are");

    // The last column is for what only held notes have, or only short strokes. A marcato is both: a stroke, and the note it goes on into.
    struct { const char *id, *name, *tip; } const last[] = {
        { acSection, "Section", "Held notes: how many more players sit behind the others. No two of them quite agree, and that is what makes a section" },
        { acStage,   "Stage",   "Held notes: where you hear the players from. Close by, or at their desks on a stage, wide and with the room around them. Those of Section always sit there" },
        { acLength,  "Length",  "Short strokes and plucks: how long a note sounds. Clipped, as players play it, or left to ring" },
        { acKnock,   "Knock",   "Short strokes and plucks: how much of the wooden box is heard in the start of a note" } };
    for (int i = 0; i < 4; ++i)
    {
        lastKnobs[(size_t) i] = &playing->knob (state, 400, i % 2 == 0 ? 304 : 408, last[i].id, last[i].name, last[i].tip);
        lastFine[(size_t) i]  = &playing->fine (state, { 368, 272 + 48 * i, 72, Grid::named }, last[i].id, last[i].name, last[i].tip);
    }

    instrument = &add<Page> (kWindow);
    instrument->choice (state,  40, 280,  96, acInstrument, "Instrument", "Who plays. By key: basses at the bottom of the keyboard, then cellos, violas and violins. Or one of them over the whole keyboard");
    instrument->choice (state, 144, 280, 104, acStrings,    "Strings",    "Even: one ideal string for every note. Gut, Synthetic and Steel: four strings on every instrument, each with a colour of its own, and the open ones ring along");
    instrument->choice (state, 256, 280,  92, acViolin,     "Violin",     "The body of the violins. Full has a strong middle and overtones that move with the vibrato, Smooth is the same but calmer, Bright cuts through a mix");
    instrument->choice (state, 356, 280,  84, acQuality,    "Quality",    "How much of the computer the players may use: up to three on a note, up to four, or up to six");
    instrument->choice (state, 256, 332,  92, acLowStrings, "Low strings", "The bodies of the violas, cellos and basses, for held notes. Full has more of the wood in it, and overtones that move with the vibrato. Smooth is calmer");
    instrument->lamp (state, 360, 349, acLegato, "Legato", "Notes that follow one another are joined under one bow. Off, every key is a new stroke");
    instrument->knob (state,  80, 408, acSize,    "Size",    "The size of the wooden bodies: smaller and tighter, or larger and deeper. The pitch stays where it is");
    instrument->knob (state, 160, 408, acMute,    "Mute",    "The mute on the bridge: it takes the edge off and lays a veil over the top");
    instrument->knob (state, 240, 408, acMachine, "Machine", "Brings the string machine back in under the players, a wide, warm bed. At zero only the players are heard");
    instrument->knob (state, 320, 408, acSolo,    "Solo",    "The habits of a soloist, for notes with one to three players: a note blooms, the vibrato lives, and notes that follow one another are joined under one bow");
    instrument->knob (state, 400, 408, acSoftStarts, "Soft starts", "Held notes: a soft key swells in slowly, as a quiet note is bowed. Loud keys start at once");

    showHalf (0);
}

AcousticView::~AcousticView() = default;

void AcousticView::showHalf (int half)
{
    playing->setVisible (half == 0);
    instrument->setVisible (half == 1);
    bows->setShown (half == 0);
    wood->setShown (half == 1);
}

void AcousticView::tick()
{
    const bool off = choiceOf (state, ParamIDs::stringEngine) == 0;
    setDimmed (off);
    const int  how     = choiceOf (state, ParamIDs::acArticulation);
    const bool marcato = how == (int) dsp::AcousticArticulation::marcato, held = isHeld (how);
    for (size_t i = 0; i < 4; ++i)
    {
        lastKnobs[i]->setVisible (! marcato && held == (i < 2));
        lastFine[i]->setVisible (marcato);
    }

    const auto& view = processor.getEngine().getModView();
    const bool sounding = ! off && processor.getNumActiveVoices() > 0;
    const auto added = [&] (dsp::ModDest d) { return sounding ? view.added[(size_t) d].load (std::memory_order_relaxed) : 0.0f; };
    bow->setNow (valueOf (state, ParamIDs::acBow) + added (dsp::ModDest::bowPressure));
    position->setNow (valueOf (state, ParamIDs::acPosition) + added (dsp::ModDest::bowPosition));
    bows->tick();
    wood->tick();
}

} // namespace jousimies
