/*
  ==============================================================================
    Jousimies - BowshotsPage.cpp
  ==============================================================================
*/
#include "BowshotsPage.h"
#include "../DSP/BowshotsMidi.h"

namespace jousimies
{

namespace
{
    int   rootFor (JousimiesProcessor& p, const dsp::BowSettings& s) { return s.key >= 0 ? s.key : p.getBowshotsRootPc(); }
    float raw (const APVTS& s, const juce::String& id)               { return s.getRawParameterValue (id)->load(); }
    int   phraseIn (const APVTS& s)                                  { return juce::jlimit (0, dsp::kNumBowPhrases - 1, juce::roundToInt (raw (s, ParamIDs::bowPhrase))); }
    juce::String keyName (int pitchClass)                            { return dsp::kBowKeyNames[1 + (pitchClass % 12 + 12) % 12]; }
}

//==============================================================================
/** Every phrase that passes the filters and the search: its name, its chords, its genre, mood and role. */
class BowshotsPage::PhraseList : public RowList
{
public:
    explicit PhraseList (APVTS& s) : RowList (28), state (s) { box.setTitle ("Phrases"); }

    void setFilter (int genre, int mood, int role, const juce::String& search)
    {
        juce::StringArray words;
        words.addTokens (search.toLowerCase(), " ,", "");
        words.removeEmptyStrings();
        std::vector<int> found;
        for (int i = 0; i < dsp::kNumBowPhrases; ++i)
        {
            const auto& info = dsp::kBowPhrases[i];
            if ((genre >= 0 && info.genre != genre) || (mood >= 0 && info.mood != mood) || (role >= 0 && info.role != role))
                continue;
            if (! words.isEmpty())
            {
                const auto text = (juce::String (info.name) + " " + info.chords + " " + dsp::kBowGenreNames[info.genre] + " " + dsp::kBowMoodNames[info.mood] + " "
                                   + dsp::kBowRoleNames[info.role] + " " + dsp::kBowScaleNames[info.scale] + " " + juce::String ((int) info.bars) + " bars").toLowerCase();
                bool all = true;
                for (auto& w : words) all = all && text.contains (w);
                if (! all) continue;
            }
            found.push_back (i);
        }
        setShown (std::move (found));
    }

private:
    int  current() const override       { return phraseIn (state); }
    void choose (int item) override     { setParameterValue (state, ParamIDs::bowPhrase, (float) item); }

    void paintItem (juce::Graphics& g, int item, float width, float height, bool isCurrent, bool) override
    {
        const auto& info = dsp::kBowPhrases[item];
        const float y = height * 0.5f + 6.0f, role = width - 82.0f, mood = role - 94.0f, genre = mood - 76.0f;
        const auto small = letters (Size::small);
        const auto second = isCurrent ? Colours::print : Colours::soft;
        print (g, info.name, 10.0f, y, letters (Size::body, isCurrent ? Weight::semibold : Weight::regular), Colours::print, Align::left, 164.0f);
        print (g, info.chords, 180.0f, y, small, second, Align::left, genre - 190.0f);
        print (g, dsp::kBowGenreNames[info.genre], genre, y, small, second);
        print (g, dsp::kBowMoodNames[info.mood], mood, y, small, second);
        print (g, dsp::kBowRoleNames[info.role], role, y, small, second);
    }

    APVTS& state;
};

//==============================================================================
/** The name of the phrase and its chords. */
class BowshotsPage::PhraseName : public juce::Component
{
public:
    void show (int phrase) { if (phrase != shown) { shown = phrase; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        if (shown < 0) return;
        const auto font = letters (Size::title, Weight::semibold);
        const auto& info = dsp::kBowPhrases[shown];
        const float y = (float) getHeight() * 0.5f + 7.5f, chords = widthOf (info.name, font) + 14.0f;
        print (g, info.name, 0.0f, y, font, Colours::print, Align::left, (float) getWidth());
        print (g, info.chords, chords, y, letters (Size::body), Colours::soft, Align::left, (float) getWidth() - chords);
    }

private:
    int shown = -1;
};

//==============================================================================
/** The pass that plays now, as a piano roll. What sounds at the playhead is gold. */
class BowshotsPage::PhraseRoll : public juce::Component
{
public:
    explicit PhraseRoll (JousimiesProcessor& p) : proc (p) {}

