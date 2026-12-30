/*
  ==============================================================================
    Jousimies - Tests/FLHostTest.cpp

    A stand-in for FL Studio. It loads the native FL plugin (Jousimies_x64.dll,
    or the .so on Linux) the way FL does, plays voices into it and checks what
    comes back: pitch, a slide on one note of a chord, per-note pan, notes
    handed back to FL, voice stealing, Bowshots (a held key plays the phrase), a host that never
    lets go of a note, ten minutes of playing (the soak test), parameters, saved state and, on
    Windows, the window inside a parent window and FL's menu on a right-click.

      JousimiesFLHostTest <path to the plugin> [folder for a window picture]

    Exit code 0 = every check passed.

    The host class follows TapparSAW's tests/FakeHost.cpp (MIT licence,
    Copyright (c) 2026 the TapparSAW author).
  ==============================================================================
*/
#ifdef _WIN32
 #define NOMINMAX
 #define _CRT_SECURE_NO_WARNINGS
 #include <windows.h>
 #include <objidl.h>
 #include <mmsystem.h>
 #include <mmreg.h>
#else
 #include <dlfcn.h>
#endif
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>
#include "fp_plugclass.h"

static TFruityPlug* plug = nullptr;
static int keyNote = -1, keyVelocity = -1, keysAsked = 0;   // the last note that the plugin's own keyboard has asked FL to play
static int kills = 0, changes = 0, hints = 0, dirtyCalls = 0, resized = 0, menuAsked = 0, menuParam = -1;
static double songAt = 0;       // where the song is, in beats; it moves while songRuns
static bool songRuns = false;
static bool deafHost = false;   // a host that is told a note is over and never answers
static std::vector<intptr_t> killedTags;
static float volumeOf (const TNoteParams& n) { float v; std::memcpy (&v, &n.Vol, sizeof v); return v; }   // as FL Studio reads it: a float from 0 to 1, whatever the header calls it
static std::vector<TNoteParams> written; static bool emptiesFirst = false;   // what the plugin has put into the piano roll last, and whether it wanted it empty first
static int colourOf[512] = {}, ticksOf[512] = {}, namesAsked = 0;   // what FL knows of a note: its colour in the piano roll, how long it will be (0: it does not say); and which names it was told have changed (a bit each)
static std::vector<TVoiceHandle> handles (512, 0);

struct Host final : TFruityPlugHost
{
    intptr_t _stdcall Dispatcher (TPluginTag, intptr_t id, intptr_t index, intptr_t value) override
    {
        if (id == FHD_GetMixingTime && index == 0) { ((TFPTime*) value)->t = songAt; ((TFPTime*) value)->t2 = 0; }
        if (id == FHD_SetDirty) ++dirtyCalls;
        if (id == FHD_EditorResized) ++resized;
        if (id == FHD_NoteOnOff) { keyNote = (int) (index & 0xFFFF); keyVelocity = (int) value; ++keysAsked; }
        if (id == FHD_NamesChanged) namesAsked |= 1 << (int) value;
        if (id == FHD_AddNotesToPR) { const auto* n = (const TNotesParams*) value; written.assign (n->NoteParams, n->NoteParams + n->Count); emptiesFirst = (n->Flags & NPF_EmptyFirst) != 0; }
        if (id == FHD_GetParamMenuEntry)   // FL's own entries for a parameter (as in TapparSAW's FakeHost)
        {
            static TParamMenuEntry e[4] = { { (char*) "Edit events", 0 }, { (char*) "-", 0 }, { (char*) "Create automation clip", 0 }, { (char*) "Link to controller...", 0 } };
            ++menuAsked; menuParam = (int) index;
            return value >= 0 && value < 4 ? (intptr_t) &e[value] : 0;
        }
        return 0;
    }
    void _stdcall OnParamChanged (TPluginTag, int, int) override { ++changes; }
    void _stdcall OnHint (TPluginTag, char*) override { ++hints; }
    void _stdcall ComputeLRVol_Old (float&, float&, int, float) override {}
    void _stdcall Voice_Release (intptr_t) override {}
    void _stdcall Voice_Kill (intptr_t tag, BOOL killHandle) override
    {
        ++kills;
        killedTags.push_back (tag);
        if (deafHost) return;
        if (killHandle && tag >= 0 && tag < (intptr_t) handles.size() && handles[(size_t) tag] > 0)
            plug->Voice_Kill (handles[(size_t) tag]);
        if (tag >= 0 && tag < (intptr_t) handles.size()) handles[(size_t) tag] = -1;
    }
    int _stdcall Voice_ProcessEvent (intptr_t tag, intptr_t id, intptr_t, intptr_t) override
    {
        if (tag < 0 || tag >= 512) return 0;
        return id == FPV_GetColor ? colourOf[tag] : id == FPV_GetLength ? (ticksOf[tag] > 0 ? ticksOf[tag] : -1) : 0;
    }
    void _stdcall LockMix() override {}
    void _stdcall UnlockMix() override {}
    void _stdcall MIDIOut_Delayed (TPluginTag, intptr_t) override {}
    void _stdcall MIDIOut (TPluginTag, intptr_t) override {}
    void _stdcall AddWave_32FM_32FS_Ramp (void*, void*, int, float, float, float&, float&) override {}
    void _stdcall AddWave_32FS_32FS_Ramp (void*, void*, int, float, float, float&, float&) override {}
    bool _stdcall LoadSample (TSampleHandle&, char*, PWaveFormatExtensible, int) override { return false; }
    void* _stdcall GetSampleData (TSampleHandle, int&) override { return nullptr; }
    void _stdcall CloseSample (TSampleHandle) override {}
    int _stdcall GetSongMixingTime() override { return 0; }
    double _stdcall GetSongMixingTime_A() override { return 0; }
    double _stdcall GetSongPlayingTime() override { return 0; }
    void _stdcall OnControllerChanged (TPluginTag, intptr_t, intptr_t) override {}
    void* _stdcall GetSendBuffer (intptr_t) override { return nullptr; }
    void _stdcall PlugMsg_Delayed (TPluginTag, intptr_t) override {}
    void _stdcall PlugMsg_Kill (TPluginTag, intptr_t) override {}
    void _stdcall GetSampleInfo (TSampleHandle, PSampleInfo) override {}
    void _stdcall DistWave_32FM (int, int, void*, int, float, float, float) override {}
    void* _stdcall GetMixBuffer (int) override { return nullptr; }
    void* _stdcall GetInsBuffer (TPluginTag, int) override { return nullptr; }
    bool _stdcall PromptEdit (int, int, char*, char*, int&) override { return false; }
    void _stdcall SuspendOutput() override {}
    void _stdcall ResumeOutput() override {}
    void _stdcall GetSampleRegion (TSampleHandle, int, PSampleRegion) override {}
    void _stdcall ComputeLRVol (float& l, float& r, float pan, float vol) override { l = vol * std::min (1.f, 1 - pan); r = vol * std::min (1.f, 1 + pan); }
    void _stdcall LockPlugin (TPluginTag) override {}
    void _stdcall UnlockPlugin (TPluginTag) override {}
    void _stdcall LockMix_Shared_Old() override {}
    void _stdcall UnlockMix_Shared_Old() override {}
    void _stdcall GetInBuffer (TPluginTag, intptr_t, PIOBuffer) override {}
    void _stdcall GetOutBuffer (TPluginTag, intptr_t, PIOBuffer) override {}
    TOutVoiceHandle _stdcall TriggerOutputVoice (TVoiceParams*, intptr_t, intptr_t) override { return -1; }
    void _stdcall OutputVoice_Release (TOutVoiceHandle) override {}
    void _stdcall OutputVoice_Kill (TOutVoiceHandle) override {}
    int _stdcall OutputVoice_ProcessEvent (TOutVoiceHandle, intptr_t, intptr_t, intptr_t) override { return 0; }
};

