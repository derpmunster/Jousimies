/*
  ==============================================================================
    Jousimies - Parameters.h

    All automatable parameters (IDs are stable: presets and host automation
    depend on them, never rename one). Values are stored in real units (Hz,
    seconds, dB, cents) so .preset files are human-readable.
  ==============================================================================
*/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../DSP/JousimiesEngine.h"

namespace jousimies
{

namespace ParamIDs
{
    // Engine A - oscillators
    inline constexpr auto sawLevel     = "sawLevel";
    inline constexpr auto subLevel     = "subLevel";
    inline constexpr auto detune       = "detune";
    inline constexpr auto drift        = "drift";
    // Engine A - filter
    inline constexpr auto cutoff       = "cutoff";
    inline constexpr auto resonance    = "resonance";
    inline constexpr auto keyTrack     = "keyTrack";
    inline constexpr auto filterEnvAmt = "filterEnvAmt";
    inline constexpr auto fAttack      = "fAttack";
    inline constexpr auto fDecay       = "fDecay";
    inline constexpr auto fSustain     = "fSustain";
    inline constexpr auto fRelease     = "fRelease";
    // Engine A - amp
    inline constexpr auto ampAttack    = "ampAttack";
    inline constexpr auto ampDecay     = "ampDecay";
    inline constexpr auto ampSustain   = "ampSustain";
    inline constexpr auto ampRelease   = "ampRelease";
    inline constexpr auto velSens      = "velSens";
    // Engine B - ensemble
    inline constexpr auto ensMix       = "ensMix";
    inline constexpr auto ensRate      = "ensRate";
    inline constexpr auto ensDepth     = "ensDepth";
    // Per-note expression
    inline constexpr auto mpeEnabled   = "mpeEnabled";
    inline constexpr auto bendRange    = "bendRange";
    inline constexpr auto masterBend   = "masterBend";
    inline constexpr auto atCutoff     = "atCutoff";
    inline constexpr auto atVibrato    = "atVibrato";
    inline constexpr auto timbreCutoff = "timbreCutoff";
    inline constexpr auto vibratoRate  = "vibratoRate";
    // Engine C - granular pad send
    inline constexpr auto granMix      = "granMix";
    inline constexpr auto grainSize    = "grainSize";
    inline constexpr auto granPitch    = "granPitch";
    inline constexpr auto granDensity  = "granDensity";
    inline constexpr auto granSpread   = "granSpread";
    // Engine C - formant choir
    inline constexpr auto choirOn      = "choirOn";
    inline constexpr auto vowelA       = "vowelA";
    inline constexpr auto vowelB       = "vowelB";
    inline constexpr auto vowelMorph   = "vowelMorph";
    inline constexpr auto vowelLfoRate = "vowelLfoRate";
    inline constexpr auto vowelLfoDepth= "vowelLfoDepth";
    inline constexpr auto choirAir     = "choirAir";
    inline constexpr auto choirTone    = "choirTone";
    inline constexpr auto choirVibrato = "choirVibrato";
    // XY pad
    inline constexpr auto xyX          = "xyX";
    inline constexpr auto xyY          = "xyY";
    // Modulation (LFO n: "lfo1Shape" ..., matrix slot n: "mod1Src", "mod1Dst", "mod1Amt")
    inline constexpr auto modEnvA      = "modEnvA";
    inline constexpr auto modEnvD      = "modEnvD";
    inline constexpr auto modEnvS      = "modEnvS";
    inline constexpr auto modEnvR      = "modEnvR";
    inline juce::String lfoShape (int i) { return "lfo" + juce::String (i + 1) + "Shape"; }
    inline juce::String lfoRate  (int i) { return "lfo" + juce::String (i + 1) + "Rate"; }
    inline juce::String lfoSync  (int i) { return "lfo" + juce::String (i + 1) + "Sync"; }
    inline juce::String lfoDiv   (int i) { return "lfo" + juce::String (i + 1) + "Div"; }
    inline juce::String modSrc   (int i) { return "mod" + juce::String (i + 1) + "Src"; }
    inline juce::String modDst   (int i) { return "mod" + juce::String (i + 1) + "Dst"; }
    inline juce::String modAmt   (int i) { return "mod" + juce::String (i + 1) + "Amt"; }
    // Trance gate ("gateStep1" .. "gateStep16")
    inline constexpr auto gateOn       = "gateOn";
    inline constexpr auto gateDiv      = "gateDiv";
    inline constexpr auto gateSteps    = "gateSteps";
    inline constexpr auto gateDepth    = "gateDepth";
    inline constexpr auto gateLength   = "gateLength";
    inline constexpr auto gateSwing    = "gateSwing";
    inline constexpr auto gateAttack   = "gateAttack";
    inline constexpr auto gateRelease  = "gateRelease";
    inline juce::String gateStep (int i) { return "gateStep" + juce::String (i + 1); }
    // Bowshots
    inline constexpr auto bowOn        = "bowOn";
    inline constexpr auto bowPhrase    = "bowPhrase";
    inline constexpr auto bowRate      = "bowRate";
    inline constexpr auto bowSwell     = "bowSwell";
    inline constexpr auto bowLegato    = "bowLegato";
    inline constexpr auto bowOctave    = "bowOctave";
    inline constexpr auto bowLatch     = "bowLatch";     // shown as "Hold" (keeps playing after you let go)
    inline constexpr auto bowKey       = "bowKey";
    inline constexpr auto bowScale     = "bowScale";
    inline constexpr auto bowSwing     = "bowSwing";
    inline constexpr auto bowLoose     = "bowLoose";
    inline constexpr auto bowFlair     = "bowFlair";
    inline constexpr auto bowSeed      = "bowSeed";
    // Flair parts n = 1..4 (Fills, Variations, Re-bows, Breaths): "bowF1Every", "bowF1Len", "bowF1Pos", "bowF1Amt"
    inline juce::String bowFlairEvery (int i) { return "bowF" + juce::String (i + 1) + "Every"; }
    inline juce::String bowFlairLen   (int i) { return "bowF" + juce::String (i + 1) + "Len"; }
    inline juce::String bowFlairPos   (int i) { return "bowF" + juce::String (i + 1) + "Pos"; }
    inline juce::String bowFlairAmt   (int i) { return "bowF" + juce::String (i + 1) + "Amt"; }
    inline constexpr auto bowAuto      = "bowAuto";      // as written, off, or the lanes below
    // Automation, lanes n = 1..4: "bowL1To", "bowL1Shape", "bowL1Over", "bowL1Amt"
    inline juce::String bowLaneTo     (int i) { return "bowL" + juce::String (i + 1) + "To"; }
    inline juce::String bowLaneShape  (int i) { return "bowL" + juce::String (i + 1) + "Shape"; }
    inline juce::String bowLaneOver   (int i) { return "bowL" + juce::String (i + 1) + "Over"; }
    inline juce::String bowLaneAmt    (int i) { return "bowL" + juce::String (i + 1) + "Amt"; }
    // FX suite: IDs come from dsp::fx::kFxParams[].id and dsp::fx::kFxOnIds[]
    // Master
    inline constexpr auto spread       = "spread";
    inline constexpr auto saturation   = "saturation";
    inline constexpr auto outputGain   = "outputGain";

