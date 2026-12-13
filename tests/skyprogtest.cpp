// skyprogtest.cpp - Nebula 1.70 SKY programs (Endless, Satellite and the Tide in factory programs).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Usage: skyprogtest <nebula.dll> [<1.69 nebula_ref.dll> | -] [wav <folder>]
//
// (1) list: 201 programs (191 until 1.77; 1.78: + 10 NOR after SKY), the eight SKY programs right after DST (183-190 since 1.71; 180-187 in 1.70), in their order;
// (2) each SKY program runs the feature its name promises (Endless on with its direction / mode, Satellite on,
//     Tide routes in the mod matrix) and nothing it does not;
// (3) the feature is heard: the render minus the same render with the feature off (Endless 0, Satellite 0, the
//     Tide routes at depth 0) is no more than 20 dB below the render (Tide programs: 26 dB, a slow wave);
// (4) 30 s with a chord: finite, peak < 0.9, level within 3 dB of the family's median, the tail falls 40 dB in 30 s;
// (5) the Tide Swell's filter really breathes with the 8-bar wave: its high band moves >= 3 dB over 16 s;
// (6) with the reference: every program of the reference except DST (which 1.71 rewrote), found by name, renders bit
//     for bit (2 s chord + 1 s release).
// "wav <folder>": one render per SKY program (a chord 30 s, the release 8 s) at its real level, 16-bit stereo.
#include "nebharness.h"

static double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }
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

enum Feat { kEnd = 1, kSat = 2, kTide = 4 };
struct Sky { const char* name; int feat; };
static const Sky kSky[8] = {{"SKY Endless Rise", kEnd}, {"SKY Endless Fall", kEnd}, {"SKY Shepard Stairs", kEnd},
                            {"SKY Satellite", kSat}, {"SKY Night Orbit", kSat}, {"SKY Tide Swell", kTide},
                            {"SKY Long Tide", kTide}, {"SKY Ascension", kEnd | kSat | kTide}};
static int g_sky0 = -1;
static int iEnd, iSat, iSrc[8], iDepth[8];
static const int kSrcTide = 15, kNSrc = 16;

