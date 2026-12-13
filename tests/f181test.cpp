// 1.81 harness: DUO's Chord Bars "Taps" (Auto's progression moved on by NEW CHORD / Chord Pad, no new parameter), NEW CHORD
// restored by a project load (schema 57), and the ORB family (programs 201-208: Endless, Satellite and the Tide over
// the other families' sounds). The plugin is compiled in (it looks inside DUO), so it needs no DLL.
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: f181test [cpu] [wav <folder>]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/f181test.cpp -o <tmp>/f181test.exe
//
// (1) layout: 446 parameters as in 1.80; Chord Bars: 1, 2, 4, 8 Bars, Taps (appended), default 2 Bars, not a program
//     value; 209 programs, the eight ORB programs at 201-208 in their order, the first 201 by their 1.80 names;
// (2) AutoWalk with 1-8 Bars and no step gives exactly the chords of the 1.80 walk (a copy of it below) over
//     100000 random ticks (playing / stopped, locates, taps, silences, progression and bar changes);
// (3) Taps: the chords stand still (stopped and playing); NEW CHORD is a step (it never stays on, its text says
//     "Next chord"), so is a tap of Chord Pad (its note never plays); the progression wraps; a step wakes a silent BED;
// (4) Bars (and Taps outside Auto): NEW CHORD still waits for a chord, as before;
// (5) projects: Chord Bars Taps is saved; NEW CHORD waiting for a chord comes back (DUO on) and the next chord played
//     is the BED's; a project of schema 56 (1.80) opens with NEW CHORD off; DUO off: NEW CHORD off;
// (6) ORB: each program plays what it promises (Endless or Satellite on, a Tide route in a mod slot, the stage the
//     Tide moves), 20 s chord with the transport running: finite, no subnormal, peak < 0.9, levels within 3 dB of their
//     median; Endless / Satellite at 0 change the sound (> -20 dB); the Tide route at 0 too (> -30 dB); blocks 128 / 37 within
//     -60 dB (Tidal Fall -30 dB: the Black Hole follows a moving horizon once per block, as with the NOR sinking pads);
// "cpu": each ORB program against DST Colony Brass (the same chord, 10 s, best of 5 interleaved rounds): at most x1.3.
// "wav <folder>": one render per ORB program (a chord 24 s, then 8 s of release) at its real level, 16-bit stereo.
#include <chrono>
#include <thread>

#define private public
#define protected public
#include "../src/Nebula.cpp"
#undef private
#undef protected
#include "nebharness.h"

// ---- the 1.80 walk, as it was (NebulaDuoLead.h at 1.80.0) ----------------------------------------------------------
class AutoWalk180
{
public:
    struct In { int prog, bars; bool playing; double bar, dBar; };
    int tick(const In& in, int sounding, bool tap, bool fresh)
    {
        const bool start = in.playing && !was_;
        was_ = in.playing;
        if (fresh) { prog_ = in.prog; bars_ = in.bars; pos_ = find(in.prog, sounding); step_ = until_ = -1; }
        else if (in.prog != prog_) { prog_ = in.prog; pos_ = 0.0; step_ = until_ = -1; }
        if (in.bars != bars_) { bars_ = in.bars; step_ = until_ = -1; }
        if (start) step_ = until_ = -1;
        if (in.playing) pos_ = std::max(0.0, in.bar / (double)bars_);
        else if (sounding != 0 && !fresh) pos_ += in.dBar / (double)bars_;
        if (sounding == 0 && !start) return 0;
        int64_t step = (int64_t)std::floor(pos_);
        if (tap && !start)
        {
            if (!in.playing) pos_ = (double)step;
            from_ = step_ = step;
            until_ = step + (in.playing && pos_ - (double)step > 0.75 ? 2 : 1);
            return sounding;
        }
        if (step == step_) return sounding;
        step_ = step;
        if (until_ >= 0 && step >= from_ && step < until_) return sounding;
        until_ = -1;
        return nebduo::chordAt(prog_, step);
    }
    bool strong() const { return step_ % 4 == 0; }
private:
    static double find(int prog, int chord)
    {
        for (int s = 0; s < nebduo::kMaxSteps; ++s) if (nebduo::chordAt(prog, s) == chord) return (double)s;
        return 0.0;
    }
    double pos_ = 0.0;
    int64_t step_ = -1, from_ = 0, until_ = -1;
    int prog_ = 0, bars_ = 1;
    bool was_ = false;
};

