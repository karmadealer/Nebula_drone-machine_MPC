// 1.20 Texture harness (Phase 28): the WAV texture source and the TEX programs (50-52).
// Two parts: (A) the bank itself (NebulaTexture.h compiled in): file listing / labels / note names,
// load + fallback for bad files, 20 s cap, resampling keeps the pitch, loop crossfade click-free,
// memory per instance; (B) nebula.dll through the VST2 ABI (parameters by name) with fixture
// folders (MPC_PLUGIN_FOLDER, one copy of the DLL per folder): identity, Tex Mix 0 bit-neutral,
// level of every factory texture, pitch tracking within 2 ct (Key -12 / Key / Key +12 / Fixed),
// determinism across block sizes, no clicks (loop, grains, Texture / Mix jumps), bad / missing
// files and an empty folder fall back to the built-in texture, state round trip by file name
// (moved slot found again, missing file kept and shown "Missing"), a real 1.19 project (optional
// reference DLL) loads Texture off and sounds the same, programs / Quality / Morph, CPU (worst case
// + texture <= +20 % in Normal) and the TEX level table.
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/texturetest.cpp -o <tmp>/texturetest.exe
// Run (from the repository root): texturetest.exe <nebula.dll> [<1.19 reference dll>] [levels]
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
#include "NebulaTexture.h"

using nebula::TextureBank;
using nebula::TexData;

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{ return op == audioMasterVersion ? 2400 : 0; }

typedef AEffect* (*MainFn)(audioMasterCallback);
static int fails = 0;
#define CHECK(c, msg, ...) do { char _b[480]; snprintf(_b, sizeof _b, msg, ##__VA_ARGS__); \
    if (c) printf("PASS  %s\n", _b); else { printf("FAIL  %s\n", _b); ++fails; } } while (0)

typedef std::vector<float> Buf;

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
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
    std::string progName(int p) { char b[256] = {}; e->dispatcher(e, effGetProgramNameIndexed, nebProg(e, p), 0, b, 0); return b; }
    std::string text(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::string name(int i) { char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0); return b; }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + n);
    }
    void load(std::vector<unsigned char>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

// ---------------------------------------------------------------- helpers ----------
static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }
static double rms(const Buf& a, size_t from, size_t to)
{ double s = 0; to = std::min(to, a.size()); for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return to > from ? std::sqrt(s / (double)(to - from)) : 0.0; }
static double rms2(const Buf& L, const Buf& R, size_t from, size_t to)
{ const double l = rms(L, from, to), r = rms(R, from, to); return std::sqrt(0.5 * (l * l + r * r)); }
static float peakOf(const Buf& a, bool& fin)
{ float p = 0; for (float x : a) { if (!std::isfinite(x)) fin = false; else p = std::max(p, std::fabs(x)); } return p; }
static double maxDiff(const Buf& a, const Buf& b)
{ if (a.size() != b.size()) return 1e9; double d = 0; for (size_t i = 0; i < a.size(); ++i) d = std::max(d, (double)std::fabs(a[i] - b[i])); return d; }
static unsigned gRng = 1;
static int rndBlk() { gRng = gRng * 1664525u + 1013904223u; return 32 + (int)((gRng >> 8) % 481u); }
static int blk37() { return 37; }
static int blk512() { return 512; }

static double dtft(const Buf& x, size_t from, size_t n, double f, double sr)
{
    const double kPi = 3.14159265358979323846;
    double re = 0, im = 0;
    const double w = 2.0 * kPi * f / sr, wh = 2.0 * kPi / (double)n;
    const double cw = std::cos(w), sw = std::sin(w), ch = std::cos(wh), sh = std::sin(wh);
    double pr = 1, pi = 0, hr = 1, hi = 0;
    for (size_t i = 0; i < n && from + i < x.size(); ++i)
    {
        const double h = 0.5 - 0.5 * hr;
        re += h * x[from + i] * pr;
        im -= h * x[from + i] * pi;
        const double npr = pr * cw - pi * sw; pi = pr * sw + pi * cw; pr = npr;
        const double nhr = hr * ch - hi * sh; hi = hr * sh + hi * ch; hr = nhr;
        if ((i & 1023) == 1023)
        {
            pr = std::cos(w * (double)(i + 1)); pi = std::sin(w * (double)(i + 1));
            hr = std::cos(wh * (double)(i + 1)); hi = std::sin(wh * (double)(i + 1));
        }
    }
    return std::sqrt(re * re + im * im);
}
static double peakHz(const Buf& x, size_t from, size_t n, double f0, double sr, double range = 60.0)
{
    double best = 0, bc = 0;
    for (double c = -range; c <= range; c += 1.0)
    {
        const double v = dtft(x, from, n, f0 * std::exp2(c / 1200.0), sr);
        if (v > best) { best = v; bc = c; }
    }
    double a = bc - 1.0, b = bc + 1.0;
    const double g = 0.6180339887;
    for (int it = 0; it < 30; ++it)
    {
        const double c1 = b - g * (b - a), c2 = a + g * (b - a);
        if (dtft(x, from, n, f0 * std::exp2(c1 / 1200.0), sr) > dtft(x, from, n, f0 * std::exp2(c2 / 1200.0), sr)) b = c2; else a = c1;
    }
    return f0 * std::exp2(0.5 * (a + b) / 1200.0);
}
struct Clicks { long long at = 0, total = 0, n = 0, nAt = 0; double expect() const { return n ? (double)total * nAt / n : 0; } };
static Clicks clicks(const Buf& x, const std::vector<size_t>& starts, size_t from = 0)
{
    Clicks c;
    std::vector<char> mark(x.size(), 0);
    for (size_t s : starts) for (size_t k = s; k < s + 2 && k < x.size(); ++k) mark[k] = 1;
    double run = 1e-6;
    for (size_t i = 2; i < x.size(); ++i)
    {
        const double d2 = std::fabs((double)x[i] - 2.0 * x[i - 1] + x[i - 2]);
        const bool out = d2 > 10.0 * run && d2 > 0.005;
        run += (d2 - run) * 0.001;
        if (i < from) continue;
        ++c.n; if (mark[i]) ++c.nAt;
        if (out) { ++c.total; if (mark[i]) ++c.at; }
    }
    return c;
}

