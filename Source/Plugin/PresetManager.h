/*
  ==============================================================================
    Jousimies - PresetManager.h

    .preset files are small, human-readable XML documents:

      <JousimiesPreset name="Solina Strings 77" category="Strings" version="1">
        <Param id="ampAttack" value="0.09"/>
        ...
      </JousimiesPreset>

    Values are in real units (seconds, Hz, dB...). Any parameter missing from a
    file falls back to its default, so presets stay valid as Jousimies grows.

    Factory presets are compiled into the binary (BinaryData). User presets are
    saved to:  <user documents>/Jousimies/Presets (one .preset file each)
  ==============================================================================
*/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace jousimies
{

class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    struct Preset
    {
        juce::String name, category;
        juce::String xml;        // factory presets
        juce::File   file;       // user presets
        bool isFactory = true;
    };

    /** Factory presets first, then user presets (rescanned on refresh()). */
    const juce::Array<Preset>& getPresets() const noexcept { return presets; }
    void refresh();

    bool loadPreset (int index);
    bool loadPresetFromXml (const juce::XmlElement& xml);
    bool saveUserPreset (const juce::String& name);

    int  getCurrentIndex() const noexcept { return currentIndex; }
    juce::String getCurrentName() const;

    static juce::File getUserPresetFolder();

private:
    std::unique_ptr<juce::XmlElement> createPresetXml (const juce::String& name) const;

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<Preset> presets;
    int currentIndex = -1;
};

} // namespace jousimies
