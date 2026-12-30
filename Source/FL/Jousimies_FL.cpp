/*
  ==============================================================================
    Jousimies - Source/FL/Jousimies_FL.cpp

    The native FL Studio plugin (a "full generator" made with Image-Line's FL
    Studio SDK).

    Why native: FL Studio gives per-note slides, per-note pan, volume, release
    and Mod X / Mod Y only to native plugins. Each FL note arrives here as a
    voice of its own (TriggerVoice), and FL keeps that voice's FinalLevels up
    to date while it sounds. Those go straight into the engine's per-note
    (NoteKey) API, so a slide bends one note and nothing else. FL's Channel
    Pitch knob reaches the voices the same way. There is no global pitch bend.

    Everything else is the JUCE processor's own: the parameters (FL sees them
    by position, so new ones are only ever added at the end), the window,
    the presets and the saved state.

    The FL SDK headers are Image-Line's. They are fetched at build time and are
    not part of this repository (see cmake/FetchFLSDK.cmake).

    Parts of this file follow TapparSAW's FL wrapper (fl/TapparSAW_FL.cpp),
    MIT licence, Copyright (c) 2026 the TapparSAW author.
  ==============================================================================
*/
#define JUCE_GUI_BASICS_INCLUDE_SCOPED_THREAD_DPI_AWARENESS_SETTER 1   // as JUCE's own plugin wrappers do
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Plugin/PluginProcessor.h"

#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <mmsystem.h>
 #include <mmreg.h>
 #include <objidl.h>
#endif
#include "fp_plugclass.h"
#ifndef S_OK
 #define S_OK 0
#endif

namespace
{
using jousimies::JousimiesProcessor;
using jousimies::dsp::NoteKey;

constexpr int   kScale  = 65536;     // FL's parameter values run 0..65536 (FromMIDI_Max)
constexpr float kC5     = 6000.0f;   // FL sends pitch in cents relative to C5 (MIDI note 60)
constexpr int   kSlots  = 128;       // FL notes followed at once; the engine plays 32 of them and steals
constexpr double kReclaimSeconds = 2.0;   // a note handed back that FL never lets go of is taken back after this long
constexpr int   kChunk  = 256;       // samples per engine call
constexpr float kLongest = 300.0f;   // a note that FL says is longer than that (seconds) is one whose end it does not know
constexpr NoteKey kKeyBase = 0x10000000;   // FL voice keys; below Bowshots' own (0x40000000)

// The SDK packs this struct, so it is filled in at run time, as TapparSAW does.
TFruityPlugInfo gInfo;

float floatFromResult (intptr_t r) noexcept
{
    const auto bits = (uint32_t) r;
    float f;
    std::memcpy (&f, &bits, sizeof f);
    return f;
}

thread_local bool changeFromHost = false;   // set while FL itself is changing a parameter

std::atomic<int> slotsReclaimed { 0 };   // note slots taken back because the host never let go of them (0 with FL as it should be)

//==============================================================================
class FLPlugin final : public TFruityPlug,
                       private juce::AudioProcessorListener,
                       private juce::ValueTree::Listener,
                       private juce::ComponentListener
{
public:
    FLPlugin (TFruityPlugHost* h, TPluginTag tag) : fl (h)
    {
        HostTag = tag;

        processor.reset (createPluginFilter());
        proc = dynamic_cast<JousimiesProcessor*> (processor.get());
        jassert (proc != nullptr);

        params = processor->getParameters();
        moved = std::make_unique<std::atomic<bool>[]> ((size_t) params.size());
        for (int i = 0; i < params.size(); ++i) moved[(size_t) i] = false;

        gInfo.SDKVersion = CurrentSDKVersion;
        gInfo.LongName = gInfo.ShortName = (char*) "Jousimies";
        gInfo.Flags = FPF_Type_FullGen;
        gInfo.NumParams = params.size();
        gInfo.DefPoly = 0;   // the engine manages its own 32 voices
        Info = &gInfo;

        processor->addListener (this);
        proc->getState().state.addListener (this);   // the FX order is not a parameter: FL hears of it as "dirty"

        proc->sendToPianoRoll = [this] (const std::vector<jousimies::dsp::BowMidiEvent>& ev) { return toPianoRoll (ev); };

        // The keyboard in the window plays through FL, as a key of FL's own would: FL wakes the plugin should it sleep, records what
        // is played, and the note comes back to us as a voice (TriggerVoice). Its velocity is that of MIDI.
        proc->playThroughHost = [this] (int note, float velocity)
        {
            fl->Dispatcher (HostTag, FHD_NoteOnOff, note, velocity > 0.0f ? juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f)) : 0);
        };

