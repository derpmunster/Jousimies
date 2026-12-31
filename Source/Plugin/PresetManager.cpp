/*
  ==============================================================================
    Jousimies - PresetManager.cpp
  ==============================================================================
*/
#include "PresetManager.h"
#include <map>
#include <unordered_map>
#include "BinaryData.h"
#include "../DSP/FxParams.h"
#include "../DSP/Modulation.h"

namespace jousimies
{

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    refresh();
}

/** Read from its settings, so nobody has to say it, and it is right for a preset of any age. */
static PresetManager::Plays playsOf (const juce::XmlElement& xml)
{
    using Plays = PresetManager::Plays;
    struct Lfo { bool synced = false; int shape = 0, division = 5; } lfo[2];
    struct Slot { int from = 0, to = 0; float amount = 0.0f; } slot[dsp::kNumModSlots];
    bool gate = false;
    for (auto* child : xml.getChildWithTagNameIterator ("Param"))
    {
        const auto& id = child->getStringAttribute ("id");
        const auto value = [child] { return child->getDoubleAttribute ("value"); };
        const auto first = id[0];
        if (first == 'b' && id == "bowOn")       { if (value() > 0.5) return Plays::phrase; }
        else if (first == 'g' && id == "gateOn") gate = value() > 0.5;
        else if (first == 'l' && id.startsWith ("lfo"))
        {
            const int n = id[3] - '1';
            if (n < 0 || n > 1) continue;
            const auto what = id.substring (4);
            if (what == "Sync") lfo[n].synced = value() > 0.5; else if (what == "Shape") lfo[n].shape = (int) value(); else if (what == "Div") lfo[n].division = (int) value();
        }
        else if (first == 'm' && id.startsWith ("mod") && id.length() > 6)
        {
            const int n = id.substring (3).getIntValue() - 1;
            if (n < 0 || n >= dsp::kNumModSlots) continue;
            if (id.endsWith ("Src")) slot[n].from = (int) value(); else if (id.endsWith ("Dst")) slot[n].to = (int) value(); else if (id.endsWith ("Amt")) slot[n].amount = (float) value();
        }
    }
    if (gate) return Plays::gate;
    // An LFO with edges, in time with the song and at least once a beat, that moves the cutoff far enough to be a rhythm.
    for (const auto& s : slot)
        for (int i = 0; i < 2; ++i)
            if (s.from == (int) dsp::ModSource::lfo1 + i && s.to == (int) dsp::ModDest::cutoff && std::abs (s.amount) >= 0.2f && lfo[i].synced
                && lfo[i].shape != (int) dsp::LfoShape::sine && dsp::kLfoSyncBeats[juce::jlimit (0, (int) std::size (dsp::kLfoSyncBeats) - 1, lfo[i].division)] <= 1.0f)
                return Plays::filter;
    return Plays::asPlayed;
}

void PresetManager::addBank (const juce::XmlElement* bank, const juce::String& fallbackName, bool factory)
{
    if (bank == nullptr || ! bank->hasTagName ("JousimiesBank"))
        return;

    const auto pack = factory ? juce::String ("Factory") : bank->getStringAttribute ("name", fallbackName);
    for (auto* x : bank->getChildWithTagNameIterator ("JousimiesPreset"))
    {
        Preset p;
        p.name        = x->getStringAttribute ("name", "Preset");
        p.category    = x->getStringAttribute ("category", "Other");
        p.genre       = x->getStringAttribute ("genre");
        p.character   = x->getStringAttribute ("character");
        p.description = x->getStringAttribute ("description");
        p.pack        = pack;
        p.xml         = x;
        p.plays       = playsOf (*x);
        p.isFactory   = true;      // part of a bank: cannot be overwritten or deleted from the window
        presets.add (p);
    }
}

