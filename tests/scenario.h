// scenario.h - the scripted performance of scenregress / stateregress (refactor safety net, R0).
//
// One Nebula instance (any DLL) is played through a fixed script that reaches the parts of the engine a
// plain "program + chord" render does not: MIDI expression (bend, wheel, pressure), HOLD and RELEASE, the
// XY pad, scenes (store, tap, glide), JOURNEY, transport + bar Quantize, MUTATE / MUT BACK / MUT FWD,
// the layers (Water, Stars, Cosmos, City, Grain, Strings, Texture) and their mutes, Program Morph, the
// rhythm section, Horizon + COLLAPSE, Swell In / FADE OUT / Safety, Seamless program change, Set List,
// seeded random parameter jumps; optionally the looper (Loop + LOOP REC) and DUO (second engine, EDIT).
// Everything is deterministic for a given (program, block plan, seed): the block sizes come from a seeded
// generator, nothing reads the wall clock (CPU Guard stays Off) and the two jobs that run on the looper's
// worker thread (the take buffer, DUO's resting engine) are waited for without rendering, so both builds
// see them ready at the same sample.
//
// A Run collects the audio (both channels, every block), and at each checkpoint every parameter's
// normalised value and the project chunk; two builds that play the same script must agree on all three
// bit for bit. Header-only, needs nebharness.h first.
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct ScnRun
{
    Inst a;
    int plan;                       // 0: blocks of 128, 1: 37, 2: seeded random 1..512
    uint32_t rs;                    // block-size generator
    std::vector<float> out;         // L then R of every block, in order
    std::vector<float> vals;        // every parameter's value at each checkpoint
    std::vector<unsigned char> chunks;   // the project chunk at each checkpoint (length-prefixed)
    std::vector<std::string> marks;      // checkpoint names (for the report)
    std::vector<size_t> markAt;          // out.size() at each checkpoint
    std::vector<std::string> notes;      // verbose: what each checkpoint shows (status texts, level)
    bool verbose = false;
    bool waitedOk = true;           // the worker jobs came within their time

    ScnRun(MainFn fn, int pl, uint32_t seed) : a(fn), plan(pl), rs(0x9E3779B9u ^ (seed * 2654435761u)) {}

    int next()
    {
        if (plan == 0) return 128;
        if (plan == 1) return 37;
        rs = rs * 1664525u + 1013904223u;
        return 1 + (int)((rs >> 8) % 512u);
    }
    void sec(double s)
    {
        const int frames = (int)(s * SR);
        std::vector<float> L, R;
        for (int done = 0; done < frames; )
        {
            const int n = std::min(next(), frames - done);
            L.clear(); R.clear();
            a.render(n, L, R, n);
            out.insert(out.end(), L.begin(), L.end());
            out.insert(out.end(), R.begin(), R.end());
            done += n;
        }
    }
    int idx(const char* name)
    {
        const int i = a.findParam(name);
        if (i < 0) { printf("parameter %s not found\n", name); std::exit(2); }
        return i;
    }
    void S(const char* name, float v) { a.set(idx(name), v); }
    void press(const char* name) { const int i = idx(name); a.set(i, a.get(i) > 0.5f ? 0.0f : 1.0f); }   // a press = a change
    void tap(const char* name, int k, int n) { S(name, chN(k, n)); }
    void note(int k, int vel) { a.midi(0x90, (unsigned char)k, (unsigned char)vel); }
    void off(int k) { a.midi(0x80, (unsigned char)k, 0); }
    void mark(const char* name)
    {
        marks.push_back(name); markAt.push_back(out.size());
        for (int i = 0; i < a.e->numParams; ++i) vals.push_back(a.get(i));
        const auto c = a.chunk();
        const uint32_t n = (uint32_t)c.size();
        chunks.insert(chunks.end(), (const unsigned char*)&n, (const unsigned char*)&n + 4);
        chunks.insert(chunks.end(), c.begin(), c.end());
        if (verbose)
        {
            // segment level, parameters changed since the previous checkpoint, a few status texts
            const size_t from = markAt.size() > 1 ? markAt[markAt.size() - 2] : 0, to = out.size();
            double e2 = 0.0; for (size_t k = from; k < to; ++k) e2 += (double)out[k] * out[k];
            const size_t np = (size_t)a.e->numParams, base = vals.size() - np;
            int changed = 0;
            if (base >= np) for (size_t k = 0; k < np; ++k) changed += vals[base + k] != vals[base - np + k];
            std::string t = "level " + std::to_string((int)std::lround(10.0 * std::log10(e2 / (double)std::max<size_t>(1, to - from) + 1e-30)))
                + " dB, " + std::to_string(changed) + " params changed";
            for (const char* q : {"Scene", "JOURNEY", "HOLD", "Loop", "DUO", "EDIT", "Morph"})
                t += std::string(", ") + q + " " + a.textNow(idx(q));
            notes.push_back(t);
        }
    }
    // DUO's resting engine is made by the looper's worker after a block has asked for it.
    void waitDuo()
    {
        const int i = idx("DUO");
        for (int k = 0; k < 5000 && a.textNow(i) == "Loading"; ++k) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        if (a.textNow(i) == "Loading") waitedOk = false;
    }
};

