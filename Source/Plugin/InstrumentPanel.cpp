/*
  ==============================================================================
    Jousimies - InstrumentPanel.cpp
  ==============================================================================
*/
#include "InstrumentPanel.h"
#include "AcousticView.h"
#include "../DSP/StringBody.h"

namespace jousimies
{

namespace
{
    int   choiceOf (const APVTS& state, const char* id) { return juce::roundToInt (state.getRawParameterValue (id)->load()); }
    float valueOf (const APVTS& state, const char* id)  { return state.getRawParameterValue (id)->load(); }
}

//==============================================================================
InstrumentTab::InstrumentTab (const juce::String& w, std::function<void()> show, std::function<void()> switchIt)
    : word (w), onShow (std::move (show)), onSwitch (std::move (switchIt))
{
    setTitle (word);
}

int InstrumentTab::bestWidth() const { return lampRoom + 2 + (int) std::ceil (widthOf (word, letters (Size::title, Weight::semibold))) + 12; }

void InstrumentTab::set (bool isShown, bool isOn)
{
    if (isShown == shown && isOn == on) return;
    shown = isShown;
    on = isOn;
    repaint();
}

void InstrumentTab::paint (juce::Graphics& g)
{
    const bool over = isMouseOver(), overLamp = over && getMouseXYRelative().x < lampRoom;
    if (shown || over) g.fillAll (shown ? Colours::raised : Colours::well);
    const float y = (float) getHeight() * 0.5f;
    lamp (g, { 17.0f, y }, on, overLamp);
    print (g, word, (float) lampRoom + 2.0f, y + 7.7f, letters (Size::title, shown ? Weight::semibold : Weight::medium), shown || over ? Colours::print : Colours::soft);
}

void InstrumentTab::mouseDown (const juce::MouseEvent& e)
{
    if (e.x < lampRoom || (shown && ! on)) onSwitch();
    else                                   onShow();
}

std::unique_ptr<juce::AccessibilityHandler> InstrumentTab::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::radioButton,
        juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { if (shown && ! on) onSwitch(); else onShow(); })
                                    .addAction (juce::AccessibilityActionType::toggle, [this] { onSwitch(); }));
}

//==============================================================================
namespace
{
    /** A curve over frequency on a dark field: what the pictures of the instruments share. */
    class FrequencyPicture : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        FrequencyPicture (APVTS& s, std::initializer_list<const char*> ids) : state (s)
        {
            for (auto* id : ids) watched.push_back (state.getParameter (id));
        }

        void tick()
        {
            float sum = 0.0f;
            for (auto* p : watched) sum = sum * 1.618f + p->getValue();
            if (std::abs (sum - lastSum) > 1.0e-7f) { lastSum = sum; repaint(); }
        }

    protected:
        /** words: what it shows, at the top right, where every one of these curves has come down. */
        void paintCurve (juce::Graphics& g, float lowHz, float highHz, float topDb, float bottomDb, std::initializer_list<float> marks, const juce::String& words, const std::function<float (float)>& db)
        {
            const auto all = getLocalBounds().toFloat();
            const auto plot = all.withTrimmedTop (14.0f).withTrimmedBottom (22.0f);
            const auto xOf = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / lowHz) / std::log (highHz / lowHz); };
            g.fillAll (Colours::well);
            for (float hz : marks)
            {
                g.setColour (Colours::grid);
                g.fillRect (xOf (hz) - 0.5f, 0.0f, 1.0f, all.getHeight() - 20.0f);
                print (g, hz < 1000.0f ? juce::String ((int) hz) : juce::String ((int) (hz / 1000.0f)) + " k", xOf (hz), all.getHeight() - 5.0f, letters (Size::small), Colours::soft, Align::centre);
            }
            juce::Path curve;
            const int steps = (int) plot.getWidth() / 2;
            for (int i = 0; i <= steps; ++i)
            {
                const float hz = lowHz * std::pow (highHz / lowHz, (float) i / (float) steps);
                const float y = plot.getY() + (topDb - juce::jlimit (bottomDb, topDb, db (hz))) / (topDb - bottomDb) * plot.getHeight();
                if (i == 0) curve.startNewSubPath (xOf (hz), y); else curve.lineTo (xOf (hz), y);
            }
            g.setColour (Colours::print);
            g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
            print (g, words, all.getRight() - 10.0f, 19.0f, letters (Size::small), Colours::soft, Align::right);
        }

        APVTS& state;

    private:
        std::vector<juce::RangedAudioParameter*> watched;
        float lastSum = -1.0f;
    };
}

