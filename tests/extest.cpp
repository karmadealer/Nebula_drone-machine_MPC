// 1.76 harness: the modulation examples (Example / Example In / KEEP, NebulaExample.h) and the Volume destination.
//
//   extest <nebula.dll> [<1.75 nebula_ref175.dll> | -] [levels]
//
// (1) parameters, a new instance; (2) every factory program x every example: it lands in a free slot (1-6) and a free
// LFO, everything else keeps every bit, slots 7 / 8 too; OFF puts back every bit; no room is said; (3) audible on every
// family and no level jump (levels: the table of all programs); (4) KEEP, a second example, MUTATE, scenes, program
// changes, Morph, Seamless; (5) save / restore with the example on, then OFF; 1.75 projects and scenes; (6) no clicks;
// the same output for every block size; DUO: only the SOLO moves; (7) the Volume destination.
#include "nebharness.h"
#include <functional>

static int iEx, iIn, iKeep, iM, iL, iSy, nP;
static const int kD = 64, kS = 16;   // 1.80: 64 destinations
static void tap(Inst& a, int e) { a.set(iEx, chN(e, 9)); }
static int ex(Inst& a) { return (int)std::lround(a.get(iEx) * 8.0f); }
static int in(Inst& a) { return (int)std::lround(a.get(iIn) * 7.0f); }
static std::vector<float> all(Inst& a) { std::vector<float> v; for (int i = 0; i < nP; ++i) v.push_back(a.get(i)); return v; }
static int idx(float v, int n) { return (int)std::lround(v * (float)(n - 1)); }
static int byName(Inst& a, const char* nm) { for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == nm) return p; return -1; }
static int sec(double s) { return (int)(s * SR) / B * B; }
typedef std::vector<float> V;

static double lev(const V& a, const V& b, size_t f, size_t n)
{ double e = 1e-12; for (size_t i = f; i < f + n && i < a.size(); ++i) e += (double)a[i] * a[i] + (double)b[i] * b[i]; return 10.0 * std::log10(e / (double)n); }
static V high(const V& x)   // one-pole high-pass at 1.2 kHz, twice
{
    V y = x; const float c = 1.0f - std::exp(-6.2832f * 1200.0f / (float)SR);
    for (int p = 0; p < 2; ++p) { float s = 0; for (auto& v : y) { s += c * (v - s); v -= s; } }
    return y;
}
// 10..90 % range of a track
static double range(std::vector<double> d) { std::sort(d.begin(), d.end()); return d[d.size() * 9 / 10] - d[d.size() / 10]; }

struct Heard { double move, mean, peak; };
// What example e does to L / R against the same sound without it, from sample f on.
static Heard hear(int e, const V& L, const V& R, const V& l, const V& r, size_t f)
{
    const size_t w = (size_t)(SR * ((e == 5 || e == 7 || e == 8) ? 0.03 : 0.1));
    std::vector<double> d;
    double res = 1e-12, ref = 1e-12;
    const V hL = high(L), hR = high(R), hl = high(l), hr = high(r);
    for (size_t i = f; i + w < L.size(); i += w)
    {
        if (e == 2) d.push_back(lev(hL, hR, i, w) - lev(hl, hr, i, w));
        else if (e == 3) d.push_back((lev(L, L, i, w) - lev(R, R, i, w)) - (lev(l, l, i, w) - lev(r, r, i, w)));
        else d.push_back(lev(L, R, i, w) - lev(l, r, i, w));
        if (e == 4 || e == 6) for (size_t k = i; k < i + w; ++k) { res += (double)(L[k] - l[k]) * (L[k] - l[k]); ref += (double)l[k] * l[k]; }
    }
    Heard h;
    h.move = e == 4 || e == 6 ? 10.0 * std::log10(res / ref) + 20.0 : range(d);   // pitch: the difference signal, 20 = as loud as the sound
    h.mean = lev(L, R, f, L.size() - f) - lev(l, r, f, l.size() - f);
    h.peak = 20.0 * std::log10((std::max(peak(L, f), peak(R, f)) + 1e-9) / (std::max(peak(l, f), peak(r, f)) + 1e-9));
    return h;
}