void PresetManager::refresh()
{
    const auto currentKey = juce::isPositiveAndBelow (currentIndex, presets.size()) ? presets[currentIndex].key() : juce::String();
    presets.clear();
    banks.clear();

    // ---- Factory presets (one bank, embedded) ---------------------------------------
    for (int i = 0; i < BinaryData::namedResourceListSize && factoryBank == nullptr; ++i)
    {
        if (! juce::String (BinaryData::originalFilenames[i]).endsWithIgnoreCase (".jbank"))
            continue;
        int size = 0;
        if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
        {
            factoryBank = juce::parseXML (juce::String (juce::CharPointer_UTF8 (data), (size_t) size));
            addBank (factoryBank.get(), "Factory", true);
            factoryPresets = presets;
        }
    }
    presets = factoryPresets;

    // ---- Expansion packs -------------------------------------------------------------
    if (getPackFolder().isDirectory())
    {
        auto files = getPackFolder().findChildFiles (juce::File::findFiles, false, "*.jbank");
        files.sort();
        for (auto& f : files)
        {
            banks.push_back (juce::parseXML (f));
            addBank (banks.back().get(), f.getFileNameWithoutExtension(), false);
        }
    }

    // ---- User presets ------------------------------------------------------------------
    if (getUserPresetFolder().isDirectory())
    {
        auto files = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.preset");
        files.sort();
        for (auto& f : files)
        {
            Preset p;
            p.name = f.getFileNameWithoutExtension();
            p.category = "User";
            if (auto x = juce::parseXML (f))
            {
                p.category    = x->getStringAttribute ("category", "User");
                p.genre       = x->getStringAttribute ("genre");
                p.character   = x->getStringAttribute ("character");
                p.description = x->getStringAttribute ("description");
                p.plays       = playsOf (*x);
            }
            p.pack = "User";
            p.file = f;
            p.isFactory = false;
            presets.add (p);
        }
    }

    favourites.clear();
    favourites.addLines (getUserFolder().getChildFile ("Favourites.txt").loadFileAsString());
    favourites.removeEmptyStrings();
    recents.clear();
    recents.addLines (getUserFolder().getChildFile ("Recent.txt").loadFileAsString());
    recents.removeEmptyStrings();

    currentIndex = -1;
    for (int i = 0; i < presets.size() && currentKey.isNotEmpty(); ++i)
        if (presets[i].key() == currentKey) { currentIndex = i; break; }
}

juce::StringArray PresetManager::valuesOf (int which) const
{
    // The factory's own come first and in its order, then whatever packs and your presets add.
    static const juce::StringArray known[] = {
        { "Strings", "Acoustic Strings", "Performance Strings", "Pads", "Choirs", "Chants", "Brass", "Leads", "Keys & Plucks", "Basses", "Textures", "Rhythmic" },
        { "Trance", "House", "Ambient", "Cinematic", "Pop", "Hip-hop", "Indie" },
        { "Classic", "Morphing", "Unique", "Experimental" },
        { "Factory" } };
    juce::StringArray found;
    for (const auto& p : presets)
    {
        const auto& v = which == 0 ? p.category : which == 1 ? p.genre : which == 2 ? p.character : p.pack;
        if (v.isNotEmpty()) found.addIfNotAlreadyThere (v);
    }
    juce::StringArray out;
    for (const auto& k : known[which])
        if (found.contains (k)) out.add (k);
    for (const auto& f : found)
        out.addIfNotAlreadyThere (f);
    return out;
}

void PresetManager::setFavourite (const Preset& p, bool shouldBe)
{
    if (shouldBe) favourites.addIfNotAlreadyThere (p.key()); else favourites.removeString (p.key());
    if (getUserFolder().createDirectory())
        getUserFolder().getChildFile ("Favourites.txt").replaceWithText (favourites.joinIntoString ("\n"));
}

void PresetManager::remember (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size())) return;
    const auto& p = presets.getReference (index);
    const auto file = getUserFolder().getChildFile ("Recent.txt");
    if (recents[0] == p.key()) return;
    recents.clear();                                            // (another window may have added to it)
    recents.addLines (file.loadFileAsString());
    recents.removeEmptyStrings();
    recents.removeString (p.key());
    recents.insert (0, p.key());
    recents.removeRange (40, recents.size());
    if (getUserFolder().createDirectory()) file.replaceWithText (recents.joinIntoString ("\n"));
}

int PresetManager::phraseOf (const Preset& p) const
{
    const auto own = readOwn (p);
    if (const auto* xml = own != nullptr ? own.get() : p.xml)
        for (auto* child : xml->getChildWithTagNameIterator ("Param"))
            if (child->getStringAttribute ("id") == "bowPhrase") return (int) child->getDoubleAttribute ("value");
    return 0;
}

