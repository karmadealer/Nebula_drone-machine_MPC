// 1.22 Water harness: nebula.dll through the VST2 ABI (parameters by name).
// (A) WATER off is bit-identical to a reference 1.21 DLL (optional argument): all 53 older programs,
//     and a 1.21 project (chunk) loads with Water off and sounds the same.
// (B) The six WTR programs: finite, no clipping, water audible against the same program with
//     WATER off; a WAV of each for listening (build/water/).
// (C) Every scene x Drop Notes: finite and audible; 1.52: Drop Source Synth == Real bit for bit (ignored).
// (D) Determinism: block 128 == random blocks == 37 frames, bit for bit.
// (E) WATER off again: the output returns to that of an instance that never had water.
// (F) CPU per program (desktop, orientation only).
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/watertest.cpp -o <tmp>/watertest.exe
// Run (from the repository root): watertest.exe <nebula.dll> [<1.21 reference dll>] [<wav folder>]
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
#include "progmap.h"   // 1.48: programs by their 1.47 numbers

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{ return op == audioMasterVersion ? 2400 : 0; }

typedef AEffect* (*MainFn)(audioMasterCallback);
static int fails = 0;
#define CHECK(c, msg, ...) do { char _b[480]; snprintf(_b, sizeof _b, msg, ##__VA_ARGS__); \
    if (c) printf("PASS  %s\n", _b); else { printf("FAIL  %s\n", _b); ++fails; } } while (0)

typedef std::vector<float> Buf;
static unsigned gRng = 1;
static int rndBlk() { gRng = gRng * 1664525u + 1013904223u; return 32 + (int)((gRng >> 8) % 481u); }
static int blk37() { return 37; }

struct Inst
{
    AEffect* e;
    int bs;
    Inst(MainFn m, int blockSize = 128, float sr = 44100.0f) : bs(blockSize)
    {
        e = m(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, sr);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    void midi(unsigned char s, unsigned char d1, unsigned char d2)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)s; m.midiData[1] = (char)d1; m.midiData[2] = (char)d2;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    void render(int frames, Buf& L, Buf& R, int (*blk)() = nullptr)
    {
        float l[512], r[512]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        for (int done = 0; done < frames; )
        {
            const int n = std::min(blk ? blk() : bs, frames - done);
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            e->processReplacing(e, in, out, n);
            L.insert(L.end(), l, l + n); R.insert(R.end(), r, r + n);
            done += n;
        }
    }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, nebProg(e, p), nullptr, 0); }   // 1.48: 1.47 numbers (progmap.h)
    int nParams() { return e->numParams; }
    std::string name(int i) { char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0); return b; }
    std::string progName(int p) { char b[256] = {}; e->dispatcher(e, effGetProgramNameIndexed, nebProg(e, p), 0, b, 0); return b; }
    int idx(const char* n) { for (int i = 0; i < e->numParams; ++i) if (name(i) == n) return i; printf("FAIL  no parameter %s\n", n); ++fails; return -1; }
    // plain value as text: a number, or a choice name
    void setS(const char* n, const char* v) { const int i = idx(n); if (i >= 0) e->dispatcher(e, effString2Parameter, i, 0, (void*)v, 0); }
    float get(int i) { return e->getParameter(e, i); }
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 63, 100); }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + n);
    }
    void load(std::vector<unsigned char>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }
static double rms(const Buf& a, size_t from, size_t to)
{ double s = 0; to = std::min(to, a.size()); for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return to > from ? std::sqrt(s / (double)(to - from)) : 0.0; }
static float peakOf(const Buf& a, bool& fin)
{ float p = 0; for (float x : a) { if (!std::isfinite(x)) fin = false; else p = std::max(p, std::fabs(x)); } return p; }
static double maxDiff(const Buf& a, const Buf& b)
{ if (a.size() != b.size()) return 1e9; double d = 0; for (size_t i = 0; i < a.size(); ++i) d = std::max(d, (double)std::fabs(a[i] - b[i])); return d; }
static Buf diff(const Buf& a, const Buf& b) { Buf d(a.size()); for (size_t i = 0; i < a.size(); ++i) d[i] = a[i] - b[i]; return d; }

