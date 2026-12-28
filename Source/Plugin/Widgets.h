/*
  ==============================================================================
    Jousimies - Widgets.h

    The controls every page is made of, and the page that places them.

      Knob          a flat disc on a printed scale, in two ranks: the main knobs and
                    those of a section
      FineSetting   a value on a hairline, for what is set once and left alone
      Choice        a list that opens
      Lamp          a switch: a lamp that is on or off, and its word
      WordButton    something to do, or a page to turn to: a plain word
      MidiDragButton  the same, to drag into the host as a MIDI file
      PhrasePicker  the Bowshots phrase where there is no room for the browser
      TextField     a line to type in
      RowList       a long list to look through and choose from

    Everything with a value answers alike: drag up or down (Shift is eight times
    finer), turn the mouse wheel, double-click for the default, click the number to
    type one, right-click for the host's menu. While it is held its value stands
    large on a label over it.

    All places are in units of the 1840 x 880 design, which the window scales as a
    whole.
  ==============================================================================
*/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "JousimiesLookAndFeel.h"

namespace jousimies
{

using APVTS = juce::AudioProcessorValueTreeState;

/** Sets a parameter from the UI as one undoable host gesture. */
void setParameterValue (APVTS& state, const juce::String& id, float realValue);

/** Right-click on a control: the host's own menu for its parameter (FL Studio: Edit events,
    Create automation clip, Link to controller ...; VST3 hosts: theirs), then Reset to default. */
void showParameterMenu (juce::Component& control, juce::RangedAudioParameter& parameter);

/** A list's word as the window prints it: whole words, a capital only at the start ("Filter Env" -> "Filter
    envelope"). The parameters keep their own names, which hosts store and show. */
juce::String inWords (const juce::String& name);

/** The component the pages lie on; labels and tool tips go on top of it, so they are scaled with the window. */
inline constexpr const char* kCanvasID = "canvas";
juce::Component* canvasOf (juce::Component& control);

/** The value of what is held, large, on a paper label that lies over everything else. */
class ValueLabel : public juce::Component
{
public:
    ValueLabel()                                { setInterceptsMouseClicks (false, false); }
    /** Shows it at a place of `source`: its middle, or the edge that `align` names. */
    void show (juce::Component& source, juce::Point<float> at, const juce::String& value, const juce::String& word = {}, Align align = Align::centre);
    void hide()                                 { if (auto* parent = getParentComponent()) parent->removeChildComponent (this); }
    void paint (juce::Graphics&) override;

private:
    juce::String value, word;
};

//==============================================================================
/** Anything with a value: the mouse, the keyboard and screen readers, in one place. */
class ValueControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    ValueControl (APVTS& state, const juce::String& paramID, const juce::String& name);
    ~ValueControl() override;

    juce::RangedAudioParameter& getParameter() const noexcept   { return param; }
    /** Grey while what it sets is not heard. It can still be moved. */
    void setDimmed (bool shouldBeDimmed)                        { if (shouldBeDimmed != dimmed) { dimmed = shouldBeDimmed; repaint(); } }
    /** Sets the value (in its own unit) as one gesture. */
    void setTo (float realValue)                                { if (std::isfinite (realValue)) attachment.setValueAsCompleteGesture (realValue); }

