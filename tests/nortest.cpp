// 1.78 harness: the NOR family (programs 191-200), the night scenes of an early-80s noir science-fiction score.
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: nortest <nebula.dll> [<1.77 nebula_ref.dll> | -] [cpu] [ear] [wav <folder>]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/nortest.cpp -o <tmp>/nortest.exe
//
// (1) list: 201 programs, the ten NOR programs right after SKY (191-200), in their order;
// (2) each plays what its family and its name promise: Press Dest 1 POWER, Macro 1-4 routes A Amp Atk / Rev Send /
//     POWER / Horizon, XY X -> Amp Atk and Y -> Horizon (Rev Send on the sinking pads) in the mod slots, Redshift -12 st, Sparks 0, Horizon 0 but
//     the sinking pads; the rain-and-city pads run WATER (scene Rain) and CITY; the sinking pads route Follow ->
//     Horizon -100 % over Horizon > 0; the struck sounds (chimes, bells, keys) have Amp Sustain 0 and Cross FM; the
//     sax plays no chord tones and bends with pressure (Press Dest 2 Pitch); the bass drones pulse (Pulse > 0) with
//     Mono Bass on;
// (3) 20 s chord with the transport running: finite, no subnormal sample, peak < 0.9; the sustained programs' level
//     within 3 dB of their median; after the release the tail falls >= 40 dB within 30 s;
// (4) the sinking pads, dry (the hall keeps the chord's own pitch ringing over the fall): while a chord or a single soft note sounds the pitch is where it is with Horizon 0
//     (shift 0 within 15 ct), and within 14 s of the release it falls >= 2 semitones (log-spectrum shift 60-500 Hz,
//     2 s windows every 1.5 s);
// (5) the struck sounds, dry, die away while the key is held (>= 15 dB between 0.2-1 s and 6-7 s) and Night Keys stops
//     within 1.5 s of the key going up (>= 30 dB);
// (6) the sax: full pressure raises the pitch by 15-40 ct (a vibrato by rocking the pad);
// (7) the bass drones pulse: the 50 ms RMS swings >= 4 dB with the MPC tempo;
// (8) every macro and the XY pad at 100 % change the sound (XY X plays Macro 1's routes: on the struck sounds the
//     Swell also sustains them, Amp Sus +50 %, Far Bells +40 %); Macro 4 Fall and XY Y lower the pitch (>= 2 st; the sinking pads' Y
//     is Rev Send; the pitch measured dry, the struck sounds while they ring);
// (9) with the reference: every program of the reference, found by name, renders bit for bit (2 s chord + 1 s
//     release).
// "ear": the table only (levels, bands, pitch shifts). "cpu": each NOR program against Start Here and DST Colony
// Brass (the same 3-note chord, 10 s, best of 5 interleaved rounds). "wav <folder>": one render per NOR program (a
// chord 14 s, then 8 s of release; the struck ones: chords and single notes) at its real level, 16-bit stereo.
#include "nebharness.h"

static double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }
static double rmsOf(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = a; i < b && i < L.size(); ++i) { s += (double)L[i] * L[i] + (double)R[i] * R[i]; ++n; }
    return n ? std::sqrt(s / (2.0 * (double)n)) : 0.0;
}
static bool same(const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}
static bool subnormalFree(const std::vector<float>& a)
{
    for (float x : a) if (x != 0.0f && std::fabs(x) < 1.17549435e-38f) return false;
    return true;
}
static double diffDb(const std::vector<float>& a, const std::vector<float>& b, size_t from)
{
    double e = 0.0, r = 0.0;
    for (size_t i = from; i < std::min(a.size(), b.size()); ++i) { const double d = (double)a[i] - b[i]; e += d * d; r += (double)a[i] * a[i]; }
    return 10.0 * std::log10((e + 1e-30) / (r + 1e-30));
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
        const float fade = std::min(1.0f, (float)(n - 1 - i) / (0.02f * (float)SR));
        const float l = std::max(-1.0f, std::min(1.0f, L[i] * fade)), r = std::max(-1.0f, std::min(1.0f, R[i] * fade));
        u16((uint16_t)(int16_t)std::lround(l * 32767.0f)); u16((uint16_t)(int16_t)std::lround(r * 32767.0f));
    }
    std::fclose(f);
}

