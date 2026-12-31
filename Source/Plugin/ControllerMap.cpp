/*
  ==============================================================================
    Jousimies - ControllerMap.cpp
  ==============================================================================
*/
#include "ControllerMap.h"

namespace jousimies
{

ControllerMap::ControllerMap (juce::AudioProcessorValueTreeState& s, const juce::File& f) : state (s), file (f)
{
    for (auto& m : moved) m = kNothing;

    juce::StringArray lines;
    lines.addLines (file.loadFileAsString());
    for (const auto& line : lines)
    {
        const auto words = juce::StringArray::fromTokens (line, " ", {});
        if (words.size() != 3) continue;
        const int channel = words[0].getIntValue(), controller = words[1].getIntValue();
        if (channel < 1 || channel > 16 || ! canBeLinked (controller) || state.getParameter (words[2]) == nullptr) continue;
        link ((channel - 1) * 128 + controller, words[2]);
    }
    startTimerHz (60);
}

/** Not the halves of other messages (bank select, data entry and what it is entered for), and not what tells a
    channel to be quiet. */
bool ControllerMap::canBeLinked (int c) noexcept
{
    return c > 0 && c < 120 && c != 6 && c != 32 && c != 38 && ! (c >= 96 && c <= 101);
}

bool ControllerMap::takes (const juce::MidiMessage& m) noexcept
{
    if (! m.isController() || ! canBeLinked (m.getControllerNumber())) return false;
    const auto slot = (size_t) ((m.getChannel() - 1) * 128 + m.getControllerNumber());
    if (listens.exchange (false)) heard.store ((int) slot);
    else if (heard.load() != (int) slot && ! linked[slot].load()) return false;
    moved[slot].store (m.getControllerValue());
    return true;
}

void ControllerMap::waitFor (const juce::String& paramID)
{
    if (state.getParameter (paramID) == nullptr) return;
    listens = false;
    heard = kNothing;
    waiting = paramID;
    patience = kPatience;
    listens = true;
}

void ControllerMap::stopWaiting()
{
    listens = false;
    heard = kNothing;
    waiting.clear();
}

void ControllerMap::deliver()
{
    if (waiting.isNotEmpty())
    {
        if (const int slot = heard.load(); slot != kNothing)
        {
            link (slot, waiting);
            stopWaiting();
            changed();
        }
        else if (--patience <= 0) stopWaiting();
    }

    for (size_t i = 0; i < links.size(); ++i)
    {
        const int slot = links[i].slot;
        const int value = moved[(size_t) slot].exchange (kNothing);
        if (value == kNothing) continue;
        for (size_t k = i; k < links.size(); ++k)              // (all that follow the same one)
            if (links[k].slot == slot)
                if (auto* p = state.getParameter (links[k].paramID))
                    p->setValueNotifyingHost (p->convertTo0to1 (p->convertFrom0to1 ((float) value / 127.0f)));      // (a switch or a list goes to one of its places)
    }
}

void ControllerMap::link (int slot, const juce::String& paramID)
{
    std::erase_if (links, [&] (const Link& l) { return l.paramID == paramID; });
    links.push_back ({ slot, paramID });
    mark();
}

void ControllerMap::mark()
{
    std::array<bool, kSlots> now {};
    for (const auto& l : links) now[(size_t) l.slot] = true;
    for (size_t i = 0; i < now.size(); ++i) linked[i] = now[i];
}

void ControllerMap::unlink (const juce::String& paramID)
{
    std::erase_if (links, [&] (const Link& l) { return l.paramID == paramID; });
    mark();
    changed();
}

void ControllerMap::unlinkAll()
{
    links.clear();
    mark();
    changed();
}

juce::String ControllerMap::sourceOf (const juce::String& paramID) const
{
    for (const auto& l : links)
        if (l.paramID == paramID)
            return "Controller " + juce::String (l.slot % 128) + ", channel " + juce::String (l.slot / 128 + 1);
    return {};
}

void ControllerMap::changed()
{
    juce::StringArray lines;
    for (const auto& l : links) lines.add (juce::String (l.slot / 128 + 1) + " " + juce::String (l.slot % 128) + " " + l.paramID);
    if (file.getParentDirectory().createDirectory()) file.replaceWithText (lines.joinIntoString ("\n"));
}

} // namespace jousimies