        // Right-click on a control: FL's own entries for that parameter (as TapparSAW does).
        proc->hostParameterMenu = [this] (int index)
        {
            std::vector<JousimiesProcessor::HostMenuItem> items;
            for (int n = 0; n < 100; ++n)
            {
                auto* e = (PParamMenuEntry) fl->Dispatcher (HostTag, FHD_GetParamMenuEntry, index, n);
                if (e == nullptr || e->Name == nullptr) break;
                JousimiesProcessor::HostMenuItem item;
                item.text      = juce::String::fromUTF8 (e->Name);
                item.separator = item.text == "-";
                item.enabled   = (e->Flags & FHP_Disabled) == 0;
                item.ticked    = (e->Flags & FHP_Checked) != 0;
                items.push_back (item);
            }
            return items;
        };
        proc->hostParameterMenuChosen = [this] (int index, int item) { fl->Dispatcher (HostTag, FHD_ParamMenu, index, item); };

        prepare (44100.0);
        fl->Dispatcher (HostTag, FHD_WantMIDIInput, 0, 1);          // live controllers: the mod wheel
        fl->Dispatcher (HostTag, FHD_SetThreadSafe, 0, 1);          // our own lock: FL may render us on a core of our own
    }

    ~FLPlugin() override
    {
        closeEditor();
        proc->getState().state.removeListener (this);
        processor->removeListener (this);
        proc->sendToPianoRoll = nullptr;
        proc->playThroughHost = nullptr;
        proc->hostParameterMenu = nullptr;
        proc->hostParameterMenuChosen = nullptr;
    }

    //==============================================================================
    // FL calls
    intptr_t _stdcall Dispatcher (intptr_t id, intptr_t index, intptr_t value) override
    {
        switch (id)
        {
            case FPD_ShowEditor:
                if (value != 0) openEditor ((HWND) value); else closeEditor();
                break;
            case FPD_SetSampleRate:
                if (value > 0) prepare ((double) value);
                break;
            case FPD_Flush:
            {
                Lock l (m);
                proc->getEngine().stopPhrase();         // (or it would go on with its next note, right after the silence)
                proc->getEngine().reset();
                break;
            }
            case FPD_SetPlaying:                         // Bowshots and the gate follow the song, and Stop stops a phrase even while the song stands still
                playing = value != 0;
                if (value == 0)
                {
                    Lock l (m);
                    proc->getEngine().songStopped();
                }
                break;
            case FPD_SetTimeSig:   if (value != 0 && ((PTimeSigInfo) value)->PPQ > 0) ppq = ((PTimeSigInfo) value)->PPQ; break;
            case FPD_UseVoiceLevels: return index == 0 || index == 1 ? 2 : 0;          // Mod X and Mod Y, used for brightness and pressure
            case FPD_GetParamInfo:
                if (index >= 0 && index < params.size())
                {
                    auto* p = params[(int) index];
                    return (p->isDiscrete() || p->isBoolean()) ? PI_CantInterpolate : 0;
                }
                break;
            default: break;
        }
        return 0;
    }

    void _stdcall Idle_Public() override   // GUI thread: tell FL what the window has moved
    {
        for (int i = 0; i < params.size(); ++i)
            if (moved[(size_t) i].exchange (false))
                fl->OnParamChanged (HostTag, i, toInt (i));

        if (dirty.exchange (false))
            fl->Dispatcher (HostTag, FHD_SetDirty, 0, 0);

        if (const int stamp = proc->getWordsStamp(); stamp != wordsTold)       // other words: FL asks for the names of its colours and keys again
        {
            wordsTold = stamp;
            for (const int names : { FPN_VoiceColor, FPN_Semitone }) fl->Dispatcher (HostTag, FHD_NamesChanged, 0, names);
        }
    }

    void _stdcall SaveRestoreState (IStream* s, BOOL save) override
    {
        static constexpr uint32_t kMagic = 0x494D534A;   // "JSMI"
        ULONG n = 0;
        if (save)
        {
            juce::MemoryBlock mb;
            processor->getStateInformation (mb);
            const uint32_t header[3] = { kMagic, 1, (uint32_t) mb.getSize() };
            s->Write (header, sizeof header, &n);
            s->Write (mb.getData(), (ULONG) mb.getSize(), &n);
            return;
        }

        uint32_t header[3] = {};
        if (s->Read (header, sizeof header, &n) != S_OK || n != sizeof header || header[0] != kMagic
            || header[2] == 0 || header[2] > (16u << 20))
            return;
        juce::MemoryBlock mb (header[2]);
        if (s->Read (mb.getData(), header[2], &n) != S_OK || n != header[2])
            return;
        processor->setStateInformation (mb.getData(), (int) mb.getSize());
    }

    void _stdcall GetName (int section, int index, int value, char* name) override
    {
        if (name == nullptr) return;
        name[0] = 0;
        juce::String text;
        if (section == FPN_Param && index >= 0 && index < params.size())
            text = params[index]->getName (200);
        else if (section == FPN_ParamValue && index >= 0 && index < params.size())
        {
            auto* p = params[index];
            text = p->getText ((float) value / (float) kScale, 200);
            // A bare number gets its unit ("55 %  Natural" and "4:1" have it).
            if (p->getLabel().isNotEmpty() && ! text.endsWith (p->getLabel()) && juce::CharacterFunctions::isDigit (text.getLastCharacter())) text << " " << p->getLabel();
        }
        else if (section == FPN_VoiceLevel)
            text = index == 0 ? "Mod X (brightness)" : "Mod Y (pressure)";
        else if (section == FPN_VoiceLevelHint)
            text = index == 0 ? "Brightness of this note: the same as an MPE slide (CC74)"
                              : "Pressure of this note: opens its filter and adds vibrato, like aftertouch";
        else if (section == FPN_VoiceColor)                                    // the words of the chants, by note colour, and how Intelligent strings play each colour ..
            text = proc->getColourName (index);
        else if (section == FPN_Semitone)                                      // .. or by low keys
            text = proc->getWordFor (jousimies::dsp::WordsBy::lowKeys, index - jousimies::dsp::ChantVerse::kLowKeys);
        inPlainLetters (text).copyToUTF8 (name, 255);
    }

    int _stdcall ProcessEvent (int id, int value, int) override
    {
        if (id == FPE_Tempo)
        {
            const float b = floatFromResult ((intptr_t) (uint32_t) value);
            if (b > 1.0f) bpm = b;
        }
        return 0;
    }

    int _stdcall ProcessParam (int index, int value, int flags) override
    {
        if (index < 0 || index >= params.size()) return 0;
        auto* p = params[index];
        if ((flags & REC_UpdateValue) != 0)
        {
            const float v = juce::jlimit (0.0f, 1.0f, (float) value / (float) kScale);
            changeFromHost = true;
            p->setValue (v);
            p->sendValueChangedMessageToListeners (v);
            changeFromHost = false;
        }
        else if ((flags & REC_GetValue) != 0)
        {
            value = toInt (index);
        }
        if ((flags & REC_ShowHint) != 0)
            hint (index);
        return value;
    }

    void _stdcall Eff_Render (PWAV32FS, PWAV32FS, int) override {}

    void _stdcall Gen_Render (PWAV32FS dest, int& length) override
    {
        auto* out = reinterpret_cast<float (*)[2]> (dest);
        juce::ScopedNoDenormals noDenormals;

        double beats = 0.0;
        const bool on = playing.load();
        if (on)
        {
            TFPTime now = { 0.0, 0.0 };
            fl->Dispatcher (HostTag, FHD_GetMixingTime, 0, (intptr_t) &now);
            beats = now.t;
        }

        {
            Lock l (m);
            proc->beginExternalBlock ((double) bpm.load(), beats, on);
        }

        for (int pos = 0; pos < length;)
        {
            const int n = std::min (kChunk, length - pos);
            intptr_t dead[kSlots];
            int deadCount = 0;
            {
                Lock l (m);
                auto& engine = proc->getEngine();
                for (auto& s : slots)
                {
                    if (s.params == nullptr) continue;
                    if (! s.dying) { follow (s); continue; }

                    // Safety net: FL answers Voice_Kill by calling ours back, which frees the slot. Should
                    // that call ever not come, the slot would be lost for good, and with all of them lost
                    // no note could start. So a slot that waited this long is taken back here.
                    s.dyingFor += n;
                    if ((double) s.dyingFor > kReclaimSeconds * proc->getSampleRate())
                    {
                        if (! s.released) { engine.noteOff (s.key, 0.5f); proc->showKey (s.note, false); }
                        s = {};
                        slotsReclaimed.fetch_add (1);
                    }
                }

                engine.render (L, R, n);
                proc->endExternalBlock (L, R, n);

                for (auto& s : slots)   // notes the engine is done with go back to FL
                    if (s.params != nullptr && ! s.dying && ! engine.isKeyAlive (s.key))
                    {
                        s.dying = true;
                        dead[deadCount++] = s.tag;
                    }
            }

            fl->LockMix_Shared_Old();   // other channels may be adding to the same buffer
            for (int i = 0; i < n; ++i)
            {
                out[pos + i][0] += L[i];
                out[pos + i][1] += R[i];
            }
            fl->UnlockMix_Shared_Old();

            for (int i = 0; i < deadCount; ++i)
                fl->Voice_Kill (dead[i], 1);   // outside our lock: FL calls our Voice_Kill back
            pos += n;
        }
    }

    TVoiceHandle _stdcall TriggerVoice (PVoiceParams p, intptr_t tag) override
    {
        if (p == nullptr) return FVH_Null;

        float velocity = floatFromResult (fl->Voice_ProcessEvent (tag, FPV_GetVelocity, 0, 0));
        if (! (velocity > 0.0f && velocity <= 1.0f))
            velocity = juce::jlimit (0.0f, 1.0f, p->InitLevels.Vol);

        // Its colour in the piano roll, and how long it will be. (FL counts that in ticks, and calls it "not reliable": the engine gets by with a wrong one.)
        const int colour = juce::jlimit (0, 15, (int) fl->Voice_ProcessEvent (tag, FPV_GetColor, 0, 0));
        const int ticks  = (int) fl->Voice_ProcessEvent (tag, FPV_GetLength, 0, 0);
        const float lasts = ticks > 0 ? (float) ticks * 60.0f / (bpm.load() * (float) ppq.load()) : 0.0f;

        for (int attempt = 0; attempt < 2; ++attempt)
        {
            intptr_t steal = 0;
            {
                Lock l (m);
                if (const int i = freeSlot(); i >= 0)
                {
                    auto& s = slots[(size_t) i];
                    s = {};
                    s.params  = p;
                    s.tag     = tag;
                    s.note    = juce::jlimit (0, 127, (int) std::lround ((kC5 + p->InitLevels.Pitch) / 100.0f));
                    s.initVol = std::max (1.0e-3f, p->InitLevels.Vol);
                    s.key     = kKeyBase + (NoteKey) (((++generation & 0x3FFFFu) << 7) | (uint32_t) i);
                    s.order   = ++orderCounter;
                    s.serial  = generation & 0x3FFFFu;

                    jousimies::dsp::NoteExpression e;
                    read (s, e.pitchBendSemis, e.pan, e.volume, e.timbre, e.pressure);
                    e.colour = colour;
                    e.lasts  = lasts < kLongest ? lasts : 0.0f;
                    s.bend = e.pitchBendSemis; s.pan = e.pan; s.gain = e.volume; s.timbre = e.timbre; s.pressure = e.pressure;
                    proc->getEngine().noteOn (s.key, s.note, velocity, e);
                    proc->showKey (s.note, true);
                    return (TVoiceHandle) (((intptr_t) s.serial << 8) | (intptr_t) (i + 1));   // a handle from an earlier note in this slot no longer fits
                }

                // Every slot is taken: hand the oldest note back to FL, then try again.
                Slot* oldest = nullptr;
                for (auto& s : slots)
                    if (s.params != nullptr && ! s.dying && (oldest == nullptr || (s.released && ! oldest->released)
                                                             || (s.released == oldest->released && s.order < oldest->order)))
                        oldest = &s;
                if (oldest == nullptr) return FVH_Null;
                oldest->dying = true;
                steal = oldest->tag;
            }
            fl->Voice_Kill (steal, 1);
        }
        return FVH_Null;
    }

    void _stdcall Voice_Release (TVoiceHandle h) override
    {
        intptr_t tag = 0;
        {
            Lock l (m);
            if (! valid (h)) return;
            tag = slotOf (h).tag;
        }
        float rel = floatFromResult (fl->Voice_ProcessEvent (tag, FPV_GetRelVelocity, 0, 0));   // the note's release velocity
        if (! (rel > 0.0f && rel <= 1.0f)) rel = 0.5f;

        Lock l (m);
        if (! valid (h)) return;
        auto& s = slotOf (h);
        if (! s.released)
        {
            s.released = true;
            proc->getEngine().noteOff (s.key, rel);
            proc->showKey (s.note, false);
        }
    }

    void _stdcall Voice_Kill (TVoiceHandle h) override
    {
        Lock l (m);
        if (! valid (h)) return;
        auto& s = slotOf (h);
        if (! s.released)
        {
            proc->getEngine().noteOff (s.key, 0.5f);   // FL let go of a note that still sounded: let it ring out
            proc->showKey (s.note, false);
        }
        s = {};
    }

    int  _stdcall Voice_ProcessEvent (TVoiceHandle, int, int, int) override { return 0; }
    int  _stdcall Voice_Render (TVoiceHandle, PWAV32FS, int&) override       { return FVR_NoMoreData; }
    void _stdcall NewTick() override {}
    void _stdcall MIDITick() override {}

    void _stdcall MIDIIn (int& msg) override   // live controller input: status, number, value, port
    {
        const int status = msg & 0xFF;
        if ((status & 0xF0) != 0xB0) return;
        const int cc = (msg >> 8) & 0x7F, value = (msg >> 16) & 0x7F;
        if (cc == 64 || cc >= 120) return;   // FL handles the sustain pedal and channel modes itself
        Lock l (m);
        proc->handleExternalMidi (juce::MidiMessage::controllerEvent ((status & 0x0F) + 1, cc, value));
    }

    void _stdcall MsgIn (intptr_t) override {}
    int  _stdcall OutputVoice_ProcessEvent (TOutVoiceHandle, int, int, int) override { return 0; }
    void _stdcall OutputVoice_Kill (TVoiceHandle) override {}

    /** What "To piano roll" does on the Words panel. */
    bool writeFourBars()                                                     { return toPianoRoll (proc->getChantScore()); }
    /** And on the Notes part of the Acoustic panel: seventeen bars that show what Intelligent strings read. */
    bool writeStrokeBars()                                                   { return toPianoRoll (proc->getStrokeScore()); }

    /** A key of the keyboard in the window (a velocity of 0 lets it go), and whether one is shown as sounding. */
    void pressKey (int note, float velocity)                                 { if (velocity > 0.0f) proc->pressKey (note, velocity); else proc->releaseKey (note); }
    bool isKeySounding (int note) const                                      { return proc->isKeySounding (note); }

    /** The page a window opens on. */
    void openWindowOn (int page)                                             { proc->setWindowPage (page); }

