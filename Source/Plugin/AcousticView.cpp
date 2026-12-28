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
        if (shown) picked (g, getLocalBounds()); else g.fillAll (isMouseOver() ? Colours::bar.withAlpha (0.5f) : Colours::well);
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
    explicit Bows (JousimiesProcessor& p)
        : PictureTab (p, "Playing", { ParamIDs::stringEngine, ParamIDs::acArticulation, ParamIDs::acPlayers, ParamIDs::acQuality, ParamIDs::acSection, ParamIDs::acIntelligent })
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
        const bool read    = valueOf (state, ParamIDs::acIntelligent) > 0.5f;                                                                             // (then a note can be anything: drawn as bowed)
        const int behind  = read || isHeld (choiceOf (state, ParamIDs::acArticulation)) ? choiceOf (state, ParamIDs::acSection) : 0;                     // they have no bows in the picture
        paintFrame (g, juce::String (players + behind) + (players + behind == 1 ? " player" : " players"));

        const auto r = field();
        const bool sounds = sounding > 0 && choiceOf (state, ParamIDs::stringEngine) == 1;
        const float string = r.getCentreX(), length = juce::jmin (80.0f, r.getWidth() * 0.5f), gap = r.getHeight() / (float) players;
        const int  how     = choiceOf (state, ParamIDs::acArticulation);
        const bool plucked = ! read && dsp::isPlucked (how) && how != (int) dsp::AcousticArticulation::colLegno;      // (the wood of a bow is still a bow)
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

/** The sixteen note colours in small, and whether the notes are read. */
class AcousticView::Lanes : public PictureTab
{
public:
    explicit Lanes (JousimiesProcessor& p) : PictureTab (p, "Notes", { ParamIDs::stringEngine, ParamIDs::acIntelligent })
    {
        setTooltip (p.hasNoteColours() ? "How the players read the notes. The color of a note in the piano roll chooses its stroke: here is what each color plays"
                                       : "How the players read the notes. The MIDI channel of a note chooses its stroke: here is what each channel plays");
    }

    void tick()                                                 { if (changed (0.0f)) repaint(); }

    void paint (juce::Graphics& g) override
    {
        const bool on = valueOf (state, ParamIDs::acIntelligent) > 0.5f;
        paintFrame (g, {});
        print (g, on ? "On" : "Off", (float) getWidth() - 10.0f, 20.0f, letters (Size::small, on ? Weight::medium : Weight::regular),
               on ? Colours::gold : Colours::soft, Align::right);
        const auto all = field();
        constexpr float gap = 2.0f;
        const float w = (all.getWidth() - 7.0f * gap) / 8.0f, h = (all.getHeight() - gap) * 0.5f;
        for (int i = 0; i < dsp::ReadingParams::kColours; ++i)
        {
            g.setColour (Colours::note (i).withMultipliedAlpha (on ? 1.0f : dimming()));
            g.fillRect (juce::Rectangle<float> (all.getX() + (float) (i % 8) * (w + gap), all.getY() + (float) (i / 8) * (h + gap), w, h));
        }
    }
};

/** One of the sixteen note colours: its swatch, its number, and how its notes are played. A click opens the list of strokes, the
    wheel goes through it. While a note of the colour sounds, its stroke is printed in gold: for a colour that reads by itself,
    the stroke it has chosen. */
class AcousticView::StrokePlace : public juce::Component, public juce::SettableTooltipClient
{
public:
    StrokePlace (JousimiesProcessor& p, int colourIndex)
        : processor (p), state (p.getState()), colour (colourIndex), param (*state.getParameter (ParamIDs::acLaneAt (colourIndex))),
          attachment (param, [this] (float v) { lane = juce::jlimit (0, last, juce::roundToInt (v)); describe(); repaint(); })
    {
        attachment.sendInitialUpdate();
        setTitle ((processor.hasNoteColours() ? "Color " : "MIDI channel ") + juce::String (colour + 1));
    }

