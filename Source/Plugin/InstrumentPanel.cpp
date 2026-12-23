/*
  ==============================================================================
    Jousimies - InstrumentPanel.cpp
  ==============================================================================
*/
#include "InstrumentPanel.h"
#include "AcousticView.h"
#include "ChantView.h"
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
/** What the controls of the string machine do to the tone: its body from 50 Hz to 12 kHz. */
class InstrumentPanel::BodyPicture : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BodyPicture (APVTS& s) : state (s)
    {
        for (auto* id : { ParamIDs::strBody, ParamIDs::strSize, ParamIDs::strBright, ParamIDs::strSection }) watched.push_back (state.getParameter (id));
        setTooltip ("The body of the instrument as Body, Size and Brightness shape it: the humps are its resonances, the left edge is its lowest note");
    }

    void tick()
    {
        float sum = 0.0f;
        for (auto* p : watched) sum = sum * 1.618f + p->getValue();
        if (std::abs (sum - lastSum) > 1.0e-7f) { lastSum = sum; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        dsp::StringBodyParams p;
        p.body       = valueOf (state, ParamIDs::strBody);
        p.size       = valueOf (state, ParamIDs::strSize);
        p.brightness = valueOf (state, ParamIDs::strBright);
        const float section = valueOf (state, ParamIDs::strSection);
        const int players = section < 0.08f ? 1 : section <= 0.5f ? 2 : 4;

        constexpr float lowHz = 50.0f, highHz = 12000.0f, mostDb = 12.0f;
        const auto all = getLocalBounds().toFloat();
        const auto plot = all.withTrimmedTop (14.0f).withTrimmedBottom (22.0f);
        const auto xOf = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / lowHz) / std::log (highHz / lowHz); };
        g.fillAll (Colours::well);
        for (const float hz : { 100.0f, 300.0f, 1000.0f, 3000.0f })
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
            const float y = plot.getY() + (mostDb - juce::jlimit (-mostDb, mostDb, dsp::StringBody::responseDb (p, hz))) / (2.0f * mostDb) * plot.getHeight();
            if (i == 0) curve.startNewSubPath (xOf (hz), y); else curve.lineTo (xOf (hz), y);
        }
        g.setColour (Colours::print);
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
        print (g, juce::String (players) + (players == 1 ? " player" : " players"), all.getRight() - 10.0f, 19.0f, letters (Size::small), Colours::soft, Align::right);      // (where every one of these curves has come down)
    }

private:
    APVTS& state;
    std::vector<juce::RangedAudioParameter*> watched;
    float lastSum = -1.0f;
};