//==============================================================================
// A memory stream for SaveRestoreState
#ifdef _WIN32
static IStream* newStream() { IStream* s = nullptr; CreateStreamOnHGlobal (nullptr, TRUE, &s); return s; }
static void rewind (IStream* s) { LARGE_INTEGER zero {}; s->Seek (zero, STREAM_SEEK_SET, nullptr); }
static void freeStream (IStream* s) { s->Release(); }
#else
struct MemStream final : IStream
{
    std::vector<char> data; size_t pos = 0;
    void QueryInterface() override {}
    ULONG AddRef() override { return 1; }
    ULONG Release() override { return 1; }
    HRESULT Read (void* pv, ULONG cb, ULONG* got) override
    {
        const size_t n = std::min ((size_t) cb, data.size() - pos);
        std::memcpy (pv, data.data() + pos, n); pos += n; if (got) *got = (ULONG) n; return 0;
    }
    HRESULT Write (const void* pv, ULONG cb, ULONG* put) override
    {
        if (pos + cb > data.size()) data.resize (pos + cb);
        std::memcpy (data.data() + pos, pv, cb); pos += cb; if (put) *put = cb; return 0;
    }
    HRESULT Seek (LARGE_INTEGER, DWORD, ULARGE_INTEGER*) override { pos = 0; return 0; }
    HRESULT SetSize (ULARGE_INTEGER) override { return 0; }
    HRESULT CopyTo (IStream*, ULARGE_INTEGER, ULARGE_INTEGER*, ULARGE_INTEGER*) override { return 0; }
    HRESULT Commit (DWORD) override { return 0; }
    HRESULT Revert() override { return 0; }
    HRESULT LockRegion (ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return 0; }
    HRESULT UnlockRegion (ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return 0; }
    HRESULT Stat (void*, DWORD) override { return 0; }
    HRESULT Clone (IStream**) override { return 0; }
};
static IStream* newStream() { return new MemStream(); }
static void rewind (IStream* s) { static_cast<MemStream*> (s)->pos = 0; }
static void freeStream (IStream* s) { delete static_cast<MemStream*> (s); }
#endif

//==============================================================================
static const double kRate = 48000.0;
static const float kC5 = 6000.0f;   // FL sends pitch as cents from C5 (MIDI note 60)
static std::vector<float> outL, outR;
static int bad = 0;

static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); std::fflush (stdout); if (! ok) ++bad; }

static void render (int blocks, void (*each) (int) = nullptr)
{
    for (int b = 0; b < blocks; ++b)
    {
        if (each) each (b);
        float buf[256][2] = {};
        int n = 256;
        plug->Gen_Render ((PWAV32FS) buf, n);
        for (auto& f : buf) { outL.push_back (f[0]); outR.push_back (f[1]); }
        if (songRuns) songAt += 256.0 / kRate * 2.0;      // (120 beats a minute)
    }
}

// Goertzel-style level of one frequency over a Hann window (left channel)
static double level (double hz, size_t from, size_t n)
{
    double re = 0, im = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * 3.14159265358979 * (double) i / (double) n);
        const double p = 2 * 3.14159265358979 * hz * (double) i / kRate;
        re += outL[from + i] * w * std::cos (p);
        im += outL[from + i] * w * std::sin (p);
    }
    return 2 * std::hypot (re, im) / (double) n;
}
// Detuned saws and drift spread a note a little: sum the energy around the pitch.
static double band (double hz, size_t from, size_t n)
{
    double e = 0;
    for (double c = -15; c <= 15; c += 5) { const double l = level (hz * std::exp2 (c / 1200), from, n); e += l * l; }
    return std::sqrt (e);
}
static double energy (const std::vector<float>& x, size_t from, size_t to) { double e = 0; for (size_t i = from; i < to; ++i) e += (double) x[i] * x[i]; return e; }

static int param (const char* name)
{
    char b[300];
    for (int i = 0; i < plug->Info->NumParams; ++i) { plug->GetName (FPN_Param, i, 0, b); if (! std::strcmp (b, name)) return i; }
    std::printf ("      (no parameter called \"%s\")\n", name);
    return -1;
}
static void setp (const char* name, float norm) { const int i = param (name); if (i >= 0) plug->ProcessParam (i, (int) std::lround (norm * 65536), REC_UpdateValue); }
static int getp (const char* name) { const int i = param (name); return i >= 0 ? plug->ProcessParam (i, 0, REC_GetValue) : -1; }

static TVoiceParams voices[512];
static TVoiceHandle on (int tag, float absCents, float pan = 0, float vol = 0.8f)
{
    TVoiceParams& v = voices[tag];
    v = {};
    v.InitLevels = { pan, vol, absCents - kC5, 0, 0 };
    v.FinalLevels = v.InitLevels;
    handles[(size_t) tag] = plug->TriggerVoice (&v, tag);
    return handles[(size_t) tag];
}
static void off (int tag) { if (handles[(size_t) tag] > 0) plug->Voice_Release (handles[(size_t) tag]); }

#ifdef _WIN32
static void pump (int ms)
{
    MSG m; const DWORD t = GetTickCount();
    do { while (PeekMessageA (&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&m); DispatchMessageA (&m); } Sleep (5); }
    while (GetTickCount() - t < (DWORD) ms);
}
static void shot (HWND w, const std::string& path)   // a 24-bit BMP of the window
{
    RECT r; GetClientRect (w, &r);
    HDC dc = GetDC (w), mem = CreateCompatibleDC (dc);
    BITMAPINFO bi {}; bi.bmiHeader = { sizeof bi.bmiHeader, r.right, -r.bottom, 1, 24, BI_RGB, 0, 0, 0, 0, 0 };
    void* bits = nullptr; HBITMAP b = CreateDIBSection (dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    SelectObject (mem, b); PrintWindow (w, mem, PW_CLIENTONLY);
    const DWORD size = (DWORD) (((r.right * 3 + 3) & ~3) * r.bottom);
    BITMAPFILEHEADER h { 0x4D42, 54 + size, 0, 0, 54 };
    if (FILE* f = std::fopen (path.c_str(), "wb")) { std::fwrite (&h, 14, 1, f); std::fwrite (&bi.bmiHeader, 40, 1, f); std::fwrite (bits, size, 1, f); std::fclose (f); }
    DeleteDC (mem); DeleteObject (b); ReleaseDC (w, dc);
}
static std::string inFrontOf (HWND w, int x, int y)   // another program's window over that place of ours: what it is ("" = none)
{
    POINT at { x, y };
    ClientToScreen (w, &at);
    const HWND top = WindowFromPoint (at);
    if (top == w || IsChild (w, top)) return {};
    char kind[128] = "nothing at all", title[128] = "";
    if (top != nullptr) { GetClassNameA (top, kind, sizeof kind); GetWindowTextA (GetAncestor (top, GA_ROOT), title, sizeof title); }
    return std::string (kind) + " \"" + title + "\"";
}
#endif

int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);   // every line shows at once, also if a check should crash
    if (argc < 2) { std::printf ("usage: JousimiesFLHostTest <plugin> [picture folder]\n"); return 2; }
    using Create = TFruityPlug* (_stdcall*) (TFruityPlugHost*, TPluginTag);