std::vector<float> PresetManager::distancesFrom (int index) const
{
    std::vector<float> all ((size_t) presets.size(), 1.0e6f);
    if (! juce::isPositiveAndBelow (index, presets.size())) return all;

    // What says nothing about the sound: how it is played, how loud it is, and its phrase
    std::vector<juce::RangedAudioParameter*> settings;
    std::unordered_map<juce::String, size_t> place;
    for (auto* param : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            const auto& id = r->getParameterID();
            if (id.startsWith ("bow") || id.startsWith ("mpe") || id.startsWith ("gateStep") || id.startsWith ("eq") || id.containsIgnoreCase ("bend") || id.containsIgnoreCase ("volume")) continue;
            place[id] = settings.size();
            settings.push_back (r);
        }
    const auto read = [&] (const Preset& p)
    {
        std::vector<float> v;
        v.reserve (settings.size());
        for (auto* r : settings) v.push_back (r->getDefaultValue());
        const auto own = readOwn (p);
        if (const auto* xml = own != nullptr ? own.get() : p.xml)
            for (auto* child : xml->getChildWithTagNameIterator ("Param"))
                if (const auto at = place.find (child->getStringAttribute ("id")); at != place.end())
                    if (const auto value = (float) child->getDoubleAttribute ("value"); std::isfinite (value)) v[at->second] = settings[at->second]->convertTo0to1 (value);
        return v;
    };
    const auto& from = presets.getReference (index);
    const auto mine = read (from);
    for (int i = 0; i < presets.size(); ++i)
    {
        const auto& p = presets.getReference (i);
        const auto its = read (p);
        float sum = (p.category != from.category ? 6.0f : 0.0f) + (p.plays != from.plays ? 3.0f : 0.0f) + (p.character != from.character ? 1.5f : 0.0f) + (p.genre != from.genre ? 0.75f : 0.0f);
        for (size_t k = 0; k < settings.size(); ++k)
            sum += settings[k]->isDiscrete() ? (std::abs (its[k] - mine[k]) > 1.0e-4f ? 0.6f : 0.0f) : std::abs (its[k] - mine[k]);
        all[(size_t) i] = i == index ? 0.0f : sum;
    }
    return all;
}

bool PresetManager::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size()))
        return false;

    const auto& p = presets.getReference (index);
    if (p.xml != nullptr)
    {
        if (! loadPresetFromXml (*p.xml)) return false;
    }
    else
    {
        const auto xml = juce::parseXML (p.file);
        if (xml == nullptr || ! loadPresetFromXml (*xml)) return false;
    }

    currentFileName.clear();
    currentIndex = index;
    return true;
}

bool PresetManager::loadPresetFromXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName ("JousimiesPreset"))
        return false;

    // FX order (not a parameter): missing in older presets -> the default order.
    apvts.state.setProperty ("fxOrder", xml.getIntAttribute ("fxOrder", (int) dsp::fx::packOrder (dsp::fx::kFxDefault)), nullptr);

    std::map<juce::String, double> values;
    for (auto* child : xml.getChildWithTagNameIterator ("Param"))
        values[child->getStringAttribute ("id")] = child->getDoubleAttribute ("value");

    // (a preset that was saved with Cutoff turned says where it was before; any other one has it there)
    {
        float home = soundHertz (xml.getDoubleAttribute (kCutoffHome, 0.0));
        if (const auto cutoff = values.find ("cutoff"); home <= 0.0f && cutoff != values.end()) home = soundHertz (cutoff->second);
        apvts.state.setProperty (kCutoffHome, home, nullptr);
    }

    for (auto* param : apvts.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param);
        if (ranged == nullptr)
            continue;

        // (a value that is no number, in a damaged file, counts as one that is not there)
        const auto it = values.find (ranged->getParameterID());
        const bool there = it != values.end() && std::isfinite ((float) it->second);
        const float normalised = there ? ranged->convertTo0to1 ((float) it->second) : ranged->getDefaultValue();
        if (std::abs (normalised - ranged->getValue()) < 1.0e-7f)
            continue;

        ranged->beginChangeGesture();
        ranged->setValueNotifyingHost (normalised);
        ranged->endChangeGesture();
    }

    if (onLoaded) onLoaded();
    return true;
}

