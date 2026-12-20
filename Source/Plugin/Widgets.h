/*
  ==============================================================================
    Jousimies - Widgets.h

    The small building blocks every page uses: knob, choice box, toggle and
    titled panel, each attached to one parameter. Implemented in
    PluginEditor.cpp.
  ==============================================================================
*/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "JousimiesLookAndFeel.h"

namespace jousimies
{

inline juce::Font captionFont (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor (0.08f);
}

inline void styleCombo (juce::ComboBox& b)
{
    b.setJustificationType (juce::Justification::centred);
    b.setColour (juce::ComboBox::backgroundColourId, Colours::background);
}

/** Sets a parameter from the UI as one undoable host gesture. */
inline void setParameterValue (juce::AudioProcessorValueTreeState& state, const juce::String& id, float realValue)
{
    if (auto* p = state.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

using APVTS = juce::AudioProcessorValueTreeState;

/** Rotary knob + caption + value read-out, attached to one parameter. */
class Knob : public juce::Component
{
public:
    Knob (APVTS& state, const juce::String& paramID, const juce::String& caption, bool large);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::Slider slider;
    juce::String caption;
    bool large;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

/** Small caption + combo box attached to a choice parameter. */
class ChoiceBox : public juce::Component
{
public:
    ChoiceBox (APVTS& state, const juce::String& paramID, const juce::String& caption);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::ComboBox box;
    juce::String caption;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

/** Toggle attached to a bool parameter. */
class Toggle : public juce::Component
{
public:
    Toggle (APVTS& state, const juce::String& paramID, const juce::String& caption);
    void resized() override { button.setBounds (getLocalBounds()); }

private:
    juce::ToggleButton button;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** A titled panel that owns its child widgets; layout is done by the editor. */
class Panel : public juce::Component
{
public:
    explicit Panel (const juce::String& panelTitle) : title (panelTitle) {}
    void paint (juce::Graphics&) override;

    template <typename T, typename... Args>
    T& add (Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto& ref = *c;
        addAndMakeVisible (ref);
        owned.push_back (std::move (c));
        return ref;
    }

    juce::Rectangle<int> content() const { return getLocalBounds().reduced (8, 0).withTrimmedTop (24).withTrimmedBottom (6); }

private:
    juce::String title;
    std::vector<std::unique_ptr<juce::Component>> owned;
};

} // namespace jousimies