#ifdef _WIN32
    HMODULE lib = LoadLibraryA (argv[1]);
    if (! lib) { std::printf ("could not load %s (error %lu)\n", argv[1], GetLastError()); return 2; }
    auto make = (Create) GetProcAddress (lib, "CreatePlugInstance");
#else
    void* lib = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL);
    if (! lib) { std::printf ("could not load %s: %s\n", argv[1], dlerror()); return 2; }
    auto make = (Create) dlsym (lib, "CreatePlugInstance");
#endif
    if (! make) { std::printf ("CreatePlugInstance is not exported\n"); return 2; }
    using Count = int (*) (int); using Write = bool (*) (TFruityPlug*); using WindowKey = bool (*) (TFruityPlug*, int, float, bool);
    using WindowPage = void (*) (TFruityPlug*, int);
#ifdef _WIN32
    auto safetyNets = (Count) GetProcAddress (lib, "JousimiesSafetyNetCount");
    auto writeFourBars = (Write) GetProcAddress (lib, "JousimiesWriteFourBars");
    auto writeStrokeBars = (Write) GetProcAddress (lib, "JousimiesWriteStrokeBars");
    auto windowKey = (WindowKey) GetProcAddress (lib, "JousimiesWindowKey");
    auto windowPage = (WindowPage) GetProcAddress (lib, "JousimiesWindowPage");
#else
    auto safetyNets = (Count) dlsym (lib, "JousimiesSafetyNetCount");
    auto writeFourBars = (Write) dlsym (lib, "JousimiesWriteFourBars");
    auto writeStrokeBars = (Write) dlsym (lib, "JousimiesWriteStrokeBars");
    auto windowKey = (WindowKey) dlsym (lib, "JousimiesWindowKey");
    auto windowPage = (WindowPage) dlsym (lib, "JousimiesWindowPage");