// Parameters the random jumps leave alone: the ones driven by the wall clock (CPU Guard) or by the worker
// thread (looper, DUO and its BED), and Master (parameter 0, nudged by the host).
static bool scnJumpable(const std::string& n)
{
    static const char* const kSkip[] = {"Master", "CPU Guard", "Loop", "LOOP REC", "Loop Bars", "Loop Speed", "Loop Rev",
        "Loop Level", "Loop Grain", "DUO", "DUO Chords", "DUO Split", "DUO Pair", "DUO View", "SET AS BED", "EDIT",
        "NEW CHORD", "Chords By", "Sound For", "Example", "Example In", "BED Chord", "BED Volume", "BED Octave",
        "BED Sound", "Pedal", "Chord Glide", "Drama", "Make Room", "Progression", "Chord Bars", "KEEP"};
    for (const char* s : kSkip) if (n == s) return false;
    return true;
}

// The main script (about 40 s): program prog, then everything in turn; np = the number of programs.
static void scnPlay(ScnRun& r, int prog, int np)
{
    Inst& a = r.a;
    a.playing = false; a.ppq = 0.0; a.bpm = 120.0;
    a.prog(prog);
    r.mark("program");
    // (1) chord, expression
    r.note(48, 100); r.note(55, 96); r.note(64, 104);
    r.sec(1.0);
    a.midi(0xE0, 0, 84); a.midi(0xB0, 1, 90); a.midi(0xD0, 70, 0);
    r.sec(0.8);
    a.midi(0xE0, 0, 64); a.midi(0xB0, 1, 0); a.midi(0xD0, 0, 0);
    r.sec(0.4);
    r.mark("expression");
    // (2) HOLD: the chord stays, two notes added and let go
    r.S("HOLD", 1.0f);
    r.off(48); r.off(55); r.off(64);
    r.sec(0.5);
    r.note(67, 80); r.note(72, 70);
    r.sec(0.7);
    r.off(67); r.off(72);
    r.sec(0.3);
    r.mark("hold");
    // (3) XY pad moved like a finger, one value per 50 ms
    for (int k = 0; k <= 20; ++k) { r.S("XY X", 0.8f * (float)k / 20.0f); r.S("XY Y", 0.5f - 0.4f * (float)k / 20.0f); r.sec(0.05); }
    r.mark("xy");
    // (4) scenes: store two, glide between them, jump
    r.S("Scene Glide", 0.0f); r.S("STORE", 1.0f); r.tap("Scene", 1, 9); r.sec(0.1);
    r.S("Cutoff", 0.3f); r.S("Macro 1", 0.7f); r.S("Rev Mix", 0.6f); r.S("XY X", 0.2f);
    r.S("STORE", 1.0f); r.tap("Scene", 2, 9); r.sec(0.1);
    r.S("Scene Glide", std::sqrt(1.5f / 60.0f)); r.tap("Scene", 1, 9); r.sec(2.0);
    r.tap("Scene", 2, 9); r.sec(0.8);
    r.S("Scene Glide", 0.0f); r.tap("Scene", 1, 9); r.sec(0.3);
    r.mark("scenes");
    // (5) JOURNEY over the two scenes (shortest legs), stopped by hand
    r.S("Leg1 Time", 0.0f); r.S("Leg2 Time", 0.0f); r.S("Leg1 Curve", 0.6f);
    r.S("JOURNEY", 1.0f); r.sec(3.0); r.S("JOURNEY", 0.0f); r.sec(0.2);
    r.mark("journey");
    // (6) transport at 118 BPM, bar Quantize: a scene tap and MUTATE wait for the bar line; MUT BACK / FWD
    a.playing = true; a.ppq = 0.0; a.bpm = 118.0;
    r.S("Quantize", chN(1, 5)); r.S("Mutate Amt", 0.6f);
    r.sec(0.3); r.tap("Scene", 2, 9); r.sec(1.0);
    r.press("MUTATE"); r.sec(2.5);
    r.S("Mutate Harm", 1.0f); r.press("MUTATE"); r.sec(2.2);
    r.press("MUT BACK"); r.sec(0.5); r.press("MUT FWD"); r.sec(0.5);
    r.S("Quantize", 0.0f);
    r.mark("mutate");
    // (7) every layer on, each mute in turn, all back
    r.S("WATER", 1.0f); r.S("CONSTELL", 1.0f); r.S("COSMOS", 1.0f); r.S("CITY", 1.0f);
    r.S("Grain Mix", 0.4f); r.S("Str Mix", 0.4f); r.S("Tex Mix", 0.3f); r.S("Mute Fade", 0.1f);
    r.sec(1.5);
    static const char* const kMutes[] = {"Mute Water", "Mute Stars", "Mute Grain", "Mute Strings", "Mute Texture", "Mute Cosmos", "Mute City"};
    for (const char* m : kMutes) { r.S(m, 1.0f); r.sec(0.4); }
    for (const char* m : kMutes) r.S(m, 0.0f);
    r.sec(0.8);
    r.mark("layers");
    // (8) Program Morph half way to another program, back
    r.S("Morph Target", 0.37f); r.S("Morph", 0.6f); r.sec(1.5); r.S("Morph", 0.0f); r.sec(0.5);
    r.mark("morph");
    // (9) rhythm section
    r.S("Step Gate", 1.0f); r.S("Arp Pattern", 0.3f); r.S("Euc Stars", 0.5f); r.S("Duck", 0.6f); r.S("Ratchet", 0.4f);
    r.sec(1.5);
    r.S("Step Gate", 0.0f); r.S("Duck", 0.0f);
    r.mark("rhythm");
    // (10) Horizon + COLLAPSE, Swell In, FADE OUT and back, Safety
    r.S("Horizon", 0.5f); r.press("COLLAPSE"); r.sec(1.2);
    r.S("Safety", 1.0f); r.S("Fade Time", 0.0f); r.S("FADE OUT", 1.0f); r.sec(0.8); r.S("FADE OUT", 0.0f); r.sec(0.6);
    r.S("Swell In", 0.3f); r.sec(0.6);
    r.mark("fade");
    // (11) Seamless program change while the chord is held, then a Set List favourite
    r.note(50, 90); r.note(57, 90);
    r.S("Seamless", std::sqrt(2.0f / 30.0f)); a.prog((prog + 37) % np); r.sec(2.0);
    r.tap("Set List", 3, 9); r.sec(1.0);
    r.mark("seamless");
    // (12) seeded random parameter jumps, one every 120 ms
    {
        std::vector<int> pool;
        for (int i = 0; i < a.e->numParams; ++i)
        {
            char b[256] = {}; a.e->dispatcher(a.e, effGetParamName, i, 0, b, 0);
            if (scnJumpable(b)) pool.push_back(i);
        }
        uint32_t g = 0x51ED270Bu + (uint32_t)prog * 7919u;
        for (int j = 0; j < 24; ++j)
        {
            g = g * 1664525u + 1013904223u; const int i = pool[(g >> 8) % pool.size()];
            g = g * 1664525u + 1013904223u; a.set(i, (float)((g >> 8) & 0xFFFF) / 65535.0f);
            r.sec(0.12);
        }
    }
    r.mark("jumps");
    // (13) release everything, tail
    r.S("HOLD", 0.0f); r.press("RELEASE");
    r.off(50); r.off(57);
    r.sec(2.5);
    r.mark("tail");
}