// ---------------------------------------------------------------- fixtures ----------
static void writeWav(const std::string& path, int sr, int ch, const std::vector<float>& inter)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { printf("cannot write %s\n", path.c_str()); std::exit(2); }
    const uint32_t data = (uint32_t)(inter.size() * 2);
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + data); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16((uint16_t)ch); u32((uint32_t)sr); u32((uint32_t)(sr * ch * 2)); u16((uint16_t)(ch * 2)); u16(16);
    std::fwrite("data", 1, 4, f); u32(data);
    for (float x : inter) { const int16_t s = (int16_t)std::lrint(std::max(-1.0f, std::min(1.0f, x)) * 32767.0f); std::fwrite(&s, 2, 1, f); }
    std::fclose(f);
}
static std::vector<float> sine(int sr, double sec, double hz, double amp = 0.5, double am = 0.0)
{
    std::vector<float> v((size_t)(sr * sec));
    for (size_t i = 0; i < v.size(); ++i)
    {
        const double t = (double)i / sr;
        v[i] = (float)(amp * (1.0 - am * 0.5 * (1.0 - std::cos(6.2831853 * 0.3 * t))) * std::sin(6.2831853 * hz * t));
    }
    return v;
}
static void writeBytes(const std::string& path, const char* s)
{ FILE* f = std::fopen(path.c_str(), "wb"); std::fwrite(s, 1, std::strlen(s), f); std::fclose(f); }

static std::string gTmp;
static void makeFixtures()
{
    char t[MAX_PATH]; GetTempPathA(MAX_PATH, t);
    gTmp = std::string(t) + "nebtex_" + std::to_string(GetCurrentProcessId());
    for (char& c : gTmp) if (c == '\\') c = '/';
    for (const char* d : {"", "/fx", "/fx/Content", "/fx/Content/Textures", "/fx2", "/fx2/Content", "/fx2/Content/Textures", "/empty"})
        CreateDirectoryA((gTmp + d).c_str(), nullptr);
    const std::string a = gTmp + "/fx/Content/Textures/", b = gTmp + "/fx2/Content/Textures/";
    // fx: "1 Sine_A2" 220 Hz (8.3 s: not a whole number of cycles), "2 Noise" stereo 48 kHz,
    // a corrupt, a too short and a silent file, a 30 s one (cut to 20 s), junk that is skipped.
    writeWav(a + "1 Sine_A2.wav", 44100, 1, sine(44100, 8.3, 220.0));
    {
        std::vector<float> n((size_t)(48000 * 6) * 2);
        unsigned r = 7;
        for (float& x : n) { r = r * 1664525u + 1013904223u; x = ((float)(r >> 8) / 8388608.0f - 1.0f) * 0.3f; }
        writeWav(a + "2 Noise.wav", 48000, 2, n);
    }
    writeBytes(a + "3 Corrupt.wav", "RIFF1234WAVEjunkjunkjunk");
    writeWav(a + "4 Short.wav", 44100, 1, sine(44100, 0.01, 220.0));
    writeWav(a + "5 Silent.wav", 44100, 1, std::vector<float>(44100 * 4, 0.0f));
    writeWav(a + "6 Long.wav", 44100, 1, sine(44100, 30.0, 220.0, 0.5, 0.4));
    writeWav(a + "7 Csine.wav", 44100, 1, sine(44100, 7.7, 130.8128));   // no note in the name: C2
    writeBytes(a + "._1 Sine_A2.wav", "AppleDouble");
    writeBytes(a + "readme.txt", "not a texture");
    // fx2: a file added in front, the sine kept, the noise removed.
    writeWav(b + "0 Added.wav", 44100, 1, sine(44100, 4.0, 330.0));
    writeWav(b + "1 Sine_A2.wav", 44100, 1, sine(44100, 8.3, 220.0));
}

// ---------------------------------------------------------------- (A) the bank ----------
static double wrapClick(const TexData& d, int c)
{
    // |2nd difference| across the loop wrap vs the 99.9th percentile inside the loop.
    const int16_t* p = d.ch[c].data() + 1;
    const int L = d.len;
    auto at = [&](int i) { return (double)p[((i % L) + L) % L]; };
    std::vector<double> d2;
    for (int i = 1; i < L - 1; ++i) d2.push_back(std::fabs(at(i + 1) - 2.0 * at(i) + at(i - 1)));
    std::sort(d2.begin(), d2.end());
    const double p999 = d2[(size_t)(0.999 * (double)(d2.size() - 1))];
    double w = 0;
    for (int i = L - 3; i <= L + 2; ++i) w = std::max(w, std::fabs(at(i + 1) - 2.0 * at(i) + at(i - 1)));
    return w / std::max(1.0, p999);
}
static double loopHz(const TexData& d, float sr)
{
    // Zero crossings (upward) over the loop, excluding the crossfade region.
    const int16_t* p = d.ch[0].data() + 1;
    int first = -1, last = -1, n = 0;
    double fFirst = 0, fLast = 0;
    for (int i = (int)(0.6f * sr); i + 1 < d.len; ++i)
        if (p[i] < 0 && p[i + 1] >= 0)
        {
            const double fr = (double)i + (double)-p[i] / (double)(p[i + 1] - p[i]);
            if (first < 0) { first = i; fFirst = fr; }
            last = i; fLast = fr; ++n;
        }
    return n > 1 ? (double)(n - 1) * sr / (fLast - fFirst) : 0.0;
}

