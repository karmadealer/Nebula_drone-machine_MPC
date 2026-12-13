// stateregress <reference.dll> <new.dll> [<older nebula dll> ...]
//
// Refactor safety net (R0): projects (the VST chunk) between two Nebula builds of the same version, byte
// for byte. The new build must read and write exactly what the reference reads and writes:
//   (1) every factory program, before any audio: the reference saves A, the new build loads A and saves
//       B == A; the new build's own save of the program == A; the reference loads that and saves A again.
//       Both loaded instances then play 2 s of a chord + 1 s of release bit-identically and save the same.
//   (2) played projects: the scripted performance of scenario.h (scenes, MUTATE history, HOLD with held
//       notes, XY, layers, jumps) stopped at its end, the looper with a take, DUO with the BED playing:
//       the reference's project loaded into a fresh reference and a fresh new build gives the same
//       chunk (and the same as the one saved; DUO: the same once loaded, see loadBoth()), then the same
//       audio and the same chunk after it.
//   (3) older versions' projects (each DLL given after the two): every 4th program and a project with
//       seeded random parameter values, saved by the old DLL, load into both builds alike: same chunk
//       saved again, same audio, same chunk after the audio.
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/stateregress.cpp -o <tmp>/stateregress.exe
// The DLLs need different file names and should sit in build/native (beside the plugin's Content folder).
// REGRESS_SKIP=id,id,... (1.79, scenario.h): the chunks are compared without these parameters' entries, and the new
// build may have more parameters than the reference (an appended parameter; a value that is meant to differ).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "nebharness.h"
#include "scenario.h"

typedef std::vector<unsigned char> Blob;
static int bad = 0, checks = 0;
static void expect(bool ok, const std::string& what) { ++checks; if (!ok) { ++bad; printf("DIFF  %s\n", what.c_str()); fflush(stdout); } }

static bool sameChunk(const Blob& a, const Blob& b)
{
    const auto x = stripChunk(a), y = stripChunk(b);
    if (x == y) return true;
    if (std::getenv("REGRESS_VERBOSE"))   // 1.81: where two chunks differ
    {
        size_t k = 0; while (k < x.size() && k < y.size() && x[k] == y[k]) ++k;
        printf("      chunks differ: sizes %zu / %zu, first byte %zu:", x.size(), y.size(), k);
        for (size_t i = k > 16 ? k - 16 : 0; i < k + 16 && i < x.size(); ++i) printf(" %02x", x[i]);
        printf(" |");
        for (size_t i = k > 16 ? k - 16 : 0; i < k + 16 && i < y.size(); ++i) printf(" %02x", y[i]);
        printf("\n");
        uint32_t n = 0; std::memcpy(&n, x.data() + 8, 4); size_t pos = 12;
        for (uint32_t e = 0; e < n && pos < x.size(); ++e)
        {
            const size_t end = pos + 1 + x[pos] + 8;
            if (k >= pos && k < end) printf("      in the entry of %s\n", std::string((const char*)x.data() + pos + 1, x[pos]).c_str());
            pos = end;
        }
        if (k >= pos) printf("      %zu bytes into the extra state (entries end at %zu)\n", k - pos, pos);
    }
    return false;
}

static MainFn loadDll(const char* path)
{
    HMODULE h = LoadLibraryA(path);
    if (!h) { printf("cannot load %s\n", path); std::exit(2); }
    MainFn f = (MainFn)GetProcAddress(h, "VSTPluginMain");
    if (!f) { printf("no VSTPluginMain in %s\n", path); std::exit(2); }
    return f;
}

// 2 s of a chord and 1 s of release in blocks of 128 (L then R per block).
static std::vector<float> play(Inst& a)
{
    std::vector<float> out, L, R;
    a.midi(0x90, 45, 100); a.midi(0x90, 52, 90); a.midi(0x90, 61, 95);
    for (int k = 0; k < (int)(2.0 * SR) / 128; ++k) { L.clear(); R.clear(); a.render(128, L, R, 128); out.insert(out.end(), L.begin(), L.end()); out.insert(out.end(), R.begin(), R.end()); }
    a.midi(0x80, 45, 0); a.midi(0x80, 52, 0); a.midi(0x80, 61, 0);
    for (int k = 0; k < (int)(1.0 * SR) / 128; ++k) { L.clear(); R.clear(); a.render(128, L, R, 128); out.insert(out.end(), L.begin(), L.end()); out.insert(out.end(), R.begin(), R.end()); }
    return out;
}

// Blob saved by someone else: the reference and the new build load it alike.
// roundTrip 1: saved again = the project loaded; 2: the same after one more load (DUO: the BED's own state
// writes 4 bytes near its end differently once loaded, 1.78.0 behaviour, stable from then on).
static void loadBoth(MainFn ref, MainFn neu, Blob c, const std::string& what, int roundTrip)
{
    Inst x(ref), y(neu);
    Blob cx = c, cy = c;
    x.load(cx); y.load(cy);
    const Blob bx = x.chunk(), by = y.chunk();
    expect(sameChunk(bx, by), what + ": saved again after loading, new = reference");
    if (roundTrip == 1) expect(sameChunk(by, c), what + ": saved again after loading = the project loaded");
    if (roundTrip == 2)
    {
        Inst z(neu); Blob cz = by; z.load(cz);
        expect(sameChunk(z.chunk(), by), what + ": loaded and saved twice = saved once");
    }
    const auto ax = play(x), ay = play(y);
    expect(ax.size() == ay.size() && !std::memcmp(ax.data(), ay.data(), ax.size() * 4), what + ": audio after loading, new = reference");
    expect(sameChunk(x.chunk(), y.chunk()), what + ": saved after the audio, new = reference");
}