    void mouseEnter (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

protected:
    /** Where the number is printed: a click there types a new one. */
    virtual juce::Rectangle<int> numberArea() const = 0;
    virtual Align numberAlign() const                           { return Align::centre; }

    /** The value as printed: "55 %" and, for the settings that have one, the word for it ("Natural"). */
    struct Printed { juce::String number, word; };
    Printed text() const;
    /** At rest the word where there is one, and the number as soon as the control is pointed at. */
    juce::String shownText() const                              { const auto t = text(); return t.word.isEmpty() || isActive() ? t.number : t.word; }

    float place() const                                         { return param.getValue(); }        // 0 to 1
    float home() const                                          { return param.getDefaultValue(); }
    int   steps() const;                                        // how many places it can have, or 0 when it moves freely
    bool  isActive() const                                      { return held || editor != nullptr || (isMouseOver (true) && isEnabled()); }
    bool  isTyping() const noexcept                             { return editor != nullptr; }
    juce::Colour ink (juce::Colour c) const                     { return dimmed ? c.withMultipliedAlpha (dimming()) : c; }

    const juce::String name;

private:
    void takeHold();
    void letGo();
    void toDefault();
    void openEditor();
    void closeEditor (bool keep);
    void showHeldValue();

    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    std::unique_ptr<juce::TextEditor> editor;
    ValueLabel label;
    juce::Point<float> last;
    float at = 0.0f, wheelRest = 0.0f;
    bool pressed = false, held = false, onNumber = false, dimmed = false;
};

//==============================================================================
/** A flat disc with a pale pointer (in the Scene a turned knob of ebony, which is in the picture), its scale printed round it, its name and its value under it. */
class Knob : public ValueControl
{
public:
    enum class Rank { main, section };
    Knob (APVTS& state, const juce::String& paramID, const juce::String& name, Rank rank = Rank::section);

    /** The place a knob takes when the middle of its disc is at x, y. */
    static juce::Rectangle<int> around (int x, int y, Rank rank = Rank::section);

    /** Where modulation has the setting at this moment, in its own unit: a gold arc leads there from the pointer. */
    void setNow (float realValue);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::Rectangle<int> numberArea() const override;
    juce::Rectangle<float> ringArea() const;
    static float angleOf (float place)          { return juce::MathConstants<float>::pi * (1.5f * place - 0.75f); }

    const Rank rank;
    juce::Path scale;
    float added = 0.0f;
    juce::SharedResourcePointer<Rooms> rooms;   // (they have the faces of the instrument panel's knobs)
};

/** A value on a hairline. row: name at the left, value at the right. stacked: the value under its name.
    cell: only the value, for tables. swing: a value on both sides of zero, as a bar from the middle. */
class FineSetting : public ValueControl
{
public:
    enum class Style { row, stacked, cell, swing };
    FineSetting (APVTS& state, const juce::String& paramID, const juce::String& name, Style style = Style::row);
    void paint (juce::Graphics&) override;

    static constexpr int rowHeight = 32, cellHeight = 28;

private:
    juce::Rectangle<int> numberArea() const override;
    Align numberAlign() const override          { return style == Style::stacked ? Align::left : Align::right; }

    const Style style;
};

//==============================================================================
/** A JUCE control whose right-click opens the parameter menu instead of moving the control. */
template <typename Control>
class WithParameterMenu : public Control
{
public:
    using Control::Control;

    void setMenuParameter (juce::RangedAudioParameter* p) noexcept { menuParameter = p; }

    void mouseEnter (const juce::MouseEvent& e) override { Control::mouseEnter (e); this->repaint(); }
    void mouseExit (const juce::MouseEvent& e) override  { Control::mouseExit (e);  this->repaint(); }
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
using ParamCombo = WithParameterMenu<juce::ComboBox>;

/** A list that opens, with its name over it. The words are the parameter's own, printed as inWords() has them,
    unless a list of them is given. Without a parameter, getBox().onChange tells what has been chosen. */
class Choice : public juce::Component
{
public:
    Choice (APVTS& state, const juce::String& paramID, const juce::String& name, const juce::StringArray& words = {});
    Choice (const juce::String& name, const juce::StringArray& words);

    void setTooltip (const juce::String& text)  { box.setTooltip (text); }
    /** In the rows of a table: smaller, and no field under the word until it is pointed at. */
    void setBare();
    /** Prints the first word soft, for lists where it means that nothing is chosen ("None", "All genres"). Takes getBox().onChange. */
    void setFirstSoft (std::function<void()> onChange = {});
    juce::ComboBox& getBox() noexcept           { return box; }