static int iDuo, iBy, iChord, iNew, iPad, iWalk, iBars, iRel, iEdit, iScale, iScene, iStore;
static Nebula& N(Inst& a) { return *static_cast<Nebula*>((mpc::Plugin*)a.e->object); }
static void waitBed(Inst& a)
{
    for (int k = 0; k < 5000 && N(a).bedSt_.load() == 1; ++k) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}
static void sec(Inst& a, double s) { a.run((int)(s * SR)); }
static int chordNow(Inst& a) { return (int)std::lround(a.get(iChord) * 8.0f); }
static void by(Inst& a, int m) { a.set(iBy, chN(m + 1, 4)); }   // -1 As Played, 0 Left Hand, 1 Pads, 2 Auto
static void taps(Inst& a) { a.set(iBars, chN(4, 5)); }   // Chord Bars: 1, 2, 4, 8 Bars, Taps
static void key(Inst& a, int n, int v = 100) { a.midi(0x90, (unsigned char)n, (unsigned char)v); }
static void up(Inst& a, int n) { a.midi(0x80, (unsigned char)n, 0); }
static int soloNotes(Inst& a) { int c = 0; for (auto& v : N(a).soloE().vox_) c += v.env.isActive() && v.gate; return c; }
static void walk(Inst& a, const char* nm, int bars)
{
    for (int p = 0; p < nebduo::kNumProgressions; ++p) if (!std::strcmp(nebduo::kProgressions[p].name, nm)) a.set(iWalk, chN(p, nebduo::kNumProgressions));
    a.set(iBars, chN(bars, 5));
}
static void duoOn(Inst& a) { a.set(iDuo, 1.0f); a.run(B); waitBed(a); a.run(B); }
static std::string held(Nebula& n)
{
    std::vector<int> v;
    for (const auto& x : n.vox_) if (x.env.isActive() && (x.held || x.gate)) v.push_back(x.note);
    std::sort(v.begin(), v.end());
    std::string s; for (int k : v) s += std::to_string(k) + " ";
    return s;
}
// The chords of a stretch of time, looked at every 20 ms.
static std::string line(Inst& a, double s)
{
    std::string o; int last = -1;
    for (double t = 0; t < s; t += 0.02) { sec(a, 0.02); if (chordNow(a) != last) { last = chordNow(a); o += (char)('0' + last); } }
    return o;
}
static double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }
static double rmsOf(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = a; i < b && i < L.size(); ++i) { s += (double)L[i] * L[i] + (double)R[i] * R[i]; ++n; }
    return n ? std::sqrt(s / (2.0 * (double)n)) : 0.0;
}
static double diffDb(const std::vector<float>& a, const std::vector<float>& b)
{
    double e = 0.0, r = 0.0;
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) { const double d = (double)a[i] - b[i]; e += d * d; r += (double)b[i] * b[i]; }
    return 10.0 * std::log10((e + 1e-30) / (r + 1e-30));
}
static bool subnormalFree(const std::vector<float>& a)
{
    for (float x : a) if (x != 0.0f && std::fabs(x) < 1.17549435e-38f) return false;
    return true;
}
static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { printf("      cannot write %s\n", path.c_str()); return; }
    const uint32_t n = (uint32_t)L.size(), sr = (uint32_t)SR, bytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32(sr); u32(sr * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f); u32(bytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        const int16_t l = (int16_t)std::lround(std::max(-1.0f, std::min(1.0f, L[i])) * 32767.0f);
        const int16_t r = (int16_t)std::lround(std::max(-1.0f, std::min(1.0f, R[i])) * 32767.0f);
        std::fwrite(&l, 2, 1, f); std::fwrite(&r, 2, 1, f);
    }
    std::fclose(f);
}

