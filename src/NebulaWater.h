// Nebula - Water stage (1.22): water sounds in the drone's key, mixed into the synth bus.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Original code by KD. Prototyped in design/water/ (ocean_demo.py, ocean_demo_v3.py,
// water_demo_v4.py, drop_replica.py), where every sound was tuned by ear before this port.
//
// Signal flow (one 32-sample chunk at a time, inside Nebula::render, after the drone voices,
// stars, noise and dust, before the movement stage and the FX chain):
//
//   events (drops, bubbles, tinkles, pews, creaks, thunder) --(+ cave space)--> scene low-pass --+
//   bed (Hiss: filtered noise / Water: the recording as random segments) --------------------+
//   rain (the recorded rain as random segments), waves (swell + foam), far surf --------------+--> surface
//   surface x Water Level -> added to the synth bus
//   synth bus (drone + surface) -> Submerge low-pass (cutoff from Depth)
//   deep: abyss rumble, pressure, sub, sonar pings, whale glides x Water Level -> added after it
//
// Scenes (Water Scene): Drops (tuned drops), Rain (recorded rain on a puddle + big tuned drops,
// thunder when heavy), Cave (four drip points, each with its own pace, note, distance and side,
// in a small cave: 8-line feedback delay network), Bubbles (trains that climb the scale, under
// water), Ice (glassy tinkles, lake-ice "pew", creaks). Scene Amt is the scene's own control:
// Drops = length, Rain = intensity, Cave = cave size (reverb time), Bubbles = train length, Ice =
// pews and creaks. The drop (drops, rain's big drops, cave drips) is a modal replica of two
// recorded drops (NebulaWaterTables.h: amplitude + pitch tables per resonance, no sample played).
// 1.52: that drop is the only one; the Drop Source parameter (Synth / Real) stays in the list for
// old projects and is ignored (design/water/: analyse_refs.py measured real drops, caves and rain;
// water_demo_v5-7.py were the listening tests). Cave numbers from the recordings: RT60 1.0-1.6 s,
// first echoes 25-95 ms. The rain recording (Content/Water/rain_bed.wav) is BigSoundBank sound
// 1290 "rain on puddle", CC0.
//
// Water plays while the drone has a note on (pad held or Hold), like Constellation, and fades
// out over ~1.5 s when it stops. Every decision (when, which note, how loud, where) is a hash
// of (seed, lane, 32-sample tick index), the noise generators are seeded on reset: the same
// clock gives the same water whatever the host's block size; the two recordings (bed, rain) play
// random segments whose place is also a function of that clock. With WATER off and nothing left
// ringing the stage is skipped entirely (the output is bit-identical to 1.21).
#pragma once

#include "dsp/wav.h"
#include "NebulaEvolve.h"
#include "NebulaHarmony.h"
#include "NebulaStars.h"
#include "NebulaWaterTables.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace nebula {

class Water
{
public:
    enum Scene { kDrops = 0, kRain, kCave, kBubbles, kIce };
    enum BedKind { kBedOff = 0, kBedHiss, kBedWater };
    static constexpr int kChunk = 32;

    // ---- settings: targets written by Nebula::readParams() (audio thread) -------------------
    bool onT = false;
    float levelT = 0.7f, depthT = 0.0f, densT = 0.35f, amtT = 0.5f, bedLvlT = 0.4f;
    float wavesT = 0.0f, waveSec = 9.0f, abyssT = 0.0f, sonarT = 0.0f, submergeT = 0.0f, widthT = 0.7f;
    int scene = kDrops, notes = 1, bed = kBedHiss;
    // 1.36 Water Sync: 0 = free (1.35); else the tuned events (drops, Rain's big drops, Cave drops,
    // bubble trains, ice tinkles, sonar pings) start only on a grid step, with the probability that
    // keeps their rate (rate x step, capped at 1), and the waves last whole bars. gridPos = position
    // in steps at the start of this tick, gridStep = steps per tick (Nebula::waterTick()).
    int syncDiv = 0;
    double gridPos = 0.0, gridStep = 0.0;
    float stepSec = 0.125f, barSec = 2.0f;
    // 1.61 Euc Drops (Nebula::waterTick()): the tuned events start only on a hit of the Euclidean pattern
    // (eucHit = this tick holds one, step eucK of eucSec seconds), with the probability rate x step x
    // steps / hits (so the pattern keeps about the scene's rate), at least 35 % for the main event; the
    // hit's step index seeds the tick (the same bar = the same water). Off: the 1.60 code, bit for bit.
    bool euc = false, eucHit = false;
    int64_t eucK = 0;
    float eucSec = 0.125f, eucBoost = 1.0f;

    // Harmony context of a tick (Nebula::waterTick()).
    struct Key
    {
        int root = 0, tuning = 0, centerPc = 0;
        uint16_t scale = 0, chord = 0;   // scale mask (0 = free) / drone pitch classes
        float centerCents = 0.0f;
        float shift = 0.0f;              // 1.53: Black Hole redshift (cents) on every tuned note
        bool drone = false;              // the drone has a note on
    };

    // Constructor (UI thread): the Water bed recording, if present. Missing -> Hiss plays.
    void loadBed(const std::string& path)
    {
        dsp::WavData w;
        if (dsp::loadWav(path, w) && w.numFrames() > 4096)
        {
            bed_ = w.channels[0];
            bedRate_ = w.sampleRate;
        }
    }
    // 1.52 (UI thread, constructor): the Rain scene's recording, kept as 16-bit (half the memory).
    // Missing -> the 1.51 synthetic patter and wash play.
    void loadRain(const std::string& path)
    {
        dsp::WavData w;
        if (dsp::loadWav(path, w) && w.numFrames() > 4096)
        {
            const std::vector<float>& c = w.channels[0];
            rain_.resize(c.size());
            for (size_t i = 0; i < c.size(); ++i)
            {
                const float v = c[i] * 32767.0f;
                rain_[i] = (int16_t)(v > 32767.0f ? 32767.0f : (v < -32767.0f ? -32767.0f : v));
            }
            rainRate_ = w.sampleRate;
        }
    }

    void prepare(float sr)
    {
        sr_ = sr;
        inv_ = 1.0f / sr;
        // 1.52 cave space: 8 lines (power-of-two ring each), pre-delays and input all-passes
        int need = 4;
        for (int i = 0; i < 8; ++i)
        {
            spD_[i] = std::max(2, (int)(kSpaceMs[i] * kSpaceSize * 0.001f * sr));
            need = std::max(need, spD_[i] + 2);
        }
        spLen_ = 1;
        while (spLen_ < need) spLen_ <<= 1;
        spBuf_.assign((size_t)spLen_ * 8, 0.0f);
        preN_ = std::max(1, (int)(0.016f * sr)); preF_ = std::max(1, (int)(0.003f * sr));
        preLen_ = preN_ + 2;
        preBuf_.assign((size_t)preLen_ * 4, 0.0f);
        static const float apMs[4] = {4.7f, 7.3f, 5.3f, 6.7f};
        apLen_ = 2;
        for (int i = 0; i < 4; ++i) { apD_[i] = std::max(1, (int)(apMs[i] * 0.001f * sr)); apLen_ = std::max(apLen_, apD_[i] + 1); }
        apBuf_.assign((size_t)apLen_ * 4, 0.0f);
        spLpA_ = 1.0f - std::exp(-6.2831853f * 6000.0f / sr);
        spHpA_ = 1.0f - std::exp(-6.2831853f * 200.0f / sr);
        spRt_ = -1.0f;
        // 1.52 the recordings as random segments (lengths in whole chunks: a chunk never straddles two)
        bedSeg_[0].setup(bed_.size(), bedRate_, sr, 4.0, 0.8, 0.0, 700);
        bedSeg_[1].setup(bed_.size(), bedRate_, sr, 4.0, 0.8, 2.0, 701);
        for (int i = 0; i < 4; ++i)
            rainSeg_[i].setup(rain_.size(), rainRate_, sr, 3.0 + 0.4 * i, 0.5, 0.7 * i, 710 + i);
        // Unit-variance noise through a filter: rms ~ sqrt(2 * ENBW / sr) (2-pole ENBW 1.11 fc,
        // 1-pole pi/2 fc). Used to set each noise layer to the level measured in the prototype.
        hissNorm_ = 1.0f / std::sqrt(2.0f * 1.11f * 2200.0f / sr);
        surfNorm_ = 1.0f / std::sqrt(2.0f * 1.11f * 450.0f / sr);
        rumbNorm_ = 1.0f / std::sqrt(2.0f * 0.9f * 65.0f / sr);
        presNorm_ = 1.0f / std::sqrt(2.0f * 1.11f * 320.0f / sr);
        tick_ = 1.0f - std::exp(-(float)kChunk / (0.05f * sr));      // ~50 ms level glide
        slow_ = 1.0f - std::exp(-(float)kChunk / (0.4f * sr));       // ~0.4 s depth / submerge glide
        gateUp_ = 1.0f - std::exp(-(float)kChunk / (0.3f * sr));     // drone on: ~0.3 s in
        gateDn_ = 1.0f - std::exp(-(float)kChunk / (1.5f * sr));     // drone off: ~1.5 s out
        // fixed filters
        hissLp_[0].set(2200.0f, 0.7071f, sr); hissLp_[1] = hissLp_[0];
        hissHp_[0].set(300.0f, sr); hissHp_[1] = hissHp_[0];
        surfLp_[0].set(450.0f, 0.7071f, sr); surfLp_[1] = surfLp_[0];
        rumbLp_[0].set(65.0f, 0.7071f, sr); rumbLp_[1] = rumbLp_[0];
        rumbLp2_[0].set(65.0f, sr); rumbLp2_[1] = rumbLp2_[0];
        rumbHp_[0].set(18.0f, sr); rumbHp_[1] = rumbHp_[0];
        presLp_[0].set(320.0f, 0.7071f, sr); presLp_[1] = presLp_[0];
        presHp_[0].set(60.0f, sr); presHp_[1] = presHp_[0];
        foamHpC_.set(1600.0f, 0.7071f, sr);
        bodyHpC_.set(40.0f, sr);
        surfHp_[0].set(50.0f, sr); surfHp_[1] = surfHp_[0];
        washHp_[0].set(150.0f, sr); washHp_[1] = washHp_[0];
        crackDec_ = std::exp(-1.0f / (0.00125f * sr));
        reset();
    }