//==============================================================================
InstrumentPanel::InstrumentPanel (JousimiesProcessor& p) : processor (p), state (p.getState())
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
    heldOnly[0] = &singers.choice (state,  40, 136, 96, voiceConsonant, "Starts with", "A consonant at the start of every note: D and a short O make \"Doh\", H and E to I \"Hey\". A chant has its own");
    heldOnly[1] = &singers.fine (state,  { 144, 136, 88, Grid::named }, voiceConStrength, "Strength", "How hard that consonant is spoken");
    menOrWomen = &singers.choice (state, 240, 136, 96, voiceGender, "Voices", "Who sings: men, women, both on every note, or men at the bottom of the keyboard and women higher up");
    people[3] = &singers.choice (state, 344, 136, 96, voiceQuality, "Quality", "How much of the computer the singers may use: up to three on a note, up to four, or up to six with denser air");
    chant = &singers.add<ChantPicker> ({ 40, 192, 192, 74 }, state);
    chantPace   = &singers.choice (state, 240, 192, 96, voiceChantPace, "Pace", "When the second syllable comes: freely, as a choir sings the word, or on the beat, in time with the song");
    chantLength = &singers.fine (state, { 344, 192, 96, Grid::named }, voiceChantLength, "Length", "How long a syllable lasts. At the top the last one lasts as long as the key");
    auto& keys = singers.add<Page> (kWindow);
    keys.word (240, 257, "Each key");
    keys.choice (state, 304, 240, 136, voiceChantKeys, {}, "What a key sings: a whole chant, or one syllable of it. The next key sings the next one of the verse");
    chantKeys = &keys;
    auto& speaks = singers.lamp (state, 0, 185, voiceRobot, "Robot", "A machine speaks the chants, hard and buzzing: always exact, always the same. Section brings in a deeper voice below it");
    speaks.setTopLeftPosition (232 - speaks.getWidth(), 185);
    robot = &speaks;
    singers.knob (state,  80, 304, voiceSingers, "Singers", "How many sing a note, from one to six. Each has a tuning, a vibrato and a timing of their own");
    singers.knob (state, 160, 304, voiceEffort,  "Effort",  "How hard they sing: from a breathy whisper to a bright shout. Playing harder adds to it");
    people[0] = &singers.knob (state, 240, 304, voiceBreath,  "Breath",  "The air in the voices, a little more of it at the start of every note");
    people[1] = &singers.knob (state, 320, 304, voiceHuman,   "Human",   "How loose the group is: its tuning, who comes in early or late, the scoop up into a note");
    people[2] = variety   = &singers.knob (state, 400, 304, voiceVibVar,    "Variety",   "How unlike each other the vibratos of the singers are. At zero they all share one");
    people[4] = voiceKind = &singers.knob (state, 400, 304, voiceType,      "Voice type", "Who sings the chant: whoever is at home on the key, or one kind of voice from bass to soprano");
    singers.knob (state,  80, 408, voiceSize,    "Size",    "The size of the singers: large and dark, men, mixed, women, children");
    singers.knob (state, 160, 408, voiceMouth,   "Mouth",   "How far the mouths are open: covered, natural, or wide open, louder and clearer");
    singers.knob (state, 240, 408, voiceSection, "Section", "How many more singers stand behind the others. No two of them quite agree, and that is what makes a choir");
    singers.knob (state, 320, 408, voiceStage,   "Stage",   "Where you hear the singers from. Close by, or at their places on a stage, wide and with the room around them");
    people[5] = folds = &singers.knob (state, 400, 408, voiceRegister, "Register", "How the voice is made: full from the chest, light from the head, airy, a whistle, or a creak");
    nose = &singers.knob (state, 400, 408, voiceNose,    "Nose",    "How much of the voice comes through the nose. The vowel MM and a note that starts with M or N go there by themselves");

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
    showChant (choir == 1);
    acousticView->tick();
}

/** The syllable that sounds, and which of the settings beside the chant are heard. */
void InstrumentPanel::showChant (bool singersPlay)
{
    const auto& engine = processor.getEngine();
    chant->setSung (processor.getNumActiveVoices() > 0 && engine.getTurnNow() == 0 ? engine.getSyllableNow() : -1);
    const int  which   = choiceOf (state, ParamIDs::voiceChant);
    const bool chants  = singersPlay && which > 0, takesTurns = choiceOf (state, ParamIDs::bowOn) == 1;      // (the notes of a phrase sing one syllable each)
    bool two = false, ends = false;                                                                        // (one of the words of the verse has two syllables; one of them is a word, and not a vowel that lasts as long as its key)
    for (int i = 0; chants && i < dsp::ChantVerse::kMost; ++i)
        if (const int word = juce::jmin (choiceOf (state, ParamIDs::voiceChantAt (i).toRawUTF8()), dsp::kNumChants); word > 0)
        {
            two  = two || dsp::kChants[word - 1].split > 0;
            ends = ends || ! dsp::isHeldVowel (word);
        }
    grey (*chantLength, ! ends);
    grey (*chantKeys,   ! two || takesTurns);
    grey (*chantPace,   ! two || takesTurns || choiceOf (state, ParamIDs::voiceChantKeys) == 1);
    grey (*robot, ! chants);
    voiceKind->setVisible (chants);              // (the vibrato of a chant is that of its singer, and its nose opens where the word wants it)
    variety->setVisible (! chants);
    folds->setVisible (chants);
    nose->setVisible (! chants);
    const bool speaks = chants && choiceOf (state, ParamIDs::voiceRobot) == 1;
    for (auto* c : people) grey (*c, ! singersPlay || speaks);
    for (auto* c : heldOnly) grey (*c, chants || ! singersPlay);
    grey (*nose, ! singersPlay);
    grey (*menOrWomen, ! singersPlay || (chants && ! speaks && choiceOf (state, ParamIDs::voiceType) > 0));
}

} // namespace jousimies
