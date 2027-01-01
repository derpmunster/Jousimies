/*
  ==============================================================================
    Jousimies - PresetLoader.h

    Reads the factory bank (Presets/Factory.jbank) without JUCE, for the render
    tests and the command-line tools: the same mapping from preset values to
    engine parameters as Source/Plugin/Parameters.cpp (ParameterReader::read),
    with a tiny ad-hoc parser so that nothing here needs an XML library.
  ==============================================================================
*/
#pragma once

#include "../Source/DSP/JousimiesEngine.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace jousimies::presets
{
using namespace jousimies::dsp;

struct BankPreset
{
    std::string name, category, genre, character, description;
    std::string text;      // the whole <JousimiesPreset> ... </JousimiesPreset>
};

/** The value of an attribute in an opening tag, with the XML entities undone. */
inline std::string attributeOf (const std::string& tag, const std::string& name)
{
    const auto at = tag.find (" " + name + "=\"");
    if (at == std::string::npos) return {};
    const size_t from = at + name.size() + 3, to = tag.find ('"', from);
    std::string v = tag.substr (from, to - from);
    const std::pair<const char*, const char*> entities[] = { { "&quot;", "\"" }, { "&apos;", "'" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&amp;", "&" } };
    for (auto& e : entities)
        for (size_t i = v.find (e.first); i != std::string::npos; i = v.find (e.first, i + 1))
            v.replace (i, std::string (e.first).size(), e.second);
    return v;
}

/** Every preset of a bank file, in the file's order. Empty if the file cannot be read. */
inline std::vector<BankPreset> readBank (const std::string& path)
{
    std::vector<BankPreset> out;
    std::ifstream f (path);
    if (! f) return out;
    const std::string text ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
    const std::string open = "<JousimiesPreset ", close = "</JousimiesPreset>";
    for (size_t pos = text.find (open); pos != std::string::npos; pos = text.find (open, pos + 1))
    {
        const size_t end = text.find (close, pos);
        if (end == std::string::npos) break;
        BankPreset p;
        p.text = text.substr (pos, end + close.size() - pos);
        const std::string tag = p.text.substr (0, p.text.find ('>'));
        p.name = attributeOf (tag, "name");          p.category = attributeOf (tag, "category");
        p.genre = attributeOf (tag, "genre");        p.character = attributeOf (tag, "character");
        p.description = attributeOf (tag, "description");
        out.push_back (std::move (p));
    }
    return out;
}

/** One preset's values by parameter id (real units), as written in its text. */
inline std::map<std::string, float> valuesOf (const std::string& text)
{
    std::map<std::string, float> values;
    for (size_t pos = text.find ("<Param id=\""); pos != std::string::npos; pos = text.find ("<Param id=\"", pos + 1))
    {
        const size_t idStart = pos + 11, idEnd = text.find ('"', idStart);
        const size_t v = text.find ("value=\"", idEnd);
        values[text.substr (idStart, idEnd - idStart)] = std::stof (text.substr (v + 7));
    }
    return values;
}

/** The effect order a preset stores (the default when it stores none). */
inline uint32_t fxOrderOf (const std::string& text)
{
    const std::string tag = text.substr (0, text.find ('>'));
    const auto at = tag.find ("fxOrder=\"");
    return at != std::string::npos ? (uint32_t) std::stoul (tag.substr (at + 9)) : fx::packOrder (fx::kFxDefault);
}

/** Values by parameter id -> engine parameters. A parameter that is missing keeps its default. */
inline EngineParameters parametersFromValues (const std::map<std::string, float>& values, uint32_t fxOrder)
{
    auto value = [&] (const std::string& id, float fallback) { auto it = values.find (id); return it != values.end() ? it->second : fallback; };
    auto ivalue = [&] (const std::string& id, int fallback) { return (int) std::lround (value (id, (float) fallback)); };

    EngineParameters p;
    auto& a = p.engineA;
    a.sawLevel = value ("sawLevel", a.sawLevel);         a.subLevel = value ("subLevel", a.subLevel);
    a.detuneCents = value ("detune", a.detuneCents);     a.driftAmount = value ("drift", a.driftAmount);
    a.cutoffHz = value ("cutoff", a.cutoffHz);           a.resonance = value ("resonance", a.resonance);
    a.cutoffHomeHz = value ("cutoffHome", a.cutoffHz);                       a.filterType = std::clamp (ivalue ("filterType", 0), 0, (int) FilterType::count - 1);
    a.keyTrack = value ("keyTrack", a.keyTrack);         a.filterEnvOctaves = value ("filterEnvAmt", a.filterEnvOctaves);
    a.filtAttack = value ("fAttack", a.filtAttack);      a.filtDecay = value ("fDecay", a.filtDecay);
    a.filtSustain = value ("fSustain", a.filtSustain);   a.filtRelease = value ("fRelease", a.filtRelease);
    a.ampAttack = value ("ampAttack", a.ampAttack);      a.ampDecay = value ("ampDecay", a.ampDecay);
    a.ampSustain = value ("ampSustain", a.ampSustain);   a.ampRelease = value ("ampRelease", a.ampRelease);
    a.velocitySens = value ("velSens", a.velocitySens);
    a.ampCurveA = value ("ampCurveA", 0.0f);   a.ampCurveD = value ("ampCurveD", 0.0f);   a.ampCurveR = value ("ampCurveR", 0.0f);
    a.filtCurveA = value ("fCurveA", 0.0f);    a.filtCurveD = value ("fCurveD", 0.0f);    a.filtCurveR = value ("fCurveR", 0.0f);
    a.section = value ("strSection", a.section);          a.bow = value ("strBow", a.bow);
    p.strings.body = value ("strBody", p.strings.body);   p.strings.size = value ("strSize", p.strings.size);
    p.strings.brightness = value ("strBright", p.strings.brightness);
    p.ensemble.mix = value ("ensMix", p.ensemble.mix);   p.ensemble.rateHz = value ("ensRate", p.ensemble.rateHz);
    p.ensemble.depthMs = value ("ensDepth", p.ensemble.depthMs);
    auto& e = p.expression;
    e.pressureToCutoffOct = value ("atCutoff", e.pressureToCutoffOct);
    e.pressureToVibratoCents = value ("atVibrato", e.pressureToVibratoCents);
    e.timbreToCutoffOct = value ("timbreCutoff", e.timbreToCutoffOct);
    e.vibratoRateHz = value ("vibratoRate", e.vibratoRateHz);
    e.voiceSpread = value ("spread", e.voiceSpread);
    e.choirVibratoCents = value ("choirVibrato", e.choirVibratoCents);
    e.stringVibratoCents = value ("strVibrato", 0.0f) * 40.0f;
    p.master.driveDb = value ("saturation", p.master.driveDb);
    p.master.outputGainDb = value ("outputGain", p.master.outputGainDb);

    auto& L = p.layers;
    L.granularMix = value ("granMix", L.granularMix);         L.grainSeconds = value ("grainSize", L.grainSeconds);
    L.granularPitch = value ("granPitch", L.granularPitch);   L.granularDensity = value ("granDensity", L.granularDensity);
    L.granularSpread = value ("granSpread", L.granularSpread);
    L.choirOn = value ("choirOn", 0) > 0.5f;
    L.vowelA = (Vowel) std::clamp (ivalue ("vowelA", (int) L.vowelA), 0, kNumVowels - 1);
    L.vowelB = (Vowel) std::clamp (ivalue ("vowelB", (int) L.vowelB), 0, kNumVowels - 1);
    L.vowelEnvSource = std::clamp (ivalue ("vowelEnvSrc", 0), 0, 3);   L.vowelEnvAmount = value ("vowelEnvAmt", 0.5f);
    L.vowelMorph = value ("vowelMorph", L.vowelMorph);       L.vowelLfoRateHz = value ("vowelLfoRate", L.vowelLfoRateHz);
    L.vowelLfoDepth = value ("vowelLfoDepth", L.vowelLfoDepth); L.choirAir = value ("choirAir", L.choirAir);
    L.choirToneHz = value ("choirTone", L.choirToneHz);       L.xyX = value ("xyX", L.xyX);  L.xyY = value ("xyY", L.xyY);
    L.choirEngine = std::clamp (ivalue ("choirEngine", 0), 0, 1);   L.voiceSingers = std::clamp (ivalue ("voiceSingers", L.voiceSingers), 1, 6);
    L.voiceBreath = value ("voiceBreath", L.voiceBreath);     L.voiceHuman = value ("voiceHuman", L.voiceHuman);
    L.voiceSize = value ("voiceSize", L.voiceSize);           L.voiceEffort = value ("voiceEffort", L.voiceEffort);
    L.voiceConsonant = std::clamp (ivalue ("voiceConsonant", 0), 0, kNumConsonants - 1);   L.voiceConsonantStrength = value ("voiceConStrength", L.voiceConsonantStrength);
    L.voiceMouth = value ("voiceMouth", L.voiceMouth);
    L.voiceVibVariation = value ("voiceVibVar", L.voiceVibVariation);
    L.voiceQuality = (int) value ("voiceQuality", (float) L.voiceQuality);
    L.voiceGender = std::clamp (ivalue ("voiceGender", 0), 0, (int) VoiceGender::count - 1);
    L.stringEngine = std::clamp (ivalue ("stringEngine", 0), 0, 1);   L.acPlayers = std::clamp (ivalue ("acPlayers", L.acPlayers), 1, 6);
    L.acBow = value ("acBow", L.acBow);                   L.acPosition = value ("acPosition", L.acPosition);
    L.acVibrato = value ("acVibrato", L.acVibrato);       L.acHuman = value ("acHuman", L.acHuman);
    L.acSize = value ("acSize", L.acSize);                L.acMute = value ("acMute", L.acMute);
    L.acRosin = value ("acRosin", L.acRosin);             L.acMachine = value ("acMachine", L.acMachine);
    L.acArticulation = std::clamp (ivalue ("acArticulation", 0), 0, (int) AcousticArticulation::count - 1);
    L.acFrill = std::clamp (ivalue ("acFrill", 0), 0, (int) AcousticFrill::count - 1);   L.acFrillAmount = value ("acFrillAmount", L.acFrillAmount);
    L.acInstrument = std::clamp (ivalue ("acInstrument", 0), 0, (int) AcousticInstrument::count - 1);
    L.acQuality = std::clamp (ivalue ("acQuality", L.acQuality), 0, 2);
    L.acMovement = value ("acMovement", L.acMovement);    L.acTexture = value ("acTexture", L.acTexture);
    L.acStrings = std::clamp (ivalue ("acStrings", 0), 0, (int) AcousticStringSet::count - 1);
    L.acViolin = std::clamp (ivalue ("acViolin", 0), 0, (int) AcousticViolin::count - 1);
    L.acLowStrings = std::clamp (ivalue ("acLowStrings", 0), 0, (int) AcousticLowStrings::count - 1);
    L.acSolo = value ("acSolo", L.acSolo);
    L.acLegato = ivalue ("acLegato", 0) != 0;
    L.acSoftStarts = value ("acSoftStarts", 0.0f);
    L.acIntelligent = ivalue ("acIntelligent", 0) != 0;
    for (int i = 0; i < ReadingParams::kColours; ++i) L.acLanes[i] = std::clamp (ivalue ("acLane" + std::to_string (i + 1), L.acLanes[i]), 0, (int) StrokeLane::count - 1);
    L.acStrokeSense = value ("acStrokeSense", L.acStrokeSense);   L.acGlide = value ("acGlide", L.acGlide);
    L.acVibratoDelay = value ("acVibratoDelay", L.acVibratoDelay);   L.acIntonation = value ("acIntonation", L.acIntonation);
    L.acAutoShort = std::clamp (ivalue ("acAutoShort", L.acAutoShort), 0, (int) ShortPlays::count - 1);   L.acAutoLengths = value ("acAutoLengths", L.acAutoLengths);
    L.acAutoTremolo = ivalue ("acAutoTremolo", 1) != 0;   L.acPlainAt = value ("acPlainAt", L.acPlainAt);
    L.acBody = value ("acBody", L.acBody);   L.acTremoloDepth = value ("acTremoloDepth", L.acTremoloDepth);   L.acAlive = value ("acAlive", L.acAlive);   L.acFallAfter = value ("acFallAfter", L.acFallAfter);   L.acFrillSpeed = value ("acFrillSpeed", L.acFrillSpeed);
    L.acLength = value ("acLength", L.acLength);   L.acKnock = value ("acKnock", L.acKnock);
    L.acSection = std::clamp (ivalue ("acSection", L.acSection), 0, SectionPlayers::kMost);   L.acStage = value ("acStage", L.acStage);
    L.voiceSection = std::clamp (ivalue ("voiceSection", L.voiceSection), 0, ChoirNote::kMaxBehind);   L.voiceStage = value ("voiceStage", L.voiceStage);
    L.voiceCry = std::clamp (ivalue ("voiceCry", 0), 0, (int) CryKind::count - 1);   L.voiceCrySays = std::clamp (ivalue ("voiceCrySays", 0), 0, (int) CrySays::count - 1);   L.voiceCryPeople = std::clamp (ivalue ("voiceCryPeople", 1), 1, CryNote::kMost);   L.voiceCrySinger = std::clamp (ivalue ("voiceCrySinger", 1), 1, 64);
    L.voiceCryWomen = value ("voiceCryWomen", L.voiceCryWomen);   L.voiceCryGrit = value ("voiceCryGrit", L.voiceCryGrit);   L.voiceCryScoop = value ("voiceCryScoop", L.voiceCryScoop);   L.voiceCryFall = value ("voiceCryFall", L.voiceCryFall);   L.voiceCryFierce = value ("voiceCryFierce", L.voiceCryFierce);   L.voiceCrySteady = value ("voiceCrySteady", L.voiceCrySteady);   L.voiceCryDiction = value ("voiceCryDiction", L.voiceCryDiction);
    p.hits.chord = std::clamp (ivalue ("hitChord", 0), 0, (int) HitChord::count - 1);   p.hits.oneShot = value ("hitOneShot", 0.0f) > 0.5f;   p.hits.tail = value ("hitTail", 0.0f);
    L.voiceNose = value ("voiceNose", L.voiceNose);   L.voiceAlive = value ("voiceAlive", L.voiceAlive);   L.voiceDetail = value ("voiceDetail", L.voiceDetail);   L.voiceVibSpeed = value ("voiceVibSpeed", L.voiceVibSpeed);   L.voiceVibBuild = value ("voiceVibBuild", L.voiceVibBuild);   L.voiceModel = std::clamp (ivalue ("voiceModel", L.voiceModel), 0, 1);
    L.voiceChant = std::clamp (ivalue ("voiceChant", L.voiceChant), 0, kNumChants);   L.voiceChantPace = std::clamp (ivalue ("voiceChantPace", L.voiceChantPace), 0, kNumChantPaces - 1);
    L.voiceRobot = value ("voiceRobot", 0.0f) > 0.5f;   L.voiceType = std::clamp (ivalue ("voiceType", L.voiceType), 0, kNumVoiceTypes - 1);   L.voiceRegister = std::clamp (ivalue ("voiceRegister", L.voiceRegister), 0, kNumChantRegisters - 1);
    for (int i = 0; i + 1 < ChantVerse::kMost; ++i) L.voiceVerse[i] = std::clamp (ivalue ("voiceChant" + std::to_string (i + 2), L.voiceVerse[i]), 0, kNumChants);
    L.voiceWordsBy = std::clamp (ivalue ("voiceWordsBy", L.voiceWordsBy), 0, kNumWordsBy - 1);
    L.voiceChantLength = value ("voiceChantLength", L.voiceChantLength);              L.voiceChantKeys = std::clamp (ivalue ("voiceChantKeys", L.voiceChantKeys), 0, 1);
    // (not parameters: with these the test bench leaves out parts of the bow, plays the open strings
    // that ring along weaker, and makes the four strings differ more or less)
    L.acParts = ivalue ("acParts", L.acParts);
    L.acRinging = value ("acRinging", L.acRinging);
    L.acStringColours = value ("acStringColours", L.acStringColours);

    for (int i = 0; i < 2; ++i)
    {
        const std::string n = "lfo" + std::to_string (i + 1);
        auto& lp = p.lfo[(size_t) i];
        lp.shape = (LfoShape) std::clamp (ivalue (n + "Shape", (int) lp.shape), 0, (int) LfoShape::count - 1);
        lp.rateHz = value (n + "Rate", lp.rateHz);
        lp.sync = value (n + "Sync", 0) > 0.5f;
        lp.syncDiv = ivalue (n + "Div", lp.syncDiv);
    }
    auto& m = p.modulation;
    m.modEnvAttack = value ("modEnvA", m.modEnvAttack);   m.modEnvDecay = value ("modEnvD", m.modEnvDecay);
    m.modEnvSustain = value ("modEnvS", m.modEnvSustain); m.modEnvRelease = value ("modEnvR", m.modEnvRelease);
    m.modEnvCurveA = value ("modCurveA", 0.0f); m.modEnvCurveD = value ("modCurveD", 0.0f); m.modEnvCurveR = value ("modCurveR", 0.0f);
    for (int i = 0; i < kNumModSlots; ++i)
    {
        const std::string n = "mod" + std::to_string (i + 1);
        m.matrix[(size_t) i].source = (ModSource) std::clamp (ivalue (n + "Src", 0), 0, kNumModSources - 1);
        m.matrix[(size_t) i].dest   = (ModDest)   std::clamp (ivalue (n + "Dst", 0), 0, kNumModDests - 1);
        m.matrix[(size_t) i].amount = value (n + "Amt", 0.0f);
    }

    auto& gt = p.gate;
    gt.on = value ("gateOn", 0) > 0.5f;            gt.division = ivalue ("gateDiv", gt.division);
    gt.steps = ivalue ("gateSteps", gt.steps);     gt.depth = value ("gateDepth", gt.depth);
    gt.length = value ("gateLength", gt.length);   gt.swing = value ("gateSwing", gt.swing);
    gt.attackMs = value ("gateAttack", gt.attackMs); gt.releaseMs = value ("gateRelease", gt.releaseMs);
    for (int i = 0; i < kGateMaxSteps; ++i) gt.levels[(size_t) i] = value ("gateStep" + std::to_string (i + 1), gt.levels[(size_t) i]);

    auto& b = p.bowshots;
    b.on = value ("bowOn", 0) > 0.5f ? 1 : 0;      b.phrase = ivalue ("bowPhrase", 0);
    b.speed = ivalue ("bowRate", 1);               b.swell = value ("bowSwell", 0.6f);
    b.length = value ("bowLegato", 0.95f);         b.octave = ivalue ("bowOctave", 0);
    b.hold = value ("bowLatch", 0) > 0.5f ? 1 : 0; b.key = ivalue ("bowKey", 0) - 1;
    b.scale = ivalue ("bowScale", 0);              b.swing = ivalue ("bowSwing", -1);
    b.loose = value ("bowLoose", 0) > 0.5f ? 1 : 0; b.flair = value ("bowFlair", 0) > 0.5f ? 1 : 0;
    b.seed = std::max (1, ivalue ("bowSeed", 1));
    b.automation = ivalue ("bowAuto", 0);
    for (int i = 0; i < kBowLanes; ++i)
    {
        const auto id = "bowL" + std::to_string (i + 1);
        b.lane[i] = { ivalue (id + "To", 0), ivalue (id + "Shape", 0), ivalue (id + "Over", 0), value (id + "Amt", 0.5f) };
    }

    for (int i = 0; i < fx::kNumFxParams; ++i) p.fx.v[(size_t) i] = value (fx::kFxParams[i].id, fx::kFxParams[i].def);
    for (int fxi = 0; fxi < fx::kNumFx; ++fxi)
        if (fx::kFxMixParam[fxi] >= 0 && value (fx::kFxOnIds[fxi], 0.0f) < 0.5f)
            p.fx.v[(size_t) fx::kFxMixParam[fxi]] = 0.0f;
    for (int bell = 0; bell < 2; ++bell)
        if (p.fx.v[(size_t) fx::eqBellOn (bell)] < 0.5f) p.fx.v[(size_t) fx::eqBellG (bell)] = 0.0f;
    p.fx.order = fxOrder;
    return p;
}

/** One preset's text -> engine parameters. */
inline EngineParameters parametersFrom (const std::string& text, uint32_t* fxOrderOut = nullptr)
{
    const uint32_t order = fxOrderOf (text);
    if (fxOrderOut != nullptr) *fxOrderOut = order;
    return parametersFromValues (valuesOf (text), order);
}

} // namespace jousimies::presets
