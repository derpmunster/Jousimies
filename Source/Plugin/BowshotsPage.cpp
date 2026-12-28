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

    /** What the automation written into a phrase does, in words. */
    juce::String movesOf (int phrase, const juce::String& none)
    {
        const auto* lane = dsp::bowAutomationOf (phrase);
        if (lane == nullptr) return none;
        static const char* const does[][2] = { { "up from where the sound has it", "down from where the sound has it" }, { "down to where the sound has it", "up to where the sound has it" },
                                               { "up and back again", "down and back again" }, { "to and fro", "to and fro" }, { "from one side to the other", "from one side to the other" },
                                               { "to a new place each time", "to a new place each time" } };
        juce::StringArray words;
        for (int i = 0; i < dsp::kBowLanes; ++i)
            if (lane[i].moves())
                words.add ("the " + juce::String (dsp::kBowMoveNames[lane[i].target]).toLowerCase() + " " + does[lane[i].shape][lane[i].amount < 0.0f ? 1 : 0] + ", over "
                           + (lane[i].over == (int) dsp::BowOver::phrase ? "the " : "") + juce::String (dsp::kBowOverNames[lane[i].over]).toLowerCase());
        return "This phrase moves " + words.joinIntoString ("; ");
    }
}

//==============================================================================
/** Every phrase that passes the filters and the search: its name, its chords, its genre, mood and role. */
class BowshotsPage::PhraseList : public RowList
{
public:
    explicit PhraseList (APVTS& s) : RowList (28), state (s) { box.setTitle ("Phrases"); }

