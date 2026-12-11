// 1.15 Grain harness (Phase 21): the granular cloud stage and the GRN programs (40-43).
// Drives nebula.dll through the VST2 ABI. Finds parameters by name.
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/graintest.cpp -o <tmp>/graintest.exe
// Run:   graintest.exe <nebula.dll> [levels]   (levels = only the program loudness table)
// Checks: identity (params 166-173 after Morph, defaults, value texts), Grain Mix 0 bit-neutral
// whatever the other Grain settings, Grain on changes the sound at a similar level, 60 s at the
// extremes (every Pitch, Reverse 0 / 100, Size / Density min / max, Spray / Spread max, Eco /
// Normal / High) finite and unclipped, determinism (same render twice, blocks 128 / 37 / 512
// bit-identical), on / off and Freeze toggles without clicks, Grain Freeze holds the cloud after
// the notes end (and without it the cloud dies with them), state round trip, schema-14 projects
// load Grain off, program change applies / removes Grain and keeps Quality, Program Morph
// (continuous Grain params morph, Grain Pitch / Freeze stay A), CPU budget (worst-case Grain
// adds <= 25 % to the heaviest factory program in Normal; Eco cheaper), GRN programs: 30 s
// finite / unclipped, RMS within +-1.5 dB of Init (table).
#include <cctype>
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
static MainFn g_main;
static int fails = 0;
#define CHECK(c, msg, ...) do { char _b[320]; snprintf(_b, sizeof _b, msg, ##__VA_ARGS__); \
    if (c) printf("PASS  %s\n", _b); else { printf("FAIL  %s\n", _b); ++fails; } } while (0)

typedef std::vector<float> Buf;

struct Inst
{
    AEffect* e;
    int bs;
    explicit Inst(int blockSize = 128) : bs(blockSize)
    {
        e = g_main(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
    }
    void restart()   // hard restart (a project opened at its settings: Morph without glide)
    {
        e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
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
    // Renders `frames` (L and R appended); blk < 0: random block sizes 32..512 (seeded).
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
    void chordOff() { midi(0x80, 48, 0); midi(0x80, 55, 0); midi(0x80, 64, 0); }
    std::string progName(int p) { char b[256] = {}; e->dispatcher(e, effGetProgramNameIndexed, nebProg(e, p), 0, b, 0); return b; }
    std::string text(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::string name(int i) { char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0); return b; }
    std::vector<float> params() { std::vector<float> v; for (int i = 0; i < e->numParams; ++i) v.push_back(get(i)); return v; }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + n);
    }
    void load(std::vector<unsigned char>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

static Inst* gProbe = nullptr;
static int P(const char* name)
{
    for (int i = 0; i < gProbe->e->numParams; ++i) if (gProbe->name(i) == name) return i;
    printf("parameter %s not found\n", name);
    std::exit(2);
}

// Normalised values of plain settings (ranges as in NebulaSetup.h).
static float lin(float v, float lo, float hi) { return (v - lo) / (hi - lo); }
static float lg(float v, float lo, float hi) { return std::log(v / lo) / std::log(hi / lo); }
static float pct(float v) { return v * 0.01f; }
static float choice(int v, int n) { return (float)v / (float)(n - 1); }

static int iMix, iSize, iDens, iPitch, iSpray, iSprd, iRev, iFrz, iQ, iMorph, iTgt, iRevMix, iDlyMix, iRel;
static float nSize(float ms) { return lg(ms, 20.0f, 500.0f); }
static float nDens(float d) { return lg(d, 1.0f, 40.0f); }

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

// Worst case Grain: everything at its most expensive / extreme.
static void grainMax(Inst& in)
{
    in.set(iMix, 1.0f); in.set(iSize, 1.0f); in.set(iDens, 1.0f); in.set(iPitch, choice(4, 5));
    in.set(iSpray, 1.0f); in.set(iSprd, 1.0f); in.set(iRev, 0.5f);
}

static double cpuOf(int prog, int q, bool grain, double sec)
{
    Inst in; in.prog(prog); in.set(iQ, choice(q, 3));
    if (grain) grainMax(in);
    in.chord();
    Buf L, R; L.reserve((size_t)(44100 * sec) + 512); R.reserve((size_t)(44100 * sec) + 512);
    in.render(44100, L, R);   // settle (grains fill the buffer)
    L.clear(); R.clear();
    const auto t0 = std::chrono::steady_clock::now();
    in.render((int)(44100 * sec), L, R);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / sec * 100.0;
}

// Second-difference outliers at the first two samples of the given block starts vs elsewhere.
struct Clicks { long long at = 0, total = 0, n = 0, nAt = 0; double expect() const { return n ? (double)total * nAt / n : 0; } };
static Clicks clicks(const Buf& x, const std::vector<size_t>& starts)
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
        ++c.n; if (mark[i]) ++c.nAt;
        if (out) { ++c.total; if (mark[i]) ++c.at; }
    }
    return c;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: graintest <nebula.dll> [levels]\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    g_main = h ? (MainFn)GetProcAddress(h, "VSTPluginMain") : nullptr;
    if (!g_main) { printf("cannot load %s\n", argv[1]); return 2; }
    const bool levelsOnly = argc > 2 && !std::strcmp(argv[2], "levels");
    gProbe = new Inst;
    iMix = P("Grain Mix"); iSize = P("Grain Size"); iDens = P("Grain Dens"); iPitch = P("Grain Pitch");
    iSpray = P("Grain Spray"); iSprd = P("Grain Spread"); iRev = P("Reverse"); iFrz = P("Grain Freeze");
    iQ = P("Quality"); iMorph = P("Morph"); iTgt = P("Morph Target"); iRevMix = P("Rev Mix");
    iDlyMix = P("Dly Mix"); iRel = P("Amp Release");
    const int np = gProbe->e->numPrograms;
    printf("graintest: %s, %d params, %d programs\n", argv[1], gProbe->e->numParams, np);