    void reset()
    {
        for (auto& v : ev_) v = Ev();
        for (auto& v : pat_) v = Ev();
        for (int c = 0; c < 2; ++c)
        {
            hissLp_[c].clear(); hissHp_[c].clear(); surfLp_[c].clear(); rumbLp_[c].clear();
            rumbLp2_[c].clear(); rumbHp_[c].clear(); presLp_[c].clear(); presHp_[c].clear();
            sceneLp_[c].clear(); subLp_[c].clear(); washLp_[c].clear(); surfHp_[c].clear();
        }
        for (auto& w : wave_) w = Wave();
        washHp_[0].clear(); washHp_[1].clear();
        clearSpace();
        spWet_ = 0.0f; spOn_ = false;
        for (int i = 0; i < 10; ++i) rng_[i].s = EvoLanes::mix32(0x57A7E201u + 0x9E3779B9u * (uint32_t)(i + 1)) | 1u;
        on_ = onT ? 1.0f : 0.0f;
        level_ = levelT; depth_ = depthT; sub_ = onT ? submergeT : 0.0f;
        bedLvl_ = bedLvlT; waves_ = wavesT; abyss_ = abyssT; sonar_ = sonarT; amt_ = amtT; width_ = widthT;
        gate_ = 0.0f; a0_ = a1_ = 0.0f;
        rainA0_ = rainA1_ = rainB0_ = rainB1_ = 0.0f;
        waveSlot_ = 0; waveSide_ = 1.0f; subPh_[0] = subPh_[1] = 0.0f;
        lfo_ = 0.0f;
        active_ = onT; sceneRun_ = false;
        sceneLpHz_ = -1.0f; subHz_ = -1.0f;
        washHz_ = 900.0f + 2300.0f * amt_;
        washLp_[0].set(washHz_, 0.7071f, sr_); washLp_[1].setCoeffs(washLp_[0]);
    }

    // True while the stage has anything to do (else Nebula skips it: bit-exact 1.21).
    bool needsRun() const { return active_; }

    // Control tick on the absolute 32-sample grid (k = clock / 32). Spawns events, glides levels.
    void tick(uint32_t seed, int64_t k, const Key& key)
    {
        seed_ = seed; k_ = k; kAbs_ = k; key_ = key;
        // 1.36 Water Sync: a tick that holds a grid step draws its random numbers from the step's
        // index, so a step plays the same events wherever the 32-sample ticks fall around it (the
        // same bar = the same water, whatever the block sizes or the song's start).
        if (euc) { if (eucHit) k_ = (int64_t(3) << 45) + eucK; }   // 1.61
        else if (syncDiv != 0)
        {
            const double b = std::ceil(gridPos);
            if (b < gridPos + gridStep) k_ = (int64_t(1) << 45) + (int64_t)b;
        }
        const float onTarget = onT ? 1.0f : 0.0f;
        on_ += tick_ * (onTarget - on_);
        if (std::fabs(onTarget - on_) < 1.0e-5f) on_ = onTarget;
        level_ += tick_ * (levelT - level_);
        bedLvl_ += tick_ * (bedLvlT - bedLvl_);
        waves_ += tick_ * (wavesT - waves_);
        abyss_ += tick_ * (abyssT - abyss_);
        sonar_ += tick_ * (sonarT - sonar_);
        amt_ += tick_ * (amtT - amt_);
        width_ += tick_ * (widthT - width_);
        depth_ += slow_ * (depthT - depth_);
        const float subTarget = onT ? submergeT : 0.0f;
        sub_ += slow_ * (subTarget - sub_);
        if (sub_ < 1.0e-4f && subTarget == 0.0f && sub_ != 0.0f) { sub_ = 0.0f; subLp_[0].clear(); subLp_[1].clear(); subHz_ = -1.0f; }
        const bool playing = onT && key.drone;
        gate_ += (playing ? gateUp_ : gateDn_) * ((playing ? 1.0f : 0.0f) - gate_);
        if (!playing && gate_ < 1.0e-4f) gate_ = 0.0f;
        a0_ = a1_;
        a1_ = level_ * on_ * gate_ * kGain;
        lfo_ += (float)kChunk * inv_;
        if (lfo_ >= 1000.0f) lfo_ -= 1000.0f;

        const float surf = 1.0f - 0.7f * smooth01((depth_ - 0.2f) / 0.8f);   // surface fades as we sink
        surf_ = surf;
        deepBoost_ = 0.35f + 0.65f * smooth01((depth_ - 0.3f) / 0.6f);

        if (playing)
        {
            spawnScene(surf);
            spawnDeep();
        }
        waveTick(playing);
        for (auto& v : ev_) if (v.type == kWhale) whaleTick(v);

        // Filter coefficients for this chunk (only when their input moved).
        static const float kSceneLp[5] = {4500.0f, 3500.0f, 2800.0f, 2200.0f, 5000.0f};
        const float slp = kSceneLp[scene < 0 || scene > 4 ? 0 : scene];
        if (slp != sceneLpHz_) { sceneLpHz_ = slp; sceneLp_[0].set(slp, 0.7071f, sr_); sceneLp_[1].setCoeffs(sceneLp_[0]); }
        const float wash = 900.0f + 2300.0f * amt_;
        if (scene == kRain && std::fabs(wash - washHz_) > 1.0f) { washHz_ = wash; washLp_[0].set(wash, 0.7071f, sr_); washLp_[1].setCoeffs(washLp_[0]); }
        if (sub_ > 0.0f)
        {
            // Submerge: cutoff from Depth (6 kHz at the surface .. 380 Hz in the abyss), reached
            // in proportion to Submerge (log scale from 18 kHz = no effect).
            const float dHz = 6000.0f * std::pow(380.0f / 6000.0f, std::pow(depth_, 1.1f));
            const float hz = std::exp(std::log(18000.0f) + sub_ * (std::log(dHz) - std::log(18000.0f)));
            if (std::fabs(hz - subHz_) > 0.5f) { subHz_ = hz; subLp_[0].set(std::min(hz, 0.45f * sr_), 0.7071f, sr_); subLp_[1].setCoeffs(subLp_[0]); }
        }
        // 1.52 cave space: reverb time from Scene Amt (0.8 .. 2.4 s, the measured caves 1.0-1.6 s);
        // the tail rings out after leaving Cave.
        spWetT_ = scene == kCave ? 0.9f : 0.0f;
        spWet_ += tick_ * (spWetT_ - spWet_);
        if (spWetT_ > 0.0f) spOn_ = true;
        if (spOn_)
        {
            const float rt = 0.8f + 1.6f * amt_;
            if (std::fabs(rt - spRt_) > 0.005f)
            {
                spRt_ = rt;
                for (int i = 0; i < 8; ++i) spG_[i] = std::pow(10.0f, -3.0f * (float)spD_[i] / (rt * sr_));
            }
        }
        // 1.52 the recordings: segment places for this chunk; rain level with its slow gusts
        const int64_t clk = kAbs_ * kChunk;
        if (bed == kBedWater && !bed_.empty()) { bedSeg_[0].tick(seed_, clk); bedSeg_[1].tick(seed_, clk); }
        rainA0_ = rainA1_; rainB0_ = rainB1_;
        if (scene == kRain && !rain_.empty())
        {
            for (auto& r : rainSeg_) r.tick(seed_, clk);
            // gusts: a knot every 2.5 s in [-1, 1], smooth between them: +-1.5 dB (the recordings
            // drift 1-2.3 dB with a 1-3 s correlation time)
            const double gs = (double)clk * (double)inv_ / 2.5;
            const int64_t kn = (int64_t)std::floor(gs);
            const float f = smooth01((float)(gs - (double)kn));
            const float g0 = EvoLanes::hashRnd(seed_, 720, kn), g1 = EvoLanes::hashRnd(seed_, 720, kn + 1);
            const float gust = std::pow(10.0f, 0.075f * (g0 + f * (g1 - g0)));
            const float I = amt_;
            // the recording is -24 dBFS rms; kRainCal sets it against the 1.51 patter + wash
            const float base = kRainCal * 0.02f / 0.063f * std::pow(0.12f + 0.88f * I, 0.8f) * gust * surf * gate_;
            rainA1_ = base;
            rainB1_ = base * 0.8f * smooth01((I - 0.3f) / 0.6f);    // heavier rain: a second pair of streams
        }
        else rainA1_ = rainB1_ = 0.0f;

        bool anyEv = false;
        for (const auto& v : ev_) anyEv = anyEv || v.type != kNone;
        for (const auto& v : pat_) anyEv = anyEv || v.type != kNone;
        // 1.50.2: the scene low-pass runs or rests for a whole chunk, decided here (it was decided
        // at every render call, so a host block ending inside a chunk could stop it a few samples
        // earlier: a -94 dB difference with the fizz's short bubbles).
        sceneRun_ = anyEv || sceneLp_[0].busy() || spOn_;
        active_ = anyEv || on_ > 0.0f || sub_ > 0.0f || spOn_;
    }