private:
    using Lock = std::lock_guard<std::recursive_mutex>;

    struct Slot
    {
        PVoiceParams params = nullptr;   // FL's voice; FL keeps its FinalLevels up to date
        intptr_t tag = 0;                // FL's tag for this voice (host->Voice_Kill)
        NoteKey key = 0;
        int note = 60;
        float initVol = 0.8f;
        bool released = false, dying = false;
        int dyingFor = 0;                // samples since it was handed back to FL
        uint32_t order = 0, serial = 0;  // serial: part of the handle FL holds
        float bend = 0.0f, pan = 0.0f, gain = 1.0f, timbre = 0.5f, pressure = 0.0f;   // as last sent
    };

    // FL's levels -> the engine's per-note expression
    static void read (const Slot& s, float& bend, float& pan, float& gain, float& timbre, float& pressure) noexcept
    {
        const auto& f = s.params->FinalLevels;
        bend     = juce::jlimit (-96.0f, 96.0f, (kC5 + f.Pitch) / 100.0f - (float) s.note);
        pan      = juce::jlimit (-1.0f, 1.0f, f.Pan);
        gain     = juce::jlimit (0.0f, 4.0f, f.Vol / s.initVol);
        timbre   = juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * f.FCut);   // Mod X: centre = neutral
        pressure = juce::jlimit (0.0f, 1.0f, f.FRes);                 // Mod Y: centre = none, up = more
    }

    void follow (Slot& s) noexcept
    {
        float bend, pan, gain, timbre, pressure;
        read (s, bend, pan, gain, timbre, pressure);
        auto& e = proc->getEngine();
        auto differs = [] (float a, float b) { return std::abs (a - b) > 1.0e-6f; };
        if (differs (bend, s.bend))         { s.bend = bend;         e.setNotePitchBend (s.key, bend); }
        if (differs (pan, s.pan))           { s.pan = pan;           e.setNotePan (s.key, pan); }
        if (differs (gain, s.gain))         { s.gain = gain;         e.setNoteVolume (s.key, gain); }
        if (differs (timbre, s.timbre))     { s.timbre = timbre;     e.setNoteTimbre (s.key, timbre); }
        if (differs (pressure, s.pressure)) { s.pressure = pressure; e.setNotePressure (s.key, pressure); }
    }

    int freeSlot() const noexcept
    {
        for (int i = 0; i < kSlots; ++i)
            if (slots[(size_t) i].params == nullptr) return i;
        return -1;
    }

    // A voice handle is the slot's number (1..128) in the low byte and the note's serial above it.
    bool valid (TVoiceHandle h) const noexcept
    {
        const intptr_t i = (h & 0xFF) - 1;
        return h > 0 && i >= 0 && i < kSlots && slots[(size_t) i].params != nullptr && (intptr_t) slots[(size_t) i].serial == (h >> 8);
    }
    Slot& slotOf (TVoiceHandle h) noexcept { return slots[(size_t) ((h & 0xFF) - 1)]; }
    int toInt (int index) const noexcept { return (int) std::lround (params[index]->getValue() * (float) kScale); }

    void prepare (double sampleRate)
    {
        Lock l (m);
        processor->setRateAndBufferSizeDetails (sampleRate, kChunk);
        processor->prepareToPlay (sampleRate, kChunk);
    }

    void hint (int index)
    {
        auto* p = params[index];
        juce::String text = p->getName (100) + ": " + p->getCurrentValueAsText();
        if (p->getLabel().isNotEmpty() && ! text.endsWith (p->getLabel())) text << " " << p->getLabel();
        char buf[256];
        inPlainLetters (text).copyToUTF8 (buf, sizeof buf);
        fl->OnHint (HostTag, buf);
    }

    /** What FL Studio shows of a name is safe only without accents (the Elvish chants have some). */
    static juce::String inPlainLetters (const juce::String& text) { return text.replaceCharacters (juce::String::fromUTF8 ("ÄÖÕŠČäöõšč"), "AOOSCaoosc"); }

    // A phrase of Bowshots, or four bars of the choir, into this channel's piano roll, at the start of the pattern
    bool toPianoRoll (const std::vector<jousimies::dsp::BowMidiEvent>& ev)
    {
        if (ev.empty()) return false;
        const int q = ppq.load();
        std::vector<char> mem (sizeof (TNotesParams) + sizeof (TNoteParams) * ev.size());
        auto* np = reinterpret_cast<PNotesParams> (mem.data());
        np->Target = 1; np->Flags = 0; np->PatNum = -1; np->ChanNum = -1; np->Count = (int) ev.size();   // added to what is there
        for (size_t i = 0; i < ev.size(); ++i)
        {
            TNoteParams& n = np->NoteParams[i];
            n = {};
            n.Position = (int) std::lround (ev[i].at * q);
            n.Length   = std::max (1, (int) std::lround (ev[i].len * q));
            const float vol = juce::jlimit (0.01f, 1.0f, ev[i].vel);   // FL reads a float from 0 to 1 here, though the C++ header says int: a whole number is silence
            static_assert (sizeof n.Vol == sizeof vol);
            std::memcpy (&n.Vol, &vol, sizeof vol);
            n.Note     = (short) juce::jlimit (0, 127, ev[i].note);
            n.Color    = (short) juce::jlimit (0, 15, ev[i].colour);
            n.Pan      = juce::jlimit (-64, 64, (int) std::lround (ev[i].pan * 64.0f));
            n.FCut     = juce::jlimit (-1.0f, 1.0f, ev[i].modX);   // Mod X and Mod Y, as read() hears them
            n.FRes     = juce::jlimit (0.0f, 1.0f, ev[i].modY);
        }
        fl->Dispatcher (HostTag, FHD_AddNotesToPR, 0, (intptr_t) np);
        return true;
    }

    //==============================================================================
    // The window
    void openEditor (HWND parent)
    {
        closeEditor();
       #if JUCE_WINDOWS
        const juce::ScopedThreadDPIAwarenessSetter dpi ((void*) parent);
       #endif
        editor.reset (processor->createEditorIfNeeded());
        if (editor == nullptr) return;
        editor->setOpaque (true);
        editor->addToDesktop (0, (void*) parent);   // a child window inside FL's plugin frame
        editor->setTopLeftPosition (0, 0);
        editor->setVisible (true);
        editor->addComponentListener (this);
        EditorHandle = (HWND) editor->getWindowHandle();
    }

    void closeEditor()
    {
        if (editor != nullptr)
        {
            editor->removeComponentListener (this);
            editor.reset();
        }
        EditorHandle = 0;
    }

    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override
    {
        if (wasResized) fl->Dispatcher (HostTag, FHD_EditorResized, 0, 0);
    }

    //==============================================================================
    // Changes made in the window (or by a preset) go to FL from Idle_Public
    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float) override
    {
        if (! changeFromHost && index >= 0 && index < params.size())
            moved[(size_t) index] = true;
    }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override { dirty = true; }

    //==============================================================================
    juce::ScopedJuceInitialiser_GUI juceInit;   // first in, last out: JUCE's message loop runs inside FL's
    TFruityPlugHost* fl;
    std::unique_ptr<juce::AudioProcessor> processor;
    JousimiesProcessor* proc = nullptr;
    juce::Array<juce::AudioProcessorParameter*> params;
    std::unique_ptr<std::atomic<bool>[]> moved;
    std::atomic<bool> dirty { false }, playing { false };
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> ppq { 96 };
    int wordsTold = 0;                          // which words FL has been told of (see Idle_Public)

    std::recursive_mutex m;
    std::array<Slot, kSlots> slots {};
    uint32_t generation = 0, orderCounter = 0;
    float L[kChunk] {}, R[kChunk] {};

    std::unique_ptr<juce::AudioProcessorEditor> editor;
};

} // namespace

