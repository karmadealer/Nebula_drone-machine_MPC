// scenregress <reference.dll> <new.dll> [all] [plan=<0|1|2>] [prog=<a>-<b>] [verbose]
//
// Refactor safety net (R0): the scripted performance of scenario.h played by two Nebula builds, which
// must agree bit for bit on the audio, on every parameter's value and on the project chunk at each
// checkpoint. Default: every 9th program (0, 9, ... 198: 23 programs, every family) x block plans 128 /
// seeded random 1..512, plus the looper and DUO scripts on three programs x plans 128 / 37 / random.
// `all`: every program x the three plans (about 20 min). The reference is the commit before the change,
// built in a temporary worktree (tests/README.md); pass it a second time under another file name to check
// that the script itself is deterministic (reference against itself). `verbose`: per checkpoint of each
// run, the level, how many parameters changed and the status texts (Scene, JOURNEY, HOLD, Loop, DUO ...).
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/scenregress.cpp -o <tmp>/scenregress.exe
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "nebharness.h"
#include "scenario.h"

int main(int argc, char** argv)
{
    if (argc < 3) { printf("usage: scenregress <reference.dll> <new.dll> [all] [plan=n] [prog=a-b]\n"); return 2; }
    HMODULE ha = LoadLibraryA(argv[1]), hb = LoadLibraryA(argv[2]);
    if (!ha || !hb || ha == hb) { printf("cannot load the two DLLs (they need different file names)\n"); return 2; }
    MainFn fa = (MainFn)GetProcAddress(ha, "VSTPluginMain"), fb = (MainFn)GetProcAddress(hb, "VSTPluginMain");
    if (!fa || !fb) { printf("no VSTPluginMain\n"); return 2; }
    g_main = fa;
    bool all = false, verbose = false; int onlyPlan = -1, p0 = -1, p1 = -1;
    for (int i = 3; i < argc; ++i)
    {
        if (!std::strcmp(argv[i], "all")) all = true;
        else if (!std::strcmp(argv[i], "verbose")) verbose = true;
        else if (!std::strncmp(argv[i], "plan=", 5)) onlyPlan = std::atoi(argv[i] + 5);
        else if (!std::strncmp(argv[i], "prog=", 5)) { p0 = std::atoi(argv[i] + 5); const char* d = std::strchr(argv[i] + 5, '-'); p1 = d ? std::atoi(d + 1) : p0; }
    }
    scnSkipFromEnv();
    int np = 0, npb = 0, nparA = 0, nparB = 0;
    std::vector<std::string> pname;
    { Inst x(fa), y(fb); np = x.numPrograms(); npb = y.numPrograms(); nparA = x.e->numParams; nparB = y.e->numParams;
      scnDestFromEnv(x.e);                                           // 1.80: REGRESS_DEST; 1.81: REGRESS_PROGS
      bool names = (np == npb || (g_progRef == np && g_progNew == npb)) && (g_skip.empty() ? nparA == nparB : nparA <= nparB);
      if (!g_skip.empty() && nparA < nparB) g_scnParams = nparA;   // 1.79: the new build appends parameters
      for (int p = 0; names && p < np; ++p) { pname.push_back(x.progName(p)); names = pname.back() == y.progName(p); }
      if (!names) { printf("RESULT FAIL: the two builds have different programs or parameters (%d/%d programs, %d/%d parameters)\n", np, npb, nparA, nparB); return 1; } }

    std::vector<int> progs;
    if (p0 >= 0) for (int p = p0; p <= p1 && p < np; ++p) progs.push_back(p);
    else for (int p = 0; p < np; p += all ? 1 : 9) progs.push_back(p);
    const std::vector<int> plans = onlyPlan >= 0 ? std::vector<int>{onlyPlan} : all ? std::vector<int>{0, 1, 2} : std::vector<int>{0, 2};

    int runs = 0, bad = 0;
    double secs = 0.0;
    auto check = [&](const char* what, int prog, int plan, const ScnRun& x, const ScnRun& y)
    {
        ++runs; secs += (double)x.out.size() / 2.0 / SR;
        const std::string d = scnDiff(x, y);
        const bool ok = d.empty() && x.waitedOk && y.waitedOk;
        if (!ok) { ++bad; printf("DIFF %s program %d (%s) plan %d: %s\n", what, prog, pname[prog].c_str(), plan, !x.waitedOk || !y.waitedOk ? "a worker job never came" : d.c_str()); }
        if (verbose)
            for (size_t m = 0; m < x.notes.size(); ++m) printf("  %s %d plan %d  %-10s %s\n", what, prog, plan, x.marks[m].c_str(), x.notes[m].c_str());
        fflush(stdout);
    };
    for (int plan : plans)
        for (int p : progs)
        {
            ScnRun x(fa, plan, (uint32_t)p), y(fb, plan, (uint32_t)p); x.verbose = verbose;
            scnPlay(x, p, np); scnPlay(y, p, np);
            check("script", p, plan, x, y);
        }
    // The looper and DUO: three programs of different families.
    const int extra[3] = {0, np / 3, (2 * np) / 3};
    for (int plan : (onlyPlan >= 0 ? std::vector<int>{onlyPlan} : std::vector<int>{0, 1, 2}))
        for (int p : extra)
        {
            { ScnRun x(fa, plan, 1000u + (uint32_t)p), y(fb, plan, 1000u + (uint32_t)p); x.verbose = verbose; scnLoop(x, p); scnLoop(y, p); check("loop", p, plan, x, y); }
            { ScnRun x(fa, plan, 2000u + (uint32_t)p), y(fb, plan, 2000u + (uint32_t)p); x.verbose = verbose; scnDuo(x, p); scnDuo(y, p); check("duo", p, plan, x, y); }
        }
    if (bad) printf("RESULT FAIL (%d of %d runs differ)\n", bad, runs);
    else printf("RESULT PASS: %d runs (%zu programs x %zu block plans + looper / DUO, %.0f s of audio each side) bit-identical: audio, parameters, chunks\n",
                runs, progs.size(), plans.size(), secs);
    return bad ? 1 : 0;
}
