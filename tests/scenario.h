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

// 1.79: REGRESS_SKIP=id,id,... (a parameter appended since the reference, or one whose saved value is meant to
// differ): project chunks are recorded and compared without these parameters' entries, and a checkpoint records
// only the first g_scnParams values (the reference's count; -1 = all).
static std::vector<std::string> g_skip;
static int g_scnParams = -1;
static void scnSkipFromEnv()
{
    const char* sk = std::getenv("REGRESS_SKIP");
    if (sk == nullptr) return;
    std::string id;
    for (const char* q = sk;; ++q) { if (*q == ',' || *q == 0) { if (!id.empty()) g_skip.push_back(id); id.clear(); if (!*q) break; } else id += *q; }
    printf("chunks compared without:"); for (const auto& i : g_skip) printf(" %s", i.c_str()); printf("\n");
}
// 1.80: REGRESS_DEST=r,n (the reference's and the new build's destination counts, e.g. 57,64; needs
// REGRESS_SCENE_PARAMS = the reference's parameter count). A longer destination list moves every destination's
// normalised value (choice k is k/(r-1) in the reference, k/(n-1) in the new build), so the destination parameters
// (ids with "dst", names with " Dest") are compared as choice numbers: in the chunk's entries (normalised := plain),
// the scene blocks, the checkpoint values; the random jumps write choice round(v*(r-1)) to both builds.
static int g_destRef = 0, g_destNew = 0;
static std::vector<int> g_destIdx;                 // the destination parameters' indices (the same in both builds)
// 1.81: REGRESS_PROGS=r,n (the reference's and the new build's program counts, e.g. 201,209; needs REGRESS_SCENE_PARAMS):
// the program-list parameters (Morph Target, Fav 1-8, BED Sound: a choice over the program list) are compared as choice
// numbers exactly like REGRESS_DEST's destinations; the new build may have more programs (appended).
static int g_progRef = 0, g_progNew = 0;
static std::vector<int> g_progIdx;
static bool scnProgListId(const std::string& id) { return id == "morphtgt" || id == "bedprog" || (id.size() == 4 && id.compare(0, 3, "fav") == 0); }
// 1.81: REGRESS_BARS=r,n: Chord Bars (id duobars) compared as a choice too (1.81 appended Taps: 4 -> 5 choices).
static int g_barsRef = 0, g_barsNew = 0, g_barsIdx = -1;
static void scnProgsFromEnv(AEffect* e)
{
    const char* d = std::getenv("REGRESS_PROGS");
    if (d == nullptr || std::getenv("REGRESS_SCENE_PARAMS") == nullptr) return;
    g_progRef = std::atoi(d); const char* c = std::strchr(d, ','); g_progNew = c ? std::atoi(c + 1) : 0;
    if (g_progRef < 2 || g_progNew < 2) { g_progRef = g_progNew = 0; return; }
    for (int i = 0; i < e->numParams; ++i)
    {
        char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0);
        const std::string n = b;
        if (n == "Morph Target" || n == "BED Sound" || (n.size() == 5 && n.compare(0, 4, "Fav ") == 0)) g_progIdx.push_back(i);
    }
    printf("program lists compared as choices (%d / %d programs, %d parameters)\n", g_progRef, g_progNew, (int)g_progIdx.size());
}
static void scnDestFromEnv(AEffect* e)
{
    scnProgsFromEnv(e);
    if (const char* d = std::getenv("REGRESS_BARS"))
    {
        g_barsRef = std::atoi(d); const char* c = std::strchr(d, ','); g_barsNew = c ? std::atoi(c + 1) : 0;
        for (int i = 0; i < e->numParams; ++i) { char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0); if (!std::strcmp(b, "Chord Bars")) g_barsIdx = i; }
        if (g_barsRef < 2 || g_barsNew < 2 || g_barsIdx < 0) g_barsRef = g_barsNew = 0, g_barsIdx = -1;
        else printf("Chord Bars compared as a choice (%d / %d)\n", g_barsRef, g_barsNew);
    }
    const char* d = std::getenv("REGRESS_DEST");
    if (d == nullptr || std::getenv("REGRESS_SCENE_PARAMS") == nullptr) return;
    g_destRef = std::atoi(d); const char* c = std::strchr(d, ','); g_destNew = c ? std::atoi(c + 1) : 0;
    if (g_destRef < 2 || g_destNew < 2) { g_destRef = g_destNew = 0; return; }
    for (int i = 0; i < e->numParams; ++i)
    {
        char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0);
        if (std::strstr(b, " Dest")) g_destIdx.push_back(i);
    }
    printf("destinations compared as choices (%d / %d, %d parameters)\n", g_destRef, g_destNew, (int)g_destIdx.size());
}
// 1.80: REGRESS_SCHEMA=r,n: the NEBX state's schema word n (the new build's) is compared as r (the reference's).
static uint32_t scnSchemaFix(uint32_t w)
{
    const char* s = std::getenv("REGRESS_SCHEMA");
    if (s == nullptr) return w;
    const char* c = std::strchr(s, ',');
    return c && w == (uint32_t)std::atoi(c + 1) ? (uint32_t)std::atoi(s) : w;
}
static bool scnAnyList() { return g_destRef || g_progRef || g_barsRef; }
static bool scnIsProgList(int i) { return g_progRef && std::find(g_progIdx.begin(), g_progIdx.end(), i) != g_progIdx.end(); }
static bool scnIsDest(int i) { return (g_destRef && std::find(g_destIdx.begin(), g_destIdx.end(), i) != g_destIdx.end()) || scnIsProgList(i) || (g_barsRef && i == g_barsIdx); }
// The new build: more parameters than REGRESS_SCENE_PARAMS, or (1.81, the same count) REGRESS_PROGS' new program count.
static bool scnNewBuild(AEffect* e)
{
    const char* sp = std::getenv("REGRESS_SCENE_PARAMS");
    if (sp && e->numParams == std::atoi(sp) && g_progRef && g_progRef != g_progNew) return e->numPrograms == g_progNew;
    return !(sp && e->numParams <= std::atoi(sp));
}
// 1.81: the NEBX state's schema word is the new build's (REGRESS_SCHEMA r,n).
static bool scnNewSchema(const std::vector<unsigned char>& ex)
{
    const char* sv = std::getenv("REGRESS_SCHEMA"); const char* sc = sv ? std::strchr(sv, ',') : nullptr;
    if (sc == nullptr || ex.size() < 8 || std::memcmp(ex.data(), "NEBX", 4) != 0) return false;
    uint32_t w; std::memcpy(&w, ex.data() + 4, 4);
    return w == (uint32_t)std::atoi(sc + 1);
}
// The choice count of list parameter i (a destination or, 1.81, a program list) in the reference / the new build.
static int scnListN(int i, bool neu)
{
    if (g_barsRef && i == g_barsIdx) return neu ? g_barsNew : g_barsRef;
    return scnIsProgList(i) ? (neu ? g_progNew : g_progRef) : (neu ? g_destNew : g_destRef);
}
static float scnDestCanon(float v, int n) { return (float)std::lround(v * (float)(n - 1)); }
// The chunk ("MPCP", u32 version, u32 count, count x {u8 len, id, f32 plain, f32 normalised}, u32 n, n bytes of extra
// state (NEBX), then DUO's "NDUO" block with the BED's own chunk) without the entries of the REGRESS_SKIP ids.
// The scenes (NEBX v43 block: u8 1, u8 8, u16 count, 8 x {u8 stored, count x f32}) hold one value per parameter: with
// REGRESS_SCENE_PARAMS=m (the reference's count) a block of a later build (m < count <= m + 8; also a copy of one,
// which a build saves until it adopts a loaded project) keeps its first m values. Lengths are written again.
static std::vector<unsigned char> trimScenes(const std::vector<unsigned char>& ex)
{
    const char* sp = std::getenv("REGRESS_SCENE_PARAMS");
    const uint32_t m = sp ? (uint32_t)std::atoi(sp) : 0;
    if (m == 0) return ex;
    const bool neuSchema = scnNewSchema(ex);
    std::vector<unsigned char> fixed;
    size_t z = 0;
    while (z < ex.size())
    {
        const uint32_t cnt = z + 4 <= ex.size() ? (uint32_t)(ex[z + 2] | (ex[z + 3] << 8)) : 0;
        if (cnt >= (scnAnyList() ? m : m + 1) && cnt <= m + 8 && ex[z] == 1 && ex[z + 1] == 8)
        {
            size_t q = z + 4;
            std::vector<unsigned char> blk = {1, 8, (unsigned char)(m & 0xFF), (unsigned char)(m >> 8)};
            bool ok = true;
            for (int sc = 0; sc < 8 && ok; ++sc)
            {
                if (q >= ex.size()) { ok = false; break; }
                const unsigned char has = ex[q++];
                blk.push_back(has);
                if (has == 1)
                {
                    if (q + (size_t)cnt * 4 > ex.size()) { ok = false; break; }
                    blk.insert(blk.end(), ex.begin() + q, ex.begin() + q + (size_t)m * 4);
                    for (int i = 0; i < (int)m; ++i)
                        if (scnIsDest(i))
                        {
                            float f; std::memcpy(&f, &blk[blk.size() - (size_t)m * 4 + (size_t)i * 4], 4);
                            f = scnDestCanon(f, scnListN(i, cnt > m || neuSchema));
                            std::memcpy(&blk[blk.size() - (size_t)m * 4 + (size_t)i * 4], &f, 4);
                        }
                    q += (size_t)cnt * 4;
                }
            }
            if (ok) { fixed.insert(fixed.end(), blk.begin(), blk.end()); z = q; continue; }
        }
        fixed.push_back(ex[z++]);
    }
    return fixed;
}
// 1.80, with REGRESS_DEST: the MUTATE history (NEBX v20 block, schema 55 / 56 layout written by saveExtraState) holds
// normalised values; its destination entries are compared as choices, n by the state's own schema word (REGRESS_SCHEMA
// r,n: schema n = the new build's count, r = the reference's; any other schema = an older project's bytes, saved as
// loaded until a build adopts them: the same bytes in both, left as they are). Anything that does not parse is left.
static void canonHistory(std::vector<unsigned char>& ex)
{
    if (!scnAnyList() || ex.size() < 9 || std::memcmp(ex.data(), "NEBX", 4) != 0) return;
    const char* sv = std::getenv("REGRESS_SCHEMA"); const char* sc = sv ? std::strchr(sv, ',') : nullptr;
    if (sc == nullptr) return;
    uint32_t w; std::memcpy(&w, ex.data() + 4, 4);
    const int n = w == (uint32_t)std::atoi(sc + 1) ? 2 : w == (uint32_t)std::atoi(sv) ? 1 : 0;   // 2 new, 1 reference
    if (n == 0) return;
    size_t z = 8;
    auto need = [&](size_t k) { return z + k <= ex.size(); };
    if (!need(1)) return; z += 1 + 2 * (size_t)ex[z];                   // held notes
    if (!need(1 + 28 + 1) || ex[z] != 1) return; z += 1 + 28;           // live EvoState
    const bool cap = ex[z++] == 1; if (cap) z += 8 * 4;                 // captured EvoState + hash
    z += 2;                                                             // program
    if (!need(1) || ex[z] != 1) return; z += 1 + 20 * 4;                // ModState live + captured
    if (!need(1) || ex[z] != 1) return; z += 1 + 4 * 4;                 // star clocks
    if (!need(1) || ex[z] != 1) return; z += 1 + 4;                     // MUTATE counter
    if (!need(2) || ex[z] != 1) return; z += 2 + (size_t)ex[z + 1];     // Texture name
    if (!need(3) || ex[z] != 1) return;
    const int steps = ex[z + 1]; z += 3;
    for (int st = 0; st < steps; ++st)
    {
        if (!need(2)) return;
        const int cnt = ex[z] | (ex[z + 1] << 8); z += 2;
        for (int k = 0; k < cnt; ++k)
        {
            if (!need(10)) return;
            const int i = ex[z] | (ex[z + 1] << 8);
            if (scnIsDest(i))
                for (int h = 0; h < 2; ++h)
                { float f; std::memcpy(&f, &ex[z + 2 + 4 * h], 4); f = scnDestCanon(f, scnListN(i, n == 2)); std::memcpy(&ex[z + 2 + 4 * h], &f, 4); }
            z += 10;
        }
    }
}
static void putLen(std::vector<unsigned char>& out, size_t n) { const uint32_t v = (uint32_t)n; out.insert(out.end(), (const unsigned char*)&v, (const unsigned char*)&v + 4); }
static std::vector<unsigned char> stripChunk(const std::vector<unsigned char>& c)
{
    if ((g_skip.empty() && !scnAnyList() && !std::getenv("REGRESS_SCHEMA")) || c.size() < 12 || std::memcmp(c.data(), "MPCP", 4) != 0) return c;
    uint32_t n = 0; std::memcpy(&n, c.data() + 8, 4);
    std::vector<unsigned char> out(c.begin(), c.begin() + 12), body;
    size_t pos = 12; uint32_t kept = 0;
    for (uint32_t k = 0; k < n && pos < c.size(); ++k)
    {
        const size_t len = c[pos], end = pos + 1 + len + 8;
        if (end > c.size()) return c;
        const std::string id((const char*)c.data() + pos + 1, len);
        if (std::find(g_skip.begin(), g_skip.end(), id) == g_skip.end())
        {
            body.insert(body.end(), c.begin() + pos, c.begin() + end); ++kept;
            if ((g_destRef && id.find("dst") != std::string::npos) || (g_progRef && scnProgListId(id)) || (g_barsRef && id == "duobars")) std::memcpy(&body[body.size() - 4], &body[body.size() - 8], 4);   // normalised := plain
        }
        pos = end;
    }
    std::memcpy(out.data() + 8, &kept, 4);
    out.insert(out.end(), body.begin(), body.end());
    uint32_t el = 0;
    if (pos + 4 <= c.size()) std::memcpy(&el, c.data() + pos, 4);
    if (pos + 4 > c.size() || pos + 4 + el > c.size()) { out.insert(out.end(), c.begin() + pos, c.end()); return out; }
    std::vector<unsigned char> ex = trimScenes(std::vector<unsigned char>(c.begin() + pos + 4, c.begin() + pos + 4 + el));
    canonHistory(ex);
    if (ex.size() >= 8 && std::memcmp(ex.data(), "NEBX", 4) == 0)
    {   uint32_t w; std::memcpy(&w, ex.data() + 4, 4); w = scnSchemaFix(w); std::memcpy(ex.data() + 4, &w, 4); }
    putLen(out, ex.size());
    out.insert(out.end(), ex.begin(), ex.end());
    size_t t = pos + 4 + el;
    if (t + 9 <= c.size() && std::memcmp(c.data() + t, "NDUO", 4) == 0)
    {   // DUO: "NDUO", u32 1, u8 notes, notes x 2 bytes, u32 length, the BED's chunk
        size_t q = t + 8;
        q += 1 + 2 * (size_t)c[q];
        uint32_t bl = 0;
        if (q + 4 <= c.size()) std::memcpy(&bl, c.data() + q, 4);
        if (q + 4 <= c.size() && q + 4 + bl <= c.size())
        {
            out.insert(out.end(), c.begin() + t, c.begin() + q);
            const std::vector<unsigned char> bed = stripChunk(std::vector<unsigned char>(c.begin() + q + 4, c.begin() + q + 4 + bl));
            putLen(out, bed.size());
            out.insert(out.end(), bed.begin(), bed.end());
            t = q + 4 + bl;
        }
    }
    out.insert(out.end(), c.begin() + t, c.end());
    return out;
}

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
    void S(const char* name, float v)
    {
        const int i = idx(name);
        if (scnIsDest(i)) v = scnDestCanon(v, scnListN(i, false)) / (float)(scnListN(i, scnNewBuild(a.e)) - 1);   // the same choice
        a.set(i, v);
    }
    void press(const char* name) { const int i = idx(name); a.set(i, a.get(i) > 0.5f ? 0.0f : 1.0f); }   // a press = a change
    void tap(const char* name, int k, int n) { S(name, chN(k, n)); }
    void note(int k, int vel) { a.midi(0x90, (unsigned char)k, (unsigned char)vel); }
    void off(int k) { a.midi(0x80, (unsigned char)k, 0); }
    void mark(const char* name)
    {
        marks.push_back(name); markAt.push_back(out.size());
        const int nv = g_scnParams >= 0 ? std::min(g_scnParams, a.e->numParams) : a.e->numParams;
        for (int i = 0; i < nv; ++i) vals.push_back(scnIsDest(i) ? scnDestCanon(a.get(i), scnListN(i, scnNewBuild(a.e))) : a.get(i));
        const auto c = stripChunk(a.chunk());
        const uint32_t n = (uint32_t)c.size();
        chunks.insert(chunks.end(), (const unsigned char*)&n, (const unsigned char*)&n + 4);
        chunks.insert(chunks.end(), c.begin(), c.end());
        if (verbose)
        {
            // segment level, parameters changed since the previous checkpoint, a few status texts
            const size_t from = markAt.size() > 1 ? markAt[markAt.size() - 2] : 0, to = out.size();
            double e2 = 0.0; for (size_t k = from; k < to; ++k) e2 += (double)out[k] * out[k];
            const size_t np = (size_t)(g_scnParams >= 0 ? std::min(g_scnParams, a.e->numParams) : a.e->numParams), base = vals.size() - np;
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
        "BED Sound", "Pedal", "Chord Glide", "Drama", "Make Room", "Progression", "Chord Bars", "KEEP",
        "Chord Pad",    // 1.79 (appended last: the pool of the older builds is unchanged)
        "PP Ratio"};    // 1.80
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
            g = g * 1664525u + 1013904223u; float v = (float)((g >> 8) & 0xFFFF) / 65535.0f;
            if (scnIsDest(i)) v = scnDestCanon(v, scnListN(i, false)) / (float)(scnListN(i, scnNewBuild(a.e)) - 1);   // 1.80: the same choice
            a.set(i, v);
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
        const size_t per = (size_t)(g_scnParams >= 0 ? std::min(g_scnParams, x.a.e->numParams) : x.a.e->numParams);
        for (size_t k = 0; k < std::min(x.vals.size(), y.vals.size()); ++k)
            if (std::memcmp(&x.vals[k], &y.vals[k], 4)) return "parameter " + std::to_string(k % per) + " at '" + x.marks[k / per] + "'";
        return "parameter count";
    }
    if (x.chunks != y.chunks)
    {   // the checkpoint and the byte (offset in the stripped chunk, after its parameter entries = in the NEBX state)
        size_t zx = 0, zy = 0;
        for (size_t m = 0; zx + 4 <= x.chunks.size() && zy + 4 <= y.chunks.size(); ++m)
        {
            uint32_t lx, ly; std::memcpy(&lx, &x.chunks[zx], 4); std::memcpy(&ly, &y.chunks[zy], 4);
            const unsigned char* cx = &x.chunks[zx + 4]; const unsigned char* cy = &y.chunks[zy + 4];
            if (lx != ly || std::memcmp(cx, cy, lx))
            {
                size_t o = 0; while (o < lx && o < ly && cx[o] == cy[o]) ++o;
                uint32_t n = 0; std::memcpy(&n, cx + 8, 4);
                size_t pe = 12; for (uint32_t k = 0; k < n && pe < lx; ++k) pe += 1 + cx[pe] + 8;
                return "project chunk at '" + (m < x.marks.size() ? x.marks[m] : std::string("?")) + "' (" + std::to_string(lx) + " / "
                    + std::to_string(ly) + " bytes, first difference at " + std::to_string(o) + ", the state starts at " + std::to_string(pe + 4) + ")";
            }
            zx += 4 + lx; zy += 4 + ly;
        }
        return "project chunk";
    }
    return "";
}