    void resized() override                     { box.setBounds (getLocalBounds().withTrimmedTop (name.isEmpty() ? 0 : Grid::named - Grid::field)); }
    void paint (juce::Graphics&) override;

private:
    const juce::String name;
    ParamCombo box;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

/** A switch: a lamp that is gold when it is on, and its word. Without a parameter, onClick tells of a change. */
class Lamp : public WithParameterMenu<juce::ToggleButton>
{
public:
    Lamp (APVTS& state, const juce::String& paramID, const juce::String& word, Size size = Size::body);
    explicit Lamp (const juce::String& word, Size size = Size::body);
    int bestWidth() const;
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    const Size size;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** Something to do, or a page to turn to. plain: only its word. field: a word on a field of its own, among other
    controls. page: raised while it is the one that is shown. careful: red as soon as it is pointed at. */
class WordButton : public juce::Button
{
public:
    enum class Kind { plain, field, page, careful };
    explicit WordButton (const juce::String& word, Kind kind = Kind::field, Size size = Size::body);
    int bestWidth() const;                       // the word and 12 units on either side
    void setAlign (Align a)                      { align = a; repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    const Kind kind;
    const Size size;
    Align align = Align::centre;
};

/** A word that is dragged into the host, where it lands as a MIDI file: in FL Studio's playlist or piano roll, on a track of a DAW. */
class MidiDragButton : public WordButton
{
public:
    struct Music { juce::String name; std::vector<uint8_t> bytes; };
    /** made: asked for the music when the dragging begins. */
    explicit MidiDragButton (std::function<Music()> made);
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override    { dragging = false; WordButton::mouseUp (e); }

private:
    std::function<Music()> make;
    bool dragging = false;
};

/** The Bowshots phrase: its name, arrows to the one before and after it, and a click on the name opens the library
    as a menu (genre, then role). A gold line runs under it while the phrase plays. */
class PhrasePicker : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PhrasePicker (APVTS& state);
    void setPlayed (float part);                 // how much of the phrase has played (0 to 1), or -1
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseMove (const juce::MouseEvent&) override   { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr int arrow = 28;
    void step (int delta);
    void showMenu();

    APVTS& state;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    int current = 0;
    float played = -1.0f;
};

//==============================================================================
/** A line to type in, with a soft hint while it is empty. In a search, Escape clears it. */
class TextField : public juce::TextEditor
{
public:
    explicit TextField (const juce::String& hint, bool isSearch = false);
    void mouseEnter (const juce::MouseEvent& e) override  { TextEditor::mouseEnter (e); repaint(); }
    void mouseExit (const juce::MouseEvent& e) override   { TextEditor::mouseExit (e);  repaint(); }
};

/** A long list to look through and choose from, with the mouse, the wheel or the arrow keys. The row in use lies on a
    lighter field. What stands in a row is up to the list that is made of it. A short one stands on the panel itself.
    With more than one item across they go from left to right, and all four arrow keys go through them. */
class RowList : public juce::Component, private juce::ListBoxModel, private juce::KeyListener
{
public:
    explicit RowList (int rowHeight, bool onPanel = false, int across = 1);

    /** The items to list from now on, by their numbers. */
    void setShown (std::vector<int> items);
    int  numShown() const noexcept              { return (int) shown.size(); }
    /** Chooses the next (+1) or the previous (-1) item of the list, round and round, or any other one (0). */
    void step (int delta);
    /** Goes along when another item has been chosen elsewhere. */
    void refresh();
    void repaintRows()                          { box.repaint(); }
    /** The item the mouse is on, or -1. */
    int  pointedAt() const                      { return juce::isPositiveAndBelow (pointed, numShown()) ? shown[(size_t) pointed] : -1; }

