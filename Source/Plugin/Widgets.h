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

inline juce::Font captionFont (float size, bool bold = false) { return Fonts::caption (size, bold); }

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

/** Right-click on a control: the host's own menu for its parameter (FL Studio: Edit events,
    Create automation clip, Link to controller ...; VST3 hosts: theirs), then Reset to default. */
void showParameterMenu (juce::Component& control, juce::RangedAudioParameter& parameter);

/** A JUCE control whose right-click opens the parameter menu instead of moving the control. */
template <typename Control>
class WithParameterMenu : public Control
{
public:
    using Control::Control;

    void setMenuParameter (juce::RangedAudioParameter* p) noexcept { menuParameter = p; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        menuClick = menuParameter != nullptr && e.mods.isPopupMenu();
        if (menuClick) showParameterMenu (*this, *menuParameter); else Control::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! menuClick) Control::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! menuClick) Control::mouseUp (e); menuClick = false; }

private:
    juce::RangedAudioParameter* menuParameter = nullptr;
    bool menuClick = false;
};
using ParamSlider = WithParameterMenu<juce::Slider>;
using ParamCombo  = WithParameterMenu<juce::ComboBox>;
using ParamToggle = WithParameterMenu<juce::ToggleButton>;

/** Rotary knob + caption + value read-out, attached to one parameter. */
class Knob : public juce::Component
{
public:
    Knob (APVTS& state, const juce::String& paramID, const juce::String& caption, bool large);
    void resized() override;
    void paint (juce::Graphics&) override;
    void setTooltip (const juce::String& text) { slider.setTooltip (text + " (double-click to reset, click the number to type, right-click for the menu)"); }

private:
    ParamSlider slider;
    juce::String caption;
    bool large;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

/** A value to drag or type: a small caption over a boxed read-out. Drag up or down (Shift: fine
    steps), use the mouse wheel, double-click to type a value, Ctrl-click to reset. */
class NumberField : public juce::Component, public juce::SettableTooltipClient
{
public:
    NumberField (APVTS& state, const juce::String& paramID, const juce::String& caption);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::RangedAudioParameter& getParameter() noexcept { return param; }

private:
    juce::Rectangle<int> box() const { return getLocalBounds().withTrimmedTop (15); }
    void closeEditor (bool keep);

    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    juce::String caption;
    std::unique_ptr<juce::TextEditor> editor;
    float startValue = 0.0f;
    bool dragging = false, menuClick = false;
};

/** Small caption + combo box attached to a choice parameter. */
class ChoiceBox : public juce::Component
{
public:
    ChoiceBox (APVTS& state, const juce::String& paramID, const juce::String& caption);
    void resized() override;
    void paint (juce::Graphics&) override;
    void setTooltip (const juce::String& text) { box.setTooltip (text); }

private:
    ParamCombo box;
    juce::String caption;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

/** The Bowshots phrase where there is no room for the browser: its name, arrows to the one
    before and after, and a click on the name opens the library as a menu (genre, then role). */
class PhrasePicker : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PhrasePicker (APVTS& state);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    juce::Rectangle<int> box() const { return getLocalBounds().withTrimmedTop (15); }
    void step (int delta);
    void showMenu();

    APVTS& state;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    int current = 0;
};

/** Toggle attached to a bool parameter. */
class Toggle : public juce::Component
{
public:
    Toggle (APVTS& state, const juce::String& paramID, const juce::String& caption);
    void resized() override { button.setBounds (getLocalBounds()); }
    void setTooltip (const juce::String& text) { button.setTooltip (text); }

private:
    ParamToggle button;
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
