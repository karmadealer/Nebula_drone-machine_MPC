// regress <ref.dll> <new.dll> [level]. Renders every program of two Nebula builds (the first 148 by their 1.47 numbers, found by name;
// the later ones, appended since 1.48, by number; the count is the reference's) (no aftertouch / wheel) and compares bit-exactly.
// 1.81: the programs the new build has after the reference's (the ORB family, 201-208 against 1.80) are rendered by the new
// build alone, twice at each block size: the two renders bit-identical, finite, audible, peak below 0 dBFS.
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "mpc_vst2_abi.h"
#include "progmap.h"   // 1.48: programs by their 1.47 numbers, found by name

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*MainFn)(audioMasterCallback);

static std::vector<float> render(MainFn m, int prog, int block, float master = -1.0f, float* got = nullptr)
{
    AEffect* e = m(host);
    e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
    e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
    e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    e->dispatcher(e, effSetProgram, 0, nebProg(e, prog), nullptr, 0);
    if (got) *got = e->getParameter(e, 0);
    if (master >= 0.0f) e->setParameter(e, 0, master);   // 1.51 level mode: Master forced before any audio
    std::vector<float> out;
    float l[512], r[512]; float* o[2] = {l, r}; float* in[2] = {nullptr, nullptr};
    const int notes[3] = {48, 55, 62};
    for (int k = 0; k < 44100 * 4 / block; ++k)
    {
        if (k == 0 || k == 44100 * 2 / block)
        {
            VstMidiEvent ev[3] = {}; VstEvent* p[3];
            for (int i = 0; i < 3; ++i)
            {
                ev[i].type = kVstMidiType; ev[i].byteSize = sizeof ev[i];
                ev[i].midiData[0] = (char)(k == 0 ? 0x90 : 0x80); ev[i].midiData[1] = (char)notes[i]; ev[i].midiData[2] = 100;
                p[i] = (VstEvent*)&ev[i];
            }
            struct { VstInt32 n; VstIntPtr r; VstEvent* ev[3]; } evs = {3, 0, {p[0], p[1], p[2]}};
            e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
        }
        std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
        e->processReplacing(e, in, o, block);
        out.insert(out.end(), l, l + block); out.insert(out.end(), r, r + block);
    }
    e->dispatcher(e, effClose, 0, 0, nullptr, 0);
    return out;
}

int main(int argc, char** argv)
{
    const bool level = argc > 3 && !std::strcmp(argv[3], "level");
    MainFn a = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    MainFn b = (MainFn)GetProcAddress(LoadLibraryA(argv[2]), "VSTPluginMain");
    if (!a || !b) { printf("cannot load the DLLs\n"); return 2; }
    int np = 0;
    { AEffect* e = a(host); e->dispatcher(e, effOpen, 0, 0, nullptr, 0); np = e->numPrograms; e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    int bad = 0;
    for (int blk : {128, 37})
        for (int p = 0; p < np; ++p)   // every program of the reference (1.48-1.78: the first 148)
        {
            // 1.51 `level`: both builds play the program at the reference's Master (program levels may differ;
            // everything else must be bit-identical). The level changes are listed.
            float ma = -1.0f, mb = -1.0f;
            const auto x = render(a, p, blk, -1.0f, &ma);
            const auto y = level ? render(b, p, blk, ma, &mb) : render(b, p, blk);
            if (level && blk == 128 && ma != mb) printf("LEVEL program %d: Master %.1f -> %.1f dB\n", p, -40.0 + 46.0 * ma, -40.0 + 46.0 * mb);
            const bool same = x.size() == y.size() && std::memcmp(x.data(), y.data(), x.size() * 4) == 0;
            if (!same) { printf("DIFF program %d block %d\n", p, blk); ++bad; }
        }
    int nn = 0;
    { AEffect* e = b(host); e->dispatcher(e, effOpen, 0, 0, nullptr, 0); nn = e->numPrograms; e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    for (int p = np; p < nn; ++p)
        for (int blk : {128, 37})
        {
            const auto y = render(b, p, blk), y2 = render(b, p, blk);
            float pk = 0.0f; bool fin = true;
            for (float s : y) { fin = fin && std::isfinite(s); if (std::fabs(s) > pk) pk = std::fabs(s); }
            const bool same = y.size() == y2.size() && std::memcmp(y.data(), y2.data(), y.size() * 4) == 0;
            if (!same || !fin || pk < 1.0e-3f || pk >= 1.0f) { printf("NEW program %d block %d: %s peak %.4f\n", p, blk, same ? (fin ? "" : "not finite,") : "not repeatable,", pk); ++bad; }
        }
    if (nn > np) printf("NEW programs %d-%d (the new build's own) x 2 block sizes: repeatable, finite, audible, peak < 0 dBFS%s\n", np, nn - 1, bad ? "?" : "");
    if (bad) printf("RESULT FAIL (%d)\n", bad);
    else printf("RESULT PASS: %d programs (the first 148 by their 1.47 names) x 2 block sizes bit-identical\n", np);
    return bad;
}