    void update()
    {
        dsp::EngineParameters ep;
        proc.readParameters (ep);
        const auto& s = ep.bowshots;
        const int root = rootFor (proc, s), minor = proc.getBowshotsChordMinor(), pass = std::max (0, proc.getBowshotsPass());
        const float now = proc.getBowshotsPosition();
        if (root != lastRoot || minor != lastMinor || pass != lastPass || ! s.sameNotes (last) || s.length != last.length)
        {
            last = s;
            lastRoot = root;
            lastMinor = minor;
            lastPass = pass;
            notes = dsp::bowPassNotes (s, root, minor, pass);
            beats = std::max (1.0, dsp::bowPassBeats (s));
            repaint();
        }
        if (std::abs (now - position) < 0.001f) return;
        position = now;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth(), h = (float) getHeight(), left = 36.0f, top = 26.0f;
        const auto small = letters (Size::small);
        g.fillAll (Colours::well);

        int lo = 127, hi = 0;
        for (auto& n : notes) { lo = std::min (lo, n.note); hi = std::max (hi, n.note); }
        if (notes.empty()) { lo = 48; hi = 72; }
        const int spare = std::max (2, (24 - (hi - lo)) / 2);  // never fewer than two octaves high
        lo -= spare;
        hi += spare;
        const float row = (h - top) / (float) (hi - lo + 1);
        const auto xOf = [&] (double beat) { return left + (float) (beat / beats) * (w - left); };
        const auto yOf = [&] (int note)    { return h - (float) (note - lo + 1) * row; };

        for (int k = lo; k <= hi; ++k)
            if (k % 12 == 0)
            {
                g.setColour (Colours::grid);
                g.fillRect (left, std::round (yOf (k) + row), w - left, 1.0f);
                print (g, "C" + juce::String (k / 12 - 1), 8.0f, yOf (k) + row * 0.5f + 5.0f, small, Colours::soft);
            }
        for (int b = 0; b < (int) std::ceil (beats); ++b)
        {
            const float x = std::round (xOf (b));
            g.setColour (b % 4 == 0 ? Colours::line : Colours::grid);
            g.fillRect (x, b % 4 == 0 ? 0.0f : top, 1.0f, h);
            if (b % 4 == 0) print (g, juce::String (b / 4 + 1), x + 7.0f, 18.0f, small, Colours::soft);
        }

        for (auto& n : notes)
        {
            const float x0 = xOf (n.at) + 1.0f, x1 = std::max (x0 + 3.0f, xOf (n.at + n.len));
            const bool sounds = position >= (float) n.at && position < (float) (n.at + n.len);
            g.setColour (sounds ? Colours::gold : Colours::well.interpolatedWith (Colours::print, 0.35f + 0.65f * n.vel));
            g.fillRect (x0, yOf (n.note) + 0.5f, x1 - x0, std::max (2.0f, row - 1.0f));
        }
        if (position >= 0.0f)
        {
            g.setColour (Colours::gold);
            g.fillRect (xOf (position) - 1.0f, 0.0f, 2.0f, h);
        }
    }

private:
    JousimiesProcessor& proc;
    dsp::BowSettings last;
    std::vector<dsp::BowMidiEvent> notes;
    double beats = 16.0;
    float position = -1.0f;
    int lastRoot = -100, lastMinor = -100, lastPass = -100;
};

//==============================================================================
/** Dragged into the host (FL Studio's playlist or piano roll, a track in a DAW), it drops the phrase there as MIDI. */
class BowshotsPage::MidiDragButton : public WordButton
{
public:
    explicit MidiDragButton (JousimiesProcessor& p) : WordButton ("Drag as MIDI"), proc (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6) return;
        juce::String name;
        const auto bytes = currentPhraseAsMidi (proc, name);
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Jousimies Bowshots").getChildFile (juce::File::createLegalFileName (name) + ".mid");
        file.getParentDirectory().createDirectory();
        if (! file.replaceWithData (bytes.data(), bytes.size())) return;
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; });
    }
    void mouseUp (const juce::MouseEvent& e) override { dragging = false; WordButton::mouseUp (e); }