//==============================================================================
// For the tests: how often a safety net was needed since the library was loaded.
// which = 0: an engine started itself clean after a not-a-number; 1: a note slot was taken back.
#if JUCE_WINDOWS
extern "C" __declspec (dllexport) int JousimiesSafetyNetCount (int which)
#else
extern "C" __attribute__ ((visibility ("default"))) int JousimiesSafetyNetCount (int which)
#endif
{
    return which == 0 ? jousimies::dsp::engineRecoveryTotal().load() : slotsReclaimed.load();
}

// And "To piano roll" on the Words panel, without a window.
#if JUCE_WINDOWS
extern "C" __declspec (dllexport) bool JousimiesWriteFourBars (TFruityPlug* plugin)
#else
extern "C" __attribute__ ((visibility ("default"))) bool JousimiesWriteFourBars (TFruityPlug* plugin)
#endif
{
    return static_cast<FLPlugin*> (plugin)->writeFourBars();
}

// The same on the Notes part of the Acoustic panel.
#if JUCE_WINDOWS
extern "C" __declspec (dllexport) bool JousimiesWriteStrokeBars (TFruityPlug* plugin)
#else
extern "C" __attribute__ ((visibility ("default"))) bool JousimiesWriteStrokeBars (TFruityPlug* plugin)
#endif
{
    return static_cast<FLPlugin*> (plugin)->writeStrokeBars();
}

