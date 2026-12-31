/*
  ==============================================================================
    Jousimies - PluginProcessor.h

    JUCE AudioProcessor wrapper around the host-independent JousimiesEngine.
    Freeware: no copy protection, no activation, no network access, no
    telemetry. The plugin never opens a socket or touches the internet.
  ==============================================================================
*/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../DSP/JousimiesEngine.h"
#include "../DSP/BowshotsMidi.h"
#include "../DSP/ChantScore.h"
#include "../DSP/AcousticScore.h"
#include <functional>
#include "../Midi/MidiExpressionRouter.h"
#include "Parameters.h"
#include "PresetManager.h"
#include "ControllerMap.h"

namespace jousimies
{

class JousimiesProcessor : public juce::AudioProcessor, private juce::ValueTree::Listener
{
public:
    JousimiesProcessor();
    ~JousimiesProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return "Jousimies"; }
    bool acceptsMidi() const override                   { return true; }
    bool producesMidi() const override                  { return false; }
    bool isMidiEffect() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 8.0; }

    // Factory + user presets are exposed to the host as programs.
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState& getState() noexcept     { return apvts; }
    PresetManager& getPresetManager() noexcept                  { return presetManager; }

    bool isStandalone() const noexcept                          { return wrapperType == wrapperType_Standalone; }

    // ---- The keyboard in the window --------------------------------------------------
    /** Notes played in the window, with the mouse or (standalone app) on the computer's keyboard. Message thread. */
    void pressKey (int note, float velocity) noexcept;
    void releaseKey (int note) noexcept;
    /** The keys that are down or sound at this moment, those of a Bowshots phrase too (any thread). */
    bool isKeySounding (int note) const noexcept                { return ((keysDown[(size_t) note >> 5].load() | keysHeard[(size_t) note >> 5].load()) >> (note & 31) & 1u) != 0; }
    /** For wrappers that own their voices: a key of theirs went down or up. */
    void showKey (int note, bool isDown) noexcept;
    /** Set by a wrapper whose host plays such notes itself, so that it can record them (FL Studio). A velocity of 0 lets go. */
    std::function<void (int note, float velocity)> playThroughHost;
    /** Holds up to four keys for so many beats, to hear a preset by (nothing while the song plays). No host sees or records
        them. None: lets go. Message thread. */
    void tryKeys (std::initializer_list<int> notes, float beats = 0.0f) noexcept;
    bool isTrying() const noexcept                              { return trying.load() || tryRequest.load() != 0; }
    bool isSongPlaying() const noexcept                         { return songPlays.load(); }
    /** Somebody holds a key, here or in the host (any thread). */
    bool isAnyKeyDown() const noexcept                          { for (const auto& k : keysDown) if (k.load() != 0) return true; return false; }
    /** The page the window was left on: a new one opens on the Browser. Not kept with the project. */
    int  getWindowPage() const noexcept                         { return windowPage; }
    void setWindowPage (int page) noexcept                      { windowPage = page; }

    /** Whether the window shows its keyboard: kept with the project, not with a preset. */
    bool isKeyboardShown() const noexcept                       { return keyboardShown.load(); }
    void setKeyboardShown (bool shouldBeShown) noexcept         { keyboardShown.store (shouldBeShown); }

    // ---- MIDI controllers (standalone app; in a host they are the host's) ------------
    /** What links their knobs to controls, or nullptr in a host. */
    ControllerMap* getControllerMap() noexcept                  { return controllers.get(); }
    /** Another number after every message that has come in from outside (any thread). */
    uint32_t getMidiCount() const noexcept                      { return midiCount.load(); }
    /** The controllers that are plugged in, whether each is listened to, and whether it could be opened (Windows lends one
        to a single program at a time). Set by the app, like the switch for one of them. Message thread. */
    struct ControllerPort { juce::String id, name; bool wanted = false, open = false; };
    std::function<std::vector<ControllerPort>()> getControllerPorts;
    std::function<void (const juce::String& id, bool listen)> setControllerPort;

    /** Thread-safe: requested from the UI, executed on the audio thread. */
    void requestPanic() noexcept                                { panicRequested.store (true); }
    int  getNumActiveVoices() const noexcept                    { return activeVoices.load(); }
    int  getGateStep() const noexcept                           { return gateStep.load(); }
    float getVowelMorph() const noexcept                        { return vowelMorph.load(); }
    /** The highest peak of the output since this was last asked (1.0 is 0 dB). */
    float takeOutputPeak() noexcept                             { return outputPeak.exchange (0.0f); }
    float takePadPeak() noexcept                                { return padPeak.exchange (0.0f); }        // the same for the sky behind the pad

    // ---- Bowshots ------------------------------------------------------------------
    /** Play / Pause / Stop with no key held (0 stop, 1 play, 2 pause). */
    void  requestBowshotsDeck (int deck) noexcept               { bowDeckRequest.store (deck); }
    int   getBowshotsDeck() const noexcept                      { return bowDeck.load(); }
    /** Beats into the pass that plays now, or -1. */
    float getBowshotsPosition() const noexcept                  { return bowPosition.load(); }
    int   getBowshotsRootPc() const noexcept                    { return bowRootPc.load(); }
    int   getBowshotsPass() const noexcept                      { return bowPass.load(); }
    int   getBowshotsChordMinor() const noexcept                { return bowMinor.load(); }
    double getHostBpm() const noexcept                          { return hostBpm.load(); }
    /** Current parameter values (thread-safe: atomics only), e.g. for Save as MIDI. */
    void  readParameters (dsp::EngineParameters& out) const noexcept { params.read (out); }

    // ---- The words of the chants ---------------------------------------------------
    /** What notes of that colour (0..15, or that MIDI channel, counted from 1), or notes after that low key, sing: "3 Caeli". Nothing
        where the words are not chosen that way. */
    juce::String getWordFor (dsp::WordsBy, int place) const;
    /** How the notes of a colour (0..15) are played while Intelligent strings are on, for a host that shows the names of its
        note colours: "Auto", "Pizzicato" and so on. Otherwise nothing. */
    juce::String getLaneFor (int colour) const;
    /** What such a host shows for a colour: its word, its lane, or both. */
    juce::String getColourName (int colour) const;
    /** Another number whenever one of these names has changed, for a host that shows them. */
    int  getWordsStamp() const noexcept;
    /** Seventeen bars that show what Intelligent strings read, for the colours as they are set (see AcousticScore.h). */
    std::vector<dsp::BowMidiEvent> getStrokeScore() const;
    /** The stroke that sounds now in a note colour (0..15), as a dsp::AcousticArticulation, or -1 while none of its notes sounds. */
    int  getStrokeNow (int colour) const noexcept               { return engine.getStrokeNow (colour); }
    /** The host is FL Studio, where every note has a colour (its VST wrapper hands it on as a MIDI channel). */
    bool hasNoteColours() const                                 { return sendToPianoRoll != nullptr || hostType.isFruityLoops(); }
    /** A key by the name the host calls it: middle C is C5 in FL Studio, C3 in Ableton Live or Cubase, C4 elsewhere. */
    juce::String getNoteName (int note) const;
    /** Four bars for four voices with these words, to begin an arrangement with (see ChantScore.h). */
    std::vector<dsp::BowMidiEvent> getChantScore() const;
    /** Lets the word in that place be heard, on the key that was played last (thread-safe). */
    void hearWord (int place) noexcept                          { wordToHear.store (place); }
    /** Which syllables of the word in that place sound now (0 none, 1, 2, or 3 both), and the place that a low key has called for. */
    int  getSungNow (int place) const noexcept                  { return engine.getSungNow (place); }
    int  getWordCalled() const noexcept                         { return engine.getWordCalled(); }

    // ---- FX suite ------------------------------------------------------------------
    /** The effect order, packed (dsp::fx::packOrder). Stored in the project and in presets. */
    uint32_t getFxOrder() const noexcept                        { return fxOrder.load(); }
    void     setFxOrder (uint32_t packed);                      // message thread
    const dsp::fx::Compressor& getCompressor() const noexcept   { return engine.getCompressor(); }
    void     setCompressorSolo (int band) noexcept              { engine.setCompressorSolo (band); }

    /** Post-FX output for the EQ's live spectrum: copies the newest n samples (mono). */
    void copySpectrumInput (float* dest, int n) const noexcept;
    static constexpr int kScopeSize = 4096;

    //==============================================================================
    // For wrappers that are not JUCE plugin formats: the native FL Studio plugin (Source/FL).
    // They own the voices and drive the engine directly, from their render callback and under
    // their own lock, instead of calling processBlock:
    //   beginExternalBlock() -> engine note / expression calls -> engine.render() -> endExternalBlock()
    void beginExternalBlock (double bpm, double ppq, bool isPlaying) noexcept  { startBlock (bpm, ppq, isPlaying); }
    void endExternalBlock (const float* left, const float* right, int numSamples) noexcept { finishBlock (left, right, numSamples); }
    dsp::JousimiesEngine& getEngine() noexcept                  { return engine; }
    /** Controller messages from a live MIDI input (mod wheel, MPE setup ...). Notes do not come this way. */
    void handleExternalMidi (const juce::MidiMessage& m) noexcept { router.handle (m, true); }      // (FL Studio's controllers belong to no colour of notes: all of them hear a wheel)

    /** Set by a wrapper whose host can take notes into its own sequencer (FL Studio's piano roll).
        Bowshots shows a "TO PIANO ROLL" button when it is set. Message thread. */
    std::function<bool (const std::vector<dsp::BowMidiEvent>&)> sendToPianoRoll;

    /** Set by a wrapper whose host has its own menu for a parameter that JUCE does not know of
        (FL Studio's native plugins: Edit events, Create automation clip, Link to controller ...).
        `hostParameterMenu` lists the entries for one parameter; `hostParameterMenuChosen` tells
        the host which one was picked (its place in that list). Message thread. */
    struct HostMenuItem { juce::String text; bool enabled = true, ticked = false, separator = false; };
    std::function<std::vector<HostMenuItem> (int parameterIndex)> hostParameterMenu;
    std::function<void (int parameterIndex, int item)> hostParameterMenuChosen;

    static constexpr const char* kVersionString = "1.3.0";
    static constexpr const char* kWebsite = "eetusalin.fi";   // the owner's: a link on the About page (none while this is empty)
    static constexpr const char* kFxOrderProperty = "fxOrder";
    static constexpr const char* kCutoffHomeProperty = PresetManager::kCutoffHome;