private:
    JousimiesProcessor& proc;
    bool dragging = false;
};

//==============================================================================
BowshotsPage::BowshotsPage (JousimiesProcessor& p) : processor (p), state (p.getState())
{
    using namespace ParamIDs;
    using Style = FineSetting::Style;
    using Kind = WordButton::Kind;

    const auto label = [this] (juce::Rectangle<int> place, Size size, juce::Justification justification) -> juce::Label*
    {
        auto& l = add<juce::Label> (place);
        l.setFont (letters (size));
        l.setColour (juce::Label::textColourId, Colours::soft);
        l.setBorderSize ({});
        l.setJustificationType (justification);
        return &l;
    };
    const auto button = [this] (int x, int y, int width, const juce::String& word, const juce::String& tip, std::function<void()> onClick) -> WordButton*
    {
        auto& b = add<WordButton> ({ x, y, width, 28 }, word, Kind::field);
        b.setTooltip (tip);
        b.onClick = std::move (onClick);
        return &b;
    };

    // ---- Phrases ----------------------------------------------------------------------------
    section (40, 88, 640, "Phrases");
    shownCount = label ({ 480, 94, 200, 28 }, Size::small, juce::Justification::centredRight);
    search = &add<TextField> ({ 40, 128, 640, 28 }, "Search a name, a chord (bVI), minor, 8 bars", true);
    search->onTextChange = [this] { refilter(); };
    const auto filter = [this] (size_t which, int x, const juce::String& all, const char* const* names, int count, const juce::String& tip)
    {
        juce::StringArray words (all);
        for (int i = 0; i < count; ++i) words.add (names[i]);
        auto& c = add<Choice> ({ x, 164, 208, Grid::field }, "", words);
        c.setTooltip (tip);
        filters[which] = &c.getBox();
        filters[which]->setSelectedId (1, juce::dontSendNotification);
        c.setFirstSoft ([this] { refilter(); });
    };
    filter (0,  40, "All genres", dsp::kBowGenreNames, dsp::kBowGenres, "The style a phrase was written in");
    filter (1, 256, "All moods",  dsp::kBowMoodNames,  dsp::kBowMoods,  "Beautiful, dark, transcendent, groovy or melancholic");
    filter (2, 472, "All roles",  dsp::kBowRoleNames,  dsp::kBowRoles,
            "Swell: long chords that bloom. Progression: chords with a rhythm. Sequence: chords taken apart, note by note. Line: one note at a time, a melody or a bass");
    list = &add<PhraseList> ({ 40, 200, 640, 616 }, state);
    list->onShowAll = [this]
    {
        for (auto* f : filters) f->setSelectedId (1, juce::sendNotificationSync);
        search->clear();
        refilter();
    };
    button ( 40, 824, 96, "Previous", "The phrase before this one in the list. The arrow keys work in the list too", [this] { list->step (-1); });
    button (144, 824, 96, "Next",     "The next phrase in the list",                                                [this] { list->step (1); });
    button (248, 824, 96, "Random",   "Any phrase of the list: a quick way to find something new",                 [this] { list->step (0); });

    // ---- Bowshots -----------------------------------------------------------------------------
    section (720, 88, 1080);
    lamp (state, 720, 92, bowOn, "Bowshots", "On: a key you hold plays the phrase in that key's chord, and letting go stops it. Off: the keys play the synth", Size::title);
    hold = &add<Page> (kWindow);
    hold->lamp (state, 856, 93, bowLatch, "Hold", "The phrase plays on after you let go, until the next chord, or Stop");
    status = label ({ 1160, 94, 640, 28 }, Size::body, juce::Justification::centredRight);

    // Play, Pause and Stop try a phrase out without a key, whether Bowshots is on or off.
    play  = button (720, 128, 72, "Play",  "Tries the phrase out without a key, whether Bowshots is on or off: in the last chord you played, the chosen key or A, until Stop",
                    [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPlay); });
    pause = button (800, 128, 72, "Pause", "Stops the sound and keeps the place: Play goes on from there",
                    [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPause); });
    button (880, 128, 72, "Stop", "Stops the phrase and goes back to its start. It also lets go of a chord kept by Hold",
            [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckStop); });
    phraseName = &add<PhraseName> ({ 976, 128, 440, 28 });

    auto& drag = add<MidiDragButton> ({ 1684, 128, 116, 28 }, processor);
    drag.setTooltip ("Drag this into your song: the phrase lands there as MIDI, as it plays now (key, scale, swing, speed; with Flair four passes)");
    button (1560, 128, 116, "Save as MIDI", "Saves the phrase as a MIDI file, as it plays now: key, scale, swing, speed, and with Flair four passes of it", [this] { saveMidi(); });
    if (processor.sendToPianoRoll)                             // only where the host takes notes (FL Studio's native plugin)
        button (1436, 128, 116, "To piano roll", "Puts the phrase into this channel's piano roll, at the start of the pattern, as it plays now (with Flair four passes)", [this]
        {
            juce::String name;
            const auto notes = currentPhraseNotes (processor, name);
            if (processor.sendToPianoRoll) processor.sendToPianoRoll (notes);
        });
    roll = &add<PhraseRoll> ({ 720, 168, 1080, 384 }, processor);

    // ---- Key and feel ---------------------------------------------------------------------------
    section (720, 576, 400, "Key and feel");
    choice (state,  720, 620, 124, bowKey,   "Key",   "Held key: the phrase plays from the key you hold. Any other: always from that one");
    choice (state,  858, 620, 124, bowScale, "Scale", "As written: a major or a minor chord turns the phrase its way. Any other: always that scale");
    choice (state,  996, 620, 124, bowRate,  "Speed", "Half, normal or double the song's tempo");
    knob (state,  760, 744, bowOctave, "Octave", "Moves the phrase by up to two octaves");
    knob (state,  840, 744, bowSwing,  "Swing",  "How far every other note is late. At the far left as the phrase was written");
    knob (state,  920, 744, bowSwell,  "Swell",  "How slowly the notes bloom. At 0 % they start at full level");
    knob (state, 1000, 744, bowLegato, "Length", "How long the notes are held, compared with how they were written");
    lamp (state, 1050, 730, bowLoose, "Loose", "A little human timing and loudness");

    // ---- Flair ------------------------------------------------------------------------------------
    section (1160, 576, 640);
    lamp (state, 1160, 580, bowFlair, "Flair", "Changes each pass of the phrase a little, the same way every time the song plays", Size::title);
    flair = &add<Page> (kWindow);
    flair->fine (state, { 1470, 585, 210, FineSetting::rowHeight }, bowSeed, "Seed", "The same seed always plays the same, so a song sounds the same each time", Style::row);
    auto& newSeed = flair->add<WordButton> ({ 1696, 581, 104, 28 }, "New seed");
    newSeed.setTooltip ("Flair makes its changes in new ways");
    newSeed.onClick = [this] { setParameterValue (state, ParamIDs::bowSeed, (float) juce::Random::getSystemRandom().nextInt ({ 1, 10000 })); };
    const char* const heads[] = { "Every", "Length", "Where", "Amount" };
    const char* const does[]  = { "a run into what comes next, or chords struck again", "the same idea said another way: neighbour notes, turns, inversions, added sevenths and ninths",
                                  "accents, and long notes bowed again", "room to breathe, sometimes a held note instead" };
    for (int c = 0; c < 4; ++c) flair->word (1288 + 132 * c, 644, heads[c]);
    for (int i = 0; i < 4; ++i)
    {
        const int y = 660 + 48 * i;
        const juce::String part = dsp::kFlairParts[i], tip = part + ": " + does[i];
        flair->fine (state, { 1288, y, 116, FineSetting::cellHeight }, bowFlairEvery (i), part + " every", tip + ". How often they come", Style::cell);
        auto& rest = flair->add<Page> (kWindow);
        rest.word (1160, y + 16, part, Align::left, letters (Size::body, Weight::semibold), Colours::print);
        rest.fine (state, { 1420, y, 116, FineSetting::cellHeight }, bowFlairLen (i), part + " length", tip + ". How much of the bar they take, in sixteenths", Style::cell);
        rest.choice (state, 1552, y - 3, 116, bowFlairPos (i), "", tip + ". Where in the bar they stand");
        rest.fine (state, { 1684, y, 116, FineSetting::cellHeight }, bowFlairAmt (i), part + " amount", tip + ". How far they go", Style::cell);
        flairParts[(size_t) i] = &rest;
    }

    refilter();
}

