// 1.74 harness: DUO (NebulaDuo.h), the two engines and the BED's chords. The plugin is compiled in (it looks inside the
// BED and counts allocations), so it needs no DLL:
//
//   zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/duotest.cpp -o duotest.exe
//   duotest [cpu] [<1.76 dll> <1.74 dll> ...]   cpu = also time DUO on / off with heavy programs (this computer, one
//                                             core); the DLLs: projects saved by them open, the chords sound the same
//
// (1) off = nothing made; (2) starting, chords from keys, pads and the screen, latch; (3) voicing: every chord of every
// scale in the key, near moves, no clicks; (4) Pedal, Drama, Make Room, level; (5) what stops the BED and what does
// not; (6) SOLO untouched by the chord hand; no stuck notes; (7) one key for both, program changes; (8) SOUNDS page;
// (9) save / restore; (10) block size; (11) no allocation while playing; (12) every program as a BED: finite, level.
// 1.75: Auto (own clock, song, locate, loop, tempo, stop, taps), pairs.
// 1.77 (bedTests): SET AS BED goes on sample by sample, EDIT and every parameter, NEW CHORD, save / restore, threads.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

static thread_local bool t_rt = false;
static std::atomic<int> g_rtAlloc{0};
static std::atomic<long long> g_bytes{0};
void* operator new(size_t n)
{
    if (t_rt) ++g_rtAlloc;
    size_t* p = (size_t*)std::malloc(n + 16);
    if (!p) throw std::bad_alloc();
    p[0] = n; g_bytes += (long long)n;
    return (char*)p + 16;
}
void operator delete(void* p) noexcept { if (!p) return; if (t_rt) ++g_rtAlloc; size_t* q = (size_t*)((char*)p - 16); g_bytes -= (long long)q[0]; std::free(q); }
void operator delete(void* p, size_t) noexcept { operator delete(p); }

#define private public
#define protected public
#include "../src/Nebula.cpp"
#undef private
#undef protected
#include "nebharness.h"

static int iDuo, iBy, iSplit, iChord, iPedal, iGlide, iDrama, iRoom, iVol, iOct, iProg, iEdit, iSet, iNew, iFrom, iView, iRoot, iScale, iRel, iHold, iMode, iWalk, iBars, iPair;
static Nebula& N(Inst& a) { return *static_cast<Nebula*>((mpc::Plugin*)a.e->object); }
static void waitBed(Inst& a)
{
    for (int k = 0; k < 5000 && N(a).bedSt_.load() == 1; ++k) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}
static void duoOn(Inst& a) { if (a.get(iBy) == 0.0f && N(a).bedSt_ == 0 && !N(a).bedHas_ && N(a).stash_.empty()) a.set(iBy, chN(1, 4)); a.set(iDuo, 1.0f); a.run(B); waitBed(a); a.run(B); }
static std::vector<int> notes(Inst& a)
{
    std::vector<int> v;
    for (int r : N(a).bedE().role_) v.push_back(r < 0 ? -1 : N(a).bedE().vox_[r].note);
    return v;
}
static std::string show(const std::vector<int>& v) { std::string s; for (int n : v) s += std::to_string(n) + " "; return s; }
static int chordNow(Inst& a) { return (int)std::lround(a.get(iChord) * 8.0f); }
static void chord(Inst& a, int c) { a.set(iChord, chN(c, 9)); }
static void key(Inst& a, int n, int v = 100) { a.midi(0x90, (unsigned char)n, (unsigned char)v); }
static void up(Inst& a, int n) { a.midi(0x80, (unsigned char)n, 0); }
static int soloNotes(Inst& a) { int c = 0; for (auto& v : N(a).soloE().vox_) c += v.env.isActive() && v.gate; return c; }
static int byName(Inst& a, const char* nm) { for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == nm) return p; return -1; }
static void bedProg(Inst& a, int p) { a.set(iProg, chN(p, a.numPrograms())); }
static void sec(Inst& a, double s) { a.run((int)(s * SR)); }
static void by(Inst& a, int m) { a.set(iBy, chN(m + 1, 4)); }   // 0 Left Hand, 1 Pads, 2 Auto, -1 As Played
static void edit(Inst& a, bool bed) { a.set(iEdit, bed ? 1.0f : 0.0f); }
static void walk(Inst& a, const char* nm, int bars)
{
    for (int p = 0; p < nebduo::kNumProgressions; ++p) if (!std::strcmp(nebduo::kProgressions[p].name, nm)) a.set(iWalk, chN(p, nebduo::kNumProgressions));
    a.set(iBars, chN(bars, 5));   // 1.81: 1, 2, 4, 8 Bars, Taps
}
static void pair(Inst& a, int p) { a.set(iPair, chN(p, nebduo::kNumPairs + 1)); }
// The chords of a stretch of time, looked at every 20 ms.
static std::string line(Inst& a, double s)
{
    std::string o; int last = -1;
    for (double t = 0; t < s; t += 0.02) { sec(a, 0.02); if (chordNow(a) != last) { last = chordNow(a); o += (char)('0' + last); } }
    return o;
}
#include "duobed.h"
static void waitDuo(Inst& a) { for (int k = 0; k < 5000; ++k) { a.run(B); if (a.textNow(iDuo) != "Loading") break; std::this_thread::sleep_for(std::chrono::milliseconds(1)); } a.run(B); }

