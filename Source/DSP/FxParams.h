/*
  ==============================================================================
    Jousimies - FxParams.h

    Parameters of the integrated FX suite (distortion, phaser, chorus, delay,
    reverb, 3-band compressor, EQ). The suite itself is a port of the TapparSAW
    effects engine (MIT, see FxSuite.h); the names, ranges and defaults below
    follow TapparSAW 1.10.1 so both instruments behave the same.

    The engine receives the values as one flat float array in real units
    (Hz, ms, dB, 0..1), indexed by FxParam. The plug-in layer builds its
    automatable parameters from kFxParams, so adding an entry here is enough
    to get a parameter, automation and preset storage.

    Every effect also has an On switch (kFxOnIds). Off simply means "mix 0",
    which the suite already treats as bypassed - so switching costs nothing.
  ==============================================================================
*/
#pragma once

#include <array>
#include <cstdint>

namespace jousimies::dsp::fx
{

// The order matters: the compressor reads its three bands as consecutive blocks
// of six (threshold, ratio, attack, release, upward, gain).
enum FxParam
{
    DistType, DistDrive, DistTone, DistMix,
    PhRate, PhDepth, PhFeed, PhPan, PhMix,
    ChType, ChRate, ChDepth, ChMix,
    DlTime, DlFree, DlFeed, DlTone, DlRoute, DlFilter, DlCut, DlRes, DlMix,
    RvSize, RvDecay, RvDamp, RvAir, RvMix,
    CPush, CMix, CLow, CHigh, CKnee, COut,
    C1Thr, C1Ratio, C1Att, C1Rel, C1Up, C1Gain,
    C2Thr, C2Ratio, C2Att, C2Rel, C2Up, C2Gain,
    C3Thr, C3Ratio, C3Att, C3Rel, C3Up, C3Gain,
    EOn, ELoCut, ELoF, ELoG, E1F, E1G, E1Q, E2F, E2G, E2Q, EHiF, EHiG, EHiCut,

