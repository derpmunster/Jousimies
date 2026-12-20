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
#include "../Midi/MidiExpressionRouter.h"
#include "Parameters.h"
#include "PresetManager.h"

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

    /** Thread-safe: requested from the UI, executed on the audio thread. */
    void requestPanic() noexcept                                { panicRequested.store (true); }
    int  getNumActiveVoices() const noexcept                    { return activeVoices.load(); }
    int  getGateStep() const noexcept                           { return gateStep.load(); }
    float getVowelMorph() const noexcept                        { return vowelMorph.load(); }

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

    // ---- FX suite ------------------------------------------------------------------
    /** The effect order, packed (dsp::fx::packOrder). Stored in the project and in presets. */
    uint32_t getFxOrder() const noexcept                        { return fxOrder.load(); }
    void     setFxOrder (uint32_t packed);                      // message thread
    const dsp::fx::Compressor& getCompressor() const noexcept   { return engine.getCompressor(); }
    void     setCompressorSolo (int band) noexcept              { engine.setCompressorSolo (band); }

    /** Post-FX output for the EQ's live spectrum: copies the newest n samples (mono). */
    void copySpectrumInput (float* dest, int n) const noexcept;
    static constexpr int kScopeSize = 4096;

    static constexpr const char* kVersionString = "0.3.0 (Stage 2)";
    static constexpr const char* kFxOrderProperty = "fxOrder";

private:
    juce::AudioProcessorValueTreeState apvts;
    ParameterReader params;
    PresetManager presetManager;

    dsp::JousimiesEngine engine;
    dsp::EngineParameters engineParams;
    MidiExpressionRouter router { engine };

    std::atomic<bool> panicRequested { false };
    std::atomic<int>  activeVoices { 0 }, gateStep { 0 };
    std::atomic<float> vowelMorph { 0.5f };
    std::atomic<int>  bowDeckRequest { -1 }, bowDeck { 0 }, bowRootPc { 9 }, bowMinor { -1 }, bowPass { -1 };
    std::atomic<float> bowPosition { -1.0f };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<uint32_t> fxOrder { dsp::fx::packOrder (dsp::fx::kFxDefault) };
    bool snapParameters = true;

    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    void syncFxOrderFromState();
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override { syncFxOrderFromState(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JousimiesProcessor)
};

} // namespace jousimies