int main(int argc, char** argv)
{
    g_main = (MainFn)&VSTPluginMain;
    iDuo = P("DUO"); iBy = P("Chords By"); iSplit = P("DUO Split"); iChord = P("BED Chord"); iPedal = P("Pedal"); iGlide = P("Chord Glide");
    iDrama = P("Drama"); iRoom = P("Make Room"); iVol = P("BED Volume"); iOct = P("BED Octave"); iProg = P("BED Sound"); iEdit = P("EDIT"); iSet = P("SET AS BED"); iNew = P("NEW CHORD"); iFrom = P("DUO Chords"); iView = P("DUO View");
    iRoot = P("Root"); iScale = P("Scale"); iRel = P("RELEASE"); iHold = P("HOLD"); iMode = P("Hold Mode");
    iWalk = P("Progression"); iBars = P("Chord Bars"); iPair = P("DUO Pair");

    {
        CHECK(iDuo == 421 && numParams() >= 436 && iPair == 435, "parameters 421-435");
        Inst a; a.chord(); sec(a, 0.5);
        CHECK(N(a).two_ == nullptr && N(a).bedSt_ == 0 && a.textNow(iDuo) == "Off", "DUO off: no second engine is made");
        const long long m0 = g_bytes;
        const auto t0 = std::chrono::steady_clock::now();
        a.set(iDuo, 1.0f); a.run(B);
        const std::string t = a.textNow(iDuo);
        waitBed(a);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        printf("      the BED is ready after %.0f ms, %.1f MB (no content files in this test)\n", ms, (double)(g_bytes - m0) / 1048576.0);
        a.run(B);
        CHECK(N(a).bedSt_ == 2 && a.textNow(iDuo) == "On" && (t == "Loading" || t == "On"), "DUO on: Loading, then On");
        CHECK(held(N(a).bedE()) == "36 43 52 60 " || held(N(a).bedE()) == "36 43 51 60 ", ("it starts with the first chord of the key: " + held(N(a).bedE())).c_str());
        by(a, 0); sec(a, 0.1); const auto v = notes(a);
        CHECK(v[0] >= 0 && v[1] >= 0 && v[2] >= 0 && v[3] >= 0 && v[4] < 0, ("Left Hand: chord 1 starts by itself: " + show(v)).c_str());
    }
    {   // keys
        Inst a; a.set(iScale, chN(1, 6)); duoOn(a);   // C minor
        key(a, 41); a.run(B);
        CHECK(chordNow(a) == 4 && soloNotes(a) == 0 && a.textNow(iChord) == "Fm", "left hand F = chord 4 (Fm), not played by the solo");
        up(a, 41); sec(a, 1.0);
        CHECK(chordNow(a) == 4 && notes(a)[1] >= 0, "the chord is latched");
        key(a, 37); up(a, 37); a.run(B); CHECK(chordNow(a) == 1, "a key outside the scale plays the chord below it");
        key(a, 59); up(a, 59); a.run(B); CHECK(chordNow(a) == 7, "B (no scale note) = Bb, chord 7");
        key(a, 60); a.run(B); CHECK(chordNow(a) == 7 && soloNotes(a) == 1, "from the split up the solo plays");
        a.set(iSplit, linN(72, 36, 84)); up(a, 60); a.run(B); CHECK(soloNotes(a) == 0, "split moved while a solo key is down: its release still arrives");
        key(a, 62); a.run(B); CHECK(chordNow(a) == 2 && soloNotes(a) == 0, "the new split counts");
        by(a, 1); key(a, 40); up(a, 40); a.run(B); CHECK(chordNow(a) == 5, "Pads: the fifth pad = chord 5");
        key(a, 43); up(a, 43); a.run(B); CHECK(chordNow(a) == 8 && a.textNow(iChord) == "C5", "the eighth pad = Open");
        key(a, 44); a.run(B); CHECK(chordNow(a) == 8 && soloNotes(a) == 1, "Pads: every other note is the solo's"); up(a, 44);
        a.set(P("Pad Notes"), chN(4, 6)); a.run(B);
        key(a, 46); up(a, 46); a.run(B); CHECK(chordNow(a) == 3, "with Pad Notes on, its set-list notes are the chords");
        a.set(iDuo, 0.0f); a.run(B); const int f0 = N(a).currentProgram();
        key(a, 45); up(a, 45); a.run(B); CHECK(N(a).currentProgram() != f0, "DUO off: those notes are the set list again");
        a.set(iDuo, 1.0f); by(a, 0); a.run(B); const int c0 = chordNow(a), f1 = N(a).currentProgram();
        key(a, 46); up(a, 46); a.run(B); CHECK(chordNow(a) == c0 && N(a).currentProgram() != f1, "Left Hand: Pad Notes keep the set list");
    }
    {   // every chord of every key and scale
        Inst a; a.set(iGlide, 0.0f); duoOn(a);
        int out = 0, jumps = 0, wide = 0, moves = 0; double sum = 0;
        for (int s = 0; s < 6; ++s)
            for (int r = 0; r < 12; ++r)
            {
                a.set(iScale, chN(s, 6)); a.set(iRoot, chN(r, 12)); a.run(B);
                std::vector<int> last;
                for (int c : {1, 4, 5, 1, 6, 3, 7, 2, 8, 5, 1})
                {
                    chord(a, c); a.run(B);
                    const auto v = notes(a);
                    const uint16_t m = Nebula::duoScale(s);
                    for (int k = 0; k < 4; ++k) out += v[k] < 30 || !((m >> ((v[k] - r + 120) % 12)) & 1);
                    out += (v[0] - r + 120) % 12 != 0;   // Pedal on
                    const int lo = std::min({v[1], v[2], v[3]}), hi = std::max({v[1], v[2], v[3]});
                    wide += lo < 49 || hi > 71 || v[0] > 47 || v[1] == v[2] || v[2] == v[3] || v[1] == v[3];
                    if (!last.empty()) for (int k = 1; k < 4; ++k) { const int d = std::abs(v[k] - last[k]); sum += d; ++moves; jumps += d > 7; }
                    last = v;
                }
            }
        printf("      a voice moves %.2f semitones on average\n", sum / moves);
        CHECK(out == 0 && wide == 0, "every chord of 12 keys x 6 scales: notes of the key, bass on the root, in range");
        CHECK(jumps == 0 && sum / moves < 2.5, "voices move to near notes");
        a.set(iPedal, 0.0f); a.set(iScale, chN(1, 6)); a.set(iRoot, 0.0f); chord(a, 4); a.run(B);
        CHECK(notes(a)[0] % 12 == 5, "Pedal off: the bass is the chord's root");
        a.set(iPedal, 1.0f); a.run(B); CHECK(notes(a)[0] % 12 == 0, "Pedal on again: it returns to the key's root at once");
        a.set(iRoot, chN(2, 12)); a.run(B); CHECK(notes(a)[0] % 12 == 2 && a.textNow(iChord) == "Gm", "a new Root moves the sounding chord");
        a.set(iDrama, 0.7f); sec(a, 2); CHECK(notes(a)[4] > 0 && notes(a)[5] < 0, "Drama 70 %: a colour note");
        a.set(iDrama, 1.0f); sec(a, 2); CHECK(notes(a)[5] > 0, "Drama 100 %: a high note too");
        a.set(iDrama, 0.2f); sec(a, 2); CHECK(notes(a)[4] < 0 && notes(a)[5] < 0, "Drama down: they leave");
    }
    {   // no clicks: the step between samples at a chord change against the same chord held (a plain sine-like sound)
        for (float gl : {0.0f, 0.65f})
        {
            Inst a; a.set(iGlide, gl); a.set(iRoom, 0.0f); duoOn(a); sec(a, 6);
            std::vector<float> L, R, L2, R2;
            a.render((int)(4 * SR), L, R);
            for (int c : {4, 5, 6, 2, 7, 3, 8, 1}) { chord(a, c); a.render((int)(0.5 * SR), L2, R2); }
            const float s0 = maxStep(L, 0, L.size()), s1 = maxStep(L2, 0, L2.size());
            printf("      largest step held %.4f, changing %.4f (peak %.3f)\n", s0, s1, peak(L2));
            CHECK(s1 < 2.0f * s0 + 0.004f, gl == 0.0f ? "chord changes do not click (glide 50 ms)" : "chord changes do not click (glide 1.6 s)");
        }
    }
    {   // what stops it
        Inst a; duoOn(a); sec(a, 1);
        a.playing = true; sec(a, 0.2); a.playing = false; sec(a, 0.2); CHECK(notes(a)[1] > 0, "transport stop: the chord stays");
        a.midi(0xB0, 123, 0); sec(a, 0.1); CHECK(notes(a)[1] > 0, "All Notes Off: the chord stays (latched)");
        a.midi(0xE0, 127, 127); a.midi(0xB0, 1, 127); a.midi(0xD0, 127, 0); sec(a, 0.2);
        CHECK(N(a).bedE().vox_.bend() == 0.0f && N(a).bedE().mod_.whlCur_ == 0.0f && N(a).bedE().mod_.prsCur_ == 0.0f, "bend, wheel and pressure are the solo's alone");
        a.set(iRel, 1.0f); sec(a, 0.1); CHECK(notes(a)[1] > 0, "RELEASE while editing the SOLO: the BED stays");
        edit(a, true); sec(a, 0.2); a.set(iRel, 1.0f); sec(a, 0.1); edit(a, false); sec(a, 0.1); CHECK(notes(a)[1] < 0 && chordNow(a) == 0, "RELEASE while editing the BED lets its chord go");
        chord(a, 5); sec(a, 1); CHECK(notes(a)[1] > 0, "and a chord starts it again");
        a.prog(7); sec(a, 0.1); CHECK(notes(a)[1] > 0 && chordNow(a) == 5, "a solo program change is no RELEASE");
        a.set(P("Fade Time"), 0.0f); a.set(P("FADE OUT"), 1.0f); sec(a, 5.5); CHECK(chordNow(a) == 0, "FADE OUT ends the chord with the rest");
        a.set(P("FADE OUT"), 0.0f); chord(a, 1); sec(a, 4);
        a.set(iDuo, 0.0f); sec(a, 0.5); CHECK(N(a).bedSt_ == 2, "DUO off: the BED fades"); sec(a, 1.2);
        CHECK(N(a).bedSt_ == 0 && N(a).two_ != nullptr, "then it rests (no CPU), ready for next time");
        a.run(B); duoOn(a); sec(a, 1); CHECK(notes(a)[1] > 0, "DUO on again: the same chord");
        std::vector<float> L, R; a.set(iDuo, 0.0f); sec(a, 0.1); a.set(iDuo, 1.0f); a.render((int)SR, L, R); CHECK(N(a).bedSt_ == 2 && notes(a)[1] > 0 && peak(L) > 0.01f, "off and on within the fade: it goes on");
        for (int k = 0; k < 200; ++k) { const int n = 36 + (k * 7) % 60; key(a, n); a.run(64); if (k % 3 == 0) by(a, (k / 3) % 3); if (k % 11 == 0) a.set(iDuo, (k / 11) & 1 ? 1.0f : 0.0f); up(a, n); a.run(64); }
        CHECK(soloNotes(a) == 0 && N(a).vox_.keysDown() == 0, "200 notes over changing modes: no stuck note");
    }
    {   // levels
        Inst a; a.set(iRoom, 0.0f); duoOn(a); sec(a, 8);
        std::vector<float> L, R; a.render((int)(3 * SR), L, R); const double e0 = eDb(L, R, 0, L.size());
        a.set(iVol, linN(-10, -40, 6)); sec(a, 1); L.clear(); R.clear(); a.render((int)(3 * SR), L, R);
        CHECK(std::fabs(eDb(L, R, 0, L.size()) - e0 + 6.0) < 1.5, "BED Volume -6 dB");
        a.set(iVol, linN(-4, -40, 6)); a.set(iRoom, 1.0f); key(a, 72, 127); sec(a, 6);
        printf("      BED alone %.1f dB; Make Room 100 %%: %.1f dB while the solo plays\n", e0, 20 * std::log10(N(a).duoG1_) + 4.0);
        CHECK(N(a).duoG1_ < 0.75f * 0.63f, "Make Room: the BED steps back"); up(a, 72); sec(a, 30);
        CHECK(N(a).duoG1_ > 0.9f * 0.63f, "and comes back");
        a.set(iHold, 1.0f); key(a, 72); sec(a, 4); up(a, 72); sec(a, 6); CHECK(N(a).duoG1_ > 0.9f * 0.63f, "a held drone does not push it back");
    }
    {   // one key
        Inst a; a.set(iScale, chN(1, 6)); a.set(iRoot, chN(2, 12)); duoOn(a);
        int bad = 0;
        for (int p = 0; p < a.numPrograms(); p += 5) { a.prog(p); a.run(B); bad += std::lround(a.get(iRoot) * 11) != 2 || std::lround(a.get(iScale) * 5) != 1; }
        a.set(P("Seamless"), 0.5f); a.prog(byName(a, "PRG Pop Drone")); sec(a, 1); bad += std::lround(a.get(iRoot) * 11) != 2;
        a.set(P("Sound Type"), chN(0, 8)); a.set(P("Sound"), chN(5, 37)); sec(a, 12); bad += std::lround(a.get(iRoot) * 11) != 2 || std::lround(a.get(iScale) * 5) != 1;
        CHECK(bad == 0, "solo program changes keep the key while DUO is on");
        CHECK(N(a).vc_.progPat == 0 && N(a).bedE().bkRoot_ == 2, "Chord Prog rests; the BED is in the solo's key");
        a.set(iDuo, 0.0f); sec(a, 2); a.set(P("Seamless"), 0.0f); a.run(B); a.prog(0); a.run(B); a.prog(byName(a, "PRG Pop Drone")); sec(a, 0.1);
        CHECK(N(a).vc_.progPat != 0, "DUO off: programs bring their own again");
    }
    {   // SOUNDS page: it works on the sound that is being edited
        Inst a; duoOn(a); const int p0 = N(a).currentProgram();
        const std::string own = a.textNow(P("Sound"));
        edit(a, true); sec(a, 0.2); CHECK(a.textNow(P("Sound")) == "Deep Space Drone" && std::lround(a.get(P("Sound Type")) * 7) == 1, "EDIT BED: SOUNDS shows the BED's sound");
        a.set(P("Sound"), chN(4, 37)); a.run(B); a.run(B);
        CHECK(a.textNow(iProg) == "Dark Matter" && N(a).currentProgram() == p0 && N(a).bedE().currentProgram() == byName(a, "ABY Dark Matter"), "a tap there changes the BED, not the solo");
        CHECK(N(a).bedE().live_.gliding() && notes(a)[1] > 0, "gliding, the chord goes on");
        edit(a, false); sec(a, 0.2); a.prog(5); a.run(B); CHECK(N(a).bedE().currentProgram() == byName(a, "ABY Dark Matter"), "a solo program change leaves the BED alone");
        CHECK(a.textNow(P("Sound")) != "Dark Matter" && a.textNow(P("Sound")) != own, "back to SOLO: the solo's sound");
        a.set(P("Quantize"), chN(1, 5)); a.playing = true; a.ppq = 1.0; a.run(B);
        bedProg(a, byName(a, "COS Event Horizon")); sec(a, 0.5); CHECK(N(a).bedE().currentProgram() == byName(a, "ABY Dark Matter"), "Quantize: the BED's sound waits");
        sec(a, 1.2); CHECK(N(a).bedE().currentProgram() == byName(a, "COS Event Horizon"), "for the bar line");
    }
    {   // save / restore
        Inst a; a.set(iScale, chN(2, 6)); a.set(iRoot, chN(9, 12)); a.set(iDrama, 0.9f); bedProg(a, byName(a, "ABY Dark Matter")); duoOn(a); sec(a, 1);
        for (int c : {4, 7, 3, 6}) { chord(a, c); sec(a, 0.3); }
        auto st = a.chunk(); const auto v = notes(a);
        Inst b; b.load(st); b.run(B);
        CHECK(N(b).bedSt_ == 2 && chordNow(b) == 6 && N(b).bedE().currentProgram() == byName(a, "ABY Dark Matter"), "a project opens with its BED, sound and chord");
        CHECK(notes(b) == v, ("the same inversion: " + show(v)).c_str());
        Inst c(nullptr); c.e->dispatcher(c.e, effMainsChanged, 0, 0, nullptr, 0); c.load(st); c.e->dispatcher(c.e, effSetSampleRate, 0, 0, nullptr, 48000.0f);
        c.e->dispatcher(c.e, effMainsChanged, 0, 1, nullptr, 0); c.run(B); CHECK(N(c).bedSt_ == 2 && N(c).bedE().sr_ == 48000.0f && notes(c)[1] == v[1], "loaded before the rate is set: ready too");
        Inst d; auto off = d.chunk(); b.load(off); sec(b, 2); CHECK(N(b).bedSt_ == 2 && b.get(iDuo) == 1.0f && notes(b)[1] > 0, "a preset without DUO changes the SOLO alone");
    }
    {   // 1.82.1: the BED of a project is the program it was, by name too
        auto bedP = [](Inst& x) { return N(x).bedE().currentProgram(); };
        auto shownP = [](Inst& x) { return (int)std::lround(x.get(iProg) * (x.numPrograms() - 1)); };
        const int pA = 28, pB = 39, pC = 45;
        for (int used = 0; used < 2; ++used)
        {   // saved while SET AS BED works (the first time ever / over another BED): the BED is the sound on its way down
            Inst a; if (used) { bedProg(a, pA); duoOn(a); sec(a, 0.5); by(a, -1); }
            a.set(iBy, 0.0f); a.prog(pB); a.run(B); a.set(iHold, 1.0f); key(a, 48); sec(a, 0.5); up(a, 48);
            a.set(iSet, 1.0f); for (int k = 0; k < 400 && N(a).setSt_ == 0; ++k) a.run(B);
            CHECK(N(a).setSt_ != 0 && shownP(a) != pB, "SET AS BED works, BED Sound is still the one before");
            auto st = a.chunk(); Inst b; b.load(st); b.run(B); waitBed(b); sec(b, 0.3);
            CHECK(bedP(b) == pB && shownP(b) == pB, ("saved meanwhile: the BED opens as itself: " + b.textNow(iProg)).c_str());
        }
        Inst a; bedProg(a, pA); duoOn(a); sec(a, 0.5);
        a.set(iDuo, 0.0f); sec(a, 3); CHECK(N(a).bedSt_ == 0, "DUO off, the BED rests");
        auto rest = a.chunk();
        bedProg(a, pC); a.run(B); auto st = a.chunk();
        {   // a BED Sound chosen while it rests, then saved
            Inst b; b.load(st); b.run(B); CHECK(shownP(b) == pC, "BED Sound chosen with DUO off: saved");
            duoOn(b); sec(b, 0.3); CHECK(bedP(b) == pC && shownP(b) == pC, "and DUO on plays it");
        }
        {   // ... or chosen after the project was opened, saved or not
            Inst b; b.load(rest); b.run(B); CHECK(!N(b).stash_.empty(), "the resting BED comes with the project");
            bedProg(b, pC); b.run(B); auto again = b.chunk();
            duoOn(b); sec(b, 0.3); CHECK(bedP(b) == pC && shownP(b) == pC, "chosen after opening: DUO on plays it");
            Inst c; c.load(again); c.run(B); duoOn(c); sec(c, 0.3); CHECK(bedP(c) == pC && shownP(c) == pC, "and so does the project saved then");
            Inst d; d.load(rest); d.run(B); duoOn(d); sec(d, 0.3); CHECK(bedP(d) == pA && shownP(d) == pA, "nothing chosen: the BED it was");
        }
        {   // waiting for the bar line
            Inst q; bedProg(q, pA); duoOn(q); q.set(P("Quantize"), chN(1, 5)); q.playing = true; q.ppq = 1.0; q.run(B); bedProg(q, pC); q.run(B);
            CHECK(bedP(q) == pA && shownP(q) == pC, "Quantize: the new BED Sound waits");
            auto w = q.chunk(); Inst b; b.load(w); b.run(B); waitBed(b); sec(b, 0.3);
            CHECK(bedP(b) == pA && shownP(b) == pA, "saved meanwhile: the BED that sounded, under its name");
        }
    }
    {   // 1.75 Auto
        Inst a; a.set(iScale, chN(1, 6)); by(a, 2); walk(a, "Slow Eclipse", 0); duoOn(a);   // 1 6 4 5, a bar each, 120 BPM
        const std::string own = line(a, 8.5);
        CHECK(own == "16451", ("Auto, stopped: its own clock, " + own).c_str());
        key(a, 41); a.run(B); CHECK(soloNotes(a) == 1 && chordNow(a) == 1, "Auto: every key is the solo's"); up(a, 41);
        a.ppq = 8.1; a.playing = true; a.run(B); a.run(B); CHECK(chordNow(a) == 4, "play in bar 3: the third chord");
        a.ppq = 13.0; a.run(B); a.run(B); CHECK(chordNow(a) == 5, "locate to bar 4: its chord at once");
        int bad = 0;
        for (int k = 0; k < 6; ++k) { a.ppq = 4.0 - 1.0e-4; a.run(2 * B); bad += chordNow(a) != 6; sec(a, 1.9); bad += chordNow(a) != 6; a.ppq = 8.0; sec(a, 1.9); bad += chordNow(a) != 4; }
        CHECK(bad == 0, "a loop over bars 2-3 (its start reported a hair early): the same chords every time");
        a.ppq = 0.0; a.run(2 * B); a.bpm = 60; const std::string slow = line(a, 9.0);
        CHECK(slow == "164" , ("tempo change: the chords keep to the bars, " + slow).c_str());
        a.bpm = 120; a.playing = false; a.run(B); const int at = chordNow(a); CHECK(at == 4 && line(a, 2.5) == "45", "stop: the walk goes on from there");
        a.ppq = 1.0; a.playing = true; a.run(2 * B); chord(a, 7); a.run(B);
        CHECK(chordNow(a) == 7 && line(a, 1.4) == "7" && line(a, 0.3) == "76", "a tapped chord stays to the next chord line");
        a.ppq = 7.5; a.run(2 * B); chord(a, 3); a.run(B); CHECK(line(a, 2.1) == "3" && line(a, 0.3) == "35", "tapped just before a line: over it, to the next one");
        edit(a, true); sec(a, 0.1); a.set(iRel, a.get(iRel) > 0.5f ? 0.0f : 1.0f); sec(a, 5); edit(a, false); CHECK(chordNow(a) == 0 && notes(a)[1] < 0, "RELEASE: silent, and it stays silent");
        a.playing = false; sec(a, 1); a.ppq = 0.0; a.playing = true; a.run(2 * B); CHECK(chordNow(a) == 1 && notes(a)[1] > 0, "the next Play brings the BED back");
        a.playing = false; a.run(B); chord(a, 3); a.run(B); const std::string t3 = line(a, 2.3); CHECK(t3 == "36", ("stopped: a tapped chord lasts a whole chord time, then " + t3).c_str());
        walk(a, "First Light", 0); a.run(2 * B); CHECK(chordNow(a) == 6, "another progression starts from its first chord");
        by(a, 0); a.run(B); CHECK(line(a, 3) == "6", "back to Left Hand: the chord stays");
        walk(a, "Wander", 0); by(a, 2); std::string w = line(a, 40); int kinds = 0; for (char c = '1'; c <= '7'; ++c) kinds += w.find(c) != std::string::npos;
        CHECK(kinds >= 5, ("Wander: " + w).c_str());
        a.set(P("Pad Notes"), chN(4, 6)); a.run(B); key(a, 45); up(a, 45); a.run(B); CHECK(chordNow(a) == 2, "with Pad Notes on, its chord notes tap a chord");
        std::vector<float> L, R, L2, R2; a.set(P("Pad Notes"), 0.0f); a.set(iRoom, 0.0f); by(a, 0); sec(a, 6); a.render((int)(4 * SR), L, R); by(a, 2); a.bpm = 480; walk(a, "Long Way Home", 0); a.render((int)(6 * SR), L2, R2);
        CHECK(maxStep(L2, 0, L2.size()) < 2.0f * maxStep(L, 0, L.size()) + 0.004f, "twelve chords in six seconds: no click");
    }
    {   // 1.75 pairs
        int bad = 0, dst = 0; std::string who;
        Inst a;
        for (int p = 1; p <= nebduo::kNumPairs; ++p)
        {
            const nebduo::Pair& q = nebduo::kPairs[p - 1];
            pair(a, p); a.run(3 * B); waitBed(a); sec(a, 0.3);
            const bool ok = N(a).bedSt_ == 2 && a.get(iDuo) == 1.0f && a.progName(N(a).currentProgram()) == q.solo && a.progName(N(a).bedE().currentProgram()) == q.bed
                && std::lround(a.get(iRoot) * 11) == q.root && std::lround(a.get(iScale) * 5) == q.scale && std::lround(a.get(iBy) * 3) == q.lead + 1 && notes(a)[1] > 0
                && chordNow(a) == (q.lead == 2 ? nebduo::chordAt(q.prog, 0) : 1) && a.textNow(iPair) == q.name;
            if (!ok) { ++bad; who += std::string(q.name) + " "; }
            if (!std::strncmp(q.solo, "DST", 3))
            {   // the program itself is untouched: only the key differs
                ++dst;
                for (int i = 0; i < Nebula::kNumParams; ++i) if (N(a).live_.progSet()[i] && i != Nebula::kRoot && i != Nebula::kScale && i != Nebula::kTuning && i != Nebula::kPlanet && N(a).getNormalised(i) != N(a).morph_.progNorm(N(a).currentProgram(), i)) { ++bad; who += "values "; break; }
                bad += N(a).getBool(Nebula::kCityOn) || N(a).getBool(Nebula::kWaterOn);
            }
        }
        CHECK(bad == 0 && dst >= 8, ("every pair loads both sounds, key, chords and starts " + who).c_str());
        a.set(iDrama, 0.1f); pair(a, nebduo::kNumPairs); a.run(B); CHECK(a.get(iDrama) > 0.5f, "the same pair tapped again: as it was");
        a.prog(3); a.run(2 * B); CHECK(a.get(iPair) == 0.0f && a.get(iDuo) == 1.0f, "another SOLO sound: no longer that pair");
        pair(a, 1); a.run(2 * B); bedProg(a, 9); a.run(2 * B); CHECK(a.get(iPair) == 0.0f, "another BED sound: likewise");
        a.set(P("Quantize"), chN(1, 5)); a.playing = true; a.ppq = 1.0; a.run(B); pair(a, 2); sec(a, 0.5);
        const bool waits = a.textNow(iPair) == "Next bar" && a.progName(N(a).currentProgram()) == nebduo::kPairs[0].solo; sec(a, 1.2);
        CHECK(waits && a.progName(N(a).currentProgram()) == nebduo::kPairs[1].solo && a.progName(N(a).bedE().currentProgram()) == nebduo::kPairs[1].bed, "Quantize: both sounds wait for the bar line");
        a.set(iDrama, 0.9f); auto st = a.chunk(); Inst b; b.load(st); sec(b, 0.1);
        CHECK(std::fabs(b.get(iDrama) - 0.9f) < 1e-4f && b.textNow(iPair) == nebduo::kPairs[1].name && std::lround(b.get(iBy) * 3) == 3 && b.get(iBars) == a.get(iBars) && b.get(iWalk) == a.get(iWalk) && N(b).bedSt_ == 2, "a project keeps the pair and what you changed on it");
    }
    bedTests();
    for (int k = 1; k < argc; ++k) if (std::strcmp(argv[k], "cpu") != 0) oldProjects(argv[k]);
    {   // block sizes
        std::vector<float> ref, rr;
        int bad = 0;
        for (int bs : {128, 32, 64, 512, 100, -1})
        {
            Inst a; a.set(iRoom, 0.5f); bedProg(a, byName(a, "ABY Dark Matter")); a.set(iDuo, 1.0f);
            auto st = a.chunk(); Inst b; b.load(st);
            std::vector<float> L, R;
            b.render((int)SR, L, R, bs); key(b, 41); key(b, 72); b.render((int)SR, L, R, bs); up(b, 41); up(b, 72); key(b, 43); b.render((int)SR * 2, L, R, bs);
            if (ref.empty()) { ref = L; rr = R; continue; }
            double e = 0, s = 0; for (size_t i = 0; i < L.size(); ++i) { e += (L[i] - ref[i]) * (L[i] - ref[i]); s += ref[i] * ref[i]; }
            const double db = 10 * std::log10(e / s + 1e-30); printf("      blocks of %d: difference %.0f dB\n", bs, db); bad += db > -60.0;
        }
        CHECK(bad == 0, "the same sound whatever the block size");
    }
    {   // no allocation
        Inst a; duoOn(a); a.run(B);
        float l[512], r[512]; float* o[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        g_rtAlloc = 0;
        for (int k = 0; k < 3000; ++k)
        {
            if (k % 100 == 0) key(a, 36 + (k / 100) % 24);
            if (k % 130 == 0) key(a, 60 + (k / 130) % 24);
            if (k % 500 == 0) bedProg(a, (k / 500) * 31);
            if (k % 900 == 0) a.set(iDrama, (float)((k / 900) % 2));
            if (k % 220 == 0) by(a, (k / 220) % 4 - 1);
            if (k % 310 == 5) a.set(iSet, 1.0f);
            if (k % 170 == 60) a.set(iNew, 1.0f);
            if (k % 90 == 45) edit(a, (k / 90) & 1);
            if (k % 700 == 350) pair(a, 1 + k / 700);
            if (k == 2900) a.set(iDuo, 0.0f);
            t_rt = true; a.e->processReplacing(a.e, in, o, 256); t_rt = false;
        }
        printf("      allocations on the audio thread: %d\n", g_rtAlloc.load());
        CHECK(g_rtAlloc == 0, "no allocation while playing");
    }
    {   // every program as a BED
        Inst a; a.set(iRoom, 0.0f); duoOn(a);
        double lo = 1e9, hi = -1e9, mean = 0; std::string ln, hn; bool fin = true; float pk = 0; int n = 0;
        FILE* f = std::fopen("duo_levels.txt", "w");
        for (int p = 0; p < a.numPrograms(); ++p)
        {
            chord(a, 0); a.set(iDuo, 0.0f); sec(a, 1.7); bedProg(a, p); chord(a, 1); duoOn(a); sec(a, 6);
            std::vector<float> L, R; a.render((int)(3 * SR), L, R);
            fin = fin && finite(L) && finite(R); pk = std::max(pk, peak(L));
            const double e = eDb(L, R, 0, L.size()); mean += e; ++n;
            if (f) std::fprintf(f, "%6.1f  %s\n", e, a.progName(p).c_str());
            if (e < lo) { lo = e; ln = a.progName(p); } if (e > hi) { hi = e; hn = a.progName(p); }
        }
        if (f) std::fclose(f);
        printf("      %d programs: mean %.1f dB, quietest %.1f (%s), loudest %.1f (%s), peak %.2f\n", n, mean / n, lo, ln.c_str(), hi, hn.c_str(), pk);
        CHECK(fin && pk <= 1.0f, "every program as a BED: finite, under full scale");
    }
    if (argc > 1 && !std::strcmp(argv[1], "cpu"))
    {
        for (const char* nm : {"COS Deep Space Drone", "DST Colony Brass", "MAC Storm Front"})
            for (int on = 0; on < 2; ++on)
            {
                Inst a; a.prog(byName(a, nm)); if (on) { bedProg(a, byName(a, nm)); a.set(iDrama, 1.0f); duoOn(a); }
                key(a, 60); key(a, 67); key(a, 72); key(a, 76); sec(a, 2);
                const double t = [&] { const auto t0 = std::chrono::steady_clock::now(); sec(a, 10); return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); }();
                printf("CPU   %-22s DUO %s: %.2f %% of one desktop core\n", nm, on ? "on " : "off", t * 10.0);
            }
    }
    return finish();
}