// The looper: a take recorded over a bar line and played back.
static void scnLoop(ScnRun& r, int prog)
{
    Inst& a = r.a;
    a.playing = true; a.ppq = 0.0; a.bpm = 120.0;
    a.prog(prog);
    r.S("Loop Bars", 0.0f);
    r.S("Loop", 1.0f);           // waits for the take buffer (nebharness Inst::set)
    if (a.waitLoop() < 0.0) r.waitedOk = false;
    r.note(52, 100); r.note(59, 100); r.note(64, 100);
    r.sec(0.5);
    r.S("LOOP REC", 1.0f);
    r.sec(3.0);
    r.off(52); r.off(59); r.off(64);
    r.S("LOOP REC", 0.0f);
    r.sec(3.0);
    r.mark("loop take");
    r.S("Loop Rev", 1.0f); r.S("Loop Speed", 0.3f); r.S("Loop Grain", 0.5f); r.sec(2.0);
    r.mark("loop play");
}

// DUO: the resting engine made while playing, both hands, EDIT to the BED and back, off.
static void scnDuo(ScnRun& r, int prog)
{
    Inst& a = r.a;
    a.playing = true; a.ppq = 0.0; a.bpm = 100.0;
    a.prog(prog);
    r.tap("Chords By", 1, 4);
    r.S("BED Sound", 0.0f);
    r.S("DUO", 1.0f);
    r.sec(128.0 / SR);           // one block asks for the BED
    r.waitDuo();
    r.sec(0.2);
    r.note(40, 100); r.note(47, 100); r.note(52, 100);   // left hand: the BED's chord
    r.sec(1.0);
    r.note(72, 90);                                       // right hand: the SOLO
    r.sec(1.5);
    r.mark("duo on");
    r.S("EDIT", 1.0f); std::this_thread::sleep_for(std::chrono::milliseconds(150)); r.sec(0.3);
    r.S("Cutoff", 0.3f); r.S("Rev Mix", 0.7f); r.sec(1.0);
    r.mark("duo bed edited");
    r.S("EDIT", 0.0f); std::this_thread::sleep_for(std::chrono::milliseconds(150)); r.sec(0.5);
    r.off(72); r.off(40); r.off(47); r.off(52);
    r.note(43, 100); r.note(50, 100); r.note(55, 100);
    r.sec(1.5);
    r.mark("duo edit");
    r.S("DUO", 0.0f); r.sec(1.5);
    r.off(43); r.off(50); r.off(55);
    r.sec(1.0);
    r.mark("duo off");
}