BowshotsPage::~BowshotsPage() = default;

void BowshotsPage::refilter()
{
    list->setFilter (filters[0]->getSelectedId() - 2, filters[1]->getSelectedId() - 2, filters[2]->getSelectedId() - 2, search->getText());
    shownCount->setText (list->numShown() == dsp::kNumBowPhrases ? counted (dsp::kNumBowPhrases) : counted (list->numShown()) + " of " + counted (dsp::kNumBowPhrases),
                         juce::dontSendNotification);
}

std::vector<dsp::BowMidiEvent> BowshotsPage::currentPhraseNotes (JousimiesProcessor& proc, juce::String& nameOut)
{
    dsp::EngineParameters ep;
    proc.readParameters (ep);
    const auto& s = ep.bowshots;
    const auto& info = dsp::kBowPhrases[juce::jlimit (0, dsp::kNumBowPhrases - 1, (int) s.phrase)];
    const int root = rootFor (proc, s);
    nameOut = juce::String (info.name) + " - " + keyName (root);
    return dsp::bowNotes (s, root, proc.getBowshotsChordMinor(), s.flair ? 4 : 1);
}

std::vector<uint8_t> BowshotsPage::currentPhraseAsMidi (JousimiesProcessor& proc, juce::String& nameOut)
{
    const auto events = currentPhraseNotes (proc, nameOut);
    return dsp::bowMidiFile (events, proc.getHostBpm(), nameOut.toStdString());
}

