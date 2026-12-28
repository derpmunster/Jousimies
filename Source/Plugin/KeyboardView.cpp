/*
  ==============================================================================
    Jousimies - KeyboardView.cpp
  ==============================================================================
*/
#include "KeyboardView.h"

namespace jousimies
{

KeyboardView::KeyboardView (JousimiesProcessor& p) : processor (p)
{
    fingers.fill (-1);
    setTitle ("Keyboard");
    setMouseClickGrabsKeyboardFocus (false);        // (the computer's keyboard goes on playing, or stays the host's)
}

juce::Rectangle<float> KeyboardView::placeOf (int note)
{
    static constexpr int whitesBefore[12] = { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 };
    const float width = (float) (kWindow.getWidth() - 2 * Grid::margin) / (float) kWhites;
    const auto white = [] (int n) { return n / 12 * 7 + whitesBefore[n % 12]; };
    const float x = (float) Grid::margin + (float) (white (note) - white (kLowest)) * width;
    if (! isBlack (note)) return { x, kTop, width - 2.0f, kLong };
    return { x - 1.0f - width * 0.3f, kTop, width * 0.6f, kShort };
}

int KeyboardView::noteAt (juce::Point<float> p)
{
    if (p.y < 0.0f || p.y > (float) height) return -1;
    int found = -1;
    for (int n = kLowest; n <= kHighest; ++n)
    {
        const auto place = placeOf (n);
        if (p.x < place.getX() || p.x >= place.getRight() + (isBlack (n) ? 0.0f : 2.0f)) continue;
        if (isBlack (n)) { if (p.y < place.getBottom()) return n; }
        else found = n;
    }
    return found;
}

float KeyboardView::hardness (int note, juce::Point<float> p)
{
    const auto place = placeOf (note);
    return juce::jmap (juce::jlimit (0.0f, 1.0f, (p.y - place.getY()) / (place.getHeight() * 0.9f)), 0.25f, 1.0f);
}

void KeyboardView::moveFinger (int finger, int note, float velocity)
{
    if (finger < 0 || finger >= kFingers) return;
    auto& at = fingers[(size_t) finger];
    if (at == note) return;
    const int before = at;
    at = note;
    if (note >= 0) processor.pressKey (note, velocity);         // (the new one first: a legato sound slides there)
    if (before >= 0 && std::find (fingers.begin(), fingers.end(), before) == fingers.end()) processor.releaseKey (before);
    tick();
}

void KeyboardView::letGoOfAll()
{
    for (auto& f : fingers) if (f >= 0) { processor.releaseKey (f); f = -1; }
}

void KeyboardView::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    if (const int note = noteAt (e.position); note >= 0) moveFinger (e.source.getIndex(), note, hardness (note, e.position));
}

void KeyboardView::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    const int note = noteAt ({ e.position.x, juce::jlimit (0.0f, (float) height, e.position.y) });
    if (note >= 0) moveFinger (e.source.getIndex(), note, hardness (note, e.position));
}

void KeyboardView::mouseUp (const juce::MouseEvent& e)          { moveFinger (e.source.getIndex(), -1, 0.0f); }

juce::String KeyboardView::getTooltip()
{
    const int note = noteAt (getMouseXYRelative().toFloat());
    const auto word = processor.getWordFor (dsp::WordsBy::lowKeys, note - dsp::ChantVerse::kLowKeys);
    return note < 0 || word.isEmpty() ? juce::String() : processor.getNoteName (note) + " calls for the word " + word;
}

void KeyboardView::setLetters (int firstNote)
{
    if (firstNote == lettersFrom) return;
    lettersFrom = firstNote;
    repaint();
}

void KeyboardView::tick()
{
    for (int n = kLowest; n <= kHighest; ++n)
    {
        const bool now = processor.isKeySounding (n) || std::find (fingers.begin(), fingers.end(), n) != fingers.end();
        if (now == lit[(size_t) n]) continue;
        lit[(size_t) n] = now;
        repaint (placeOf (n).getSmallestIntegerContainer());
    }
}

void KeyboardView::drawKey (juce::Graphics& g, int note) const
{
    const auto place = placeOf (note);
    const bool black = isBlack (note), on = lit[(size_t) note];
    if (black)                                                  // (a gap in the colour of the panel, so that it stands apart from a white key)
    {
        g.setColour (Colours::panel);
        g.fillRect (place.expanded (2.0f, 0.0f).withBottom (place.getBottom() + 2.0f));
    }
    const auto ivory = Colours::ivory, ink = on ? (Looks::now() == Look::light ? Colours::ivory : Colours::panel) : Colours::onIvory;
    const auto face = on ? Colours::gold : black ? Colours::disc : ivory;
    if (scenic())                                                // (bone and ebony, with a rounded front edge)
    {
        const float edge = juce::jmax (0.0f, 1.0f - 9.0f / place.getHeight());
        juce::ColourGradient turned (black ? face.brighter (0.16f) : face.darker (0.10f), 0.0f, place.getY(), face.darker (black ? 0.4f : 0.22f), 0.0f, place.getBottom(), false);
        turned.addColour (0.35, face);
        turned.addColour (edge, black ? face.brighter (0.10f) : face);
        turned.addColour (juce::jmin (0.999f, edge + 0.004f), black ? face.brighter (0.35f) : face.darker (0.10f));
        g.setGradientFill (turned);
    }
    else g.setColour (face);
    g.fillRect (place);
    if (Looks::now() == Look::light && ! black) { g.setColour (Colours::line); g.drawRect (place.expanded (0.8f, 0.0f), 1.2f); }

    const auto font = letters (Size::small, Weight::medium);
    static const char* const typed = "ZSXDCVGBHNJM";
    static const char* const above = "Q2W3ER5T6Y7UI9O0P";
    const int step = lettersFrom < 0 ? -1 : note - lettersFrom;
    if (step >= 0 && step < 29)
    {
        const auto letter = juce::String::charToString ((juce::juce_wchar) (step < 12 ? typed[step] : above[step - 12]));
        print (g, letter, place.getCentreX(), place.getBottom() - (black ? 8.0f : 26.0f), font, black && ! on ? Colours::pointer : ink, Align::centre);
    }
    if (note % 12 == 0) print (g, processor.getNoteName (note), place.getCentreX(), place.getBottom() - 8.0f, font, ink, Align::centre);
}

void KeyboardView::paint (juce::Graphics& g)
{
    hairline (g, (float) Grid::margin, (float) (getWidth() - Grid::margin), 1.0f);
    const auto clip = g.getClipBounds().toFloat();
    for (const bool black : { false, true })
        for (int n = kLowest; n <= kHighest; ++n)
            if (isBlack (n) == black && placeOf (n).expanded (2.0f).intersects (clip)) drawKey (g, n);
}

} // namespace jousimies