    // Added in 0.4.0 (at the end of the layout)
    inline constexpr auto vowelEnvSrc  = "vowelEnvSrc";
    inline constexpr auto vowelEnvAmt  = "vowelEnvAmt";
    // Envelope bends (-1..1 per segment): "ampCurveA", "fCurveD", "modCurveR", ...
    inline juce::String envCurve (int envelope, int segment)   // envelope 0 amp, 1 filter, 2 mod; segment 0 attack, 1 decay, 2 release
    {
        static const char* const env[] = { "amp", "f", "mod" };
        static const char* const seg[] = { "A", "D", "R" };
        return juce::String (env[envelope]) + "Curve" + seg[segment];
    }
    // The Strings panel
    inline constexpr auto strSection   = "strSection";
    inline constexpr auto strBow       = "strBow";
    inline constexpr auto strBody      = "strBody";
    inline constexpr auto strBright    = "strBright";
    inline constexpr auto strSize      = "strSize";
    inline constexpr auto strVibrato   = "strVibrato";
    // The Voices engine (0.5.0)
    inline constexpr auto choirEngine  = "choirEngine";
    inline constexpr auto voiceSingers = "voiceSingers";
    inline constexpr auto voiceEffort  = "voiceEffort";
    inline constexpr auto voiceBreath  = "voiceBreath";
    inline constexpr auto voiceHuman   = "voiceHuman";
    inline constexpr auto voiceSize    = "voiceSize";
    inline constexpr auto voiceConsonant   = "voiceConsonant";
    inline constexpr auto voiceConStrength = "voiceConStrength";
    inline constexpr auto voiceGender  = "voiceGender";
    inline constexpr auto voiceMouth   = "voiceMouth";
    inline constexpr auto voiceVibVar  = "voiceVibVar";
    inline constexpr auto voiceQuality = "voiceQuality";
    // The Acoustic engine
    inline constexpr auto stringEngine   = "stringEngine";
    inline constexpr auto acPlayers      = "acPlayers";
    inline constexpr auto acBow          = "acBow";
    inline constexpr auto acPosition     = "acPosition";
    inline constexpr auto acVibrato      = "acVibrato";
    inline constexpr auto acHuman        = "acHuman";
    inline constexpr auto acSize         = "acSize";
    inline constexpr auto acMute         = "acMute";
    inline constexpr auto acRosin        = "acRosin";
    inline constexpr auto acMachine      = "acMachine";
    inline constexpr auto acArticulation = "acArticulation";
    inline constexpr auto acFrill        = "acFrill";
    inline constexpr auto acFrillAmount  = "acFrillAmount";
    inline constexpr auto acInstrument   = "acInstrument";
    inline constexpr auto acQuality      = "acQuality";
    inline constexpr auto acMovement     = "acMovement";
    inline constexpr auto acTexture      = "acTexture";
    inline constexpr auto acStrings      = "acStrings";
    inline constexpr auto acViolin       = "acViolin";
    inline constexpr auto acSolo         = "acSolo";
    inline constexpr auto acLength       = "acLength";
    inline constexpr auto acKnock        = "acKnock";
    inline constexpr auto acSection      = "acSection";
    inline constexpr auto acStage        = "acStage";
    // The choir of the Voices engine (0.7.0)
    inline constexpr auto voiceSection   = "voiceSection";
    inline constexpr auto voiceStage     = "voiceStage";
    inline constexpr auto voiceNose      = "voiceNose";
    inline constexpr auto voiceModel     = "voiceModel";
    // Its short chants (0.8.0): the word in the first place (voiceChantAt (0)), then how they are sung, the words in the places 2 to 16, how it is
    // settled which of them a key sings, and who sings them in which register
    inline constexpr auto voiceChant       = "voiceChant";
    inline constexpr auto voiceChantPace   = "voiceChantPace";
    inline constexpr auto voiceChantLength = "voiceChantLength";
    inline constexpr auto voiceChantKeys   = "voiceChantKeys";
    inline juce::String voiceChantAt (int place) { return place == 0 ? juce::String (voiceChant) : "voiceChant" + juce::String (place + 1); }
    inline constexpr auto voiceWordsBy     = "voiceWordsBy";
    inline constexpr auto voiceRobot       = "voiceRobot";
    inline constexpr auto voiceType        = "voiceType";
    inline constexpr auto voiceRegister    = "voiceRegister";
    // The bodies of the lower strings of the Acoustic engine (0.8.0)
    inline constexpr auto acLowStrings     = "acLowStrings";
    // Held notes of the Acoustic engine that are joined under one bow, however many play (0.8.0)
    inline constexpr auto acLegato         = "acLegato";
    // How slowly a soft key swells in on the held notes of the Acoustic engine (0.8.0)
    inline constexpr auto acSoftStarts     = "acSoftStarts";
    // Intelligent strings (1.0.0): every note of the Acoustic engine is read, and played as its colour, its length, its
    // velocity and the notes around it say. How the notes of each of the sixteen colours are played, and its controls.
    inline constexpr auto acIntelligent    = "acIntelligent";
    inline juce::String acLaneAt (int colour) { return "acLane" + juce::String (colour + 1); }
    inline constexpr auto acStrokeSense    = "acStrokeSense";
    inline constexpr auto acGlide          = "acGlide";
    inline constexpr auto acVibratoDelay   = "acVibratoDelay";
    inline constexpr auto acIntonation     = "acIntonation";
    // What a sound made for one job settles about Auto: what a very short note is, where short and long begin, whether
    // a repeated pitch becomes a tremolo, and which velocity is played plainly.
    inline constexpr auto acAutoShort      = "acAutoShort";
    inline constexpr auto acAutoLengths    = "acAutoLengths";
    inline constexpr auto acAutoTremolo    = "acAutoTremolo";
    inline constexpr auto acPlainAt        = "acPlainAt";
    // How much of the wooden box is heard, and how hard a tremolo shakes.
    inline constexpr auto acBody           = "acBody";
    inline constexpr auto acTremoloDepth   = "acTremoloDepth";
    inline constexpr auto acAlive          = "acAlive";
    inline constexpr auto acFallAfter      = "acFallAfter";
    inline constexpr auto acFrillSpeed     = "acFrillSpeed";
    inline constexpr auto voiceAlive       = "voiceAlive";
    inline constexpr auto voiceVibSpeed    = "voiceVibSpeed";
    inline constexpr auto voiceVibBuild    = "voiceVibBuild";
    inline constexpr auto voiceDetail      = "voiceDetail";
    inline constexpr auto filterType       = "filterType";
    inline constexpr auto hitChord         = "hitChord";
    inline constexpr auto hitOneShot       = "hitOneShot";
    inline constexpr auto hitTail          = "hitTail";
    inline constexpr auto voiceCry         = "voiceCry";
    inline constexpr auto voiceCrySays     = "voiceCrySays";
    inline constexpr auto voiceCryPeople   = "voiceCryPeople";
    inline constexpr auto voiceCryWomen    = "voiceCryWomen";
    inline constexpr auto voiceCryGrit     = "voiceCryGrit";
    inline constexpr auto voiceCryScoop    = "voiceCryScoop";
    inline constexpr auto voiceCryFall     = "voiceCryFall";
    inline constexpr auto voiceCrySinger   = "voiceCrySinger";
    inline constexpr auto voiceCryFierce   = "voiceCryFierce";
    inline constexpr auto voiceCrySteady   = "voiceCrySteady";
    inline constexpr auto voiceCryDiction  = "voiceCryDiction";
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Caches raw parameter pointers so the audio thread can read them lock-free. */
class ParameterReader
{
public:
    explicit ParameterReader (juce::AudioProcessorValueTreeState& apvts);