    // Surface layers into the bus, Submerge on the whole bus, then the deep layers.
    // phase = position of 'from' in the current chunk (the level ramps by absolute position).
    void render(float* outL, float* outR, int from, int n, int phase)
    {
        float sL[kChunk], sR[kChunk], dL[kChunk], dR[kChunk], eL[kChunk], eR[kChunk];
        for (int i = 0; i < n; ++i) { sL[i] = sR[i] = dL[i] = dR[i] = eL[i] = eR[i] = 0.0f; }
        if (spOn_) for (int c = 0; c < 4; ++c) for (int i = 0; i < n; ++i) send_[c][i] = 0.0f;
        for (auto& v : ev_) if (v.type != kNone) renderEv(v, v.deep ? dL : eL, v.deep ? dR : eR, n, phase);
        for (auto& v : pat_) if (v.type != kNone) renderEv(v, eL, eR, n, phase);
        if (spOn_) renderSpace(eL, eR, n);            // 1.52: the cave, before the scene low-pass (as v7)
        if (sceneRun_)
            for (int i = 0; i < n; ++i) { eL[i] = sceneLp_[0].lp(eL[i]); eR[i] = sceneLp_[1].lp(eR[i]); }
        for (int i = 0; i < n; ++i) { sL[i] = eL[i]; sR[i] = eR[i]; }
        if (on_ > 0.0f && gate_ > 0.0f) renderNoise(sL, sR, dL, dR, n, phase);

        const float d = (a1_ - a0_) / (float)kChunk;
        const float w = width_;
        const bool stereo = outR != outL;
        for (int i = 0; i < n; ++i)
        {
            const float g = a0_ + d * (float)(phase + 1 + i);
            const float m = 0.5f * (sL[i] + sR[i]), s = 0.5f * (sL[i] - sR[i]) * w;
            if (stereo) { outL[from + i] += (m + s) * g; outR[from + i] += (m - s) * g; }
            else outL[from + i] += m * g;
        }
        if (sub_ > 0.0f)
        {
            if (stereo) for (int i = 0; i < n; ++i) { outL[from + i] = subLp_[0].lp(outL[from + i]); outR[from + i] = subLp_[1].lp(outR[from + i]); }
            else for (int i = 0; i < n; ++i) outL[from + i] = subLp_[0].lp(outL[from + i]);
        }
        for (int i = 0; i < n; ++i)
        {
            const float g = a0_ + d * (float)(phase + 1 + i);
            const float m = 0.5f * (dL[i] + dR[i]), s = 0.5f * (dL[i] - dR[i]) * w;
            if (stereo) { outL[from + i] += (m + s) * g; outR[from + i] += (m - s) * g; }
            else outL[from + i] += m * g;
        }
    }

private:
    static constexpr float kGain = 1.5f;       // Water Level 100 % (calibrated against the drone)
    static constexpr int kPool = 32, kPat = 24;
    enum Type : uint8_t { kNone = 0, kSyn, kReal, kTinkle, kPew, kWhale, kCreak, kThunder };