    std::function<void()> onShowAll;            // the button that stands in an empty list

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override  { followMouse(); }
    void mouseMove (const juce::MouseEvent&) override   { followMouse(); }
    void mouseExit (const juce::MouseEvent&) override   { followMouse(); }

protected:
    virtual int  current() const = 0;           // the item in use, or -1
    virtual void choose (int item) = 0;
    virtual bool isLit (int item) const         { return item == current(); }
    virtual juce::String nameOf (int /*item*/) const { return {}; }      // for screen readers
    virtual void paintItem (juce::Graphics&, int item, float width, float height, bool isCurrent, bool isPointedAt) = 0;
    /** True when a click was for something that stands in the row, not for the row itself. */
    virtual bool clickedInside (int /*item*/, juce::Point<int> /*at*/)  { return false; }

    juce::ListBox box;
    std::vector<int> shown;

private:
    int  getNumRows() override                  { return (numShown() + across - 1) / across; }
    juce::String getNameForRow (int row) override;
    using juce::Component::keyPressed;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    int  cellWidth() const                      { return juce::jmax (1, box.getVisibleRowWidth() / across); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int row) override;
    int  placeOf (int item) const;
    void pick (int place);
    void followMouse();

    const bool onPanel;
    const int across;
    WordButton showAll { "Show all" };
    int lastSeen = -2, pointed = -1;
};

//==============================================================================
/** A page, or a part of one: it owns its controls, each made in its place, and prints the line and the name over each
    of its sections. */
class Page : public juce::Component
{
public:
    /** A page lets the mouse through where it has no control: pages and their parts lie over each other, all of them
        as large as the window, so that every place in the code is a place in the window. */
    Page()                                      { setInterceptsMouseClicks (false, true); }
    void paint (juce::Graphics&) override;

    template <typename T, typename... Args>
    T& add (juce::Rectangle<int> place, Args&&... args)
    {
        auto made = std::make_unique<T> (std::forward<Args> (args)...);
        auto& control = *made;
        control.setBounds (place);
        addAndMakeVisible (control);
        owned.push_back (std::move (made));
        return control;
    }

    /** One line for one control: where it stands, what it sets, what it is called, what it does. */
    Knob& knob (APVTS&, int x, int y, const juce::String& paramID, const juce::String& name, const juce::String& tip, Knob::Rank = Knob::Rank::section);
    FineSetting& fine (APVTS&, juce::Rectangle<int> place, const juce::String& paramID, const juce::String& name, const juce::String& tip, FineSetting::Style = FineSetting::Style::stacked);
    Choice& choice (APVTS&, int x, int y, int width, const juce::String& paramID, const juce::String& name, const juce::String& tip, const juce::StringArray& words = {});
    Lamp& lamp (APVTS&, int x, int y, const juce::String& paramID, const juce::String& word, const juce::String& tip, Size = Size::body);

    /** A section: a line from x, as wide as the section, and its name under it (none where a lamp carries the name). Its number,
        for one that is called something else at times. */
    int section (int x, int y, int width, const juce::String& name = {}) { sections.push_back ({ x, y, width, name }); return (int) sections.size() - 1; }
    void nameSection (int which, const juce::String& name);

    /** A word that is printed on it, such as the name of a row in a table. */
    void word (int x, int baseline, const juce::String& text, Align = Align::left, juce::Font = letters (Size::small), juce::Colour = Colours::soft);

    /** Greys everything on it while it is not heard. */
    void setDimmed (bool shouldBeDimmed);

private:
    struct Heading { int x, y, width; juce::String name; };
    struct Word    { juce::Point<float> at; juce::String text; Align align; juce::Font font; juce::Colour colour; juce::Rectangle<int> area; };
    std::vector<Heading> sections;
    std::vector<Word> words;
    std::vector<std::unique_ptr<juce::Component>> owned;
    bool dimmed = false;
};

/** Greys a control, a list or a page while what it sets is not heard. It can still be used. */
void grey (juce::Component&, bool shouldBeGrey);

/** The whole window below the header and above it: where every page lies. */
inline const juce::Rectangle<int> kWindow { 0, 0, 1840, 880 };

} // namespace jousimies