    /** The stroke that sounds in this colour now (a dsp::AcousticArticulation), or -1. */
    void setSounding (int stroke)                           { if (stroke != sounding) { sounding = stroke; repaint(); } }

    void mouseEnter (const juce::MouseEvent&) override      { repaint(); }
    void mouseExit (const juce::MouseEvent&) override       { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override     { if (e.mods.isPopupMenu()) showParameterMenu (*this, param); else showMenu(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs (wheel.deltaY) > 0.0f) setParameterValue (state, ParamIDs::acLaneAt (colour), (float) ((lane + (wheel.deltaY > 0.0f ? last : 1)) % (last + 1)));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (isMouseOver() ? Colours::raised : Colours::well);
        g.setColour (Colours::note (colour));
        g.fillRect (0, 0, swatch, getHeight());
        const float baseline = (float) getHeight() * 0.5f + 5.5f;
        const bool sounds = sounding >= 0;
        print (g, juce::String (colour + 1), (float) swatch + 4.0f, baseline, letters (Size::small), sounds ? Colours::gold : Colours::soft);
        // (a colour that reads by itself shows what it has read while it sounds)
        const auto word = sounds && lane == (int) dsp::StrokeLane::automatic ? nameOfStroke (sounding) : juce::String (kShort[lane]);
        print (g, word, (float) nameAt, baseline, letters (Size::small, Weight::medium), sounds ? Colours::gold : Colours::print, Align::left, (float) (getWidth() - nameAt - 2));
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        struct Value : public juce::AccessibilityTextValueInterface
        {
            explicit Value (StrokePlace& p) : place (p) {}
            bool isReadOnly() const override                             { return true; }
            juce::String getCurrentValueAsString() const override        { return place.param.getCurrentValueAsText(); }
            void setValueAsString (const juce::String&) override         {}
            StrokePlace& place;
        };
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::comboBox,
            juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press,    [this] { showMenu(); })
                                        .addAction (juce::AccessibilityActionType::showMenu, [this] { showMenu(); }),
            juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
    }

private:
    static constexpr int swatch = 6, nameAt = 28, last = (int) dsp::StrokeLane::count - 1;
    // (as the list of strokes has them, but for the one that is too long for its place)
    static constexpr const char* kShort[] = { "Auto", "Bowed", "Staccato", "Spiccato", "Pizzicato", "Tremolo", "Marcato", "Harmonics", "Snap", "Col legno" };
    static_assert (std::size (kShort) == (size_t) dsp::StrokeLane::count);

    /** A stroke as the legend calls it: by the colour that plays nothing else. */
    static juce::String nameOfStroke (int stroke)
    {
        for (int l = 1; l <= last; ++l)
            if (dsp::strokeOfLane (l) == stroke) return kShort[l];
        return kShort[0];
    }

    void describe()
    {
        const auto who = (processor.hasNoteColours() ? "Notes in color " : "Notes on MIDI channel ") + juce::String (colour + 1);
        setTooltip (lane == (int) dsp::StrokeLane::automatic
                        ? who + " are read one by one: short ones are plucked or bounced, long ones bowed, the same note fast is a tremolo. Click to give the color one stroke"
                        : who + " are played " + juce::String (dsp::kStrokeLaneNames[lane]).toLowerCase() + ". Their velocity and length still shape the stroke. Click to choose another");
    }

    void showMenu()
    {
        juce::PopupMenu menu;
        for (int l = 0; l <= last; ++l)
        {
            menu.addItem (l + 1, dsp::kStrokeLaneNames[l], true, l == lane);
            if (l == 0) menu.addSeparator();
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [safe = juce::Component::SafePointer<StrokePlace> (this)] (int id)
                            {
                                if (safe != nullptr && id > 0) setParameterValue (safe->state, ParamIDs::acLaneAt (safe->colour), (float) (id - 1));
                            });
    }

    JousimiesProcessor& processor;
    APVTS& state;
    const int colour;
    juce::RangedAudioParameter& param;
    int lane = 0, sounding = -1;
    juce::ParameterAttachment attachment;
};