static void levels()
{
    static const char* const nm[9] = {"", "Breath", "Wave", "Sway", "Drift", "Tremolo", "Vibrato", "Flicker", "Pulse"};
    static const double need[9] = {0, 4, 4, 4, 10, 2.5, 10, 3, 3};
    int weak[9] = {}, loud[9] = {}, n = 0; std::vector<double> mv[9], me[9], pk[9];
    Inst nameI;
    for (int p = 0; p < nameI.numPrograms(); ++p)
    {
        Inst b; b.prog(p); b.run(B); b.chord(); b.run(sec(6)); V l, r; b.render(sec(16), l, r);
        if (lev(l, r, 0, l.size()) < -60) continue;
        ++n;
        std::string line;
        for (int e = 1; e <= 8; ++e)
        {
            Inst a; a.prog(p); a.run(B); a.chord(); a.run(sec(6)); tap(a, e); V L, R; a.render(sec(16), L, R);
            if (in(a) == 7) continue;
            const Heard h = hear(e, L, R, l, r, (size_t)sec(0.5));
            mv[e].push_back(h.move); me[e].push_back(h.mean); pk[e].push_back(h.peak);
            char t[80];
            if (h.move < need[e]) { ++weak[e]; snprintf(t, sizeof t, " %s %.1f", nm[e], h.move); line += t; }
            if (std::fabs(h.mean) > 2.0) { ++loud[e]; snprintf(t, sizeof t, " %s LEVEL %+.1f", nm[e], h.mean); line += t; }
        }
        if (!line.empty()) printf("%-26s%s\n", nameI.progName(p).c_str(), line.c_str());
        fflush(stdout);
    }
    auto q = [](std::vector<double> v, double f) { std::sort(v.begin(), v.end()); return v[(size_t)(f * (double)(v.size() - 1))]; };
    for (int e = 1; e <= 8; ++e)
        printf("%-8s move p10 %.1f median %.1f | mean level %+.1f..%+.1f (median %+.1f) | peak median %+.1f max %+.1f | weak %d, level off %d of %d\n", nm[e],
               q(mv[e], .1), q(mv[e], .5), q(me[e], 0), q(me[e], 1), q(me[e], .5), q(pk[e], .5), q(pk[e], 1), weak[e], loud[e], n);
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "extest <nebula.dll> [<1.75 nebula_ref175.dll> | -] [levels]");
    iEx = P("Example"); iIn = P("Example In"); iKeep = P("KEEP"); iM = P("Mod1 Src"); iL = P("LFO1 Shape"); iSy = P("LFO1 Sync"); nP = numParams();
    if (argc > 3) { levels(); return 0; }
    const int sound = iEx;   // every parameter before Example
    auto same = [&](const V& a, const V& b, int n) { for (int i = 0; i < n; ++i) if (a[i] != b[i]) { printf("      parameter %d: %g / %g\n", i, a[i], b[i]); return false; } return true; };
    {
        Inst a; a.run(B);
        CHECK(iEx == 436 && iIn == 437 && iKeep == 438 && nP >= 439 && ex(a) == 0 && in(a) == 0, "parameters 436-438; a new instance has no example");
    }
    {
        int badPut = 0, badOff = 0, badXy = 0, none = 0, n = 0; std::string noneName;
        Inst a;
        for (int p = 0; p < a.numPrograms(); ++p)
            for (int e = 1; e <= 8; ++e)
            {
                a.prog(p); a.run(B);
                const V was = all(a);
                tap(a, e); a.run(B);
                const V now = all(a);
                for (int i = iM + 18; i < iM + 24; ++i) badXy += now[i] != was[i];
                if (in(a) == 7)
                {
                    if (e == 1) { ++none; noneName = a.progName(p); }
                    badPut += !same(was, now, sound) || ex(a) != 0;
                    continue;
                }
                ++n;
                const int s = in(a), l = idx(now[iM + 3 * (s - 1)], kS) - 1;
                bool ok = s >= 1 && s <= 6 && ex(a) == e && l >= 0 && l < 4 && was[iM + 3 * (s - 1)] == 0.0f && was[iM + 3 * (s - 1) + 1] == 0.0f;
                for (int m = 0; ok && m < 8; ++m) ok = idx(was[iM + 3 * m], kS) != l + 1;   // the LFO was free
                for (int i = 0; ok && i < sound; ++i)
                {
                    const bool mine = (i >= iM + 3 * (s - 1) && i < iM + 3 * s) || i == iL + 2 * l || i == iL + 2 * l + 1 || i == iSy + 2 * l || i == iSy + 2 * l + 1;
                    ok = mine || was[i] == now[i];
                }
                badPut += !ok;
                if (e % 2) { tap(a, e % 8 + 1); a.run(B); badOff += in(a) != s; }   // straight to another example
                a.set(iM + 3 * (s - 1) + 2, 0.7f); a.set(iL + 2 * l + 1, 0.9f);       // the player turns Depth and Rate
                tap(a, 0); a.run(B);
                badOff += !same(was, all(a), nP);
            }
        printf("      no room: %d program(s) (%s)\n", none, noneName.c_str());
        CHECK(badPut == 0 && n > 1500, "201 programs x 8: a free slot 1-6 and a free LFO, nothing else moves");
        CHECK(badXy == 0, "slots 7 and 8 (the XY pad) keep every bit on every program");
        CHECK(badOff == 0, "OFF puts back every bit, also after another example and turned knobs");
        CHECK(none == 1 && noneName == "MOV Tidal Pulse", "no room is said, and nothing changes");
    }
    for (int p : {0, 11, 60, 170})
    {   // nothing tapped, or tapped and taken off long ago: the sound is the same (parameters; the tail of the glide is gone)
        Inst a, b; a.prog(p); b.prog(p); a.run(B); b.run(B);
        tap(a, 2); a.run(B); b.run(B); tap(a, 0); a.run(sec(30)); b.run(sec(30));
        a.chord(); b.chord(); V L, R, l, r; a.render(sec(4), L, R); b.render(sec(4), l, r);
        CHECK(L == l && R == r, "tapped and taken off before playing: bit for bit the sound without it");
    }
    {
        Inst a; a.run(B); tap(a, 1); a.run(B); const int s1 = in(a);
        a.set(iKeep, 1.0f); a.run(B);
        const bool kept = ex(a) == 0 && in(a) == 0 && a.get(iKeep) == 0.0f && idx(a.get(iM + 3 * (s1 - 1) + 1), kD) == 56;
        const V k = all(a);
        tap(a, 3); a.run(B); const int s2 = in(a);
        tap(a, 0); a.run(B);
        CHECK(kept && s2 != s1 && s2 >= 1 && same(k, all(a), nP), "KEEP: the movement stays, a second example takes another slot, OFF leaves the kept one");
        int got = 0; for (int e = 1; e <= 8; ++e) { tap(a, e); a.run(B); if (in(a) == 7) break; ++got; a.set(iKeep, 1.0f); a.run(B); }
        CHECK(got == 3 && in(a) == 7 && ex(a) == 0, "four kept: the LFOs are used up, no room is said");
        a.set(iIn, 0.3f); CHECK(in(a) == 7, "Example In only shows");
    }
    {
        const int iMut = P("MUTATE"), iBack = P("MUT BACK"), iStore = P("STORE"), iScene = P("Scene"), iSeam = P("Seamless"), iGl = P("Scene Glide");
        Inst a; a.run(B); const V was = all(a);
        tap(a, 2); a.run(B); a.set(iMut, 1.0f); a.run(B);
        const bool off = ex(a) == 0 && in(a) == 0;
        a.set(iBack, 1.0f); a.run(B);
        V now = all(a); now[iMut] = was[iMut]; now[iBack] = was[iBack];
        bool back = true; for (int i = 0; i < sound; ++i) back = back && std::fabs(now[i] - was[i]) < 1e-6f;
        CHECK(off && back, "MUTATE takes the example off first; MUT BACK gives the sound before both");
        Inst c; c.run(B); c.set(iGl, 0.0f); tap(c, 2); c.run(B); const int s = in(c);
        c.set(iStore, 1.0f); c.set(iScene, chN(1, 9)); c.run(B); tap(c, 0); c.run(B);
        c.set(iScene, 0.0f); c.set(iScene, chN(1, 9)); c.run(sec(0.5));
        CHECK(ex(c) == 0 && in(c) == 0 && idx(c.get(iM + 3 * (s - 1) + 1), kD) == 3, "a scene stored with an example plays it, as its own");
        Inst d; d.run(B); tap(d, 1); d.run(B); d.prog(40); d.run(B);
        Inst r; r.run(B); r.prog(40); r.run(B);
        CHECK(same(all(d), all(r), nP), "another program: its own values, no example");
        d.set(iSeam, std::sqrt(2.0f / 30.0f)); d.run(B); r.set(iSeam, d.get(iSeam)); r.run(B);
        d.prog(90); r.prog(90); d.run(sec(0.5)); r.run(sec(0.5)); tap(d, 2); d.run(sec(0.5)); r.run(sec(0.5));
        const bool waits = in(d) == 0;
        d.run(sec(2)); r.run(sec(2)); const int at = in(d);
        tap(d, 0); d.run(B); r.run(B);
        CHECK(waits && at >= 1 && at <= 6 && same(all(d), all(r), nP), "Seamless: a tap during the glide waits for its end; OFF gives the program");
        Inst m; m.run(B); m.prog(30); m.set(P("Morph Target"), 0.5f); m.set(P("Morph"), 1.0f); m.run(B); m.chord(); m.run(sec(4)); V l, rr, L, R;
        Inst q; q.run(B); q.prog(30); q.set(P("Morph Target"), 0.5f); q.set(P("Morph"), 1.0f); q.run(B); q.chord(); q.run(sec(4));
        tap(m, 5); m.render(sec(6), L, R); q.render(sec(6), l, rr);
        CHECK(hear(5, L, R, l, rr, (size_t)sec(1)).move > 5.0, "Morph 100 %: the example is still heard");
    }
    {
        Inst a; a.prog(25); a.run(B); const V was = all(a);
        tap(a, 7); a.run(B); a.chord(); a.run(sec(1)); a.midi(0xB0, 123, 0); a.run(B);
        const V on = all(a); auto c = a.chunk();
        Inst b; b.load(c); auto c1 = b.chunk(); b.run(B);
        bool kept = same(on, all(b), nP); auto c2 = b.chunk();
        const int turned = iM + 3 * (in(b) - 1) + 2;
        b.set(turned, 0.61f); tap(b, 7); b.run(B); kept = kept && b.get(turned) == 0.61f;   // the same value again: nothing
        Inst d; d.load(c1); d.run(B); Inst f; f.load(c2); f.run(B);
        tap(b, 0); b.run(B); tap(d, 0); d.run(B); tap(f, 0); f.run(B);
        CHECK(kept && same(was, all(b), nP) && same(was, all(d), nP) && same(was, all(f), nP), "a project keeps the example; OFF after loading puts back every bit");
        Inst g; g.run(B); auto plain = g.chunk(); tap(g, 2); g.run(B); g.load(plain); g.run(B * 2); tap(g, 0); g.run(B);
        Inst h; h.run(B);
        CHECK(same(all(g), all(h), sound) && ex(g) == 0 && in(g) == 0, "a project without one, opened over an example: no example, nothing put back by mistake");
    }
    if (g_ref)
    {
        Inst s(g_ref); s.prog(33); s.run(B);
        for (int k = 0; k < 4; ++k) { s.set(iM + 3 * k + 1, chN(54 - 13 * k, 64)); s.set(iM + 3 * k, chN(8 + k, 16)); s.set(iM + 3 * k + 2, 0.65f); }
        s.set(P("STORE"), 1.0f); s.set(P("Scene"), chN(2, 9)); s.run(B);
        auto c = s.chunk();
        Inst a; tap(a, 4); a.run(B); a.load(c); a.run(B * 2); Inst o(g_ref); o.load(c); o.run(B * 2);
        bool ok = ex(a) == 0 && in(a) == 0;
        for (int k = 0; k < 4; ++k) ok = ok && idx(a.get(iM + 3 * k + 1), 64) == 54 - 13 * k;
        Inst f; f.load(c); f.run(B * 2);
        V L, R, l, r; f.chord(); o.chord(); f.render(sec(3), L, R); o.render(sec(3), l, r);
        CHECK(ok && L == l && R == r, "a 1.75 project: no example, its destinations, bit for bit the sound");
        a.prog(0); a.set(P("Scene Glide"), 0.0f); a.run(B); a.set(P("Scene"), 0.0f); a.set(P("Scene"), chN(2, 9)); a.run(B * 4);
        ok = true; for (int k = 0; k < 4; ++k) ok = ok && idx(a.get(iM + 3 * k + 1), 64) == 54 - 13 * k;
        CHECK(ok, "its scene keeps the destinations (the list grew from 56 to 57)");
    }
    {   // clicks: the biggest second difference in the 40 ms after every on / off against the sound around it
        int bad = 0;
        for (int p : {0, 5, 12, 30, 60, 90, 130, 170, 175, 180})
        {
            std::vector<float> own;        // the program's own events at those moments (e = 0: no taps)
            for (int e = 0; e <= 8; ++e)
            {
                Inst a; a.prog(p); a.run(B); a.chord(); a.run(sec(5)); V L, R; std::vector<size_t> at;
                for (int k = 0; k < 6; ++k) { a.render(sec(0.7), L, R); at.push_back(L.size()); tap(a, k % 2 ? 0 : e); }
                a.render(sec(0.7), L, R);
                auto d2 = [&](size_t f, size_t t) { float m = 0; for (size_t i = f + 1; i + 1 < t && i + 1 < L.size(); ++i) m = std::max(m, std::fabs(L[i + 1] - 2 * L[i] + L[i - 1])); return m; };
                const size_t w = (size_t)(0.04 * SR);
                for (const size_t& t : at)
                {
                    float around = 0; for (size_t q = t > 8 * w ? t - 8 * w : 1; q < t + 8 * w; q += w) if (q + w <= t || q >= t + w) around = std::max(around, d2(q, q + w));
                    const float ratio = d2(t - 2, t + w) / (around + 5e-5f);
                    if (e == 0) { own.push_back(ratio); continue; }
                    if (ratio > std::max(2.0f, 1.25f * own[&t - &at[0]])) { ++bad; printf("      click? program %d example %d at %.2f s: %.5f / %.5f\n", p, e, (double)t / SR, d2(t - 2, t + w), around); }
                }
            }
        }
        CHECK(bad == 0, "no click at 480 taps");
    }
    {
        V o[3][2]; const int bs[3] = {128, 64, 512};
        for (int k = 0; k < 3; ++k)
        {
            Inst a; a.prog(0); a.run(512); a.chord();   // a program that is block-size invariant by itself
            a.render(512 * 100, o[k][0], o[k][1], bs[k]); tap(a, 1); a.render(512 * 200, o[k][0], o[k][1], bs[k]);
            tap(a, 5); a.render(512 * 100, o[k][0], o[k][1], bs[k]); tap(a, 0); a.render(512 * 100, o[k][0], o[k][1], bs[k]);
        }
        CHECK(o[0][0] == o[1][0] && o[0][0] == o[2][0] && o[0][1] == o[2][1], "the same output for blocks of 64, 128 and 512");
    }
    {   // DUO: with the SOLO silent the BED plays on untouched
        const int iDuo = P("DUO");
        auto duo = [&](int e, V& L, V& R)
        {
            Inst a; a.run(B); a.set(iDuo, 1.0f);
            for (int k = 0; k < 200 && a.textNow(iDuo) != "On"; ++k) { a.run(B); Sleep(10); }
            a.run(B);
            auto c = a.chunk(); Inst b; b.load(c); b.run(sec(4));
            if (e) tap(b, e);
            b.render(sec(4), L, R);
        };
        V l, r, L, R; duo(0, l, r); bool ok = peak(l) > 0.001f;
        for (int e : {1, 2, 5}) { L.clear(); R.clear(); duo(e, L, R); ok = ok && L == l && R == r; }
        CHECK(ok, "DUO: an example moves the SOLO only, the BED is bit for bit the same");
    }
    {
        const int d = P("Mac1 Dest A"), amt = P("Mac1 Amt A"), mac = P("Macro 1");
        V L, R; Inst a; a.run(B); a.set(d, chN(56, kD)); a.set(amt, 0.0f); a.chord(); a.render(sec(5), L, R);
        a.set(mac, 1.0f); a.render(sec(2), L, R);
        CHECK(a.textNow(d) == "Volume" && peak(L, L.size() - (size_t)sec(0.5)) < 1e-5f, "a macro on Volume at -100 % fades the whole sound to silence");
        a.set(amt, 1.0f); L.clear(); R.clear(); a.render(sec(4), L, R);
        CHECK(finite(L) && peak(L) <= 1.0f && peak(L) > 0.05f, "at +100 % it is louder, the limiter holds");
    }
    return finish();
}