/** What the controls of the string machine do to the tone: its body from 50 Hz to 12 kHz. */
class InstrumentPanel::BodyPicture : public FrequencyPicture
{
public:
    explicit BodyPicture (APVTS& s) : FrequencyPicture (s, { ParamIDs::strBody, ParamIDs::strSize, ParamIDs::strBright, ParamIDs::strSection })
    {
        setTooltip ("The body of the instrument as Body, Size and Brightness shape it: the humps are its resonances, the left edge is its lowest note");
    }
    void paint (juce::Graphics& g) override
    {
        dsp::StringBodyParams p;
        p.body       = valueOf (state, ParamIDs::strBody);
        p.size       = valueOf (state, ParamIDs::strSize);
        p.brightness = valueOf (state, ParamIDs::strBright);
        const float section = valueOf (state, ParamIDs::strSection);
        const int players = section < 0.08f ? 1 : section <= 0.5f ? 2 : 4;
        paintCurve (g, 50.0f, 12000.0f, 12.0f, -12.0f, { 100.0f, 300.0f, 1000.0f, 3000.0f }, juce::String (players) + (players == 1 ? " player" : " players"),
                    [&] (float hz) { return dsp::StringBody::responseDb (p, hz); });
    }
};

/** The vowel as the singers' throats shape it: its formants from 100 Hz to 6 kHz. */
class InstrumentPanel::ThroatPicture : public FrequencyPicture
{
public:
    explicit ThroatPicture (APVTS& s) : FrequencyPicture (s, { ParamIDs::vowelA, ParamIDs::vowelB, ParamIDs::vowelMorph, ParamIDs::voiceSize, ParamIDs::voiceSingers,
                                                               ParamIDs::voiceConsonant, ParamIDs::voiceGender, ParamIDs::voiceQuality,
                                                               ParamIDs::voiceSection, ParamIDs::voiceStage, ParamIDs::voiceNose, ParamIDs::voiceModel })
    {
        setTooltip ("The vowel as the throats of the singers shape it. The humps are its formants: Vowel A, Vowel B and Vowel morph choose them, Size moves them all");
    }
    void paint (juce::Graphics& g) override
    {
        const auto a = (dsp::Vowel) choiceOf (state, ParamIDs::vowelA), b = (dsp::Vowel) choiceOf (state, ParamIDs::vowelB);
        const float morph = valueOf (state, ParamIDs::vowelMorph), size = valueOf (state, ParamIDs::voiceSize);
        const int who = choiceOf (state, ParamIDs::voiceGender);           // 1 male, 2 female; by key and mixed: in between
        const float womanly = who == 1 ? 0.0f : who == 2 ? 1.0f : 0.5f;

        const int quality = choiceOf (state, ParamIDs::voiceQuality), con = choiceOf (state, ParamIDs::voiceConsonant);
        dsp::LayerParams choir;                                             // (which singers it is has one answer, the engine's)
        choir.voiceSection = choiceOf (state, ParamIDs::voiceSection);     choir.voiceStage = valueOf (state, ParamIDs::voiceStage);
        choir.voiceNose    = valueOf (state, ParamIDs::voiceNose);         choir.voiceModel = choiceOf (state, ParamIDs::voiceModel);
        const int behind  = juce::jmin (choir.voiceSection, quality <= 0 ? dsp::ChoirNote::kMaxBehind / 2 : dsp::ChoirNote::kMaxBehind);
        const int singers = juce::jmin (choiceOf (state, ParamIDs::voiceSingers), quality <= 0 ? 3 : quality == 1 ? 4 : 6) + behind;   // what the quality lets through
        juce::String sung = con > 0 ? juce::String (dsp::kConsonantNames[juce::jlimit (0, dsp::kNumConsonants - 1, con)]) + " " : juce::String();
        sung << dsp::kVowelNames[juce::jlimit (0, dsp::kNumVowels - 1, (int) a)];
        if (a != b) sung << " to " << dsp::kVowelNames[juce::jlimit (0, dsp::kNumVowels - 1, (int) b)];
        paintCurve (g, 100.0f, 6000.0f, 24.0f, -48.0f, { 200.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f }, sung + ", " + juce::String (singers) + (singers == 1 ? " singer" : " singers"), [&] (float hz)
        {
            if (choir.singsAsChoir()) return dsp::ChoirNote::throatDb (a, b, morph, 0.5f + 2.0f * womanly + 0.7f * size, std::exp2 (size * 0.2f), choir.voiceNose, hz);
            return dsp::throatResponseDb (a, b, morph, womanly + 0.5f * size, std::exp2 (size * 0.2f + (womanly - 0.5f) * 0.16f), hz);
        });
    }
};

