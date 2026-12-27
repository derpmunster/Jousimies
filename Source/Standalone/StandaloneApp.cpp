/*
  ==============================================================================
    Jousimies - Source/Standalone/StandaloneApp.cpp

    The standalone app: JUCE's own window and player for a plugin
    (juce_StandaloneFilterWindow.h), and MIDI controllers that simply work.

    JUCE leaves every MIDI input off until it is ticked in the audio settings. Here
    one is listened to as soon as it is plugged in, also while the app runs, unless
    it has been switched off by hand (in the menu "Controllers" of the window, or in
    those settings). What was switched off is remembered by the name the system
    gives the device.
  ==============================================================================
*/
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_plugin_client/detail/juce_CreatePluginFilter.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include "../Plugin/PluginProcessor.h"

namespace
{
using jousimies::JousimiesProcessor;

/** The player, which listens to the controllers that are plugged in. */
class Player final : public juce::StandalonePluginHolder, private juce::ChangeListener
{
public:
    explicit Player (juce::PropertySet* s) : StandalonePluginHolder (s, false)
    {
        off.addLines (s->getValue (kOff));
        off.removeEmptyStrings();
        connect();
        listenToAll();
        deviceManager.addChangeListener (this);
        plugged = juce::MidiDeviceListConnection::make ([this] { listenToAll(); });
    }
    ~Player() override
    {
        plugged.reset();
        deviceManager.removeChangeListener (this);
    }

    /** "Reset to default state" makes a new one. */
    void createPlugin() override
    {
        StandalonePluginHolder::createPlugin();
        connect();
    }

private:
    static constexpr const char* kOff = "controllersOff";

    void connect()
    {
        auto* p = dynamic_cast<JousimiesProcessor*> (processor.get());
        if (p == nullptr) return;
        p->getControllerPorts = [this]
        {
            std::vector<JousimiesProcessor::ControllerPort> ports;
            for (const auto& d : present) ports.push_back ({ d.identifier, d.name, ! off.contains (d.identifier), deviceManager.isMidiInputDeviceEnabled (d.identifier) });
            return ports;
        };
        p->setControllerPort = [this] (const juce::String& id, bool listen)
        {
            if (listen) off.removeString (id); else off.addIfNotAlreadyThere (id);
            settings->setValue (kOff, off.joinIntoString ("\n"));
            const juce::ScopedValueSetter<bool> own (busy, true);
            deviceManager.setMidiInputDeviceEnabled (id, listen);           // (also another try for one that was in use elsewhere)
            wasOpen = openNow();
        };
    }

    void listenToAll()
    {
        const juce::ScopedValueSetter<bool> own (busy, true);
        const auto now = juce::MidiInput::getAvailableDevices();
        for (const auto& d : present)                                       // what is gone is closed, so that it can be opened when it is back
            if (! now.contains (d)) deviceManager.setMidiInputDeviceEnabled (d.identifier, false);
        present = now;
        for (const auto& d : present) deviceManager.setMidiInputDeviceEnabled (d.identifier, ! off.contains (d.identifier));
        wasOpen = openNow();
    }

    juce::StringArray openNow() const
    {
        juce::StringArray open;
        for (const auto& d : present) if (deviceManager.isMidiInputDeviceEnabled (d.identifier)) open.add (d.identifier);
        return open;
    }

    /** Ticks and unticks in the audio settings count as well. */
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (busy) return;
        const auto open = openNow();
        if (open == wasOpen) return;
        for (const auto& id : open)    if (! wasOpen.contains (id)) off.removeString (id);
        for (const auto& id : wasOpen) if (! open.contains (id) && isPresent (id)) off.addIfNotAlreadyThere (id);
        wasOpen = open;
        settings->setValue (kOff, off.joinIntoString ("\n"));
    }
    bool isPresent (const juce::String& id) const
    {
        for (const auto& d : juce::MidiInput::getAvailableDevices()) if (d.identifier == id) return true;
        return false;
    }

    juce::Array<juce::MidiDeviceInfo> present;
    juce::StringArray off, wasOpen;                 // their identifiers
    bool busy = false;
    juce::MidiDeviceListConnection plugged;
};

//==============================================================================
class StandaloneApp final : public juce::JUCEApplication
{
public:
    StandaloneApp()
    {
        juce::PropertiesFile::Options options;      // (where JUCE's own app keeps them: what is set there stays set)
        options.applicationName     = getApplicationName();
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
       #endif
        properties.setStorageParameters (options);
    }

    const juce::String getApplicationName() override        { return "Jousimies"; }
    const juce::String getApplicationVersion() override     { return JousimiesProcessor::kVersionString; }
    bool moreThanOneInstanceAllowed() override              { return true; }

    void initialise (const juce::String&) override
    {
        if (juce::Desktop::getInstance().getDisplays().displays.isEmpty()) { quit(); return; }
        window = std::make_unique<juce::StandaloneFilterWindow> (getApplicationName(),
                                                                 juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
                                                                 std::make_unique<Player> (properties.getUserSettings()));
        window->setVisible (true);
    }

    void shutdown() override
    {
        window = nullptr;
        properties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (window != nullptr) window->pluginHolder->savePluginState();
        if (! juce::ModalComponentManager::getInstance()->cancelAllModalComponents()) { quit(); return; }
        juce::Timer::callAfterDelay (100, [] { if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
    }

private:
    juce::ApplicationProperties properties;
    std::unique_ptr<juce::StandaloneFilterWindow> window;
};
} // namespace

JUCE_CREATE_APPLICATION_DEFINE (StandaloneApp)
