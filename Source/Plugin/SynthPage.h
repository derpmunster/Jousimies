/*
  ==============================================================================
    Jousimies - SynthPage.h

    The page a sound is made on. It reads from left to right as the sound goes:

      the instrument (Strings, Acoustic, Voices), the pad that mixes it, the eight
      main knobs and the envelopes;
      then what shapes the tone: vowels, grains, filter, ensemble, output;
      then what moves it: two LFOs, modulation, touch, trance gate and Bowshots.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class EnvelopeEditor;
class InstrumentPanel;
class WordsView;
class NorthernLights;

/** The pad: ensemble or grains from left to right, strings or voices from bottom to top. */
class XYPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit XYPad (APVTS& state);
    ~XYPad() override;
    /** What modulation adds to both ways at this moment: the gold point stands where the sound is. peak: the level, for the sky. */
    void tick (float addedX, float addedY, float peak);
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void setFromMouse (juce::Point<float>);
    juce::Rectangle<float> field() const        { return getLocalBounds().toFloat().withTrimmedTop (48.0f).withTrimmedBottom (24.0f); }

    juce::RangedAudioParameter &px, &py, &choirOn, &choirEngine, &stringEngine;
    float lastSum = -1.0f, addX = 0.0f, addY = 0.0f;
    bool held = false;
    std::unique_ptr<NorthernLights> sky;        // behind it, in the Scene
};

/** The sixteen steps of the trance gate: drag a bar to set how loud a step is, or draw across them. */
class GateGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GateGrid (APVTS& state);
    void tick (int playingStep);                 // -1 while nothing sounds
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> bar (int step) const;
    int stepAt (float x) const;
    void draw (juce::Point<float>);

    std::array<juce::RangedAudioParameter*, dsp::kGateMaxSteps> steps {};
    juce::RangedAudioParameter &numSteps, &gateOn;
    std::array<bool, dsp::kGateMaxSteps> inGesture {};
    ValueLabel label;
    float lastSum = -1.0f;
    int playing = -1;
};

//==============================================================================
class SynthPage : public Page, private juce::Timer
{
public:
    explicit SynthPage (JousimiesProcessor&);
    ~SynthPage() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void showModulation();                       // the gold arcs, the point on the pad
    void applyGatePattern (int index);           // index == kNumGatePatterns: a random one

    JousimiesProcessor& processor;
    APVTS& state;
    InstrumentPanel* instrument = nullptr;
    EnvelopeEditor* envelopes = nullptr;
    XYPad* pad = nullptr;
    GateGrid* gateGrid = nullptr;
    PhrasePicker* phrase = nullptr;
    Knob *cutoff = nullptr, *resonance = nullptr, *volume = nullptr, *drift = nullptr, *vowelMorph = nullptr, *granular = nullptr, *ensemble = nullptr;
    std::array<Knob*, 2> lfoSpeed {};
    std::array<Choice*, 2> lfoDivision {};
    std::array<FineSetting*, dsp::kNumModSlots> modAmount {};
    Page *vowels = nullptr, *gate = nullptr, *bowshots = nullptr;      // greyed while they are not heard
    Page *singing = nullptr;                                            // what only the singers of the Voices engine have
    Page *chosenVowels = nullptr;                                       // what chooses the vowel. A chant brings its own: then the words stand in its place
    WordsView *chantWords = nullptr;
    int vowelSection = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthPage)
};

} // namespace jousimies