// The ORB programs: name, what leads (1 Endless, 2 Satellite), the parameter the Tide moves (its name in the list).
struct Orb { const char* name; int lead; const char* tideDest; };
static const Orb kOrb[] = {
    {"ORB Brass Horizon", 1, "Cutoff"}, {"ORB Lighthouse Tide", 2, "Wtr Lvl"}, {"ORB Falling Choir", 1, "Vowel"},
    {"ORB Static Moon", 2, "Cos Tone"}, {"ORB Endless Strings", 1, "Str Brt"}, {"ORB Deep Orbit", 2, "Rev Send"},
    {"ORB Tidal Fall", 1, "Horizon"}, {"ORB Dust Comet", 2, "Grn Dens"},
};
static const int kNOrb = 8;
static int orbProg(int k) { return 201 + k; }

// The mod slot whose source is Tide (-1 = none).
static int tideSlot(Inst& a)
{
    for (int s = 0; s < 8; ++s)
        if (a.textNow(P(("Mod" + std::to_string(s + 1) + " Src").c_str())) == "Tide") return s;
    return -1;
}
static void playOrb(Inst& a, int k, double s, std::vector<float>& L, std::vector<float>& R, int bs = B)
{
    a.prog(orbProg(k)); a.playing = true; a.ppq = 0.0; a.run(B); a.chord(); a.render((int)(s * SR), L, R, bs);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    g_main = (MainFn)&VSTPluginMain;
    bool cpu = false;
    std::string wav;
    for (int k = 1; k < argc; ++k)
    {
        if (!std::strcmp(argv[k], "cpu")) cpu = true;
        else if (!std::strcmp(argv[k], "wav") && k + 1 < argc) wav = argv[++k];
    }
    iDuo = P("DUO"); iBy = P("Chords By"); iChord = P("BED Chord"); iNew = P("NEW CHORD"); iPad = P("Chord Pad");
    iWalk = P("Progression"); iBars = P("Chord Bars"); iRel = P("RELEASE"); iEdit = P("EDIT");
    iScale = P("Scale"); iScene = P("Scene"); iStore = P("STORE");
    const int S = (int)SR;

    if (!wav.empty())
    {
        for (int k = 0; k < kNOrb; ++k)
        {
            Inst a; std::vector<float> L, R;
            playOrb(a, k, 24.0, L, R); a.chordOff(); a.render(8 * S, L, R);
            std::string nm = kOrb[k].name + 4;
            for (char& c : nm) if (c == ' ') c = '_';
            char num[8]; std::snprintf(num, sizeof num, "%03d", orbProg(k));
            const std::string p = wav + "/" + num + "_" + nm + ".wav";
            writeWav(p, L, R);
            printf("      %s  peak %.1f dBFS\n", p.c_str(), db(std::max(peak(L), peak(R))));
        }
        return finish();
    }
    if (cpu)
    {
        int dst = -1;
        { Inst a; for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == "DST Colony Brass") { dst = p; break; } }
        struct Job { int prog; double best; };
        std::vector<Job> jobs = {{dst, 1e9}};
        for (int k = 0; k < kNOrb; ++k) jobs.push_back({orbProg(k), 1e9});
        for (int round = 0; round < 5; ++round)
            for (Job& j : jobs)
            {
                Inst a; a.prog(j.prog); a.playing = true; a.chord(); a.run(S);
                struct Arg { Inst* a; int n; } arg = {&a, 10 * S};
                const double t = secondsOf([](void* p) { Arg* q = (Arg*)p; q->a->run(q->n); }, &arg);
                j.best = std::min(j.best, t);
            }
        printf("      %-24s %8s %8s\n", "program", "x RT %", "vs DST");
        for (const Job& j : jobs)
        {
            Inst a;
            const double r = j.best / jobs[0].best;
            printf("      %-24s %8.2f %8.2f\n", a.progName(j.prog).c_str(), 100.0 * j.best / 10.0, r);
            if (j.prog != dst) CHECK(r <= 1.3, (a.progName(j.prog) + ": CPU at most x1.3 DST Colony Brass").c_str());
        }
        return finish();
    }

    // (1) layout.
    {
        Inst a;
        CHECK(a.e->numParams == 446 && P("PP Ratio") == 445, "446 parameters, as in 1.80");
        CHECK(a.textNow(iBars) == "2 Bars" && std::fabs(a.get(iBars) - chN(1, 5)) < 1e-6f, "Chord Bars: default 2 Bars");
        const char* const names[] = {"1 Bar", "2 Bars", "4 Bars", "8 Bars", "Taps"};
        bool ok5 = true; for (int k = 0; k < 5; ++k) { a.set(iBars, chN(k, 5)); a.run(B); ok5 = ok5 && a.textNow(iBars) == names[k]; }
        CHECK(ok5, "Chord Bars: 1, 2, 4, 8 Bars, Taps");
        CHECK(a.numPrograms() == 209, "209 programs (1.81: + 8 ORB)");
        bool ok = a.progName(200) == "NOR Night Engine" && a.progName(0) == "Start Here";
        for (int k = 0; k < kNOrb; ++k) ok = ok && a.progName(orbProg(k)) == kOrb[k].name;
        CHECK(ok, "the ORB programs at 201-208, after NOR");
        a.prog(201); a.run(B); taps(a); a.prog(5); a.run(B);
        CHECK(a.get(iBars) == chN(4, 5), "a program change leaves Chord Bars alone");
    }

    // (2) the 1.80 walk, bit for bit, with Bars.
    {
        uint32_t r = 12345u;
        auto rnd = [&]() { r = r * 1664525u + 1013904223u; return r >> 8; };
        nebduo::AutoWalk w; AutoWalk180 o;
        int bad = 0, sounding = 1, so = 1, prog = 1, bars = 1;
        bool playing = false; double bar = 0.0;
        for (int t = 0; t < 100000; ++t)
        {
            const uint32_t x = rnd() % 1000;
            if (x < 3) prog = (int)(rnd() % nebduo::kNumProgressions);
            else if (x < 6) bars = nebduo::kBarsOf[rnd() % 4];
            else if (x < 10) playing = !playing;
            else if (x < 13) bar = (double)(rnd() % 64) * 0.5;
            const bool tap = x >= 990, fresh = x >= 13 && x < 15;
            if (x >= 15 && x < 18) { sounding = so = 0; }
            if (tap) sounding = so = 1 + (int)(rnd() % 8);
            if (playing) bar += 0.0145;
            const nebduo::AutoWalk::In in{prog, bars, playing, bar, 0.0145};
            const AutoWalk180::In io{prog, bars, playing, bar, 0.0145};
            const int c = w.tick(in, sounding, tap, fresh), d = o.tick(io, so, tap, fresh);
            bad += c != d || w.strong() != o.strong();
            sounding = c; so = d;
        }
        CHECK(bad == 0, "1-8 Bars: the 1.80 walk, chord for chord (100000 random ticks)");
    }

    // (3) Taps.
    {
        Inst a; a.set(iScale, chN(1, 6)); by(a, 2); walk(a, "Slow Eclipse", 0); taps(a); duoOn(a);   // 1 6 4 5
        CHECK(line(a, 6.0) == "1", "Taps, stopped: the chord stands still");
        CHECK(a.textNow(iNew) == "Next chord", ("NEW CHORD's text: " + a.textNow(iNew)).c_str());
        a.set(iNew, 1.0f); a.run(B); a.run(B);
        CHECK(chordNow(a) == 6 && a.get(iNew) == 0.0f, "NEW CHORD: the next chord (6), and it does not stay on");
        CHECK(line(a, 4.0) == "6", "and it stays");
        a.set(iPad, 65.0f / 128.0f); a.run(B);
        key(a, 64); a.run(B); a.run(B); up(a, 64); a.run(B);
        CHECK(chordNow(a) == 4 && soloNotes(a) == 0 && a.get(iNew) == 0.0f, "a tap of Chord Pad: the next one (4), its note silent");
        a.set(iNew, 1.0f); a.run(2 * B); a.set(iNew, 1.0f); a.run(2 * B);
        CHECK(chordNow(a) == 1, "5, then round to 1");
        a.playing = true; a.ppq = 8.0; a.run(2 * B);
        CHECK(line(a, 8.0) == "1", "playing: the song does not move it");
        a.set(iNew, 1.0f); a.run(2 * B); CHECK(chordNow(a) == 6, "a step while the song plays");
        a.set(iChord, chN(3, 9)); a.run(2 * B); CHECK(line(a, 3.0) == "3", "a tapped chord stays until the next step");
        a.set(iNew, 1.0f); a.run(2 * B); CHECK(chordNow(a) == 4, "then the progression goes on");
        a.playing = false; a.run(B);
        a.set(iEdit, 1.0f); sec(a, 0.1); a.set(iRel, a.get(iRel) > 0.5f ? 0.0f : 1.0f); sec(a, 5); a.set(iEdit, 0.0f); a.run(B);
        CHECK(chordNow(a) == 0, "RELEASE: silent");
        a.set(iNew, 1.0f); a.run(2 * B); sec(a, 0.5);
        int roles = 0; for (int r : N(a).bedE().role_) roles += r >= 0;
        CHECK(chordNow(a) == 5 && roles >= 3, "a step wakes it with the next chord (5)");
    }

    // (4) Bars: NEW CHORD as before.
    {
        Inst a; a.set(iScale, chN(1, 6)); by(a, 2); walk(a, "Slow Eclipse", 0); duoOn(a);
        CHECK(a.textNow(iNew) == "Tap + play", "Bars: NEW CHORD as before");
        a.set(iNew, 1.0f); a.run(2 * B);
        CHECK(a.get(iNew) == 1.0f && a.textNow(iNew) == "Play a chord", "Bars: NEW CHORD waits for a chord");
        key(a, 50); key(a, 57); sec(a, 0.1); up(a, 50); up(a, 57); sec(a, 0.1);
        CHECK(held(N(a).bedE()) == "50 57 " && a.get(iBy) == 0.0f, "and the chord played is the BED's (As Played)");
        Inst c; c.set(iScale, chN(1, 6)); by(c, 1); taps(c); duoOn(c);
        CHECK(c.textNow(iNew) == "Tap + play", "Taps outside Auto: NEW CHORD as before");
    }

    // (5) projects.
    {
        Inst a; a.set(iScale, chN(1, 6)); by(a, 2); taps(a); duoOn(a); by(a, -1); sec(a, 0.2);
        a.set(iNew, 1.0f); a.run(2 * B);
        CHECK(a.get(iNew) == 1.0f, "NEW CHORD waits (As Played)");
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B); waitBed(b); sec(b, 0.3);
        CHECK(b.get(iNew) == 1.0f && b.get(iDuo) == 1.0f && b.get(iBars) == chN(4, 5), "loaded: DUO on, NEW CHORD still waiting, Chord Bars Taps");
        CHECK(b.textNow(iNew) == "Play a chord", "its text says so");
        key(b, 53); key(b, 60); sec(b, 0.1); up(b, 53); up(b, 60); sec(b, 0.1);
        CHECK(held(N(b).bedE()) == "53 60 " && b.get(iNew) == 0.0f && soloNotes(b) == 0, ("the next chord is the BED's: " + held(N(b).bedE())).c_str());
        // the same project, marked as saved by 1.80 (schema 56)
        std::vector<size_t> at;   // both engines' extra state (the BED's is nested in DUO's block)
        for (size_t k = 0; k + 8 <= c.size(); ++k) if (!std::memcmp(c.data() + k, "NEBX", 4)) at.push_back(k);
        CHECK(!at.empty() && StateCodec::get32(c.data() + at[0] + 4) == 57, "the project is schema 57");
        std::vector<uint8_t> w; StateCodec::put32(w, 56);
        auto c56 = c; for (size_t k : at) std::memcpy(c56.data() + k + 4, w.data(), 4);
        Inst d; d.load(c56); d.run(B); waitBed(d); sec(d, 0.3);
        printf("      schema 56: NEW CHORD %.2f DUO %.2f\n", d.get(iNew), d.get(iDuo));
        CHECK(d.get(iNew) == 0.0f && d.get(iDuo) == 1.0f, "a 1.80 project (schema 56): NEW CHORD off, as it opened before");
        a.set(iDuo, 0.0f); sec(a, 2.0); a.set(iNew, 1.0f); a.run(B); auto off = a.chunk();
        Inst e; e.load(off); e.run(B); CHECK(e.get(iNew) == 0.0f && e.get(iDuo) == 0.0f, "DUO off: NEW CHORD off");
    }

    // (6) ORB.
    {
        std::vector<double> lev;
        for (int k = 0; k < kNOrb; ++k)
        {
            const Orb& o = kOrb[k];
            Inst a; a.prog(orbProg(k)); a.run(B);
            const int ts = tideSlot(a);
            const bool lead = o.lead == 1 ? a.get(P("Endless")) > 0.0f : a.get(P("Satellite")) > 0.0f;
            const std::string dst = ts >= 0 ? a.textNow(P(("Mod" + std::to_string(ts + 1) + " Dest").c_str())) : "";
            CHECK(lead && ts >= 0 && dst == o.tideDest, (std::string(o.name) + ": " + (o.lead == 1 ? "Endless" : "Satellite") + " on, Tide -> " + dst).c_str());
            std::vector<float> L, R;
            playOrb(a, k, 20.0, L, R);
            const double pk = std::max(peak(L), peak(R));
            CHECK(finite(L) && finite(R) && subnormalFree(L) && subnormalFree(R) && pk < 0.9,
                  (std::string(o.name) + ": 20 s finite, peak " + std::to_string(db(pk)).substr(0, 5) + " dBFS").c_str());
            lev.push_back(db(rmsOf(L, R, 8 * (size_t)S, L.size())));
            // the lead at 0
            Inst b; b.prog(orbProg(k)); b.set(P(o.lead == 1 ? "Endless" : "Satellite"), 0.0f);
            std::vector<float> L2, R2; b.playing = true; b.ppq = 0.0; b.run(B); b.chord(); b.render(20 * S, L2, R2);
            const double dl = diffDb(L2, L);
            CHECK(dl > -20.0, (std::string(o.name) + ": without its lead the sound differs (" + std::to_string(dl).substr(0, 5) + " dB)").c_str());
            Inst t; t.prog(orbProg(k)); t.set(P(("Mod" + std::to_string(ts + 1) + " Depth").c_str()), 0.5f);
            std::vector<float> L3, R3; t.playing = true; t.ppq = 0.0; t.run(B); t.chord(); t.render(20 * S, L3, R3);
            const double dt = diffDb(L3, L);
            CHECK(dt > -30.0, (std::string(o.name) + ": the Tide route at 0 differs (" + std::to_string(dt).substr(0, 5) + " dB)").c_str());
            Inst q; std::vector<float> L4, R4; playOrb(q, k, 3.0, L4, R4, 37);
            Inst r; std::vector<float> L5, R5; playOrb(r, k, 3.0, L5, R5, 128);
            // The Black Hole follows its horizon once per block (BHL Slow Fall: -69 dB between blocks 37 and 128 with
            // a still horizon; the Tide moves it, as Follow does on the NOR sinking pads): there -30 dB.
            const double lim = std::string(o.tideDest) == "Horizon" ? -30.0 : -60.0;
            const double db37 = diffDb(L4, L5);
            CHECK(db37 < lim, (std::string(o.name) + ": blocks 37 and 128 within " + std::to_string((int)lim) + " dB (" + std::to_string(db37).substr(0, 6) + " dB)").c_str());
        }
        std::vector<double> s = lev; std::sort(s.begin(), s.end());
        const double med = s[s.size() / 2];
        bool ok = true; std::string t;
        for (size_t k = 0; k < lev.size(); ++k) { ok = ok && std::fabs(lev[k] - med) <= 3.0; t += std::to_string(lev[k]).substr(0, 5) + " "; }
        CHECK(ok, ("ORB levels within 3 dB of their median (dB RMS 8-20 s): " + t).c_str());
    }
    return finish();
}