    struct Rng
    {
        uint32_t s = 1u;
        uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        float bip() { return (float)(int32_t)next() * (1.0f / 2147483648.0f); }     // [-1, 1)
        float unit() { return bip() * 1.7320508f; }                                  // variance 1
        float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }        // [0, 1)
    };
    // TPT state-variable filter (Simper), low-pass / band-pass / high-pass outputs.
    struct Svf
    {
        float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.4142136f, ic1 = 0.0f, ic2 = 0.0f, v1 = 0.0f;
        void set(float hz, float q, float sr)
        {
            const float g = std::tan(3.14159265f * std::min(hz, 0.45f * sr) / sr);
            k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void setCoeffs(const Svf& o) { a1 = o.a1; a2 = o.a2; a3 = o.a3; k = o.k; }
        void clear() { ic1 = ic2 = v1 = 0.0f; }
        bool busy() const { return std::fabs(ic1) + std::fabs(ic2) > 1.0e-9f; }
        float lp(float x)
        {
            const float v3 = x - ic2;
            v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            return v2;
        }
        float bp(float x) { lp(x); return v1; }
        float hp(float x) { const float l = lp(x); return x - k * v1 - l; }
    };
    struct OnePole
    {
        float a = 1.0f, z = 0.0f;
        void set(float hz, float sr) { a = 1.0f - std::exp(-6.2831853f * hz / sr); }
        void clear() { z = 0.0f; }
        float lp(float x) { z += a * (x - z); return z; }
        float hp(float x) { z += a * (x - z); return x - z; }
    };

    // One event: a drop, bubble, tinkle, pew, sonar ping, whale call, creak or thunder roll.
    struct Ev
    {
        uint8_t type = kNone;
        bool deep = false;           // deep bus (sonar, whale): not submerged, no scene filter
        int wait = 0;                // samples before it starts
        float gL = 0.0f, gR = 0.0f;
        float ph[3] = {0, 0, 0}, inc[3] = {0, 0, 0}, amp[3] = {0, 0, 0}, dec[3] = {1, 1, 1};
        float incT = 0.0f, riseK = 0.0f;         // kSyn: increment glides to incT (bubble rise)
        float atkStep = 0.0f, peak = 0.0f; int atkLeft = 0;
        float pos = 0.0f, posInc = 0.0f, rate = 0.0f; uint8_t tbl = 0;   // kReal
        float dA = 1.0f, dZ = 0.0f, sN = 0.0f, sF = 0.0f;               // 1.52 kReal distance: low-pass, near / far send
        float x = 0.0f, xDec = 1.0f, incLo = 0.0f, incSpan = 0.0f;    // kPew chirp
        float t = 0.0f, len = 1.0f;                                     // kWhale / kCreak / kThunder
        float knot[5] = {0, 0, 0, 0, 0}; int nk = 0;                    // kWhale: notes (Hz) to glide through
        float a0 = 0.0f, a1 = 0.0f;                                     // kWhale per-chunk amplitude ramp
        float grain = 0.0f, up = 0.0f;                                  // kCreak grain / kThunder rise
        Rng rng;
        Svf f;
    };

    struct Wave
    {
        bool on = false;
        float age = 0.0f, P = 9.0f, side = 1.0f;   // seconds
        float env = 0.0f, fenv = 0.0f, e0 = 0.0f, f0 = 0.0f, pan = 0.0f, cut = -1.0f;
        float crack = 0.0f, fcut = -1.0f;
        Rng r1, r2, rf, rf2;         // own generators: the layers never share a sequence
        Svf bodyL, bodyR;
        OnePole bodyHp[2];           // 1.50.2: the prototype's 40 Hz high-pass (no sub mud)
        Svf foamHp[2], foamLp[2];    // 1.50.2: 2-pole band, one noise per side (as the prototype)
    };
    static constexpr int kWaves = 3;   // 1.50.2: a wave lives 2.3 periods, so three can overlap

    static float smooth01(float x) { x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); return x * x * (3.0f - 2.0f * x); }
    // Uniform [0, 1) random number of this tick, lane l.
    float rnd(int l) const
    {
        const float r = 0.5f * (EvoLanes::hashRnd(seed_, 300 + l, k_) + 1.0f);
        return r < 0.0f ? 0.0f : (r > 0.99999f ? 0.99999f : r);
    }
    // Poisson-like trigger: true with probability rate * chunk / sr this tick.
    bool fire(int lane, float perSec) const { return rnd(lane) < perSec * (float)kChunk * inv_; }
    // 1.36: fire() on the Water Sync grid; wait = samples from the tick start to the grid step.
    bool fireT(int lane, float perSec, int& wait) const
    {
        if (euc)   // 1.61 Euc Drops: only on a hit
        {
            if (!eucHit) return false;
            wait = 0;
            float p = perSec * eucSec * eucBoost;
            if (lane == 0 && p < 0.35f) p = 0.35f;
            return rnd(lane) < (p < 1.0f ? p : 1.0f);
        }
        if (syncDiv == 0) return fire(lane, perSec);
        const double b = std::ceil(gridPos);
        if (b >= gridPos + gridStep) return false;
        wait = (int)((b - gridPos) / gridStep * (double)kChunk);
        wait = wait < 0 ? 0 : (wait > kChunk - 1 ? kChunk - 1 : wait);
        const float p = perSec * stepSec;
        return rnd(lane) < (p < 1.0f ? p : 1.0f);
    }

    void pan(Ev& v, float p, float g) const
    {
        p = p < -1.0f ? -1.0f : (p > 1.0f ? 1.0f : p);
        v.gL = g * std::sqrt(0.5f * (1.0f - p));
        v.gR = g * std::sqrt(0.5f * (1.0f + p));
    }

    Ev* alloc(Ev* pool, int count)
    {
        for (int i = 0; i < count; ++i) if (pool[i].type == kNone) { pool[i] = Ev(); return &pool[i]; }
        return nullptr;   // full: the event is skipped (never steals: no clicks)
    }

    // Pitch of a note in Hz with Just / Cosmic tuning like the drone and the stars.
    float noteHz(int note) const
    {
        float cents = key_.tuning != 0 ? key_.centerCents + Harmony::justDev(note - key_.centerPc) : 0.0f;
        if (key_.shift != 0.0f) cents += key_.shift;   // 1.53 (0: the 1.52 arithmetic)
        return 440.0f * std::exp2(((float)(note - 69) * 100.0f + cents) / 1200.0f);
    }
    // The pitch classes drops may use (Drop Notes Scale / Chord); 0 = none sounding.
    uint16_t noteMask() const
    {
        uint16_t m = key_.chord;
        if (notes == 1 && key_.scale != 0)
        {
            m = 0;
            for (int p = 0; p < 12; ++p) if (Harmony::inScale(key_.scale, key_.root, p)) m |= (uint16_t)(1u << p);
        }
        return m;
    }
    // A note of the mask from base up 'oct' octaves; u in [0, 1). -1 = none.
    int pickNote(int base, int oct, float u) const
    {
        const uint16_t m = noteMask();
        int cand[64], nc = 0;
        for (int nn = base; nn <= base + 12 * oct && nc < 64; ++nn)
            if (nn >= 12 && nn <= 120 && ((m >> Harmony::pc(nn)) & 1u)) cand[nc++] = nn;
        if (nc == 0) return -1;
        return cand[std::min(nc - 1, (int)(u * (float)nc))];
    }

    // ---- spawners --------------------------------------------------------------------------
    void syn(Ev* pool, int count, int wait, float hz, float decayS, float rise, float atkS, float amp, float p, bool deep = false)
    {
        Ev* v = alloc(pool, count);
        if (!v) return;
        v->type = kSyn; v->deep = deep; v->wait = wait;
        v->inc[0] = std::min(hz * inv_, 0.45f);
        v->incT = std::min(v->inc[0] * (1.0f + rise), 0.45f);
        v->riseK = 1.0f - std::exp(-1.0f / (decayS * sr_));
        v->dec[0] = std::exp(-1.0f / (decayS * sr_));
        v->atkLeft = std::max(1, (int)(atkS * sr_));
        v->atkStep = 1.0f / (float)v->atkLeft;
        v->amp[0] = 0.0f;
        pan(*v, p, amp);
    }
    // d = distance 0..1 (1.52, Cave): level 1 / (1 + 2d), one-pole low-pass 12 kHz * 2^(-3.3 d)
    // (~1.2 kHz far), cave send (0.3 + 0.7 d) x 'send', split between the near input (16 ms
    // before the room answers) and the far one (3 ms).
    void real(int wait, float hz, float stretch, float amp, float p, int tbl, float d = 0.0f, float send = 0.0f)
    {
        Ev* v = alloc(ev_, kPool);
        if (!v) return;
        v->type = kReal; v->wait = wait; v->tbl = (uint8_t)tbl;
        const float ref = tbl == 0 ? water_tables::kRefA : water_tables::kRefB;
        v->rate = hz / ref;                                        // pitch ratio (and speed, like a sampler)
        v->posInc = v->rate * stretch / (water_tables::kStepS * sr_);
        if (d > 0.0f)
        {
            v->dA = 1.0f - std::exp(-6.2831853f * std::min(12000.0f * std::exp2(-3.3f * d), 0.45f * sr_) * inv_);
            amp /= 1.0f + 2.0f * d;
        }
        const float sd = send * (0.3f + 0.7f * d);
        v->sN = sd * (1.0f - d); v->sF = sd * d;
        pan(*v, p, amp * (tbl == 0 ? water_tables::kGainA : water_tables::kGainB));
    }
    void tinkle(int wait, float hz, float amp, float p)
    {
        Ev* v = alloc(ev_, kPool);
        if (!v) return;
        v->type = kTinkle; v->wait = wait;
        static const float r[3] = {1.0f, 2.76f, 5.40f}, a[3] = {1.0f, 0.25f, 0.07f}, d[3] = {0.9f, 0.22f, 0.07f};
        for (int i = 0; i < 3; ++i)
        {
            v->inc[i] = std::min(hz * r[i] * inv_, 0.45f);
            v->amp[i] = a[i];
            v->dec[i] = std::exp(-1.0f / (d[i] * sr_));
        }
        v->atkLeft = std::max(1, (int)(0.003f * sr_));
        v->atkStep = 1.0f / (float)v->atkLeft;
        pan(*v, p, amp);
    }
    void pew(int wait, float amp, float p)
    {
        static const float dt[3] = {0.0f, 0.21f, 0.47f}, g[3] = {1.0f, 0.4f, 0.18f};
        for (int e = 0; e < 3; ++e)
        {
            Ev* v = alloc(ev_, kPool);
            if (!v) return;
            v->type = kPew; v->wait = wait + (int)(dt[e] * sr_);
            v->incLo = 150.0f * inv_; v->incSpan = 1250.0f * inv_;
            v->x = 1.0f; v->xDec = std::exp(-1.0f / (0.05f * sr_));
            v->dec[0] = std::exp(-1.0f / (0.18f * sr_));
            v->atkLeft = std::max(1, (int)(0.004f * sr_));
            v->atkStep = 1.0f / (float)v->atkLeft;
            pan(*v, e == 1 ? -p : p, amp * g[e]);
        }
    }
    void creak(int wait, float amp, float p)
    {
        Ev* v = alloc(ev_, kPool);
        if (!v) return;
        v->type = kCreak; v->wait = wait; v->len = 0.35f; v->t = 0.0f;
        v->rng.s = 0x9E3779B9u ^ (uint32_t)k_;
        v->f.set(450.0f, 1.2f, sr_);
        pan(*v, p, amp);
    }
    void thunder(int wait, float amp, float len)
    {
        Ev* v = alloc(ev_, kPool);
        if (!v) return;
        v->type = kThunder; v->wait = wait; v->len = len; v->t = 0.0f; v->up = 0.0f;
        v->rng.s = 0x7F4A7C15u ^ (uint32_t)(k_ * 2654435761u);
        v->f.set(160.0f, 0.7071f, sr_);
        v->dec[0] = std::exp(-1.0f / (1.6f * sr_));
        v->riseK = 1.0f - std::exp(-1.0f / (0.35f * sr_));
        v->amp[0] = 1.0f;
        // unit noise through a 160 Hz 2-pole low-pass, set to the prototype's level
        pan(*v, 0.0f, amp / std::sqrt(2.0f * 1.11f * 160.0f / sr_));
    }
    void whale(int nk, const float* hz, float dur, float amp, float p)
    {
        Ev* v = alloc(ev_, kPool);
        if (!v) return;
        v->type = kWhale; v->deep = true; v->len = dur; v->t = 0.0f; v->nk = nk;
        for (int i = 0; i < nk; ++i) v->knot[i] = hz[i];
        v->a0 = v->a1 = 0.0f;
        pan(*v, p, amp);
    }

    // A drop at note (or a free pitch), velocity vel. 1.52: always the modal replica (the 1.51
    // "Real" drop; the Synth one is gone). tblU picks the recording (A 80 %, B 20 %).
    void drop(int wait, int note, float freeU, float vel, float p, float len, bool low, float tblU,
              float d = 0.0f, float send = 0.0f)
    {
        if (note < 0)   // Drop Notes Free: untuned, "natural": 4..10 semitones under the recording (~690..985 Hz)
        {
            const float oct = low ? 0.5f : 1.0f;
            real(wait, water_tables::kRefA * std::exp2(-(4.0f + 6.0f * freeU) / 12.0f) * oct, 1.0f / len, 0.16f * vel, p,
                 tblU < 0.25f ? 1 : 0, d, send);
            return;
        }
        real(wait, noteHz(note), 1.0f / len, 0.16f * vel, p, tblU < 0.2f ? 1 : 0, d, send);
    }

    // 1.52 Cave: drip n of drip point i (its note stays for eight drips), wait samples from now.
    void dripAt(int i, int wait, int64_t n, float d, float p, int base0)
    {
        const float uN = 0.5f * (EvoLanes::hashRnd(seed_, 520 + i, n >> 3) + 1.0f);
        const float uV = 0.5f * (EvoLanes::hashRnd(seed_, 540 + i, n) + 1.0f);
        const float uT = 0.5f * (EvoLanes::hashRnd(seed_, 550 + i, n) + 1.0f);
        const int note = notes == 0 ? -1 : pickNote(base0, 1, uN);
        if (notes != 0 && note < 0) return;
        drop(wait, note, uN, kCaveCal * 1.8f * (0.6f + 0.4f * uV), p, 1.0f, true, uT, d, 1.0f);
    }

    void spawnScene(float surf)
    {
        const float dens = densT, amt = amt_;
        const int base0 = 60 + key_.root - (depth_ > 0.5f ? 12 : 0);   // sinks an octave below half depth
        int wait0 = (int)(rnd(9) * (float)kChunk);                     // inside the chunk
        const float w = 0.75f;
        switch (scene)
        {
            case kDrops:
            {
                if (!fireT(0, (0.3f + 4.0f * dens) * (0.3f + 0.7f * surf), wait0)) break;
                const int base = base0 + 12;                            // the replica drop sits an octave up
                const int note = notes == 0 ? -1 : pickNote(base, 1, rnd(1));
                if (notes != 0 && note < 0) break;
                drop(wait0, note, rnd(1), 0.35f + 0.65f * rnd(2), w * (2.0f * rnd(3) - 1.0f), 0.6f + 1.2f * amt, false, rnd(20));
                break;
            }
            case kRain:
            {
                const float I = amt;
                // patter: many small soft drops (30 .. 520 per second); 1.52: only without the
                // rain recording (it carries the patter)
                if (rain_.empty() && fire(4, (30.0f + 490.0f * I) * (0.3f + 0.7f * surf)))
                {
                    const float ratio = 0.35f + 0.45f * rnd(5);
                    const float a = rnd(6);
                    syn(pat_, kPat, wait0, 1240.0f * ratio, 0.029f / ratio, 0.0f, 0.0015f, 0.05f * a * a,
                        0.9f * (2.0f * rnd(7) - 1.0f));
                }
                // a few big close drops (Drop Density), low and tuned
                int waitB = wait0;
                if (fireT(0, 0.25f + 1.0f * dens, waitB))
                {
                    const int note = notes == 0 ? -1 : pickNote(base0, 1, rnd(1));
                    if (notes == 0 || note >= 0)
                        drop(waitB, note, rnd(1), 0.5f * (0.35f + 0.65f * rnd(2)), w * (2.0f * rnd(3) - 1.0f), 1.0f, true, rnd(20));
                }
                // far thunder when it pours: three low rolls
                if (I > 0.6f && fire(8, (I - 0.6f) * 0.12f))
                {
                    thunder(0, 0.09f, 6.0f);
                    thunder((int)(0.7f * sr_), 0.063f, 5.0f);
                    thunder((int)(2.2f * sr_), 0.045f, 6.0f);
                }
                break;
            }
            case kCave:
            {
                // 1.52: four drip points. Each has its own period (ratios 1 : 1.6 : 2.6 : 4.2, the
                // four together drip at the 1.51 rate), a 0-12 % late jitter, a fixed distance and
                // side, and keeps its note for eight drips. Free: the drip index is a function of the
                // clock (seekable). Water Sync: drops on the grid as before, from a random drip point.
                const float rate = 0.1f + 1.2f * dens;
                static const float rel[4] = {1.0f, 1.6f, 2.6f, 4.2f};
                // sides alternate and the busiest point sits nearest the middle, so the two
                // channels get about the same water (sum of rate x side ~ 0); a seed bit mirrors them
                static const float dist[4] = {0.1f, 0.3f, 0.5f, 0.7f}, side[4] = {0.2f, -0.35f, 0.35f, -0.35f};
                const int rotD = (int)(seed_ & 3u);
                const float mir = (seed_ & 4u) ? -1.0f : 1.0f;
                const float sumInv = 1.0f + 1.0f / 1.6f + 1.0f / 2.6f + 1.0f / 4.2f;
                for (int i = 0; i < 4; ++i)
                {
                    const double P = (double)(rel[i] * sumInv / rate * sr_);           // samples
                    int64_t nDrip = 0; int at = 0;
                    if (syncDiv != 0 || euc)   // 1.61: + Euc Drops
                    {
                        if (i != 0) break;                                             // one draw per tick
                        if (!fireT(0, rate, wait0)) break;
                        at = wait0;
                        const int pick = std::min(3, (int)(4.0f * rnd(2)));
                        nDrip = (int64_t)std::floor(((double)(kAbs_ * kChunk) + 0.37 * P) / P);
                        dripAt(pick, at, nDrip, dist[(pick + rotD) & 3], mir * side[pick], base0);
                        break;
                    }
                    const double ph = (0.5 * (EvoLanes::hashRnd(seed_, 510 + i, 0) + 1.0)) * P;
                    const double c0 = (double)(kAbs_ * kChunk) + ph;
                    const int64_t n0 = (int64_t)std::floor(c0 / P), n1 = (int64_t)std::floor((c0 + (double)kChunk) / P);
                    if (n1 <= n0) continue;
                    nDrip = n1;
                    const double b = (double)n1 * P - c0;                                // 0..31 samples into the chunk
                    const float jit = 0.5f * (EvoLanes::hashRnd(seed_, 530 + i, nDrip) + 1.0f);
                    at = (int)std::min(b + 0.12 * (double)jit * P, 2.0e9);
                    dripAt(i, at, nDrip, dist[(i + rotD) & 3], mir * side[i], base0);
                }
                break;
            }
            case kBubbles:
            {
                if (!fireT(0, 1.0f / (5.5f - 3.5f * dens), wait0)) break;
                const int k = 4 + (int)(amt * 10.0f + rnd(1));
                const uint16_t m = notes == 0 ? (uint16_t)0x0FFF : noteMask();
                int cand[40], nc = 0;
                for (int nn = 55 + key_.root - (depth_ > 0.5f ? 12 : 0); nn <= 55 + key_.root + 24 && nc < 40; ++nn)
                    if ((m >> Harmony::pc(nn)) & 1u) cand[nc++] = nn;
                if (nc == 0) break;
                int deg = std::min(nc - 1, (int)(4.0f * rnd(2)));
                float t = (syncDiv || euc) ? (float)wait0 * inv_ : 0.0f, gap = 0.11f + 0.04f * rnd(3), p = 0.6f * (2.0f * rnd(4) - 1.0f);
                for (int i = 0; i < k; ++i)
                {
                    const float u = 0.5f * (EvoLanes::hashRnd(seed_, 400 + i, k_) + 1.0f);
                    const float u2 = 0.5f * (EvoLanes::hashRnd(seed_, 430 + i, k_) + 1.0f);
                    syn(ev_, kPool, (int)(t * sr_), noteHz(cand[std::min(deg, nc - 1)]), 0.05f + 0.03f * u, 0.08f, 0.004f,
                        0.11f * (1.0f - 0.6f * (float)i / (float)k) * (0.7f + 0.3f * u2), p);
                    if (u < 0.75f) ++deg;
                    t += gap; gap *= 0.93f;
                    p += 0.24f * (u2 - 0.5f);
                }
                break;
            }
            case kIce:
            {
                int waitT = wait0;
                if (fireT(0, (0.35f + 1.5f * dens), waitT))
                {
                    const int nTk = 1 + (int)(3.0f * rnd(1));
                    for (int i = 0; i < nTk; ++i)
                    {
                        const float u = 0.5f * (EvoLanes::hashRnd(seed_, 460 + i, k_) + 1.0f);
                        const float u2 = 0.5f * (EvoLanes::hashRnd(seed_, 470 + i, k_) + 1.0f);
                        const int note = notes == 0 ? -1 : pickNote(72 + key_.root - (depth_ > 0.5f ? 12 : 0), 1, u);
                        if (note < 0 && notes != 0) continue;
                        const float hz = note < 0 ? 523.0f * std::exp2(u) : noteHz(note);
                        // 1.36: synced tinkles start on the step (+ up to 30 ms between them)
                        const int at = (syncDiv || euc) ? waitT + (int)(u2 * 0.03f * sr_) * (i > 0 ? 1 : 0) : (int)(u2 * 0.25f * sr_);
                        tinkle(at, hz, 0.05f * (0.4f + 0.6f * u2), 0.7f * (2.0f * u - 1.0f));
                    }
                }
                if (fire(4, 0.02f + 0.12f * amt)) pew(wait0, 0.07f, 0.9f * (2.0f * rnd(5) - 1.0f));
                if (fire(6, 0.04f + 0.25f * amt)) creak(wait0, 0.03f, 0.6f * (2.0f * rnd(7) - 1.0f));
                break;
            }
            default: break;
        }
    }

    void spawnDeep()
    {
        if (sonar_ <= 0.01f) return;
        // sonar: a ping on the fifth (or the second) of the key, with three echoes
        int waitS = 0;
        if (fireT(10, (0.07f + 0.1f * sonar_), waitS))
        {
            const int note = 60 + key_.root + (rnd(11) < 0.7f ? 7 : 2);
            const float hz = noteHz(note), p = 0.8f * (2.0f * rnd(12) - 1.0f), a = 0.05f * sonar_;
            static const float dt[4] = {0.0f, 0.85f, 1.75f, 2.7f}, g[4] = {1.0f, 0.32f, 0.14f, 0.06f};
            for (int e = 0; e < 4; ++e)
                syn(ev_, kPool, waitS + (int)(dt[e] * sr_), hz, e == 0 ? 0.55f : 0.4f, 0.0f, 0.02f, a * g[e],
                    (e & 1) ? -p - 0.3f : p, true);
        }
        // whale: a slow glide through 4 scale notes around octave 3
        if (fire(13, 0.025f + 0.03f * sonar_))
        {
            const uint16_t m = noteMask() ? noteMask() : (uint16_t)0x0FFF;
            int cand[24], nc = 0;
            for (int nn = 46 + key_.root; nn <= 62 + key_.root && nc < 24; ++nn)
                if ((m >> Harmony::pc(nn)) & 1u) cand[nc++] = nn;
            if (nc == 0) return;
            float hz[4];
            int at = (int)(rnd(14) * (float)nc);
            for (int i = 0; i < 4; ++i)
            {
                const float u = 0.5f * (EvoLanes::hashRnd(seed_, 480 + i, k_) + 1.0f);
                at = std::max(0, std::min(nc - 1, at + (int)(u * 5.0f) - 2));
                hz[i] = noteHz(cand[at]);
            }
            whale(4, hz, 4.5f + 1.5f * rnd(15), 0.06f * sonar_, 0.8f * (2.0f * rnd(16) - 1.0f));
        }
    }

    // Whale call, once per chunk: pitch through the knots, vibrato after 30 %, swell in / out.
    // Harmonic weights in amp[0..2] and dec[0] (the 4th), increment in incT.
    void whaleTick(Ev& v)
    {
        const float dur = v.len, t = v.t, u = t / dur;
        if (t >= dur) { v.type = kNone; return; }
        const float x = u * (float)(v.nk - 1);
        const int a = std::min(v.nk - 2, (int)x);
        const float fr = x - (float)a;
        const float st = 12.0f * std::log2(v.knot[a + 1] / v.knot[a]) * fr;
        const float vib = 0.12f * smooth01((u - 0.3f) / 0.3f) * Stars::sine(frac(4.2f * t));
        const float hzNow = v.knot[a] * std::exp2((st + vib) / 12.0f);
        v.a0 = v.a1;
        v.a1 = smooth01(t / 0.9f) * (1.0f - smooth01((t - (dur - 1.2f)) / 1.2f));
        v.incT = std::min(hzNow * inv_, 0.1f);
        static const float base[4] = {1.0f, 0.45f, 0.22f, 0.1f};
        float w[4];
        for (int h = 0; h < 4; ++h)
        {
            const float fh = hzNow * (float)(h + 1) / 900.0f;   // the prototype's 900 Hz low-pass
            w[h] = base[h] / std::sqrt(1.0f + fh * fh * fh * fh);
        }
        v.amp[0] = w[0]; v.amp[1] = w[1]; v.amp[2] = w[2]; v.dec[0] = w[3];
        v.t += (float)kChunk * inv_;
    }

    // ---- waves (three overlapping wave slots) ---------------------------------------------
    // 1.50.2: back to the prototype's sound. The foam was a 1-pole band (6 dB/oct, hiss up to
    // Nyquist: 28x the prototype's energy above 10 kHz) with a mono, saturated crackle; now it is a
    // 2-pole band, one noise per side, a crackle that breathes, a top that closes as the wash
    // retreats, and the prototype's fizz (tiny rising bubbles in the foam). Three slots, so a wave
    // never cuts the tail of the one two periods before it.
    void waveTick(bool playing)
    {
        const float dt = (float)kChunk * inv_;
        Wave& cur = wave_[waveSlot_];
        if (playing && waves_ > 0.001f && (!cur.on || cur.age >= cur.P))
        {
            waveSlot_ = waveSlot_ + 1 < kWaves ? waveSlot_ + 1 : 0;
            Wave& nw = wave_[waveSlot_];
            const float u = rnd(30);
            nw.on = true; nw.age = 0.0f; nw.P = waveSec * (0.85f + 0.35f * u);
            if (syncDiv != 0)   // 1.36: whole bars, no jitter
            {
                const float bars = std::floor(waveSec / barSec + 0.5f);
                nw.P = (bars < 1.0f ? 1.0f : bars) * barSec;
            }
            waveSide_ = -waveSide_; nw.side = waveSide_;
            nw.cut = -1.0f; nw.fcut = -1.0f; nw.crack = 0.0f;
            nw.r1.s = 0x2C1B3C6Du ^ (uint32_t)(k_ * 2654435761u); nw.r2.s = 0x297A2D39u ^ (uint32_t)(k_ * 40503u);
            nw.rf.s = 0x5851F42Du ^ (uint32_t)(k_ * 69069u); nw.rf2.s = 0x6C8E9CF5u ^ (uint32_t)(k_ * 1103515245u);
            if (!nw.r1.s) nw.r1.s = 1; if (!nw.r2.s) nw.r2.s = 1; if (!nw.rf.s) nw.rf.s = 1; if (!nw.rf2.s) nw.rf2.s = 1;
            for (int c = 0; c < 2; ++c)
            {
                nw.foamHp[c] = foamHpC_; nw.foamHp[c].clear(); nw.foamLp[c].clear();
                nw.bodyHp[c] = bodyHpC_; nw.bodyHp[c].clear();
            }
            nw.e0 = nw.env = 0.0f; nw.f0 = nw.fenv = 0.0f;
        }
        for (int s = 0; s < kWaves; ++s)
        {
            Wave& wv = wave_[s];
            if (!wv.on) continue;
            wv.age += dt;
            const float tc = 0.6f * wv.P, a = wv.age;
            float env, fenv;
            if (a < tc)
            {
                const float c = 0.5f - 0.5f * std::cos(3.14159265f * a / tc);
                env = std::pow(c, 1.6f);
                fenv = a > tc - 0.15f ? (a - tc + 0.15f) / 0.15f : 0.0f;
            }
            else
            {
                env = std::exp(-(a - tc) / (0.38f * wv.P));
                fenv = std::exp(-(a - tc) / (0.22f * wv.P));
            }
            wv.e0 = wv.env; wv.f0 = wv.fenv; wv.env = env; wv.fenv = fenv;
            // pan travels across the crest
            const float x = a < tc ? -0.7f + 0.8f * a / tc : 0.1f + 0.5f * std::min(1.0f, (a - tc) / (1.7f * wv.P));
            wv.pan = wv.side * x;
            const float cut = 160.0f + 2000.0f * std::pow(env, 1.7f);
            if (std::fabs(cut - wv.cut) > 2.0f) { wv.cut = cut; wv.bodyL.set(cut, 0.7071f, sr_); wv.bodyR.setCoeffs(wv.bodyL); }
            // foam top: 6 kHz at the crash (the prototype's), closing to 3.5 kHz as the wash retreats
            const float fcut = 3500.0f + 2500.0f * fenv;
            if (fenv > 1.0e-4f && std::fabs(fcut - wv.fcut) > 20.0f)
            {
                wv.fcut = fcut; wv.foamLp[0].set(fcut, 0.7071f, sr_); wv.foamLp[1].setCoeffs(wv.foamLp[0]);
            }
            // fizz: tiny bubbles bursting in the foam (the prototype's stream: 160 / s at the crest,
            // fading over a quarter period, 1.5-5 kHz, rising, 3-25 ms), as pooled sine events
            const float fzA = waves_ * surf_;
            if (playing && a >= tc && a < tc + 1.3f * wv.P && fzA > 0.001f)
            {
                const int ln = 50 + 6 * s;
                if (fire(ln, 160.0f * std::exp(-(a - tc) / (0.25f * wv.P))))
                {
                    const float f0 = 1500.0f * std::exp2(1.737f * rnd(ln + 1));          // log-uniform 1.5-5 kHz
                    const float u = rnd(ln + 3);
                    float dec = 14.0f / f0; dec = dec < 0.003f ? 0.003f : (dec > 0.025f ? 0.025f : dec);
                    dec *= 0.7f + 0.7f * rnd(ln + 2);
                    syn(pat_, kPat, (int)(rnd(9) * (float)kChunk), f0, dec, 0.25f + 0.45f * rnd(ln + 4), 0.0006f,
                        0.018f * fzA * (0.2f + 0.8f * u) * (0.2f + 0.8f * u), 0.7f * (2.0f * rnd(ln + 5) - 1.0f));
                }
            }
            if (a > 2.3f * wv.P) { wv.on = false; wv.bodyL.clear(); wv.bodyR.clear(); }
        }
    }

    // ---- noise layers: bed, rain wash, waves, far surf; deep: rumble, pressure, sub ---------
    void renderNoise(float* sL, float* sR, float* dL, float* dR, int n, int phase)
    {
        const float surf = surf_;
        const float gate = gate_;
        // Bed
        const float bedG = bedLvl_ * 0.03f * surf * gate;
        if (bed != kBedOff && bedG > 1.0e-6f)
        {
            if (bed == kBedWater && !bed_.empty())
            {
                // the recording (-24 dBFS rms) sits 1.67x above the hiss, as in the prototype;
                // 1.52: random 4 s segments per side, 0.8 s equal-power crossfades (no 14 s loop)
                const float g = bedG * 1.67f / 0.063f;
                const float* b = bed_.data();
                for (int i = 0; i < n; ++i)
                {
                    sL[i] += bedSeg_[0].get(b, 1.0f, phase + i) * g;
                    sR[i] += bedSeg_[1].get(b, 1.0f, phase + i) * g;
                }
            }
            else
            {
                const float g = bedG * hissNorm_;          // rms = 0.03 x Bed Level (40 % = the prototype's 0.012)
                for (int i = 0; i < n; ++i)
                {
                    sL[i] += hissHp_[0].hp(hissLp_[0].lp(rng_[0].unit())) * g;
                    sR[i] += hissHp_[1].hp(hissLp_[1].lp(rng_[1].unit())) * g;   // generators 0-1: bed
                }
            }
        }
        // 1.52 Rain: the recorded rain (a pair of streams, a second pair as it gets heavier)
        if (scene == kRain && !rain_.empty() && (rainA1_ > 0.0f || rainA0_ > 0.0f))
        {
            const int16_t* r = rain_.data();
            const float sc = 1.0f / 32768.0f;
            const float da = (rainA1_ - rainA0_) / (float)kChunk, db = (rainB1_ - rainB0_) / (float)kChunk;
            const bool heavy = rainB1_ > 0.0f || rainB0_ > 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(phase + 1 + i);
                const float a = rainA0_ + da * t;
                float l = rainSeg_[0].get(r, sc, phase + i) * a, rr = rainSeg_[1].get(r, sc, phase + i) * a;
                if (heavy)
                {
                    const float bb = rainB0_ + db * t;
                    l += rainSeg_[2].get(r, sc, phase + i) * bb;
                    rr += rainSeg_[3].get(r, sc, phase + i) * bb;
                }
                sL[i] += l; sR[i] += rr;
            }
        }
        // Rain wash: the sum of countless far drops (1.51; 1.52: only without the rain recording)
        if (scene == kRain && rain_.empty() && gate > 0.0f && washHz_ > 0.0f)
        {
            const float I = amt_;
            const float g = 0.02f * std::pow(0.12f + 0.88f * I, 0.8f) * surf * gate / std::sqrt(2.0f * 1.11f * washHz_ * inv_);
            for (int i = 0; i < n; ++i)
            {
                sL[i] += washHp_[0].hp(washLp_[0].lp(rng_[2].unit())) * g;   // 2-3: rain wash
                sR[i] += washHp_[1].hp(washLp_[1].lp(rng_[3].unit())) * g;
            }
        }
        // Waves and the far surf
        const float wa = 0.16f * waves_ * surf;
        if (wa > 1.0e-6f)
        {
            const uint32_t crackThr = (uint32_t)(900.0f * inv_ * 16777216.0f);
            for (auto& wv : wave_)
            {
                if (!wv.on) continue;
                const float de = (wv.env - wv.e0) / (float)kChunk, df = (wv.fenv - wv.f0) / (float)kChunk;
                const float p = wv.pan;
                const float gl = std::sqrt(0.5f * (1.0f - p)), gr = std::sqrt(0.5f * (1.0f + p));
                for (int i = 0; i < n; ++i)
                {
                    const float e = wv.e0 + de * (float)(phase + 1 + i), fe = wv.f0 + df * (float)(phase + 1 + i);
                    const float n1 = wv.bodyHp[0].hp(wv.bodyL.lp(wv.r1.unit())), n2 = wv.bodyHp[1].hp(wv.bodyR.lp(wv.r2.unit()));
                    float l = e * (gl * n1 + 0.35f * n2), r = e * (gr * n1 - 0.35f * n2);
                    if (fe > 1.0e-4f)
                    {
                        // crackle: 900 grains / s (amplitude u^2, 1.25 ms), scaled like the
                        // prototype's (its sum / its peak: ~0.15 on average, 1 at the loudest)
                        if ((wv.rf.next() >> 8) < crackThr) { const float c = wv.rf.uni(); wv.crack += c * c; }
                        const float f1 = wv.foamLp[0].lp(wv.foamHp[0].hp(wv.rf.unit()));
                        const float f2 = wv.foamLp[1].lp(wv.foamHp[1].hp(wv.rf2.unit()));
                        const float fa = 0.38f * fe * (0.35f + 1.6f * std::min(1.0f, wv.crack * 0.4f));
                        l += fa * (0.8f * f1 + 0.2f * f2) * (0.6f + 0.4f * gl);
                        r += fa * (0.8f * f2 + 0.2f * f1) * (0.6f + 0.4f * gr);
                    }
                    wv.crack *= crackDec_;
                    sL[i] += l * wa; sR[i] += r * wa;
                }
            }
            const float am = 0.25f * wa * surfNorm_;
            const float aL = am * (0.7f + 0.3f * Stars::sine(frac(0.05f * lfo_))), aR = am * (0.7f + 0.3f * Stars::sine(frac(0.05f * lfo_ + 0.32f)));
            for (int i = 0; i < n; ++i)
            {
                sL[i] += surfHp_[0].hp(surfLp_[0].lp(rng_[4].unit())) * aL;   // 4-5: far surf
                sR[i] += surfHp_[1].hp(surfLp_[1].lp(rng_[5].unit())) * aR;
            }
        }
        // Deep: rumble, pressure, sub (Abyss)
        const float ab = abyss_ * deepBoost_ * gate;
        if (ab > 1.0e-6f)
        {
            const float rL = 0.11f * ab * rumbNorm_ * (0.65f + 0.35f * Stars::sine(frac(0.055f * lfo_)));
            const float rR = 0.11f * ab * rumbNorm_ * (0.65f + 0.35f * Stars::sine(frac(0.055f * lfo_ + 0.27f)));
            const float pL = 0.018f * ab * presNorm_ * (0.6f + 0.4f * Stars::sine(frac(0.031f * lfo_)));
            const float pR = 0.018f * ab * presNorm_ * (0.6f + 0.4f * Stars::sine(frac(0.031f * lfo_ + 0.16f)));
            const float subA = 0.05f * ab * (0.6f + 0.4f * Stars::sine(frac(0.04f * lfo_)));
            const float s1 = noteHz(24 + key_.root) * inv_, s2 = 2.0f * s1;
            for (int i = 0; i < n; ++i)
            {
                const float r0 = rumbHp_[0].hp(rumbLp2_[0].lp(rumbLp_[0].lp(rng_[6].unit())));   // 6-7: rumble
                const float r1 = rumbHp_[1].hp(rumbLp2_[1].lp(rumbLp_[1].lp(rng_[7].unit())));
                const float p0 = presHp_[0].hp(presLp_[0].lp(rng_[8].unit()));                   // 8-9: pressure
                const float p1 = presHp_[1].hp(presLp_[1].lp(rng_[9].unit()));
                const float sub = (Stars::sine(subPh_[0]) + 0.3f * Stars::sine(subPh_[1])) * subA;
                subPh_[0] += s1; if (subPh_[0] >= 1.0f) subPh_[0] -= 1.0f;
                subPh_[1] += s2; if (subPh_[1] >= 1.0f) subPh_[1] -= 1.0f;
                dL[i] += r0 * rL + p0 * pL + sub;
                dR[i] += r1 * rR + p1 * pR + sub;
            }
        }
    }

    static float frac(float x) { return x - std::floor(x); }

    // ---- 1.52 cave space: 8-line feedback delay network ----------------------------------------
    // Input: the events' near / far sends (16 / 3 ms pre-delay), two Schroeder all-passes per side
    // (g 0.6). Loop: each line low-passed (6 kHz) and high-passed (200 Hz), scaled for the reverb
    // time, mixed by an 8 x 8 Hadamard matrix. Odd / even lines feed and form the two sides.
    void clearSpace()
    {
        std::fill(spBuf_.begin(), spBuf_.end(), 0.0f);
        std::fill(preBuf_.begin(), preBuf_.end(), 0.0f);
        std::fill(apBuf_.begin(), apBuf_.end(), 0.0f);
        for (int i = 0; i < 8; ++i) { spZl_[i] = spZh_[i] = 0.0f; }
        spW_ = 0; preW_ = 0; apW_ = 0;
    }
    void renderSpace(float* eL, float* eR, int n)
    {
        const int msk = spLen_ - 1;
        const float wet = spWet_;
        float peak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            // pre-delays: near (preN_) and far (preF_), per side
            float* pb = preBuf_.data();
            pb[0 * preLen_ + preW_] = send_[0][i]; pb[1 * preLen_ + preW_] = send_[1][i];
            pb[2 * preLen_ + preW_] = send_[2][i]; pb[3 * preLen_ + preW_] = send_[3][i];
            int rn = preW_ - preN_; if (rn < 0) rn += preLen_;
            int rf = preW_ - preF_; if (rf < 0) rf += preLen_;
            float x[2] = {pb[rn] + pb[2 * preLen_ + rf], pb[preLen_ + rn] + pb[3 * preLen_ + rf]};
            if (++preW_ >= preLen_) preW_ = 0;
            // input all-passes (L: 0, 1; R: 2, 3)
            for (int a = 0; a < 4; ++a)
            {
                float* ab = apBuf_.data() + (size_t)a * apLen_;
                int r = apW_ - apD_[a]; if (r < 0) r += apLen_;
                const float dl = ab[r], v = x[a >> 1] + 0.6f * dl;
                ab[apW_] = v;
                x[a >> 1] = dl - 0.6f * v;
            }
            if (++apW_ >= apLen_) apW_ = 0;
            // lines
            float y[8];
            for (int l = 0; l < 8; ++l)
            {
                const float v = spBuf_[(size_t)l * spLen_ + ((spW_ - spD_[l]) & msk)];
                spZl_[l] += spLpA_ * (v - spZl_[l]);
                spZh_[l] += spHpA_ * (spZl_[l] - spZh_[l]);
                y[l] = (spZl_[l] - spZh_[l]) * spG_[l];
            }
            // fast Hadamard (8), normalised 1/sqrt(8)
            float m[8];
            for (int l = 0; l < 8; ++l) m[l] = y[l];
            for (int h = 1; h < 8; h <<= 1)
                for (int a = 0; a < 8; a += 2 * h)
                    for (int b = a; b < a + h; ++b) { const float u = m[b], w = m[b + h]; m[b] = u + w; m[b + h] = u - w; }
            const float iL = 0.5f * x[0], iR = 0.5f * x[1];
            static const float sg[4] = {1.0f, -1.0f, 1.0f, -1.0f};
            for (int l = 0; l < 8; ++l)
                spBuf_[(size_t)l * spLen_ + spW_] = sg[l >> 1] * ((l & 1) ? iR : iL) + 0.35355339f * m[l];
            spW_ = (spW_ + 1) & msk;
            const float oL = 0.5f * (y[0] - y[2] + y[4] - y[6]) * wet, oR = 0.5f * (y[1] - y[3] + y[5] - y[7]) * wet;
            eL[i] += oL; eR[i] += oR;
            peak = std::max(peak, std::fabs(oL) + std::fabs(oR) + std::fabs(x[0]) + std::fabs(x[1]));
        }
        // ends (and clears its lines) once out of Cave and the tail is below -100 dB
        if (spWetT_ == 0.0f && spWet_ < 1.0e-4f && peak < 1.0e-5f)
        {
            spOn_ = false; spWet_ = 0.0f;
            clearSpace();
        }
    }

    // ---- one event, n samples ------------------------------------------------------------------
    void renderEv(Ev& v, float* L, float* R, int n, int phase)
    {
        int i0 = 0;
        if (v.wait > 0)
        {
            if (v.wait >= n) { v.wait -= n; return; }
            i0 = v.wait; v.wait = 0;
        }
        const float gl = v.gL, gr = v.gR;
        switch (v.type)
        {
            case kSyn:
            {
                Ev s = v;
                for (int i = i0; i < n; ++i)
                {
                    const float y = Stars::sine(s.ph[0]) * s.amp[0];
                    s.ph[0] += s.inc[0]; if (s.ph[0] >= 1.0f) s.ph[0] -= 1.0f;
                    s.inc[0] += s.riseK * (s.incT - s.inc[0]);
                    if (s.atkLeft > 0) { s.amp[0] += s.atkStep; --s.atkLeft; }
                    else s.amp[0] *= s.dec[0];
                    L[i] += y * gl; R[i] += y * gr;
                    if (s.atkLeft == 0 && s.amp[0] < 1.0e-4f) { s.type = kNone; break; }   // same sample however split
                }
                v = s;
                break;
            }
            case kReal:
            {
                using namespace water_tables;
                const int nm = v.tbl == 0 ? kModesA : kModesB, np = v.tbl == 0 ? kPointsA : kPointsB;
                const float* env = v.tbl == 0 ? &kEnvA[0][0] : &kEnvB[0][0];
                const float* hz = v.tbl == 0 ? &kHzA[0][0] : &kHzB[0][0];
                const float k = v.rate * inv_;
                for (int i = i0; i < n; ++i)
                {
                    const int j = (int)v.pos;
                    if (j >= np - 1) { v.type = kNone; break; }
                    const float f = v.pos - (float)j;
                    float y = 0.0f;
                    for (int m = 0; m < nm; ++m)
                    {
                        const float* e = env + m * np; const float* h = hz + m * np;
                        const float a = e[j] + f * (e[j + 1] - e[j]);
                        y += a * Stars::sine(v.ph[m]);
                        v.ph[m] += (h[j] + f * (h[j + 1] - h[j])) * k;
                        if (v.ph[m] >= 1.0f) v.ph[m] -= 1.0f;
                    }
                    v.pos += v.posInc;
                    if (v.dA < 1.0f) { v.dZ += v.dA * (y - v.dZ); y = v.dZ; }   // 1.52 distance
                    L[i] += y * gl; R[i] += y * gr;
                    if (spOn_ && v.sN + v.sF > 0.0f)
                    {
                        send_[0][i] += y * gl * v.sN; send_[1][i] += y * gr * v.sN;
                        send_[2][i] += y * gl * v.sF; send_[3][i] += y * gr * v.sF;
                    }
                }
                break;
            }
            case kTinkle:
            {
                for (int i = i0; i < n; ++i)
                {
                    float y = 0.0f;
                    for (int m = 0; m < 3; ++m)
                    {
                        y += Stars::sine(v.ph[m]) * v.amp[m];
                        v.ph[m] += v.inc[m]; if (v.ph[m] >= 1.0f) v.ph[m] -= 1.0f;
                        v.amp[m] *= v.dec[m];
                    }
                    if (v.atkLeft > 0) { v.peak += v.atkStep; --v.atkLeft; }
                    else if (v.peak < 1.0f) v.peak = 1.0f;
                    y *= v.peak;
                    L[i] += y * gl; R[i] += y * gr;
                    if (v.atkLeft == 0 && v.amp[0] < 1.0e-4f) { v.type = kNone; break; }
                }
                break;
            }
            case kPew:
            {
                for (int i = i0; i < n; ++i)
                {
                    const float y = Stars::sine(v.ph[0]) * v.amp[0];
                    v.ph[0] += v.incLo + v.incSpan * v.x; if (v.ph[0] >= 1.0f) v.ph[0] -= 1.0f;
                    v.x *= v.xDec;
                    if (v.atkLeft > 0) { v.amp[0] += v.atkStep; --v.atkLeft; }
                    else v.amp[0] *= v.dec[0];
                    L[i] += y * gl; R[i] += y * gr;
                    if (v.atkLeft == 0 && v.amp[0] < 1.0e-4f) { v.type = kNone; break; }
                }
                break;
            }
            case kWhale:
            {
                // pitch, harmonic weights and the swell come from whaleTick() (per chunk)
                const float da = (v.a1 - v.a0) / (float)kChunk, inc = v.incT;
                for (int i = i0; i < n; ++i)
                {
                    const float p = v.ph[0];
                    float y = v.amp[0] * Stars::sine(p) + v.amp[1] * Stars::sine(frac(2.0f * p))
                            + v.amp[2] * Stars::sine(frac(3.0f * p)) + v.dec[0] * Stars::sine(frac(4.0f * p));
                    y *= v.a0 + da * (float)(phase + 1 + i);
                    v.ph[0] += inc; if (v.ph[0] >= 1.0f) v.ph[0] -= 1.0f;
                    L[i] += y * gl; R[i] += y * gr;
                }
                break;
            }
            case kCreak:
            {
                const float dg = crackDec_ * crackDec_;   // ~2.5 ms grains (two crackle decays)
                const uint32_t thr = (uint32_t)(120.0f * inv_ * 4294967295.0f);
                for (int i = i0; i < n; ++i)
                {
                    const float ph = v.t / v.len;
                    if (ph >= 1.0f) { v.type = kNone; break; }
                    const float win = Stars::sine(0.5f * ph);
                    if (v.rng.next() < thr) v.grain += 1.0f;
                    const float y = v.f.bp(v.rng.unit()) * (0.3f + v.grain) * win * win;
                    v.grain *= dg;
                    v.t += inv_;
                    L[i] += y * gl; R[i] += y * gr;
                }
                break;
            }
            case kThunder:
            {
                for (int i = i0; i < n; ++i)
                {
                    v.up += v.riseK * (1.0f - v.up);
                    const float y = v.f.lp(v.rng.unit()) * v.up * v.amp[0];
                    v.amp[0] *= v.dec[0];
                    L[i] += y * gl; R[i] += y * gr;
                    v.t += inv_;
                    if (v.t >= v.len) { v.type = kNone; break; }
                }
                break;
            }
            default: v.type = kNone; break;
        }
    }

    // ---- state ---------------------------------------------------------------------------------
    float sr_ = 48000.0f, inv_ = 1.0f / 48000.0f;
    uint32_t seed_ = 0; int64_t k_ = 0;
    Key key_;
    Ev ev_[kPool], pat_[kPat];
    Rng rng_[10];
    Svf hissLp_[2], surfLp_[2], rumbLp_[2], presLp_[2], sceneLp_[2], subLp_[2], washLp_[2];
    OnePole hissHp_[2], rumbLp2_[2], rumbHp_[2], presHp_[2], washHp_[2], surfHp_[2], bodyHpC_;
    Svf foamHpC_;
    Wave wave_[kWaves];
    int waveSlot_ = 0; float waveSide_ = 1.0f;
    // 1.52: a recording played as random segments. Segment j (S samples, a whole number of chunks)
    // starts at a hashed place of the recording and plays S + X samples; the last X overlap the next
    // segment (equal-power crossfade). The place of every sample is a function of the clock.
    struct SegPlay
    {
        int64_t S = 32, X = 32, off = 0, local = 0;
        int lane = 0;
        double inc = 1.0, span = 0.0, pNew = 0.0, pOld = 0.0;
        float invX = 1.0f;
        bool ok = false;
        void setup(size_t len, double rate, float sr, double segS, double xfS, double offS, int ln)
        {
            const int64_t c = Water::kChunk;
            S = std::max<int64_t>(c, (int64_t)std::llround(segS * sr / c) * c);
            X = std::max<int64_t>(c, std::min<int64_t>(S, (int64_t)std::llround(xfS * sr / c) * c));
            off = (int64_t)std::llround(offS * sr / c) * c;
            lane = ln;
            inc = rate / (double)sr;
            invX = 1.0f / (float)X;
            span = (double)len - (double)(S + X + 1) * inc - 2.0;
            ok = len > 4 && span > 0.0;
        }
        static int64_t floorDiv(int64_t a, int64_t b) { const int64_t q = a / b; return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q; }
        double start(uint32_t seed, int64_t j) const
        {
            const double u = 0.5 * ((double)EvoLanes::hashRnd(seed, lane, j) + 1.0);
            return span * (u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u));
        }
        void tick(uint32_t seed, int64_t clock)
        {
            if (!ok) return;
            const int64_t u = clock + off, j = floorDiv(u, S);
            local = u - j * S;
            pNew = start(seed, j); pOld = start(seed, j - 1);
        }
        template <class T> static float rd(const T* d, double p, float sc)
        {
            const int64_t j = (int64_t)p;
            const float f = (float)(p - (double)j);
            const float a = (float)d[j] * sc, b = (float)d[j + 1] * sc;
            return a + f * (b - a);
        }
        // sample at 'idx' samples into the current chunk
        template <class T> float get(const T* d, float sc, int idx) const
        {
            if (!ok) return 0.0f;
            const int64_t L = local + idx;
            float y = rd(d, pNew + (double)L * inc, sc);
            if (L < X)
            {
                const float x = (float)L * invX;
                y = y * Stars::sine(0.25f * x) + rd(d, pOld + (double)(L + S) * inc, sc) * Stars::sine(0.25f * x + 0.25f);
            }
            return y;
        }
    };

    std::vector<float> bed_;
    double bedRate_ = 48000.0;
    SegPlay bedSeg_[2], rainSeg_[4];
    std::vector<int16_t> rain_;
    double rainRate_ = 48000.0;
    float rainA0_ = 0.0f, rainA1_ = 0.0f, rainB0_ = 0.0f, rainB1_ = 0.0f;
    static constexpr float kRainCal = 2.25f;   // the rain recording against the 1.51 patter + wash
    static constexpr float kCaveCal = 1.32f;   // the cave drips against the 1.51 Cave
    int64_t kAbs_ = 0;                        // the tick's clock (Water Sync does not move it)
    // cave space
    static constexpr float kSpaceMs[8] = {29.3f, 35.9f, 41.1f, 47.7f, 53.3f, 61.1f, 67.9f, 79.3f};
    static constexpr float kSpaceSize = 1.3f;
    std::vector<float> spBuf_, preBuf_, apBuf_;
    int spLen_ = 1, spW_ = 0, spD_[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    int preLen_ = 2, preW_ = 0, preN_ = 1, preF_ = 1, apLen_ = 2, apW_ = 0, apD_[4] = {1, 1, 1, 1};
    float spG_[8] = {0, 0, 0, 0, 0, 0, 0, 0}, spZl_[8] = {0, 0, 0, 0, 0, 0, 0, 0}, spZh_[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    float spLpA_ = 0.5f, spHpA_ = 0.01f, spRt_ = -1.0f, spWet_ = 0.0f, spWetT_ = 0.0f;
    float send_[4][kChunk] = {};              // near L / R, far L / R (filled by the drops, per render)
    bool spOn_ = false, active_ = false, sceneRun_ = false;
    float hissNorm_ = 1.0f, surfNorm_ = 1.0f, rumbNorm_ = 1.0f, presNorm_ = 1.0f, crackDec_ = 0.98f;
    float tick_ = 0.05f, slow_ = 0.01f, gateUp_ = 0.01f, gateDn_ = 0.002f;
    float on_ = 0.0f, level_ = 0.7f, depth_ = 0.0f, sub_ = 0.0f, bedLvl_ = 0.4f, waves_ = 0.0f, abyss_ = 0.0f;
    float sonar_ = 0.0f, amt_ = 0.5f, width_ = 0.7f, gate_ = 0.0f, a0_ = 0.0f, a1_ = 0.0f, lfo_ = 0.0f;
    float surf_ = 1.0f, deepBoost_ = 0.35f, subPh_[2] = {0.0f, 0.0f};
    float sceneLpHz_ = -1.0f, subHz_ = -1.0f, washHz_ = 900.0f;
};

} // namespace nebula
