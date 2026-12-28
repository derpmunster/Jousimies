/*
  ==============================================================================
    Jousimies - PluginProcessor.cpp
  ==============================================================================
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace jousimies
{

JousimiesProcessor::JousimiesProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "JousimiesState", createParameterLayout()),
      params (apvts),
      presetManager (apvts)
{
    apvts.state.setProperty (kFxOrderProperty, (int) dsp::fx::packOrder (dsp::fx::kFxDefault), nullptr);
    apvts.state.addListener (this);
    if (isStandalone())
        controllers = std::make_unique<ControllerMap> (apvts, PresetManager::getUserFolder().getChildFile ("Controllers.txt"));

    presetManager.onLoaded = [this] { verseBegins.store (true); };

    // Sound great out of the box: start on the first factory preset.
    {
        int first = 0;
        const auto& all = presetManager.getPresets();
        for (int i = 0; i < all.size(); ++i)
            if (all.getReference (i).isFactory && all.getReference (i).name == "Solina Strings 77") { first = i; break; }
        presetManager.loadPreset (first);
    }
}

JousimiesProcessor::~JousimiesProcessor()
{
    apvts.state.removeListener (this);
}

void JousimiesProcessor::setFxOrder (uint32_t packed)
{
    const auto order = dsp::fx::unpackOrder (packed);
    apvts.state.setProperty (kFxOrderProperty, (int) dsp::fx::packOrder (order), nullptr);   // -> listener -> atomic
}

void JousimiesProcessor::syncFxOrderFromState()
{
    const int v = apvts.state.getProperty (kFxOrderProperty, (int) dsp::fx::packOrder (dsp::fx::kFxDefault));
    fxOrder.store (dsp::fx::packOrder (dsp::fx::unpackOrder ((uint32_t) v)));
}

void JousimiesProcessor::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property)
{
    if (tree == apvts.state && property == juce::Identifier (kFxOrderProperty))
        syncFxOrderFromState();
    if (tree == apvts.state && property == juce::Identifier (kCutoffHomeProperty))
        cutoffHome.store (PresetManager::soundHertz ((double) tree.getProperty (property)));
}

void JousimiesProcessor::copySpectrumInput (float* dest, int n) const noexcept
{
    n = juce::jmin (n, kScopeSize);
    const int w = scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        dest[i] = scope[(size_t) ((w - n + i + kScopeSize) % kScopeSize)];
}

//==============================================================================
void JousimiesProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    engine.prepare (sampleRate);
    engine.reset();
    setLatencySamples (engine.getLatencySamples());
    snapParameters = true;
    for (auto& k : keysDown) k = 0;                             // (nothing sounds any more)
    windowPlays.fill (false);
}

bool JousimiesProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void JousimiesProcessor::startBlock (double bpm, double ppq, bool isPlaying) noexcept
{
    if (! std::isfinite (bpm)) bpm = 120.0;                // (a host that has lost its tempo or its place in the song:
    if (! std::isfinite (ppq)) ppq = 0.0;                  //  as if it had given none)

    const int hears = wordToHear.exchange (-1);            // (asked before the settings are read, so that it is the word that has just been chosen)

    const uint64_t tryNow = tryRequest.exchange (0);       // (so is this)

    // ---- Parameters ----------------------------------------------------------------
    params.read (engineParams);
    engineParams.fx.order = fxOrder.load();
    engineParams.engineA.cutoffHomeHz = cutoffHome.load();
    engine.setParameters (engineParams, snapParameters);
    snapParameters = false;
    // (where the MIDI channel of a note says which word it sings, or how Intelligent strings play it, the channels have
    // no other meaning: MPE rests)
    const bool byChannel = (params.wordsBy() == dsp::WordsBy::colour && params.verse().count > 0) || params.readsNotes();
    router.configure (params.mpeEnabled() && ! byChannel, params.perNoteBendRange(), params.masterBendRange());

    if (panicRequested.exchange (false))
    {
        router.panic();
        for (auto& k : keysDown) k = 0;
    }
    if (verseBegins.exchange (false))
        engine.beginVerse();
    if (hears >= 0)
        engine.hearWord (hears);

    if (const int deck = bowDeckRequest.exchange (-1); deck >= 0)
        engine.setBowshotsDeck (deck);

    // ---- Host tempo / position (LFO sync, trance gate, Bowshots) -------------------
    engine.setTransport (bpm, ppq, isPlaying);
    hostBpm.store (bpm);
    songPlays.store (isPlaying);
    if (tryNow != 0)
    {
        int notes[4], count = 0;
        for (int i = 0; i < 4; ++i)
            if (const int note = (int) (tryNow >> (8 * i) & 0xffu); note < 128) notes[count++] = note;
        engine.tryKeys (notes, count, (float) (tryNow >> 32 & 0xffffu) / 16.0f * 60.0f / (float) juce::jlimit (20.0, 999.0, bpm));
    }
    trying.store (engine.isTrying());
}

juce::String JousimiesProcessor::getWordFor (dsp::WordsBy by, int place) const
{
    const auto verse = params.verse();
    if (verse.count == 0 || by != params.wordsBy() || place < 0 || place >= dsp::ChantVerse::kMost) return {};
    return juce::String (place + 1) + " " + juce::String::fromUTF8 (dsp::kChants[verse.word[verse.in (place)] - 1].name);
}

std::vector<dsp::BowMidiEvent> JousimiesProcessor::getChantScore() const
{
    return dsp::chantScore (params.verse(), params.wordsBy(), apvts.getRawParameterValue (ParamIDs::voiceChantKeys)->load() > 0.5f);
}

juce::String JousimiesProcessor::getNoteName (int note) const
{
    const auto& h = hostType;
    const int octave = hasNoteColours() ? 5
                     : h.isAbletonLive() || h.isBitwigStudio() || h.isSteinberg() || h.isLogic() || h.isGarageBand() || h.isMainStage() || h.isStudioOne() || h.isProTools() ? 3 : 4;
    return juce::MidiMessage::getMidiNoteName (note, true, true, octave);
}

juce::String JousimiesProcessor::getLaneFor (int colour) const
{
    if (! params.readsNotes() || colour < 0 || colour >= dsp::ReadingParams::kColours) return {};
    return dsp::kStrokeLaneNames[params.laneOf (colour)];
}

juce::String JousimiesProcessor::getColourName (int colour) const
{
    const auto word = getWordFor (dsp::WordsBy::colour, colour), lane = getLaneFor (colour);
    return word.isEmpty() ? lane : lane.isEmpty() ? word : word + ", " + lane;
}

std::vector<dsp::BowMidiEvent> JousimiesProcessor::getStrokeScore() const
{
    int lanes[dsp::ReadingParams::kColours];
    for (int i = 0; i < dsp::ReadingParams::kColours; ++i) lanes[i] = params.laneOf (i);
    return dsp::strokeScore (lanes);
}

int JousimiesProcessor::getWordsStamp() const noexcept
{
    // (the lanes of Intelligent strings first: 0 while they are off, as it was before there were any)
    int lanes = 0;
    if (params.readsNotes())
    {
        lanes = 1;
        for (int i = 0; i < dsp::ReadingParams::kColours; ++i) lanes = lanes * 31 + params.laneOf (i) + 1;
    }
    const auto verse = params.verse();
    const auto by = params.wordsBy();
    if (verse.count == 0 || by == dsp::WordsBy::turn) return lanes;
    int stamp = (int) by;
    for (int i = 0; i < verse.count; ++i) stamp = stamp * 31 + verse.word[i] * 16 + verse.turn[i] + 1;
    return stamp * 31 + lanes;
}

void JousimiesProcessor::pressKey (int note, float velocity) noexcept
{
    if (note < 0 || note > 127) return;
    if (playThroughHost) { playThroughHost (note, velocity); return; }
    const auto hard = (uint32_t) juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f));
    auto& key = windowKeys[(size_t) note];
    key.store ((((key.load() >> 8) + 1u) << 8) | 0x80u | hard);
}

void JousimiesProcessor::releaseKey (int note) noexcept
{
    if (note < 0 || note > 127) return;
    if (playThroughHost) { playThroughHost (note, 0.0f); return; }
    windowKeys[(size_t) note].fetch_and (~0x80u);
}

void JousimiesProcessor::tryKeys (std::initializer_list<int> notes, float beats) noexcept
{
    uint64_t asked = (uint64_t) 1 << 63 | (uint64_t) juce::jlimit (0, 0xffff, juce::roundToInt (beats * 16.0f)) << 32 | 0xffffffffu;
    int at = 0;
    for (const int note : notes)
        if (at < 4 && note >= 0 && note < 128) { asked &= ~((uint64_t) 0xff << (8 * at)); asked |= (uint64_t) note << (8 * at++); }
    tryRequest.store (asked);
}

void JousimiesProcessor::playWindowKeys() noexcept
{
    for (int note = 0; note < 128; ++note)
    {
        const auto i = (size_t) note;
        const uint32_t key = windowKeys[i].load();
        const bool pressed = (key >> 8) != windowPresses[i], down = (key & 0x80u) != 0;
        if (windowPlays[i] && (pressed || ! down))
        {
            handleMidi (juce::MidiMessage::noteOff (1, note, 0.5f));
            windowPlays[i] = false;
        }
        if (pressed)                                            // (one that is already up again is let go in the next block)
        {
            handleMidi (juce::MidiMessage::noteOn (1, note, (juce::uint8) (key & 0x7Fu)));
            windowPresses[i] = key >> 8;
            windowPlays[i] = true;
        }
    }
}

void JousimiesProcessor::showKey (int note, bool isDown) noexcept
{
    if (note < 0 || note > 127) return;
    const uint32_t bit = 1u << (note & 31);
    if (isDown) keysDown[(size_t) note >> 5].fetch_or (bit); else keysDown[(size_t) note >> 5].fetch_and (~bit);
}

void JousimiesProcessor::handleMidi (const juce::MidiMessage& m) noexcept
{
    if (m.isNoteOnOrOff()) showKey (m.getNoteNumber(), m.isNoteOn());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) for (auto& k : keysDown) k = 0;
    router.handle (m);
}

void JousimiesProcessor::finishBlock (const float* left, const float* right, int numSamples) noexcept
{
    activeVoices.store (engine.getNumActiveVoices());
    gateStep.store (engine.getGateStep());
    vowelMorph.store (engine.getCurrentVowelMorph());
    bowPosition.store (engine.getBowshotsPosition());
    bowDeck.store (engine.getBowshotsDeck());
    bowRootPc.store (engine.getBowshotsRootPc());
    bowMinor.store (engine.getBowshotsChordMinor());
    bowPass.store ((int) std::min (2000000000L, engine.getBowshotsPass()));

    std::array<uint32_t, 4> heard {};                           // for the keyboard in the window
    for (const auto& v : engine.getVoices())
        if (v.isActive() && ! v.isReleasing())
            if (const int note = v.getNote(); note >= 0 && note < 128) heard[(size_t) note >> 5] |= 1u << (note & 31);
    for (size_t i = 0; i < heard.size(); ++i) keysHeard[i].store (heard[i]);

    // Feed the EQ's live spectrum (mono sum of the output).
    int w = scopeWrite.load (std::memory_order_relaxed);
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        scope[(size_t) w] = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
        w = (w + 1) % kScopeSize;
        peak = juce::jmax (peak, std::abs (left[i]), right != nullptr ? std::abs (right[i]) : 0.0f);
    }
    scopeWrite.store (w, std::memory_order_release);
    if (peak > outputPeak.load()) outputPeak.store (peak);
    if (peak > padPeak.load()) padPeak.store (peak);
}

void JousimiesProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 1 || numSamples == 0)
        return;

    {
        double bpm = 120.0, ppq = 0.0;
        bool isPlaying = false;
        if (auto* ph = getPlayHead())
        {
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm())         bpm = *b;
                if (auto q = pos->getPpqPosition()) ppq = *q;
                isPlaying = pos->getIsPlaying();
            }
        }
        startBlock (bpm, ppq, isPlaying);
    }

    // ---- Render, splitting the block at every MIDI event (sample accurate) ---------
    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    // Mono hosts: render stereo into a scratch area then fold down.
    float monoScratch[256];
    auto renderRange = [&] (int start, int end)
    {
        if (end <= start) return;
        if (right != nullptr)
        {
            engine.render (left + start, right + start, end - start);
        }
        else
        {
            for (int pos = start; pos < end; pos += 256)
            {
                const int n = std::min (256, end - pos);
                engine.render (left + pos, monoScratch, n);
                for (int i = 0; i < n; ++i)
                    left[pos + i] = 0.5f * (left[pos + i] + monoScratch[i]);
            }
        }
    };

    playWindowKeys();

    int cursor = 0;
    for (const auto meta : midi)
    {
        const int pos = juce::jlimit (0, numSamples, meta.samplePosition);
        renderRange (cursor, pos);
        cursor = pos;
        const auto message = meta.getMessage();
        midiCount.fetch_add (1);
        if (controllers == nullptr || ! controllers->takes (message)) handleMidi (message);
    }
    renderRange (cursor, numSamples);

    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    finishBlock (left, right, numSamples);
}

//==============================================================================
juce::AudioProcessorEditor* JousimiesProcessor::createEditor()
{
    return new JousimiesEditor (*this);
}

int JousimiesProcessor::getNumPrograms()
{
    return std::max (1, presetManager.getPresets().size());
}

int JousimiesProcessor::getCurrentProgram()
{
    return std::max (0, presetManager.getCurrentIndex());
}

void JousimiesProcessor::setCurrentProgram (int index)
{
    presetManager.loadPreset (index);
}

const juce::String JousimiesProcessor::getProgramName (int index)
{
    const auto& p = presetManager.getPresets();
    return juce::isPositiveAndBelow (index, p.size()) ? p[index].name : juce::String ("Init");
}

//==============================================================================
void JousimiesProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presetManager.getCurrentName(), nullptr);
    state.setProperty ("version", kVersionString, nullptr);
    state.setProperty ("keyboard", isKeyboardShown() ? 1 : 0, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void JousimiesProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            // A project can be damaged. A value that is no number is left out, so that its parameter gets
            // what it has when nothing is set: in the engine such a value would stay for good.
            auto stored = juce::ValueTree::fromXml (*xml);
            for (auto child : stored)
                if (child.hasProperty ("value") && ! std::isfinite ((float) child.getProperty ("value")))
                    child.removeProperty ("value", nullptr);

            if (stored.hasProperty ("keyboard")) setKeyboardShown ((int) stored.getProperty ("keyboard") != 0);     // (older projects say nothing of it)

            apvts.replaceState (stored);
            syncFxOrderFromState();

            // Where the preset had Cutoff. A project of 1.2.0 or before says nothing of it: its singers never heard the
            // knob, so it is where the project has it, and everything sounds as it did.
            float home = PresetManager::soundHertz ((double) stored.getProperty (kCutoffHomeProperty, 0.0));
            if (home <= 0.0f)
                home = PresetManager::soundHertz ((double) stored.getChildWithProperty ("id", ParamIDs::cutoff).getProperty ("value", 0.0));
            apvts.state.setProperty (kCutoffHomeProperty, home, nullptr);
            cutoffHome.store (home);

            // APVTS skips a parameter whose stored value equals its current *denormalised*
            // value. A bool set to e.g. 0.3 reads as "off" and so would keep its raw 0.3.
            // Push every stored value explicitly so the state comes back exactly.
            for (auto* param : getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                {
                    const auto child = apvts.state.getChildWithProperty ("id", ranged->getParameterID());
                    if (child.isValid() && child.hasProperty ("value"))
                        ranged->setValueNotifyingHost (ranged->convertTo0to1 ((float) child.getProperty ("value")));
                }
        }
}

} // namespace jousimies

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new jousimies::JousimiesProcessor();
}
