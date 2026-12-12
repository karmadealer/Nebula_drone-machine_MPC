// Phase 14 Freeze + Tape harness (Nebula 1.13.0): does a frozen reverb tail fade at high Tape Drive?
// Compiles Nebula.cpp in (private members opened) so it can also read the reverb's loop lines.
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/freezetest.cpp
// Run:   freezetest.exe            (no DLL argument: the plugin is built in)
//
// Per program x Quality (Normal / High) x Tape Drive (0 / 100): Hold Mode Normal, Rev Mix 100
// (wet only), 3-note chord at velocity 127 for 6 s ("hot": 6 notes, Unison 7), Freeze on, notes
// off 0.5 s later, 25 s rendered. Reported: RMS 17..20 s after Freeze vs 2..5 s (15 s apart, dB),
// the same for 22..25 s, the DC share of the reverb loop at 20 s (|mean| / rms over all 8 lines)
// and the fade caused by the tape = fade(Drive 100) - fade(Drive 0).
// Checks (RESULT): every run finite / unclipped; the tape-caused fade over 15 s is < 1 dB
// (Phase 14 threshold: below it the fix is not applied).
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
#define private public
#define protected public
#include "Nebula.cpp"
#undef private
#undef protected

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{ return op == audioMasterVersion ? 2400 : 0; }

static const int B = 128, SR = 44100;
static int fails = 0;

struct Inst
{
    AEffect* e;
    Inst()
    {
        e = VSTPluginMain(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)SR);
        e->dispatcher(e, effSetBlockSize, 0, B, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    Nebula* plug() { return static_cast<Nebula*>(static_cast<mpc::Plugin*>(e->object)); }
    void midi(unsigned char s, unsigned char d1, unsigned char d2)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)s; m.midiData[1] = (char)d1; m.midiData[2] = (char)d2;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    void render(int frames, std::vector<float>& L, std::vector<float>& R)
    {
        float l[B], r[B]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        for (int done = 0; done < frames; done += B)
        {
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            e->processReplacing(e, in, out, B);
            L.insert(L.end(), l, l + B); R.insert(R.end(), r, r + B);
        }
    }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
};

static int findParam(Inst& in, const char* name)
{
    for (int i = 0; i < in.e->numParams; ++i)
    {
        char buf[256] = {};
        in.e->dispatcher(in.e, effGetParamName, i, 0, buf, 0);
        if (!std::strcmp(buf, name)) return i;
    }
    printf("parameter %s not found\n", name); ++fails;
    return 0;
}