    // Added in 0.4.0 (Jousimies' own, see FxExtras.h). New entries only ever go at the end: the
    // plug-in adds them after every other parameter, because hosts know parameters by position.
    DistGain, ChNoise, ChGate,
    E1On, E2On,                       // the EQ's bells can be removed ...
    E3On, E3F, E3G, E3Q,              // ... and four more added: On, frequency, gain, width
    E4On, E4F, E4G, E4Q,
    E5On, E5F, E5G, E5Q,
    E6On, E6F, E6G, E6Q,
    kNumFxParams
};
constexpr int kNumFxParamsV1 = DistGain;   // the TapparSAW set, which sits in the middle of the plug-in's parameter list
constexpr int kNumEqBells = 6;
/** On switch, frequency, gain and width of bell 0..5 (bells 1 and 2 are the suite's own). */
constexpr int eqBellOn (int b) noexcept { return b == 0 ? E1On : b == 1 ? E2On : E3On + 4 * (b - 2); }
constexpr int eqBellF (int b) noexcept  { return b == 0 ? E1F : b == 1 ? E2F : E3F + 4 * (b - 2); }
constexpr int eqBellG (int b) noexcept  { return eqBellF (b) + 1; }
constexpr int eqBellQ (int b) noexcept  { return eqBellF (b) + 2; }

enum class FxKind { percent, bipolar, log, linear, choice };

inline const char* const kDistNames[]   = { "Warm", "Hard", "Fold", "Tube", "Tape", "Diode", "Overdrive", "Fuzz", "Octave", "Zigzag",
                                            "Bitcrush", "Lo-fi", "Console", "Transformer", "Exciter", "Rectify", "Bias", "Squash", nullptr };
inline const char* const kChorusNames[] = { "Wide", "June I", "June II", "June I+II", "Jove 4", "Solana", "Polyhex", "C-sharp 80", "Space D", nullptr };
inline const char* const kDelayTimes[]  = { "1/16", "1/8 T", "1/8", "1/8 D", "1/4 T", "1/4", "1/4 D", "1/2", "Free", nullptr };
constexpr int kFreeTime = 8;   // the delay runs on its own time in ms, not on the tempo
inline const char* const kDelayRoutes[] = { "Ping-pong", "Stereo", "Mono", nullptr };
inline const char* const kEchoFilters[] = { "Soft", "LP 12", "LP 24", "HP 12", "HP 24", "Band", "Notch", nullptr };   // Soft = the Tone knob
inline const char* const kOffOnNames[]  = { "Off", "On", nullptr };

struct FxParamInfo
{
    const char* id;          // stable parameter ID (presets + automation)
    const char* name;        // full name for hosts
    const char* caption;     // short knob caption
    FxKind kind;
    float lo, hi, def;
    const char* unit;
    const char* const* choices;
};

inline constexpr FxParamInfo kFxParams[kNumFxParams] = {
    { "fxDistType",  "Distortion Type",  "Type",   FxKind::choice,  0, 17, 0,      "",   kDistNames },
    { "fxDistDrive", "Distortion Drive", "Drive",  FxKind::percent, 0, 1, 0.4f,    "%",  nullptr },
    { "fxDistTone",  "Distortion Tone",  "Tone",   FxKind::percent, 0, 1, 1.0f,    "%",  nullptr },
    { "fxDistMix",   "Distortion Mix",   "Mix",    FxKind::percent, 0, 1, 0.5f,    "%",  nullptr },

    { "fxPhRate",    "Phaser Rate",      "Rate",   FxKind::log,     0.02f, 8, 0.3f, "Hz", nullptr },
    { "fxPhDepth",   "Phaser Depth",     "Depth",  FxKind::percent, 0, 1, 0.7f,    "%",  nullptr },
    { "fxPhFeed",    "Phaser Feedback",  "Feedbk", FxKind::percent, 0, 1, 0.4f,    "%",  nullptr },
    { "fxPhPan",     "Phaser Pan",       "Pan",    FxKind::bipolar, -1, 1, 0,      "%",  nullptr },
    { "fxPhMix",     "Phaser Mix",       "Mix",    FxKind::percent, 0, 1, 0.5f,    "%",  nullptr },

    { "fxChType",    "Chorus Type",      "Type",   FxKind::choice,  0, 8, 0,       "",   kChorusNames },
    { "fxChRate",    "Chorus Rate",      "Rate",   FxKind::log,     0.05f, 8, 0.5f, "Hz", nullptr },
    { "fxChDepth",   "Chorus Depth",     "Depth",  FxKind::percent, 0, 1, 0.5f,    "%",  nullptr },
    { "fxChMix",     "Chorus Mix",       "Mix",    FxKind::percent, 0, 1, 0.5f,    "%",  nullptr },

    { "fxDlTime",    "Delay Time",       "Time",   FxKind::choice,  0, 8, 3,       "",   kDelayTimes },
    { "fxDlFree",    "Delay Free Time",  "Free",   FxKind::log,     1, 4000, 375,  "ms", nullptr },
    { "fxDlFeed",    "Delay Feedback",   "Feedbk", FxKind::percent, 0, 1, 0.4f,    "%",  nullptr },
    { "fxDlTone",    "Delay Tone",       "Tone",   FxKind::percent, 0, 1, 0.6f,    "%",  nullptr },
    { "fxDlRoute",   "Delay Routing",    "Routing",FxKind::choice,  0, 2, 0,       "",   kDelayRoutes },
    { "fxDlFilter",  "Delay Filter",     "Filter", FxKind::choice,  0, 6, 0,       "",   kEchoFilters },
    { "fxDlCut",     "Delay Filter Cutoff", "Cutoff", FxKind::log,  20, 20000, 2000, "Hz", nullptr },
    { "fxDlRes",     "Delay Filter Resonance", "Reso", FxKind::percent, 0, 1, 0.2f, "%", nullptr },
    { "fxDlMix",     "Delay Mix",        "Mix",    FxKind::percent, 0, 1, 0.25f,   "%",  nullptr },

    { "fxRvSize",    "Reverb Size",      "Size",   FxKind::percent, 0, 1, 0.6f,    "%",  nullptr },
    { "fxRvDecay",   "Reverb Decay",     "Decay",  FxKind::log,     0.2f, 20, 2.5f, "s", nullptr },
    { "fxRvDamp",    "Reverb Damping",   "Damp",   FxKind::percent, 0, 1, 0.4f,    "%",  nullptr },
    { "fxRvAir",     "Reverb Air",       "Air",    FxKind::percent, 0, 1, 0,       "%",  nullptr },
    { "fxRvMix",     "Reverb Mix",       "Mix",    FxKind::percent, 0, 1, 0.25f,   "%",  nullptr },

    { "fxCPush",     "Comp Push",        "Push",   FxKind::linear,  -12, 24, 0,    "dB", nullptr },
    { "fxCMix",      "Comp Mix",         "Mix",    FxKind::percent, 0, 1, 1.0f,    "%",  nullptr },
    { "fxCLow",      "Comp Low Crossover",  "Low split",  FxKind::log, 20, 2000, 120,   "Hz", nullptr },
    { "fxCHigh",     "Comp High Crossover", "High split", FxKind::log, 200, 18000, 2500, "Hz", nullptr },
    { "fxCKnee",     "Comp Knee",        "Knee",   FxKind::linear,  0, 24, 6,      "dB", nullptr },
    { "fxCOut",      "Comp Output",      "Output", FxKind::linear,  -24, 24, 0,    "dB", nullptr },

    { "fxC1Thr",     "Comp Low Threshold",  "Thresh",  FxKind::linear, -60, 0, -18,  "dB", nullptr },
    { "fxC1Ratio",   "Comp Low Ratio",      "Ratio",   FxKind::log,    1, 20, 4,     ":1", nullptr },
    { "fxC1Att",     "Comp Low Attack",     "Attack",  FxKind::log,    0.3f, 200, 20, "ms", nullptr },
    { "fxC1Rel",     "Comp Low Release",    "Release", FxKind::log,    10, 2000, 200, "ms", nullptr },
    { "fxC1Up",      "Comp Low Upward",     "Upward",  FxKind::percent, 0, 1, 0,     "%",  nullptr },
    { "fxC1Gain",    "Comp Low Gain",       "Gain",    FxKind::linear, -24, 24, 0,   "dB", nullptr },

    { "fxC2Thr",     "Comp Mid Threshold",  "Thresh",  FxKind::linear, -60, 0, -18,  "dB", nullptr },
    { "fxC2Ratio",   "Comp Mid Ratio",      "Ratio",   FxKind::log,    1, 20, 4,     ":1", nullptr },
    { "fxC2Att",     "Comp Mid Attack",     "Attack",  FxKind::log,    0.3f, 200, 10, "ms", nullptr },
    { "fxC2Rel",     "Comp Mid Release",    "Release", FxKind::log,    10, 2000, 120, "ms", nullptr },
    { "fxC2Up",      "Comp Mid Upward",     "Upward",  FxKind::percent, 0, 1, 0,     "%",  nullptr },
    { "fxC2Gain",    "Comp Mid Gain",       "Gain",    FxKind::linear, -24, 24, 0,   "dB", nullptr },

    { "fxC3Thr",     "Comp High Threshold", "Thresh",  FxKind::linear, -60, 0, -18,  "dB", nullptr },
    { "fxC3Ratio",   "Comp High Ratio",     "Ratio",   FxKind::log,    1, 20, 4,     ":1", nullptr },
    { "fxC3Att",     "Comp High Attack",    "Attack",  FxKind::log,    0.3f, 200, 3,  "ms", nullptr },
    { "fxC3Rel",     "Comp High Release",   "Release", FxKind::log,    10, 2000, 80,  "ms", nullptr },
    { "fxC3Up",      "Comp High Upward",    "Upward",  FxKind::percent, 0, 1, 0,     "%",  nullptr },
    { "fxC3Gain",    "Comp High Gain",      "Gain",    FxKind::linear, -24, 24, 0,   "dB", nullptr },

    { "fxEOn",       "EQ",               "EQ",       FxKind::choice, 0, 1, 1,       "",   kOffOnNames },
    { "fxELoCut",    "EQ Low Cut",       "Low cut",  FxKind::log,    10, 1000, 10,   "Hz", nullptr },
    { "fxELoF",      "EQ Low Shelf",     "Low",      FxKind::log,    30, 1000, 150,  "Hz", nullptr },
    { "fxELoG",      "EQ Low Gain",      "Gain",     FxKind::linear, -18, 18, 0,     "dB", nullptr },
    { "fxE1F",       "EQ Bell 1",        "Bell 1",   FxKind::log,    30, 18000, 400, "Hz", nullptr },
    { "fxE1G",       "EQ Bell 1 Gain",   "Gain",     FxKind::linear, -18, 18, 0,     "dB", nullptr },
    { "fxE1Q",       "EQ Bell 1 Width",  "Q",        FxKind::log,    0.3f, 12, 1,    "",   nullptr },
    { "fxE2F",       "EQ Bell 2",        "Bell 2",   FxKind::log,    30, 18000, 3000, "Hz", nullptr },
    { "fxE2G",       "EQ Bell 2 Gain",   "Gain",     FxKind::linear, -18, 18, 0,     "dB", nullptr },
    { "fxE2Q",       "EQ Bell 2 Width",  "Q",        FxKind::log,    0.3f, 12, 1,    "",   nullptr },
    { "fxEHiF",      "EQ High Shelf",    "High",     FxKind::log,    1000, 18000, 8000, "Hz", nullptr },
    { "fxEHiG",      "EQ High Gain",     "Gain",     FxKind::linear, -18, 18, 0,     "dB", nullptr },
    { "fxEHiCut",    "EQ High Cut",      "High cut", FxKind::log,    500, 20000, 20000, "Hz", nullptr },

    { "fxDistGain",  "Distortion Level", "Level",    FxKind::linear, -24, 12, 0,     "dB", nullptr },
    { "fxChNoise",   "Chorus Noise",     "Noise",    FxKind::percent, 0, 1, 0,       "%",  nullptr },
    { "fxChGate",    "Chorus Noise Gate","Gate",     FxKind::choice, 0, 1, 1,        "",   kOffOnNames },
    { "fxE1On",      "EQ Bell 1 On",     "Bell 1",   FxKind::choice, 0, 1, 1,        "",   kOffOnNames },
    { "fxE2On",      "EQ Bell 2 On",     "Bell 2",   FxKind::choice, 0, 1, 1,        "",   kOffOnNames },
    { "fxE3On",      "EQ Bell 3 On",     "Bell 3",   FxKind::choice, 0, 1, 0,        "",   kOffOnNames },
    { "fxE3F",       "EQ Bell 3",        "Bell 3",   FxKind::log,    30, 18000, 1000, "Hz", nullptr },
    { "fxE3G",       "EQ Bell 3 Gain",   "Gain",     FxKind::linear, -18, 18, 0,     "dB", nullptr },
    { "fxE3Q",       "EQ Bell 3 Width",  "Q",        FxKind::log,    0.3f, 12, 1,    "",   nullptr },
    { "fxE4On",      "EQ Bell 4 On",     "Bell 4",   FxKind::choice, 0, 1, 0,        "",   kOffOnNames },
    { "fxE4F",       "EQ Bell 4",        "Bell 4",   FxKind::log,    30, 18000, 200, "Hz", nullptr },
    { "fxE4G",       "EQ Bell 4 Gain",   "Gain",     FxKind::linear, -18, 18, 0,     "dB", nullptr },
    { "fxE4Q",       "EQ Bell 4 Width",  "Q",        FxKind::log,    0.3f, 12, 1,    "",   nullptr },
    { "fxE5On",      "EQ Bell 5 On",     "Bell 5",   FxKind::choice, 0, 1, 0,        "",   kOffOnNames },
    { "fxE5F",       "EQ Bell 5",        "Bell 5",   FxKind::log,    30, 18000, 6000, "Hz", nullptr },
    { "fxE5G",       "EQ Bell 5 Gain",   "Gain",     FxKind::linear, -18, 18, 0,     "dB", nullptr },
    { "fxE5Q",       "EQ Bell 5 Width",  "Q",        FxKind::log,    0.3f, 12, 1,    "",   nullptr },
    { "fxE6On",      "EQ Bell 6 On",     "Bell 6",   FxKind::choice, 0, 1, 0,        "",   kOffOnNames },
    { "fxE6F",       "EQ Bell 6",        "Bell 6",   FxKind::log,    30, 18000, 100, "Hz", nullptr },
    { "fxE6G",       "EQ Bell 6 Gain",   "Gain",     FxKind::linear, -18, 18, 0,     "dB", nullptr },
    { "fxE6Q",       "EQ Bell 6 Width",  "Q",        FxKind::log,    0.3f, 12, 1,    "",   nullptr },
};

// ---- Effects and their order ----------------------------------------------------
enum Fx { FxDistort, FxPhaser, FxChorus, FxDelay, FxReverb, FxComp, FxEq, kNumFx };
using FxOrder = std::array<uint8_t, kNumFx>;
constexpr FxOrder kFxDefault = { FxDistort, FxPhaser, FxChorus, FxDelay, FxReverb, FxEq, FxComp };

inline const char* const kFxNames[kNumFx] = { "Distortion", "Phaser", "Chorus", "Delay", "Reverb", "Compressor", "EQ" };

/** On switches. The EQ's switch is its own parameter (EOn), as in TapparSAW. */
inline const char* const kFxOnIds[kNumFx]   = { "fxDistOn", "fxPhOn", "fxChOn", "fxDlOn", "fxRvOn", "fxCompOn", "fxEOn" };
/** The mix parameter that "On" gates, per effect (-1: EQ has none). */
inline constexpr int kFxMixParam[kNumFx]    = { DistMix, PhMix, ChMix, DlMix, RvMix, CMix, -1 };

inline bool validOrder (const FxOrder& o) noexcept
{
    unsigned seen = 0;
    for (uint8_t f : o) { if (f >= kNumFx || ((seen >> f) & 1u)) return false; seen |= 1u << f; }
    return true;
}
inline uint32_t packOrder (const FxOrder& o) noexcept
{
    uint32_t u = 0;
    for (int i = 0; i < kNumFx; ++i) u |= (uint32_t) o[(size_t) i] << (4 * i);
    return u;
}
inline FxOrder unpackOrder (uint32_t u) noexcept
{
    FxOrder o {};
    for (int i = 0; i < kNumFx; ++i) o[(size_t) i] = (uint8_t) ((u >> (4 * i)) & 15u);
    return validOrder (o) ? o : kFxDefault;
}

/** What the engine receives each block: values in real units, mixes already gated by On
    (and the gain of a bell of the suite that is switched off set to 0). */
struct FxParameters
{
    std::array<float, kNumFxParams> v {};
    uint32_t order = packOrder (kFxDefault);

    FxParameters() noexcept { for (int i = 0; i < kNumFxParams; ++i) v[(size_t) i] = kFxParams[i].def; v[DistMix] = v[PhMix] = v[ChMix] = v[DlMix] = v[RvMix] = v[CMix] = 0.0f; }
};

} // namespace jousimies::dsp::fx
