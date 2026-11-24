// fxregress.cpp - Nebula FX bit-exact regression: two builds, same input, identical output.
//   zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/NebulaFX/tests/fxregress.cpp -o <tmp>/fxregress.exe
//   fxregress.exe <reference.dll> <new.dll>      (the two DLLs must have different file names)
// Reference = the previous commit built in a temporary git worktree (.sdk-tools copied in).
// Runs every factory program (by index, so the new build may have more parameters / programs)
// x Quality Eco / Normal / High x blocks 128 / 37 x transport stopped / playing (120 BPM)
// x Evo Sync Off / On (1.2, Evo Div default), plus per program Orbit on while playing (Normal, 128).
// Phase 17: Quality x playing and Evo Sync On added (25 runs per program).
// Input: noise bursts + 220 Hz sine for 8 s, then 3 s of silence (tail). Prints RESULT PASS / FAIL.
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"

static VstTimeInfo gTi;
static bool gPlaying = false;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterGetTime && gPlaying) return (VstIntPtr)&gTi;
    return 0;
}
typedef AEffect* (*MainFn)(audioMasterCallback);
static const int SR = 44100;

static int paramIndex(AEffect* e, const char* name)
{
    for (int i = 0; i < e->numParams; ++i)
    {
        char b[64] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0);
        if (std::strcmp(b, name) == 0) return i;
    }
    return -1;
}

// Renders one case; returns interleaved L/R output.
static std::vector<float> render(MainFn fn, int prog, int quality, int block, bool playing, bool orbit, bool sync,
                                 const std::vector<float>& inL, const std::vector<float>& inR)
{
    AEffect* e = fn(host);
    e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)SR);
    e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
    e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
    e->dispatcher(e, effSetProgram, 0, prog, nullptr, 0);
    e->setParameter(e, paramIndex(e, "Quality"), quality * 0.5f);
    if (orbit) e->setParameter(e, paramIndex(e, "Orbit"), 1.0f);
    if (sync) e->setParameter(e, paramIndex(e, "Evo Sync"), 1.0f);
    const int n = (int)inL.size();
    std::vector<float> out((size_t)n * 2);
    static float bl[512], br[512];
    double ppq = 0.0;
    gPlaying = playing;
    for (int p = 0; p < n; p += block)
    {
        const int k = n - p < block ? n - p : block;
        std::memset(&gTi, 0, sizeof gTi);
        gTi.sampleRate = SR; gTi.tempo = 120.0; gTi.ppqPos = ppq;
        gTi.timeSigNumerator = 4; gTi.timeSigDenominator = 4;
        gTi.flags = kVstTempoValid | kVstPpqPosValid | kVstTimeSigValid | kVstTransportPlaying;
        std::memcpy(bl, inL.data() + p, k * 4); std::memcpy(br, inR.data() + p, k * 4);
        float* io[2] = {bl, br};
        e->processReplacing(e, io, io, k);
        for (int i = 0; i < k; ++i) { out[(size_t)(p + i) * 2] = bl[i]; out[(size_t)(p + i) * 2 + 1] = br[i]; }
        ppq += (double)k * 120.0 / 60.0 / SR;
    }
    gPlaying = false;
    e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0);
    e->dispatcher(e, effClose, 0, 0, nullptr, 0);
    return out;
}

int main(int argc, char** argv)
{
    if (argc < 3) { printf("usage: fxregress reference.dll new.dll\n"); return 2; }
    MainFn ref = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    MainFn neu = (MainFn)GetProcAddress(LoadLibraryA(argv[2]), "VSTPluginMain");
    if (!ref || !neu) { printf("cannot load the DLLs\n"); return 2; }
    AEffect* probe = ref(host);
    const int progs = probe->numPrograms;
    probe->dispatcher(probe, effClose, 0, 0, nullptr, 0);

    const int n = 11 * SR;
    std::vector<float> inL((size_t)n), inR((size_t)n);
    uint32_t s = 4242;
    for (int i = 0; i < n; ++i)
    {
        s = s * 1664525u + 1013904223u; const float a = (float)(s >> 8) * (2.0f / 16777216.0f) - 1.0f;
        s = s * 1664525u + 1013904223u; const float b = (float)(s >> 8) * (2.0f / 16777216.0f) - 1.0f;
        const bool burst = (i % (2 * SR)) < SR / 2, on = i < 8 * SR;
        const float sine = 0.25f * std::sin(6.2831853f * 220.0f * (float)i / SR);
        inL[(size_t)i] = on ? sine + (burst ? 0.3f * a : 0.0f) : 0.0f;
        inR[(size_t)i] = on ? 0.9f * sine + (burst ? 0.3f * b : 0.0f) : 0.0f;
    }

    int runs = 0, fails = 0;
    auto cmp = [&](int p, int q, int blk, bool play, bool orb, bool sync) {
        const std::vector<float> a = render(ref, p, q, blk, play, orb, sync, inL, inR);
        const std::vector<float> b = render(neu, p, q, blk, play, orb, sync, inL, inR);
        ++runs;
        size_t first = a.size();
        for (size_t i = 0; i < a.size(); ++i)
            if (std::memcmp(&a[i], &b[i], 4) != 0) { first = i; break; }
        if (first != a.size())
        {
            ++fails;
            printf("FAIL  prog %d quality %d block %d %s%s: first difference at frame %zu\n", p, q, blk,
                   play ? "playing" : "stopped", orb ? " orbit" : "", first / 2);
        }
    };
    for (int p = 0; p < progs; ++p)
    {
        for (int sync = 0; sync < 2; ++sync)
            for (int q = 0; q < 3; ++q)
                for (int blk : {128, 37})
                    for (int play = 0; play < 2; ++play) cmp(p, q, blk, play != 0, false, sync != 0);
        cmp(p, 1, 128, true, true, false);
        fflush(stdout);
    }
    printf("%d programs, %d runs, %d differ\nRESULT %s\n", progs, runs, fails, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