    if (!levelsOnly)
    {
    // 1 identity
    {
        Inst in;
        CHECK(iMix == 166 && iSize == 167 && iDens == 168 && iPitch == 169 && iSpray == 170 && iSprd == 171
              && iRev == 172 && iFrz == 173 && iMorph == 165 && in.e->numParams >= 174,
              "Grain params appended at 166-173 after Morph (165), >= 174 params (1.16: Freeze Mode follows)");
        // 1.46: talking values (1.21 units, 1.30 "Off" where 0 switches a stage off): Mix / Reverse "Off",
        // Spray / Spread "20 %" / "60 %" -- the number before the unit is what is checked (as Size / Dens).
        auto zero = [](const std::string& t) { return t == "0" || t == "Off"; };
        auto bare = [](const std::string& t) { const size_t s = t.find(' '); return (!t.empty() && std::isalpha((unsigned char)t[0]) && s != std::string::npos && s + 1 < t.size() && (std::isdigit((unsigned char)t[s + 1]) || t[s + 1] == '+' || t[s + 1] == '-')) ? t.substr(s + 1) : t; };   // 1.50: "Warm 2.2 kHz" -> "2.2 kHz"
        auto num = [](const std::string& t, const char* n) { const size_t k = std::strlen(n); return t.compare(0, k, n) == 0 && (t.size() == k || t[k] == ' '); };
        CHECK(in.get(iMix) == 0.0f && zero(in.text(iMix)) && bare(in.text(iSize)).rfind("120", 0) == 0 && bare(in.text(iDens)).rfind("12.0", 0) == 0   // 1.21: "120 ms", "12.0/s"
              && in.text(iPitch) == "0 st" && num(bare(in.text(iSpray)), "20") && num(bare(in.text(iSprd)), "60") && zero(in.text(iRev))
              && in.get(iFrz) == 0.0f,
              "defaults Mix 0, Size %s, Dens %s, Pitch %s, Spray %s, Spread %s, Reverse %s, Freeze off",
              in.text(iSize).c_str(), in.text(iDens).c_str(), in.text(iPitch).c_str(), in.text(iSpray).c_str(),
              in.text(iSprd).c_str(), in.text(iRev).c_str());
        in.set(iPitch, 1.0f);
        CHECK(in.text(iPitch) == "Random", "Grain Pitch choices end with Random");
        bool names = np >= 44;
        for (int p = 40; p < 44 && p < np; ++p) { const std::string n = in.progName(p); names = names && n.rfind("GRN ", 0) == 0 && n.size() <= 24; }
        CHECK(names, "programs 40-43 = GRN family, names <= 24 characters (%d programs)", np);
    }

    // 2 Grain Mix 0 is bit-neutral whatever the other Grain settings
    {
        Inst a, b;
        b.set(iSize, 0.9f); b.set(iDens, 0.8f); b.set(iPitch, choice(4, 5)); b.set(iSpray, 1.0f);
        b.set(iSprd, 0.0f); b.set(iRev, 1.0f); b.set(iFrz, 1.0f);
        a.chord(); b.chord();
        Buf La, Ra, Lb, Rb; a.render(44100 * 6, La, Ra); b.render(44100 * 6, Lb, Rb);
        CHECK(maxDiff(La, Lb) == 0.0 && maxDiff(Ra, Rb) == 0.0, "Grain Mix 0: output bit-identical whatever the other Grain settings");
    }

    // 3 Grain on: changes the sound, similar level
    {
        Inst a, b;
        a.set(iRevMix, 0.0f); b.set(iRevMix, 0.0f);
        b.set(iMix, 1.0f);
        a.chord(); b.chord();
        Buf La, Ra, Lb, Rb; a.render(44100 * 10, La, Ra); b.render(44100 * 10, Lb, Rb);
        const double r0 = rms2(La, Ra, 44100 * 4, La.size()), r1 = rms2(Lb, Rb, 44100 * 4, Lb.size());
        CHECK(maxDiff(La, Lb) > 1e-3, "Grain Mix 100 changes the sound");
        CHECK(std::fabs(db(r1) - db(r0)) <= 3.0, "Grain Mix 100 (defaults) level %.1f dB vs dry %.1f dBFS (Rev Mix 0, within 3 dB)", db(r1) - db(r0), db(r0));
        Inst c; c.set(iRevMix, 0.0f); c.set(iMix, 0.5f); c.chord();
        Buf Lc, Rc; c.render(44100 * 10, Lc, Rc);
        const double r2 = rms2(Lc, Rc, 44100 * 4, Lc.size());
        CHECK(std::fabs(db(r2) - db(r0)) <= 3.0, "Grain Mix 50 level %.1f dB vs dry (within 3 dB)", db(r2) - db(r0));
    }

    // 4 extremes: finite, unclipped, bounded (60 s each)
    {
        struct Ext { const char* what; float size, dens; int pitch; float rev, spray, sprd; int q; };
        const Ext ex[] = {
            {"Size max, Dens max, Pitch 0", 1, 1, 0, 0, 1, 1, 1}, {"Size max, Dens max, +12", 1, 1, 1, 0, 1, 1, 1},
            {"Size max, Dens max, +7 reverse", 1, 1, 2, 1, 1, 1, 1}, {"Size max, Dens max, -12", 1, 1, 3, 0, 1, 1, 1},
            {"Size min, Dens max, Random", 0, 1, 4, 0.5f, 1, 1, 1}, {"Size max, Dens min, Random rev", 1, 0, 4, 1, 0, 0, 1},
            {"Size min, Dens min, +12 rev", 0, 0, 1, 1, 0, 1, 1}, {"Max Random, Eco", 1, 1, 4, 0.5f, 1, 1, 0},
            {"Max Random, High", 1, 1, 4, 0.5f, 1, 1, 2}};
        bool ok = true; double worstPk = 0, lo = 1e9, hi = -1e9;
        for (const Ext& x : ex)
        {
            Inst in; in.prog(21); in.set(iQ, choice(x.q, 3));
            in.set(iMix, 1.0f); in.set(iSize, x.size); in.set(iDens, x.dens); in.set(iPitch, choice(x.pitch, 5));
            in.set(iRev, x.rev); in.set(iSpray, x.spray); in.set(iSprd, x.sprd);
            in.midi(0x90, 36, 127); in.chord(); in.midi(0x90, 72, 127);
            Buf L, R; in.render(44100 * 60, L, R);
            bool fin = true; const float pk = std::max(peakOf(L, fin), peakOf(R, fin));
            const double r = db(rms2(L, R, 44100 * 5, L.size()));
            Inst d; d.prog(21); d.set(iQ, choice(x.q, 3)); d.midi(0x90, 36, 127); d.chord(); d.midi(0x90, 72, 127);
            Buf Ld, Rd; d.render(44100 * 20, Ld, Rd);
            const double rd = db(rms2(Ld, Rd, 44100 * 5, Ld.size()));
            printf("      %-32s peak %.3f, RMS %+.1f dB vs Grain off\n", x.what, pk, r - rd);
            worstPk = std::max(worstPk, (double)pk); lo = std::min(lo, r - rd); hi = std::max(hi, r - rd);
            if (!fin || pk >= 0.999f || r - rd < -30.0 || r - rd > 6.0) ok = false;
        }
        CHECK(ok, "extremes (prog 21, 5 notes vel 127, 60 s): finite, peak %.3f < 0.999, RMS %+.1f..%+.1f dB vs Grain off (-30..+6; sparse grains are quiet by design)", worstPk, lo, hi);
    }

    // 5 determinism and block-size independence
    {
        auto run = [](int bs, bool rnd) {
            Inst in(bs); gRng = 7;
            in.set(iMix, 0.6f); in.set(iPitch, choice(4, 5)); in.set(iRev, 0.5f); in.set(iSpray, 0.7f);
            in.set(iDens, nDens(25.0f)); in.set(iSize, nSize(80.0f));
            in.chord();
            Buf L, R; in.render(44100 * 8, L, R, rnd ? rndBlk : nullptr);
            L.insert(L.end(), R.begin(), R.end());
            return L;
        };
        const Buf a = run(128, false), b = run(128, false), c = run(37, false), d = run(512, false), e = run(128, true);
        CHECK(maxDiff(a, b) == 0.0, "same settings twice: bit-identical (deterministic grains)");
        CHECK(maxDiff(a, c) == 0.0 && maxDiff(a, d) == 0.0 && maxDiff(a, e) == 0.0,
              "blocks 128 / 37 / 512 / random: bit-identical (diff %.3g / %.3g / %.3g)", maxDiff(a, c), maxDiff(a, d), maxDiff(a, e));
    }

    // 6 clicks: Grain Mix jumps 0 <-> 100 and Freeze toggles at random block starts
    {
        Inst in; in.set(iRevMix, 0.0f); in.set(iSize, nSize(200.0f));
        in.chord();
        Buf L, R; std::vector<size_t> starts;
        unsigned s = 3; int ev = 0;
        float l[512], r[512]; float* out[2] = {l, r}; float* inb[2] = {nullptr, nullptr};
        size_t pos = 0, next = 44100;
        while (pos < (size_t)44100 * 40)
        {
            s = s * 1664525u + 1013904223u;
            const int n = 32 + (int)((s >> 8) % 481u);
            if (pos >= next)
            {
                s = s * 1664525u + 1013904223u;
                if ((s >> 9) % 3 == 0) in.set(iFrz, in.get(iFrz) > 0.5f ? 0.0f : 1.0f);
                else in.set(iMix, in.get(iMix) > 0.5f ? 0.0f : 1.0f);
                starts.push_back(pos); ++ev;
                next = pos + 22050 + (s >> 12) % 44100u;
            }
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            in.e->processReplacing(in.e, inb, out, n);
            L.insert(L.end(), l, l + n); R.insert(R.end(), r, r + n);
            pos += (size_t)n;
        }
        const Clicks cl = clicks(L, starts), cr = clicks(R, starts);
        const double e = cl.expect() + cr.expect();
        CHECK(cl.at + cr.at <= 1.0 + 3.0 * e, "%d Mix / Freeze jumps: %lld outliers at the jumps vs %.2f expected", ev, cl.at + cr.at, e);
    }

    // 7 Grain Freeze holds the cloud after the notes end
    {
        auto run = [](bool freeze, double& held, double& early) {
            Inst in; in.set(iRevMix, 0.0f); in.set(iDlyMix, 0.0f); in.set(iRel, lg(500.0f, 10.0f, 30000.0f));
            in.set(iMix, 1.0f); in.set(iSize, nSize(250.0f)); in.set(iSpray, 0.5f);
            in.chord();
            Buf L, R; in.render(44100 * 4, L, R);
            if (freeze) in.set(iFrz, 1.0f);
            in.chordOff();
            in.render(44100 * 26, L, R);
            early = rms2(L, R, 44100 * 2, 44100 * 4);
            held = rms2(L, R, 44100 * 25, 44100 * 30);
        };
        double h1, e1, h0, e0; run(true, h1, e1); run(false, h0, e0);
        CHECK(db(h1) - db(e1) > -6.0, "Freeze on: 21-26 s after note-off the cloud plays on (%.1f dB vs while playing)", db(h1) - db(e1));
        CHECK(db(h0) < -80.0, "Freeze off: silence after the notes end (%.1f dBFS)", db(h0));
    }

    // 8 state round trip; schema-14 projects load Grain off
    {
        Inst a; a.prog(2);
        a.set(iMix, 0.4f); a.set(iSize, nSize(300.0f)); a.set(iDens, nDens(8.0f)); a.set(iPitch, choice(2, 5));
        a.set(iSpray, 0.35f); a.set(iSprd, 0.9f); a.set(iRev, 0.25f); a.set(iFrz, 1.0f);
        a.chord();
        Buf L, R; a.render(44100, L, R);
        std::vector<unsigned char> c = a.chunk();
        Inst b, d; b.load(c); d.load(c);
        bool same = true;
        for (int i : {iMix, iSize, iDens, iPitch, iSpray, iSprd, iRev, iFrz}) same = same && b.get(i) == a.get(i);
        CHECK(same, "project round trip keeps every Grain parameter");
        b.chord(); d.chord();
        Buf Lb, Rb, Ld, Rd; b.render(44100 * 4, Lb, Rb); d.render(44100 * 4, Ld, Rd);
        CHECK(maxDiff(Lb, Ld) == 0.0 && b.chunk() == d.chunk() && rms(Lb, 0, Lb.size()) > 1e-4,
              "a project opened twice renders bit-identically and saves the same chunk");
        size_t pos = 0;
        for (size_t i = 0; i + 8 <= c.size(); ++i) if (!std::memcmp(&c[i], "NEBX", 4)) { pos = i + 4; break; }
        CHECK(pos && c[pos] >= 15, "new projects are saved with schema >= 15 (%d)", pos ? c[pos] : -1);
        c[pos] = 14;
        Inst o; o.set(iMix, 0.7f); o.load(c);
        Buf Lo, Ro; o.render(512, Lo, Ro);
        bool off = true;
        for (int i : {iMix, iSize, iDens, iPitch, iSpray, iSprd, iRev, iFrz}) off = off && o.get(i) == gProbe->get(i);
        CHECK(off, "schema-14 project loads Grain off (every Grain param at default)");
    }

    // 9 programs apply / remove Grain, keep Quality
    {
        Inst in; in.set(iQ, choice(0, 3));
        in.prog(40);
        const float m40 = in.get(iMix);
        in.set(iMix, 0.9f);
        in.prog(41);
        const bool p41 = in.get(iPitch) == choice(1, 5) && in.get(iMix) > 0.0f;
        in.prog(0);
        CHECK(m40 > 0.0f && p41 && in.get(iMix) == 0.0f && in.get(iPitch) == 0.0f && in.get(iQ) == choice(0, 3),
              "program change sets the program's Grain (GRN on, Init off) and keeps Quality");
    }

    // 10 Program Morph: continuous Grain params morph, Grain Pitch / Freeze stay A
    {
        auto render = [](Inst& in) { in.chord(); Buf L, R; in.render(44100 * 6, L, R); L.insert(L.end(), R.begin(), R.end()); return L; };
        // A = program 40 with Grain Mix 0, Spray 0 -> Morph 100 % towards 40 = program 40 itself.
        Inst ref; ref.prog(40); ref.restart(); const Buf r40 = render(ref);
        Inst a; a.prog(40); a.set(iMix, 0.0f); a.set(iSpray, 0.0f); a.set(iSize, nSize(30.0f));
        a.set(iTgt, choice(nebProg(a.e, 40), np)); a.set(iMorph, 1.0f); a.restart();
        const Buf m = render(a);
        CHECK(maxDiff(m, r40) <= 1e-5 && maxDiff(m, r40) >= 0.0, "Morph 100 %% towards GRN Stardust Cloud from it with Grain Mix / Spray / Size changed = the program (%.3g)", maxDiff(m, r40));
        // A = program 41 with Grain Pitch 0 -> Morph 100 % towards 41 keeps Pitch 0 (= A itself).
        Inst b; b.prog(41); b.set(iPitch, 0.0f); b.restart(); const Buf bA = render(b);
        Inst c; c.prog(41); c.set(iPitch, 0.0f); c.set(iTgt, choice(nebProg(c.e, 41), np)); c.set(iMorph, 1.0f); c.restart();
        const Buf cm = render(c);
        Inst d; d.prog(41); d.restart(); const Buf d41 = render(d);
        CHECK(maxDiff(cm, bA) <= 1e-5 && maxDiff(cm, d41) > 1e-3, "Grain Pitch is not morphed (Morph 100 %% = A with its own Pitch)");
        // Morph 50 % from Init towards a GRN program turns the cloud partly on.
        Inst e; e.set(iTgt, choice(nebProg(e.e, 42), np)); e.set(iMorph, 0.5f); const Buf em = render(e);
        Inst f; const Buf f0 = render(f);
        CHECK(maxDiff(em, f0) > 1e-3, "Morph 50 %% Init -> GRN Reverse Tides moves the sound (Grain Mix morphs)");
    }

    // 11 CPU budget
    {
        // Heaviest factory program in Normal (no Grain).
        int heavy = 0; double hc = 0;
        for (int p = 0; p < np; ++p)
        {
            if (p >= 40) continue;   // GRN programs are measured below with Grain on
            const double c = cpuOf(p, 1, false, 3.0);
            if (c > hc) { hc = c; heavy = p; }
        }
        double base[3] = {1e9, 1e9, 1e9}, on[3] = {1e9, 1e9, 1e9};
        for (int rep = 0; rep < 5; ++rep)
            for (int q = 0; q < 3; ++q)
            {
                base[q] = std::min(base[q], cpuOf(heavy, q, false, 6.0));
                on[q] = std::min(on[q], cpuOf(heavy, q, true, 6.0));
            }
        static const char* qn[3] = {"Eco", "Normal", "High"};
        printf("      heaviest program %d (%s); desktop %% of real time, best of 5 (x15-25 = one Live III core):\n", heavy, gProbe->progName(heavy).c_str());
        for (int q = 0; q < 3; ++q)
            printf("      %-6s Grain off %.2f  worst-case Grain on %.2f  (+%.2f, %+.0f %%)\n", qn[q], base[q], on[q], on[q] - base[q], 100.0 * (on[q] / base[q] - 1.0));
        CHECK(on[1] <= 1.25 * base[1], "worst-case Grain adds <= 25 %% to the heaviest program in Normal (%+.0f %%)", 100.0 * (on[1] / base[1] - 1.0));
        CHECK(on[0] - base[0] < on[1] - base[1], "Grain cheaper in Eco (+%.2f) than Normal (+%.2f)", on[0] - base[0], on[1] - base[1]);
    }
    }