/** What a colour on Auto plays for a very short note: its name over the word, as the settings beside it. A click opens the list,
    the wheel goes through it. */
class AcousticView::ShortNotes : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ShortNotes (APVTS& s)
        : state (s), param (*state.getParameter (ParamIDs::acAutoShort)),
          attachment (param, [this] (float v) { chosen = juce::jlimit (0, last, juce::roundToInt (v)); repaint(); })
    {
        attachment.sendInitialUpdate();
        setTitle ("Short notes");
        setTooltip ("A color on Auto: what a very short note is. A pluck or a bounced bow as the key says, always one of them, a staccato, or the bow as for any note (a key let go at once does not ring then)");
    }

    void mouseEnter (const juce::MouseEvent&) override      { repaint(); }
    void mouseExit (const juce::MouseEvent&) override       { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override     { if (e.mods.isPopupMenu()) showParameterMenu (*this, param); else showMenu(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs (wheel.deltaY) > 0.0f) setParameterValue (state, ParamIDs::acAutoShort, (float) ((chosen + (wheel.deltaY > 0.0f ? last : 1)) % (last + 1)));
    }

    void paint (juce::Graphics& g) override
    {
        print (g, "Short notes", 0.0f, 13.0f, letters (Size::small), Colours::soft);
        const auto well = getLocalBounds().withTop (18);
        g.setColour (isMouseOver() ? Colours::raised : Colours::well);
        g.fillRect (well);
        print (g, dsp::kShortPlaysNames[chosen], 6.0f, (float) well.getCentreY() + 5.5f, letters (Size::small, Weight::medium), Colours::print, Align::left, (float) (getWidth() - 8));
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        struct Value : public juce::AccessibilityTextValueInterface
        {
            explicit Value (ShortNotes& o) : owner (o) {}
            bool isReadOnly() const override                             { return true; }
            juce::String getCurrentValueAsString() const override        { return owner.param.getCurrentValueAsText(); }
            void setValueAsString (const juce::String&) override         {}
            ShortNotes& owner;
        };
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::comboBox,
            juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press,    [this] { showMenu(); })
                                        .addAction (juce::AccessibilityActionType::showMenu, [this] { showMenu(); }),
            juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
    }

private:
    static constexpr int last = (int) dsp::ShortPlays::count - 1;

    void showMenu()
    {
        juce::PopupMenu menu;
        for (int i = 0; i <= last; ++i) menu.addItem (i + 1, dsp::kShortPlaysNames[i], true, i == chosen);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [safe = juce::Component::SafePointer<ShortNotes> (this)] (int id)
                            {
                                if (safe != nullptr && id > 0) setParameterValue (safe->state, ParamIDs::acAutoShort, (float) (id - 1));
                            });
    }

    APVTS& state;
    juce::RangedAudioParameter& param;
    int chosen = 0;
    juce::ParameterAttachment attachment;
};

/** Solo to section: how many play a note, from one soloist to a desk of six with sixteen more behind it. One line for three
    settings that are also on the other parts of the panel: Players, Section, and Solo (the habits of a soloist, for one to three). */
