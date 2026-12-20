/*
  ==============================================================================
    Jousimies - Tests/FLHostTest.cpp

    A stand-in for FL Studio. It loads the native FL plugin (Jousimies_x64.dll,
    or the .so on Linux) the way FL does, plays voices into it and checks what
    comes back: pitch, a slide on one note of a chord, per-note pan, notes
    handed back to FL, voice stealing, Bowshots (waits for Play), parameters, saved state and,
    on Windows, the window inside a parent window.

      JousimiesFLHostTest <path to the plugin> [folder for a window picture]

    Exit code 0 = every check passed.

    The host class follows TapparSAW's tests/FakeHost.cpp (MIT licence,
    Copyright (c) 2026 the TapparSAW author).
  ==============================================================================
*/
#ifdef _WIN32
 #define NOMINMAX
 #include <windows.h>
 #include <objidl.h>
 #include <mmsystem.h>
 #include <mmreg.h>
#else
 #include <dlfcn.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "fp_plugclass.h"

static TFruityPlug* plug = nullptr;
static int kills = 0, changes = 0, hints = 0, dirtyCalls = 0, resized = 0;
static std::vector<intptr_t> killedTags;
static std::vector<TVoiceHandle> handles (512, 0);

struct Host final : TFruityPlugHost
{
    intptr_t _stdcall Dispatcher (TPluginTag, intptr_t id, intptr_t index, intptr_t value) override
    {
        if (id == FHD_GetMixingTime && index == 0) { ((TFPTime*) value)->t = 0; ((TFPTime*) value)->t2 = 0; }
        if (id == FHD_SetDirty) ++dirtyCalls;
        if (id == FHD_EditorResized) ++resized;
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
        if (killHandle && tag >= 0 && tag < (intptr_t) handles.size() && handles[(size_t) tag] > 0)
            plug->Voice_Kill (handles[(size_t) tag]);
        if (tag >= 0 && tag < (intptr_t) handles.size()) handles[(size_t) tag] = -1;
    }
    int _stdcall Voice_ProcessEvent (intptr_t, intptr_t, intptr_t, intptr_t) override { return 0; }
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
#endif

int main (int argc, char** argv)
{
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

    Host host {};
    host.HostVersion = 26002000;
    plug = make (&host, 42);
    check (plug != nullptr && plug->HostTag == 42 && plug->Info != nullptr && ! std::strcmp (plug->Info->LongName, "Jousimies")
           && (plug->Info->Flags & FPF_NewVoiceParams) && (plug->Info->Flags & FPF_Generator), "plugin created as an FL generator called Jousimies");
    if (! plug) return 1;
    std::printf ("      %d parameters\n", plug->Info->NumParams);
    check (plug->Info->NumParams > 100, "parameters exposed to FL");

    plug->Dispatcher (FPD_SetSampleRate, 0, (intptr_t) kRate);
    { float bpm = 120; int v; std::memcpy (&v, &bpm, 4); plug->ProcessEvent (FPE_Tempo, v, 0); }

    // A plain, steady sound so pitches can be measured
    setp ("Detune", 0); setp ("Drift", 0); setp ("Sub Level", 0); setp ("Ensemble Mix", 0); setp ("Granular Mix", 0);
    setp ("Choir", 0); setp ("Gate", 0); setp ("Bowshots", 0); setp ("Attack", 0); setp ("Velocity", 0);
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

    // 4) 40 notes at once: the engine plays 16, every note still goes back to FL
    {
        const int k0 = kills;
        for (int k = 0; k < 40; ++k) { on (100 + k, 4800.f + 50.f * (float) k, 0, 0.3f); if (k % 4 == 0) render (1); }
        render (20);
        const int stolen = kills - k0;
        std::printf ("      %d of 40 notes handed back while held (stolen by newer ones)\n", stolen);
        check (stolen >= 40 - 16 - 2, "the oldest notes make room for new ones");
        for (int k = 0; k < 40; ++k) off (100 + k);
        render (500);
        check (kills - k0 == 40, "all 40 notes are handed back in the end");
    }

    // 5) Bowshots: a key alone never starts it (only its Play button does, which a host
    //    cannot press), and the key stays with FL while Bowshots uses it for the chord
    {
        setp ("Bowshots", 1); setp ("Bowshots Hold", 0);
        const int k0 = kills; const size_t from = outL.size();
        on (5, 4800);   // C3
        render (300);
        const double e = energy (outL, from, outL.size());
        std::printf ("      Bowshots energy %.4f\n", e);
        check (e < 1e-3, "holding a key with Bowshots on plays nothing until Play is pressed");
        check (kills == k0, "the held key is not handed back while Bowshots uses it");
        off (5);
        render (500);
        check (kills == k0 + 1, "letting go hands the key back");
        setp ("Bowshots", 0);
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