// Log-frequency magnitude spectrum, 10 ct steps from 60 Hz to 500 Hz (Goertzel, Hann), over [from, from + n).
static std::vector<double> logSpec(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t n)
{
    std::vector<double> s;
    for (double c = 0.0;; c += 10.0)
    {
        const double f = 60.0 * std::pow(2.0, c / 1200.0);
        if (f > 500.0) break;
        s.push_back(std::pow(10.0, tone(L, R, from, n, f) / 20.0));
    }
    return s;
}
// The move of the energy centroid of b against a, in semitones (power weighted; for a fall of a whole octave, which
// shiftSt cannot tell from no shift at all).
static double centroidSt(const std::vector<double>& a, const std::vector<double>& b)
{
    auto cen = [](const std::vector<double>& v) {
        double m = 0.0, w = 0.0;
        for (size_t k = 0; k < v.size(); ++k) { m += (double)k * v[k] * v[k]; w += v[k] * v[k]; }
        return m / (w + 1e-300);
    };
    return (cen(b) - cen(a)) / 10.0;
}
// The shift (semitones, -11.5 .. +2) that best maps spectrum a onto spectrum b (b(f) ~ a(f * 2^(shift/12))). Not
// down to -12: a harmonic spectrum an octave down matches itself (the even partials), which would hide a real fall.
static double shiftSt(const std::vector<double>& a, const std::vector<double>& b)
{
    double best = -1.0, bestD = 0.0;
    for (int d = -115; d <= 20; ++d)
    {
        double c = 0.0, na = 0.0, nb = 0.0;
        for (int k = 0; k < (int)b.size(); ++k)
        {
            const int j = k - d;   // b at k matches a at k - d (d < 0: b is lower)
            if (j < 0 || j >= (int)a.size()) continue;
            c += a[(size_t)j] * b[(size_t)k]; na += a[(size_t)j] * a[(size_t)j]; nb += b[(size_t)k] * b[(size_t)k];
        }
        const double r = c / std::sqrt(na * nb + 1e-300);
        if (r > best) { best = r; bestD = d; }
    }
    return bestD * 0.1;
}

enum Kind { kRain = 1, kSink = 2, kStruck = 4, kSax = 8, kPulse = 16, kKeys = 32 };
struct Nor { const char* name; int kind; };
static const int kN = 10;
static const Nor kNor[kN] = {{"NOR Wet Asphalt", kRain}, {"NOR Rooftop Vigil", kRain}, {"NOR Slow Descent", kSink},
                             {"NOR Last Ember", kSink}, {"NOR Glass Chimes", kStruck}, {"NOR Far Bells", kStruck},
                             {"NOR Alley Sax", kSax}, {"NOR Night Keys", kStruck | kKeys}, {"NOR Undercity", kPulse},
                             {"NOR Night Engine", kPulse}};
static int g_nor0 = -1;
static int iPrsD1, iPrsD2, iMacD[4], iMac[4], iSrc[8], iDst[8], iDep[8], iRed, iSparks, iHor, iWater, iWScene, iCity,
    iAmpSus, iXfm, iDrone, iChord, iPulse, iMono, iXyX, iXyY;

