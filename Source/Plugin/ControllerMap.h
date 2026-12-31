/*
  ==============================================================================
    Jousimies - ControllerMap.h

    Lets the knobs, sliders and buttons of a MIDI controller move the controls of
    the window, in the standalone app. (In a host this is the host's own work: FL
    Studio's "Link to controller", the MIDI learn of a DAW.)

    One control follows one controller (a MIDI channel and a controller number);
    a controller can move several. What is linked belongs to the computer and what
    is plugged into it, not to a preset or a song: it is kept in the user's folder,
    in Controllers.txt, a line for each ("channel controller parameter").

    The audio thread only takes the messages out of the stream (takes()); the
    parameters are moved on the message thread, sixty times a second.
  ==============================================================================
*/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>

namespace jousimies
{

class ControllerMap : private juce::Timer
{
public:
    /** Reads the links from the file, and writes them there whenever they change. */
    ControllerMap (juce::AudioProcessorValueTreeState& state, const juce::File& file);
    ~ControllerMap() override                               { stopTimer(); }

    // ---- Audio thread ------------------------------------------------------------
    /** True when a message is a linked controller's: it moves its control and does nothing else. While a control waits
        for its controller, the first one that is moved is the one. */
    bool takes (const juce::MidiMessage&) noexcept;

    // ---- Message thread ----------------------------------------------------------
    /** The next controller that is moved will move this parameter. */
    void waitFor (const juce::String& paramID);
    void stopWaiting();
    /** The parameter that waits, or nothing. */
    const juce::String& getWaiting() const noexcept         { return waiting; }

    struct Link { int slot; juce::String paramID; };        // slot: 128 for each channel, one for each controller
    const std::vector<Link>& getLinks() const noexcept      { return links; }
    /** What moves a parameter, "Controller 21, channel 1", or nothing. */
    juce::String sourceOf (const juce::String& paramID) const;
    void unlink (const juce::String& paramID);
    void unlinkAll();

    /** Hands what has come in to the parameters. The timer does this; tests call it themselves. */
    void deliver();

private:
    static constexpr int kSlots = 16 * 128, kNothing = -1;
    static constexpr int kPatience = 30 * 60;               // a control waits half a minute

    static bool canBeLinked (int controller) noexcept;
    void timerCallback() override                           { deliver(); }
    void link (int slot, const juce::String& paramID);
    void mark();
    void changed();

    juce::AudioProcessorValueTreeState& state;
    const juce::File file;
    std::vector<Link> links;
    juce::String waiting;
    int patience = 0;

    std::array<std::atomic<bool>, kSlots> linked {};
    std::array<std::atomic<int>, kSlots>  moved {};         // the newest value (0 to 127) that has not been delivered yet
    std::atomic<bool> listens { false };
    std::atomic<int>  heard { kNothing };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ControllerMap)
};

} // namespace jousimies