    /** Fills the engine parameter struct from the current parameter values. A value that is no number
        (a host can send one) is first put back to what its parameter has when nothing is set: in the
        engine it would stay in the filters and delays for good, and the synth would be silent until it
        is loaded again. */
    void read (dsp::EngineParameters& out) const noexcept;

    bool mpeEnabled() const noexcept       { return mpe->load() > 0.5f; }
    int  perNoteBendRange() const noexcept { return (int) std::lround (bend->load()); }
    int  masterBendRange() const noexcept  { return (int) std::lround (masterBendRaw->load()); }
    /** The words of the chants (none where nobody chants), and how it is settled which of them a key sings. */
    dsp::ChantVerse verse() const noexcept;
    dsp::WordsBy wordsBy() const noexcept  { return (dsp::WordsBy) (int) std::lround (voiceWordsBy->load()); }
    /** Intelligent strings are on: every note of the Acoustic engine is read. And the lane of a colour, 0..15 (a StrokeLane). */
    bool readsNotes() const noexcept       { return stringEngine->load() > 0.5f && acIntelligent->load() > 0.5f; }
    int  laneOf (int colour) const noexcept
    {
        const int lane = (int) std::lround (acLane[(size_t) juce::jlimit (0, dsp::ReadingParams::kColours - 1, colour)]->load());
        return juce::jlimit (0, (int) dsp::StrokeLane::count - 1, lane);
    }

private:
    std::atomic<float>* get (juce::AudioProcessorValueTreeState& s, const juce::String& id);