private:
    juce::AudioProcessorValueTreeState apvts;
    std::unique_ptr<ControllerMap> controllers;
    ParameterReader params;
    PresetManager presetManager;

    const juce::PluginHostType hostType;
    dsp::JousimiesEngine engine;
    dsp::EngineParameters engineParams;
    MidiExpressionRouter router { engine };

    std::atomic<bool> panicRequested { false }, verseBegins { false };
    std::atomic<int>  activeVoices { 0 }, gateStep { 0 };
    std::atomic<float> vowelMorph { 0.5f }, outputPeak { 0.0f }, padPeak { 0.0f };
    std::atomic<int>  bowDeckRequest { -1 }, bowDeck { 0 }, bowRootPc { 9 }, bowMinor { -1 }, bowPass { -1 }, wordToHear { -1 };
    std::atomic<float> bowPosition { -1.0f };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<float> cutoffHome { 0.0f };                 // where the sound that was loaded has Cutoff (dsp::NoteFilter)
    std::atomic<uint32_t> fxOrder { dsp::fx::packOrder (dsp::fx::kFxDefault) };
    bool snapParameters = true;

    // A key of the window: how often it has been pressed (from bit 8 on), whether it is down (bit 7), how hard (bits 0 to 6).
    // So a press that is over before the next block is played all the same, and nothing hangs or piles up while no block comes.
    std::array<std::atomic<uint32_t>, 128> windowKeys {};
    std::array<uint32_t, 128> windowPresses {};                 // audio thread: the presses that have been played ..
    std::array<bool, 128> windowPlays {};                       // .. and which of them still are
    std::array<std::atomic<uint32_t>, 4> keysDown {}, keysHeard {};
    std::atomic<bool> keyboardShown { false }, trying { false }, songPlays { false };
    std::atomic<uint64_t> tryRequest { 0 };                     // notes in the lower half (255: none), beats times 16 above them, bit 63: there is one
    int windowPage = 3;
    std::atomic<uint32_t> midiCount { 0 };

    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    void startBlock (double bpm, double ppq, bool isPlaying) noexcept;
    void playWindowKeys() noexcept;
    void handleMidi (const juce::MidiMessage&) noexcept;
    void finishBlock (const float* left, const float* right, int numSamples) noexcept;
    void syncFxOrderFromState();
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override { syncFxOrderFromState(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JousimiesProcessor)
};

} // namespace jousimies