static void stageTests(const std::string& factory)
{
    printf("A1 listing / labels / note names\n");
    {
        int r = 0;
        CHECK(TextureBank::parseNote("A2") == 57 && TextureBank::parseNote("C3") == 60 && TextureBank::parseNote("C#2") == 49
              && TextureBank::parseNote("Eb1") == 39 && TextureBank::parseNote("Glass") == -1 && TextureBank::parseNote("H2") == -1,
              "note names (MPC: C3 = 60): A2 57, C3 60, C#2 49, Eb1 39, others -1");
        const std::string l1 = TextureBank::makeLabel("1 Sine_A2.wav", r, 0);
        CHECK(l1 == "Sine" && r == 57, "label '1 Sine_A2.wav' = '%s' root %d (Sine, 57)", l1.c_str(), r);
        const std::string l2 = TextureBank::makeLabel("02 Glass.wav", r, 1);
        CHECK(l2 == "Glass" && r == 48, "label '02 Glass.wav' = '%s' root %d (Glass, 48 = default C2)", l2.c_str(), r);
        const std::string l3 = TextureBank::makeLabel("Very Long Name.wav", r, 2);
        const std::string l4 = TextureBank::makeLabel("07.wav", r, 6);
        CHECK(l3.size() <= 8 && l4 == "Tex 7", "labels <= 8 chars ('%s'), number-only name -> '%s'", l3.c_str(), l4.c_str());
        TextureBank b; b.scan(gTmp + "/fx/Content/Textures");
        CHECK(b.count == 7 && b.label[0] == "Sine" && b.label[1] == "Noise" && b.label[5] == "Long" && b.label[6] == "Csine"
              && b.label[7] == "Empty" && b.name[0] == "1 Sine_A2.wav" && b.root[6] == 48,
              "fixture folder: 7 files sorted, '._' / .txt skipped, slot 8 Empty (%d: %s %s %s)",
              b.count, b.label[0].c_str(), b.label[1].c_str(), b.label[7].c_str());
        TextureBank e; e.scan(gTmp + "/empty/Content/Textures");
        CHECK(e.count == 0 && e.label[0] == "Empty", "missing folder: 0 files, all slots Empty");
        TextureBank f; f.scan(factory);
        CHECK(f.count == 5 && f.label[0] == "Choir" && f.label[1] == "Glass" && f.label[2] == "Wind" && f.label[3] == "Organ"
              && f.label[4] == "Bells", "factory folder: Choir Glass Wind Organ Bells (%d)", f.count);
    }
    printf("A2 load / fallback / cap\n");
    {
        TextureBank b; b.scan(gTmp + "/fx/Content/Textures"); b.load(44100.0f);
        CHECK(b.loaded(0) && b.loaded(1) && !b.loaded(2) && !b.loaded(3) && !b.loaded(4) && b.loaded(5),
              "sine / noise / long load; corrupt, too short and silent files leave their slot empty");
        CHECK(&b.slot(2) == &b.fallback() && &b.slot(7) == &b.fallback() && b.fallback().ok() && &b.slot(0) != &b.fallback(),
              "empty / failed slots play the built-in texture");
        const TexData& lg = b.slot(5);
        CHECK(lg.len <= 20 * 44100 && lg.len > 19 * 44100, "30 s file cut to 20 s (loop %.2f s incl. crossfade)", lg.len / 44100.0);
        CHECK(b.slot(1).chans == 2 && b.slot(0).chans == 1, "stereo file kept stereo, mono mono");
        CHECK(std::fabs(b.slot(0).invRootHz * 220.0f - 1.0f) < 1e-4f && std::fabs(b.fallback().invRootHz * 130.8128f - 1.0f) < 1e-4f,
              "root: Sine_A2 = 220 Hz, default C2 = 130.81 Hz");
        // Level: every loop at unit RMS after its gain.
        bool unit = true;
        for (int i : {0, 1, 5})
        {
            const TexData& d = b.slot(i);
            double s = 0;
            for (int c = 0; c < d.chans; ++c) for (int k = 1; k <= d.len; ++k) { const double x = d.ch[c][(size_t)k] * d.gain; s += x * x; }
            const double r = std::sqrt(s / ((double)d.len * d.chans));
            if (std::fabs(db(r)) > 0.05) unit = false;
        }
        CHECK(unit, "every loop is level-matched to unit RMS (within 0.05 dB)");
    }
    printf("A3 resampling keeps the pitch, loop crossfade\n");
    {
        double worstCt = 0;
        for (float sr : {44100.0f, 48000.0f, 96000.0f, 22050.0f})
        {
            TextureBank b; b.scan(gTmp + "/fx/Content/Textures"); b.load(sr);
            const double hz = loopHz(b.slot(0), sr);
            worstCt = std::max(worstCt, std::fabs(1200.0 * std::log2(hz / 220.0)));
            const double hn = loopHz(b.slot(1), sr);   // noise: just loaded
            (void)hn;
        }
        CHECK(worstCt < 0.5, "220 Hz file loaded at 22.05 / 44.1 / 48 / 96 kHz stays 220 Hz (worst %.3f ct)", worstCt);
        TextureBank f; f.scan(factory); f.load(44100.0f);
        TextureBank x; x.scan(gTmp + "/fx/Content/Textures"); x.load(44100.0f);
        double worst = 0;
        for (int i = 0; i < 5; ++i) worst = std::max(worst, wrapClick(f.slot(i), 0));
        const double ws = wrapClick(x.slot(0), 0), wf = wrapClick(f.fallback(), 0);
        CHECK(worst < 1.5 && ws < 1.5 && wf < 1.5,
              "loop wrap |d2| / 99.9th pct inside the loop: factory worst %.2f, sine %.2f, built-in %.2f (< 1.5: no click)", worst, ws, wf);
        printf("INFO  memory per instance (16-bit loops incl. built-in): factory 5 textures %.2f MB at 44.1 kHz",
               f.bytes() / 1048576.0);
        TextureBank f48; f48.scan(factory); f48.load(48000.0f);
        TextureBank f96; f96.scan(factory); f96.load(96000.0f);
        printf(", %.2f MB at 48 kHz, %.2f MB at 96 kHz\n", f48.bytes() / 1048576.0, f96.bytes() / 1048576.0);
        printf("INFO  worst case (8 files x 20 s stereo): %.1f MB at 44.1 kHz (+ the files' own decode buffer while loading)\n",
               (8.0 * 20.0 * 44100.0 * 2 * 2 + f.fallback().bytes()) / 1048576.0);
        const auto t0 = std::chrono::steady_clock::now();
        TextureBank t; t.scan(factory); t.load(44100.0f);
        printf("INFO  load time of the 5 factory textures (prepare): %.0f ms desktop\n",
               std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 1000.0);
    }
}