// The keyboard in the window: a key goes down (or up, at a velocity of 0). Gives back whether it sounds.
#if JUCE_WINDOWS
extern "C" __declspec (dllexport) bool JousimiesWindowKey (TFruityPlug* plugin, int note, float velocity, bool onlyAsk)
#else
extern "C" __attribute__ ((visibility ("default"))) bool JousimiesWindowKey (TFruityPlug* plugin, int note, float velocity, bool onlyAsk)
#endif
{
    auto* p = static_cast<FLPlugin*> (plugin);
    if (! onlyAsk) p->pressKey (note, velocity);
    return p->isKeySounding (note);
}

// The page the window opens on (0 Synth, 1 FX, 2 Bowshots, 3 Browser), for the stand-in host: a button of JUCE's takes no
// click that is only posted to the window while the real mouse is elsewhere.
#if JUCE_WINDOWS
extern "C" __declspec (dllexport) void JousimiesWindowPage (TFruityPlug* plugin, int page)
#else
extern "C" __attribute__ ((visibility ("default"))) void JousimiesWindowPage (TFruityPlug* plugin, int page)
#endif
{
    static_cast<FLPlugin*> (plugin)->openWindowOn (page);
}

#if JUCE_WINDOWS
extern "C" __declspec (dllexport) TFruityPlug* _stdcall CreatePlugInstance (TFruityPlugHost* host, TPluginTag tag)
{
    return new FLPlugin (host, tag);
}

extern "C" BOOL WINAPI DllMain (HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        juce::Process::setCurrentModuleInstanceHandle (instance);
    return TRUE;
}
#else
extern "C" __attribute__ ((visibility ("default"))) TFruityPlug* CreatePlugInstance (TFruityPlugHost* host, TPluginTag tag)
{
    return new FLPlugin (host, tag);
}
#endif