    void setFilter (int genre, int mood, int role, int automated, const juce::String& search)
    {
        juce::StringArray words;
        words.addTokens (search.toLowerCase(), " ,", "");
        words.removeEmptyStrings();
        std::vector<int> found;
        for (int i = 0; i < dsp::kNumBowPhrases; ++i)
        {
            const auto& info = dsp::kBowPhrases[i];
            if ((genre >= 0 && info.genre != genre) || (mood >= 0 && info.mood != mood) || (role >= 0 && info.role != role)
                || (automated >= 0 && (dsp::bowAutomationOf (i) != nullptr) != (automated == 0)))
                continue;
            if (! words.isEmpty())
            {
                const auto text = (juce::String (info.name) + " " + info.chords + " " + dsp::kBowGenreNames[info.genre] + " " + dsp::kBowMoodNames[info.mood] + " "
                                   + dsp::kBowRoleNames[info.role] + " " + dsp::kBowScaleNames[info.scale] + " " + juce::String ((int) info.bars) + " bars" + (dsp::bowAutomationOf (i) != nullptr ? " automation" : "")).toLowerCase();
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
        const bool automated = dsp::bowAutomationOf (item) != nullptr;
        const auto second = isCurrent ? Colours::print : Colours::soft;
        print (g, info.name, 10.0f, y, letters (Size::body, isCurrent ? Weight::semibold : Weight::regular), Colours::print, Align::left, 164.0f);
        print (g, info.chords, 180.0f, y, small, second, Align::left, genre - 190.0f - (automated ? 76.0f : 0.0f));
        if (automated) print (g, "Automation", genre - 12.0f, y, letters (Size::small, Weight::semibold), Colours::print, Align::right, 72.0f);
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
        if (root != lastRoot || minor != lastMinor || pass != lastPass || ! s.sameNotes (last) || s.length != last.length || ! sameLanes (s, last))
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
        const bool paper = scenic();              // (there the sheet of paper is part of the room)
        const auto small = letters (Size::small, paper ? Weight::medium : Weight::regular);
        const auto pen = paper ? Colours::penned : Colours::print, words = paper ? Colours::penned : Colours::soft, bar = paper ? pen.withAlpha (0.6f) : Colours::line, thin = paper ? pen.withAlpha (0.2f) : Colours::grid;
        if (! paper) g.fillAll (Colours::well);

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
                g.setColour (thin);
                g.fillRect (left, std::round (yOf (k) + row), w - left, 1.0f);
                print (g, "C" + juce::String (k / 12 - 1), 8.0f, yOf (k) + row * 0.5f + 5.0f, small, words);
            }
        for (int b = 0; b < (int) std::ceil (beats); ++b)
        {
            const float x = std::round (xOf (b));
            g.setColour (b % 4 == 0 ? bar : thin);
            g.fillRect (x, b % 4 == 0 ? 0.0f : top, 1.0f, h);
            if (b % 4 == 0) print (g, juce::String (b / 4 + 1), x + 7.0f, 18.0f, small, words);
        }

        for (auto& n : notes)
        {
            const float x0 = xOf (n.at) + 1.0f, x1 = std::max (x0 + 3.0f, xOf (n.at + n.len));
            const bool sounds = position >= (float) n.at && position < (float) (n.at + n.len);
            g.setColour (sounds ? Colours::gold : (paper ? Colours::paper : Colours::well).interpolatedWith (pen, 0.35f + 0.65f * n.vel));
            g.fillRect (x0, yOf (n.note) + 0.5f, x1 - x0, std::max (2.0f, row - 1.0f));
            if (paper && sounds) { g.setColour (pen); g.drawRect (x0, yOf (n.note) + 0.5f, x1 - x0, std::max (2.0f, row - 1.0f), 1.2f); }
        }
        for (int i = 0; i < dsp::kBowLanes; ++i)      // the movements that run with the song (one over each note is not drawn)
        {
            const auto& lane = last.lanes()[i];
            if (! lane.moves() || lane.over == (int) dsp::BowOver::note) continue;
            juce::Path line;
            const float scale = dsp::bowMoveScale (lane.target), middle = (top + h) * 0.5f, reach = (h - top) * 0.46f;
            for (float x = left; x <= w; x += 2.0f)
            {
                const double beat = (x - left) / (w - left) * beats;
                const float y = middle - reach * dsp::bowLaneAt (last, i, lastPass * beats + std::min (beat, beats - 0.001), {}) / scale;
                if (x <= left) line.startNewSubPath (x, y); else line.lineTo (x, y);
            }
            g.setColour (words);
            g.strokePath (line, juce::PathStrokeType (1.5f));
        }
        if (position >= 0.0f)
        {
            g.setColour (paper ? Colours::raised : Colours::gold);
            g.fillRect (xOf (position) - 1.0f, 0.0f, 2.0f, h);
        }
    }

private:
    static bool sameLanes (const dsp::BowSettings& a, const dsp::BowSettings& b) noexcept
    {
        if (a.automation != b.automation) return false;
        for (int i = 0; i < dsp::kBowLanes; ++i)
            if (a.lane[i].target != b.lane[i].target || a.lane[i].shape != b.lane[i].shape || a.lane[i].over != b.lane[i].over || ! juce::exactlyEqual (a.lane[i].amount, b.lane[i].amount)) return false;
        return true;
    }

    JousimiesProcessor& proc;
    dsp::BowSettings last;
    std::vector<dsp::BowMidiEvent> notes;
    double beats = 16.0;
    float position = -1.0f;
    int lastRoot = -100, lastMinor = -100, lastPass = -100;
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
        auto& c = add<Choice> ({ x, 164, 154, Grid::field }, "", words);
        c.setTooltip (tip);
        filters[which] = &c.getBox();
        filters[which]->setSelectedId (1, juce::dontSendNotification);
        c.setFirstSoft ([this] { refilter(); });
    };
    filter (0,  40, "All genres", dsp::kBowGenreNames, dsp::kBowGenres, "The style a phrase was written in");
    filter (1, 202, "All moods",  dsp::kBowMoodNames,  dsp::kBowMoods,  "Beautiful, dark, transcendent, groovy or melancholic");
    filter (2, 364, "All roles",  dsp::kBowRoleNames,  dsp::kBowRoles,
            "Swell: long chords that bloom. Progression: chords with a rhythm. Sequence: chords taken apart, note by note. Line: one note at a time, a melody or a bass. "
            "Players: parts for sounds that read their notes, such as Intelligent Strings. Singers: parts for choirs with words by note color");
    static const char* const automated[] = { "With automation", "Without" };
    filter (3, 526, "Automation or not", automated, 2, "Automation: the few phrases that move something of the sound while they play, such as the cutoff or the pan. The list says so behind their chords");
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
    hold->lamp (state, 856, 93, bowLatch, "Hold", "The phrase plays on after you let go, until the next chord, Stop, or until the song stops");
    status = label ({ 1160, 94, 640, 28 }, Size::body, juce::Justification::centredRight);