    struct Kept { std::atomic<float>* value; float usual; };
    std::vector<Kept> kept;                                  // every parameter, and what it has when nothing is set

    std::atomic<float> *sawLevel, *subLevel, *detune, *drift, *cutoff, *resonance, *keyTrack, *filterEnvAmt,
                       *fAttack, *fDecay, *fSustain, *fRelease, *ampAttack, *ampDecay, *ampSustain, *ampRelease,
                       *velSens, *ensMix, *ensRate, *ensDepth, *mpe, *bend, *masterBendRaw, *atCutoff, *atVibrato,
                       *timbreCutoff, *vibratoRate, *spread, *saturation, *outputGain;

    std::atomic<float> *granMix, *grainSize, *granPitch, *granDensity, *granSpread,
                       *choirOn, *vowelA, *vowelB, *vowelMorph, *vowelLfoRate, *vowelLfoDepth, *choirAir,
                       *choirTone, *choirVibrato, *xyX, *xyY, *modEnvA, *modEnvD, *modEnvS, *modEnvR,
                       *vowelEnvSrc, *vowelEnvAmt, *strSection, *strBow, *strBody, *strBright, *strSize, *strVibrato,
                       *choirEngine, *voiceSingers, *voiceEffort, *voiceBreath, *voiceHuman, *voiceSize, *voiceConsonant, *voiceConStrength, *voiceGender, *voiceMouth, *voiceVibVar, *voiceQuality,
                       *stringEngine, *acPlayers, *acBow, *acPosition, *acVibrato, *acHuman, *acSize, *acMute, *acRosin, *acMachine,
                       *acArticulation, *acFrill, *acFrillAmount, *acInstrument, *acQuality, *acMovement, *acTexture, *acStrings, *acViolin, *acLowStrings, *acLegato, *acSoftStarts, *acSolo, *acLength, *acKnock,
                       *acSection, *acStage, *voiceSection, *voiceStage, *voiceNose, *voiceModel,
                       *voiceChant, *voiceChantPace, *voiceChantLength, *voiceChantKeys, *voiceRobot, *voiceType, *voiceRegister, *voiceWordsBy,
                       *acIntelligent, *acStrokeSense, *acGlide, *acVibratoDelay, *acIntonation,
                       *acAutoShort, *acAutoLengths, *acAutoTremolo, *acPlainAt, *acBody, *acTremoloDepth, *acAlive, *acFallAfter, *acFrillSpeed,
                       *voiceAlive, *voiceVibSpeed, *voiceVibBuild, *voiceDetail, *filterType,
                       *hitChord, *hitOneShot, *hitTail,
                       *voiceCry, *voiceCrySays, *voiceCryPeople, *voiceCryWomen, *voiceCryGrit, *voiceCryScoop, *voiceCryFall, *voiceCrySinger, *voiceCryFierce, *voiceCrySteady, *voiceCryDiction;
    std::array<std::atomic<float>*, dsp::ReadingParams::kColours> acLane {};
    std::array<std::atomic<float>*, dsp::ChantVerse::kMost - 1> voiceVerse {};
    std::array<std::array<std::atomic<float>*, 3>, 3> envCurve {};
    std::array<std::atomic<float>*, 2> lfoShape {}, lfoRate {}, lfoSync {}, lfoDiv {};
    std::array<std::atomic<float>*, dsp::kNumModSlots> modSrc {}, modDst {}, modAmt {};

    std::atomic<float> *gateOn, *gateDiv, *gateSteps, *gateDepth, *gateLength, *gateSwing, *gateAttack, *gateRelease;
    std::array<std::atomic<float>*, dsp::kGateMaxSteps> gateStep {};
    std::atomic<float> *bowOn, *bowPhrase, *bowRate, *bowSwell, *bowLegato, *bowOctave, *bowLatch,
                       *bowKey, *bowScale, *bowSwing, *bowLoose, *bowFlair, *bowSeed, *bowAuto;
    std::array<std::atomic<float>*, 4> bowFEvery {}, bowFLen {}, bowFPos {}, bowFAmt {}, bowLTo {}, bowLShape {}, bowLOver {}, bowLAmt {};

    std::array<std::atomic<float>*, dsp::fx::kNumFxParams> fxValue {};
    std::array<std::atomic<float>*, dsp::fx::kNumFx> fxOn {};
};

} // namespace jousimies
