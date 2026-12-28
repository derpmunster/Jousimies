/*
  ==============================================================================
    Jousimies - PresetManager.h

    A preset is a small, human-readable XML document:

      <JousimiesPreset name="Solina Strings 77" category="Strings" genre="Pop"
                       character="Classic" description="..." version="1">
        <Param id="ampAttack" value="0.09"/>
        ...
      </JousimiesPreset>

    Values are in real units (seconds, Hz, dB...). Any parameter missing from a
    file falls back to its default, so presets stay valid as Jousimies grows.

    Where presets come from
      Factory   compiled into the plug-in: one bank (Presets/Factory.jbank)
      Packs     expansion packs: banks in <documents>/Jousimies/Packs (*.jbank).
                A bank is a <JousimiesBank name="..."> with presets inside.
      User      one .preset file each in <documents>/Jousimies/Presets. A user
                preset may name any category, genre and character, also new ones.
    A preset can also be loaded from and saved to a file anywhere.
    Favourites are kept in <documents>/Jousimies/Favourites.txt.
  ==============================================================================
*/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace jousimies
{

class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    /** What a preset does by itself while a key is held: nothing, the gate cuts it, its filter moves in time, or it plays a phrase. */
    enum class Plays { asPlayed = 0, gate, filter, phrase, count };

    struct Preset
    {
        juce::String name, category, genre, character, pack, description;
        const juce::XmlElement* xml = nullptr;   // presets of a bank (factory, packs)
        juce::File file;                          // user presets
        bool isFactory = true;
        Plays plays = Plays::asPlayed;

        juce::String key() const { return pack + "/" + name; }
    };

    /** What a new preset is called and filed under. */
    struct Info { juce::String name, category, genre, character, description; };

    /** Factory presets first, then packs, then user presets (rescanned on refresh()). */
    const juce::Array<Preset>& getPresets() const noexcept { return presets; }
    void refresh();

    /** Not a parameter, but kept with every sound and project: where the preset had Cutoff before anyone turned it. The
        singers have no filter as long as it is there (dsp::NoteFilter). */
    static constexpr const char* kCutoffHome = "cutoffHome";
    /** A frequency from a file: 0 for one that is no number or no sound. */
    static float soundHertz (double hz) noexcept { return std::isfinite (hz) && hz >= 20.0 && hz <= 20000.0 ? (float) hz : 0.0f; }

    bool loadPreset (int index);
    std::function<void()> onLoaded;               // another sound has been chosen (message thread)
    bool loadPresetFromXml (const juce::XmlElement& xml);
    bool loadPresetFile (const juce::File& file);
    bool saveUserPreset (const Info& info);
    bool saveUserPreset (const juce::String& name) { return saveUserPreset (Info { name, "User", {}, {}, {} }); }
    bool savePresetFile (const juce::File& file, const Info& info) const;
    bool deleteUserPreset (int index);

    /** Copies a bank into the Packs folder. Returns the number of presets in it, 0 if it is not a bank. */
    int importPack (const juce::File& bankFile);
    /** Writes every user preset into one bank file, to give to others. */
    bool exportUserPack (const juce::File& bankFile, const juce::String& packName) const;

    int  getCurrentIndex() const noexcept { return currentIndex; }
    juce::String getCurrentName() const;
    Info getCurrentInfo() const;

    bool isFavourite (const Preset& p) const { return favourites.contains (p.key()); }
    void setFavourite (const Preset& p, bool shouldBe);

    /** How long ago it was loaded among the last forty: 0 the newest, -1 not among them. */
    int  recentPlace (const Preset& p) const { return recents.indexOf (p.key()); }
    /** Somebody has picked it in the window (what a host loads does not count). */
    void remember (int index);
    /** How far every preset is from this one, by its settings and what it is filed under (0: the same). */
    std::vector<float> distancesFrom (int index) const;
    /** The phrase a preset brings along, whether it is on or not, or 0. */
    int  phraseOf (const Preset& p) const;

    /** Every category / genre / character / pack in use, in a sensible order (the factory's first). */
    juce::StringArray getCategories() const { return valuesOf (0); }
    juce::StringArray getGenres() const     { return valuesOf (1); }
    juce::StringArray getCharacters() const { return valuesOf (2); }
    juce::StringArray getPacks() const      { return valuesOf (3); }

    static juce::File getUserFolder();
    static juce::File getUserPresetFolder() { return getUserFolder().getChildFile ("Presets"); }
    static juce::File getPackFolder()       { return getUserFolder().getChildFile ("Packs"); }

private:
    std::unique_ptr<juce::XmlElement> createPresetXml (const Info& info) const;
    void addBank (const juce::XmlElement* bank, const juce::String& fallbackName, bool factory);
    juce::StringArray valuesOf (int which) const;

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<Preset> presets;
    std::unique_ptr<juce::XmlElement> factoryBank;            // read once: it is large, and it never changes
    juce::Array<Preset> factoryPresets;
    std::vector<std::unique_ptr<juce::XmlElement>> banks;     // those of the packs
    std::unique_ptr<juce::XmlElement> readOwn (const Preset& p) const { return p.xml != nullptr ? nullptr : juce::parseXML (p.file); }
    juce::StringArray favourites, recents;
    juce::String currentFileName;
    int currentIndex = -1;
};

} // namespace jousimies