std::unique_ptr<juce::XmlElement> PresetManager::createPresetXml (const Info& info) const
{
    auto xml = std::make_unique<juce::XmlElement> ("JousimiesPreset");
    xml->setAttribute ("name", info.name);
    xml->setAttribute ("category", info.category.isNotEmpty() ? info.category : juce::String ("User"));
    if (info.genre.isNotEmpty())       xml->setAttribute ("genre", info.genre);
    if (info.character.isNotEmpty())   xml->setAttribute ("character", info.character);
    if (info.description.isNotEmpty()) xml->setAttribute ("description", info.description);
    xml->setAttribute ("version", 1);
    if (const float home = soundHertz ((double) apvts.state.getProperty (kCutoffHome, 0.0)); home > 0.0f) xml->setAttribute (kCutoffHome, home);
    xml->setAttribute ("fxOrder", (int) apvts.state.getProperty ("fxOrder", (int) dsp::fx::packOrder (dsp::fx::kFxDefault)));

    for (auto* param : apvts.processor.getParameters())
    {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            auto* e = xml->createNewChildElement ("Param");
            e->setAttribute ("id", ranged->getParameterID());
            e->setAttribute ("value", (double) ranged->convertFrom0to1 (ranged->getValue()));
        }
    }
    return xml;
}

bool PresetManager::saveUserPreset (const Info& given)
{
    Info info = given;
    info.name = info.name.trim();
    const auto safeName = juce::File::createLegalFileName (info.name);
    if (safeName.isEmpty())
        return false;

    auto folder = getUserPresetFolder();
    if (! folder.createDirectory())
        return false;

    auto file = folder.getChildFile (safeName + ".preset");
    if (! createPresetXml (info)->writeTo (file))
        return false;

    refresh();
    for (int i = 0; i < presets.size(); ++i)
        if (! presets[i].isFactory && presets[i].file == file)
            currentIndex = i;
    currentFileName.clear();
    return true;
}

bool PresetManager::savePresetFile (const juce::File& file, const Info& info) const
{
    return createPresetXml (info)->writeTo (file.withFileExtension ("preset"));
}

bool PresetManager::loadPresetFile (const juce::File& file)
{
    const auto xml = juce::parseXML (file);
    if (xml == nullptr || ! loadPresetFromXml (*xml))
        return false;
    currentIndex = -1;
    currentFileName = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
    return true;
}

bool PresetManager::deleteUserPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size()) || presets[index].isFactory)
        return false;
    const bool ok = presets[index].file.moveToTrash() || presets[index].file.deleteFile();
    refresh();
    return ok;
}

int PresetManager::importPack (const juce::File& bankFile)
{
    const auto xml = juce::parseXML (bankFile);
    if (xml == nullptr || ! xml->hasTagName ("JousimiesBank"))
        return 0;
    const int count = xml->getNumChildElements();
    if (count == 0 || ! getPackFolder().createDirectory())
        return 0;
    const auto target = getPackFolder().getChildFile (bankFile.getFileNameWithoutExtension() + ".jbank");
    if (target != bankFile && ! bankFile.copyFileTo (target))
        return 0;
    refresh();
    return count;
}

bool PresetManager::exportUserPack (const juce::File& bankFile, const juce::String& packName) const
{
    juce::XmlElement bank ("JousimiesBank");
    bank.setAttribute ("name", packName);
    bank.setAttribute ("version", 1);
    for (const auto& p : presets)
        if (! p.isFactory)
            if (auto x = juce::parseXML (p.file))
                if (x->hasTagName ("JousimiesPreset"))
                    bank.addChildElement (x.release());
    return bank.getNumChildElements() > 0 && bank.writeTo (bankFile.withFileExtension ("jbank"));
}

juce::String PresetManager::getCurrentName() const
{
    if (juce::isPositiveAndBelow (currentIndex, presets.size())) return presets[currentIndex].name;
    return currentFileName.isNotEmpty() ? currentFileName : juce::String ("Init");
}

PresetManager::Info PresetManager::getCurrentInfo() const
{
    if (! juce::isPositiveAndBelow (currentIndex, presets.size()))
        return { getCurrentName(), "User", {}, {}, {} };
    const auto& p = presets.getReference (currentIndex);
    return { p.name, p.category, p.genre, p.character, p.description };
}

juce::File PresetManager::getUserFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Jousimies");
}

} // namespace jousimies
