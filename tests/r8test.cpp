// r8test: the CPU Guard's timing on its own (engine refactor R8a). CpuGuard (NebulaCpuGuard.h) is included alone
// (it must need nothing else); a test port says which levels would cap anything, and the "measured" times are made
// up here: no plugin instance, no clock.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/r8test.cpp -o <tmp>/r8test.exe
//   r8test.exe
//
// Checks: not polymorphic; idle while Off and unthinned; no step before 0.5 s over the budget; one step after;
// a level that caps nothing is skipped; it never goes past kMax; under half the budget it steps back one level at a
// time, 4 s apart; a new setting starts unthinned; the back-off doubles when it has to thin again soon
// after a step back; shown() follows level(); follow() sets the level (DUO); setScale() scales the measured time.
#include "NebulaCpuGuard.h"   // must need nothing else

#include <cstdio>
#include <type_traits>

static_assert(!std::is_polymorphic<CpuGuard>::value, "no virtual in the audio path");

static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (!(c)) { ++fails; std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

struct Port
{
    bool caps[CpuGuard::kMax + 1] = {false, true, true, true, true};
    bool bites(int level) const { return caps[level]; }
};

static const float kSr = 44100.0f;
static const int kN = 441;   // 10 ms blocks
// Run blocks for `sec` seconds at `share` of the block time (setting s).
static void run(CpuGuard& g, Port& p, int s, float share, float sec)
{
    const double t = share * (double)kN / kSr;
    for (int i = 0; i < (int)(sec * 100.0f + 0.5f); ++i) g.update(p, s, t, kN, kSr);
}

// Run until the level changes (at most `max` seconds); the seconds it took.
static float untilChange(CpuGuard& g, Port& p, int s, float share, float max)
{
    const double t = share * (double)kN / kSr;
    const int l0 = g.level();
    int i = 0;
    for (; i < (int)(max * 100.0f) && g.level() == l0; ++i) g.update(p, s, t, kN, kSr);
    return (float)i * 0.01f;
}

int main()
{
    {
        CpuGuard g; Port p;
        CHECK(g.idle(0) && g.level() == 0 && g.shown() == 0, "a new guard is idle and unthinned");
        run(g, p, 2, 0.9f, 0.4f);   // 90 % against a 40 % budget, for 0.4 s
        CHECK(g.level() == 0 && !g.idle(0) && g.setting() == 2, "no step before 0.5 s (L%d)", g.level());
        run(g, p, 2, 0.9f, 0.2f);
        CHECK(g.level() == 1 && g.shown() == 1, "one step after 0.5 s over the budget (L%d)", g.level());
        run(g, p, 2, 0.9f, 10.0f);
        CHECK(g.level() == CpuGuard::kMax, "never past kMax (L%d)", g.level());
        untilChange(g, p, 2, 0.1f, 20.0f);
        CHECK(g.level() == CpuGuard::kMax - 1, "under half the budget: one step back (L%d)", g.level());
        const float t2 = untilChange(g, p, 2, 0.1f, 20.0f);
        CHECK(g.level() == CpuGuard::kMax - 2 && t2 > 3.98f && t2 < 4.03f, "one level at a time, 4 s apart (L%d, %.2f s)", g.level(), t2);
        run(g, p, 3, 0.1f, 0.01f);
        CHECK(g.level() == 0 && g.setting() == 3, "a new setting starts unthinned (L%d)", g.level());
        run(g, p, 0, 0.1f, 0.01f);
        CHECK(g.idle(0), "Off and unthinned: idle");
    }
    {   // a level that caps nothing is skipped
        CpuGuard g; Port p; p.caps[1] = p.caps[2] = false;
        run(g, p, 1, 0.9f, 0.6f);
        CHECK(g.level() == 3, "levels 1 and 2 cap nothing: straight to 3 (L%d)", g.level());
    }
    {   // nothing caps anything: it stays at level 0
        CpuGuard g; Port p; for (bool& c : p.caps) c = false;
        run(g, p, 3, 0.9f, 2.0f);
        CHECK(g.level() == 0, "no level caps anything: stays unthinned (L%d)", g.level());
    }
    {   // the back-off doubles when it thins again within 10 s of a step back
        CpuGuard g; Port p;
        untilChange(g, p, 2, 0.9f, 2.0f);                   // L1
        const float a = untilChange(g, p, 2, 0.1f, 20.0f);  // back to L0 after 4 s
        CHECK(g.level() == 0 && a > 3.98f && a < 4.03f, "back to L0 after 4 s (L%d, %.2f s)", g.level(), a);
        untilChange(g, p, 2, 0.9f, 2.0f);                   // L1 again, soon after: wait 8 s now
        const float w = untilChange(g, p, 2, 0.1f, 20.0f);
        CHECK(g.level() == 0 && w > 7.98f && w < 8.03f, "the back-off doubled: back to L0 after 8 s (L%d, %.2f s)", g.level(), w);
    }
    {   // setScale(): the same real time counts N times
        CpuGuard g; Port p; g.setScale(10.0f);
        run(g, p, 1, 0.07f, 0.6f);   // 7 % x 10 = 70 % against 60 %
        CHECK(g.level() == 1, "setScale(10): 7 %% counts as 70 %% (L%d)", g.level());
        g.follow(3);
        CHECK(g.level() == 3, "follow() sets the level (DUO's second engine)");
        g.reset();
        CHECK(g.level() == 0 && g.setting() == 0 && g.shown() == 0, "reset(): unthinned, no setting");
    }
    std::printf("%s: %d checks, %d failed\n", fails ? "FAIL" : "PASS", checks, fails);
    return fails ? 1 : 0;
}
