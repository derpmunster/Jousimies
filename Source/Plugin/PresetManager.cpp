/*
  ==============================================================================
    Jousimies - PresetManager.cpp
  ==============================================================================
*/
#include "PresetManager.h"
#include <map>
#include "BinaryData.h"
#include "../DSP/FxParams.h"

namespace jousimies
{

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    refresh();
}

void PresetManager::refresh()
{
    presets.clear();

    // ---- Factory presets (embedded) ---------------------------------------------
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const juce::String resourceName (BinaryData::namedResourceList[i]);
        const juce::String original (BinaryData::originalFilenames[i]);
        if (! original.endsWithIgnoreCase (".preset"))
            continue;

        int size = 0;
        if (auto* data = BinaryData::getNamedResource (resourceName.toRawUTF8(), size))
        {
            const juce::String xmlText (juce::CharPointer_UTF8 (data), (size_t) size);
            if (auto xml = juce::parseXML (xmlText))
                presets.add ({ xml->getStringAttribute ("name", original.upToLastOccurrenceOf (".", false, false)),
                               xml->getStringAttribute ("category", "Factory"), xmlText, {}, true });
        }
    }

    // Grouped by category, so every heading in the menu appears once. A category sits
    // where its first preset's "order" puts it; inside a category, presets follow their
    // own "order". The < > buttons step through the same order as the menu.
    std::map<juce::String, int> orderOf, categoryRank;
    for (const auto& p : presets)
    {
        int order = 999;
        if (auto x = juce::parseXML (p.xml)) order = x->getIntAttribute ("order", 999);
        orderOf[p.name] = order;
        auto [it, isNew] = categoryRank.emplace (p.category, order);
        if (! isNew) it->second = std::min (it->second, order);
    }
    std::stable_sort (presets.begin(), presets.end(), [&] (const Preset& a, const Preset& b)
    {
        const int ca = categoryRank[a.category], cb = categoryRank[b.category];
        if (ca != cb) return ca < cb;
        if (a.category != b.category) return a.category < b.category;
        return orderOf[a.name] < orderOf[b.name];
    });

    // ---- User presets ------------------------------------------------------------
    auto folder = getUserPresetFolder();
    if (folder.isDirectory())
    {
        auto files = folder.findChildFiles (juce::File::findFiles, false, "*.preset");
        files.sort();
        for (auto& f : files)
            presets.add ({ f.getFileNameWithoutExtension(), "User", {}, f, false });
    }
}

bool PresetManager::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size()))
        return false;

    const auto& p = presets.getReference (index);
    std::unique_ptr<juce::XmlElement> xml = p.isFactory ? juce::parseXML (p.xml) : juce::parseXML (p.file);

    if (xml == nullptr || ! loadPresetFromXml (*xml))
        return false;

    currentIndex = index;
    return true;
}

bool PresetManager::loadPresetFromXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName ("JousimiesPreset"))
        return false;

    // FX order (not a parameter): missing in older presets -> the default order.
    apvts.state.setProperty ("fxOrder", xml.getIntAttribute ("fxOrder", (int) dsp::fx::packOrder (dsp::fx::kFxDefault)), nullptr);

    for (auto* param : apvts.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param);
        if (ranged == nullptr)
            continue;

        float normalised = ranged->getDefaultValue();

        for (auto* child : xml.getChildWithTagNameIterator ("Param"))
        {
            if (child->getStringAttribute ("id") == ranged->getParameterID())
            {
                normalised = ranged->convertTo0to1 ((float) child->getDoubleAttribute ("value"));
                break;
            }
        }

        ranged->beginChangeGesture();
        ranged->setValueNotifyingHost (normalised);
        ranged->endChangeGesture();
    }

    return true;
}

std::unique_ptr<juce::XmlElement> PresetManager::createPresetXml (const juce::String& name) const
{
    auto xml = std::make_unique<juce::XmlElement> ("JousimiesPreset");
    xml->setAttribute ("name", name);
    xml->setAttribute ("category", "User");
    xml->setAttribute ("version", 1);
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

bool PresetManager::saveUserPreset (const juce::String& name)
{
    const auto safeName = juce::File::createLegalFileName (name.trim());
    if (safeName.isEmpty())
        return false;

    auto folder = getUserPresetFolder();
    if (! folder.createDirectory())
        return false;

    auto file = folder.getChildFile (safeName + ".preset");
    if (! createPresetXml (name.trim())->writeTo (file))
        return false;

    refresh();
    for (int i = 0; i < presets.size(); ++i)
        if (! presets[i].isFactory && presets[i].file == file)
            currentIndex = i;
    return true;
}

juce::String PresetManager::getCurrentName() const
{
    return juce::isPositiveAndBelow (currentIndex, presets.size()) ? presets[currentIndex].name : juce::String ("Init");
}

juce::File PresetManager::getUserPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Jousimies").getChildFile ("Presets");
}

} // namespace jousimies