int main(int argc, char** argv)
{
    if (argc < 3) { printf("usage: stateregress <reference.dll> <new.dll> [<older dll> ...]\n"); return 2; }
    const MainFn ref = loadDll(argv[1]), neu = loadDll(argv[2]);
    if (GetModuleHandleA(argv[1]) == GetModuleHandleA(argv[2])) { printf("the two DLLs need different file names\n"); return 2; }
    g_main = ref;
    scnSkipFromEnv();
    int np = 0;
    { Inst x(ref), y(neu); np = x.numPrograms(); scnDestFromEnv(x.e);   // 1.80: REGRESS_DEST
      if ((np != y.numPrograms() && !(g_progRef == np && g_progNew == y.numPrograms())) || (g_skip.empty() ? x.e->numParams != y.e->numParams : x.e->numParams > y.e->numParams)) { printf("RESULT FAIL: the builds differ in programs / parameters\n"); return 1; } }

    // (1) factory programs
    for (int p = 0; p < np; ++p)
    {
        Inst r(ref), n(neu);
        r.prog(p); n.prog(p);
        const Blob A = r.chunk(), A2 = n.chunk();
        expect(sameChunk(A, A2), "program " + std::to_string(p) + ": the new build saves the program as the reference does");
        Inst nl(neu), rl(ref);
        Blob a1 = A, a2 = A2;
        nl.load(a1); rl.load(a2);
        expect(sameChunk(nl.chunk(), A), "program " + std::to_string(p) + ": reference's project loaded by the new build, saved again: same bytes");
        expect(sameChunk(rl.chunk(), A), "program " + std::to_string(p) + ": new build's project loaded by the reference, saved again: same bytes");
        const auto x = play(rl), y = play(nl);
        const bool same = x.size() == y.size() && !std::memcmp(x.data(), y.data(), x.size() * 4);
        expect(same, "program " + std::to_string(p) + ": audio after loading, new = reference");
        expect(sameChunk(rl.chunk(), nl.chunk()), "program " + std::to_string(p) + ": saved after the audio, new = reference");
    }
    printf("(1) %d programs: saved, loaded and saved again both ways\n", np); fflush(stdout);

    // (2) played projects, made by the reference
    int played = 0;
    for (int p = 0; p < np; p += 9)
    {
        ScnRun s(ref, 0, (uint32_t)p);
        scnPlay(s, p, np);
        loadBoth(ref, neu, s.a.chunk(), "played project, program " + std::to_string(p), 1);
        ++played;
    }
    for (int p : {0, np / 3, (2 * np) / 3})
    {
        {
            ScnRun s(ref, 0, 1000u + (uint32_t)p);
            scnLoop(s, p);
            loadBoth(ref, neu, s.a.chunk(), "looper project, program " + std::to_string(p), 1);
        }
        {
            ScnRun s(ref, 0, 2000u + (uint32_t)p);
            s.a.playing = true; s.a.bpm = 100.0;
            s.a.prog(p);
            s.tap("Chords By", 1, 4); s.S("DUO", 1.0f);
            s.sec(128.0 / SR); s.waitDuo(); s.sec(0.2);
            s.note(40, 100); s.note(47, 100); s.note(52, 100); s.note(72, 90);
            s.sec(1.5);
            expect(s.waitedOk && s.a.textNow(s.idx("DUO")) == "On", "DUO project, program " + std::to_string(p) + ": DUO on");
            loadBoth(ref, neu, s.a.chunk(), "DUO project, program " + std::to_string(p), 2);
        }
        played += 2;
    }
    printf("(2) %d played projects (script, looper, DUO)\n", played); fflush(stdout);

    // (3) older versions' projects
    for (int k = 3; k < argc; ++k)
    {
        const MainFn old = loadDll(argv[k]);
        int onp = 0; { Inst o(old); onp = o.numPrograms(); }
        int n = 0;
        for (int p = 0; p < onp; p += 4, ++n)
        {
            Inst o(old); o.prog(p);
            loadBoth(ref, neu, o.chunk(), std::string(argv[k]) + " program " + std::to_string(p), 0);
        }
        for (int j = 0; j < 6; ++j, ++n)
        {
            Inst o(old); o.prog((j * 31) % onp);
            uint32_t g = 0xC0FFEEu + (uint32_t)j * 977u;
            for (int t = 0; t < 40; ++t)
            {
                g = g * 1664525u + 1013904223u; const int i = 1 + (int)((g >> 8) % (uint32_t)(o.e->numParams - 1));
                char b[256] = {}; o.e->dispatcher(o.e, effGetParamName, i, 0, b, 0);
                g = g * 1664525u + 1013904223u;
                if (scnJumpable(b)) o.set(i, (float)((g >> 8) & 0xFFFF) / 65535.0f);
            }
            o.run((int)(0.5 * SR));
            loadBoth(ref, neu, o.chunk(), std::string(argv[k]) + " random project " + std::to_string(j), 0);
        }
        printf("(3) %s: %d projects\n", argv[k], n); fflush(stdout);
    }
    if (bad) printf("RESULT FAIL (%d of %d checks)\n", bad, checks);
    else printf("RESULT PASS: %d checks, every chunk byte for byte and every render bit for bit\n", checks);
    return bad ? 1 : 0;
}