//==============================================================================
InstrumentPanel::InstrumentPanel (JousimiesProcessor& p) : state (p.getState())
{
    using namespace ParamIDs;
    const std::pair<const char*, const char*> words[] = {
        { "Strings",  "The string machine. Its lamp puts it in place of the Acoustic players" },
        { "Acoustic", "Bowed and plucked players on wooden instruments. Its lamp puts them in place of the string machine" },
        { "Voices",   "Singers on every note. Its lamp puts them in place of the classic choir; the pad goes from the strings (bottom) to them (top)" } };
    int x = 40;
    for (int i = 0; i < 3; ++i)
    {
        auto& tab = add<InstrumentTab> ({ x, 88, 10, 36 }, words[i].first, [this, i] { showSide (i); }, [this, i] { switchSide (i); });
        tab.setTooltip (words[i].second);
        tab.setSize (tab.bestWidth(), 36);
        x += tab.getWidth() + 8;
        tabs[(size_t) i] = &tab;
    }

    // ---- Strings ---------------------------------------------------------------------------
    auto& machine = add<Page> (kWindow);
    body = &machine.add<BodyPicture> ({ 40, 136, 400, 128 }, state);
    machine.knob (state,  80, 304, strSection, "Section",    "How many players share a note: one, a desk of two, or a full section of four that never quite agree");
    machine.knob (state, 160, 304, strBow,     "Bow",        "How hard the bow bites: rosin on the string, and a start that is a little flat, bright and rough before it settles");
    machine.knob (state, 240, 304, strBody,    "Body",       "How much of the wooden body is heard. At zero it is the bare string machine");
    machine.knob (state, 320, 304, strBright,  "Brightness", "Where the bow sits: soft over the fingerboard, thin and bright near the bridge");
    machine.knob (state, 400, 304, strSize,    "Size",       "The size of the instruments: it moves the resonances of the body and its lowest note");
    machine.knob (state,  80, 408, strVibrato, "Vibrato",    "The vibrato of the players. Each starts a moment after the note, at a speed and depth of their own");
    machine.knob (state, 160, 408, detune,     "Detune",     "How far the oscillators stand apart in pitch: the width of the sound");
    machine.knob (state, 240, 408, sawLevel,   "Saws",       "The level of the two saw oscillators");
    machine.knob (state, 320, 408, subLevel,   "Sub",        "The level of the oscillator an octave below");

    // ---- Acoustic --------------------------------------------------------------------------
    acousticView = &add<AcousticView> (kWindow, p);

    // ---- Voices ----------------------------------------------------------------------------
    auto& singers = add<Page> (kWindow);
    singers.choice (state,  40, 136, 96, voiceConsonant, "Starts with", "A consonant at the start of every note: D and a short O make \"Doh\", H and E to I \"Hey\"");
    singers.fine (state,  { 144, 136, 88, Grid::named }, voiceConStrength, "Strength", "How hard that consonant is spoken");
    singers.choice (state, 240, 136, 96, voiceGender, "Voices", "Who sings: men, women, both on every note, or men at the bottom of the keyboard and women higher up");
    singers.choice (state, 344, 136, 96, voiceQuality, "Quality", "How much of the computer the singers may use: up to three on a note, up to four, or up to six with denser air");
    throats = &singers.add<ThroatPicture> ({ 40, 192, 400, 72 }, state);
    singers.knob (state,  80, 304, voiceSingers, "Singers", "How many sing a note, from one to six. Each has a tuning, a vibrato and a timing of their own");
    singers.knob (state, 160, 304, voiceEffort,  "Effort",  "How hard they sing: from a breathy whisper to a bright shout. Playing harder adds to it");
    singers.knob (state, 240, 304, voiceBreath,  "Breath",  "The air in the voices, a little more of it at the start of every note");
    singers.knob (state, 320, 304, voiceHuman,   "Human",   "How loose the group is: its tuning, who comes in early or late, the scoop up into a note");
    singers.knob (state, 400, 304, voiceVibVar,  "Variety", "How unlike each other the vibratos of the singers are. At zero they all share one");
    singers.knob (state,  80, 408, voiceSize,    "Size",    "The size of the singers: large and dark, men, mixed, women, children");
    singers.knob (state, 160, 408, voiceMouth,   "Mouth",   "How far the mouths are open: covered, natural, or wide open, louder and clearer");
    singers.knob (state, 240, 408, voiceSection, "Section", "How many more singers stand behind the others. No two of them quite agree, and that is what makes a choir");
    singers.knob (state, 320, 408, voiceStage,   "Stage",   "Where you hear the singers from. Close by, or at their places on a stage, wide and with the room around them");
    singers.knob (state, 400, 408, voiceNose,    "Nose",    "How much of the voice comes through the nose. The vowel MM and a note that starts with M or N go there by themselves");

    sides = { &machine, acousticView, &singers };
    showSide (strings);
    tick();
}