class AcousticView::GroupSetting : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GroupSetting (APVTS& s) : state (s)
    {
        setTitle ("Solo to section");
        setTooltip ("How many play a note: one soloist, a desk of up to six, or the desk with up to sixteen more behind it. It sets Players, Section and Solo");
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    }

    void tick()                                             { if (const int n = players(); n != shown) { shown = n; repaint(); } }
    void mouseEnter (const juce::MouseEvent&) override      { repaint(); }
    void mouseExit (const juce::MouseEvent&) override       { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override     { from = players(); mouseDrag (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int wanted = e.mouseWasDraggedSinceMouseDown()
                               ? juce::jlimit (1, kMost, from + juce::roundToInt ((float) e.getDistanceFromDragStartX() * (float) (kMost - 1) / (float) juce::jmax (1, getWidth())))
                               : from;
        if (wanted != players()) set (wanted);
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs (wheel.deltaY) > 0.0f) set (juce::jlimit (1, kMost, players() + (wheel.deltaY > 0.0f ? 1 : -1)));
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth();
        const bool active = isMouseOver() || isMouseButtonDown();
        if (active) { g.setColour (Colours::raised.withAlpha (0.55f)); g.fillRect (getLocalBounds()); }
        const int n = players();
        print (g, "Solo to section", 0.0f, 16.0f, letters (Size::small), Colours::soft);
        print (g, n == 1 ? juce::String ("Soloist") : juce::String (n) + " players", w, 16.0f, letters (Size::body, Weight::medium), Colours::print, Align::right, w);
        hairline (g, 0.0f, w, 24.0f, active ? Colours::soft : Colours::line);
        g.setColour (Colours::print);
        g.fillRect ((float) (n - 1) / (float) (kMost - 1) * (w - 4.0f), 21.0f, 4.0f, 6.0f);
    }

private:
    static constexpr int kDesk = dsp::AcousticNote::kMaxPlayers, kMost = kDesk + 16;

    int players() const
    {
        return juce::jlimit (1, kMost, choiceOf (state, ParamIDs::acPlayers) + choiceOf (state, ParamIDs::acSection));
    }

    void set (int n)
    {
        setParameterValue (state, ParamIDs::acPlayers, (float) juce::jmin (n, kDesk));
        setParameterValue (state, ParamIDs::acSection, (float) juce::jmax (0, n - kDesk));
        setParameterValue (state, ParamIDs::acSolo, n == 1 ? 1.0f : n == 2 ? 0.5f : n == 3 ? 0.25f : 0.0f);
    }

    APVTS& state;
    int from = 1, shown = 0;
};