    // Play, Pause and Stop try a phrase out without a key, whether Bowshots is on or off.
    play  = button (720, 128, 72, "Play",  "Tries the phrase out without a key, whether Bowshots is on or off: in the last chord you played, the chosen key or A, until Stop or until the song stops",
                    [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPlay); });
    pause = button (800, 128, 72, "Pause", "Stops the sound and keeps the place: Play goes on from there",
                    [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPause); });
    button (880, 128, 72, "Stop", "Stops the phrase and goes back to its start. It also lets go of a chord kept by Hold",
            [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckStop); });
    phraseName = &add<PhraseName> ({ 976, 128, 440, 28 });

    auto& drag = add<MidiDragButton> ({ 1684, 128, 116, 28 }, [this]
    {
        MidiDragButton::Music music;
        music.bytes = currentPhraseAsMidi (processor, music.name);
        return music;
    });
    drag.setTooltip ("Drag this into your song: the phrase lands there as MIDI, as it plays now (key, scale, swing, speed; with Flair four passes)");
    button (1560, 128, 116, "Save as MIDI", "Saves the phrase as a MIDI file, as it plays now: key, scale, swing, speed, and with Flair four passes of it", [this] { saveMidi(); });
    if (processor.sendToPianoRoll)                             // only where the host takes notes (FL Studio's native plugin)
        button (1436, 128, 116, "To piano roll", "Puts the phrase into this channel's piano roll, at the start of the pattern, as it plays now (with Flair four passes)", [this]
        {
            juce::String name;
            const auto notes = currentPhraseNotes (processor, name);
            if (processor.sendToPianoRoll) processor.sendToPianoRoll (notes);
        });
    roll = &add<PhraseRoll> ({ 720, 168, 1080, 268 }, processor);

    // ---- Automation -----------------------------------------------------------------------------
    section (720, 452, 1080, "Automation");
    choice (state, scenic() ? 848 : 836, 454, scenic() ? 112 : 124, bowAuto, "", "As written: a few phrases move something of the sound while they play, most do not. Off: only the notes. Your own: the four lanes below");
    automation = label ({ 976, 454, 824, 28 }, Size::body, juce::Justification::centredLeft);
    lanes = &add<Page> (kWindow);
    for (int i = 0; i < dsp::kBowLanes; ++i)
    {
        const int x = 720 + 275 * i;
        const juce::String lane = "Automation " + juce::String (i + 1);
        lanes->choice (state, x, 492, 156, bowLaneTo (i), "", "What moves while the phrase plays, beside its notes. Brightness and Pressure are Mod X and Mod Y in FL Studio, slide and pressure elsewhere");
        auto& rest = lanes->add<Page> (kWindow);
        rest.fine (state, { x + 164, 492, 91, FineSetting::cellHeight }, bowLaneAmt (i), lane + " amount", "How far it goes. Below zero the other way", Style::cell);
        rest.choice (state, x,       528, 124, bowLaneShape (i), "", "How it goes. Step: one note, or one time, up and the next down. Random: a new place each time, the same whenever the song plays");
        rest.choice (state, x + 132, 528, 123, bowLaneOver (i),  "", "How long one shape takes: each note, or a time that runs with the song");
        laneRests[(size_t) i] = &rest;
    }

    // ---- Key and feel ---------------------------------------------------------------------------
    section (720, 576, 400, "Key and feel");
    choice (state,  720, 620, 100, bowKey,   "Key",   "Held key: the phrase plays from the key you hold. Any other: always from that one");
    choice (state,  834, 620, 148, bowScale, "Scale", "As written: a major or a minor chord turns the phrase its way. Any other: always that scale");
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
    const char* const does[]  = { "a run into what comes next, or chords struck again", "the same idea said another way: neighbor notes, turns, inversions, added sevenths and ninths",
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
    list->setFilter (filters[0]->getSelectedId() - 2, filters[1]->getSelectedId() - 2, filters[2]->getSelectedId() - 2, filters[3]->getSelectedId() - 2, search->getText());
    shownCount->setText (list->numShown() == dsp::kNumBowPhrases ? counted (dsp::kNumBowPhrases) : counted (list->numShown()) + " of " + counted (dsp::kNumBowPhrases),
                         juce::dontSendNotification);
}

/** How much of the phrase is written out: with Flair four passes. */
static int passesOf (const dsp::BowSettings& s) noexcept { return s.flair ? 4 : 1; }

std::vector<dsp::BowMidiEvent> BowshotsPage::currentPhraseNotes (JousimiesProcessor& proc, juce::String& nameOut)
{
    dsp::EngineParameters ep;
    proc.readParameters (ep);
    const auto& s = ep.bowshots;
    const auto& info = dsp::kBowPhrases[juce::jlimit (0, dsp::kNumBowPhrases - 1, (int) s.phrase)];
    const int root = rootFor (proc, s);
    nameOut = juce::String (info.name) + " - " + keyName (root);
    return dsp::bowNotes (s, root, proc.getBowshotsChordMinor(), passesOf (s), ep.expression.timbreToCutoffOct);
}

std::vector<uint8_t> BowshotsPage::currentPhraseAsMidi (JousimiesProcessor& proc, juce::String& nameOut)
{
    const auto events = currentPhraseNotes (proc, nameOut);
    dsp::EngineParameters ep;
    proc.readParameters (ep);
    return dsp::bowMidiFile (events, proc.getHostBpm(), nameOut.toStdString(), dsp::bowCurves (ep.bowshots, passesOf (ep.bowshots), ep.expression.timbreToCutoffOct));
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
    const int automated = juce::roundToInt (raw (state, ParamIDs::bowAuto));
    automation->setText (automated == 0 ? movesOf (phraseIn (state), dsp::bowInParts (dsp::kBowPhrases[phraseIn (state)].role) ? "This phrase has no automation: its held notes swell and give way as they are played"
                                                                                                   : "This phrase has no automation: only its notes play") : juce::String(), juce::dontSendNotification);
    lanes->setDimmed (automated != 2);
    for (int i = 0; i < dsp::kBowLanes; ++i) laneRests[(size_t) i]->setDimmed (automated != 2 || raw (state, ParamIDs::bowLaneTo (i)) < 0.5f);
    for (int i = 0; i < 4; ++i) flairParts[(size_t) i]->setDimmed (! flairOn || raw (state, ParamIDs::bowFlairEvery (i)) < 0.5f);
}

} // namespace jousimies