#endif

    Host host {};
    host.HostVersion = 26002000;
    plug = make (&host, 42);
    check (plug != nullptr && plug->HostTag == 42 && plug->Info != nullptr && ! std::strcmp (plug->Info->LongName, "Jousimies")
           && (plug->Info->Flags & FPF_NewVoiceParams) && (plug->Info->Flags & FPF_Generator), "plugin created as an FL generator called Jousimies");
    if (! plug) return 1;
    std::printf ("      %d parameters\n", plug->Info->NumParams);
    // FL Studio stores automation and controller links by a parameter's position, so new ones only ever
    // go at the end. The number stands for the names of the first 309, in their order, as they are in
    // 0.8.0 (FNV-1a over the names, one per line).
    {
        const int kCount = 375, kSettled = 309;
        const uint64_t kNames = 0xb285e0f3f5c59fedull;
        uint64_t h = 14695981039346656037ull;
        for (int i = 0; i < std::min (kSettled, plug->Info->NumParams); ++i)
        {
            char name[300] = {};
            plug->GetName (FPN_Param, i, 0, name);
            for (const char* c = name; *c != 0; ++c) h = (h ^ (uint8_t) *c) * 1099511628211ull;
            h = (h ^ (uint8_t) '\n') * 1099511628211ull;
        }
        std::printf ("      the first %d parameters stand for %016llx\n", kSettled, (unsigned long long) h);
        check (plug->Info->NumParams == kCount && h == kNames, "all 375 parameters are there, and the first 309 are where they were");
    }
    // The Acoustic engine is off when the plugin opens, and its controls start at the sound it was tuned at. The choir's
    // start at nothing: a song that knows nothing of them keeps its singers.
    {
        static const char* const start[][2] = {
            { "String Engine", "Classic" }, { "Acoustic Players", "4" }, { "Acoustic Bow", "55 %" }, { "Acoustic Position", "50 %" }, { "Acoustic Vibrato", "50 %" },
            { "Acoustic Human", "50 %" }, { "Acoustic Size", "0 %" }, { "Acoustic Mute", "0 %" }, { "Acoustic Rosin", "50 %" }, { "Acoustic Machine", "0 %" },
            { "Acoustic Articulation", "Sustain" }, { "Acoustic Frill", "None" }, { "Acoustic Frill Amount", "50 %" }, { "Acoustic Instrument", "Orchestra" },
            { "Acoustic Quality", "Normal" }, { "Acoustic Movement", "50 %" }, { "Acoustic Texture", "50 %" }, { "Acoustic Strings", "Even" },
            { "Acoustic Violin", "Full" }, { "Acoustic Solo", "0 %" },
            { "Acoustic Length", "50 %" }, { "Acoustic Knock", "50 %" }, { "Acoustic Section", "Off" }, { "Acoustic Stage", "0 %" },
            { "Voices Section", "Off" }, { "Voices Stage", "0 %" }, { "Voices Nose", "0 %" }, { "Voices Model", "0.6" },
            { "Voices Word 1", "None" }, { "Voices Chant Pace", "Free" }, { "Voices Chant Length", "75 %  Full" }, { "Voices Each Key", "Whole chant" },
            { "Voices Word 2", "None" }, { "Voices Word 3", "None" }, { "Voices Word 4", "None" }, { "Voices Word 5", "None" }, { "Voices Word 6", "None" }, { "Voices Word 7", "None" }, { "Voices Word 8", "None" },
            { "Voices Word 9", "None" }, { "Voices Word 10", "None" }, { "Voices Word 11", "None" }, { "Voices Word 12", "None" }, { "Voices Word 13", "None" }, { "Voices Word 14", "None" }, { "Voices Word 15", "None" }, { "Voices Word 16", "None" },
            { "Voices Words By", "In turn" }, { "Voices Robot", "Off" }, { "Voices Type", "By note" }, { "Voices Register", "By note" } };
        bool right = true;
        for (int k = 0; k < (int) std::size (start); ++k)
        {
            char text[300] = {};
            const int i = param (start[k][0]);
            if (i >= 0) plug->GetName (FPN_ParamValue, i, plug->ProcessParam (i, 0, REC_GetValue), text);
            if (i != 255 + k || std::strncmp (text, start[k][1], std::strlen (start[k][1])) != 0) { right = false; std::printf ("      %s is number %d and reads \"%s\"\n", start[k][0], i, text); }
        }
        check (right, "fifty-one of the Acoustic engine and the choir start where they should");
        // The strings that read their notes (1.0.0) are the last: off when the plugin opens, every note colour on the stroke it comes with.
        static const char* const reading[][2] = {
            { "Acoustic Intelligent", "Off" },
            { "Acoustic Colour 1", "Auto" }, { "Acoustic Colour 2", "Bowed" }, { "Acoustic Colour 3", "Staccato" }, { "Acoustic Colour 4", "Spiccato" },
            { "Acoustic Colour 5", "Pizzicato" }, { "Acoustic Colour 6", "Tremolo" }, { "Acoustic Colour 7", "Marcato" }, { "Acoustic Colour 8", "Harmonics" },
            { "Acoustic Colour 9", "Snap pizzicato" }, { "Acoustic Colour 10", "Col legno" }, { "Acoustic Colour 11", "Auto" }, { "Acoustic Colour 12", "Auto" },
            { "Acoustic Colour 13", "Auto" }, { "Acoustic Colour 14", "Auto" }, { "Acoustic Colour 15", "Auto" }, { "Acoustic Colour 16", "Auto" },
            { "Acoustic Stroke Sensitivity", "Velocity 64" }, { "Acoustic Legato Glide", "50 %" }, { "Acoustic Vibrato Delay", "400 ms" }, { "Acoustic Intonation", "50 %  Natural" },
            { "Acoustic Auto Short Notes", "Pluck or bounce" }, { "Acoustic Auto Note Lengths", "400 ms" }, { "Acoustic Auto Tremolo", "On" }, { "Acoustic Plain Velocity", "Velocity 56" },
            // (how much of the wooden box is heard: nothing more, as the boxes always were; how hard a tremolo shakes: as it did)
            { "Acoustic Body", "0 %" }, { "Acoustic Tremolo Depth", "50 %" },
            // (the string under a bow: at nothing, so the wave of a player is drawn as it always was)
            { "Acoustic Bowed String", "0 %" },
            // (a fall waits this long after the key is up: not at all, as it always did)
            { "Acoustic Fall After", "0 ms" },
            // (how fast a frill goes: as fast as it always did)
            { "Acoustic Frill Speed", "100 %" },
            // (the singers: nothing of a life of their own, and their vibrato as it always was)
            { "Voices Alive", "0 %" }, { "Voices Vibrato Speed", "100 %" }, { "Voices Vibrato Build", "Natural" } };
        right = true;
        for (int k = 0; k < (int) std::size (reading); ++k)
        {
            char text[300] = {};
            const int i = param (reading[k][0]);
            if (i >= 0) plug->GetName (FPN_ParamValue, i, plug->ProcessParam (i, 0, REC_GetValue), text);
            if (i != 309 + k || std::strcmp (text, reading[k][1]) != 0) { right = false; std::printf ("      %s is number %d and reads \"%s\"\n", reading[k][0], i, text); }
        }
        // (behind them the seventeen of the automation in a phrase, and one more: how plainly the singers say their words)
        {
            char text[300] = {};
            const int i = param ("Voices Detail");
            if (i >= 0) plug->GetName (FPN_ParamValue, i, plug->ProcessParam (i, 0, REC_GetValue), text);
            if (i != 309 + (int) std::size (reading) + 17 || std::strcmp (text, "0 %") != 0) { right = false; std::printf ("      Voices Detail is number %d and reads \"%s\"\n", i, text); }
        }
        // (and the type of the main filter: the one it always was)
        {
            char text[300] = {};
            const int i = param ("Filter Type");
            if (i >= 0) plug->GetName (FPN_ParamValue, i, plug->ProcessParam (i, 0, REC_GetValue), text);
            if (i != 309 + (int) std::size (reading) + 18 || std::strcmp (text, "Low-pass 24 dB") != 0) { right = false; std::printf ("      Filter Type is number %d and reads \"%s\"\n", i, text); }
        }
        // (what makes a hit of one key, and who cries out: nothing of it)
        {
            static const char* const hits[][2] = { { "Chord on a Key", "One note" }, { "One Shot", "Off" }, { "Tail", "0 %" },
                                                   { "Cry", "Off" }, { "Cry Says", "Ah" }, { "Cry People", "1" }, { "Cry Women", "0 %" }, { "Cry Grit", "0 %" }, { "Cry Scoop", "15 %" }, { "Cry Fall", "15 %" }, { "Cry Singer", "1" }, { "Cry Fierce", "0 %" }, { "Cry Steady", "0 %" }, { "Cry Diction", "0 %" } };
            for (int k = 0; k < (int) std::size (hits); ++k)
            {
                char text[300] = {};
                const int i = param (hits[k][0]);
                if (i >= 0) plug->GetName (FPN_ParamValue, i, plug->ProcessParam (i, 0, REC_GetValue), text);
                if (i != 309 + (int) std::size (reading) + 19 + k || std::strcmp (text, hits[k][1]) != 0) { right = false; std::printf ("      %s is number %d and reads \"%s\"\n", hits[k][0], i, text); }
            }
        }
        check (right && plug->Info->NumParams == 309 + (int) std::size (reading) + 33, "the forty-four, of the strings that read their notes and of the singers, start where they should");
        // FL shows these texts in its hint bar: a value names its unit once, whatever else it says.
        int twice = 0;
        for (int i = 0; i < plug->Info->NumParams; ++i)
        {
            char text[300] = {};
            plug->GetName (FPN_ParamValue, i, plug->ProcessParam (i, 0, REC_GetValue), text);
            const char* first = std::strchr (text, '%');
            if (first != nullptr && std::strchr (first + 1, '%') != nullptr) { ++twice; std::printf ("      number %d reads \"%s\"\n", i, text); }
        }
        check (twice == 0, "no value says its unit twice");
    }

    plug->Dispatcher (FPD_SetSampleRate, 0, (intptr_t) kRate);
    { float bpm = 120; int v; std::memcpy (&v, &bpm, 4); plug->ProcessEvent (FPE_Tempo, v, 0); }

    // A plain, steady sound so pitches can be measured
    setp ("Detune", 0); setp ("Drift", 0); setp ("Sub Level", 0); setp ("Ensemble Mix", 0); setp ("Granular Mix", 0);
    setp ("Choir", 0); setp ("Gate", 0); setp ("Bowshots", 0); setp ("Attack", 0); setp ("Velocity", 0);
    setp ("Delay Mix", 0); setp ("Reverb Mix", 0);      // the opening preset has a little of both
    check (getp ("Ensemble Mix") == 0 && getp ("Detune") == 0, "parameters set by FL read back");
    {
        char text[300] = {}; const int i = param ("Cutoff");
        plug->GetName (FPN_ParamValue, i, 32768, text);
        std::printf ("      Cutoff at half way reads \"%s\"\n", text);
        check (std::strlen (text) > 0, "FL gets parameter values as text");
    }
    plug->Idle_Public();
    const int changesBefore = changes;
    plug->Idle_Public();
    check (changes == changesBefore, "values FL itself sets are not echoed back to it");

    // 1) one note
    on (0, 6900);   // A4
    render (120);
    {
        const size_t from = outL.size() - 16384;
        const double a = band (440, from, 16384), next = band (466.16, from, 16384);
        std::printf ("      440 Hz %.4f, a semitone up %.5f\n", a, next);
        check (a > 0.005 && a > 10 * next, "an FL note A4 plays at 440 Hz");
    }
    off (0);
    render (400);
    check (kills >= 1 && handles[0] == -1, "a released note is handed back to FL when it has rung out");

    // 2) a chord, and a slide on its top note only
    on (1, 6000); on (2, 6400);   // C4 + E4
    render (60);
    render (100, [] (int i) { voices[2].FinalLevels.Pitch = 400 + 1200.f * std::min (1.f, (float) i / 40.f); });   // E4 -> E5
    {
        const size_t from = outL.size() - 16384;
        const double c4 = band (261.63, from, 16384), e4 = band (329.63, from, 16384), e5 = band (659.26, from, 16384);
        std::printf ("      after the slide: C4 %.4f, E4 %.5f, E5 %.4f\n", c4, e4, e5);
        check (e5 > 5 * e4, "an FL slide moves its note an octave up");
        check (c4 > 5 * e4 && c4 > 0.003, "the other note of the chord stays where it was");
    }
    off (1); off (2);
    render (400);

    // 3) per-note pan
    {
        const size_t from = outL.size();
        on (3, 6000, -1.0f);
        render (80);
        const double l = energy (outL, from, outL.size()), r = energy (outR, from, outR.size());
        std::printf ("      left %.3f, right %.5f\n", l, r);
        check (l > 20 * r, "a note panned left in the piano roll plays on the left");
        off (3);
        render (400);
    }

    // 4) 48 notes at once: the engine plays 32, every note still goes back to FL
    {
        const int k0 = kills;
        for (int k = 0; k < 48; ++k) { on (100 + k, 3600.f + 100.f * (float) k, 0, 0.3f); if (k % 4 == 0) render (1); }
        render (20);
        const int stolen = kills - k0;
        std::printf ("      %d of 48 notes handed back while held (stolen by newer ones)\n", stolen);
        check (stolen >= 48 - 32 - 2, "the oldest notes make room for new ones (32 voices)");
        for (int k = 0; k < 48; ++k) off (100 + k);
        render (500);
        check (kills - k0 == 48, "all 48 notes are handed back in the end");
    }

    // 5) Bowshots: on, a held key plays the phrase and stays with FL; letting go stops it
    {
        setp ("Bowshots", 1); setp ("Bowshots Hold", 0);
        const int k0 = kills; const size_t from = outL.size();
        on (5, 4800);   // C3
        render (300);
        const double e = energy (outL, from, outL.size());
        std::printf ("      Bowshots energy %.4f\n", e);
        check (e > 1e-2, "holding a key with Bowshots on plays the phrase");
        check (kills == k0, "the held key is not handed back while Bowshots uses it");
        off (5);
        render (800);
        check (kills == k0 + 1, "letting go hands the key back");
        const size_t quiet = outL.size();
        render (200);
        check (energy (outL, quiet, outL.size()) < 1e-4, "and the phrase stops");

        // Hold: the phrase goes on after the key, which FL gets back all the same
        setp ("Bowshots Hold", 1);
        on (5, 4800);
        render (200);
        off (5);
        render (600);
        const size_t held = outL.size();
        render (300);
        check (kills == k0 + 2, "with Hold the released key still goes back to FL");
        check (energy (outL, held, outL.size()) > 1e-2, "with Hold the phrase plays on after the key");
        setp ("Bowshots", 0); setp ("Bowshots Hold", 0);
        render (1500);
        const size_t after = outL.size();
        render (200);
        check (energy (outL, after, outL.size()) < 1e-4, "switching Bowshots off ends it");
    }

    // 5s) Stop in FL Studio stops the phrase as well, and nothing brings it back: not the key whose release comes after the Stop,
    //     not Hold, and not the emptied delays (FPD_Flush), after which the phrase used to go on with its next note
    {
        const auto soundsAfter = [] { render (600); const size_t from = outL.size(); render (400); return energy (outL, from, outL.size()); };
        const auto stopped = [&] (const char* what, bool holds, bool letGoFirst, bool inSong, bool empties)
        {
            setp ("Bowshots", 1); setp ("Bowshots Hold", holds ? 1.0f : 0.0f);
            const int k0 = kills;
            if (inSong) { plug->Dispatcher (FPD_SetPlaying, 0, 1); songAt = 0; songRuns = true; }
            on (5, 4800);
            render (200);
            if (letGoFirst) { off (5); render (100); }
            const size_t from = outL.size();
            render (300);
            const double before = energy (outL, from, outL.size());
            if (inSong || ! empties) plug->Dispatcher (FPD_SetPlaying, 0, 0);
            songRuns = false;
            if (empties) plug->Dispatcher (FPD_Flush, 0, 0);
            if (! letGoFirst) off (5);
            const double after = soundsAfter();
            std::printf ("      %s: %.4f before Stop, %.6f after\n", what, before, after);
            check (before > 1e-2 && after < 1e-4, what);
            check (kills == k0 + 1, "and the key goes back to FL");
        };
        stopped ("Stop ends a phrase that Hold keeps",                        true,  true,  true,  false);
        stopped ("Stop ends it with the key still down, let go afterwards",    true,  false, true,  false);
        stopped ("Stop ends it when FL empties the delays too",                true,  true,  true,  true);
        stopped ("Stop ends it while the song stands still",                   true,  true,  false, false);
        stopped ("and so does an emptying of the delays by itself",            true,  true,  false, true);

        const size_t from = outL.size();
        on (5, 4800);
        render (300);
        check (energy (outL, from, outL.size()) > 1e-2, "a key pressed after Stop plays the phrase again");
        off (5);
        setp ("Bowshots", 0); setp ("Bowshots Hold", 0);
        render (1500);
    }

    // 5a) Words by note colour: the choir sings a held vowel for each of three colours. A is full around 1 kHz, E (as in "see") has next
    //     to nothing there and much between 2 and 3.5 kHz, U has neither.
    {
        const auto choice = [] (const char* name, const char* value)      // (a choice by its text)
        {
            const int i = param (name);
            for (int v = 0; i >= 0 && v <= 65536; v += 64)
            {
                char text[300] = {};
                plug->GetName (FPN_ParamValue, i, v, text);
                if (! std::strcmp (text, value)) { plug->ProcessParam (i, v, REC_UpdateValue); return; }
            }
            std::printf ("      (\"%s\" has no \"%s\")\n", name, value); ++bad;
        };
        const auto nameOf = [] (int section, int index) { char text[300] = {}; plug->GetName (section, index, 0, text); return std::string (text); };
        const auto between = [] (double lo, double hi, size_t from, size_t n) { double e = 0; for (double hz = lo; hz < hi; hz += 20.0) { const double l = level (hz, from, n); e += l * l; } return 10.0 * std::log10 (e + 1e-20); };
        plug->Idle_Public(); namesAsked = 0;
        const bool unnamed = nameOf (FPN_VoiceColor, 0).empty();
        choice ("Choir Engine", "Voices"); setp ("XY Strings-Choir", 1); setp ("Voices Model", 1);
        choice ("Voices Word 1", "Ah"); choice ("Voices Word 2", "Ee"); choice ("Voices Word 3", "Oo"); choice ("Voices Words By", "Note colour");
        plug->Idle_Public();
        std::printf ("      FL calls the second colour \"%s\" and the eighth \"%s\"\n", nameOf (FPN_VoiceColor, 1).c_str(), nameOf (FPN_VoiceColor, 7).c_str());
        check (unnamed && nameOf (FPN_VoiceColor, 1) == "2 Ee" && nameOf (FPN_VoiceColor, 7) == "8 Ah" && (namesAsked >> FPN_VoiceColor & 1) != 0, "the note colours carry the names of their words, and FL is told when they change");
        check (nameOf (FPN_Semitone, 25).empty(), "and no key does");

        double colours[4] = {};
        for (int c = 0; c < 4; ++c)
        {
            colourOf[10 + c] = c == 3 ? 7 : c;            // (the last one has no word)
            on (10 + c, 5700); render (190); off (10 + c);
            const size_t n = 32768, from = outL.size() - n;
            colours[c] = between (2000, 3500, from, n) - between (700, 1300, from, n);
            render (260);
        }
        std::printf ("      2 to 3.5 kHz against 0.7 to 1.3 kHz: Ah %.1f dB, Ee %.1f dB, Oo %.1f dB, a colour without a word %.1f dB\n", colours[0], colours[1], colours[2], colours[3]);
        check (colours[1] > colours[0] + 10.0 && colours[2] < colours[1] - 6.0, "every colour of note sings its own word");
        check (std::abs (colours[3] - colours[0]) < 5.0, "a colour without a word sings the first one");

        // two colours at once, and a slide of the second: FL moves the notes of one colour, and we the note that it moves
        colourOf[14] = 0; colourOf[15] = 1;
        on (14, 5700); on (15, 6400);
        render (60);
        render (160, [] (int i) { voices[15].FinalLevels.Pitch = 400 + 700.f * std::min (1.f, (float) i / 40.f); });   // E4 -> B4
        {
            const size_t from = outL.size() - 16384;
            const double a3 = band (220.0, from, 16384), e4 = band (329.63, from, 16384), b4 = band (493.88, from, 16384);
            std::printf ("      after the slide: A3 %.4f, E4 %.5f, B4 %.4f\n", a3, e4, b4);
            check (b4 > 4 * e4 && a3 > 0.002, "a slide moves the note of its colour and leaves the other colour where it was");
        }
        off (14); off (15); render (300);

        // how long a note will be: FL says so, and the word is in time for it. (Dona on a note of three seconds: its first vowel has its share.)
        const auto turnsAt = [&] (int ticks)      // when the second vowel comes: A has far more above 700 Hz than O
        {
            colourOf[16] = 0; ticksOf[16] = ticks;
            const size_t from = outL.size();
            on (16, 5700); render (563); off (16);      // (three seconds)
            double at = -1.0; std::vector<double> bright;
            for (size_t k = 0; from + (k + 1) * 2400 <= outL.size(); ++k) bright.push_back (between (900, 1300, from + k * 2400, 2400) - between (400, 600, from + k * 2400, 2400));
            const auto raw = bright;                    // (overtones come and go by themselves: the middle one of every quarter second counts)
            for (size_t k = 2; k + 2 < raw.size(); ++k) { std::vector<double> five (raw.begin() + (std::ptrdiff_t) k - 2, raw.begin() + (std::ptrdiff_t) k + 3); std::sort (five.begin(), five.end()); bright[k] = five[2]; }
            const double low = *std::min_element (bright.begin() + 4, bright.end() - 4), high = *std::max_element (bright.begin() + 4, bright.end() - 4);
            for (size_t k = 4; at < 0.0 && k < bright.size(); ++k) if (bright[k] > 0.5 * (low + high)) at = 0.05 * (double) k;
            render (300);
            ticksOf[16] = 0;
            return at;
        };
        choice ("Voices Word 1", "Dona"); setp ("Voices Chant Length", 1);
        const double unknown = turnsAt (0), known = turnsAt (576);      // (96 ticks a beat, 120 beats a minute)
        std::printf ("      Dona on a note of three seconds: the A comes after %.2f s, and after %.2f s where FL says how long the note will be\n", unknown, known);
        check (unknown > 0.1 && known > unknown + 0.5 && known < 2.2, "FL tells how long a note will be, and both syllables have their share of it");

        // four bars for four voices: they come into the piano roll in the colours of their words, beside what is there already
        choice ("Voices Word 1", "Sanctu"); choice ("Voices Word 2", "Domi"); choice ("Voices Word 3", "Caeli"); choice ("Voices Word 8", "Amen"); choice ("Voices Word 13", "Ah"); choice ("Voices Word 16", "Oo");
        written.clear();
        {
            const bool done = writeFourBars (plug); std::set<int> used; int last = 0; bool sensible = true;
            for (const auto& n : written) { used.insert (n.Color); last = std::max (last, n.Position + n.Length); sensible = sensible && n.Position % 96 == 0 && n.Length >= 96 && volumeOf (n) >= 0.5f && volumeOf (n) <= 1.0f && n.Note >= 40 && n.Note <= 74; }
            std::printf ("      %d notes, %.2f bars, in %d colours\n", (int) written.size(), last / 384.0, (int) used.size());
            check (done && written.size() == 15 && used == std::set<int> { 0, 1, 2, 7, 12, 15 } && last == 1488 && sensible && ! emptiesFirst, "four bars for four voices go to the piano roll, each word in its colour");
        }
        for (const char* word : { "Voices Word 8", "Voices Word 13", "Voices Word 16" }) choice (word, "None");
        choice ("Voices Word 2", "Ee"); choice ("Voices Word 3", "Oo");

        // low keys: they are silent, call for a word, and have its name in the piano roll
        choice ("Voices Word 1", "Ah"); choice ("Voices Words By", "Low keys");
        namesAsked = 0; plug->Idle_Public();
        render (4);
        const int k0 = kills; const size_t quiet = outL.size();
        on (17, 2500); render (100);
        check (energy (outL, quiet, outL.size()) < 1e-6 && kills == k0 + 1, "a low key does not sound and is handed back at once");
        on (18, 5700); render (190); off (18);
        {
            const size_t n = 32768, from = outL.size() - n;
            const double second = between (2000, 3500, from, n) - between (700, 1300, from, n);
            check (second > colours[0] + 10.0 && nameOf (FPN_Semitone, 25) == "2 Ee" && nameOf (FPN_Semitone, 60).empty() && nameOf (FPN_VoiceColor, 1).empty() && (namesAsked >> FPN_Semitone & 1) != 0,
                   "what is played after it sings the word it calls for, and the piano roll has its name on that key");
        }
        render (300);
        for (const char* word : { "Voices Word 1", "Voices Word 2", "Voices Word 3" }) choice (word, "None");
        choice ("Voices Words By", "In turn"); choice ("Choir Engine", "Classic"); setp ("XY Strings-Choir", 0.5f); setp ("Voices Model", 0); setp ("Voices Chant Length", 0.75f);
        for (int& c : colourOf) c = 0;
        render (300);

        // 5b) Intelligent strings: the colour of a note chooses its stroke, FL shows what every colour plays, and a note whose length
        //     FL knows is read before it sounds.
        namesAsked = 0; plug->Idle_Public();
        const bool bare = nameOf (FPN_VoiceColor, 0).empty();
        choice ("String Engine", "Acoustic"); setp ("XY Strings-Choir", 0); setp ("Acoustic Intelligent", 1);
        plug->Idle_Public();
        std::printf ("      FL calls the first colour \"%s\", the fifth \"%s\" and the ninth \"%s\"\n", nameOf (FPN_VoiceColor, 0).c_str(), nameOf (FPN_VoiceColor, 4).c_str(), nameOf (FPN_VoiceColor, 8).c_str());
        check (bare && nameOf (FPN_VoiceColor, 0) == "Auto" && nameOf (FPN_VoiceColor, 4) == "Pizzicato" && nameOf (FPN_VoiceColor, 8) == "Snap pizzicato" && (namesAsked >> FPN_VoiceColor & 1) != 0,
               "Intelligent strings: the note colours carry the names of their strokes");
        namesAsked = 0; choice ("Acoustic Colour 5", "Tremolo"); plug->Idle_Public();
        const bool renamed = nameOf (FPN_VoiceColor, 4) == "Tremolo" && (namesAsked >> FPN_VoiceColor & 1) != 0;
        choice ("Acoustic Colour 5", "Pizzicato"); plug->Idle_Public();
        check (renamed && nameOf (FPN_VoiceColor, 4) == "Pizzicato", "and FL is told when a colour gets another stroke");

        // a key that is held for a second: the colour that bows sounds on, the colour that plucks has rung out
        const auto held = [&] (int tag, int colour, int ticks, float vol, double* first = nullptr)
        {
            colourOf[tag] = colour; ticksOf[tag] = ticks;
            const size_t from = outL.size();
            on (tag, 6900, 0, vol); render (190); off (tag);
            const double early = energy (outL, from + 2400, from + 12000), late = energy (outL, from + 36000, from + 45600);
            if (first != nullptr) *first = energy (outL, from, from + 1200) / (energy (outL, from, from + 12000) + 1e-12);
            render (300);
            ticksOf[tag] = 0;
            return 10.0 * std::log10 ((late + 1e-12) / (early + 1e-12));
        };
        const double bowedOn = held (20, 1, 0, 0.6f), pluckedOn = held (21, 4, 0, 0.6f);
        std::printf ("      a held A4, its last fifth of a second against its first: colour 2 (bowed) %+.1f dB, colour 5 (pizzicato) %+.1f dB\n", bowedOn, pluckedOn);
        check (bowedOn > -6.0 && pluckedOn < -20.0, "Intelligent strings: a note is bowed or plucked as its colour says");

        // the first colour reads by itself: a soft note that FL says is very short is plucked from its first moment (most of what
        // sounds in its first quarter second is there in the first fortieth), one of unknown length begins with the bow
        double plucked = 0.0, bowed = 0.0;
        held (22, 0, 8, 0.3f, &plucked); held (23, 0, 0, 0.3f, &bowed);
        std::printf ("      a soft A4 in the first colour, the share of its first 25 ms in its first 250 ms: %.3f where FL says it is very short, %.3f where it does not say\n", plucked, bowed);
        check (plucked > 5.0 * bowed && plucked > 0.02, "Intelligent strings: FL tells how long a note will be, and a very short soft one is plucked");

        // seventeen bars that show it all: into the piano roll, every stroke in its colour
        written.clear();
        {
            const bool done = writeStrokeBars != nullptr && writeStrokeBars (plug); std::set<int> used; int last = 0;
            for (const auto& n : written) { used.insert (n.Color); last = std::max (last, n.Position + n.Length); }
            std::printf ("      %d notes, %.2f bars, in %d colours\n", (int) written.size(), last / 384.0, (int) used.size());
            check (done && written.size() == 64 && used == std::set<int> { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 } && last == 6518 && ! emptiesFirst,
                   "seventeen bars of test phrases go to the piano roll, every stroke in its colour");
        }
        setp ("Acoustic Intelligent", 0); choice ("String Engine", "Classic"); setp ("XY Strings-Choir", 0.5f);
        for (int& c : colourOf) c = 0;
        namesAsked = 0; plug->Idle_Public();
        check (nameOf (FPN_VoiceColor, 0).empty() && (namesAsked >> FPN_VoiceColor & 1) != 0, "switched off, the colours have no names again");
        render (300);
    }

    check (safetyNets != nullptr && safetyNets (0) == 0 && safetyNets (1) == 0, "so far no safety net was needed (no engine restart, no note slot taken back)");

    // 5b) A host that never answers "this note is over": its slots must come back by themselves,
    //     or after 128 such notes nothing could ever play again (silence until the plugin is reloaded).
    {
        deafHost = true;
        for (int k = 0; k < 150; ++k) { on (200 + k, 6000.f + 100.f * (float) (k % 12)); render (2); off (200 + k); render (2); }
        const TVoiceHandle stale = handles[200];
        render (470);   // 2.5 s: longer than the two seconds a handed-back note may wait
        deafHost = false;
        const size_t from = outL.size();
        const TVoiceHandle fresh = on (400, 6000);
        if (stale > 0) plug->Voice_Kill (stale);   // the host wakes up late: that handle must not end the new note
        render (300);
        const double e = energy (outL, from, outL.size());
        std::printf ("      new note after 150 unanswered ones: handle %s, energy %.4f, %d slots taken back\n", fresh > 0 ? "given" : "refused", e, safetyNets ? safetyNets (1) : -1);
        check (fresh > 0 && e > 1e-2, "notes still play after 150 notes the host never let go of");
        off (400);
        render (400);
        for (int k = 0; k < 150; ++k) handles[(size_t) (200 + k)] = -1;
    }

    // 5c) The soak test: ten minutes of playing (chords, slides, parameter moves, presets), faster
    //     than real time. Nothing may hang, go silent, blow up or pile up.
    {
        const int restarts0 = safetyNets ? safetyNets (0) : 0, takenBack0 = safetyNets ? safetyNets (1) : 0;
        double minutes = 10.0;
        if (const char* m = std::getenv ("JOUSIMIES_SOAK_MINUTES")) minutes = std::max (0.2, std::atof (m));   // a shorter run while developing
        const int k0 = kills;
        uint32_t seed = 12345;
        auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) / 16777216.0f; };
        static const char* const moved[] = { "Cutoff", "Resonance", "Ensemble Mix", "Granular Mix", "Vowel Morph", "Drift", "Saturation", "XY Ensemble-Granular", "XY Strings-Choir" };
        setp ("Choir", 1); setp ("Ensemble Mix", 0.7f); setp ("Granular Mix", 0.3f); setp ("Drift", 0.4f); setp ("Attack", 0.2f);
        int tag = 0, started = 0, refused = 0, silentBlocks = 0, blocks = 0;
        bool bowOn = false;
        double peak = 0; bool finite = true;
        std::vector<int> held;
        const int total = (int) (minutes * 60.0 * 1000.0 / 250.0);
        const auto t0 = std::chrono::steady_clock::now();
        double firstQuarter = 0, lastQuarter = 0;
        for (int step = 0; step < total; ++step)   // one step = 47 blocks = 250 ms of sound
        {
            if (rnd() < 0.55f || held.empty())   // a chord of one to five notes
            {
                const int root = 36 + (int) (rnd() * 36.0f), count = 1 + (int) (rnd() * 4.99f);
                for (int c = 0; c < count; ++c)
                {
                    static const int chord[5] = { 0, 3, 7, 10, 14 };
                    tag = 10 + (tag + 1) % 480;
                    if (handles[(size_t) tag] > 0) continue;   // still sounding from earlier
                    const TVoiceHandle h = on (tag, 100.f * (float) (root + chord[c]), rnd() * 0.6f - 0.3f, 0.3f + 0.6f * rnd());
                    ++started; if (h <= 0) ++refused; else held.push_back (tag);
                }
            }
            if (rnd() < 0.5f && ! held.empty())   // let some go
            {
                const size_t n = 1 + (size_t) (rnd() * (float) held.size() * 0.7f);
                for (size_t c = 0; c < n && ! held.empty(); ++c) { off (held.front()); held.erase (held.begin()); }
            }
            if (rnd() < 0.3f && ! held.empty())    // a slide on one note
                voices[held.back()].FinalLevels.Pitch += (rnd() - 0.5f) * 400.0f;
            if (rnd() < 0.2f) setp (moved[(size_t) (rnd() * 8.99f)], rnd());
            if (step % 240 == 239) { bowOn = (step / 240) % 2 == 0; setp ("Bowshots", bowOn ? 1.0f : 0.0f); }   // every other minute with Bowshots on

            const size_t from = outL.size();
            const auto b0 = std::chrono::steady_clock::now();
            render (47);
            const double cost = std::chrono::duration<double> (std::chrono::steady_clock::now() - b0).count();
            if (step < total / 4) firstQuarter += cost; else if (step >= total - total / 4) lastQuarter += cost;
            double e = 0;
            for (size_t i = from; i < outL.size(); ++i)
            {
                const double a = std::max (std::abs ((double) outL[i]), std::abs ((double) outR[i]));
                if (! std::isfinite (outL[i]) || ! std::isfinite (outR[i])) finite = false;
                peak = std::max (peak, a); e += a * a;
            }
            if (! bowOn) { ++blocks; if (! held.empty() && e < 1e-9) ++silentBlocks; }   // (a phrase has rests of its own)
            outL.resize (from); outR.resize (from);   // ten minutes of sound need not be kept
        }
        for (int t : held) off (t);
        setp ("Bowshots", 0);
        render (2250);   // 12 s for the tails
        int stillHeld = 0;
        for (int t = 10; t < 500; ++t) if (handles[(size_t) t] > 0) ++stillHeld;
        const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("      %.0f minutes of playing in %.1f s (%.1f%% of one core): %d notes, %d refused, peak %.2f dB, %d of %d steps silent with keys down, %d notes not handed back; cost last quarter / first quarter %.2f\n",
                     minutes, seconds, 100.0 * seconds / (minutes * 60.0), started, refused, 20.0 * std::log10 (std::max (1e-9, peak)), silentBlocks, blocks, stillHeld, lastQuarter / std::max (1e-9, firstQuarter));
        check (finite && peak <= 1.0, "soak: the output stays finite and under full scale for the whole time");
        check (refused == 0, "soak: FL is never refused a note");
        check (silentBlocks <= blocks / 50, "soak: it never goes quiet while keys are down");
        check (stillHeld == 0 && kills - k0 >= started - refused, "soak: every note is handed back to FL in the end (nothing hangs)");
        check (lastQuarter < 1.6 * firstQuarter + 0.5, "soak: the last minutes cost no more than the first (nothing piles up)");
        check (safetyNets != nullptr && safetyNets (0) == restarts0 && safetyNets (1) == takenBack0, "soak: no safety net was needed (no engine restart, no note slot taken back)");
        setp ("Choir", 0); setp ("Ensemble Mix", 0); setp ("Granular Mix", 0); setp ("Drift", 0); setp ("Attack", 0);
        setp ("Cutoff", 0.6f); setp ("Resonance", 0.1f); setp ("Vowel Morph", 0.5f); setp ("Saturation", 0.2f); setp ("XY Ensemble-Granular", 0.5f); setp ("XY Strings-Choir", 0.5f);
    }

    // 6) saved state
    {
        setp ("Cutoff", 0.25f);
        const int saved = getp ("Cutoff");
        IStream* s = newStream();
        plug->SaveRestoreState (s, 1);
        setp ("Cutoff", 0.9f);
        rewind (s);
        plug->SaveRestoreState (s, 0);
        freeStream (s);
        std::printf ("      Cutoff saved %d, after restore %d\n", saved, getp ("Cutoff"));
        check (std::abs (getp ("Cutoff") - saved) <= 2, "FL's saved state brings the sound back");
    }

    // 7) hints
    plug->ProcessParam (param ("Cutoff"), 0, REC_GetValue | REC_ShowHint);
    check (hints > 0, "FL shows a hint for a parameter");

    // 7b) the keyboard in the window: FL is asked to play the note, and what FL plays is shown on it
    {
        windowKey (plug, 64, 0.5f, false);
        check (keysAsked == 1 && keyNote == 64 && keyVelocity == 64, "a key in the window asks FL to play its note, as hard as it was clicked");
        on (9, 6400.0f); render (20);                            // (FL plays it: a voice)
        const bool shown = windowKey (plug, 64, 0.0f, true) && ! windowKey (plug, 65, 0.0f, true);
        windowKey (plug, 64, 0.0f, false);
        check (keysAsked == 2 && keyNote == 64 && keyVelocity == 0, "and to let it go");
        off (9); render (20);
        check (shown && ! windowKey (plug, 64, 0.0f, true), "the key is shown while FL holds the note, and no longer");
        render (400);
    }

    check (windowPage != nullptr, "the page the window opens on can be set");
    if (windowPage != nullptr) windowPage (plug, 0);   // the Synth page and its knobs, for 8b: a new window opens on the Browser