//==============================================================================
AcousticView::AcousticView (JousimiesProcessor& p) : processor (p), state (p.getState())
{
    using namespace ParamIDs;
    articulation = &choice (state, 40, 136, 104, acArticulation, "Articulation", "How a note is played. Sustain, Marcato, Tremolo and Harmonics last as long as the key. The others have a length of their own: "
                                                                 "there Bow is the force of the hand, and Position where it meets the string. While Intelligent is on (under Notes), every note color has its own",
                            { "Sustain", "Staccato", "Spiccato", "Marcato", "Pizzicato", "Snap", "Tremolo", "Harmonics", "Col legno" });      // (short words: the row holds five)
    choice (state, 152, 136, 124, acFrill, "Frill", "What decorates every note. Each player does it a little differently. Short strokes and plucks leave out what they are too short for",
            { "None", "Scoop", "Slide up", "Fall", "Grace below", "Grace above", "Trill half", "Trill whole", "Swell", "Fortepiano" });
    fine (state, { 284, 136, 44, Grid::named }, acFrillAmount, "Amount", "How far the frill goes: how deep the scoop, how wide the slide, how long the swell. With it a frill also takes longer and a trill gets faster");
    fine (state, { 336, 136, 44, Grid::named }, acFrillSpeed, "Speed", "How fast the frill goes, whatever its Amount: from half as fast to twice as fast. It runs in seconds, not in time with the song");
    fine (state, { 388, 136, 52, Grid::named }, acFallAfter, "Hold", "The frill Fall: how long a note holds its pitch after you let go of the key, before it slides off. At nothing it falls at once");

    bows  = &add<Bows>  ({ 40, 192, 136, 72 }, processor);
    wood  = &add<Wood>  ({ 184, 192, 144, 72 }, processor);
    lanes = &add<Lanes> ({ 336, 192, 104, 72 }, processor);
    bows->onClick  = [this] { showHalf (0); };
    wood->onClick  = [this] { showHalf (1); };
    lanes->onClick = [this] { showHalf (2); };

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
    instrument->choice (state, 144, 280, 104, acStrings,    "Strings",    "Even: one ideal string for every note. Gut, Synthetic and Steel: four strings on every instrument, each with a color of its own, and the open ones ring along");
    instrument->choice (state, 256, 280,  92, acViolin,     "Violin",     "The body of the violins. Full has a strong middle and overtones that move with the vibrato, Smooth is the same but calmer, Bright cuts through a mix");
    instrument->choice (state, 356, 280,  84, acQuality,    "Quality",    "How much of the computer the players may use: up to three on a note, up to four, or up to six");
    instrument->choice (state, 256, 332,  92, acLowStrings, "Low strings", "The bodies of the violas, cellos and basses, for held notes. Full has more of the wood in it, and overtones that move with the vibrato. Smooth is calmer");
    instrument->fine (state, {  40, 332,  56, Grid::named }, acBody,         "Body",    "How much of the wooden box is heard: its many small resonances, which make the overtones of every note unlike each other and move them with the vibrato. At nothing the bodies are as they always were");
    instrument->fine (state, { 104, 332,  60, Grid::named }, acTremoloDepth, "Tremolo", "How hard a tremolo shakes: a shimmer in which the strokes run together, as players shake, or every stroke apart and bright");
    instrument->fine (state, { 172, 332,  76, Grid::named }, acAlive,        "Bowed string", "Held notes: the wave of every player comes from a string under a bow that sticks and slips, so a turn of the bow, a slide and the start of a note happen to a string. At zero the wave is drawn as before. It takes more of the computer");
    instrument->lamp (state, 360, 349, acLegato, "Legato", "Notes that follow one another are joined under one bow. Off, every key is a new stroke");
    instrument->knob (state,  80, 408, acSize,    "Size",    "The size of the wooden bodies: smaller and tighter, or larger and deeper. The pitch stays where it is");
    instrument->knob (state, 160, 408, acMute,    "Mute",    "The mute on the bridge: it takes the edge off and lays a veil over the top");
    instrument->knob (state, 240, 408, acMachine, "Machine", "Brings the string machine back in under the players, a wide, warm bed. At zero only the players are heard");
    instrument->knob (state, 320, 408, acSolo,    "Solo",    "The habits of a soloist, for notes with one to three players: a note blooms, the vibrato lives, and notes that follow one another are joined under one bow");
    instrument->knob (state, 400, 408, acSoftStarts, "Soft starts", "Held notes: a soft key swells in slowly, as a quiet note is bowed. Loud keys start at once");

    // Notes: whether the players read them, what each of the sixteen colours plays, and what the reading goes by.
    const bool colours = p.hasNoteColours();
    notes = &add<Page> (kWindow);
    notes->lamp (state, 40, 272, acIntelligent, "Intelligent",
                 colours ? "The players read every note. Its length, its velocity, the notes around it and its color in the piano roll settle how it is played. Off, Articulation plays every note the same way"
                         : "The players read every note. Its length, its velocity, the notes around it and its MIDI channel settle how it is played (MPE rests then). Off, Articulation plays every note the same way");
    group = &notes->add<GroupSetting> ({ 148, 272, 168, 28 }, state);
    for (int i = 0; i < dsp::ReadingParams::kColours; ++i)
        places[(size_t) i] = &notes->add<StrokePlace> ({ 40 + (i % 4) * 101, 303 + (i / 4) * 24, 97, 22 }, p, i);
    notes->fine (state, {  40, 399, 112, Grid::named }, acStrokeSense,  "Stroke sensitivity", "A color on Auto: a very short note softer than this is plucked, a harder one is bounced off the string");
    notes->fine (state, { 160, 399,  88, Grid::named }, acGlide,        "Legato glide",       "How slowly a finger slides to the next note where two notes of one color overlap. At nothing it falls into place");
    notes->fine (state, { 256, 399,  88, Grid::named }, acVibratoDelay, "Vibrato delay",      "How long a note is held before its vibrato begins. Soft notes wait longer, loud ones less. Short notes get none");
    notes->fine (state, { 352, 399,  88, Grid::named }, acIntonation,   "Intonation",         "How far the players leave the tuning of a piano: leading notes and major thirds a little high, notes that settle into pitch, fast runs that stray. At Perfect none of it");

    // What a sound made for one job settles about Auto.
    notes->add<ShortNotes> ({ 40, 441, 112, 41 }, state);
    notes->fine (state, { 160, 441, 88, Grid::named }, acAutoLengths, "Short up to", "A color on Auto: how long a note may be and still be played short. Very short notes, the ones that are plucked or bounced, end at three eighths of it, and long ones begin at three times as much");
    notes->fine (state, { 256, 441, 88, Grid::named }, acPlainAt,     "Plain at",    "The velocity that is played plainly, neither soft nor accented. Set it to the velocity your notes usually have: FL Studio draws notes at 99");
    notes->lamp (state, 352, 452, acAutoTremolo, "Tremolo", "A color on Auto: one note played more than six times a second becomes a tremolo. Off, every one of them is a stroke of its own");

    // Seventeen bars that show what is read: into the piano roll of FL Studio, or as a MIDI file to drag into the song.
    const juce::Rectangle<int> last4 { 326, 273, 114, Grid::field };
    if (p.sendToPianoRoll)
    {
        auto& button = notes->add<WordButton> (last4, "To piano roll");
        button.setTooltip ("Writes seventeen bars into the open pattern that show what is read: a melody, a color for every stroke, slides, short against long notes. For 80 to 140 beats a minute");
        button.onClick = [&p] { if (p.sendToPianoRoll) p.sendToPianoRoll (p.getStrokeScore()); };
    }
    else
    {
        auto& drag = notes->add<MidiDragButton> (last4, [&p]
        {
            MidiDragButton::Music music { "Intelligent strings, seventeen bars", {} };
            music.bytes = dsp::bowMidiFile (p.getStrokeScore(), p.getHostBpm(), music.name.toStdString());
            return music;
        });
        drag.setTooltip ("Drag this into your song: seventeen bars that show what is read. A melody, a MIDI channel for every stroke, slurs, short against long notes. For 80 to 140 beats a minute");
    }

    wasRead = valueOf (state, acIntelligent) > 0.5f;
    showHalf (wasRead ? 2 : 0);
}