    // 12 GRN programs: 30 s finite, unclipped, level-matched to Init
    {
        auto loud = [&](int p, double& r, float& pk, bool& fin, double& cpu) {
            Inst a; a.prog(p); a.chord();
            Buf L, R; L.reserve(44100 * 31); R.reserve(44100 * 31);
            const auto t0 = std::chrono::steady_clock::now();
            a.render(44100 * 30, L, R);
            cpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 30.0 * 100.0;
            fin = true;
            pk = std::max(peakOf(L, fin), peakOf(R, fin));
            r = rms2(L, R, 44100 * 10, L.size());
        };
        double r0, c0; float pk0; bool f0; loud(0, r0, pk0, f0, c0);
        printf("      %-2s %-22s %9s %8s %8s %7s\n", "#", "program", "RMS dBFS", "vs Init", "peak", "CPU %");
        printf("      %-2d %-22s %9.1f %8s %8.3f %7.2f\n", 0, gProbe->progName(0).c_str(), db(r0), "-", pk0, c0);
        bool ok = true, lvl = true;
        for (int p = 40; p < np; ++p)
        {
            double r, c; float pk; bool fin; loud(p, r, pk, fin, c);
            const double d = db(r) - db(r0);
            printf("      %-2d %-22s %9.1f %+8.1f %8.3f %7.2f\n", p, gProbe->progName(p).c_str(), db(r), d, pk, c);
            if (!fin || pk >= 0.999f) ok = false;
            // 1.28: TEX Organ Memory (51) and WTR 53-58 keep their 1.20 / 1.22 Master trims (their
            // sound stays bit-identical to 1.22.2); their known offsets (-1.6..+4.6 dB) are allowed
            // within -2..+5 dB. Every other program, the 1.28 ones included, within +-1.5 dB.
            const bool legacy = p == 51 || (p >= 53 && p <= 58);
            // 1.78: the struck NOR sounds (Glass Chimes, Far Bells, Night Keys) die away by design: their level is
            // the short-term maximum of the strike (nortest, loudtest pre=3), not a held chord at 10-30 s.
            const std::string pn = gProbe->progName(p);
            if (pn == "NOR Glass Chimes" || pn == "NOR Far Bells" || pn == "NOR Night Keys") continue;
            if (legacy ? (d < -2.0 || d > 5.0) : std::fabs(d) > 1.5) lvl = false;
        }
        CHECK(ok, "GRN programs: 30 s finite, no clipping");
        CHECK(lvl, "GRN programs: level matched (+-1.5 dB RMS vs Init Nebula, 3-note chord, 10-30 s; TEX Organ / WTR 53-58: -2..+5 dB, kept as in 1.22)");
    }

    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