#ifdef _WIN32
    // 8) the window inside a parent, as FL's plugin frame holds it
    HWND parent = nullptr;
    {
        parent = CreateWindowExA (0, "STATIC", "FL frame", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 1500, 1000, nullptr, nullptr, GetModuleHandleA (nullptr), nullptr);
        plug->Dispatcher (FPD_ShowEditor, 0, (intptr_t) parent);
        pump (800);
        RECT r {};
        const bool ok = plug->EditorHandle != 0 && IsWindow ((HWND) plug->EditorHandle) && GetParent ((HWND) plug->EditorHandle) == parent
                        && GetClientRect ((HWND) plug->EditorHandle, &r) && r.right > 600 && r.bottom > 400;
        std::printf ("      window %ld x %ld\n", r.right, r.bottom);
        check (ok, "the Jousimies window opens inside FL's frame");
        if (argc > 2 && ok) shot ((HWND) plug->EditorHandle, std::string (argv[2]) + "/fl_window.bmp");
        on (6, 6000); render (40); pump (200); off (6); render (300);   // play while it is open

        // 8b) a right-click on a control asks FL for that parameter's menu (Edit events, Create automation clip ...).
        // The window finds out what is under the mouse by asking Windows, so whatever another program opens in front of
        // it takes the click, and on a build machine that can happen at any moment. Ours goes in front first; if
        // something covers it all the same, it is named here and the row is tried again.
        if (ok)
        {
            const HWND w = (HWND) plug->EditorHandle;
            const int y = (int) (r.bottom * 175 / 880);   // the row of large knobs on the SYNTH page (the window is designed at 1840 x 880)
            std::string covered = "?";
            for (int tries = 0; tries < 3 && menuAsked == 0 && ! covered.empty(); ++tries)
            {
                covered.clear();
                for (int x = (int) (r.right * 400 / 1840); x < (int) (r.right * 1400 / 1840) && menuAsked == 0; x += std::max (4, (int) (r.right / 150)))
                {
                    SetWindowPos (parent, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    const std::string other = inFrontOf (w, x, y);
                    if (! other.empty()) covered = other;
                    PostMessageA (w, WM_MOUSEMOVE, 0, MAKELPARAM (x, y));
                    PostMessageA (w, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM (x, y));
                    PostMessageA (w, WM_RBUTTONUP, 0, MAKELPARAM (x, y));
                    pump (60);
                }
                if (! covered.empty()) std::printf ("      in front of the window: %s (screen %d x %d)\n", covered.c_str(), GetSystemMetrics (SM_CXSCREEN), GetSystemMetrics (SM_CYSCREEN));
            }
            std::printf ("      right-click: FL asked %d times, for parameter %d\n", menuAsked, menuParam);
            check (menuAsked > 0 && menuParam >= 0 && menuParam < plug->Info->NumParams, "a right-click on a knob asks FL for that parameter's menu");
        }
        plug->Dispatcher (FPD_ShowEditor, 0, 0);
        pump (200);
        check (plug->EditorHandle == 0, "and closes again");
        plug->Dispatcher (FPD_ShowEditor, 0, (intptr_t) parent);   // open it a second time, then let DestroyObject close it
        pump (300);
        check (plug->EditorHandle != 0, "and opens a second time");
    }
#endif

    // 9) a second instance next to the first, then both go away
    {
        TFruityPlug* other = make (&host, 43);
        other->Dispatcher (FPD_SetSampleRate, 0, (intptr_t) kRate);
        float buf[256][2] = {}; int n = 256; other->Gen_Render ((PWAV32FS) buf, n);
        other->DestroyObject();
        check (true, "a second instance loads and unloads");
    }
    plug->DestroyObject();   // closes the window that is still open
    plug = nullptr;
#ifdef _WIN32
    pump (100);
    DestroyWindow (parent);
#endif
    check (true, "the plugin unloads cleanly");

    std::printf (bad == 0 ? "\nALL FL HOST CHECKS PASSED\n" : "\n%d FL HOST CHECK(S) FAILED\n", bad);
    return bad == 0 ? 0 : 1;
}