static void play(Inst& a, double secs, std::vector<float>& L, std::vector<float>& R)
{
    a.playing = true; a.chord(); a.render((int)(secs * SR), L, R);
}
static bool route(Inst& a, const char* src, const char* dst, bool negative = false)
{
    for (int s = 0; s < 8; ++s)
        if (a.textNow(iSrc[s]) == src && a.textNow(iDst[s]) == dst && (negative ? a.get(iDep[s]) < 0.5f : a.get(iDep[s]) > 0.5f))
            return true;
    return false;
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "nortest <nebula.dll> [<1.77 nebula_ref.dll> | -] [cpu] [ear] [wav <folder>]");
    bool cpu = false, ear = false;
    std::string wav;
    for (int k = 2; k < argc; ++k)
    {
        if (!std::strcmp(argv[k], "cpu")) cpu = true;
        else if (!std::strcmp(argv[k], "ear")) ear = true;
        else if (!std::strcmp(argv[k], "wav") && k + 1 < argc) wav = argv[++k];
    }
    const int S = (int)SR;
    iPrsD1 = P("Press Dest 1"); iPrsD2 = P("Press Dest 2");
    for (int m = 0; m < 4; ++m)
    {
        iMacD[m] = P(("Mac" + std::to_string(m + 1) + " Dest A").c_str());
        iMac[m] = P(("Macro " + std::to_string(m + 1)).c_str());
    }
    for (int s = 0; s < 8; ++s)
    {
        iSrc[s] = P(("Mod" + std::to_string(s + 1) + " Src").c_str());
        iDst[s] = P(("Mod" + std::to_string(s + 1) + " Dest").c_str());
        iDep[s] = P(("Mod" + std::to_string(s + 1) + " Depth").c_str());
    }
    iRed = P("Redshift"); iSparks = P("Sparks"); iHor = P("Horizon"); iWater = P("WATER"); iWScene = P("Water Scene");
    iCity = P("CITY"); iAmpSus = P("Amp Sustain"); iXfm = P("Cross FM"); iDrone = P("Drone Voices");
    iChord = P("Chord Level"); iPulse = P("Pulse"); iMono = P("Mono Bass"); iXyX = P("XY X"); iXyY = P("XY Y");
    {
        Inst a;
        for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == kNor[0].name) { g_nor0 = p; break; }
    }
    if (g_nor0 < 0) { printf("FAIL  no NOR Wet Asphalt program\n"); return 1; }

    if (!wav.empty())
    {
        for (int k = 0; k < kN; ++k)
        {
            Inst a; a.prog(g_nor0 + k);
            std::vector<float> L, R;
            a.playing = true;
            if (kNor[k].kind & (kStruck | kSax))
            {
                // A slow phrase: single notes, then two chords.
                static const int mel[8] = {60, 63, 67, 70, 72, 70, 67, 63};
                for (int n = 0; n < 8; ++n)
                {
                    a.midi(0x90, (unsigned char)mel[n], (unsigned char)(80 + 5 * (n & 3)));
                    a.render(S * 3 / 4, L, R);
                    a.midi(0x80, (unsigned char)mel[n], 0);
                    a.render(S / 4, L, R);
                }
                a.chord(); a.render(4 * S, L, R); a.chordOff(); a.render(S, L, R);
                a.midi(0x90, 45, 90); a.midi(0x90, 52, 90); a.midi(0x90, 60, 90); a.render(4 * S, L, R);
                a.midi(0x80, 45, 0); a.midi(0x80, 52, 0); a.midi(0x80, 60, 0); a.render(6 * S, L, R);
            }
            else { a.chord(); a.render(14 * S, L, R); a.chordOff(); a.render(8 * S, L, R); }
            std::string nm = kNor[k].name + 4;
            for (char& c : nm) if (c == ' ') c = '_';
            char num[8]; std::snprintf(num, sizeof num, "%02d", k + 1);
            const std::string p = wav + "/" + num + "_" + nm + ".wav";
            writeWav(p, L, R);
            printf("      %s  peak %.1f dBFS\n", p.c_str(), db(std::max(peak(L), peak(R))));
        }
        return finish();
    }

    if (cpu)
    {
        int dst0 = -1;
        {
            Inst a;
            for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == "DST Colony Brass") { dst0 = p; break; }
        }
        struct Job { int prog; double best; };
        std::vector<Job> jobs = {{0, 1e9}, {dst0, 1e9}};
        for (int k = 0; k < kN; ++k) jobs.push_back({g_nor0 + k, 1e9});
        for (int round = 0; round < 5; ++round)
            for (Job& j : jobs)
            {
                Inst a; a.prog(j.prog); a.playing = true; a.chord(); a.run(S);
                struct Arg { Inst* a; int n; } arg = {&a, 10 * S};
                const double t = secondsOf([](void* p) { Arg* q = (Arg*)p; q->a->run(q->n); }, &arg);
                j.best = std::min(j.best, t);
            }
        printf("      %-24s %8s %8s %8s\n", "program", "x RT %", "vs Start", "vs DST");
        for (const Job& j : jobs)
        {
            Inst a;
            printf("      %-24s %8.2f %8.2f %8.2f\n", a.progName(j.prog).c_str(), 100.0 * j.best / 10.0, j.best / jobs[0].best,
                   j.best / jobs[1].best);
        }
        return finish();
    }

    // (1) list.
    if (!ear)
    {
        Inst a;
        CHECK(a.numPrograms() >= 201, "201 programs or more (1.78: + 10 NOR; 1.81: + 8 ORB after them)");
        bool ok = g_nor0 == 191 && a.progName(190) == "SKY Ascension";
        for (int k = 0; k < kN; ++k) ok = ok && a.progName(g_nor0 + k) == kNor[k].name;
        CHECK(ok, "the NOR programs are 191-200, right after SKY, in order");
    }

    // (2) settings.
    if (!ear)
    {
        bool fam = true, own = true;
        for (int k = 0; k < kN; ++k)
        {
            Inst a; a.prog(g_nor0 + k);
            const int kd = kNor[k].kind;
            bool f = a.textNow(iPrsD1) == "POWER" && a.textNow(iMacD[0]) == "Amp Atk" && a.textNow(iMacD[1]) == "Rev Send"
                && a.textNow(iMacD[2]) == "POWER" && a.textNow(iMacD[3]) == "Horizon"
                && route(a, "XY X", "Amp Atk") && route(a, "XY Y", (kd & kSink) ? "Rev Send" : "Horizon")
                && std::fabs(a.get(iRed)) < 1e-6f && a.get(iSparks) == 0.0f;
            bool o = true;
            if (kd & kRain) o = o && a.get(iWater) > 0.5f && a.textNow(iWScene) == "Rain" && a.get(iCity) > 0.5f;
            else o = o && a.get(iWater) < 0.5f;
            if (kd & kSink) o = o && a.get(iHor) > 0.0f && route(a, "Follow", "Horizon", true);
            else o = o && a.get(iHor) == 0.0f;
            if (kd & kStruck) o = o && a.get(iAmpSus) == 0.0f && a.get(iXfm) > 0.0f;
            if (kd & kSax) o = o && a.textNow(iDrone) == "Off" && a.get(iChord) == 0.0f && a.textNow(iPrsD2) == "Pitch";
            if (kd & kPulse) o = o && a.get(iPulse) > 0.0f && a.get(iMono) > 0.5f;
            if (!f || !o) printf("      %s: family %s, own %s\n", kNor[k].name, f ? "ok" : "WRONG", o ? "ok" : "WRONG");
            fam = fam && f; own = own && o;
        }
        CHECK(fam, "every NOR program: pressure POWER, macros Swell / Space / Power / Fall, XY swell / fall, Redshift -12, no sparks");
        CHECK(own, "each NOR program runs what its name promises (rain + city, the sinking route, struck, sax, pulse)");
    }

    // (3) - (7) per program.
    {
        std::vector<double> lv(kN);
        double sinkRel[kN], sinkSus[kN] = {};
        for (double& x : sinkRel) x = -1e9;
        printf("      %-20s %7s %7s %7s %7s %7s %7s\n", "program", "rms dB", "peak", "low", "mid", "high", "tail");
        bool fin = true, pk = true, tail = true;
        for (int k = 0; k < kN; ++k)
        {
            const int kd = kNor[k].kind;
            Inst a; a.prog(g_nor0 + k);
            std::vector<float> L, R;
            play(a, 20.0, L, R);
            a.chordOff(); a.render(30 * S, L, R);
            const size_t on = 20 * (size_t)S;
            const size_t w0 = (kd & kStruck) ? (size_t)(S / 5) : 8 * (size_t)S, w1 = (kd & kStruck) ? 3 * (size_t)S : on;
            lv[(size_t)k] = db(rmsOf(L, R, w0, w1));
            const double p = db(std::max(peak(L), peak(R)));
            const double lo = band(L, R, w0, 8192, 40, 250), mi = band(L, R, w0, 8192, 250, 2000), hi = band(L, R, w0, 8192, 2000, 8000);
            const double ref = db(rmsOf(L, R, on - 2 * (size_t)S, on));
            const double end = db(rmsOf(L, R, L.size() - 2 * (size_t)S, L.size()));
            printf("      %-20s %7.1f %7.1f %7.1f %7.1f %7.1f %7.1f\n", kNor[k].name + 4, lv[(size_t)k], p, lo, mi, hi, end - ref);
            fin = fin && finite(L) && finite(R) && subnormalFree(L) && subnormalFree(R);
            pk = pk && p < db(0.9);
            if (!(kd & kStruck)) tail = tail && end - ref <= -40.0;
            if (kd & kSink)
            {
                // Dry (Rev Mix / Dly Mix 0: the hall keeps the chord's own pitch ringing and would make the
                // measurement flip between the two), against the same program at Horizon 0: the sustain of a chord and
                // of a single soft note, then the lowest pitch in 1.5 s windows over the first 14 s of the release. The
                // ear table prints every window.
                for (int soft = 0; soft < 2; ++soft)
                {
                    Inst a1, b; a1.prog(g_nor0 + k); b.prog(g_nor0 + k); b.set(iHor, 0.0f);
                    for (Inst* x : {&a1, &b}) { x->set(P("Rev Mix"), 0.0f); x->set(P("Dly Mix"), 0.0f); x->playing = true; }
                    std::vector<float> L1, R1, L0, R0;
                    if (soft) { a1.midi(0x90, 57, 50); b.midi(0x90, 57, 50); } else { a1.chord(); b.chord(); }
                    a1.render(16 * S, L1, R1); b.render(16 * S, L0, R0);
                    if (soft) a1.midi(0x80, 57, 0); else a1.chordOff();
                    a1.render(14 * S, L1, R1);
                    const size_t n2 = 2 * (size_t)S;
                    const std::vector<double> s0 = logSpec(L0, R0, 12 * (size_t)S, n2), s1 = logSpec(L1, R1, 12 * (size_t)S, n2);
                    const double su = shiftSt(s0, s1);
                    double re = 0.0, at = 0.0, lvl = 0.0;
                    for (double t = 16.0; t <= 28.0; t += 1.5)
                    {
                        const double x = shiftSt(s1, logSpec(L1, R1, (size_t)(t * S), n2));
                        if (ear) printf("        %4.1f s %+.1f st %.0f dB\n", t - 16.0, x, db(rmsOf(L1, R1, (size_t)(t * S), (size_t)(t * S) + n2)));
                        if (x < re)
                        {
                            re = x; at = t - 16.0;
                            lvl = db(rmsOf(L1, R1, (size_t)(t * S), (size_t)(t * S) + n2)) - db(rmsOf(L1, R1, 12 * (size_t)S, 14 * (size_t)S));
                        }
                    }
                    printf("      %-20s %s: sustain shift %+.1f st, release: down to %+.1f st (%.1f s after, at %.0f dB)\n",
                           kNor[k].name + 4, soft ? "soft A3" : "chord  ", su, re, at, lvl);
                    sinkSus[k] = std::max(sinkSus[k], std::fabs(su)); sinkRel[k] = std::max(sinkRel[k], re);   // the weaker
                }
            }
        }
        std::vector<double> sus;
        for (int k = 0; k < kN; ++k) if (!(kNor[k].kind & kStruck)) sus.push_back(lv[(size_t)k]);
        std::vector<double> srt = sus; std::sort(srt.begin(), srt.end());
        const double med = srt[srt.size() / 2];
        bool lvl = true;
        for (double x : sus) lvl = lvl && std::fabs(x - med) <= 3.0;
        if (!ear)
        {
            CHECK(fin, "20 s + 30 s release: finite, no subnormal sample");
            CHECK(pk, "peak < 0.9");
            CHECK(lvl, "the sustained programs' level within 3 dB of their median");
            CHECK(tail, "the tail falls >= 40 dB within 30 s");
            bool s = true;
            for (int k = 0; k < kN; ++k)
                if (kNor[k].kind & kSink) s = s && std::fabs(sinkSus[k]) <= 0.15 && sinkRel[k] <= -2.0;
            CHECK(s, "the sinking pads: in tune while a chord or a soft note sounds, the pitch falls >= 2 st within 14 s of the release");
        }
    }

    // (5) struck: decay while held; keys stop on release.
    {
        bool dec = true, stop = true;
        for (int k = 0; k < kN; ++k)
        {
            if (!(kNor[k].kind & kStruck)) continue;
            Inst a; a.prog(g_nor0 + k); a.playing = true;
            a.set(P("Rev Mix"), 0.0f); a.set(P("Dly Mix"), 0.0f);   // the note itself, not the hall
            std::vector<float> L, R;
            a.midi(0x90, 60, 100); a.render(8 * S, L, R);
            const double e0 = db(rmsOf(L, R, S / 5, S)), e1 = db(rmsOf(L, R, 6 * (size_t)S, 7 * (size_t)S));
            printf("      %-20s held, dry: 0.2-1 s %.1f dB, 6-7 s %.1f dB\n", kNor[k].name + 4, e0, e1);
            dec = dec && e0 - e1 >= 15.0;
            if (kNor[k].kind & kKeys)
            {
                Inst b; b.prog(g_nor0 + k); b.playing = true;
                std::vector<float> L2, R2;
                b.midi(0x90, 60, 100); b.render(S, L2, R2); b.midi(0x80, 60, 0); b.render(2 * S, L2, R2);
                // Dry key only: compare with the reverb / echo tail of the same note: measure the direct sound
                // by switching the effects off.
                Inst c; c.prog(g_nor0 + k); c.playing = true;
                c.set(P("Rev Mix"), 0.0f); c.set(P("Dly Mix"), 0.0f);
                std::vector<float> L3, R3;
                c.midi(0x90, 60, 100); c.render(S, L3, R3); c.midi(0x80, 60, 0); c.render(2 * S, L3, R3);
                const double a0 = db(rmsOf(L3, R3, S / 2, S)), a1 = db(rmsOf(L3, R3, 5 * (size_t)S / 2, 3 * (size_t)S));
                printf("      %-20s dry, 1.5 s after the key goes up: %.1f dB\n", kNor[k].name + 4, a1 - a0);
                stop = stop && a1 - a0 <= -30.0;
            }
        }
        if (!ear)
        {
            CHECK(dec, "the struck sounds die away while the key is held (dry: >= 15 dB by 6 s)");
            CHECK(stop, "Night Keys stops when the key goes up (dry: >= 30 dB within 1.5 s)");
        }
    }

    // (6) the sax bends with pressure.
    {
        int k = 6;
        Inst a, b; a.prog(g_nor0 + k); b.prog(g_nor0 + k);
        a.set(P("VLFO Delay"), 1.0f); b.set(P("VLFO Delay"), 1.0f);   // no vibrato in the first 2 s
        std::vector<float> L, R, L2, R2;
        a.playing = b.playing = true;
        a.midi(0x90, 60, 100); b.midi(0x90, 60, 100); b.midi(0xD0, 127, 0);
        a.render(S, L, R); b.render(S, L2, R2);
        const size_t n = S / 2;
        double fa = 0, fb = 0, ba = -1e9, bb = -1e9;
        for (double f = 250.0; f <= 280.0; f += 0.1)
        {
            const double x = tone(L, R, S / 2, n, f), y = tone(L2, R2, S / 2, n, f);
            if (x > ba) { ba = x; fa = f; }
            if (y > bb) { bb = y; fb = f; }
        }
        const double ct = 1200.0 * std::log2(fb / fa);
        printf("      Alley Sax C4: %.2f Hz, full pressure %.2f Hz (%+.0f ct)\n", fa, fb, ct);
        if (!ear) CHECK(ct >= 15.0 && ct <= 40.0, "Alley Sax: full pressure raises the pitch 15-40 ct");
    }

    // (7) the bass drones pulse.
    {
        bool ok = true;
        for (int k = 0; k < kN; ++k)
        {
            if (!(kNor[k].kind & kPulse)) continue;
            Inst a; a.prog(g_nor0 + k);
            std::vector<float> L, R;
            play(a, 16.0, L, R);
            double lo = 1e9, hi = -1e9;
            const size_t w = S / 20;
            for (size_t i = 8 * (size_t)S; i + w <= L.size(); i += w)
            {
                const double x = db(rmsOf(L, R, i, i + w));
                lo = std::min(lo, x); hi = std::max(hi, x);
            }
            printf("      %-20s 50 ms RMS swing %.1f dB\n", kNor[k].name + 4, hi - lo);
            ok = ok && hi - lo >= 4.0;
        }
        if (!ear) CHECK(ok, "the bass drones pulse with the tempo (>= 4 dB swing)");
    }

    // (8) macros and XY.
    {
        bool chg = true, fall = true;
        for (int k = 0; k < kN; ++k)
        {
            Inst a0; a0.prog(g_nor0 + k);
            std::vector<float> L0, R0;
            play(a0, 8.0, L0, R0);
            const size_t ws = (kNor[k].kind & kStruck) ? (size_t)(S / 2) : 5 * (size_t)S;   // struck: while they ring
            // The pitch, dry (the hall keeps the unshifted sound ringing; see (4)).
            auto drySpec = [&](int c) {
                Inst d; d.prog(g_nor0 + k); d.set(P("Rev Mix"), 0.0f); d.set(P("Dly Mix"), 0.0f);
                if (c >= 0) d.set(c < 4 ? iMac[c] : (c == 4 ? iXyX : iXyY), 1.0f);
                std::vector<float> Ld, Rd;
                play(d, 8.0, Ld, Rd);
                return logSpec(Ld, Rd, ws, 2 * (size_t)S);
            };
            const std::vector<double> sp0 = drySpec(-1);
            printf("      %-20s", kNor[k].name + 4);
            for (int c = 0; c < 6; ++c)
            {
                Inst a; a.prog(g_nor0 + k);
                a.set(c < 4 ? iMac[c] : (c == 4 ? iXyX : iXyY), 1.0f);
                std::vector<float> L, R;
                play(a, 8.0, L, R);
                const double d = diffDb(L0, L, 0);
                printf("  %s %.0f", c < 4 ? (std::string("M") + (char)('1' + c)).c_str() : (c == 4 ? "X" : "Y"), d);
                chg = chg && d > -30.0;
                if (c == 3 || (c == 5 && !(kNor[k].kind & kSink)))
                {
                    // The sinking pads' Macro 4 at 100 % reaches the horizon: a whole octave (-12 st), so there the
                    // centroid of the energy is measured instead.
                    const std::vector<double> sp = drySpec(c);
                    const double s = (kNor[k].kind & kSink) ? centroidSt(sp0, sp) : shiftSt(sp0, sp);
                    printf(" (%+.1f st%s)", s, (kNor[k].kind & kSink) ? " centroid" : "");
                    fall = fall && s <= -2.0;
                }
            }
            printf("\n");
        }
        if (!ear)
        {
            CHECK(chg, "every macro and the XY pad at 100 % change the sound (> -30 dB)");
            CHECK(fall, "Macro 4 Fall and XY Y (Rev Send on the sinking pads) lower the pitch (>= 2 st)");
        }
    }

    // (9) every reference program by name, bit for bit.
    if (g_ref && !ear)
    {
        Inst r0(g_ref), n0;
        int bad = 0, same_ = 0;
        for (int q = 0; q < r0.numPrograms(); ++q)
        {
            const std::string nm = r0.progName(q);
            int p = -1;
            for (int k = 0; k < n0.numPrograms(); ++k) if (n0.progName(k) == nm) { p = k; break; }
            if (p != q) { printf("      %s missing or moved (%d -> %d)\n", nm.c_str(), q, p); ++bad; continue; }
            Inst a, b(g_ref);
            a.prog(p); b.prog(q);
            std::vector<float> L, R, L2, R2;
            play(a, 2.0, L, R); a.chordOff(); a.render(S, L, R);
            play(b, 2.0, L2, R2); b.chordOff(); b.render(S, L2, R2);
            if (!same(L, L2) || !same(R, R2)) { if (bad < 8) printf("      %s differs\n", nm.c_str()); ++bad; } else ++same_;
        }
        printf("      %d programs compared by name\n", same_ + bad);
        CHECK(bad == 0 && same_ == r0.numPrograms(), "every program of the reference renders bit for bit (by name, same number)");
    }
    return finish();
}