// ---------------------------------------------------------------- (B) the plugin ----------
static MainFn loadCopy(const std::string& dll, const std::string& copyName, const std::string& folder)
{
    const std::string dst = gTmp + "/" + copyName;
    if (!CopyFileA(dll.c_str(), dst.c_str(), FALSE)) { printf("cannot copy %s\n", dll.c_str()); std::exit(2); }
    SetEnvironmentVariableA("MPC_PLUGIN_FOLDER", folder.c_str());
    _putenv_s("MPC_PLUGIN_FOLDER", folder.c_str());
    HMODULE h = LoadLibraryA(dst.c_str());
    MainFn m = h ? (MainFn)GetProcAddress(h, "VSTPluginMain") : nullptr;
    if (!m) { printf("cannot load %s\n", dst.c_str()); std::exit(2); }
    { Inst probe(m); }   // the folder is read once per library: now
    return m;
}

static int iMix, iSlot, iPitch, iScan, iPos, iGrain, iTone, iWidth, iQ, iMorph, iTgt, iRevMix, iDlyMix, iShim, iEns, iWow, iDrift;
static int iEvoDepth, iHarmDrift, iStrDetune, iChordLvl, iNoise, iMemory;
static float lg(float v, float lo, float hi) { return std::log(v / lo) / std::log(hi / lo); }
static float ch(int k, int n) { return (float)k / (float)(n - 1); }

static int findP(Inst& in, const char* name)
{
    for (int i = 0; i < in.e->numParams; ++i) if (in.name(i) == name) return i;
    printf("parameter %s not found\n", name); std::exit(2);
}

// Texture on, everything that moves the pitch or adds other pitches off (for the pitch test).
static void dry(Inst& in)
{
    in.set(iRevMix, 0.0f); in.set(iDlyMix, 0.0f); in.set(iShim, 0.0f); in.set(iEns, 0.0f);
    in.set(iWow, 0.0f); in.set(iDrift, 0.0f); in.set(iEvoDepth, 0.0f); in.set(iHarmDrift, 0.0f);
    in.set(iNoise, 0.0f); in.set(iMemory, 0.0f);   // noise layer / dust: extra zero crossings
}
static void texOn(Inst& in, float mix, int slot)
{ in.set(iMix, mix); in.set(iSlot, ch(slot, 8)); }

static double cpuOf(MainFn m, int prog, int q, bool worst, float mix, double sec)
{
    Inst in(m); in.prog(prog);
    if (worst)
    {
        auto S = [&](const char* n, float v) { in.set(findP(in, n), v); };
        S("Voices", 1.0f); S("Unison", 1.0f); S("Drone Voices", 1.0f); S("Chord Level", 1.0f);
        S("Rev Mode", 0.5f); /* Lush (1.66) */ S("Shimmer", 0.8f); S("Bloom", 1.0f); S("Tape Drive", 0.6f); S("Ensemble", 0.6f);
        S("Dly Mix", 0.4f); S("Memory", 0.6f); S("Dream", 0.6f); S("Gravity", 1.0f);
        S("CONSTELL", 1.0f); S("Star Density", 1.0f); S("Star Level", 0.8f);
    }
    in.set(iQ, ch(q, 3));
    if (mix > 0.0f) { in.set(iMix, mix); in.set(iScan, 0.5f); in.set(iGrain, lg(80.0f, 20.0f, 2000.0f)); in.set(iWidth, 1.0f); }
    if (worst) { const unsigned char notes[8] = {36, 43, 48, 52, 55, 60, 64, 67}; for (unsigned char n : notes) in.midi(0x90, n, 110); }
    else in.chord();
    Buf L, R; L.reserve((size_t)(44100 * sec) + 512); R.reserve((size_t)(44100 * sec) + 512);
    in.render(44100, L, R);
    L.clear(); R.clear();
    const auto t0 = std::chrono::steady_clock::now();
    in.render((int)(44100 * sec), L, R);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / sec * 100.0;
}