void BowshotsPage::saveMidi()
{
    juce::String name;
    const auto bytes = currentPhraseAsMidi (processor, name);
    const auto start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (name) + ".mid");
    chooser = std::make_unique<juce::FileChooser> ("Save the phrase as MIDI", start, "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [bytes] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              f.withFileExtension ("mid").replaceWithData (bytes.data(), bytes.size());
                          });
}

/** What Bowshots does at this moment. */
juce::String BowshotsPage::statusText() const
{
    const int deck = processor.getBowshotsDeck(), minor = processor.getBowshotsChordMinor();
    const float at = processor.getBowshotsPosition();
    const bool on = raw (state, ParamIDs::bowOn) > 0.5f;
    juce::String place = keyName (processor.getBowshotsRootPc()) + (minor == 1 ? " minor" : minor == 0 ? " major" : "");
    if (at >= 0.0f) place << ", bar " << ((int) (at / 4.0f) + 1) << ", beat " << ((int) std::fmod (at, 4.0f) + 1);
    if (at >= 0.0f && raw (state, ParamIDs::bowFlair) > 0.5f) place << ", pass " << (processor.getBowshotsPass() + 1);
    if (deck == dsp::BowshotsPlayer::kDeckPause)              return "Paused in " + place;
    if (deck == dsp::BowshotsPlayer::kDeckPlay && at >= 0.0f) return "Trying out in " + place;
    if (on && at >= 0.0f)                                     return "Playing in " + place;
    return on ? "Hold a key to play the phrase" : "The keys play the synth";
}

void BowshotsPage::visibilityChanged()
{
    if (isVisible()) { timerCallback(); startTimerHz (30); } else stopTimer();
}

void BowshotsPage::timerCallback()
{
    list->refresh();
    phraseName->show (phraseIn (state));
    roll->update();
    status->setText (statusText(), juce::dontSendNotification);
    play->setToggleState (processor.getBowshotsDeck() == dsp::BowshotsPlayer::kDeckPlay, juce::dontSendNotification);
    pause->setToggleState (processor.getBowshotsDeck() == dsp::BowshotsPlayer::kDeckPause, juce::dontSendNotification);

    hold->setDimmed (raw (state, ParamIDs::bowOn) < 0.5f);
    const bool flairOn = raw (state, ParamIDs::bowFlair) > 0.5f;
    flair->setDimmed (! flairOn);
    for (int i = 0; i < 4; ++i) flairParts[(size_t) i]->setDimmed (! flairOn || raw (state, ParamIDs::bowFlairEvery (i)) < 0.5f);
}

} // namespace jousimies