static void writeWav(const std::string& path, const Buf& L, const Buf& R, int sr)
{
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    const uint32_t n = (uint32_t)L.size(), data = n * 4, riff = 36 + data;
    const uint16_t fmt = 1, ch = 2, bits = 16, ba = 4; const uint32_t rate = (uint32_t)sr, br = rate * 4, fl = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fl, 4, 1, f);
    fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f); fwrite(&br, 4, 1, f);
    fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i)
    {
        const int16_t a = (int16_t)std::lround(std::max(-1.0f, std::min(1.0f, L[i])) * 32767.0f);
        const int16_t b = (int16_t)std::lround(std::max(-1.0f, std::min(1.0f, R[i])) * 32767.0f);
        fwrite(&a, 2, 1, f); fwrite(&b, 2, 1, f);
    }
    fclose(f);
}

static MainFn loadDll(const char* path)
{
    HMODULE h = LoadLibraryA(path);
    if (!h) { printf("cannot load %s\n", path); return nullptr; }
    MainFn m = (MainFn)GetProcAddress(h, "VSTPluginMain");
    if (!m) m = (MainFn)GetProcAddress(h, "main");
    return m;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: watertest <nebula.dll> [<1.21 reference dll>] [<wav folder>]\n"); return 1; }
    MainFn m = loadDll(argv[1]);
    if (!m) return 1;
    MainFn ref = argc > 2 && std::strcmp(argv[2], "-") != 0 ? loadDll(argv[2]) : nullptr;
    const std::string wavDir = argc > 3 ? argv[3] : "";
    const int SR = 44100;

    // ---- (A) WATER off == 1.21 ---------------------------------------------------------
    if (ref)
    {
        printf("== A: WATER off is bit-identical to the reference ==\n");
        for (int p = 0; p < 53; ++p)
        {
            Inst a(m), b(ref);
            a.prog(p); b.prog(p); a.chord(); b.chord();
            Buf al, ar, bl, br;
            a.render(SR * 3, al, ar); b.render(SR * 3, bl, br);
            CHECK(maxDiff(al, bl) == 0.0 && maxDiff(ar, br) == 0.0, "program %d \"%s\": identical to 1.21 (max diff %.3g)",
                  p, a.progName(p).c_str(), std::max(maxDiff(al, bl), maxDiff(ar, br)));
        }
        {
            Inst b(ref);
            b.prog(21);
            std::vector<unsigned char> c = b.chunk();
            Inst a(m);
            a.prog(55);            // a Water program first: the old project must switch it off
            a.load(c);
            Inst b2(ref); b2.load(c);
            a.chord(); b2.chord();
            Buf al, ar, bl, br;
            a.render(SR * 5, al, ar); b2.render(SR * 5, bl, br);   // the load is applied by the audio thread
            CHECK(a.get(a.idx("WATER")) < 0.5f, "a 1.21 project loads with WATER off");
            CHECK(maxDiff(al, bl) == 0.0, "the 1.21 project sounds the same (max diff %.3g)", maxDiff(al, bl));
        }
    }
    else printf("INFO  no reference DLL: part A skipped\n");

    // ---- (B) the WTR programs ------------------------------------------------------------
    printf("== B: WTR programs ==\n");
    // 1.46: the six 1.22 WTR programs are the first run of "WTR" names (53-58); later families follow them
    // (programs 59+), so "every program from the first WTR one to the last" no longer holds.
    int first = -1, last = -1, nprog = 0;
    {
        Inst a(m);
        nprog = a.e->numPrograms;
        for (int p = 0; p < nprog; ++p) if (a.progName(p).rfind("WTR", 0) == 0) { first = p; break; }
        last = first;
        while (first >= 0 && last + 1 < nprog && a.progName(last + 1).rfind("WTR", 0) == 0) ++last;
    }
    CHECK(first >= 0 && last - first + 1 == 6, "six WTR programs (%d .. %d)", first, last);
    for (int p = first; p >= 0 && p <= last; ++p)
    {
        Inst a(m), b(m);
        a.prog(p); b.prog(p); b.setS("WATER", "0");
        a.chord(); b.chord();
        Buf al, ar, bl, br;
        const auto t0 = std::chrono::steady_clock::now();
        a.render(SR * 24, al, ar);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        b.render(SR * 24, bl, br);
        bool fin = true;
        const float pk = std::max(peakOf(al, fin), peakOf(ar, fin));
        const Buf dl = diff(al, bl);
        const double all = rms(al, SR * 4, al.size()), wat = rms(dl, SR * 4, dl.size());
        CHECK(fin && pk < 0.89f, "%-16s finite, peak %.1f dBFS, rms %.1f dBFS, water %.1f dB vs total, CPU %.2f %% realtime",
              a.progName(p).c_str(), db(pk), db(all), db(wat / std::max(all, 1e-12)), 100.0 * ms / 24000.0);
        CHECK(wat > all * 0.1, "%-16s water is audible (%.1f dB below the total)", a.progName(p).c_str(), -db(wat / all));
        if (!wavDir.empty())
        {
            std::string n = a.progName(p);
            for (auto& c : n) if (c == ' ') c = '_';
            writeWav(wavDir + "/" + n + ".wav", al, ar, SR);
        }
    }

    // ---- (C) every scene x notes; 1.52: Drop Source is ignored --------------------------------
    printf("== C: scenes ==\n");
    const char* scenes[5] = {"Drops", "Rain", "Cave", "Bubbles", "Ice"};
    for (int s = 0; s < 5; ++s)
        for (int nt = 0; nt < 3; ++nt)
        {
            Buf l[2], r[2];
            for (int src = 0; src < 2; ++src)
            {
                Inst a(m);
                a.prog(0);
                a.setS("WATER", "1"); a.setS("Water Scene", scenes[s]); a.setS("Drop Source", src ? "Real" : "Synth");
                a.setS("Drop Notes", nt == 0 ? "Free" : (nt == 1 ? "Scale" : "Chord"));
                a.setS("Drop Density", "70"); a.setS("Scene Amt", "80"); a.setS("Waves", "50"); a.setS("Abyss", "50");
                a.setS("Sonar", "60"); a.setS("Water Depth", s == 3 ? "80" : "20"); a.setS("Submerge", s == 3 ? "60" : "0");
                a.setS("Bed", s == 1 ? "Off" : (s == 2 ? "Water" : "Hiss"));
                a.chord();
                a.render(SR * 12, l[src], r[src]);
            }
            bool fin = true;
            const float pk = std::max(peakOf(l[1], fin), peakOf(r[1], fin));
            CHECK(fin && pk < 0.89f && rms(l[1], SR * 2, l[1].size()) > 1e-4, "%-7s %-5s finite, peak %.1f dBFS",
                  scenes[s], nt == 0 ? "Free" : (nt == 1 ? "Scale" : "Chord"), db(pk));
            CHECK(maxDiff(l[0], l[1]) == 0.0 && maxDiff(r[0], r[1]) == 0.0, "%-7s %-5s Drop Source Synth == Real (ignored)",
                  scenes[s], nt == 0 ? "Free" : (nt == 1 ? "Scale" : "Chord"));
        }

    // ---- (D) determinism across block sizes ------------------------------------------------
    printf("== D: block sizes ==\n");
    // The WTR programs use Dream / Memory, whose macro glide runs per host block (applyMacros(),
    // since 1.4): those programs differ slightly between block sizes with or without Water. Check
    // that Water adds no block-size difference of its own; the layers below prove it bit for bit.
    for (int p : {first, first + 2, first + 4, first + 5})
    {
        double d[2];
        for (int wat = 1; wat >= 0; --wat)
        {
            Buf l0, r0, l1, r1, l2, r2;
            { Inst a(m, 128); a.prog(p); if (!wat) a.setS("WATER", "0"); a.chord(); a.render(SR * 10, l0, r0); }
            { Inst a(m, 128); a.prog(p); if (!wat) a.setS("WATER", "0"); a.chord(); gRng = 7; a.render(SR * 10, l1, r1, rndBlk); }
            { Inst a(m, 128); a.prog(p); if (!wat) a.setS("WATER", "0"); a.chord(); a.render(SR * 10, l2, r2, blk37); }
            d[wat] = std::max(std::max(maxDiff(l0, l1), maxDiff(r0, r1)), std::max(maxDiff(l0, l2), maxDiff(r0, r2)));
        }
        CHECK(d[1] <= 1.5 * d[0] + 1e-6, "program %d: block-size difference with Water %.3g, without %.3g (the mood glide)", p, d[1], d[0]);
    }
    // one layer at a time (Water on, everything else off), so a failure says which layer
    {
        struct L { const char* name; const char* k[8]; const char* v[8]; };
        const L layers[] = {
            {"bed hiss", {"Drop Density", "Bed", nullptr}, {"0", "Hiss"}},
            {"bed water", {"Drop Density", "Bed", nullptr}, {"0", "Water"}},
            {"drops", {"Bed", "Drop Density", nullptr}, {"Off", "90"}},
            {"waves", {"Bed", "Drop Density", "Waves", "Wave Period", nullptr}, {"Off", "0", "80", "4"}},
            {"abyss", {"Bed", "Drop Density", "Abyss", "Water Depth", nullptr}, {"Off", "0", "80", "90"}},
            {"sonar", {"Bed", "Drop Density", "Sonar", nullptr}, {"Off", "0", "100"}},
            {"submerge", {"Bed", "Drop Density", "Submerge", "Water Depth", nullptr}, {"Off", "0", "80", "60"}},
            {"cave space", {"Bed", "Water Scene", "Drop Density", "Scene Amt", nullptr}, {"Off", "Cave", "90", "90"}},
            {"cave sync", {"Bed", "Water Scene", "Drop Density", "Water Sync", nullptr}, {"Off", "Cave", "90", "1/8"}},
            {"rain", {"Bed", "Water Scene", "Scene Amt", nullptr}, {"Off", "Rain", "90"}},
            {"light rain", {"Bed", "Water Scene", "Scene Amt", nullptr}, {"Off", "Rain", "10"}},
            {"bubbles", {"Bed", "Water Scene", "Drop Density", nullptr}, {"Off", "Bubbles", "90"}},
            {"ice", {"Bed", "Water Scene", "Drop Density", "Scene Amt", nullptr}, {"Off", "Ice", "90", "90"}},
        };
        for (const auto& ly : layers)
        {
            Buf l[3], r[3];
            for (int k = 0; k < 3; ++k)
            {
                Inst a(m, 128);
                a.prog(0); a.setS("WATER", "1");
                for (int j = 0; ly.k[j]; ++j) a.setS(ly.k[j], ly.v[j]);
                a.chord(); gRng = 7;
                a.render(SR * 8, l[k], r[k], k == 0 ? nullptr : (k == 1 ? rndBlk : blk37));
            }
            CHECK(maxDiff(l[0], l[1]) == 0.0 && maxDiff(l[0], l[2]) == 0.0 && maxDiff(r[0], r[1]) == 0.0 && maxDiff(r[0], r[2]) == 0.0,
                  "%-12s block sizes bit-identical (max diff %.3g / %.3g)", ly.name,
                  std::max(maxDiff(l[0], l[1]), maxDiff(r[0], r[1])), std::max(maxDiff(l[0], l[2]), maxDiff(r[0], r[2])));
        }
    }

    // ---- (E) WATER off again -------------------------------------------------------------
    printf("== E: WATER off ==\n");
    {
        Inst a(m), b(m);
        a.prog(0); b.prog(0);
        a.setS("WATER", "1"); a.setS("Water Scene", "Rain"); a.setS("Waves", "60"); a.setS("Abyss", "60"); a.setS("Submerge", "50");
        a.chord(); b.chord();
        Buf al, ar, bl, br;
        a.render(SR * 6, al, ar); b.render(SR * 6, bl, br);
        a.setS("WATER", "0");
        al.clear(); ar.clear(); bl.clear(); br.clear();
        a.render(SR * 30, al, ar); b.render(SR * 30, bl, br);
        const size_t from = al.size() - (size_t)SR * 2;
        Buf tl(al.begin() + (long)from, al.end()), ul(bl.begin() + (long)from, bl.end());
        const double d = maxDiff(tl, ul), lv = rms(ul, 0, ul.size());
        CHECK(d < lv * 0.01, "30 s after WATER off the output matches an instance without water (diff %.1f dB below the signal)",
              -db(d / std::max(lv, 1e-12)));
    }

    printf("\n%s (%d failure%s)\n", fails ? "FAIL" : "PASS", fails, fails == 1 ? "" : "s");
    return fails ? 1 : 0;
}