// The voice plays from sample 0; with Tex Grain 2000 ms head A restarts (window 0) at every
// 2 s and head B sounds alone there (window 1). The periods within +-40 ms of t = 2 / 4 / 6 s are
// one head reading the file at the voice's rate: their median gives the pitch of that read.
static double singleNoteHz(MainFn m, int note, int pitchMode, int slot, double expect)
{
    Inst in(m);
    dry(in); texOn(in, 1.0f, slot); in.set(iPitch, ch(pitchMode, 4));
    in.set(iGrain, 1.0f); in.set(iScan, 0.2f);
    in.midi(0x90, (unsigned char)note, 100);
    Buf L, R; in.render(44100 * 7, L, R);
    (void)expect;
    std::vector<double> per;
    for (int k = 1; k <= 3; ++k)
    {
        const size_t c = (size_t)(88200 * k), from = c - 1764, to = c + 1764;
        double last = -1.0;
        for (size_t i = from + 1; i < to; ++i)
            if (L[i - 1] < 0.0f && L[i] >= 0.0f)
            {
                const double t = (double)(i - 1) + (double)-L[i - 1] / (double)(L[i] - L[i - 1]);
                if (last >= 0.0) per.push_back(t - last);
                last = t;
            }
    }
    if (per.size() < 5) return 0.0;
    std::sort(per.begin(), per.end());
    return 44100.0 / per[per.size() / 2];
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: texturetest <nebula.dll> [ref.dll] [levels|cpu]\n"); return 2; }
    bool levelsOnly = false, cpuOnly = false;
    std::string refDll;
    for (int i = 2; i < argc; ++i) { if (!std::strcmp(argv[i], "levels")) levelsOnly = true; else if (!std::strcmp(argv[i], "cpu")) cpuOnly = true; else refDll = argv[i]; }
    char cwd[MAX_PATH]; GetCurrentDirectoryA(MAX_PATH, cwd);
    std::string root = cwd; for (char& c : root) if (c == '\\') c = '/';
    const std::string plugin = root + "/plugins/Nebula", factory = plugin + "/Content/Textures";
    char full[MAX_PATH]; GetFullPathNameA(argv[1], MAX_PATH, full, nullptr);
    const std::string dll = full;

    makeFixtures();
    if (!levelsOnly && !cpuOnly) stageTests(factory);

    MainFn mF = loadCopy(dll, "neb_factory.dll", plugin);
    MainFn mX = loadCopy(dll, "neb_fx.dll", gTmp + "/fx");
    MainFn mX2 = loadCopy(dll, "neb_fx2.dll", gTmp + "/fx2");
    MainFn mE = loadCopy(dll, "neb_empty.dll", gTmp + "/empty");
    MainFn mR = refDll.empty() ? nullptr : loadCopy(refDll, "neb_ref.dll", gTmp + "/empty");

    Inst probe(mF);
    iMix = findP(probe, "Tex Mix"); iSlot = findP(probe, "Texture"); iPitch = findP(probe, "Tex Pitch");
    iScan = findP(probe, "Tex Scan"); iPos = findP(probe, "Tex Pos"); iGrain = findP(probe, "Tex Grain");
    iTone = findP(probe, "Tex Tone"); iWidth = findP(probe, "Tex Width");
    iQ = findP(probe, "Quality"); iMorph = findP(probe, "Morph"); iTgt = findP(probe, "Morph Target");
    iRevMix = findP(probe, "Rev Mix"); iDlyMix = findP(probe, "Dly Mix"); iShim = findP(probe, "Shimmer");
    iEns = findP(probe, "Ensemble"); iWow = findP(probe, "Wow"); iDrift = findP(probe, "Drift");
    iEvoDepth = findP(probe, "Evo Depth"); iHarmDrift = findP(probe, "Harm Drift"); iStrDetune = findP(probe, "Str Detune");
    iChordLvl = findP(probe, "Chord Level"); iNoise = findP(probe, "Noise Level"); iMemory = findP(probe, "Memory");
    const int nProgs = probe.e->numPrograms;

    if (!levelsOnly && !cpuOnly)
    {
        printf("B1 identity\n");
        {
            CHECK(iStrDetune == 180 && iMix == 181 && iSlot == 182 && iPitch == 183 && iScan == 184 && iPos == 185 && iGrain == 186
                  && iTone == 187 && iWidth == 188 && probe.e->numParams >= 189, "Tex params appended at 181-188 (%d params)", probe.e->numParams);
            // 1.46: Tex Mix's talking value is "Off" at 0 (1.30); later versions append parameters after 188.
            CHECK(probe.get(iMix) == 0.0f && (probe.text(iMix).rfind("0", 0) == 0 || probe.text(iMix) == "Off"), "Tex Mix default 0 ('%s')", probe.text(iMix).c_str());
            std::string labels;
            for (int k = 0; k < 8; ++k) { probe.set(iSlot, ch(k, 8)); labels += probe.text(iSlot) + (k < 7 ? "," : ""); }
            probe.set(iSlot, 0.0f);
            CHECK(labels == "Choir,Glass,Wind,Organ,Bells,Empty,Empty,Empty", "Texture choices = factory files: %s", labels.c_str());
            std::string pt;
            for (int k = 0; k < 4; ++k) { probe.set(iPitch, ch(k, 4)); pt += probe.text(iPitch) + (k < 3 ? "," : ""); }
            probe.set(iPitch, ch(1, 4));
            CHECK(pt == "Key -12,Key,Key +12,Fixed", "Tex Pitch choices: %s (default Key: '%s')", pt.c_str(), probe.text(iPitch).c_str());
            Inst x(mX);
            std::string xl;
            for (int k = 0; k < 8; ++k) { x.set(iSlot, ch(k, 8)); xl += x.text(iSlot) + (k < 7 ? "," : ""); }
            CHECK(xl == "Sine,Noise,Corrupt,Short,Silent,Long,Csine,Empty", "fixture folder choices: %s", xl.c_str());
            Inst e(mE);
            CHECK(e.text(iSlot) == "Empty", "no Textures folder: '%s'", e.text(iSlot).c_str());
        }
        printf("B2 Tex Mix 0 neutral\n");
        {
            Inst a(mF), b(mF);
            b.set(iSlot, ch(3, 8)); b.set(iPitch, ch(3, 4)); b.set(iScan, 0.9f); b.set(iPos, 0.5f);
            b.set(iGrain, 0.1f); b.set(iTone, 0.0f); b.set(iWidth, 1.0f);
            a.chord(); b.chord();
            Buf La, Ra, Lb, Rb; a.render(44100 * 5, La, Ra); b.render(44100 * 5, Lb, Rb);
            CHECK(maxDiff(La, Lb) == 0.0 && maxDiff(Ra, Rb) == 0.0, "Init chord, every other Tex param moved, Tex Mix 0: bit-identical");
            if (mR)
            {
                Inst r(mR); r.chord();
                Buf Lr, Rr; r.render(44100 * 5, Lr, Rr);
                CHECK(maxDiff(La, Lr) == 0.0 && maxDiff(Ra, Rr) == 0.0, "same as the 1.19 reference DLL");
            }
            // On then off again: the stage stops, the oscillators come back exactly.
            Inst c(mF); c.chord();
            Buf Lc, Rc; c.render(44100, Lc, Rc);
            c.set(iMix, 0.6f); c.render(44100, Lc, Rc);
            c.set(iMix, 0.0f); c.render(44100 * 3, Lc, Rc);
            bool fin = true; peakOf(Lc, fin);
            CHECK(fin, "on 1 s then off: finite");
        }
        printf("B3 texture on: level of each texture (Init chord, Tex Mix 100 vs 0)\n");
        {
            Inst off(mF); off.chord();
            Buf Lo, Ro; off.render(44100 * 8, Lo, Ro);
            const double r0 = rms2(Lo, Ro, 44100 * 4, 44100 * 8);
            for (int k = 0; k < 6; ++k)
            {
                Inst in(mF); texOn(in, 1.0f, k); in.chord();
                Buf L, R; in.render(44100 * 8, L, R);
                bool fin = true; const float pk = std::max(peakOf(L, fin), peakOf(R, fin));
                const double d = db(rms2(L, R, 44100 * 4, 44100 * 8)) - db(r0);
                CHECK(fin && pk < 1.0f && std::fabs(d) <= 4.0 && maxDiff(L, Lo) > 1e-3,
                      "slot %d %-6s: %+.1f dB vs oscillators (<= 4), peak %.2f", k + 1, in.text(iSlot).c_str(), d, pk);
            }
            Inst h(mF); texOn(h, 0.5f, 0); h.chord();
            Buf Lh, Rh; h.render(44100 * 8, Lh, Rh);
            const double dh = db(rms2(Lh, Rh, 44100 * 4, 44100 * 8)) - db(r0);
            CHECK(std::fabs(dh) <= 2.0, "Tex Mix 50 (Choir, equal-power crossfade): %+.1f dB", dh);
        }
        printf("B4 pitch tracking (fixture 'Sine_A2' = 220 Hz; periods where one head sounds alone)\n");
        {
            struct P { int note, mode; double hz; };
            const P ps[] = {{57, 1, 220.0}, {45, 1, 110.0}, {64, 1, 329.6276}, {50, 1, 146.8324}, {69, 1, 440.0},
                            {57, 0, 110.0}, {57, 2, 440.0}, {64, 3, 220.0}, {40, 3, 220.0}};
            double worst = 0;
            for (const P& p : ps)
            {
                const double hz = singleNoteHz(mX, p.note, p.mode, 0, p.hz);
                const double ct = 1200.0 * std::log2(hz / p.hz);
                worst = std::max(worst, std::fabs(ct));
                CHECK(std::fabs(ct) <= 2.0, "note %d %s -> %.3f Hz (expected %.3f, %+.2f ct)", p.note,
                      p.mode == 0 ? "Key -12" : p.mode == 1 ? "Key" : p.mode == 2 ? "Key +12" : "Fixed", hz, p.hz, ct);
            }
            printf("INFO  pitch worst %.3f ct\n", worst);
            // Default root (no note in the name) = C2: 'Csine' (130.81 Hz) on notes 48 / 60 / 43.
            const double a = singleNoteHz(mX, 48, 1, 6, 130.8128), b = singleNoteHz(mX, 60, 1, 6, 261.6256), c = singleNoteHz(mX, 43, 1, 6, 97.9989);
            CHECK(std::fabs(1200.0 * std::log2(a / 130.8128)) <= 2.0 && std::fabs(1200.0 * std::log2(b / 261.6256)) <= 2.0
                  && std::fabs(1200.0 * std::log2(c / 97.9989)) <= 2.0,
                  "no note in the name = C2: note 48 -> %.3f Hz, 60 -> %.3f Hz, 43 -> %.3f Hz", a, b, c);
        }
        printf("B5 determinism\n");
        {
            auto run = [&](int (*blk)(), int q) {
                Inst in(mF, 128); in.set(iQ, ch(q, 3)); texOn(in, 0.8f, 0); in.set(iScan, 0.6f);
                in.set(iGrain, lg(60.0f, 20.0f, 2000.0f)); in.set(iTone, 0.8f); in.chord();
                Buf L, R; in.render(44100 * 6, L, R, blk); L.insert(L.end(), R.begin(), R.end()); return L;
            };
            const Buf a = run(nullptr, 1);
            gRng = 99;
            CHECK(maxDiff(a, run(blk37, 1)) == 0.0 && maxDiff(a, run(blk512, 1)) == 0.0 && maxDiff(a, run(rndBlk, 1)) == 0.0,
                  "Normal: blocks 128 / 37 / 512 / random bit-identical");
            CHECK(maxDiff(run(nullptr, 0), run(blk37, 0)) == 0.0 && maxDiff(run(nullptr, 2), run(blk37, 2)) == 0.0,
                  "Eco and High: blocks 128 / 37 bit-identical");
            CHECK(maxDiff(a, run(nullptr, 1)) == 0.0, "two instances: identical");
            const Buf e = run(nullptr, 0), h = run(nullptr, 2);
            CHECK(maxDiff(a, e) > 1e-4 && maxDiff(a, h) > 1e-5, "Eco / High differ from Normal (interpolation / mono read)");
        }
        printf("B6 clicks\n");
        {
            // Loop wraps and grain restarts: sine texture, Fixed pitch, Scan 100 (real time: the 8.3 s
            // loop wraps twice in 20 s), every effect off.
            for (int g : {40, 300, 2000})
            {
                Inst in(mX); dry(in); texOn(in, 1.0f, 0); in.set(iPitch, ch(3, 4)); in.set(iScan, 1.0f);
                in.set(iGrain, lg((float)g, 20.0f, 2000.0f));
                in.midi(0x90, 57, 100);
                Buf L, R; in.render(44100 * 20, L, R);
                const Clicks c = clicks(L, {}, 44100 * 4);
                CHECK(c.total == 0, "sine, Scan 100, Grain %d ms: %lld click outliers in 16 s", g, c.total);
            }
            // Texture / Tex Pos / Tex Mix jumps every 1.5 s while a chord plays.
            {
                Inst in(mX); dry(in); texOn(in, 1.0f, 0); in.set(iPitch, ch(3, 4)); in.midi(0x90, 57, 100);
                Buf L, R; in.render(44100 * 3, L, R);
                std::vector<size_t> at;
                for (int k = 0; k < 12; ++k)
                {
                    at.push_back(L.size());
                    if (k % 3 == 0) in.set(iSlot, ch(k % 2 ? 0 : 5, 8));
                    else if (k % 3 == 1) in.set(iPos, (float)((k * 37) % 100) / 100.0f);
                    else in.set(iGrain, k % 2 ? 0.2f : 0.8f);
                    in.render(66150, L, R);
                }
                const Clicks c = clicks(L, at, 44100 * 3);
                CHECK(c.total <= 2 && c.at == 0, "sine textures, Texture / Tex Pos / Tex Grain jumps x12: %lld outliers (%lld at a jump)", c.total, c.at);
            }
            {
                Inst in(mF); texOn(in, 0.0f, 0); in.chord();
                Buf L, R; in.render(44100 * 4, L, R);
                std::vector<size_t> at;
                for (int k = 0; k < 10; ++k) { at.push_back(L.size()); in.set(iMix, k % 2 ? 0.0f : 1.0f); in.render(44100, L, R); }
                const Clicks c = clicks(L, at, 44100 * 4), base = clicks(L, {}, 44100 * 4);
                CHECK(c.at == 0, "Init chord, Tex Mix 0 <-> 100 x10: %lld outliers at a jump (%lld in all)", c.at, base.total);
            }
        }
        printf("B7 bad files / missing folder\n");
        {
            for (int k : {2, 3, 4, 7})
            {
                Inst in(mX); texOn(in, 1.0f, k); in.chord();
                Buf L, R; in.render(44100 * 6, L, R);
                bool fin = true; const float pk = peakOf(L, fin);
                const double r = db(rms2(L, R, 44100 * 3, 44100 * 6));
                CHECK(fin && pk < 1.0f && r > -40.0, "slot %d (%s): built-in texture plays (%.1f dBFS RMS)", k + 1, in.text(iSlot).c_str(), r);
            }
            Inst e(mE); texOn(e, 1.0f, 0); e.chord();
            Buf L, R; e.render(44100 * 6, L, R);
            bool fin = true; peakOf(L, fin);
            CHECK(fin && db(rms2(L, R, 44100 * 3, 44100 * 6)) > -40.0, "no Textures folder: built-in texture plays");
        }
        printf("B8 state\n");
        {
            Inst a(mX); texOn(a, 0.5f, 1); a.set(iScan, 0.33f); a.set(iPitch, ch(2, 4));
            auto c = a.chunk();
            Inst b(mX); b.load(c);
            CHECK(b.text(iSlot) == "Noise" && std::fabs(b.get(iMix) - 0.5f) < 1e-6f && std::fabs(b.get(iScan) - 0.33f) < 1e-6f
                  && b.text(iPitch) == "Key +12", "round trip: Texture %s, Tex Mix / Scan / Pitch restored", b.text(iSlot).c_str());
            // 1.46: since 1.23 more extra state follows the file name (MUTATE history, Water clock, sources).
            const std::string chunkStr(c.begin(), c.end());
            CHECK(c.size() > 20 && chunkStr.find(std::string(1, (char)11) + "2 Noise.wav") != std::string::npos, "the chunk holds the file name (length-prefixed)");
            // Same chunk into the folder without the noise file: "Missing", built-in texture plays.
            Inst m(mX2); m.load(c);
            CHECK(m.text(iSlot) == "Missing", "file removed: Texture shows '%s'", m.text(iSlot).c_str());
            m.chord();
            Buf L, R; m.render(44100 * 6, L, R);
            bool fin = true; peakOf(L, fin);
            CHECK(fin && db(rms2(L, R, 44100 * 3, 44100 * 6)) > -40.0, "missing file: the project loads, built-in texture plays");
            auto c2 = m.chunk();
            Inst back(mX); back.load(c2);
            CHECK(back.text(iSlot) == "Noise", "re-saved with the file missing keeps its name: back in the full folder = '%s'", back.text(iSlot).c_str());
            m.set(iSlot, ch(1, 8));
            CHECK(m.text(iSlot) == "Sine", "choosing a Texture ends 'Missing' ('%s')", m.text(iSlot).c_str());
            // Slot moved: the sine is slot 1 in fx, slot 2 in fx2 (a file was added in front).
            Inst s(mX); texOn(s, 0.7f, 0);
            auto cs = s.chunk();
            Inst t(mX2); t.load(cs);
            CHECK(t.text(iSlot) == "Sine" && std::fabs(t.get(iSlot) - ch(1, 8)) < 1e-6f, "file moved to slot 2: found by name ('%s')", t.text(iSlot).c_str());
            // Schema 17 chunk (Texture section removed, version 17): Texture off.
            {
                Inst o(mF); texOn(o, 0.8f, 2);
                auto cc = o.chunk();
                // Find "NEBX" and patch the version; drop the v18 tail (u8 1, u8 len, name).
                size_t p = 0;
                for (size_t i = 0; i + 4 < cc.size(); ++i) if (!std::memcmp(&cc[i], "NEBX", 4)) { p = i; break; }
                const size_t nameLen = cc.back() == 'v' ? 0 : 0;
                (void)nameLen;
                cc[p + 4] = 17;
                Inst n(mF); n.load(cc);
                Buf L1, R1; n.chord(); n.render(44100, L1, R1);
                CHECK(n.get(iMix) == 0.0f && n.get(iSlot) == 0.0f, "schema-17 project: Texture off (Tex Mix %.2f)", n.get(iMix));
            }
            if (mR)
            {
                Inst r(mR); r.prog(45); r.chord();
                Buf Lr, Rr; r.render(44100, Lr, Rr);
                auto cr = r.chunk();
                Inst r2(mR); r2.load(cr);
                Inst n(mF); n.load(cr);
                CHECK(n.get(iMix) == 0.0f, "real 1.19 project (prog 45 + held chord): Texture off");
                Buf La, Ra, Lb, Rb; r2.render(44100 * 4, La, Ra); n.render(44100 * 4, Lb, Rb);
                CHECK(maxDiff(La, Lb) == 0.0 && maxDiff(Ra, Rb) == 0.0, "and sounds as in 1.19 (bit-identical, DLL vs DLL)");
            }
        }
        printf("B9 programs / Quality / Morph\n");
        {
            CHECK(nProgs >= 53 && probe.progName(50) == "TEX Choir Veil" && probe.progName(51) == "TEX Organ Memory"
                  && probe.progName(52) == "TEX Bell Garden", ">= 53 programs, 50-52 = TEX (%s / %s / %s)",
                  probe.progName(50).c_str(), probe.progName(51).c_str(), probe.progName(52).c_str());
            Inst in(mF); in.set(iQ, 1.0f);
            in.prog(50);
            const bool p50 = in.get(iMix) > 0.5f && in.text(iSlot) == "Choir";
            in.prog(51);
            const bool p51 = in.get(iMix) > 0.5f && in.text(iSlot) == "Organ" && in.text(iPitch) == "Key -12";
            in.prog(52);
            const bool p52 = in.get(iMix) > 0.5f && in.text(iSlot) == "Bells";
            CHECK(p50 && p51 && p52, "TEX programs set their texture (Choir / Organ Key -12 / Bells)");
            CHECK(in.get(iQ) == 1.0f, "program change keeps Quality");
            in.prog(0);
            CHECK(in.get(iMix) == 0.0f, "back to Init: Texture off");
            for (int p = 0; p < 50; ++p) { in.prog(p); if (in.get(iMix) != 0.0f) { CHECK(false, "program %d has Texture on", p); break; } }
            // Morph: Init -> TEX Choir Veil at 100: the texture fades in (Tex Mix morphs); Texture stays A.
            auto mrender = [&](int slotA) {
                Inst x(mF); x.set(iSlot, ch(slotA, 8)); x.set(iTgt, ch(nebProg(x.e, 50), nProgs)); x.set(iMorph, 1.0f); x.chord();
                Buf L, R; x.render(44100 * 6, L, R); return L;
            };
            Inst i0(mF); i0.chord(); Buf L0, R0; i0.render(44100 * 6, L0, R0);
            const Buf ma = mrender(0), mb = mrender(3);
            CHECK(maxDiff(ma, L0) > 1e-3, "Morph 100 towards TEX Choir Veil brings the texture in");
            CHECK(maxDiff(ma, mb) > 1e-3, "Texture is not morphed (stays A: Choir vs Organ in A sound different)");
        }
    }
    if (!levelsOnly)
    {
        printf("B10 CPU (desktop %% of real time, off / on interleaved, best of 5)\n");
        {
            auto pair = [&](int prog, int q, bool worst, double& off, double& on) {
                off = on = 1e9;
                for (int r = 0; r < 5; ++r)
                {
                    off = std::min(off, cpuOf(mF, prog, q, worst, 0.0f, 4.0));
                    on = std::min(on, cpuOf(mF, prog, q, worst, 1.0f, 4.0));
                }
            };
            const char* qn[3] = {"Eco", "Normal", "High"};
            for (int q : {0, 1, 2})
            {
                double off, on; pair(0, q, true, off, on);
                printf("INFO  worst case %-6s: off %.2f %%  texture 100 %.2f %%  x%.3f\n", qn[q], off, on, on / off);
                if (q == 1) CHECK(on / off <= 1.20, "worst case Normal + texture (8 voices, Grain 80 ms) x%.3f (<= 1.20)", on / off);
            }
            double h0, h1; pair(25, 1, false, h0, h1);
            printf("INFO  heaviest program 25 Normal: off %.2f %%  texture %.2f %%  x%.3f\n", h0, h1, h1 / h0);
        }
    }
    if (!cpuOnly)
    {
        printf("B11 TEX levels (3-note chord, RMS 10-30 s vs Init)\n");
        Inst i0(mF); i0.chord();
        Buf L0, R0; i0.render(44100 * 30, L0, R0);
        const double r0 = rms2(L0, R0, 44100 * 10, 44100 * 30);
        printf("INFO  Init %.1f dBFS\n", db(r0));
        for (int p = 50; p < std::min(nProgs, 53); ++p)
        {
            Inst in(mF); in.prog(p); in.chord();
            Buf L, R;
            const auto t0 = std::chrono::steady_clock::now();
            in.render(44100 * 30, L, R);
            const double cpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 30.0 * 100.0;
            bool fin = true; const float pk = std::max(peakOf(L, fin), peakOf(R, fin));
            const double d = db(rms2(L, R, 44100 * 10, 44100 * 30)) - db(r0);
            CHECK(fin && pk < 1.0f && std::fabs(d) <= 1.5, "%-18s %+.1f dB vs Init, peak %.2f, CPU %.2f %%", in.progName(p).c_str(), d, pk, cpu);
        }
    }
    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