static bool tideRoutes(Inst& a)
{
    for (int s = 0; s < 8; ++s)
        if (std::lround(a.get(iSrc[s]) * (kNSrc - 1)) == kSrcTide && std::fabs(a.get(iDepth[s]) - 0.5f) > 1e-4f) return true;
    return false;
}
static void featOff(Inst& a, int feat)
{
    if (feat & kEnd) a.set(iEnd, 0.0f);
    if (feat & kSat) a.set(iSat, 0.0f);
    if (feat & kTide)
        for (int s = 0; s < 8; ++s)
            if (std::lround(a.get(iSrc[s]) * (kNSrc - 1)) == kSrcTide) a.set(iDepth[s], 0.5f);
}
static void play(Inst& a, double secs, std::vector<float>& L, std::vector<float>& R)
{
    a.playing = true; a.chord(); a.render((int)(secs * SR), L, R);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "skyprogtest <nebula.dll> [<1.69 nebula_ref.dll> | -] [wav <folder>]");
    std::string wav;
    for (int k = 2; k < argc; ++k) if (!std::strcmp(argv[k], "wav") && k + 1 < argc) wav = argv[++k];
    const int S = (int)SR;
    iEnd = P("Endless"); iSat = P("Satellite");
    for (int s = 0; s < 8; ++s)
    {
        iSrc[s] = P(("Mod" + std::to_string(s + 1) + " Src").c_str());
        iDepth[s] = P(("Mod" + std::to_string(s + 1) + " Depth").c_str());
    }
    {
        Inst a;
        for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == kSky[0].name) { g_sky0 = p; break; }
    }
    if (g_sky0 < 0) { printf("FAIL  no SKY Endless Rise program\n"); return 1; }

    if (!wav.empty())
    {
        for (int k = 0; k < 8; ++k)
        {
            Inst a; a.prog(g_sky0 + k);
            std::vector<float> L, R;
            play(a, 30.0, L, R); a.chordOff(); a.render(8 * S, L, R);
            std::string nm = kSky[k].name + 4;
            for (char& c : nm) if (c == ' ') c = '_';
            char num[8]; std::snprintf(num, sizeof num, "%02d", k + 1);
            const std::string p = wav + "/" + num + "_" + nm + ".wav";
            writeWav(p, L, R);
            printf("      %s  peak %.1f dBFS\n", p.c_str(), db(std::max(peak(L), peak(R))));
        }
        return finish();
    }

    // (1) list.
    {
        Inst a;
        CHECK(a.numPrograms() == 209, "209 programs (1.70: + 8 SKY; 1.71: + 3 DST; 1.78: + 10 NOR; 1.81: + 8 ORB)");
        bool ok = g_sky0 == 183 && a.progName(182) == "DST Cathedral Voices";
        for (int k = 0; k < 8; ++k) ok = ok && a.progName(g_sky0 + k) == kSky[k].name;
        CHECK(ok, "the SKY programs are 183-190, right after DST, in order");
    }

    // (2) - (4) per program.
    std::vector<double> lev(8);
    bool features = true, heard = true, sane = true, tails = true;
    for (int k = 0; k < 8; ++k)
    {
        Inst a; a.prog(g_sky0 + k);
        const int f = kSky[k].feat;
        const bool e = a.get(iEnd) > 0.0f, s = a.get(iSat) > 0.0f, t = tideRoutes(a);
        if (e != ((f & kEnd) != 0) || s != ((f & kSat) != 0) || t != ((f & kTide) != 0))
        { features = false; printf("      %s: Endless %d Satellite %d Tide %d\n", kSky[k].name, e, s, t); }
        std::vector<float> L, R, L0, R0;
        play(a, 30.0, L, R);
        Inst b; b.prog(g_sky0 + k); featOff(b, f); b.run(B);
        play(b, 30.0, L0, R0);
        const double d = std::max(diffDb(L, L0, (size_t)(4 * S)), diffDb(R, R0, (size_t)(4 * S)));
        const double need = (f == kTide) ? -20.0 : -12.0;
        printf("      %-20s feature %.1f dB (>= %.0f)", kSky[k].name, d, need);
        if (d < need) heard = false;
        lev[(size_t)k] = eDb(L, R, (size_t)(8 * S), L.size());
        const float pk = std::max(peak(L), peak(R));
        if (!finite(L) || !finite(R) || pk >= 0.9f) sane = false;
        a.chordOff();
        std::vector<float> T, U;
        a.render(30 * S, T, U);
        const double tail = eDb(T, U, (size_t)(29 * S), T.size()) - lev[(size_t)k];
        if (tail > -40.0) tails = false;
        printf("  level %.1f dB  peak %.2f  tail %.1f dB\n", lev[(size_t)k], pk, tail);
    }
    CHECK(features, "each SKY program runs its feature (Endless / Satellite / Tide) and no other");
    CHECK(heard, "each feature is heard (feature off changes the render by >= -12 dB, Tide -20 dB)");
    CHECK(sane, "30 s: finite, peak < 0.9");
    {
        std::vector<double> s = lev;
        std::sort(s.begin(), s.end());
        const double med = 0.5 * (s[3] + s[4]);
        bool ok = true;
        for (double x : lev) ok = ok && std::fabs(x - med) <= 3.0;
        CHECK(ok, "levels within 3 dB of the family's median");
    }
    CHECK(tails, "the tail falls 40 dB within 30 s");

    // (5) the Tide Swell breathes: high band (2-8 kHz) in 2 s windows over 16 s (one 8-bar wave at 120 BPM).
    {
        Inst a; a.prog(g_sky0 + 5);
        std::vector<float> L, R;
        play(a, 24.0, L, R);
        double lo = 1e9, hi = -1e9;
        for (int w = 0; w < 8; ++w)
        {
            const size_t at = (size_t)((8 + 2 * w) * S), n = 4096;
            const double x = band(L, R, at, n, 2000.0, 8000.0) - eDb(L, R, at, at + n);
            lo = std::min(lo, x); hi = std::max(hi, x);
        }
        printf("      Tide Swell high band moves %.1f dB\n", hi - lo);
        CHECK(hi - lo >= 3.0, "SKY Tide Swell: the 8-bar tide moves the brightness >= 3 dB");
    }

    // (6) every program of the reference, found by name (numbers move when a family grows), except DST (1.71
    //     rewrote it), bit for bit.
    if (g_ref)
    {
        Inst r0(g_ref), n0;
        int bad = 0, same = 0;
        for (int q = 0; q < r0.numPrograms(); ++q)
        {
            const std::string nm = r0.progName(q);
            if (nm.rfind("DST ", 0) == 0) continue;
            int p = -1;
            for (int k = 0; k < n0.numPrograms(); ++k) if (n0.progName(k) == nm) { p = k; break; }
            if (p < 0) { printf("      %s missing\n", nm.c_str()); ++bad; continue; }
            Inst a, b(g_ref);
            a.prog(p); b.prog(q);
            std::vector<float> L, R, L2, R2;
            play(a, 2.0, L, R); a.chordOff(); a.render(S, L, R);
            play(b, 2.0, L2, R2); b.chordOff(); b.render(S, L2, R2);
            if (L != L2 || R != R2) { if (bad < 8) printf("      %s differs\n", nm.c_str()); ++bad; } else ++same;
        }
        printf("      %d programs compared by name\n", same + bad);
        CHECK(bad == 0, "every program of the reference except DST renders bit for bit (by name)");
    }
    return finish();
}