InstrumentPanel::~InstrumentPanel() = default;

void InstrumentPanel::showSide (int side)
{
    shown = side;
    for (int i = 0; i < 3; ++i) sides[(size_t) i]->setVisible (i == side);
    tick();
}

/** The lamps. Whoever is switched on is heard: a pad that stands at the other end moves. */
void InstrumentPanel::switchSide (int side)
{
    shown = side;
    if (side == voices)
    {
        const bool turnOn = choiceOf (state, ParamIDs::choirEngine) == 0;
        // From a sound without a choir the voices take over from the strings: the pad goes to the top.
        if (turnOn && choiceOf (state, ParamIDs::choirOn) == 0) setParameterValue (state, ParamIDs::xyY, 1.0f);
        // A sound that has had no singers so far gets a choir, on its stage. (Off and on again: whoever sang before.)
        if (! turnOn) singersBefore = true;
        else if (! singersBefore)
        {
            if (choiceOf (state, ParamIDs::voiceModel) == 0 && valueOf (state, ParamIDs::voiceSection) + valueOf (state, ParamIDs::voiceStage) < 0.005f)
            {
                setParameterValue (state, ParamIDs::voiceSection, 8.0f);
                setParameterValue (state, ParamIDs::voiceStage, 0.9f);
            }
            setParameterValue (state, ParamIDs::voiceModel, 1.0f);
        }
        setParameterValue (state, ParamIDs::choirEngine, turnOn ? 1.0f : 0.0f);
    }
    else
    {
        const bool turnOn = side == acoustic && choiceOf (state, ParamIDs::stringEngine) == 0;
        // With the pad all the way up at the voices nothing would be heard of the players: to the middle.
        const bool choir = choiceOf (state, ParamIDs::choirOn) == 1 || choiceOf (state, ParamIDs::choirEngine) == 1;
        if (turnOn && choir && valueOf (state, ParamIDs::xyY) > 0.9f) setParameterValue (state, ParamIDs::xyY, 0.5f);
        setParameterValue (state, ParamIDs::stringEngine, turnOn ? 1.0f : 0.0f);
    }
    lastStrings = choiceOf (state, ParamIDs::stringEngine);        // (the side in front stays in front)
    lastChoir   = choiceOf (state, ParamIDs::choirEngine);
    showSide (side);
}

int InstrumentPanel::sideThatPlays() const
{
    const bool players = choiceOf (state, ParamIDs::stringEngine) == 1, singers = choiceOf (state, ParamIDs::choirEngine) == 1;
    if (players && singers) return valueOf (state, ParamIDs::xyY) < 0.5f ? acoustic : voices;
    return players ? acoustic : singers ? voices : strings;
}

void InstrumentPanel::tick()
{
    const int choir = choiceOf (state, ParamIDs::choirEngine), bowed = choiceOf (state, ParamIDs::stringEngine);
    if (choir != lastChoir || bowed != lastStrings)            // a preset or the host has switched an instrument: show the one that plays
    {
        singersBefore = singersBefore && choir == lastChoir;
        lastChoir = choir;
        lastStrings = bowed;
        showSide (sideThatPlays());
        return;
    }
    const bool on[] = { bowed == 0, bowed == 1, choir == 1 };
    for (int i = 0; i < 3; ++i) tabs[(size_t) i]->set (i == shown, on[i]);

    // The string machine is silent under the players unless Machine brings it back (the classic choir sings with its saws).
    const bool machineHeard = bowed == 0 || valueOf (state, ParamIDs::acMachine) > 0.005f || (choir == 0 && choiceOf (state, ParamIDs::choirOn) == 1);
    sides[strings]->setDimmed (! machineHeard);
    sides[voices]->setDimmed (choir == 0);
    body->tick();
    throats->tick();
    acousticView->tick();
}

} // namespace jousimies
