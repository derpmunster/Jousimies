/*
  ==============================================================================
    Jousimies - KeyboardView.h

    The keyboard under the pages, there when it is wanted: the 88 keys of a piano.
    They are played with the mouse or by touch, and a key is gold while it is held
    or sounds, whoever plays it: the mouse, a controller, the song, or a phrase of
    Bowshots.

    A key plays the harder the lower on it one clicks, and drawing the mouse along
    the keys plays them in turn.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class KeyboardView : public juce::Component, public juce::TooltipClient
{
public:
    explicit KeyboardView (JousimiesProcessor&);
    ~KeyboardView() override                    { letGoOfAll(); }

    static constexpr int height = 128;          // of the strip that the window gets for it

    /** Where the computer's keyboard plays (the note of its Z), for the letters on the keys; -1 where it does not. */
    void setLetters (int firstNote);
    /** Asks what sounds, and draws the keys that have changed. */
    void tick();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void visibilityChanged() override           { if (! isVisible()) letGoOfAll(); }
    /** Nothing, but where a low key calls for a word of a chant: that word. */
    juce::String getTooltip() override;

private:
    static constexpr int kLowest = 21, kHighest = 108, kWhites = 52;       // A0 to C8, as on a piano
    static constexpr int kFingers = 10;
    static constexpr float kTop = 14.0f, kLong = 100.0f, kShort = 62.0f;

    static bool isBlack (int note) noexcept     { return ((0x54A >> (note % 12)) & 1) != 0; }
    static juce::Rectangle<float> placeOf (int note);
    static int noteAt (juce::Point<float>);
    static float hardness (int note, juce::Point<float>);
    void moveFinger (int finger, int note, float velocity);
    void letGoOfAll();
    void drawKey (juce::Graphics&, int note) const;

    JousimiesProcessor& processor;
    std::array<int, kFingers> fingers;          // the key under each finger (the mouse is the first), or -1
    std::array<bool, 128> lit {};
    int lettersFrom = -1;
};

} // namespace jousimies