static double rms2(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{ double s = 0; for (size_t i = a; i < b; ++i) s += (double)L[i] * L[i] + (double)R[i] * R[i]; return std::sqrt(s / (2.0 * (double)(b - a))); }
static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

struct Res { double fade15, fade20, dcShare, peak; bool ok; };

static Res run(int p, int quality, bool drive100, bool forceLush, bool hot, int& iDrive)
{
    Inst in;
    const int iQ = findParam(in, "Quality"), iMix = findParam(in, "Rev Mix"), iFr = findParam(in, "Freeze");
    const int iHM = findParam(in, "Hold Mode"), iRM = findParam(in, "Rev Mode");
    iDrive = findParam(in, "Tape Drive");
    in.prog(p);
    in.set(iQ, quality / 2.0f);
    in.set(iMix, 1.0f);
    in.set(iHM, 0.0f);                                   // Normal: pads up = release
    in.set(iDrive, drive100 ? 1.0f : 0.0f);
    if (forceLush) in.set(iRM, 0.5f);   // Lush (1.66: Classic / Lush / Vast)
    static const unsigned char notes[6] = {48, 55, 64, 36, 43, 71};
    const int nn = hot ? 6 : 3;
    if (hot) { const int iU = findParam(in, "Unison"); in.set(iU, 1.0f); }
    std::vector<float> L, R; L.reserve(SR * 32); R.reserve(SR * 32);
    for (int k = 0; k < nn; ++k) in.midi(0x90, notes[k], 127);
    in.render(6 * SR, L, R);
    const size_t f0 = L.size();
    in.set(iFr, 1.0f);
    in.render(SR / 2, L, R);
    for (int k = 0; k < nn; ++k) in.midi(0x80, notes[k], 0);
    in.render(SR * 20 - SR / 2, L, R);
    // loop DC at 20 s after Freeze
    double sum = 0, sq = 0; size_t cnt = 0;
    auto& rv = in.plug()->effects_.reverb_;
    for (int k = 0; k < 8; ++k)
        for (float x : rv.line_[k].buffer_) { sum += x; sq += (double)x * x; ++cnt; }
    const double dcShare = std::fabs(sum / cnt) / std::max(1e-12, std::sqrt(sq / cnt));
    in.render(SR * 5, L, R);
    Res r{};
    float pk = 0; bool fin = true;
    for (size_t i = 0; i < L.size(); ++i)
    {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) fin = false;
        pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
    }
    const double e = rms2(L, R, f0 + 2 * SR, f0 + 5 * SR);
    r.fade15 = db(rms2(L, R, f0 + 17 * SR, f0 + 20 * SR)) - db(e);
    r.fade20 = db(rms2(L, R, f0 + 22 * SR, f0 + 25 * SR)) - db(e);
    r.dcShare = dcShare; r.peak = pk; r.ok = fin && pk < 1.0f;
    return r;
}

int main()
{
    struct Case { int p; bool lush, hot; const char* name; };
    const Case cases[] = {
        {0, false, false, "Init (Classic)"}, {0, true, false, "Init + Lush"}, {0, true, true, "Init + Lush hot"},
        {2, false, false, "Faded Memory"}, {16, false, false, "FRZ Frozen Moon"},
        {17, false, false, "FRZ Ice Cathedral"}, {28, false, false, "COS Lush Horizon"},
        {31, false, false, "ABY Sunken Choir"}, {32, false, false, "FRZ Glacier Hymn"},
        {34, false, false, "STR Lush Starfield"},
    };
    printf("Freeze 25 s, Rev Mix 100, chord vel 127. fade = RMS(17-20 s) - RMS(2-5 s) after Freeze [dB];\n"
           "f20 = RMS(22-25 s) - RMS(2-5 s); DC = |mean| / rms of the reverb loop at 20 s;\n"
           "tape = fade(Drive 100) - fade(Drive 0).\n\n");
    printf("%-20s %-7s %5s | %7s %7s %6s %5s | %6s\n", "program", "Quality", "Drive", "fade", "f20", "DC", "peak", "tape");
    double worstTape[3] = {0, 0, 0};
    for (const Case& c : cases)
        for (int q : {1, 2})
        {
            double f0 = 0;
            for (bool d : {false, true})
            {
                int iDrive = 0;
                const Res r = run(c.p, q, d, c.lush, c.hot, iDrive);
                if (!r.ok) { printf("FAIL  %s: not finite / clipped\n", c.name); ++fails; }
                printf("%-20s %-7s %5s | %+7.2f %+7.2f %6.3f %5.2f |", c.name, q == 1 ? "Normal" : "High",
                       d ? "100" : "0", r.fade15, r.fade20, r.dcShare, r.peak);
                if (!d) { f0 = r.fade15; printf("\n"); }
                else
                {
                    const double t = r.fade15 - f0;
                    printf(" %+6.2f\n", t);
                    worstTape[q] = std::min(worstTape[q], t);
                }
            }
        }
    printf("\nworst tape-caused fade over 15 s: Normal %+.2f dB, High %+.2f dB\n", worstTape[1], worstTape[2]);
    for (int q : {1, 2})
        if (worstTape[q] < -1.0) { printf("FAIL  %s: tape-caused fade > 1 dB over 15 s\n", q == 1 ? "Normal" : "High"); ++fails; }
    printf("RESULT %s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