AcousticView::~AcousticView() = default;

void AcousticView::showHalf (int half)
{
    playing->setVisible (half == 0);
    instrument->setVisible (half == 1);
    notes->setVisible (half == 2);
    bows->setShown (half == 0);
    wood->setShown (half == 1);
    lanes->setShown (half == 2);
}

void AcousticView::tick()
{
    const bool off = choiceOf (state, ParamIDs::stringEngine) == 0;
    setDimmed (off);
    // While the notes are read a colour can play anything: held notes and short strokes have all four of their settings, as a
    // marcato does, and the one Articulation for all notes rests. A sound that reads its notes opens on what it reads.
    const bool read    = valueOf (state, ParamIDs::acIntelligent) > 0.5f;
    const int  how     = choiceOf (state, ParamIDs::acArticulation);
    const bool both    = read || how == (int) dsp::AcousticArticulation::marcato, held = isHeld (how);
    for (size_t i = 0; i < 4; ++i)
    {
        lastKnobs[i]->setVisible (! both && held == (i < 2));
        lastFine[i]->setVisible (both);
    }
    grey (*articulation, off || read);
    if (read != wasRead) { wasRead = read; if (read) showHalf (2); }
    for (int i = 0; i < dsp::ReadingParams::kColours; ++i)
        places[(size_t) i]->setSounding (read && ! off ? processor.getStrokeNow (i) : -1);
    group->tick();
    lanes->tick();

    const auto& view = processor.getEngine().getModView();
    const bool sounding = ! off && processor.getNumActiveVoices() > 0;
    const auto added = [&] (dsp::ModDest d) { return sounding ? view.added[(size_t) d].load (std::memory_order_relaxed) : 0.0f; };
    bow->setNow (valueOf (state, ParamIDs::acBow) + added (dsp::ModDest::bowPressure));
    position->setNow (valueOf (state, ParamIDs::acPosition) + added (dsp::ModDest::bowPosition));
    bows->tick();
    wood->tick();
}

} // namespace jousimies