// First difference between two runs ("" = identical).
static std::string scnDiff(const ScnRun& x, const ScnRun& y)
{
    if (x.out.size() != y.out.size()) return "audio length";
    for (size_t m = 0; m < x.marks.size(); ++m)
    {
        const size_t from = m ? x.markAt[m - 1] : 0, to = x.markAt[m];
        if (std::memcmp(x.out.data() + from, y.out.data() + from, (to - from) * 4)) return "audio before '" + x.marks[m] + "'";
    }
    if (x.out.size() > (x.markAt.empty() ? 0 : x.markAt.back())
        && std::memcmp(x.out.data() + x.markAt.back(), y.out.data() + x.markAt.back(), (x.out.size() - x.markAt.back()) * 4))
        return "audio at the end";
    if (x.vals.size() != y.vals.size() || std::memcmp(x.vals.data(), y.vals.data(), x.vals.size() * 4))
    {
        const size_t per = (size_t)x.a.e->numParams;
        for (size_t k = 0; k < std::min(x.vals.size(), y.vals.size()); ++k)
            if (std::memcmp(&x.vals[k], &y.vals[k], 4)) return "parameter " + std::to_string(k % per) + " at '" + x.marks[k / per] + "'";
        return "parameter count";
    }
    if (x.chunks != y.chunks) return "project chunk";
    return "";
}
